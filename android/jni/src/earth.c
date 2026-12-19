/* The globe renderer and its tile streaming (OpenGL ES 3). See earth.h. */
#include "earth.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <GLES3/gl3.h>
#include <SDL3/SDL.h>

#include "log.h"
#include "maplines.h"
#include "sun.h"

#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STB_IMAGE_IMPLEMENTATION
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#include "stb_image.h"
#pragma GCC diagnostic pop

#define TILE_PX 512
#define CACHE_SLOTS 320      /* tiles on the GPU, day and night: up to about 450 MB with
                              * mipmaps if the driver pads RGB to RGBA */
#define QUEUE_MAX 96
#define WORKERS 2
#define UPLOADS_PER_FRAME 8
#define MAX_DRAW 1024
#define DRAW_BUDGET 120 /* tiles per layer; both layers fit the cache */
#define FOV_DEG 40.0 /* across the shorter side of the screen */
#define PI 3.14159265358979323846
#define DEG (PI / 180.0)

/* ---- maths ---- */

typedef struct {
    double x, y, z;
} vec3;

static vec3 v3(double x, double y, double z)
{
    vec3 r = { x, y, z };
    return r;
}

static double dot3(vec3 a, vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static vec3 sub3(vec3 a, vec3 b)
{
    return v3(a.x - b.x, a.y - b.y, a.z - b.z);
}

static vec3 scale3(vec3 a, double k)
{
    return v3(a.x * k, a.y * k, a.z * k);
}

static vec3 norm3(vec3 a)
{
    double l = sqrt(dot3(a, a));
    return l > 0 ? scale3(a, 1.0 / l) : a;
}

static vec3 cross3(vec3 a, vec3 b)
{
    return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

/* y is north; longitude 0 is +z and 90 E is +x. */
static vec3 unit_ll(double lat, double lon)
{
    double la = lat * DEG, lo = lon * DEG;
    return v3(cos(la) * sin(lo), sin(la), cos(la) * cos(lo));
}

/* The camera's frame: position, and right/up/forward unit vectors. */
typedef struct {
    vec3 pos, right, up, fwd;
    double focal;    /* px: distance to the image plane */
    double near_km, far_km;
    int w, h;
} frame;

static void make_frame(const earth_camera *c, int w, int h, frame *f)
{
    double la = c->lat * DEG, lo = c->lon * DEG;
    vec3 north = v3(-sin(la) * sin(lo), cos(la), -sin(la) * cos(lo));
    f->pos = scale3(unit_ll(c->lat, c->lon), EARTH_R + c->alt);
    f->fwd = norm3(scale3(f->pos, -1));
    f->right = norm3(cross3(f->fwd, north));
    f->up = cross3(f->right, f->fwd);
    /* The field of view spans the screen's shorter side, so the whole Earth
     * fits across a phone in portrait as well as in landscape. */
    f->focal = (w < h ? w : h) / (2.0 * tan(FOV_DEG * DEG / 2));
    f->near_km = c->alt * 0.5;
    f->far_km = EARTH_R + c->alt + EARTH_R;
    f->w = w;
    f->h = h;
}

/* Camera-relative point to pixel; returns 0 behind the camera. */
static int to_screen(const frame *f, vec3 rel, double *sx, double *sy)
{
    double z = dot3(rel, f->fwd);
    if (z <= 1e-9)
        return 0;
    *sx = f->w / 2.0 + dot3(rel, f->right) / z * f->focal;
    *sy = f->h / 2.0 - dot3(rel, f->up) / z * f->focal;
    return 1;
}

/* Column-major view-projection for camera-relative positions. */
static void view_proj(const frame *f, float m[16])
{
    double n = f->near_km, fa = f->far_km;
    double p00 = 2.0 * f->focal / f->w, p11 = 2.0 * f->focal / f->h, p22 = -(fa + n) / (fa - n), p23 = -2 * fa * n / (fa - n);
    /* view rows: right, up, -fwd */
    vec3 r = f->right, u = f->up, b = scale3(f->fwd, -1);
    m[0] = (float)(p00 * r.x); m[4] = (float)(p00 * r.y); m[8] = (float)(p00 * r.z); m[12] = 0;
    m[1] = (float)(p11 * u.x); m[5] = (float)(p11 * u.y); m[9] = (float)(p11 * u.z); m[13] = 0;
    m[2] = (float)(p22 * b.x); m[6] = (float)(p22 * b.y); m[10] = (float)(p22 * b.z);
    m[14] = (float)p23;
    m[3] = (float)(-b.x); m[7] = (float)(-b.y); m[11] = (float)(-b.z); m[15] = 0;
}

/* ---- the tile packs ---- */

/* Two layers: day (Blue Marble) and night (Black Marble). A tile's key is
 * layer << 28 | level << 24 | x << 12 | y. */
enum { LAYER_DAY, LAYER_NIGHT, LAYERS };

typedef struct {
    uint32_t key;
    uint64_t off;
    uint32_t size;
    int src; /* which of the layer's files: 0 the APK's, 1 the detail pack */
} pack_entry;

/* A layer's tiles come from up to two files: the pack in the APK (levels
 * 0-5) and, once the user has downloaded full detail, a detail pack
 * (level 6) in the app's files folder. */
enum { PACK_SRCS = 2 };

typedef struct {
    char path[PACK_SRCS][1100];
    int n_src;
    pack_entry *entries;
    int n_entries, n_base, max_level;
    int32_t *table; /* open addressing: index into entries, -1 empty */
    uint32_t table_mask;
} pack;

static pack packs[LAYERS];
static int max_level = -1; /* the day pack's deepest level */

static uint32_t tkey(int layer, int level, int x, int y)
{
    return ((uint32_t)layer << 28) | ((uint32_t)level << 24) | ((uint32_t)x << 12) | (uint32_t)y;
}

static int key_layer(uint32_t key)
{
    return (int)(key >> 28);
}

static int key_level(uint32_t key)
{
    return (int)((key >> 24) & 15);
}

static int find_entry(uint32_t key)
{
    const pack *p = &packs[key_layer(key)];
    uint32_t h;
    if (!p->table)
        return -1;
    h = (key * 2654435761u) & p->table_mask;
    while (p->table[h] >= 0) {
        if (p->entries[p->table[h]].key == key)
            return p->table[h];
        h = (h + 1) & p->table_mask;
    }
    return -1;
}

static void rebuild_table(pack *p)
{
    uint32_t cap = 1;
    int i;
    free(p->table);
    while (cap < (uint32_t)p->n_entries * 2)
        cap <<= 1;
    p->table = malloc(sizeof(int32_t) * cap);
    p->table_mask = cap - 1;
    p->max_level = -1;
    if (!p->table)
        return;
    memset(p->table, 0xFF, sizeof(int32_t) * cap);
    for (i = 0; i < p->n_entries; i++) {
        uint32_t h = (p->entries[i].key * 2654435761u) & p->table_mask;
        while (p->table[h] >= 0)
            h = (h + 1) & p->table_mask;
        p->table[h] = (int32_t)i;
        if (key_level(p->entries[i].key) > p->max_level)
            p->max_level = key_level(p->entries[i].key);
    }
}

/* Adds a pack file's tiles to a layer: a file path, or on Android an
 * asset name (SDL reads APK assets through the same call; the packs are
 * stored uncompressed, so seeking is cheap). Returns 0 if it was read. */
static int open_pack(int layer, const char *path)
{
    pack *p = &packs[layer];
    SDL_IOStream *f;
    unsigned char foot[20];
    uint64_t at;
    uint32_t n, i;
    pack_entry *grown;
    int src = p->n_src;
    if (src >= PACK_SRCS || !(f = SDL_IOFromFile(path, "rb")))
        return -1;
    if (SDL_SeekIO(f, -20, SDL_IO_SEEK_END) < 0 || SDL_ReadIO(f, foot, 20) != 20 ||
        memcmp(foot + 12, "ENSO", 4) != 0) {
        SDL_CloseIO(f);
        return -1;
    }
    memcpy(&at, foot, 8);
    memcpy(&n, foot + 8, 4);
    grown = realloc(p->entries, sizeof(*p->entries) * ((size_t)p->n_entries + n + 1));
    if (!grown || SDL_SeekIO(f, (Sint64)at, SDL_IO_SEEK_SET) < 0) {
        if (grown)
            p->entries = grown;
        SDL_CloseIO(f);
        return -1;
    }
    p->entries = grown;
    for (i = 0; i < n; i++) {
        unsigned char e[20];
        uint16_t x, y;
        pack_entry *pe = &p->entries[p->n_entries];
        if (SDL_ReadIO(f, e, 20) != 20)
            break;
        memcpy(&x, e + 2, 2);
        memcpy(&y, e + 4, 2);
        pe->key = tkey(layer, e[0], x, y);
        memcpy(&pe->off, e + 8, 8);
        memcpy(&pe->size, e + 16, 4);
        pe->src = src;
        if (find_entry(pe->key) >= 0)
            continue; /* the first file's copy wins */
        p->n_entries++;
    }
    SDL_CloseIO(f);
    snprintf(p->path[src], sizeof(p->path[src]), "%s", path);
    p->n_src++;
    rebuild_table(p);
    return 0;
}

static void update_max_level(void)
{
    max_level = packs[LAYER_DAY].max_level > packs[LAYER_NIGHT].max_level
                    ? packs[LAYER_DAY].max_level : packs[LAYER_NIGHT].max_level;
}

/* ---- tile cache and loaders ---- */

enum { SLOT_EMPTY, SLOT_LOADING, SLOT_READY };

typedef struct {
    uint32_t key;
    int state;
    GLuint tex;
    uint64_t used;  /* frame last drawn */
    uint64_t asked; /* SDL ticks (ms) when it was asked for, while loading */
} slot;

typedef struct {
    uint32_t key;
    int w, h;
    unsigned char *px;
} decoded;

static int have_aniso; /* GL_EXT_texture_filter_anisotropic */
static slot slots[CACHE_SLOTS];
static uint64_t frame_no;
static SDL_Mutex *qlock;
static SDL_Condition *qcond;
static uint32_t queue[QUEUE_MAX];
static int n_queue;
/* Decoded tiles waiting for upload. The loaders wait while it is full
 * (room for one more from each), so a decoded tile is never thrown away:
 * one lost here would stay "loading" for good and never be asked for
 * again. */
static decoded done[QUEUE_MAX + WORKERS];
static int n_done;
static SDL_Thread *workers[WORKERS];
static int quitting;

static int SDLCALL worker(void *ud)
{
    SDL_IOStream *f[LAYERS][PACK_SRCS];
    int l, k;
    (void)ud;
    for (l = 0; l < LAYERS; l++)
        for (k = 0; k < PACK_SRCS; k++)
            f[l][k] = k < packs[l].n_src ? SDL_IOFromFile(packs[l].path[k], "rb") : NULL;
    for (;;) {
        uint32_t key;
        int e, w = 0, h = 0, comp;
        unsigned char *buf = NULL, *px = NULL;
        SDL_IOStream *io;

        SDL_LockMutex(qlock);
        while (!quitting && (n_queue == 0 || n_done >= QUEUE_MAX))
            SDL_WaitCondition(qcond, qlock);
        if (quitting) {
            SDL_UnlockMutex(qlock);
            break;
        }
        key = queue[--n_queue]; /* newest first: what the view needs now */
        SDL_UnlockMutex(qlock);

        e = find_entry(key);
        io = e >= 0 ? f[key_layer(key)][packs[key_layer(key)].entries[e].src] : NULL;
        if (io) {
            const pack_entry *pe = &packs[key_layer(key)].entries[e];
            if ((buf = malloc(pe->size)) != NULL &&
                SDL_SeekIO(io, (Sint64)pe->off, SDL_IO_SEEK_SET) >= 0 &&
                SDL_ReadIO(io, buf, pe->size) == pe->size)
                px = stbi_load_from_memory(buf, (int)pe->size, &w, &h, &comp, 3);
        }
        free(buf);

        SDL_LockMutex(qlock);
        done[n_done].key = key;
        done[n_done].w = w;
        done[n_done].h = h;
        done[n_done].px = px; /* NULL on failure: the slot is freed */
        n_done++;
        SDL_UnlockMutex(qlock);
    }
    for (l = 0; l < LAYERS; l++)
        for (k = 0; k < PACK_SRCS; k++)
            if (f[l][k])
                SDL_CloseIO(f[l][k]);
    return 0;
}

static slot *find_slot(uint32_t key)
{
    int i;
    for (i = 0; i < CACHE_SLOTS; i++)
        if (slots[i].state != SLOT_EMPTY && slots[i].key == key)
            return &slots[i];
    return NULL;
}

/* Asks for a tile; returns its slot if it is ready to draw. */
static slot *want(int layer, int level, int x, int y)
{
    uint32_t key = tkey(layer, level, x, y);
    slot *s = find_slot(key), *victim = NULL;
    int i;
    if (s) {
        s->used = frame_no;
        if (s->state == SLOT_LOADING && SDL_GetTicks() - s->asked > 5000) {
            /* Lost somewhere (it shouldn't happen): ask again below. */
            s->state = SLOT_EMPTY;
        } else {
            return s->state == SLOT_READY ? s : NULL;
        }
    }
    if (find_entry(key) < 0)
        return NULL;
    /* A free slot, or the least recently drawn one (never level 0, and
     * never one drawn this frame). */
    for (i = 0; i < CACHE_SLOTS; i++) {
        slot *c = &slots[i];
        if (c->state == SLOT_EMPTY) {
            victim = c;
            break;
        }
        if (c->state == SLOT_READY && c->used != frame_no && key_level(c->key) != 0 &&
            (!victim || c->used < victim->used))
            victim = c;
    }
    if (!victim)
        return NULL;
    SDL_LockMutex(qlock);
    if (n_queue == QUEUE_MAX) {
        /* Drop the oldest request; its slot goes back to empty. */
        slot *old = find_slot(queue[0]);
        if (old && old->state == SLOT_LOADING)
            old->state = SLOT_EMPTY;
        memmove(queue, queue + 1, sizeof(queue[0]) * (QUEUE_MAX - 1));
        n_queue--;
    }
    queue[n_queue++] = key;
    SDL_SignalCondition(qcond);
    SDL_UnlockMutex(qlock);
    /* A ready victim keeps its GL texture, which the new tile reuses. */
    victim->key = key;
    victim->state = SLOT_LOADING;
    victim->used = frame_no;
    victim->asked = SDL_GetTicks();
    return NULL;
}

void earth_update(void)
{
    int i, n;
    decoded batch[UPLOADS_PER_FRAME];

    frame_no++;
    if (!qlock)
        return;
    SDL_LockMutex(qlock);
    n = n_done < UPLOADS_PER_FRAME ? n_done : UPLOADS_PER_FRAME;
    memcpy(batch, done, sizeof(decoded) * (size_t)n);
    memmove(done, done + n, sizeof(decoded) * (size_t)(n_done - n));
    n_done -= n;
    if (n)
        SDL_BroadcastCondition(qcond); /* room again for waiting loaders */
    SDL_UnlockMutex(qlock);

    for (i = 0; i < n; i++) {
        slot *s = find_slot(batch[i].key);
        if (s && s->state == SLOT_LOADING) {
            if (!batch[i].px) {
                s->state = SLOT_EMPTY;
            } else {
                if (!s->tex)
                    glGenTextures(1, &s->tex);
                glBindTexture(GL_TEXTURE_2D, s->tex);
                glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, batch[i].w, batch[i].h, 0, GL_RGB,
                             GL_UNSIGNED_BYTE, batch[i].px);
                glGenerateMipmap(GL_TEXTURE_2D);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                /* GL_TEXTURE_MAX_ANISOTROPY_EXT, where the driver has it
                 * (most phones); otherwise a harmless error, cleared. */
                if (have_aniso)
                    glTexParameterf(GL_TEXTURE_2D, 0x84FE, 8.0f);
                (void)glGetError();
                glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
                s->state = SLOT_READY;
            }
        }
        stbi_image_free(batch[i].px);
    }
}

void earth_stats(int *cached, int *loading, int *maxl)
{
    int i, c = 0, l = 0;
    for (i = 0; i < CACHE_SLOTS; i++) {
        c += slots[i].state == SLOT_READY;
        l += slots[i].state == SLOT_LOADING;
    }
    *cached = c;
    *loading = l;
    *maxl = max_level;
}

/* ---- GL resources ---- */

static GLuint tile_prog, atmo_prog, dot_prog;
static GLuint grid_vao[2], grid_vbo[2], grid_ibo[2];
static int grid_n_index[2];
static GLuint atmo_vao, dot_vao, dot_vbo;
static GLint tu_vp, tu_cam, tu_bounds, tu_uvd, tu_uvn, tu_day, tu_night, tu_use, tu_sun, tu_allday;
static GLint au_inv_right, au_inv_up, au_inv_fwd, au_cam, au_focal, au_size, au_sun, au_allday;
static GLint du_size;
static vec3 sun_dir = { 0.0, 0.0, 1.0 }; /* towards the Sun, Earth-fixed */
static double sun_lat, sun_lon;          /* the subsolar point */
static int all_day;                      /* daylight everywhere: no night side */

#define GLSL_HEAD "#version 300 es\nprecision highp float;\n"

static const char *TILE_VS =
    GLSL_HEAD
    "layout(location = 0) in vec2 uv;\n"
    "uniform mat4 vp;\n"
    "uniform vec3 cam;\n"       /* camera position, km */
    "uniform vec4 bounds;\n"    /* lon0, lat0 (north edge), dlon, dlat, degrees */
    "uniform vec4 uvd;\n"       /* day texture offset xy, scale zw */
    "uniform vec4 uvn;\n"       /* night texture offset xy, scale zw */
    "out vec2 v_uvd;\n"
    "out vec2 v_uvn;\n"
    "out vec3 v_n;\n"
    "out vec3 v_view;\n"
    "void main() {\n"
    "    float lon = radians(bounds.x + uv.x * bounds.z);\n"
    "    float lat = radians(bounds.y - uv.y * bounds.w);\n"
    "    vec3 n = vec3(cos(lat) * sin(lon), sin(lat), cos(lat) * cos(lon));\n"
    "    vec3 rel = n * 6371.0 - cam;\n"
    "    v_uvd = uvd.xy + uv * uvd.zw;\n"
    "    v_uvn = uvn.xy + uv * uvn.zw;\n"
    "    v_n = n;\n"
    "    v_view = -rel;\n"
    "    gl_Position = vp * vec4(rel, 1.0);\n"
    "}\n";

static const char *TILE_FS =
    GLSL_HEAD
    "in vec2 v_uvd;\n"
    "in vec2 v_uvn;\n"
    "in vec3 v_n;\n"
    "in vec3 v_view;\n"
    "uniform sampler2D day;\n"
    "uniform sampler2D night;\n"
    "uniform ivec2 use;\n"      /* day, night: 1 sample, 0 flat colour, -1 not needed */
    "uniform vec3 sun;\n"
    "uniform float allday;\n"  /* 1: daylight everywhere */
    "out vec4 frag;\n"
    "void main() {\n"
    "    vec3 n = normalize(v_n);\n"
    "    float s = dot(n, sun);\n"
    /* Daylight fades out over civil twilight, about 6 degrees each side. */
    "    float lit = max(smoothstep(-0.105, 0.105, s), allday);\n"
    "    vec3 d = use.x > 0 ? texture(day, v_uvd).rgb : vec3(0.05, 0.12, 0.32);\n"
    "    vec3 nt = use.y > 0 ? texture(night, v_uvn).rgb : vec3(0.01, 0.015, 0.035);\n"
    /* A gentle fall-off towards the terminator on the day side. */
    "    d *= mix(0.55 + 0.45 * smoothstep(-0.05, 0.45, s), 1.0, allday);\n"
    "    vec3 c = mix(nt, d, lit);\n"
    /* A little blue haze towards the edge of the disc, as through air,
     * dimmed on the night side. */
    "    float facing = max(dot(n, normalize(v_view)), 0.0);\n"
    "    float haze = pow(1.0 - facing, 3.0) * 0.55 * (0.15 + 0.85 * lit);\n"
    "    frag = vec4(mix(c, vec3(0.42, 0.62, 1.0), haze), 1.0);\n"
    "}\n";

/* The atmosphere: a glow around the disc, from each pixel's ray's closest
 * approach to the Earth's centre, fainter where it's night below. */
static const char *ATMO_VS =
    GLSL_HEAD
    "out vec2 v_px;\n"
    "uniform vec2 size;\n"
    "void main() {\n"
    "    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));\n"
    /* A triangle covering the viewport; v_px is in pixels, y down. */
    "    v_px = vec2(p.x * size.x, (1.0 - p.y) * size.y);\n"
    "    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
    "}\n";

static const char *ATMO_FS =
    GLSL_HEAD
    "in vec2 v_px;\n"
    "uniform vec3 right;\n"
    "uniform vec3 up;\n"
    "uniform vec3 fwd;\n"
    "uniform vec3 cam;\n"
    "uniform float focal;\n"
    "uniform vec2 size;\n"
    "uniform vec3 sun;\n"
    "uniform float allday;\n"
    "out vec4 frag;\n"
    "void main() {\n"
    "    vec2 s = v_px - size * 0.5;\n"
    "    vec3 d = normalize(fwd * focal + right * s.x - up * s.y);\n"
    "    float t = max(-dot(cam, d), 0.0);\n"
    "    vec3 c = cam + d * t;\n"
    "    float b = length(c);\n"
    "    float R = 6371.0;\n"
    "    float h = max(b - R, 0.0);\n"
    "    float glow = exp(-h / 90.0) * 0.9 + exp(-h / 400.0) * 0.25;\n"
    "    float lit = mix(0.2 + 0.8 * smoothstep(-0.35, 0.2, dot(c / max(b, 1.0), sun)), 1.0, allday);\n"
    "    frag = vec4(vec3(0.30, 0.55, 1.0) * glow * lit, 1.0);\n"
    "}\n";

static const char *DOT_VS =
    GLSL_HEAD
    "layout(location = 0) in vec2 pos;\n"   /* px */
    "layout(location = 1) in vec2 local;\n" /* -1..1 across the dot */
    "layout(location = 2) in vec4 col;\n"
    "layout(location = 3) in float ring;\n" /* 1 highlight ring, 2 crosshair */
    "uniform vec2 size;\n"
    "out vec2 v_local;\n"
    "out vec4 v_col;\n"
    "out float v_ring;\n"
    "void main() {\n"
    "    v_local = local;\n"
    "    v_col = col;\n"
    "    v_ring = ring;\n"
    "    gl_Position = vec4(pos.x / size.x * 2.0 - 1.0, 1.0 - pos.y / size.y * 2.0, 0.0, 1.0);\n"
    "}\n";

static const char *DOT_FS =
    GLSL_HEAD
    "in vec2 v_local;\n"
    "in vec4 v_col;\n"
    "in float v_ring;\n"
    "out vec4 frag;\n"
    "void main() {\n"
    "    float d = length(v_local);\n"
    "    float aa = fwidth(d) * 1.2;\n"
    "    float outer = 1.0 - smoothstep(1.0 - aa, 1.0, d);\n"
    "    if (v_ring > 1.5) {\n"
    /* The crosshair: a thin white ring with a dark edge, and the dwell
     * progress (v_col.a, 0..1) as an amber arc clockwise from the top. */
    "        float band = smoothstep(0.78 - aa, 0.78, d) * outer;\n"
    "        float a = atan(v_local.x, -v_local.y) / 6.2831853 + 0.5;\n"
    "        a = fract(a + 0.5);\n"
    "        float on = step(a, v_col.a) * step(0.001, v_col.a);\n"
    "        vec3 ring = mix(vec3(1.0), vec3(0.95, 0.65, 0.25), on);\n"
    "        vec3 c = mix(ring, vec3(0.05), smoothstep(0.93 - aa, 0.93, d));\n"
    "        frag = vec4(c * band, band);\n"
    "        return;\n"
    "    }\n"
    "    if (v_ring > 0.5) {\n"
    /* A white ring with a dark edge, for the candidate and the playing place. */
    "        float band = smoothstep(0.62 - aa, 0.62, d) * outer;\n"
    "        vec3 c = mix(vec3(1.0), vec3(0.05), smoothstep(0.86 - aa, 0.86, d));\n"
    "        frag = vec4(c * band, band);\n"
    "        return;\n"
    "    }\n"
    /* A filled dot with a dark rim, so it stands out against city lights
     * as well as dark sea. */
    "    vec3 c = mix(v_col.rgb, v_col.rgb * 0.16, smoothstep(0.62 - aa, 0.62 + aa, d));\n"
    "    frag = vec4(c * outer * v_col.a, outer * v_col.a);\n"
    "}\n";

static GLuint build(const char *vs_src, const char *fs_src)
{
    GLuint vs = glCreateShader(GL_VERTEX_SHADER), fs = glCreateShader(GL_FRAGMENT_SHADER), p;
    GLint ok = 0;
    char log[1024];
    glShaderSource(vs, 1, &vs_src, NULL);
    glCompileShader(vs);
    glGetShaderiv(vs, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        glGetShaderInfoLog(vs, sizeof(log), NULL, log);
        LOG("globe: vertex shader: %s", log);
        return 0;
    }
    glShaderSource(fs, 1, &fs_src, NULL);
    glCompileShader(fs);
    glGetShaderiv(fs, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        glGetShaderInfoLog(fs, sizeof(log), NULL, log);
        LOG("globe: fragment shader: %s", log);
        return 0;
    }
    p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    glDeleteShader(vs);
    glDeleteShader(fs);
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        glGetProgramInfoLog(p, sizeof(log), NULL, log);
        LOG("globe: link: %s", log);
        return 0;
    }
    return p;
}

