/* Changes to the user's station files from the interface: Add Station by
 * Address, Place This Station, and playlists opened with the app. Each
 * writes the file, then asks the loop to build the library again. Any
 * thread. */
#ifndef ENSO_USERFILES_H
#define ENSO_USERFILES_H

#include <stddef.h>

#include "edits.h"

/* Appends to import/added-by-url.m3u; the station shows under Unplaced.
 * play: play it once the list has been rebuilt. 0, or -1. */
int userfiles_add_url(const char *name, const char *url, int play);

/* Appends a station with a town and position to stations.txt, which hides
 * its entry in import/ (the first URL wins). 0, or -1. */
int userfiles_place(const char *name, const char *url, const char *genre, const char *from,
                    const char *town, const char *country, double lat, double lon);

/* The edit saved in edits.txt for url, copied into *ed (free it with
 * userfiles_free_edit). 1 if there is one, 0 if not. */
int userfiles_get_edit(const char *url, station_edit *ed);
void userfiles_free_edit(station_edit *ed);

/* Saves ed in edits.txt (replacing the station's edit; an empty one
 * removes it) and rebuilds the list. 0, or -1. */
int userfiles_edit(const station_edit *ed);

/* Saves a playlist's text in import/ under a free name made from
 * file_name, and plays its first station once the list is rebuilt.
 * Returns the number of stations in it (0: nothing saved), -1 if it
 * couldn't be written, or -2 for an HLS stream's own playlist, which only
 * plays from its address. The saved name goes into saved. */
int userfiles_import(const char *file_name, const char *text, size_t len, char *saved, size_t sn);

#endif
