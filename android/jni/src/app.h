/* What main.c shares with the interface's JNI functions (ui_jni.c).
 * The library is read-only once loaded, so any thread may read it after
 * app_library() returns it. Favourites and recent are behind a lock. */
#ifndef ENSO_APP_H
#define ENSO_APP_H

#include "library.h"

/* Commands from the interface (Playback.kt and Ui.kt use the same numbers). */
enum {
    CMD_PLAY = 1,
    CMD_PAUSE,
    CMD_STOP,
    CMD_NEXT,
    CMD_PREVIOUS,
    CMD_PLAY_STATION = 10, /* arg: station index */
    CMD_SHOW_PLACE,        /* arg: place index; turns there and plays it */
    CMD_PREBUFFER,         /* arg: KB before playing starts */
    CMD_GLOBE_DETAIL,      /* the full-detail packs were downloaded or removed */
    CMD_RELOAD,            /* the station files changed: build the library again */
    CMD_ALL_DAY,           /* arg: 1 daylight everywhere, 0 day and night */
    CMD_HOLD,              /* arg: 1 hold the playing station, 0 let go */
    CMD_AUTO_PLAY,         /* arg: 1 the place under the crosshair plays, 0 only when picked */
    CMD_RANDOM,            /* a random place: plays one of its stations, unless one is held */
    CMD_SHOW_PLAYING,      /* turns the globe to the playing station's place */
    CMD_MAP_LINES,         /* arg: 1 map lines on, 0 off */
    CMD_MAP_NAMES,         /* arg: 1 place names on, 0 off */
    CMD_ONLINE_IMAGERY,    /* arg: 1 download sharper imagery close up, 0 don't */
    CMD_IMAGERY_MB,        /* arg: the most MB of it to keep */
    CMD_IMAGERY_CLEAR,     /* deletes the kept imagery */
    CMD_NAMES,             /* arg: how English names show (NAMES_* in edits.h) */
    CMD_VOLUME,            /* arg: output volume 0-100 (the sleep timer fades out) */
    CMD_EVEN_VOLUME        /* arg: 1 even out loud and quiet stations, 0 as broadcast */
};

/* What to do with the station given to app_request_reload. */
enum { AFTER_RELOAD_NOTHING, AFTER_RELOAD_SHOW, AFTER_RELOAD_PLAY };

/* The library, read-locked, or NULL (and no lock) until it has loaded.
 * Every non-NULL return is paired with app_lib_done(). Not on the main
 * loop's thread, which owns it and reads it freely. */
const library *app_lib_read(void);
void app_lib_done(const library *lib);
/* Around writes to stations.txt and import/ (any thread). */
void app_files_lock(void);
void app_files_unlock(void);
/* Builds the library again on the loop, then shows or plays the station
 * with this URL (NULL for none). Any thread. */
void app_request_reload(const char *url, int after);
/* Queue a command for the main loop (any thread). */
void app_command(int cmd, int arg);
/* Where the globe goes: the window less a panel on the left (landscape).
 * Any thread. */
void app_set_globe_left(int px);

/* Favourites and recent: station indices, newest recent first. Returns
 * how many were written (up to max). which: 0 favourites, 1 recent. */
int app_list(int which, int *out, int max);
int app_list_count(int which);
int app_is_favourite(int station);
/* Returns 1 if it is a favourite now. Saves favourites.txt. */
int app_toggle_favourite(int station);

#endif
