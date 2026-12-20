/* See userfiles.h. Adding and placing as in the Linux app (data.c). */
#include "userfiles.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "app.h"
#include "fs.h"
#include "load_report.h"
#include "log.h"
#include "playlist.h"
#include "station.h"
#include "stations_file.h"

#define ADDED_HEADER "#EXTM3U\n# Stations added in Ensō Radio with \"Add Station by Address\".\n"

static void one_line(char *s)
{
    for (; *s; s++)
        if (*s == '\r' || *s == '\n')
            *s = ' ';
}

int userfiles_add_url(const char *name, const char *url, int play)
{
    char entry[1400], clean[256];
    int rc;
    /* The name goes after a comma on an #EXTINF line: keep it on one line. */
    SDL_strlcpy(clean, name && *name ? name : url, sizeof(clean));
    one_line(clean);
    snprintf(entry, sizeof(entry), "#EXTINF:-1,%s\n%s\n", clean, url);
    app_files_lock();
    fs_mkdir(PATHS.import_dir);
    rc = fs_append(PATHS.added_m3u, entry, ADDED_HEADER);
    app_files_unlock();
    if (rc != 0) {
        LOG("added by address: could not write %s", PATHS.added_m3u);
        return -1;
    }
    LOG("added by address: %s (%s)", url, clean);
    app_request_reload(url, play ? AFTER_RELOAD_PLAY : AFTER_RELOAD_NOTHING);
    return 0;
}

int userfiles_place(const char *name, const char *url, const char *genre, const char *from,
                    const char *town, const char *country, double lat, double lon)
{
    char line[2400], notes[300], n[256], u[1024], g[256], t[256], c[256];
    station s;
    int len, rc;
    SDL_strlcpy(n, name, sizeof(n));
    SDL_strlcpy(u, url, sizeof(u));
    SDL_strlcpy(g, genre, sizeof(g));
    SDL_strlcpy(t, town, sizeof(t));
    SDL_strlcpy(c, country, sizeof(c));
    snprintf(notes, sizeof(notes), "imported from %s", from && *from ? from : "the app");
    memset(&s, 0, sizeof(s));
    s.name = n;
    s.url = u;
    s.genre = g;
    s.city = t;
    s.country = c;
    s.notes = notes;
    s.lat = lat;
    s.lon = lon;
    s.has_coords = 1;
    len = stations_format_line(&s, line, sizeof(line) - 1);
    if (len < 0)
        return -1;
    line[len] = '\n';
    line[len + 1] = '\0';
    app_files_lock();
    rc = fs_append(PATHS.stations, line, STATIONS_EXAMPLE);
    app_files_unlock();
    if (rc != 0) {
        LOG("stations.txt: could not append to %s", PATHS.stations);
        return -1;
    }
    LOG("stations.txt: appended %s", line);
    app_request_reload(url, AFTER_RELOAD_SHOW);
    return 0;
}

/* A file name for import/: the given one's letters, digits, spaces and
 * ".-_", ending in .m3u, .m3u8 or .pls, and not one that is already there. */
static void free_name(const char *want, int pls, char *out, size_t n)
{
    char base[96];
    const char *ext = pls ? ".pls" : ".m3u";
    size_t k = 0, i;
    const char *dot = strrchr(want, '.');
    size_t stop = dot ? (size_t)(dot - want) : strlen(want);
    int tries;
    for (i = 0; i < stop && k + 1 < sizeof(base); i++) {
        unsigned char ch = (unsigned char)want[i];
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') ||
            ch == ' ' || ch == '-' || ch == '_' || ch == '.' || ch >= 0x80)
            base[k++] = (char)ch;
    }
    base[k] = '\0';
    if (!k)
        SDL_strlcpy(base, "opened", sizeof(base));
    if (dot && SDL_strcasecmp(dot, ".m3u8") == 0)
        ext = ".m3u8";
    for (tries = 1; tries < 1000; tries++) {
        char path[1300];
        if (tries == 1)
            snprintf(out, n, "%s%s", base, ext);
        else
            snprintf(out, n, "%s-%d%s", base, tries, ext);
        snprintf(path, sizeof(path), "%s/%s", PATHS.import_dir, out);
        if (!fs_exists(path))
            return;
    }
}

