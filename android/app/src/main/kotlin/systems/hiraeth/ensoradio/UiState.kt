package systems.hiraeth.ensoradio

import android.content.Context
import android.content.SharedPreferences
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import android.os.Handler
import android.os.Looper
import android.os.SystemClock

/** What native code tells the interface. Changed on the main thread only. */
object UiState {
    var ready by mutableStateOf(false)
    var stationCount by mutableIntStateOf(0)
    /** Goes up each time the list is rebuilt: indices from before are stale. */
    var libVersion by mutableIntStateOf(0)

    /** The place under the crosshair (or playing), and its label. */
    var labelPlace by mutableIntStateOf(-1)
    var labelName by mutableStateOf("")
    var labelDetail by mutableStateOf("")
    /** The sharper imagery's state from the globe: 1 shown (credit EOX),
     *  2 it would be used if it were on, 4 on but failing. */
    var imagery by mutableIntStateOf(0)

    var playState by mutableIntStateOf(Playback.STOPPED)
    var playStation by mutableIntStateOf(-1)
    var playName by mutableStateOf("")
    var playDetail by mutableStateOf("")
    var playPlace by mutableStateOf("")

    /** Goes up when favourites or recent may have changed. */
    var listsVersion by mutableIntStateOf(0)

    val active: Boolean get() = playState != Playback.STOPPED

    /** The playing station is held: the globe doesn't change it. */
    var held by mutableStateOf(false)
        private set

    fun hold(on: Boolean) {
        held = on && playStation >= 0
        Native.command(Native.CMD_HOLD, if (held) 1 else 0)
    }

    fun playback(state: Int, station: Int, name: String, detail: String, place: String) {
        if (station != playStation) listsVersion++
        if (station < 0) held = false // stopping lets go, here and natively
        playState = state
        playStation = station
        playName = name
        playDetail = detail
        playPlace = place
    }
}

/** The interface's own settings (the player's live in config.ini). */
object Prefs {
    private lateinit var sp: SharedPreferences

    const val COLOURS_ENSO = "enso"
    const val COLOURS_PHONE = "phone"
    const val THEME_SYSTEM = "system"
    const val THEME_LIGHT = "light"
    const val THEME_DARK = "dark"

    var colours by mutableStateOf(COLOURS_ENSO)
        private set
    var theme by mutableStateOf(THEME_SYSTEM)
        private set
    var haptics by mutableStateOf(true)
        private set
    /** KB buffered before a station starts playing. */
    var bufferKb by mutableIntStateOf(64)
        private set
    /** Daylight everywhere on the globe, instead of the real night side. */
    var allDay by mutableStateOf(false)
        private set
    var mapLines by mutableStateOf(true)
        private set
    var mapNames by mutableStateOf(true)
        private set
    /** The place under the ring plays once it has rested there. */
    var autoPlay by mutableStateOf(true)
        private set
    /** Sharper close-up imagery from EOX: off until turned on in Settings. */
    var sharper by mutableStateOf(false)
        private set
    /** Settings has been opened, so the globe stops pointing to it. */
    var sharperSeen by mutableStateOf(false)
        private set
    /** How a station with an English name (edits.txt) shows: Native.NAMES_*. */
    var names by mutableIntStateOf(Native.NAMES_BOTH)
        private set
    /** Names in other scripts also spelt in Latin letters. */
    var latin by mutableStateOf(false)
        private set
    /** The most MB of sharper imagery to keep. */
    var imageryMb by mutableIntStateOf(1024)
        private set

    fun init(context: Context) {
        sp = context.getSharedPreferences("interface", Context.MODE_PRIVATE)
        colours = sp.getString("colours", COLOURS_ENSO).takeIf { it == COLOURS_PHONE } ?: COLOURS_ENSO
        theme = sp.getString("theme", THEME_SYSTEM) ?: THEME_SYSTEM
        haptics = sp.getBoolean("haptics", true)
        bufferKb = sp.getInt("buffer_kb", 64)
        allDay = sp.getBoolean("all_day", false)
        autoPlay = sp.getBoolean("auto_play", true)
        mapLines = sp.getBoolean("map_lines", true)
        mapNames = sp.getBoolean("map_names", true)
        sharper = sp.getBoolean("sharper", false)
        sharperSeen = sp.getBoolean("sharper_seen", false)
        imageryMb = sp.getInt("imagery_mb", 1024)
        names = sp.getInt("names", Native.NAMES_BOTH)
        latin = sp.getBoolean("latin", false)
    }

    fun changeLatin(v: Boolean) {
        latin = v
        sp.edit().putBoolean("latin", v).apply()
        Lib.clear()
        UiState.libVersion++
        UiState.listsVersion++
    }

    fun changeNames(v: Int) {
        names = v
        sp.edit().putInt("names", v).apply()
        Native.command(Native.CMD_NAMES, v)
    }

    fun changeColours(v: String) { colours = v; sp.edit().putString("colours", v).apply() }
    fun changeTheme(v: String) { theme = v; sp.edit().putString("theme", v).apply() }
    fun changeHaptics(v: Boolean) { haptics = v; sp.edit().putBoolean("haptics", v).apply() }
    fun changeBufferKb(v: Int) {
        bufferKb = v
        sp.edit().putInt("buffer_kb", v).apply()
        Native.command(Native.CMD_PREBUFFER, v)
    }
    fun changeMapLines(v: Boolean) {
        mapLines = v
        sp.edit().putBoolean("map_lines", v).apply()
        Native.command(Native.CMD_MAP_LINES, if (v) 1 else 0)
    }
    fun changeMapNames(v: Boolean) {
        mapNames = v
        sp.edit().putBoolean("map_names", v).apply()
        Native.command(Native.CMD_MAP_NAMES, if (v) 1 else 0)
    }
    fun changeSharper(v: Boolean) {
        sharper = v
        sp.edit().putBoolean("sharper", v).apply()
        Native.command(Native.CMD_ONLINE_IMAGERY, if (v) 1 else 0)
    }
    fun markSharperSeen() {
        if (!sharperSeen) { sharperSeen = true; sp.edit().putBoolean("sharper_seen", true).apply() }
    }
    fun changeImageryMb(v: Int) {
        imageryMb = v
        sp.edit().putInt("imagery_mb", v).apply()
        Native.command(Native.CMD_IMAGERY_MB, v)
    }
    fun changeAutoPlay(v: Boolean) {
        autoPlay = v
        sp.edit().putBoolean("auto_play", v).apply()
        Native.command(Native.CMD_AUTO_PLAY, if (v) 1 else 0)
    }
    fun changeAllDay(v: Boolean) {
        allDay = v
        sp.edit().putBoolean("all_day", v).apply()
        Native.command(Native.CMD_ALL_DAY, if (v) 1 else 0)
    }
}

/** Stops playing after a while. Main thread. */
object SleepTimer {
    private val handler = Handler(Looper.getMainLooper())
    /** SystemClock.elapsedRealtime() when it stops, or 0 when off. */
    var endsAt by mutableLongStateOf(0L)
        private set
    var minutes by mutableIntStateOf(0)
        private set

    private val fire = Runnable {
        endsAt = 0
        minutes = 0
        Native.command(Playback.CMD_STOP, 0)
    }

    fun set(min: Int) {
        handler.removeCallbacks(fire)
        minutes = min
        if (min <= 0) {
            endsAt = 0
            return
        }
        endsAt = SystemClock.elapsedRealtime() + min * 60_000L
        handler.postAtTime(fire, SystemClock.uptimeMillis() + min * 60_000L)
    }
}
