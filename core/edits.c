#include "edits.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "text.h"

#define N_FIELDS 9
#define FILE_LABEL "edits.txt"

static const char HEADER[] =
    "# Ens\xC5\x8D Radio: your changes to stations, matched by stream address. The app\n"
    "# writes this file when you edit a station; a new station list keeps them.\n"
    "# Fields: Stream URL | Name | English name | Genre | Website | Town | Country |\n"
    "#         Latitude | Longitude\n"
    "# An empty field keeps the station's own value. A town needs its latitude and\n"
    "# longitude (decimal degrees; south and west are minus).\n";

void edits_init(edit_list *e)
{
    memset(e, 0, sizeof(*e));
    strmap_init(&e->index);
}

static void edit_free(station_edit *ed)
{
    free(ed->url);
    free(ed->name);
    free(ed->english);
    free(ed->genre);
    free(ed->website);
    free(ed->city);
    free(ed->country);
    memset(ed, 0, sizeof(*ed));
}

void edits_free(edit_list *e)
{
    int i;
    for (i = 0; i < e->count; i++)
        edit_free(&e->items[i]);
    free(e->items);
    strmap_free(&e->index);
    memset(e, 0, sizeof(*e));
    strmap_init(&e->index);
}

static int empty(const char *s)
{
    return !s || !*s;
}

static int edit_is_empty(const station_edit *ed)
{
    return empty(ed->name) && empty(ed->english) && empty(ed->genre) && empty(ed->website) &&
           !ed->has_pos;
}

const station_edit *edits_find(const edit_list *e, const char *url)
{
    int i;
    if (!url || !strmap_get(&e->index, url, &i) || i < 0 || i >= e->count)
        return NULL;
    return e->items[i].url ? &e->items[i] : NULL;
}

/* A field as stored: trimmed, no '|' or line breaks. */
static char *clean_dup(const char *s)
{
    char *d, *t;
    size_t i;
    if (!s)
        s = "";
    d = text_dup(s);
    if (!d)
        return NULL;
    for (i = 0; d[i]; i++)
        if (d[i] == '|' || d[i] == '\n' || d[i] == '\r' || d[i] == '\t')
            d[i] = ' ';
    t = text_trim_dup(d, strlen(d));
    free(d);
    return t;
}

int edits_set(edit_list *e, const station_edit *ed)
{
    station_edit c;
    int i;
    memset(&c, 0, sizeof(c));
    if (empty(ed->url))
        return 0;
    c.url = clean_dup(ed->url);
    c.name = clean_dup(ed->name);
    c.english = clean_dup(ed->english);
    c.genre = clean_dup(ed->genre);
    c.website = clean_dup(ed->website);
    c.city = clean_dup(ed->city);
    c.country = clean_dup(ed->country);
    if (!c.url || !c.name || !c.english || !c.genre || !c.website || !c.city || !c.country) {
        edit_free(&c);
        return -1;
    }
    c.has_pos = ed->has_pos && *c.city;
    c.lat = ed->lat;
    c.lon = ed->lon;
    if (strmap_get(&e->index, c.url, &i) && i >= 0 && i < e->count && e->items[i].url) {
        edit_free(&e->items[i]);
        if (edit_is_empty(&c)) {
            edit_free(&c); /* the slot stays, empty; formatting skips it */
            return 0;
        }
        e->items[i] = c;
        return 0;
    }
    if (edit_is_empty(&c)) {
        edit_free(&c);
        return 0;
    }
    if (e->count == e->cap) {
        int ncap = e->cap ? e->cap * 2 : 16;
        station_edit *n = realloc(e->items, (size_t)ncap * sizeof(*n));
        if (!n) {
            edit_free(&c);
            return -1;
        }
        e->items = n;
        e->cap = ncap;
    }
    if (strmap_put(&e->index, c.url, e->count) != 0) {
        edit_free(&c);
        return -1;
    }
    e->items[e->count++] = c;
    return 0;
}