/* A grid of (segs+1)^2 vertices over the unit square, wound clockwise as
 * seen from outside the sphere. */
static void make_grid(int k, int segs)
{
    int n = segs + 1, i, j, t = 0;
    float *v = malloc(sizeof(float) * 2 * (size_t)(n * n));
    unsigned short *idx = malloc(sizeof(unsigned short) * 6 * (size_t)(segs * segs));
    for (j = 0; j < n; j++)
        for (i = 0; i < n; i++) {
            v[(j * n + i) * 2] = (float)i / segs;
            v[(j * n + i) * 2 + 1] = (float)j / segs;
        }
    for (j = 0; j < segs; j++)
        for (i = 0; i < segs; i++) {
            unsigned short a = (unsigned short)(j * n + i), b = (unsigned short)(a + 1);
            unsigned short c = (unsigned short)(a + n), d = (unsigned short)(c + 1);
            idx[t++] = a; idx[t++] = b; idx[t++] = c;
            idx[t++] = b; idx[t++] = d; idx[t++] = c;
        }
    glGenVertexArrays(1, &grid_vao[k]);
    glBindVertexArray(grid_vao[k]);
    glGenBuffers(1, &grid_vbo[k]);
    glBindBuffer(GL_ARRAY_BUFFER, grid_vbo[k]);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(sizeof(float) * 2 * (size_t)(n * n)), v,
                 GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void *)0);
    glEnableVertexAttribArray(0);
    glGenBuffers(1, &grid_ibo[k]);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, grid_ibo[k]);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(sizeof(unsigned short) * (size_t)t), idx,
                 GL_STATIC_DRAW);
    grid_n_index[k] = t;
    free(v);
    free(idx);
}

