/* See maplabels.h. Which names show, and where, follows the Linux app's
 * maplabels.c; the drawing is Android's. */
#include "maplabels.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <GLES3/gl3.h>
#include <SDL3/SDL.h>

#include "bridge.h"
#include "log.h"
#include "placenames.h"

#define NAMES_MAX_BYTES (16u * 1024 * 1024)
#define MAX_CANDIDATES 600
#define MAX_LABELS 90
#define STICKY_ZOOM 0.6f /* a name already shown keeps its spot this much longer */
#define PAD_DP 3.0f      /* kept free around a name */
#define TEX_SLOTS 384    /* names kept as textures: about 14 MB on the GPU */
#define NEW_PER_FRAME 10 /* names drawn by Android per frame: the rest come next frame */

typedef struct {
    float *v; /* unit vectors, 3 per name */
    unsigned char *shown;
    int *of_place; /* library place -> its name, or -1 */
    int n_places;
} name_state;

typedef struct {
    int name; /* index into names, or -1: free */
    GLuint tex;
    int w, h;
    unsigned used; /* the frame it was last drawn in */
} tex_slot;

typedef struct {
    int i;
    float rank;
    float x, y; /* px, on screen */
} candidate_label;

typedef struct {
    float x, y, w, h;
} box;

static placenames names;
static name_state st;
static tex_slot slots[TEX_SLOTS];
static int *slot_of; /* name -> its slot, or -1 */
static unsigned frame_no;
static GLuint prog, vao, vbo, white;
static GLint u_size, u_tint, u_tex;

static const char *LABEL_VS =
    "#version 300 es\n"
    "precision highp float;\n"
    "layout(location = 0) in vec2 pos;\n" /* px */
    "layout(location = 1) in vec2 uv;\n"
    "uniform vec2 size;\n"
    "out vec2 v_uv;\n"
    "void main() {\n"
    "    v_uv = uv;\n"
    "    gl_Position = vec4(pos.x / size.x * 2.0 - 1.0, 1.0 - pos.y / size.y * 2.0, 0.0, 1.0);\n"
    "}\n";

static const char *LABEL_FS =
    "#version 300 es\n"
    "precision mediump float;\n"
    "in vec2 v_uv;\n"
    "uniform sampler2D tex;\n"
    "uniform vec4 tint;\n" /* premultiplied */
    "out vec4 frag;\n"
    "void main() {\n"
    "    frag = texture(tex, v_uv) * tint;\n"
    "}\n";

