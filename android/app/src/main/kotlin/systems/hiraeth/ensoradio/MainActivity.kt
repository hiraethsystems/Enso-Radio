package systems.hiraeth.ensoradio

import android.content.Intent
import android.content.pm.ApplicationInfo
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Typeface
import android.os.Bundle
import android.view.HapticFeedbackConstants
import android.view.ViewGroup
import androidx.activity.OnBackPressedDispatcher
import androidx.activity.OnBackPressedDispatcherOwner
import androidx.activity.setViewTreeOnBackPressedDispatcherOwner
import androidx.compose.ui.platform.ComposeView
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleOwner
import androidx.lifecycle.LifecycleRegistry
import androidx.lifecycle.ViewModelStore
import androidx.lifecycle.ViewModelStoreOwner
import androidx.lifecycle.setViewTreeLifecycleOwner
import androidx.lifecycle.setViewTreeViewModelStoreOwner
import androidx.savedstate.SavedStateRegistry
import androidx.savedstate.SavedStateRegistryController
import androidx.savedstate.SavedStateRegistryOwner
import androidx.savedstate.setViewTreeSavedStateRegistryOwner
import org.libsdl.app.SDLActivity
import kotlin.math.ceil

/**
 * Ensō Radio's activity: SDL's activity (the globe, drawn in native code, with
 * SDL linked statically into libmain.so), with the Compose interface over it.
 *
 * SDL's activity is a plain Activity, so this class provides what Compose
 * needs from an AndroidX activity itself: a lifecycle, saved state, a view
 * model store and the back dispatcher, which is tied to Android's predictive
 * back (OnBackInvokedDispatcher).
 */