/* ---- places ---- */

typedef struct {
    double lat, lon;
    float size;
    int country_wide;
} gplace;

static gplace *places;
static int n_places;

void earth_set_places(const library *lib)
{
    int i;
    free(places);
    places = calloc((size_t)lib->n_places + 1, sizeof(*places));
    n_places = places ? lib->n_places : 0;
    for (i = 0; i < n_places; i++) {
        int n = lib->places[i].n_stations;
        places[i].lat = lib->places[i].lat;
        places[i].lon = lib->places[i].lon;
        /* Busier places get slightly bigger dots. */
        places[i].size = 1.0f + 0.12f * (float)log2(n > 1 ? n : 1);
        /* A country's Country-wide place (stations with no town): a bit
         * bigger, and its own colour. */
        places[i].country_wide = lib->places[i].country_wide;
        if (places[i].country_wide)
            places[i].size += 0.35f;
    }
}

typedef struct {
    float x, y, lx, ly;
    uint8_t r, g, b, a;
    float ring;
} dot_vertex;

static dot_vertex *dot_verts;
static int dot_cap;

/* ---- setup ---- */

/* Programs, grids and buffers. Called at start and again after Android
 * throws the GL context away. */
static int gl_create(void)
{
    int i;
    const char *ext = (const char *)glGetString(GL_EXTENSIONS);
    have_aniso = ext && strstr(ext, "GL_EXT_texture_filter_anisotropic") != NULL;
    tile_prog = build(TILE_VS, TILE_FS);
    atmo_prog = build(ATMO_VS, ATMO_FS);
    dot_prog = build(DOT_VS, DOT_FS);
    if (!tile_prog || !atmo_prog || !dot_prog)
        return -1;
    tu_vp = glGetUniformLocation(tile_prog, "vp");
    tu_cam = glGetUniformLocation(tile_prog, "cam");
    tu_bounds = glGetUniformLocation(tile_prog, "bounds");
    tu_uvd = glGetUniformLocation(tile_prog, "uvd");
    tu_uvn = glGetUniformLocation(tile_prog, "uvn");
    tu_day = glGetUniformLocation(tile_prog, "day");
    tu_night = glGetUniformLocation(tile_prog, "night");
    tu_use = glGetUniformLocation(tile_prog, "use");
    tu_sun = glGetUniformLocation(tile_prog, "sun");
    tu_allday = glGetUniformLocation(tile_prog, "allday");
    au_inv_right = glGetUniformLocation(atmo_prog, "right");
    au_inv_up = glGetUniformLocation(atmo_prog, "up");
    au_inv_fwd = glGetUniformLocation(atmo_prog, "fwd");
    au_cam = glGetUniformLocation(atmo_prog, "cam");
    au_focal = glGetUniformLocation(atmo_prog, "focal");
    au_size = glGetUniformLocation(atmo_prog, "size");
    au_sun = glGetUniformLocation(atmo_prog, "sun");
    au_allday = glGetUniformLocation(atmo_prog, "allday");
    du_size = glGetUniformLocation(dot_prog, "size");
    make_grid(0, 32); /* big tiles (levels 0-2) need more curve */
    make_grid(1, 16);
    glGenVertexArrays(1, &atmo_vao);
    glGenVertexArrays(1, &dot_vao);
    glBindVertexArray(dot_vao);
    glGenBuffers(1, &dot_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, dot_vbo);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(dot_vertex), (void *)0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(dot_vertex), (void *)(2 * sizeof(float)));
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(dot_vertex),
                          (void *)(4 * sizeof(float)));
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(dot_vertex),
                          (void *)(4 * sizeof(float) + 4));
    for (i = 0; i < 4; i++)
        glEnableVertexAttribArray((GLuint)i);
    glBindVertexArray(0);
    LOG("globe: GL %s, %s%s", (const char *)glGetString(GL_VERSION),
        (const char *)glGetString(GL_RENDERER), have_aniso ? ", anisotropic filtering" : "");
    return 0;
}

