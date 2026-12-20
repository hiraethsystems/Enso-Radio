/*
 * The interface's view of the library: JNI functions behind Native.kt.
 * Called on Android's threads (the main thread or a background one for
 * search). Each reads the library under its read lock (app.h), since the
 * loop rebuilds it when the station files change; before it has loaded
 * everything answers empty. Station and place indices are only good until
 * the next rebuild, which MainActivity.libraryReady announces.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <jni.h>

#include <SDL3/SDL.h>

#include "app.h"
#include "edits.h"
#include "tilenet.h"
#include "bridge.h"
#include "list_download.h"
#include "player.h"
#include "search.h"
#include "userfiles.h"

#define JNI_FN(name) Java_systems_hiraeth_ensoradio_Native_##name

static jobjectArray strings(JNIEnv *env, const char **v, int n)
{
    jclass cls = (*env)->FindClass(env, "java/lang/String");
    jobjectArray a = (*env)->NewObjectArray(env, n, cls, NULL);
    int i;
    for (i = 0; a && i < n; i++) {
        jstring s = bridge_jstring(env, v[i] ? v[i] : "");
        (*env)->SetObjectArrayElement(env, a, i, s);
        (*env)->DeleteLocalRef(env, s);
    }
    (*env)->DeleteLocalRef(env, cls);
    return a;
}

static jintArray ints(JNIEnv *env, const int *v, int n)
{
    jintArray a = (*env)->NewIntArray(env, n);
    if (a && n > 0)
        (*env)->SetIntArrayRegion(env, a, 0, n, (const jint *)v);
    return a;
}

JNIEXPORT jint JNICALL JNI_FN(stationCount)(JNIEnv *env, jclass cls)
{
    const library *lib = app_lib_read();
    int n = lib ? lib->stations.count : 0;
    (void)env;
    (void)cls;
    app_lib_done(lib);
    return n;
}

/* name, country, station count, "1" if Country-wide, latitude, longitude */
JNIEXPORT jobjectArray JNICALL JNI_FN(place)(JNIEnv *env, jclass cls, jint pl)
{
    const library *lib = app_lib_read();
    const char *v[6] = { "", "", "0", "0", "0", "0" };
    char count[16], lat[32], lon[32];
    jobjectArray a;
    (void)cls;
    if (lib && pl >= 0 && pl < lib->n_places) {
        const place *p = &lib->places[pl];
        snprintf(count, sizeof(count), "%d", p->n_stations);
        snprintf(lat, sizeof(lat), "%.5f", p->lat);
        snprintf(lon, sizeof(lon), "%.5f", p->lon);
        v[0] = p->name;
        v[1] = p->country;
        v[2] = count;
        v[3] = p->country_wide ? "1" : "0";
        v[4] = lat;
        v[5] = lon;
    }
    a = strings(env, v, 6);
    app_lib_done(lib);
    return a;
}

JNIEXPORT jintArray JNICALL JNI_FN(placeStations)(JNIEnv *env, jclass cls, jint pl)
{
    const library *lib = app_lib_read();
    jintArray a;
    (void)cls;
    if (!lib || pl < 0 || pl >= lib->n_places)
        a = ints(env, NULL, 0);
    else
        a = ints(env, lib->places[pl].stations, lib->places[pl].n_stations);
    app_lib_done(lib);
    return a;
}

/* A place's stations whose name, genre or format match the words of a
 * filter (core/search.c's stations_filter), in the place's order. */
JNIEXPORT jintArray JNICALL JNI_FN(filterPlace)(JNIEnv *env, jclass cls, jint pl, jstring jq)
{
    const library *lib = app_lib_read();
    const char *q = jq ? (*env)->GetStringUTFChars(env, jq, NULL) : NULL;
    jintArray a = NULL;
    (void)cls;
    if (lib && q && pl >= 0 && pl < lib->n_places) {
        const place *p = &lib->places[pl];
        int *out = malloc(sizeof(int) * (size_t)(p->n_stations + 1));
        int n = out ? stations_filter(lib, p->stations, p->n_stations, q, out) : -1;
        if (n >= 0)
            a = ints(env, out, n);
        free(out);
    }
    if (!a)
        a = ints(env, NULL, 0);
    if (q)
        (*env)->ReleaseStringUTFChars(env, jq, q);
    app_lib_done(lib);
    return a;
}

