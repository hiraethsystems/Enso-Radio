package systems.hiraeth.ensoradio

import android.util.LruCache

/**
 * The library and player as the interface sees them: JNI functions in
 * libmain (ui_jni.c). Any thread may call them; before the library has
 * loaded they answer empty. Station and place indices last until the list
 * is rebuilt (a station added or placed, a new list), which
 * MainActivity.libraryReady announces by raising UiState.libVersion.
 */
object Native {
    // Commands (app.h). 1-5 are Playback's.
    const val CMD_PLAY_STATION = 10
    const val CMD_SHOW_PLACE = 11
    const val CMD_PREBUFFER = 12
    const val CMD_GLOBE_DETAIL = 13
    const val CMD_RELOAD = 14
    const val CMD_ALL_DAY = 15
    const val CMD_HOLD = 16
    const val CMD_AUTO_PLAY = 17
    const val CMD_RANDOM = 18
    const val CMD_SHOW_PLAYING = 19
    const val CMD_MAP_LINES = 20
    const val CMD_MAP_NAMES = 21
    const val CMD_ONLINE_IMAGERY = 22
    const val CMD_IMAGERY_MB = 23
    const val CMD_IMAGERY_CLEAR = 24
    const val CMD_NAMES = 25
    const val CMD_VOLUME = 26
    const val CMD_EVEN_VOLUME = 27

    const val NAMES_ORIGINAL = 0
    const val NAMES_BOTH = 1
    const val NAMES_ENGLISH = 2

    const val COUNTRIES = 0
    const val GENRES = 1
    const val FAVOURITES = 0
    const val RECENT = 1

    @JvmStatic external fun stationCount(): Int
    /** name, country, station count, "1" if Country-wide, latitude, longitude */
    @JvmStatic external fun place(place: Int): Array<String>
    @JvmStatic external fun placeStations(place: Int): IntArray
    @JvmStatic external fun filterPlace(place: Int, query: String): IntArray
    /** Imported stations without a place, by name. */
    @JvmStatic external fun unplaced(): IntArray
    /** name, genre, city, country, url, place index, notes, file, line, own name, English name */
    @JvmStatic external fun station(station: Int): Array<String>
    /** The station with this stream address, or -1. */
    @JvmStatic external fun findUrl(url: String): Int
    /** [number of places, places..., stations...] */
    @JvmStatic external fun search(query: String, max: Int): IntArray
    @JvmStatic external fun groupNames(which: Int): Array<String>
    @JvmStatic external fun groupCounts(which: Int): IntArray
    @JvmStatic external fun groupItems(which: Int, group: Int): IntArray
    @JvmStatic external fun list(which: Int): IntArray
    @JvmStatic external fun isFavourite(station: Int): Boolean
    @JvmStatic external fun toggleFavourite(station: Int): Boolean
    @JvmStatic external fun command(cmd: Int, arg: Int)
    @JvmStatic external fun setGlobeLeft(px: Int)
    /** codec, rate, channels, kbps, stream's name, website, title, buffer %, error */
    @JvmStatic external fun status(): Array<String>
    /** Bytes of sharper imagery kept on the phone; -1 if not known yet. */
    @JvmStatic external fun imageryKept(): Long

    // The user's station files. Each rebuilds the list afterwards.
    /** Into import/added-by-url.m3u (Unplaced); play: once it's in the list. */
    @JvmStatic external fun addStation(name: String, url: String, play: Boolean): Boolean
    /** Gives a station a town and position (a line added to stations.txt). */
    @JvmStatic external fun placeStation(station: Int, town: String, country: String, lat: Double, lon: Double): Boolean
    /** The station's edit in edits.txt: name, English name, genre, website, town, country, latitude, longitude. */
    @JvmStatic external fun stationEdit(url: String): Array<String>
    /** Saves a station's edit in edits.txt ("" keeps the station's own value; all empty removes it). */
    @JvmStatic external fun editStation(
        url: String, name: String, english: String, genre: String, website: String,
        town: String, country: String, lat: Double, lon: Double, hasPos: Boolean,
    ): Boolean
    /** A playlist opened with the app: [stations (0 none, -1 not written, -2 HLS), saved name]. */
    @JvmStatic external fun importPlaylist(name: String, data: ByteArray): Array<String>