static int show_lines = 1;

void earth_show_lines(int on)
{
    show_lines = on != 0;
}

int earth_init(const char *day_path, const char *night_path, const char *lines_path)
{
    int i, l;
    const char *paths[LAYERS];
    if (gl_create() != 0)
        return -1;
    if (lines_path)
        maplines_init(lines_path);
    paths[LAYER_DAY] = day_path;
    paths[LAYER_NIGHT] = night_path;
    for (l = 0; l < LAYERS; l++) {
        if (!paths[l] || open_pack(l, paths[l]) != 0)
            LOG("globe: no %s imagery at %s", l ? "night" : "day", paths[l] ? paths[l] : "-");
        else
            LOG("globe: %s imagery, %d tiles, levels 0-%d", l ? "night" : "day",
                packs[l].n_entries, packs[l].max_level);
        packs[l].n_base = packs[l].n_entries;
    }
    update_max_level();
    if (!packs[LAYER_DAY].entries && !packs[LAYER_NIGHT].entries)
        return 0; /* plain globe */
    qlock = SDL_CreateMutex();
    qcond = SDL_CreateCondition();
    for (i = 0; i < WORKERS; i++)
        workers[i] = SDL_CreateThread(worker, "enso_tiles", NULL);
    return 0;
}

static void start_workers(void)
{
    int i;
    quitting = 0;
    for (i = 0; i < WORKERS; i++)
        workers[i] = SDL_CreateThread(worker, "enso_tiles", NULL);
}