static GLuint build(void)
{
    GLuint vs = glCreateShader(GL_VERTEX_SHADER), fs = glCreateShader(GL_FRAGMENT_SHADER), p;
    GLint ok = 0;
    glShaderSource(vs, 1, &LABEL_VS, NULL);
    glCompileShader(vs);
    glGetShaderiv(vs, GL_COMPILE_STATUS, &ok);
    if (ok) {
        glShaderSource(fs, 1, &LABEL_FS, NULL);
        glCompileShader(fs);
        glGetShaderiv(fs, GL_COMPILE_STATUS, &ok);
    }
    if (!ok) {
        LOG("globe: the place names' shaders didn't compile");
        glDeleteShader(vs);
        glDeleteShader(fs);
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
        LOG("globe: the place names' shaders didn't link");
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

static void gl_create(void)
{
    static const unsigned char px[4] = { 255, 255, 255, 255 };
    prog = build();
    if (!prog)
        return;
    u_size = glGetUniformLocation(prog, "size");
    u_tint = glGetUniformLocation(prog, "tint");
    u_tex = glGetUniformLocation(prog, "tex");
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 16, NULL, GL_STREAM_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void *)0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void *)(2 * sizeof(float)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
    glGenTextures(1, &white);
    glBindTexture(GL_TEXTURE_2D, white);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

/* Forgets every texture; del: delete them too (the context is still
 * there). */
static void clear_slots(int del)
{
    int i;
    for (i = 0; i < TEX_SLOTS; i++) {
        if (del && slots[i].tex)
            glDeleteTextures(1, &slots[i].tex);
        slots[i].tex = 0;
        slots[i].name = -1;
    }
    if (slot_of)
        for (i = 0; i < names.n; i++)
            slot_of[i] = -1;
}

static void forget_state(void)
{
    free(st.v);
    free(st.shown);
    free(st.of_place);
    memset(&st, 0, sizeof(st));
}

/* The names' positions as unit vectors, the way earth.c has them. */
static void make_state(int n_places)
{
    int i;
    forget_state();
    free(slot_of);
    slot_of = malloc(sizeof(int) * ((size_t)names.n + 1));
    st.of_place = malloc(sizeof(int) * ((size_t)n_places + 1));
    st.v = malloc(sizeof(float) * 3 * ((size_t)names.n + 1));
    st.shown = calloc((size_t)names.n + 1, 1);
    if (!st.v || !st.shown || !st.of_place || !slot_of) {
        forget_state();
        return;
    }
    st.n_places = n_places;
    for (i = 0; i < n_places; i++)
        st.of_place[i] = -1;
    for (i = 0; i < names.n; i++) {
        double la = names.items[i].lat * 0.017453292519943295;
        double lo = names.items[i].lon * 0.017453292519943295;
        st.v[i * 3] = (float)(cos(la) * sin(lo));
        st.v[i * 3 + 1] = (float)sin(la);
        st.v[i * 3 + 2] = (float)(cos(la) * cos(lo));
        if (names.items[i].place >= 0 && names.items[i].place < n_places)
            st.of_place[names.items[i].place] = i;
    }
    /* Name indices have changed. */
    clear_slots(1);
}

int maplabels_init(const char *path)
{
    size_t len = 0;
    char *buf = SDL_LoadFile(path, &len);
    placenames_init(&names);
    if (!buf || len > NAMES_MAX_BYTES) {
        LOG("globe: no place names at %s", path);
        SDL_free(buf);
        return -1;
    }
    if (placenames_parse(&names, buf, len) < 0)
        LOG("globe: out of memory reading the place names");
    SDL_free(buf);
    LOG("globe: %d place names", names.n);
    gl_create();
    make_state(0);
    return 0;
}

void maplabels_shutdown(void)
{
    clear_slots(1);
    if (vbo)
        glDeleteBuffers(1, &vbo);
    if (vao)
        glDeleteVertexArrays(1, &vao);
    if (white)
        glDeleteTextures(1, &white);
    if (prog)
        glDeleteProgram(prog);
    vbo = vao = white = prog = 0;
    forget_state();
    free(slot_of);
    slot_of = NULL;
    placenames_free(&names);
}

void maplabels_gl_reset(void)
{
    clear_slots(0);
    vbo = vao = white = prog = 0;
    if (names.n)
        gl_create();
}

void maplabels_set_library(const library *lib)
{
    if (!names.n)
        return;
    if (placenames_set_library(&names, lib) != 0)
        LOG("globe: out of memory matching place names");
    make_state(lib->n_places);
}

static int by_rank(const void *a, const void *b)
{
    const candidate_label *x = a, *y = b;
    if (x->rank != y->rank)
        return x->rank < y->rank ? -1 : 1;
    return (x->i > y->i) - (x->i < y->i);
}

static int overlaps(const box *a, const box *b)
{
    return a->x < b->x + b->w && b->x < a->x + a->w && a->y < b->y + b->h && b->y < a->y + a->h;
}

/* A name's texture: from the cache, or drawn now if *budget allows. */
static tex_slot *texture_for(int i, int *budget)
{
    int k, best = -1;
    unsigned char *px;
    int w, h;
    tex_slot *s;
    if (slot_of[i] >= 0)
        return &slots[slot_of[i]];
    if (*budget <= 0 || !names.items[i].name || !names.items[i].name[0])
        return NULL;
    (*budget)--;
    /* A free slot, else the one unused longest (never one drawn this frame). */
    for (k = 0; k < TEX_SLOTS; k++) {
        if (slots[k].name < 0) {
            best = k;
            break;
        }
        if (slots[k].used != frame_no && (best < 0 || slots[k].used < slots[best].used))
            best = k;
    }
    if (best < 0)
        return NULL;
    px = bridge_render_label(names.items[i].name, names.items[i].country, &w, &h);
    if (!px)
        return NULL;
    s = &slots[best];
    if (s->name >= 0)
        slot_of[s->name] = -1;
    if (!s->tex)
        glGenTextures(1, &s->tex);
    glBindTexture(GL_TEXTURE_2D, s->tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    free(px);
    s->name = i;
    s->w = w;
    s->h = h;
    slot_of[i] = best;
    return s;
}

static void quad(GLuint tex, float x, float y, float w, float h, float r, float g, float b, float a)
{
    float v[16] = { x, y, 0, 0, x + w, y, 1, 0, x, y + h, 0, 1, x + w, y + h, 1, 1 };
    glBindTexture(GL_TEXTURE_2D, tex);
    glUniform4f(u_tint, r * a, g * a, b * a, a);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(v), v);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void maplabels_draw(const earth_camera *cam, int px_w, int px_h, float density, int skip)
{
    static candidate_label cand[MAX_CANDIDATES];
    static int last[MAX_LABELS], n_last;
    box used[MAX_LABELS + 1];
    int now[MAX_LABELS];
    float placed_x[MAX_LABELS], placed_y[MAX_LABELS];
    tex_slot *placed_t[MAX_LABELS];
    double la = cam->lat * 0.017453292519943295, lo = cam->lon * 0.017453292519943295;
    float cx = (float)(cos(la) * sin(lo)), cy = (float)sin(la), cz = (float)(cos(la) * cos(lo));
    /* Inside the horizon, less a margin: names at the very edge of the
     * disc would be squashed together. */
    float cos_max = (float)(EARTH_R / (EARTH_R + cam->alt)), pad = PAD_DP * density;
    double zoom;
    int i, k, n = 0, n_used = 0, upto, hi, skip_name, budget = NEW_PER_FRAME;

    if (!st.v || !prog || px_w < 1 || px_h < 1)
        return;
    frame_no++;
    cos_max += (1.0f - cos_max) * 0.12f;
    {
        /* And inside the view's corners, when those are closer (the same
         * sum as earth_render's). */
        int side = px_w < px_h ? px_w : px_h;
        double km_px = earth_deg_per_px(cam, side) * 111.195;
        double corner = atan(sqrt((double)px_w * px_w + (double)px_h * px_h) / 2 * km_px / cam->alt);
        double out = (EARTH_R + cam->alt) / EARTH_R * sin(corner);
        if (out < 1.0)
            cos_max = fmaxf(cos_max, (float)cos(asin(out) - corner + 0.0005));
        zoom = placename_zoom(km_px * density);
    }

    /* The names are sorted by zoom level: how many are in at this one. */
    for (upto = 0, hi = names.n; upto < hi;) {
        int mid = upto + (hi - upto) / 2;
        if (names.items[mid].min_zoom <= zoom)
            upto = mid + 1;
        else
            hi = mid;
    }
    /* The place under the ring is named by the interface, below it. The
     * far-away test comes first and reads only st.v: there are 160,000
     * towns. */
    skip_name = skip >= 0 && skip < st.n_places ? st.of_place[skip] : -1;
    for (k = 0; k < upto && n < MAX_CANDIDATES; k++) {
        const placename *e;
        double sx, sy;
        if (k == skip_name)
            continue;
        if (st.v[k * 3] * cx + st.v[k * 3 + 1] * cy + st.v[k * 3 + 2] * cz < cos_max)
            continue;
        e = &names.items[k];
        if (e->max_zoom < zoom)
            continue;
        if (!earth_project(cam, px_w, px_h, e->lat, e->lon, &sx, &sy) || sx < 0 || sy < 0 ||
            sx >= px_w || sy >= px_h)
            continue;
        cand[n].i = k;
        cand[n].rank = e->min_zoom - (st.shown[k] ? STICKY_ZOOM : 0.0f);
        cand[n].x = (float)sx;
        cand[n].y = (float)sy;
        n++;
    }
    qsort(cand, (size_t)n, sizeof(cand[0]), by_rank);

    /* Kept clear: the ring in the middle and the interface's name for the
     * place under it, just below. */
    used[0].x = px_w / 2.0f - 110 * density;
    used[0].y = px_h / 2.0f - 20 * density;
    used[0].w = 220 * density;
    used[0].h = 86 * density;

    for (k = 0; k < n && n_used < MAX_LABELS; k++) {
        const placename *e = &names.items[cand[k].i];
        tex_slot *t = texture_for(cand[k].i, &budget);
        float x, y;
        box b;
        int j;
        if (!t) {
            /* Out of names to draw this frame: wait for the rest rather
             * than let a lesser name take the place for one frame. */
            if (budget <= 0)
                break;
            continue;
        }
        x = e->country ? cand[k].x - t->w / 2.0f : cand[k].x + 7 * density; /* clear of the dot */
        y = cand[k].y - t->h / 2.0f;
        b.x = x - pad;
        b.y = y - pad;
        b.w = t->w + 2 * pad;
        b.h = t->h + 2 * pad;
        if (b.x < 0 || b.y < 0 || b.x + b.w > px_w || b.y + b.h > px_h)
            continue;
        for (j = 0; j <= n_used; j++)
            if (overlaps(&b, &used[j]))
                break;
        if (j <= n_used)
            continue;
        used[n_used + 1] = b;
        t->used = frame_no;
        placed_x[n_used] = floorf(x + 0.5f);
        placed_y[n_used] = floorf(y + 0.5f);
        placed_t[n_used] = t;
        now[n_used++] = cand[k].i;
    }

    if (n_used) {
        glUseProgram(prog);
        glUniform2f(u_size, (float)px_w, (float)px_h);
        glUniform1i(u_tex, 0);
        glActiveTexture(GL_TEXTURE0);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        for (k = 0; k < n_used; k++) {
            const placename *e = &names.items[now[k]];
            if (!e->country && e->place < 0) {
                /* A town without stations: a small mark instead of a dot. */
                float m = floorf(3 * density + 0.5f), c = floorf(1.4f * density + 0.5f);
                float mx = floorf(placed_x[k] - 7 * density + 0.5f), my = floorf(placed_y[k] + placed_t[k]->h / 2.0f + 0.5f);
                quad(white, mx - m / 2, my - m / 2, m, m, 0, 0, 0, 0.63f);
                quad(white, mx - c / 2, my - c / 2, c, c, 1, 1, 1, 1);
            }
            quad(placed_t[k]->tex, placed_x[k], placed_y[k], (float)placed_t[k]->w,
                 (float)placed_t[k]->h, 1, 1, 1, 1);
        }
        glBindVertexArray(0);
    }

    /* (names can have shrunk since: `last` is only used within bounds) */
    for (k = 0; k < n_last; k++)
        if (last[k] < names.n)
            st.shown[last[k]] = 0;
    for (k = 0; k < n_used; k++)
        st.shown[now[k]] = 1;
    memcpy(last, now, sizeof(int) * (size_t)n_used);
    n_last = n_used;
}