    // Download Station List (list_download.c).
    /** "" once started, or what's wrong with the options. */
    @JvmStatic external fun downloadStart(
        codecs: Int, hls: Boolean, withoutCoords: Boolean, countries: String, tag: String,
        minBitrate: Int, max: Int, cityKm: Double, refresh: Boolean,
    ): String
    @JvmStatic external fun downloadCancel()
    @JvmStatic external fun downloadReset()
    /** state, stage, percent, error, summary, stations */
    @JvmStatic external fun downloadStatus(): Array<String>
    @JvmStatic external fun downloadCacheInfo(): String
    /** ["1", backup's name] or ["0", error] */
    @JvmStatic external fun downloadInstall(): Array<String>
}

/** A station's saved edit (edits.txt). */
class StationEdit(
    val name: String, val english: String, val genre: String, val website: String,
    val town: String, val country: String, val lat: Double?, val lon: Double?,
) {
    val hasPos get() = town.isNotEmpty() && lat != null && lon != null

    fun save(url: String) = Native.editStation(
        url, name, english, genre, website, if (hasPos) town else "", if (hasPos) country else "",
        lat ?: 0.0, lon ?: 0.0, hasPos,
    )

    fun copy(
        name: String = this.name, english: String = this.english, genre: String = this.genre,
        website: String = this.website, town: String = this.town, country: String = this.country,
        lat: Double? = this.lat, lon: Double? = this.lon,
    ) = StationEdit(name, english, genre, website, town, country, lat, lon)

    companion object {
        fun of(url: String): StationEdit = Native.stationEdit(url).let {
            StationEdit(it[0], it[1], it[2], it[3], it[4], it[5], it[6].toDoubleOrNull(), it[7].toDoubleOrNull())
        }
    }
}

class PlaceInfo(
    val index: Int, val name: String, val country: String, val stations: Int, val countryWide: Boolean,
    val lat: Double, val lon: Double,
) {
    /** "Swansea, Wales", or just the country for a Country-wide place. */
    val label: String
        get() = when {
            countryWide && country.isNotEmpty() -> country
            country.isEmpty() -> name
            else -> "$name, $country"
        }
}

class StationInfo(
    val index: Int, val name: String, val genre: String, val city: String,
    val country: String, val url: String, val place: Int, val notes: String,
    /** The file it came from (stations.txt, or a playlist in import/) and the line. */
    val file: String, val line: Int,
    /** Its name without an English name added; and the English name from edits.txt, or "". */
    val ownName: String = name, val english: String = "",
) {
    /** The station's website: a "web:" word in its notes. */
    val website: String
        get() = Regex("""(?:^|\s)web:(\S+)""").find(notes)?.groupValues?.get(1) ?: ""
}

/** Cached rows, so long lists don't cross JNI for every frame. */
object Lib {
    private val stations = LruCache<Int, StationInfo>(2000)
    private val places = LruCache<Int, PlaceInfo>(1000)

    fun station(i: Int): StationInfo = stations.get(i) ?: Native.station(i).let {
        StationInfo(
            i, Latin.decorate(it[0], it.getOrNull(10) ?: ""), it[1], it[2], it[3], it[4], it[5].toIntOrNull() ?: -1, it[6], it[7], it[8].toIntOrNull() ?: 0,
            it.getOrNull(9)?.ifEmpty { null } ?: it[0], it.getOrNull(10) ?: "",
        )
    }.also { stations.put(i, it) }

    fun place(i: Int): PlaceInfo = places.get(i) ?: Native.place(i).let {
        PlaceInfo(i, it[0], it[1], it[2].toIntOrNull() ?: 0, it[3] == "1", it[4].toDoubleOrNull() ?: 0.0, it[5].toDoubleOrNull() ?: 0.0)
    }.also { places.put(i, it) }

    fun placeLabel(i: Int): String = if (i >= 0) place(i).label else ""

    /** The list was rebuilt: every cached row may be wrong. */
    fun clear() {
        stations.evictAll()
        places.evictAll()
    }
}
