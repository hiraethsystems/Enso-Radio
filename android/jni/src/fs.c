/* See fs.h. From the Linux app's fs.c. */
#include "fs.h"

#include <stdio.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "log.h"

fs_paths PATHS;

void fs_set_dir(const char *data)
{
    snprintf(PATHS.data, sizeof(PATHS.data), "%s", data);
    snprintf(PATHS.import_dir, sizeof(PATHS.import_dir), "%simport", data);
    snprintf(PATHS.stations, sizeof(PATHS.stations), "%sstations.txt", data);
    snprintf(PATHS.added_m3u, sizeof(PATHS.added_m3u), "%simport/added-by-url.m3u", data);
    snprintf(PATHS.edits, sizeof(PATHS.edits), "%sedits.txt", data);
}

void fs_mkdir(const char *path)
{
    SDL_CreateDirectory(path);
}

int fs_exists(const char *path)
{
    return SDL_GetPathInfo(path, NULL);
}

int fs_write_file(const char *path, const char *data, size_t len)
{
    char tmp[1100];
    FILE *f;
    int ok;

    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    f = fopen(tmp, "wb");
    if (!f) {
        LOG("fs: cannot write %s", tmp);
        return -1;
    }
    ok = fwrite(data, 1, len, f) == len;
    ok = (fclose(f) == 0) && ok;
    if (!ok || !SDL_RenamePath(tmp, path)) {
        LOG("fs: could not write %s", path);
        SDL_RemovePath(tmp);
        return -1;
    }
    return 0;
}

static int ends_with_newline(const char *path)
{
    FILE *f = fopen(path, "rb");
    int c = '\n';
    if (!f)
        return 1;
    if (fseek(f, -1, SEEK_END) == 0)
        c = fgetc(f);
    fclose(f);
    return c == '\n' || c == EOF;
}

int fs_append(const char *path, const char *text, const char *header)
{
    int exists = fs_exists(path);
    FILE *f;
    int ok = 1;

    if (exists && !ends_with_newline(path)) {
        f = fopen(path, "ab");
        if (!f)
            return -1;
        ok = fputc('\n', f) != EOF;
        fclose(f);
    }
    f = fopen(path, "ab");
    if (!f) {
        LOG("fs: cannot append to %s", path);
        return -1;
    }
    if (!exists && header)
        ok = fputs(header, f) >= 0 && ok;
    ok = fputs(text, f) >= 0 && ok;
    ok = (fclose(f) == 0) && ok;
    return ok ? 0 : -1;
}

typedef struct {
    const char *dir;
    void (*emit)(const char *name, void *ud);
    void *ud;
} list_ctx;

static SDL_EnumerationResult SDLCALL list_one(void *ud, const char *dirname, const char *fname)
{
    list_ctx *c = ud;
    char full[1200];
    SDL_PathInfo info;
    (void)dirname;
    if (fname[0] == '.')
        return SDL_ENUM_CONTINUE;
    snprintf(full, sizeof(full), "%s/%s", c->dir, fname);
    if (SDL_GetPathInfo(full, &info) && info.type == SDL_PATHTYPE_FILE)
        c->emit(fname, c->ud);
    return SDL_ENUM_CONTINUE;
}

int fs_list_dir(const char *dir, void (*emit)(const char *name, void *ud), void *ud)
{
    list_ctx c = { dir, emit, ud };
    return SDL_EnumerateDirectory(dir, list_one, &c) ? 0 : -1;
}
