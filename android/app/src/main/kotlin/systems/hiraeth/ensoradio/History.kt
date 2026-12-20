package systems.hiraeth.ensoradio

import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import android.widget.Toast
import androidx.compose.foundation.ExperimentalFoundationApi
import androidx.compose.foundation.combinedClickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import java.io.File
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.util.concurrent.Executors

/**
 * Songs heard: each new title a station sends while playing, kept in
 * history.txt in the user's folder ("2026-12-20 02:41 | Station | Title"),
 * the newest MAX of them. Main thread; the file is written on its own thread.
 */
object History {
    private const val MAX = 1000
    private const val HEADER = "# Ensō Radio: songs heard, newest last. Date and time | Station | Title\n"

    class Entry(val time: String, val station: String, val title: String)

    private lateinit var file: File
    private val io = Executors.newSingleThreadExecutor()
    private var loaded = false
    private val entries = ArrayList<Entry>()
    private var lastKey = ""

    /** Goes up when the list changes. */
    var version by mutableIntStateOf(0)
        private set

    fun init(context: Context) {
        file = File(context.getExternalFilesDir(null) ?: context.filesDir, "history.txt")
    }

    private fun load() {
        if (loaded) return
        loaded = true
        runCatching {
            if (file.exists()) file.forEachLine { line ->
                if (line.startsWith("#")) return@forEachLine
                val f = line.split(" | ", limit = 3)
                if (f.size == 3) entries += Entry(f[0], f[1], f[2])
            }
        }
        while (entries.size > MAX) entries.removeAt(0)
    }

    /** Newest first. */
    fun list(): List<Entry> {
        load()
        return entries.asReversed()
    }

    private fun clean(s: String) = s.replace(Regex("[\\r\\n|]+"), " ").trim()

    /** A title while playing: kept if it's new for this station and looks
     * like a song rather than the station's own name. */
    fun heard(station: String, title: String) {
        val t = clean(title)
        val st = clean(station)
        if (t.length < 2 || t == "-" || t.equals(st, true) || st.isEmpty()) return
        val key = "$st|$t"
        if (key == lastKey) return
        lastKey = key
        load()
        val time = SimpleDateFormat("yyyy-MM-dd HH:mm", Locale.ROOT).format(Date())
        val e = Entry(time, st, t)
        entries += e
        val trim = entries.size > MAX
        if (trim) entries.removeAt(0)
        version++
        val snapshot = if (trim) ArrayList(entries) else null
        io.execute {
            runCatching {
                if (snapshot != null) write(snapshot)
                else {
                    if (!file.exists()) file.writeText(HEADER)
                    file.appendText("${e.time} | ${e.station} | ${e.title}\n")
                }
            }
        }
    }

    private fun write(list: List<Entry>) {
        val tmp = File(file.path + ".new")
        tmp.writeText(HEADER + list.joinToString("") { "${it.time} | ${it.station} | ${it.title}\n" })
        tmp.renameTo(file)
    }

    fun clear() {
        entries.clear()
        loaded = true
        lastKey = ""
        version++
        io.execute { runCatching { write(emptyList()) } }
    }
}

@OptIn(ExperimentalFoundationApi::class)
@Composable
fun HistoryPage() {
    val context = LocalContext.current
    val list = remember(History.version) { History.list() }
    var confirm by remember { mutableStateOf(false) }
    Column(Modifier.fillMaxSize().windowInsetsPadding(WindowInsets.safeDrawing)) {
        PageTop("Songs heard")
        if (list.isEmpty()) {
            Text(
                "Songs show here as you listen, when the station sends their titles. They're kept in " +
                    "history.txt, next to your station list.",
                Modifier.padding(24.dp), color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
            return
        }
        Row(Modifier.padding(horizontal = 24.dp), verticalAlignment = Alignment.CenterVertically) {
            Text(
                "Tap a song to copy its title; touch and hold to share it.",
                Modifier.weight(1f), style = MaterialTheme.typography.bodySmall,
                color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
            OutlinedButton(onClick = { confirm = true }) { Text("Clear") }
        }
        LazyColumn(Modifier.fillMaxSize()) {
            items(list) { e ->
                Column(
                    Modifier
                        .fillMaxWidth()
                        .combinedClickable(
                            onClickLabel = "Copy the title", onLongClickLabel = "Share",
                            onLongClick = {
                                val send = Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, e.title)
                                runCatching { context.startActivity(Intent.createChooser(send, null)) }
                            },
                        ) {
                            context.getSystemService(ClipboardManager::class.java)
                                ?.setPrimaryClip(ClipData.newPlainText("Song", e.title))
                            Toast.makeText(context, "Copied", Toast.LENGTH_SHORT).show()
                        }
                        .padding(horizontal = 24.dp, vertical = 10.dp),
                    verticalArrangement = Arrangement.spacedBy(2.dp),
                ) {
                    Text(e.title, style = MaterialTheme.typography.bodyLarge, maxLines = 2, overflow = TextOverflow.Ellipsis)
                    Text(
                        "${e.station} · ${e.time}", style = MaterialTheme.typography.bodySmall,
                        color = MaterialTheme.colorScheme.onSurfaceVariant, maxLines = 1, overflow = TextOverflow.Ellipsis,
                    )
                }
            }
        }
    }
    if (confirm) {
        AlertDialog(
            onDismissRequest = { confirm = false },
            title = { Text("Clear the song list?") },
            text = { Text("Every song in it is removed, here and in history.txt.") },
            confirmButton = { TextButton(onClick = { History.clear(); confirm = false }) { Text("Clear") } },
            dismissButton = { TextButton(onClick = { confirm = false }) { Text("Keep") } },
        )
    }
}