/* Imported stations without a place, by name. */
JNIEXPORT jintArray JNICALL JNI_FN(unplaced)(JNIEnv *env, jclass cls)
{
    const library *lib = app_lib_read();
    jintArray a = lib ? ints(env, lib->unplaced, lib->n_unplaced) : ints(env, NULL, 0);
    (void)cls;
    app_lib_done(lib);
    return a;
}

/* name, genre, city, country, url, place index, notes, file it came from,
 * line in that file (0 for a playlist) */
JNIEXPORT jobjectArray JNICALL JNI_FN(station)(JNIEnv *env, jclass cls, jint si)
{
    const library *lib = app_lib_read();
    const char *v[11] = { "", "", "", "", "", "-1", "", "", "0", "", "" };
    char pl[16], line[16];
    jobjectArray a;
    (void)cls;
    if (lib && si >= 0 && si < lib->stations.count) {
        const station *s = &lib->stations.items[si];
        snprintf(pl, sizeof(pl), "%d", s->place);
        snprintf(line, sizeof(line), "%d", s->line);
        v[0] = s->name;
        v[1] = s->genre;
        v[2] = s->city;
        v[3] = s->country;
        v[4] = s->url;
        v[5] = pl;
        v[6] = s->notes;
        v[7] = s->source_file ? s->source_file : "";
        v[8] = line;
        v[9] = s->own_name && *s->own_name ? s->own_name : s->name;
        v[10] = s->english ? s->english : "";
    }
    a = strings(env, v, 11);
    app_lib_done(lib);
    return a;
}

JNIEXPORT jint JNICALL JNI_FN(findUrl)(JNIEnv *env, jclass cls, jstring jurl)
{
    const library *lib;
    const char *url;
    int si = -1;
    (void)cls;
    if (!jurl || !(url = (*env)->GetStringUTFChars(env, jurl, NULL)))
        return -1;
    lib = app_lib_read();
    if (lib)
        si = library_find_url(lib, url);
    app_lib_done(lib);
    (*env)->ReleaseStringUTFChars(env, jurl, url);
    return si;
}

/* [number of places, places..., stations...] */
JNIEXPORT jintArray JNICALL JNI_FN(search)(JNIEnv *env, jclass cls, jstring jq, jint max)
{
    const library *lib;
    const char *q;
    search_result r;
    int *out, n, rc;
    jintArray a;
    (void)cls;
    if (!jq || !(q = (*env)->GetStringUTFChars(env, jq, NULL)))
        return ints(env, NULL, 0);
    memset(&r, 0, sizeof(r));
    lib = app_lib_read();
    rc = lib ? library_search(lib, q, max, &r) : -1;
    app_lib_done(lib);
    (*env)->ReleaseStringUTFChars(env, jq, q);
    if (rc != 0)
        return ints(env, NULL, 0);
    n = 1 + r.n_places + r.n_stations;
    out = malloc((size_t)n * sizeof(int));
    if (!out) {
        search_result_free(&r);
        return ints(env, NULL, 0);
    }
    out[0] = r.n_places;
    if (r.n_places)
        memcpy(out + 1, r.places, (size_t)r.n_places * sizeof(int));
    if (r.n_stations)
        memcpy(out + 1 + r.n_places, r.stations, (size_t)r.n_stations * sizeof(int));
    a = ints(env, out, n);
    free(out);
    search_result_free(&r);
    return a;
}

/* which: 0 countries, 1 genres */
static const group *groups(const library *lib, int which, int *n)
{
    *n = which ? lib->n_genres : lib->n_countries;
    return which ? lib->genres : lib->countries;
}

JNIEXPORT jobjectArray JNICALL JNI_FN(groupNames)(JNIEnv *env, jclass cls, jint which)
{
    const library *lib = app_lib_read();
    const group *g;
    const char **v;
    int n = 0, i;
    jobjectArray a;
    (void)cls;
    if (!lib)
        return strings(env, NULL, 0);
    g = groups(lib, which, &n);
    v = malloc((size_t)(n ? n : 1) * sizeof(*v));
    if (!v) {
        app_lib_done(lib);
        return strings(env, NULL, 0);
    }
    for (i = 0; i < n; i++)
        v[i] = g[i].name;
    a = strings(env, v, n);
    free(v);
    app_lib_done(lib);
    return a;
}