static void stop_workers(void)
{
    int i;
    SDL_LockMutex(qlock);
    quitting = 1;
    SDL_BroadcastCondition(qcond);
    SDL_UnlockMutex(qlock);
    for (i = 0; i < WORKERS; i++)
        if (workers[i])
            SDL_WaitThread(workers[i], NULL);
    memset(workers, 0, sizeof(workers));
}

void earth_set_detail(const char *day_path, const char *night_path)
{
    const char *paths[LAYERS];
    int l;
    if (!qlock)
        return; /* plain globe: no APK packs to add to */
    stop_workers();
    paths[LAYER_DAY] = day_path;
    paths[LAYER_NIGHT] = night_path;
    for (l = 0; l < LAYERS; l++) {
        pack *p = &packs[l];
        p->n_entries = p->n_base; /* drop any detail pack opened before */
        p->n_src = p->n_base ? 1 : 0;
        rebuild_table(p);
        if (p->n_src && paths[l] && SDL_GetPathInfo(paths[l], NULL)) {
            if (open_pack(l, paths[l]) == 0)
                LOG("globe: %s detail, %d tiles, now levels 0-%d", l ? "night" : "day",
                    p->n_entries - p->n_base, p->max_level);
            else
                LOG("globe: could not read %s", paths[l]);
        }
    }
    update_max_level();
    start_workers();
}