class MainActivity : SDLActivity(), LifecycleOwner, SavedStateRegistryOwner, ViewModelStoreOwner,
    OnBackPressedDispatcherOwner {

    private val lifecycleRegistry = LifecycleRegistry(this)
    private val savedState = SavedStateRegistryController.create(this)
    private val store = ViewModelStore()
    private val backDispatcher = OnBackPressedDispatcher(null)

    override val lifecycle: Lifecycle get() = lifecycleRegistry
    override val savedStateRegistry: SavedStateRegistry get() = savedState.savedStateRegistry
    override val viewModelStore: ViewModelStore get() = store
    override val onBackPressedDispatcher: OnBackPressedDispatcher get() = backDispatcher

    override fun getLibraries(): Array<String> = arrayOf("main")

    override fun onCreate(savedInstanceState: Bundle?) {
        savedState.performAttach()
        savedState.performRestore(savedInstanceState)
        super.onCreate(savedInstanceState)
        lifecycleRegistry.handleLifecycleEvent(Lifecycle.Event.ON_CREATE)
        backDispatcher.setOnBackInvokedDispatcher(onBackInvokedDispatcher)
        Prefs.init(this)
        Playback.init(this)
        History.init(this)
        GlobeDetail.init(this)
        if (applicationInfo.flags and ApplicationInfo.FLAG_DEBUGGABLE != 0) {
            intent?.getStringExtra("globe_url")?.let { GlobeDetail.overrideBaseUrl(it) }
            // Test option: the sleep timer in seconds (it fades over the last 30).
            intent?.getStringExtra("sleep_seconds")?.toIntOrNull()?.let { SleepTimer.setSeconds(it) }
        }
        val info = packageManager.getPackageInfo(packageName, 0)
        AppInfo.version = info.versionName ?: ""
        AppInfo.build = info.longVersionCode.toInt()

        val compose = ComposeView(this).apply {
            setContent { EnsoTheme { EnsoApp() } }
        }
        for (v in listOf(window.decorView, compose)) {
            v.setViewTreeLifecycleOwner(this)
            v.setViewTreeSavedStateRegistryOwner(this)
            v.setViewTreeViewModelStoreOwner(this)
            v.setViewTreeOnBackPressedDispatcherOwner(this)
        }
        // Over SDL's surface. Touches the interface doesn't use (anywhere on
        // the globe) fall through to the surface below.
        mLayout?.addView(
            compose,
            ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT)
        )
        Opener.take(this, intent)
    }

    /** A playlist opened with the app while it's running (singleTask). */
    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        setIntent(intent)
        Opener.take(this, intent)
    }

    override fun onStart() {
        super.onStart()
        lifecycleRegistry.handleLifecycleEvent(Lifecycle.Event.ON_START)
    }

    override fun onResume() {
        super.onResume()
        lifecycleRegistry.handleLifecycleEvent(Lifecycle.Event.ON_RESUME)
    }

    override fun onPause() {
        lifecycleRegistry.handleLifecycleEvent(Lifecycle.Event.ON_PAUSE)
        super.onPause()
    }

    override fun onStop() {
        lifecycleRegistry.handleLifecycleEvent(Lifecycle.Event.ON_STOP)
        super.onStop()
    }

    override fun onSaveInstanceState(outState: Bundle) {
        super.onSaveInstanceState(outState)
        savedState.performSave(outState)
    }

    override fun onDestroy() {
        // The player lives in this activity's native thread, so when the
        // activity goes for good (swiped away from Recents) playback stops
        // with it. Not on a configuration change, which we handle ourselves.
        if (!isChangingConfigurations) Playback.release()
        lifecycleRegistry.handleLifecycleEvent(Lifecycle.Event.ON_DESTROY)
        if (!isChangingConfigurations) store.clear()
        super.onDestroy()
    }

    /** From native code (SDL's thread): the sharper imagery's state, when
     *  it changes (UiState.imagery). */
    @Suppress("unused")
    fun setGlobeImagery(bits: Int) {
        runOnUiThread { UiState.imagery = bits }
    }

    /** From native code (any thread): the place under the crosshair. */
    @Suppress("unused")
    fun setGlobeLabel(place: Int, name: String, detail: String) {
        runOnUiThread {
            UiState.labelPlace = place
            UiState.labelName = name
            UiState.labelDetail = Latin.decorate(detail)
        }
    }

    /** From native code (SDL's thread): the library has loaded, or been
     * built again from the files, so indices from before are stale. */
    @Suppress("unused")
    fun libraryReady(stations: Int) {
        val first = !UiState.ready
        if (first) {
            Native.command(Native.CMD_PREBUFFER, Prefs.bufferKb)
            Native.command(Native.CMD_ALL_DAY, if (Prefs.allDay) 1 else 0)
            Native.command(Native.CMD_AUTO_PLAY, if (Prefs.autoPlay) 1 else 0)
            Native.command(Native.CMD_MAP_LINES, if (Prefs.mapLines) 1 else 0)
            Native.command(Native.CMD_MAP_NAMES, if (Prefs.mapNames) 1 else 0)
            Native.command(Native.CMD_IMAGERY_MB, Prefs.imageryMb)
            Native.command(Native.CMD_ONLINE_IMAGERY, if (Prefs.sharper) 1 else 0)
            Native.command(Native.CMD_NAMES, Prefs.names)
            Native.command(Native.CMD_EVEN_VOLUME, if (Prefs.evenVolume) 1 else 0)
        }
        runOnUiThread {
            Lib.clear()
            UiState.stationCount = stations
            UiState.libVersion++
            UiState.listsVersion++
            Nav.libraryChanged()
            UiState.ready = true
            Opener.ready(this)
        }
    }

    /** From native code (any thread): what's playing. */
    @Suppress("unused")
    fun playbackUpdate(state: Int, station: Int, name: String, detail: String, place: String) {
        Playback.update(state, name, detail, place)
        runOnUiThread { UiState.playback(state, station, Latin.decorate(name), detail, place) }
    }

    private val labelFill = Paint(Paint.ANTI_ALIAS_FLAG)
    private val labelEdge = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeJoin = Paint.Join.ROUND
    }

    /**
     * From native code (the globe's thread): a place name for the globe,
     * drawn with the phone's fonts, light with a dark outline. Returns
     * width, height, then the pixels (ARGB). Countries are bolder and warmer.
     */
    @Suppress("unused")
    fun renderLabel(text: String, country: Boolean): IntArray {
        val d = resources.displayMetrics.density
        // Follows the phone's font size, within reason: the globe is busy.
        val scale = resources.configuration.fontScale.coerceIn(0.85f, 1.3f)
        val size = (if (country) 13f else 12.5f) * d * scale
        for (p in arrayOf(labelFill, labelEdge)) {
            p.textSize = size
            p.typeface = if (country) Typeface.DEFAULT_BOLD else Typeface.DEFAULT
        }
        labelFill.color = if (country) 0xFFFFE090.toInt() else 0xFFFFFFFF.toInt()
        labelEdge.color = 0xA8000000.toInt()
        labelEdge.strokeWidth = 2.2f * d
        val fm = labelFill.fontMetrics
        val pad = ceil(labelEdge.strokeWidth).toInt()
        val w = (ceil(labelFill.measureText(text)).toInt() + 2 * pad).coerceIn(1, 4096)
        val h = (ceil(fm.descent - fm.ascent).toInt() + 2 * pad).coerceIn(1, 1024)
        val bmp = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888)
        val c = Canvas(bmp)
        val y = pad - fm.ascent
        c.drawText(text, pad.toFloat(), y, labelEdge)
        c.drawText(text, pad.toFloat(), y, labelFill)
        val out = IntArray(2 + w * h)
        out[0] = w
        out[1] = h
        bmp.getPixels(out, 2, w, 0, 0, w, h)
        bmp.recycle()
        return out
    }

    /** From native code: a light tick when the crosshair tunes to a place. */
    @Suppress("unused")
    fun hapticTick() {
        runOnUiThread {
            if (Prefs.haptics) mSurface?.performHapticFeedback(HapticFeedbackConstants.CLOCK_TICK)
        }
    }

    /**
     * The Linux app's test options, passed as intent extras for headless
     * checks over adb, e.g.
     *   adb shell am start -n systems.hiraeth.ensoradio/.MainActivity \
     *       -e play https://example/stream -e seconds 20
     * Only in debuggable builds, so other apps can't drive a release build.
     */
    override fun getArguments(): Array<String> {
        val extras = intent?.extras ?: return emptyArray()
        if (applicationInfo.flags and ApplicationInfo.FLAG_DEBUGGABLE == 0) return emptyArray()
        val args = mutableListOf<String>()
        for (key in listOf("play", "seconds", "script", "screenshot", "frames", "goto", "time")) {
            extras.getString(key)?.let { args += listOf("--$key", it) }
        }
        if (extras.getBoolean("verbose", false)) args += "--verbose"
        return args.toTypedArray()
    }
}
