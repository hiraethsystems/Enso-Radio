/*
 * The globe by touch: the camera, gestures, the crosshair that tunes to
 * the place under it, and the place label. Drawing is earth.c's.
 *
 * Gestures (NOTES.md, "The globe by touch"): one-finger drag spins it,
 * with momentum when flung; pinch zooms; double-tap zooms in where tapped;
 * two-finger tap zooms out; a tap on a dot plays that place.
 */
#ifndef ENSO_GLOBE_VIEW_H
#define ENSO_GLOBE_VIEW_H

#include <SDL3/SDL.h>

#include "config.h"
#include "library.h"

typedef struct {
    void (*play)(int station);  /* start a station (index into lib->stations) */
    int (*playing)(void);       /* the station playing, or -1 */
    /* The place label: the place index (or -1), its name and a detail line. */
    void (*label)(int place, const char *name, const char *detail);
    /* The sharper imagery's state, when it changes: 1 downloaded imagery is
     * shown (its credit must be), 2 it would be used if it were on, 4 it is
     * on but can't be downloaded at the moment. */
    void (*imagery)(int bits);
    void (*tick)(void);         /* a light haptic tick: tuned to a new place */
    int (*held)(void);          /* 1: a station is held, the globe doesn't change it */
} globeview_hooks;

/* Needs a current GL context. Reads the saved camera from cfg. */
void globeview_init(const library *lib, const config *cfg, const globeview_hooks *hooks,
                    const char *day_pack, const char *night_pack);
void globeview_shutdown(void);
/* Saves the camera into cfg. */
void globeview_save(config *cfg);
/* Touch events (SDL_EVENT_FINGER_*). w, h: the window in pixels. */
void globeview_event(const SDL_Event *e, int w, int h);
/* Once a frame: motion, tuning and drawing. density: pixels per dp.
 * unix_s: the time for the Sun, or 0 for now. */
void globeview_frame(int w, int h, float density, double unix_s);
/* Turns the globe to a place (from the interface); play: also plays it. */
void globeview_show_place(int place, int play);
/* Auto-play: the place under the crosshair plays once it has rested there
 * (on by default). Off, or with a station held, a place plays only when
 * its dot is tapped (not while held) or a station is picked from a list. */
void globeview_set_auto_play(int on);
int globeview_auto_play(void);
/* Map lines and place names on (1) or off (0); -1 leaves one as it is. */
void globeview_set_map(int lines, int names);
/* Sharper imagery (EOX) on or off, and the most disk space it may keep. */
void globeview_set_online(int on);
void globeview_set_keep_mb(int mb);
/* Turns the globe to the place playing (Back to Playing Station). */
void globeview_show_playing(void);
/* The library was rebuilt (same pointer, new contents): new dots, and
 * nothing tuned until the crosshair rests again. */
void globeview_library_changed(void);
/* The GL context was lost and remade. */
void globeview_gl_reset(void);

/* For scripted tests: the camera, set at once (alt <= 0 keeps it). */
void globeview_goto(double lat, double lon, double alt);
void globeview_camera(double *lat, double *lon, double *alt);
/* The point on the Earth under a pixel; 1 if there is one. */
int globeview_probe(int w, int h, double x, double y, double *lat, double *lon);
/* The place under the crosshair, or -1; and whether gestures are moving it. */
int globeview_candidate(void);

#endif