void earth_gl_reset(void)
{
    int i;
    /* The old names died with the old context: forget them, don't delete. */
    for (i = 0; i < CACHE_SLOTS; i++) {
        slots[i].tex = 0;
        if (slots[i].state == SLOT_READY)
            slots[i].state = SLOT_EMPTY;
    }
    tile_prog = atmo_prog = dot_prog = 0;
    memset(grid_vao, 0, sizeof(grid_vao));
    memset(grid_vbo, 0, sizeof(grid_vbo));
    memset(grid_ibo, 0, sizeof(grid_ibo));
    atmo_vao = dot_vao = dot_vbo = 0;
    maplines_gl_reset();
    if (gl_create() != 0)
        LOG("globe: could not rebuild after the GL context was lost");
    else
        LOG("globe: rebuilt after the GL context was lost");
}

void earth_trim(void)
{
    int i, n = 0;
    for (i = 0; i < CACHE_SLOTS; i++) {
        slot *c = &slots[i];
        if (c->state == SLOT_READY && key_level(c->key) > 2) {
            glDeleteTextures(1, &c->tex);
            c->tex = 0;
            c->state = SLOT_EMPTY;
            n++;
        }
    }
    LOG("globe: freed %d tiles (about %d MB on the GPU)", n, n * 7 / 5);
}

void earth_set_time(double unix_s)
{
    double lat, lon;
    sun_subsolar(unix_s, &lat, &lon);
    sun_dir = unit_ll(lat, lon);
    sun_lat = lat;
    sun_lon = lon;
}

void earth_set_all_day(int on)
{
    all_day = on != 0;
}

void earth_shutdown(void)
{
    int i, l;
    maplines_shutdown();
    if (qlock) {
        SDL_LockMutex(qlock);
        quitting = 1;
        SDL_BroadcastCondition(qcond);
        SDL_UnlockMutex(qlock);
        for (i = 0; i < WORKERS; i++)
            if (workers[i])
                SDL_WaitThread(workers[i], NULL);
        for (i = 0; i < n_done; i++)
            stbi_image_free(done[i].px);
    }
    for (i = 0; i < CACHE_SLOTS; i++)
        if (slots[i].tex)
            glDeleteTextures(1, &slots[i].tex);
    for (l = 0; l < LAYERS; l++) {
        free(packs[l].entries);
        free(packs[l].table);
    }
    free(places);
    free(dot_verts);
}

/* ---- choosing tiles ---- */

typedef struct {
    int level, x, y;
} tile_ref;

static tile_ref draw_list[MAX_DRAW];
static int n_draw;
/* A tile splits once its texels would be more than lod_k px on screen.
 * 1.2 normally; raised when that would need more tiles than DRAW_BUDGET,
 * as near the poles, where a whole ring of thin tiles is in view and the
 * cache would otherwise thrash (tiles popping in and out). */
static double lod_k = 1.2;
static double vis_angle; /* radians from the nadir that can be on screen */
static earth_camera cur_cam;
static frame cur_frame;