/* Stations in each group. */
JNIEXPORT jintArray JNICALL JNI_FN(groupCounts)(JNIEnv *env, jclass cls, jint which)
{
    const library *lib = app_lib_read();
    const group *g;
    int n = 0, i, *v;
    jintArray a;
    (void)cls;
    if (!lib)
        return ints(env, NULL, 0);
    g = groups(lib, which, &n);
    v = malloc((size_t)(n ? n : 1) * sizeof(int));
    if (!v) {
        app_lib_done(lib);
        return ints(env, NULL, 0);
    }
    for (i = 0; i < n; i++)
        v[i] = which ? g[i].n : g[i].n_stations;
    a = ints(env, v, n);
    free(v);
    app_lib_done(lib);
    return a;
}

/* A country's places, or a genre's stations. */
JNIEXPORT jintArray JNICALL JNI_FN(groupItems)(JNIEnv *env, jclass cls, jint which, jint gi)
{
    const library *lib = app_lib_read();
    const group *g;
    int n = 0;
    jintArray a;
    (void)cls;
    if (!lib)
        return ints(env, NULL, 0);
    g = groups(lib, which, &n);
    a = gi >= 0 && gi < n ? ints(env, g[gi].items, g[gi].n) : ints(env, NULL, 0);
    app_lib_done(lib);
    return a;
}

/* ---- the user's station files ---- */

static char *utf(JNIEnv *env, jstring js)
{
    const char *c;
    char *s;
    if (!js || !(c = (*env)->GetStringUTFChars(env, js, NULL)))
        return strdup("");
    s = strdup(c);
    (*env)->ReleaseStringUTFChars(env, js, c);
    return s ? s : strdup("");
}

JNIEXPORT jboolean JNICALL JNI_FN(addStation)(JNIEnv *env, jclass cls, jstring jname,
                                              jstring jurl, jboolean play)
{
    char *name = utf(env, jname), *url = utf(env, jurl);
    int rc = name && url && *url ? userfiles_add_url(name, url, play) : -1;
    (void)cls;
    free(name);
    free(url);
    return rc == 0 ? JNI_TRUE : JNI_FALSE;
}

/* Gives a station a town and a position (Place This Station). */
JNIEXPORT jboolean JNICALL JNI_FN(placeStation)(JNIEnv *env, jclass cls, jint si, jstring jtown,
                                                jstring jcountry, jdouble lat, jdouble lon)
{
    char name[256], url[1024], genre[256], from[256];
    char *town, *country;
    const library *lib = app_lib_read();
    int ok = lib && si >= 0 && si < lib->stations.count, rc = -1;
    (void)cls;
    if (ok) {
        const station *s = &lib->stations.items[si];
        SDL_strlcpy(name, s->name, sizeof(name));
        SDL_strlcpy(url, s->url, sizeof(url));
        SDL_strlcpy(genre, s->genre, sizeof(genre));
        SDL_strlcpy(from, s->source_file ? s->source_file : "", sizeof(from));
    }
    app_lib_done(lib);
    if (!ok)
        return JNI_FALSE;
    town = utf(env, jtown);
    country = utf(env, jcountry);
    if (town && country && *town)
        rc = userfiles_place(name, url, genre, from, town, country, lat, lon);
    free(town);
    free(country);
    return rc == 0 ? JNI_TRUE : JNI_FALSE;
}

/* The edit saved for a station, by URL: name, English name, genre, website,
 * town, country, latitude, longitude ("" for each not set). */
JNIEXPORT jobjectArray JNICALL JNI_FN(stationEdit)(JNIEnv *env, jclass cls, jstring jurl)
{
    char *url = utf(env, jurl);
    station_edit ed;
    char la[32] = "", lo[32] = "";
    const char *v[8];
    jobjectArray a;
    int have;
    (void)cls;
    memset(&ed, 0, sizeof(ed));
    have = url && userfiles_get_edit(url, &ed) == 1;
    if (have && ed.has_pos) {
        snprintf(la, sizeof(la), "%.4f", ed.lat);
        snprintf(lo, sizeof(lo), "%.4f", ed.lon);
    }
    v[0] = have && ed.name ? ed.name : "";
    v[1] = have && ed.english ? ed.english : "";
    v[2] = have && ed.genre ? ed.genre : "";
    v[3] = have && ed.website ? ed.website : "";
    v[4] = have && ed.has_pos && ed.city ? ed.city : "";
    v[5] = have && ed.has_pos && ed.country ? ed.country : "";
    v[6] = la;
    v[7] = lo;
    a = strings(env, v, 8);
    userfiles_free_edit(&ed);
    free(url);
    return a;
}