static int parse_coord(const char *s, double lo, double hi, double *out)
{
    char buf[64], *end;
    size_t i, n = strlen(s);
    double v;
    if (!n || n >= sizeof(buf))
        return 0;
    for (i = 0; i <= n; i++)
        buf[i] = s[i] == ',' ? '.' : s[i];
    v = strtod(buf, &end);
    if (end == buf || *end || isnan(v) || v < lo || v > hi)
        return 0;
    *out = v;
    return 1;
}

int edits_parse(edit_list *e, const char *text, size_t len, load_report *rep)
{
    line_iter it;
    const char *line;
    size_t n;
    line_iter_init(&it, text, len);
    while (line_iter_next(&it, &line, &n)) {
        char *f[N_FIELDS];
        size_t start = 0, pos;
        int nf = 0, i, rc = 0;
        station_edit ed;
        while (n && (line[0] == ' ' || line[0] == '\t')) {
            line++;
            n--;
        }
        if (!n || line[0] == '#')
            continue;
        memset(f, 0, sizeof(f));
        for (pos = 0; pos <= n; pos++) {
            if (pos == n || line[pos] == '|') {
                if (nf < N_FIELDS)
                    f[nf] = text_trim_dup(line + start, pos - start);
                nf++;
                start = pos + 1;
            }
        }
        for (i = 0; i < N_FIELDS && i < nf; i++)
            if (!f[i])
                rc = -1;
        if (rc == 0 && (nf > N_FIELDS || !text_is_http_url(f[0]))) {
            if (rep)
                report_add(rep, 1, FILE_LABEL, it.line,
                           nf > N_FIELDS ? "more than %d fields" : "no stream URL first",
                           N_FIELDS);
            for (i = 0; i < N_FIELDS; i++)
                free(f[i]);
            continue;
        }
        memset(&ed, 0, sizeof(ed));
        if (rc == 0) {
            ed.url = f[0];
            ed.name = f[1];
            ed.english = f[2];
            ed.genre = f[3];
            ed.website = f[4];
            ed.city = f[5];
            ed.country = f[6];
            if (!empty(f[5]) && f[7] && f[8] && parse_coord(f[7], -90, 90, &ed.lat) &&
                parse_coord(f[8], -180, 180, &ed.lon))
                ed.has_pos = 1;
            else if (!empty(f[5]) && rep)
                report_add(rep, 1, FILE_LABEL, it.line,
                           "a town needs a latitude and longitude; town left out");
            rc = edits_set(e, &ed);
        }
        for (i = 0; i < N_FIELDS; i++)
            free(f[i]);
        if (rc != 0)
            return -1;
    }
    return e->count;
}

/* Appends to a growing buffer. */
typedef struct {
    char *p;
    size_t n, cap;
    int oom;
} buf;

static void put(buf *b, const char *s)
{
    size_t k = strlen(s);
    if (b->oom)
        return;
    if (b->n + k + 1 > b->cap) {
        size_t nc = b->cap ? b->cap * 2 : 1024;
        char *np;
        while (nc < b->n + k + 1)
            nc *= 2;
        np = realloc(b->p, nc);
        if (!np) {
            b->oom = 1;
            return;
        }
        b->p = np;
        b->cap = nc;
    }
    memcpy(b->p + b->n, s, k + 1);
    b->n += k;
}

char *edits_format(const edit_list *e, size_t *len)
{
    buf b = { NULL, 0, 0, 0 };
    int i;
    put(&b, HEADER);
    for (i = 0; i < e->count; i++) {
        const station_edit *ed = &e->items[i];
        char num[40];
        if (!ed->url)
            continue;
        put(&b, ed->url);
        put(&b, " | ");
        put(&b, ed->name);
        put(&b, " | ");
        put(&b, ed->english);
        put(&b, " | ");
        put(&b, ed->genre);
        put(&b, " | ");
        put(&b, ed->website);
        if (ed->has_pos) {
            put(&b, " | ");
            put(&b, ed->city);
            put(&b, " | ");
            put(&b, ed->country);
            snprintf(num, sizeof(num), " | %.4f | %.4f", ed->lat, ed->lon);
            put(&b, num);
        }
        put(&b, "\n");
    }
    if (b.oom) {
        free(b.p);
        return NULL;
    }
    if (len)
        *len = b.n;
    return b.p;
}