static double clamp(double v, double lo, double hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

/* Great-circle angle (radians) between a point and a lat/lon. */
static double angle_to(double plat, double plon, double lat, double lon)
{
    return acos(clamp(sin(plat * DEG) * sin(lat * DEG) +
                          cos(plat * DEG) * cos(lat * DEG) * cos((lon - plon) * DEG),
                      -1.0, 1.0));
}

/* The nearest point to P on the meridian lon, between lat1 and lat0: its
 * ends, or where the great circle through P meets the meridian at right
 * angles, at latitude atan2(sin plat, cos plat cos dl), when that is between
 * them. Far round the globe that point is past the pole, which is why simply
 * clamping P's own latitude was wrong: it judged tiles round the poles as
 * out of view, leaving wedge-shaped holes at the top of the globe. */
static double meridian_angle(double plat, double plon, double lat0, double lat1, double lon)
{
    double dl = (lon - plon) * DEG, best, a;
    double f = atan2(sin(plat * DEG), cos(plat * DEG) * cos(dl)) / DEG;
    best = angle_to(plat, plon, lat0, lon);
    a = angle_to(plat, plon, lat1, lon);
    if (a < best)
        best = a;
    if (f > lat1 && f < lat0) {
        a = angle_to(plat, plon, f, lon);
        if (a < best)
            best = a;
    }
    return best;
}

/* Great-circle angle (radians) from P (the camera's nadir, or the sun) to
 * the nearest point of a lat/lon box: 0 inside it, otherwise the nearest
 * point of its edges. */
static double box_angle_from(double plat, double plon, double lat0, double lat1, double lon0,
                             double lon1)
{
    int inside = 0;
    double best, a;
    double d = fmod(fmod(plon - lon0, 360.0) + 360.0, 360.0);
    if (d <= lon1 - lon0) {
        if (plat >= lat1 && plat <= lat0)
            return 0;
        inside = 1; /* within the box's longitudes: straight up or down */
    }
    best = meridian_angle(plat, plon, lat0, lat1, lon0);
    a = meridian_angle(plat, plon, lat0, lat1, lon1);
    if (a < best)
        best = a;
    if (inside) {
        a = angle_to(plat, plon, clamp(plat, lat1, lat0), plon);
        if (a < best)
            best = a;
    }
    return best;
}

static double box_angle(double lat0, double lat1, double lon0, double lon1)
{
    return box_angle_from(cur_cam.lat, cur_cam.lon, lat0, lat1, lon0, lon1);
}

/* Whether any of a lat/lon box can be on screen (for the map lines). */
static int box_visible(double north, double south, double west, double east)
{
    return box_angle(north, south, west, east) <= vis_angle + fmin(0.02, vis_angle * 0.2 + 0.0002);
}

static void select_tiles(int level, int x, int y)
{
    double dlon = 360.0 / (2 << level), dlat = 180.0 / (1 << level);
    double lon0 = -180.0 + x * dlon, lat0 = 90.0 - y * dlat, lat1 = lat0 - dlat;
    double ang = box_angle(lat0, lat1, lon0, lon0 + dlon), dist, edge, px;

    if (ang > vis_angle + 0.02)
        return;
    if (level < max_level) {
        /* How big the tile's texels are on screen: if one texel would cover
         * more than ~1.2 px, use the children. */
        double near_lat = clamp(cur_cam.lat, lat1, lat0);
        double surf = 2 * EARTH_R * sin(ang / 2);
        dist = sqrt(cur_cam.alt * cur_cam.alt + surf * surf);
        edge = fmax(dlat, dlon * cos(near_lat * DEG)) * DEG * EARTH_R;
        px = edge / dist * cur_frame.focal;
        if (px > TILE_PX * lod_k) {
            select_tiles(level + 1, 2 * x, 2 * y);
            select_tiles(level + 1, 2 * x + 1, 2 * y);
            select_tiles(level + 1, 2 * x, 2 * y + 1);
            select_tiles(level + 1, 2 * x + 1, 2 * y + 1);
            return;
        }
    }
    if (n_draw < MAX_DRAW) {
        draw_list[n_draw].level = level;
        draw_list[n_draw].x = x;
        draw_list[n_draw].y = y;
        n_draw++;
    }
}

/* ---- drawing ---- */

/* The tile itself in one layer, else its nearest loaded ancestor, with the
 * texture offset and scale to use. NULL if nothing is loaded yet. */
static slot *layer_tile(int layer, const tile_ref *t, float uvx[4])
{
    int L = t->level, x = t->x, y = t->y;
    slot *s = NULL;
    uvx[0] = uvx[1] = 0;
    uvx[2] = uvx[3] = 1;
    while (L >= 0) {
        s = want(layer, L, x, y);
        if (s)
            break;
        L--;
        x >>= 1;
        y >>= 1;
    }
    if (s && L < t->level) {
        int dl = t->level - L, m = (1 << dl) - 1;
        float sc = 1.0f / (float)(1 << dl);
        uvx[0] = (float)(t->x & m) * sc;
        uvx[1] = (float)(t->y & m) * sc;
        uvx[2] = uvx[3] = sc;
    }
    return s;
}

static void draw_tiles(const float vp[16])
{
    int i;
    glUseProgram(tile_prog);
    glUniformMatrix4fv(tu_vp, 1, GL_FALSE, vp);
    glUniform3f(tu_cam, (float)cur_frame.pos.x, (float)cur_frame.pos.y, (float)cur_frame.pos.z);
    glUniform3f(tu_sun, (float)sun_dir.x, (float)sun_dir.y, (float)sun_dir.z);
    glUniform1f(tu_allday, all_day ? 1.0f : 0.0f);
    glUniform1i(tu_day, 0);
    glUniform1i(tu_night, 1);
    for (i = 0; i < n_draw; i++) {
        const tile_ref *t = &draw_list[i];
        double dlon = 360.0 / (2 << t->level), dlat = 180.0 / (1 << t->level);
        double lon0 = -180.0 + t->x * dlon, lat0 = 90.0 - t->y * dlat;
        int k = t->level <= 2 ? 0 : 1, use_day = 1, use_night = 1;
        float uvd[4] = { 0, 0, 1, 1 }, uvn[4] = { 0, 0, 1, 1 };
        slot *sd = NULL, *sn = NULL;
        /* Only the layers this tile can show: a tile wholly in daylight
         * needs no night imagery, and the other way round (with room for
         * the twilight band). */
        if (all_day) {
            use_night = 0; /* no city lights to load */
        } else {
            double near = box_angle_from(sun_lat, sun_lon, lat0, lat0 - dlat, lon0, lon0 + dlon);
            double span = sqrt(dlat * dlat + dlon * dlon) * DEG;
            if (near + span < (90.0 - 8.0) * DEG)
                use_night = 0;
            else if (near > (90.0 + 8.0) * DEG)
                use_day = 0;
        }
        if (use_day)
            sd = layer_tile(LAYER_DAY, t, uvd);
        if (use_night)
            sn = layer_tile(LAYER_NIGHT, t, uvn);
        glUniform4f(tu_bounds, (float)lon0, (float)lat0, (float)dlon, (float)dlat);
        glUniform4fv(tu_uvd, 1, uvd);
        glUniform4fv(tu_uvn, 1, uvn);
        glUniform2i(tu_use, use_day ? (sd ? 1 : 0) : -1, use_night ? (sn ? 1 : 0) : -1);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, sn ? sn->tex : 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sd ? sd->tex : 0);
        glBindVertexArray(grid_vao[k]);
        glDrawElements(GL_TRIANGLES, grid_n_index[k], GL_UNSIGNED_SHORT, (void *)0);
    }
}

static void add_dot(int *n, float x, float y, float r, unsigned rgba, float ring)
{
    static const float corners[6][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 },
                                         { -1, -1 }, { 1, 1 }, { -1, 1 } };
    int k;
    if (*n + 6 > dot_cap) {
        int cap = dot_cap ? dot_cap * 2 : 6 * 4096;
        dot_vertex *nv = realloc(dot_verts, sizeof(dot_vertex) * (size_t)cap);
        if (!nv)
            return;
        dot_verts = nv;
        dot_cap = cap;
    }
    for (k = 0; k < 6; k++) {
        dot_vertex *v = &dot_verts[(*n)++];
        v->x = x + corners[k][0] * r;
        v->y = y + corners[k][1] * r;
        v->lx = corners[k][0];
        v->ly = corners[k][1];
        v->r = (uint8_t)(rgba >> 24);
        v->g = (uint8_t)(rgba >> 16);
        v->b = (uint8_t)(rgba >> 8);
        v->a = (uint8_t)rgba;
        v->ring = ring;
    }
}

static void draw_dots(int w, int h, float dot_scale, int candidate, int playing,
                      double progress)
{
    int i, k, n = 0;
    double r2 = EARTH_R * EARTH_R;
    /* Dots shrink a little when the whole Earth is in view. */
    /* dot_scale is the screen density (px per dp); 0.75 dp a unit keeps
     * Europe readable on a phone held in portrait. */
    float base = 0.75f * dot_scale *
                 (float)clamp(2.2 + 1.6 * (1.0 - cur_cam.alt / 20000.0), 2.0, 3.8);

    /* Town dots first, Country-wide dots on top of them. */
    for (k = 0; k < 2 * n_places; k++) {
        int i = k % n_places;
        vec3 p;
        double sx, sy;
        if (places[i].country_wide != (k >= n_places))
            continue;
        p = scale3(unit_ll(places[i].lat, places[i].lon), EARTH_R);
        if (dot3(p, cur_frame.pos) <= r2)
            continue; /* behind the horizon */
        if (!to_screen(&cur_frame, sub3(p, cur_frame.pos), &sx, &sy))
            continue;
        if (sx < -10 || sy < -10 || sx > w + 10 || sy > h + 10)
            continue;
        add_dot(&n, (float)sx, (float)sy, base * places[i].size,
                i == playing ? 0x6FE06FFFu : places[i].country_wide ? 0x5EC8FFFFu : 0xF2A541FFu,
                0);
    }
    /* Rings on top of every dot. */
    for (i = 0; i < 2; i++) {
        int p = i == 0 ? candidate : playing;
        double sx, sy;
        if (p < 0 || p >= n_places || (i == 0 && candidate == playing))
            continue;
        if (earth_project(&cur_cam, w, h, places[p].lat, places[p].lon, &sx, &sy))
            add_dot(&n, (float)sx, (float)sy, base * 3.2f, 0xFFFFFFFFu, 1);
    }
    /* The crosshair in the middle, its alpha carrying the dwell progress. */
    {
        int a = (int)lround(clamp(progress, 0.0, 1.0) * 255.0);
        add_dot(&n, w / 2.0f, h / 2.0f, 15.0f * dot_scale, 0xFFFFFF00u | (unsigned)a, 2);
    }
    if (!n)
        return;
    glUseProgram(dot_prog);
    glUniform2f(du_size, (float)w, (float)h);
    glBindVertexArray(dot_vao);
    glBindBuffer(GL_ARRAY_BUFFER, dot_vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(sizeof(dot_vertex) * (size_t)n), dot_verts,
                 GL_STREAM_DRAW);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glDrawArrays(GL_TRIANGLES, 0, n);
}