/* Saves a station's edit in edits.txt (empty strings: the station's own
 * value; hasPos false: no town of its own) and rebuilds the list. */
JNIEXPORT jboolean JNICALL JNI_FN(editStation)(JNIEnv *env, jclass cls, jstring jurl,
                                               jstring jname, jstring jenglish, jstring jgenre,
                                               jstring jsite, jstring jtown, jstring jcountry,
                                               jdouble lat, jdouble lon, jboolean has_pos)
{
    station_edit ed;
    int rc;
    (void)cls;
    memset(&ed, 0, sizeof(ed));
    ed.url = utf(env, jurl);
    ed.name = utf(env, jname);
    ed.english = utf(env, jenglish);
    ed.genre = utf(env, jgenre);
    ed.website = utf(env, jsite);
    ed.city = utf(env, jtown);
    ed.country = utf(env, jcountry);
    ed.lat = lat;
    ed.lon = lon;
    ed.has_pos = has_pos == JNI_TRUE;
    rc = ed.url && *ed.url ? userfiles_edit(&ed) : -1;
    free(ed.url); /* from utf(): malloc */
    free(ed.name);
    free(ed.english);
    free(ed.genre);
    free(ed.website);
    free(ed.city);
    free(ed.country);
    return rc == 0 ? JNI_TRUE : JNI_FALSE;
}

/* A playlist opened with the app: [stations in it (0 none, -1 couldn't be
 * written, -2 an HLS stream's own playlist), the name it was saved as]. */
JNIEXPORT jobjectArray JNICALL JNI_FN(importPlaylist)(JNIEnv *env, jclass cls, jstring jname,
                                                      jbyteArray data)
{
    char *name = utf(env, jname), saved[256] = "", count[16];
    jsize len = data ? (*env)->GetArrayLength(env, data) : 0;
    char *text = malloc((size_t)len + 1);
    const char *v[2];
    int n = -1;
    (void)cls;
    if (text && name) {
        (*env)->GetByteArrayRegion(env, data, 0, len, (jbyte *)text);
        text[len] = '\0';
        n = userfiles_import(name, text, (size_t)len, saved, sizeof(saved));
    }
    free(text);
    free(name);
    snprintf(count, sizeof(count), "%d", n);
    v[0] = count;
    v[1] = saved;
    return strings(env, v, 2);
}

/* ---- Download Station List (list_download.c) ---- */

/* Returns "" once started, or what is wrong with the options. */
JNIEXPORT jstring JNICALL JNI_FN(downloadStart)(JNIEnv *env, jclass cls, jint codecs,
                                                jboolean hls, jboolean without_coords,
                                                jstring jcountries, jstring jtag,
                                                jint min_bitrate, jint max, jdouble city_km,
                                                jboolean refresh)
{
    rb_options o;
    char *countries = utf(env, jcountries), *tag = utf(env, jtag);
    const char *err = "";
    (void)cls;
    rb_options_default(&o);
    o.codecs = (unsigned)codecs & RB_ALL;
    o.hls = hls;
    o.without_coords = without_coords;
    o.min_bitrate = min_bitrate;
    o.max = max;
    o.city_km = city_km;
    snprintf(o.tag, sizeof(o.tag), "%s", tag ? tag : "");
    if (!o.codecs && !o.hls)
        err = "Please choose at least one format.";
    else if (rb_parse_countries(&o, countries ? countries : "") != 0)
        err = "Countries are two-letter codes with commas between them, like GB,IE,FR. "
              "Leave it empty for every country.";
    else
        list_download_start(&o, refresh);
    free(countries);
    free(tag);
    return bridge_jstring(env, err);
}

JNIEXPORT void JNICALL JNI_FN(downloadCancel)(JNIEnv *env, jclass cls)
{
    (void)env;
    (void)cls;
    list_download_cancel();
}

JNIEXPORT void JNICALL JNI_FN(downloadReset)(JNIEnv *env, jclass cls)
{
    (void)env;
    (void)cls;
    list_download_reset();
}