/* U+00B7 MIDDLE DOT between the names. */
#define BOTH_SEP " \xC2\xB7 "

char *edits_display_name(const char *name, const char *english, int names)
{
    size_t a, b;
    char *s;
    if (empty(english) || names == NAMES_ORIGINAL)
        return text_dup(name ? name : "");
    if (names == NAMES_ENGLISH || empty(name) || !strcmp(name, english))
        return text_dup(english);
    a = strlen(name);
    b = strlen(english);
    s = malloc(a + b + sizeof(BOTH_SEP));
    if (!s)
        return NULL;
    memcpy(s, name, a);
    memcpy(s + a, BOTH_SEP, sizeof(BOTH_SEP) - 1);
    memcpy(s + a + sizeof(BOTH_SEP) - 1, english, b + 1);
    return s;
}

/* Notes with the "web:" word replaced by (or set to) web:site. */
static char *notes_with_site(const char *notes, const char *site)
{
    buf b = { NULL, 0, 0, 0 };
    const char *p = notes;
    put(&b, "");
    while (*p) {
        const char *w;
        size_t k;
        while (*p == ' ')
            p++;
        w = p;
        while (*p && *p != ' ')
            p++;
        k = (size_t)(p - w);
        if (!k || (k >= 4 && !strncmp(w, "web:", 4)))
            continue;
        if (b.n)
            put(&b, " ");
        if (!b.oom) {
            char *word = text_ndup(w, k);
            if (!word)
                b.oom = 1;
            else {
                put(&b, word);
                free(word);
            }
        }
    }
    if (b.n)
        put(&b, " ");
    put(&b, "web:");
    put(&b, site);
    if (b.oom) {
        free(b.p);
        return NULL;
    }
    return b.p;
}

int edits_apply(const edit_list *e, station_list *l, int names)
{
    int i, changed = 0;
    for (i = 0; i < l->count; i++) {
        station *s = &l->items[i];
        const station_edit *ed = edits_find(e, s->url);
        char *disp, *key, *own, *other;
        if (!ed)
            continue;
        if (!empty(ed->name) && station_set(&s->name, ed->name))
            return -1;
        if (station_set(&s->own_name, s->name) ||
            station_set(&s->english, ed->english ? ed->english : ""))
            return -1;
        if (!empty(ed->genre) && station_set(&s->genre, ed->genre))
            return -1;
        if (!empty(ed->website)) {
            char *n = notes_with_site(s->notes, ed->website);
            if (!n || station_set(&s->notes, n)) {
                free(n);
                return -1;
            }
            free(n);
        }
        if (ed->has_pos) {
            if (station_set(&s->city, ed->city) ||
                station_set(&s->country, ed->country ? ed->country : ""))
                return -1;
            s->lat = ed->lat;
            s->lon = ed->lon;
            s->has_coords = 1;
        }
        disp = edits_display_name(s->own_name, s->english, names);
        if (!disp || station_set(&s->name, disp)) {
            free(disp);
            return -1;
        }
        free(disp);
        /* Sorted by the name shown; found by either name. */
        own = text_fold(s->name);
        other = text_fold(empty(s->english) ? "" : (names == NAMES_ENGLISH ? s->own_name
                                                                            : s->english));
        if (!own || !other) {
            free(own);
            free(other);
            return -1;
        }
        key = malloc(strlen(own) + strlen(other) + 2);
        if (!key) {
            free(own);
            free(other);
            return -1;
        }
        strcpy(key, own);
        if (*other && !strstr(own, other)) {
            strcat(key, " ");
            strcat(key, other);
        }
        free(own);
        free(other);
        free(s->sort_key);
        s->sort_key = key;
        changed++;
    }
    return changed;
}
