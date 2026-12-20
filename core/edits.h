/*
 * The user's own changes to stations: edits.txt in the user's folder, one
 * line per station, matched by stream URL. Kept apart from stations.txt so
 * a new list from Download Station List keeps them. Applied to the loaded
 * stations before the library is built.
 *
 *   Stream URL | Name | English name | Genre | Website | Town | Country |
 *   Latitude | Longitude
 *
 * An empty field leaves the station's own value; the position needs town,
 * latitude and longitude together. Later lines for the same URL replace
 * earlier ones.
 */
#ifndef ENSO_EDITS_H
#define ENSO_EDITS_H

#include <stddef.h>

#include "load_report.h"
#include "station.h"
#include "strmap.h"

/* How a station with an English name is shown. */
enum {
    NAMES_ORIGINAL = 0, /* its own name only */
    NAMES_BOTH = 1,     /* "Original · English" */
    NAMES_ENGLISH = 2   /* the English name only */
};

typedef struct {
    char *url, *name, *english, *genre, *website, *city, *country;
    double lat, lon;
    int has_pos;
} station_edit;

typedef struct {
    station_edit *items;
    int count, cap;
    strmap index; /* url -> item */
} edit_list;

void edits_init(edit_list *e);
void edits_free(edit_list *e);

/* Reads edits.txt's text. Bad lines go into rep (may be NULL). Returns the
 * number of edits, or -1 if out of memory. */
int edits_parse(edit_list *e, const char *text, size_t len, load_report *rep);

/* The edit for a URL, or NULL. */
const station_edit *edits_find(const edit_list *e, const char *url);

/* Adds or replaces the edit for ed->url (copied); an edit with nothing in
 * it removes the station's edit. 0, or -1 if out of memory. */
int edits_set(edit_list *e, const station_edit *ed);

/* The whole file, with its header. Caller frees. NULL if out of memory. */
char *edits_format(const edit_list *e, size_t *len);

/* Applies the edits to the stations; names as `names` says. Returns the
 * number of stations changed, or -1 if out of memory. */
int edits_apply(const edit_list *e, station_list *l, int names);

/* "Original · English" etc. for a name and an English name. Caller frees. */
char *edits_display_name(const char *name, const char *english, int names);

#endif