/* state (0 idle, 1 running, 2 done, 3 failed, 4 cancelled), stage,
 * percent, error, summary, stations */
JNIEXPORT jobjectArray JNICALL JNI_FN(downloadStatus)(JNIEnv *env, jclass cls)
{
    static ld_status st; /* large; one caller at a time (the main thread) */
    char state[8], pct[8], n[24];
    const char *v[6];
    (void)cls;
    list_download_status(&st);
    snprintf(state, sizeof(state), "%d", (int)st.state);
    snprintf(pct, sizeof(pct), "%d", st.pct);
    snprintf(n, sizeof(n), "%ld", st.stations);
    v[0] = state;
    v[1] = st.stage;
    v[2] = pct;
    v[3] = st.error;
    v[4] = st.report;
    v[5] = n;
    return strings(env, v, 6);
}

JNIEXPORT jstring JNICALL JNI_FN(downloadCacheInfo)(JNIEnv *env, jclass cls)
{
    char info[300];
    (void)cls;
    list_download_cache_info(info, sizeof(info));
    return bridge_jstring(env, info);
}

/* Replace My Station List: ["1", backup's name] or ["0", the error]. */
JNIEXPORT jobjectArray JNICALL JNI_FN(downloadInstall)(JNIEnv *env, jclass cls)
{
    char backup[1100] = "", err[400] = "";
    const char *v[2];
    int rc;
    (void)cls;
    app_files_lock();
    rc = list_download_install(backup, sizeof(backup), err, sizeof(err));
    app_files_unlock();
    if (rc == 0)
        app_request_reload(NULL, AFTER_RELOAD_NOTHING);
    v[0] = rc == 0 ? "1" : "0";
    v[1] = rc == 0 ? backup : err;
    return strings(env, v, 2);
}

JNIEXPORT jintArray JNICALL JNI_FN(list)(JNIEnv *env, jclass cls, jint which)
{
    int n = app_list_count(which), *v;
    jintArray a;
    (void)cls;
    v = malloc((size_t)(n ? n : 1) * sizeof(int));
    if (!v)
        return ints(env, NULL, 0);
    n = app_list(which, v, n);
    a = ints(env, v, n);
    free(v);
    return a;
}

JNIEXPORT jboolean JNICALL JNI_FN(isFavourite)(JNIEnv *env, jclass cls, jint si)
{
    (void)env;
    (void)cls;
    return app_is_favourite(si) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL JNI_FN(toggleFavourite)(JNIEnv *env, jclass cls, jint si)
{
    (void)env;
    (void)cls;
    return app_toggle_favourite(si) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL JNI_FN(command)(JNIEnv *env, jclass cls, jint cmd, jint arg)
{
    (void)env;
    (void)cls;
    app_command(cmd, arg);
}

JNIEXPORT void JNICALL JNI_FN(setGlobeLeft)(JNIEnv *env, jclass cls, jint px)
{
    (void)env;
    (void)cls;
    app_set_globe_left(px);
}

/* Bytes of close-up imagery kept now; -1 until it has been added up. */
JNIEXPORT jlong JNICALL JNI_FN(imageryKept)(JNIEnv *env, jclass cls)
{
    (void)env;
    (void)cls;
    return (jlong)tilenet_kept_known(); /* the interface thread: start nothing */
}

/* For Now Playing: codec, rate (Hz), channels, kbps, stream's name,
 * website, title, buffer fill %, error */
JNIEXPORT jobjectArray JNICALL JNI_FN(status)(JNIEnv *env, jclass cls)
{
    player_status st;
    char rate[16], ch[8], kbps[16], fill[8];
    const char *v[9];
    (void)cls;
    player_get_status(&st);
    snprintf(rate, sizeof(rate), "%ld", st.rate);
    snprintf(ch, sizeof(ch), "%d", st.channels);
    snprintf(kbps, sizeof(kbps), "%d", st.bitrate_kbps);
    snprintf(fill, sizeof(fill), "%u", st.fill_pct);
    v[0] = st.codec;
    v[1] = rate;
    v[2] = ch;
    v[3] = kbps;
    v[4] = st.icy_name;
    v[5] = st.icy_url;
    v[6] = st.title;
    v[7] = fill;
    v[8] = st.error;
    return strings(env, v, 9);
}