int userfiles_import(const char *file_name, const char *text, size_t len, char *saved, size_t sn)
{
    station_list l;
    load_report rep;
    char path[1300], first[1024] = "";
    int pls, n, rc;
    /* An HLS playlist is one stream cut into pieces, not a list of
     * stations; it only plays from its own address. */
    if (SDL_strcasestr(text, "#EXT-X-")) {
        LOG("open: %s is an HLS stream's playlist, not a station list", file_name);
        return -2;
    }
    /* PLS has a [playlist] section; everything else is read as M3U. */
    pls = SDL_strcasestr(text, "[playlist]") != NULL;
    station_list_init(&l);
    report_init(&rep);
    n = pls ? pls_parse(text, len, file_name, &l, &rep) : m3u_parse(text, len, file_name, &l, &rep);
    if (n > 0)
        SDL_strlcpy(first, l.items[0].url, sizeof(first));
    station_list_free(&l);
    report_free(&rep);
    if (n <= 0) {
        LOG("open: %s has no stations in it", file_name);
        return 0;
    }
    app_files_lock();
    fs_mkdir(PATHS.import_dir);
    free_name(file_name, pls, saved, sn);
    snprintf(path, sizeof(path), "%s/%s", PATHS.import_dir, saved);
    rc = fs_write_file(path, text, len);
    app_files_unlock();
    if (rc != 0)
        return -1;
    LOG("open: saved %s with %d station%s as %s", file_name, n, n == 1 ? "" : "s", path);
    app_request_reload(first, AFTER_RELOAD_PLAY);
    return n;
}

/* ---- edits.txt ---- */

static void copy_str(char **dst, const char *src)
{
    *dst = SDL_strdup(src ? src : "");
}

/* Reads edits.txt into e. Call with the files lock held. */
static void read_edits(edit_list *e)
{
    size_t len = 0;
    char *text = SDL_LoadFile(PATHS.edits, &len);
    edits_init(e);
    if (text) {
        edits_parse(e, text, len, NULL);
        SDL_free(text);
    }
}

int userfiles_get_edit(const char *url, station_edit *ed)
{
    edit_list e;
    const station_edit *f;
    int have = 0;
    memset(ed, 0, sizeof(*ed));
    app_files_lock();
    read_edits(&e);
    f = edits_find(&e, url);
    if (f) {
        copy_str(&ed->url, f->url);
        copy_str(&ed->name, f->name);
        copy_str(&ed->english, f->english);
        copy_str(&ed->genre, f->genre);
        copy_str(&ed->website, f->website);
        copy_str(&ed->city, f->city);
        copy_str(&ed->country, f->country);
        ed->lat = f->lat;
        ed->lon = f->lon;
        ed->has_pos = f->has_pos;
        have = 1;
    }
    edits_free(&e);
    app_files_unlock();
    return have;
}

void userfiles_free_edit(station_edit *ed)
{
    SDL_free(ed->url);
    SDL_free(ed->name);
    SDL_free(ed->english);
    SDL_free(ed->genre);
    SDL_free(ed->website);
    SDL_free(ed->city);
    SDL_free(ed->country);
    memset(ed, 0, sizeof(*ed));
}

int userfiles_edit(const station_edit *ed)
{
    edit_list e;
    char *text;
    size_t len = 0;
    int rc = -1;
    app_files_lock();
    read_edits(&e);
    if (edits_set(&e, ed) == 0 && (text = edits_format(&e, &len)) != NULL) {
        rc = fs_write_file(PATHS.edits, text, len);
        free(text);
    }
    edits_free(&e);
    app_files_unlock();
    if (rc != 0) {
        LOG("edits.txt: could not write %s", PATHS.edits);
        return -1;
    }
    LOG("edits.txt: saved the edit for %s", ed->url);
    app_request_reload(ed->url, AFTER_RELOAD_NOTHING);
    return 0;
}
