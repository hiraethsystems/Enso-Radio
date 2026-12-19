package systems.hiraeth.ensoradio

import android.app.Activity
import android.content.Intent
import android.net.Uri
import android.provider.OpenableColumns
import android.widget.Toast
import kotlin.concurrent.thread

/**
 * "Open with Ensō Radio": M3U, M3U8 and PLS files and links from other apps.
 *
 * - A link (http or https) is added as a station by its address, under
 *   Unplaced, and played: the player follows a playlist link to its stream
 *   itself, and plays an HLS (.m3u8) link as the stream it is.
 * - A file is copied into import/, where its stations show under Unplaced,
 *   and its first station plays.
 *
 * Intents can arrive before the library has loaded (the app started by the
 * intent); they wait for MainActivity.libraryReady.
 */
object Opener {
    private const val MAX_BYTES = 1 shl 20 // a playlist bigger than 1 MB isn't one
    private var pending: Uri? = null

    fun isOpen(intent: Intent?): Boolean = intent?.action == Intent.ACTION_VIEW && intent.data != null

    /** From onCreate and onNewIntent (main thread). */
    fun take(activity: Activity, intent: Intent?) {
        if (!isOpen(intent)) return
        val uri = intent!!.data!!
        // Handled once: not again when the activity is recreated.
        intent.action = Intent.ACTION_MAIN
        if (UiState.ready) open(activity, uri) else pending = uri
    }

    /** The library is ready (main thread). */
    fun ready(activity: Activity) {
        val uri = pending ?: return
        pending = null
        open(activity, uri)
    }

    private fun open(activity: Activity, uri: Uri) {
        when (uri.scheme?.lowercase()) {
            "http", "https" -> openLink(activity, uri.toString())
            "content", "file" -> openFile(activity, uri)
            else -> say(activity, "Ensō Radio can't open that.")
        }
    }

    private fun openLink(activity: Activity, url: String) {
        val known = Native.findUrl(url)
        if (known >= 0) {
            playStation(known)
            say(activity, "Playing ${Lib.station(known).name}")
            return
        }
        val last = Uri.parse(url).lastPathSegment?.substringBeforeLast('.')?.takeIf { it.isNotBlank() }
        val name = last ?: Uri.parse(url).host ?: url
        if (Native.addStation(name, url, true)) {
            Nav.showUnplaced()
            say(activity, "Added $name under Unplaced")
        } else {
            say(activity, "Couldn't add the station: the files folder can't be written.")
        }
    }

    private fun openFile(activity: Activity, uri: Uri) {
        thread(name = "open playlist") {
            val name = runCatching {
                activity.contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use {
                    if (it.moveToFirst()) it.getString(0) else null
                }
            }.getOrNull() ?: uri.lastPathSegment ?: "opened.m3u"
            val data = runCatching {
                activity.contentResolver.openInputStream(uri)?.use { s ->
                    val bytes = s.readNBytes(MAX_BYTES + 1)
                    if (bytes.size > MAX_BYTES) null else bytes
                }
            }.getOrNull()
            activity.runOnUiThread {
                if (data == null) {
                    say(activity, "Couldn't read $name.")
                    return@runOnUiThread
                }
                val r = Native.importPlaylist(name, data)
                val n = r[0].toIntOrNull() ?: -1
                when {
                    n > 0 -> {
                        Nav.showUnplaced()
                        say(activity, "Added $n station${if (n == 1) "" else "s"} from $name under Unplaced (import/${r[1]})")
                    }
                    n == 0 -> say(activity, "There are no stations in $name.")
                    n == -2 -> say(activity, "$name is an HLS stream's own playlist; it plays only from its web address.")
                    else -> say(activity, "Couldn't save $name in the files folder.")
                }
            }
        }
    }

    private fun say(activity: Activity, text: String) = Toast.makeText(activity, text, Toast.LENGTH_LONG).show()
}