void earth_render(const earth_camera *cam, int w, int h, float dot_scale, int candidate,
                  int playing, double progress)
{
    float vp[16];
    double horizon;

    cur_cam = *cam;
    make_frame(cam, w, h, &cur_frame);
    view_proj(&cur_frame, vp);

    /* What can be on screen: inside the horizon, and inside the view's
     * corners when close to the ground. */
    horizon = acos(EARTH_R / (EARTH_R + cam->alt));
    {
        double corner = atan(sqrt((double)w * w + (double)h * h) / 2 / cur_frame.focal);
        double k = (EARTH_R + cam->alt) / EARTH_R * sin(corner);
        vis_angle = k < 1.0 ? asin(k) - corner : horizon;
        if (vis_angle > horizon)
            vis_angle = horizon;
    }
    for (lod_k = 1.2;; lod_k *= 1.4) {
        n_draw = 0;
        select_tiles(0, 0, 0);
        select_tiles(0, 1, 0);
        if (n_draw <= DRAW_BUDGET || lod_k > 20)
            break;
    }

    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);

    /* Atmosphere first; the Earth covers its middle. */
    glUseProgram(atmo_prog);
    glUniform3f(au_inv_right, (float)cur_frame.right.x, (float)cur_frame.right.y,
                (float)cur_frame.right.z);
    glUniform3f(au_inv_up, (float)cur_frame.up.x, (float)cur_frame.up.y, (float)cur_frame.up.z);
    glUniform3f(au_inv_fwd, (float)cur_frame.fwd.x, (float)cur_frame.fwd.y,
                (float)cur_frame.fwd.z);
    glUniform3f(au_cam, (float)cur_frame.pos.x, (float)cur_frame.pos.y, (float)cur_frame.pos.z);
    glUniform1f(au_focal, (float)cur_frame.focal);
    glUniform2f(au_size, (float)w, (float)h);
    glUniform3f(au_sun, (float)sun_dir.x, (float)sun_dir.y, (float)sun_dir.z);
    glUniform1f(au_allday, all_day ? 1.0f : 0.0f);
    glBindVertexArray(atmo_vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    glEnable(GL_CULL_FACE);
    glFrontFace(GL_CW);
    glCullFace(GL_BACK);
    draw_tiles(vp);
    glDisable(GL_CULL_FACE);

    if (show_lines) {
        maplines_view v = { vp, { cur_frame.pos.x, cur_frame.pos.y, cur_frame.pos.z }, w, h,
                            cam->alt / cur_frame.focal, dot_scale, box_visible };
        maplines_draw(&v);
    }

    draw_dots(w, h, dot_scale, candidate, playing, progress);
    glBindVertexArray(0);
}

/* ---- picking ---- */

int earth_project(const earth_camera *cam, int w, int h, double lat, double lon, double *sx,
                  double *sy)
{
    frame f;
    vec3 p = scale3(unit_ll(lat, lon), EARTH_R);
    make_frame(cam, w, h, &f);
    if (dot3(p, f.pos) <= EARTH_R * EARTH_R)
        return 0;
    return to_screen(&f, sub3(p, f.pos), sx, sy);
}

int earth_unproject(const earth_camera *cam, int w, int h, double sx, double sy, double *lat,
                    double *lon)
{
    frame f;
    vec3 d, hit;
    double b, c, disc, t;
    make_frame(cam, w, h, &f);
    d = norm3(v3(f.fwd.x * f.focal + f.right.x * (sx - w / 2.0) - f.up.x * (sy - h / 2.0),
                 f.fwd.y * f.focal + f.right.y * (sx - w / 2.0) - f.up.y * (sy - h / 2.0),
                 f.fwd.z * f.focal + f.right.z * (sx - w / 2.0) - f.up.z * (sy - h / 2.0)));
    b = dot3(f.pos, d);
    c = dot3(f.pos, f.pos) - EARTH_R * EARTH_R;
    disc = b * b - c;
    if (disc < 0)
        return 0;
    t = -b - sqrt(disc);
    if (t < 0)
        return 0;
    hit = norm3(v3(f.pos.x + d.x * t, f.pos.y + d.y * t, f.pos.z + d.z * t));
    *lat = asin(clamp(hit.y, -1, 1)) / DEG;
    *lon = atan2(hit.x, hit.z) / DEG;
    return 1;
}

int earth_pick(const earth_camera *cam, int w, int h, double sx, double sy, double max_px)
{
    frame f;
    int i, best = -1;
    double best_d2 = max_px * max_px;
    make_frame(cam, w, h, &f);
    for (i = 0; i < n_places; i++) {
        vec3 p = scale3(unit_ll(places[i].lat, places[i].lon), EARTH_R);
        double px, py, d2;
        if (dot3(p, f.pos) <= EARTH_R * EARTH_R)
            continue;
        if (!to_screen(&f, sub3(p, f.pos), &px, &py))
            continue;
        d2 = (px - sx) * (px - sx) + (py - sy) * (py - sy);
        if (d2 < best_d2) {
            best_d2 = d2;
            best = i;
        }
    }
    return best;
}

double earth_deg_per_px(const earth_camera *cam, int short_side)
{
    double focal = short_side / (2.0 * tan(FOV_DEG * DEG / 2));
    /* At the centre the ground is `alt` away and seen square on. */
    return cam->alt / focal / EARTH_R / DEG;
}

int earth_drawn(void)
{
    int i, lv[8] = { 0 }, ly[2] = { 0 }, nq, nd;
    if (qlock) {
        SDL_LockMutex(qlock);
        nq = n_queue;
        nd = n_done;
        SDL_UnlockMutex(qlock);
        for (i = 0; i < CACHE_SLOTS; i++)
            if (slots[i].state == SLOT_LOADING) {
                lv[key_level(slots[i].key) & 7]++;
                ly[key_layer(slots[i].key) & 1]++;
            }
        LOG("tiles: queue %d, decoded %d, loading by level %d %d %d %d %d %d %d, day %d night %d",
            nq, nd, lv[0], lv[1], lv[2], lv[3], lv[4], lv[5], lv[6], ly[0], ly[1]);
    }
    return n_draw;
}
