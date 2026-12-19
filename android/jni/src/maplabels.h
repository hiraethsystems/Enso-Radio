/* The names of countries and towns over the globe, as on Linux
 * (linux/maplabels.c): the same choice of names for the zoom, the same
 * rules against overlapping. Each name is drawn once by Android's text
 * engine (bridge_render_label: the phone's fonts, every script, right to
 * left included) into a small texture, kept while it's in use, and the
 * textures are drawn with OpenGL ES over the globe. */
#ifndef ENSO_MAPLABELS_H
#define ENSO_MAPLABELS_H

#include "earth.h"
#include "library.h"

/* Reads earth-names.txt (an APK asset or a file). Returns 0, or -1
 * (logged): no names. Needs a current GL context. */
int maplabels_init(const char *path);
void maplabels_shutdown(void);
/* The GL context was lost: forget the textures (they died with it). */
void maplabels_gl_reset(void);
/* Call after the library changes: towns with stations are named at their
 * dots. */
void maplabels_set_library(const library *lib);
/* Draws the names that fit, in the current GL viewport of px_w x px_h.
 * density: px per dp. `skip` is a place not to name (the one under the
 * ring, which the interface names below it), or -1. */
void maplabels_draw(const earth_camera *cam, int px_w, int px_h, float density, int skip);

#endif
