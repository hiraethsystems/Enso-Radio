package systems.hiraeth.ensoradio

import android.content.Context
import android.os.Handler
import android.os.Looper
import android.os.PowerManager
import android.widget.Toast
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.toggleable
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.Checkbox
import androidx.compose.material3.FilterChip
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp

/**
 * Download Station List, as on Linux: a new list from Radio Browser, built
 * in native code (list_download.c and core/rb_build.c) on its own thread,
 * only when the user asks. Nothing replaces stations.txt until Replace My
 * Station List. This object follows it from the main thread and holds a
 * partial wake lock while it runs, so the phone doesn't sleep half-way.
 */
object ListDownload {
    const val IDLE = 0
    const val RUNNING = 1
    const val DONE = 2
    const val FAILED = 3
    const val CANCELLED = 4

    // RB_* in core/rb_build.h
    val FORMATS = listOf("MP3" to 1, "AAC" to 2, "AAC+" to 4, "Ogg Vorbis" to 8, "Opus" to 16, "FLAC" to 32)

    var state by mutableIntStateOf(IDLE)
        private set
    var stage by mutableStateOf("")
        private set
    var percent by mutableIntStateOf(0)
        private set
    var error by mutableStateOf("")
        private set
    var summary by mutableStateOf("")
        private set

    // The options, kept while the app runs. Linux's defaults: every format,
    // HLS too, stations without coordinates placed, no limit.
    var codecs by mutableIntStateOf(63)
    var hls by mutableStateOf(true)
    var withoutCoords by mutableStateOf(true)
    var countries by mutableStateOf("")
    var tag by mutableStateOf("")
    var minBitrate by mutableStateOf("")
    var most by mutableStateOf("")
    var townKm by mutableStateOf("30")
    var refresh by mutableStateOf(false)

    private val handler = Handler(Looper.getMainLooper())
    private var wake: PowerManager.WakeLock? = null
    private var watchers = 0

    private val poll = object : Runnable {
        override fun run() {
            update()
            if (state == RUNNING || watchers > 0) handler.postDelayed(this, 400)
        }
    }

    fun update() {
        val s = Native.downloadStatus()
        state = s[0].toIntOrNull() ?: IDLE
        stage = s[1]
        percent = s[2].toIntOrNull() ?: 0
        error = s[3]
        summary = s[4]
        if (state != RUNNING) releaseWake()
    }

    /** The page is showing: follow the download. */
    fun watch(on: Boolean) {
        watchers += if (on) 1 else -1
        handler.removeCallbacks(poll)
        poll.run()
    }

    /** "" once started, or what's wrong with the options. */
    fun start(context: Context): String {
        val br = minBitrate.trim().ifEmpty { "0" }.toIntOrNull()
        val max = most.trim().ifEmpty { "1000000" }.toIntOrNull()
        val km = townKm.trim().replace(',', '.').ifEmpty { "30" }.toDoubleOrNull()
        val err = when {
            br == null || br < 0 || br > 10000 -> "The lowest bitrate is a number of kbps, or 0 for any."
            max == null || max < 1 -> "Most stations is a number, or leave it empty for no limit."
            km == null || km <= 0 || km > 500 -> "The town distance is a number of kilometres, from 1 to 500."
            else -> Native.downloadStart(codecs, hls, withoutCoords, countries.trim(), tag.trim(), br, max, km, refresh)
        }
        if (err.isEmpty()) {
            val power = context.applicationContext.getSystemService(PowerManager::class.java)
            releaseWake()
            wake = power?.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "EnsoRadio:stationlist")?.apply {
                acquire(30 * 60 * 1000L)
            }
            handler.removeCallbacks(poll)
            poll.run()
        }
        return err
    }

    fun cancel() = Native.downloadCancel()

    fun reset() {
        Native.downloadReset()
        update()
    }

    /** Replace My Station List: "" or the error; the backup's name in ok. */
    fun install(context: Context) {
        val r = Native.downloadInstall()
        if (r[0] == "1") {
            Toast.makeText(context, "New list loaded. Your old one is kept as ${r[1]}.", Toast.LENGTH_LONG).show()
            Nav.close()
        } else {
            Toast.makeText(context, "Couldn't replace your list: ${r[1]}", Toast.LENGTH_LONG).show()
        }
        update()
    }

    private fun releaseWake() {
        wake?.let { if (it.isHeld) it.release() }
        wake = null
    }
}

@Composable
private fun CheckRow(label: String, detail: String?, checked: Boolean, onChange: (Boolean) -> Unit) {
    Row(
        Modifier
            .fillMaxWidth()
            .toggleable(value = checked, role = Role.Checkbox, onValueChange = onChange)
            .padding(vertical = 6.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Checkbox(checked = checked, onCheckedChange = null)
        Column(Modifier.padding(start = 12.dp)) {
            Text(label, style = MaterialTheme.typography.bodyLarge)
            if (detail != null) Text(detail, style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
        }
    }
}

@Composable
fun DownloadPage() {
    val context = LocalContext.current
    val d = ListDownload
    DisposableEffect(Unit) {
        d.watch(true)
        onDispose { d.watch(false) }
    }
    Column(Modifier.fillMaxSize().windowInsetsPadding(WindowInsets.safeDrawing)) {
        PageTop("Download station list")
        Column(Modifier.verticalScroll(rememberScrollState()).padding(horizontal = 24.dp).imePadding()) {
            when (d.state) {
                ListDownload.RUNNING -> {
                    Text(d.stage.ifEmpty { "Starting…" }, style = MaterialTheme.typography.bodyLarge)
                    LinearProgressIndicator(
                        progress = { d.percent / 100f },
                        modifier = Modifier.fillMaxWidth().padding(vertical = 12.dp),
                    )
                    Text(
                        "You can leave this page. Keep Ensō Radio open until it's done.",
                        style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant,
                    )
                    Spacer(Modifier.height(12.dp))
                    OutlinedButton(onClick = { d.cancel() }) { Text("Stop") }
                }
                ListDownload.DONE -> {
                    Text("The new list is ready", style = MaterialTheme.typography.titleLarge)
                    Text(
                        "It's saved as stations-new.txt. Your own list stays as it is until you replace it; then " +
                            "it's kept as a backup, and your favourites and recent stations stay (they go by address). " +
                            "Stations you added or placed in stations.txt are only in the backup; those in import/ stay.",
                        style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant,
                        modifier = Modifier.padding(vertical = 8.dp),
                    )
                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        Button(onClick = { d.install(context) }) { Text("Replace my station list") }
                        OutlinedButton(onClick = { d.reset() }) { Text("Keep my list") }
                    }
                    Card(
                        Modifier.fillMaxWidth().padding(vertical = 16.dp),
                        colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainerHigh),
                    ) {
                        Text(
                            d.summary,
                            Modifier.padding(16.dp).horizontalScroll(rememberScrollState()),
                            style = MaterialTheme.typography.bodySmall.copy(fontFamily = FontFamily.Monospace),
                            softWrap = false,
                        )
                    }
                }
                else -> DownloadOptions(context)
            }
            Spacer(Modifier.height(32.dp))
        }
    }
}

@Composable
private fun DownloadOptions(context: Context) {
    val d = ListDownload
    if (d.state == ListDownload.FAILED) {
        Text(d.error.ifEmpty { "The download failed." }, color = MaterialTheme.colorScheme.error, style = MaterialTheme.typography.bodyLarge)
        Spacer(Modifier.height(8.dp))
    } else if (d.state == ListDownload.CANCELLED) {
        Text("Stopped. Nothing was changed.", style = MaterialTheme.typography.bodyLarge)
        Spacer(Modifier.height(8.dp))
    }
    Text(
        "Builds a new station list from Radio Browser (radio-browser.info), with towns from GeoNames and " +
            "country borders from Natural Earth. The whole directory takes a few minutes; the town names and " +
            "borders (about 14 MB) are downloaded the first time and kept. Your own list stays as it is until " +
            "you choose to replace it.",
        style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant,
    )
    SectionTitleFlat("Formats")
    FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        ListDownload.FORMATS.forEach { (name, bit) ->
            FilterChip(
                selected = d.codecs and bit != 0,
                onClick = { d.codecs = d.codecs xor bit },
                label = { Text(name) },
            )
        }
        FilterChip(selected = d.hls, onClick = { d.hls = !d.hls }, label = { Text("HLS streams") })
    }
    SectionTitleFlat("Which stations")
    OutlinedTextField(
        value = d.countries, onValueChange = { d.countries = it }, singleLine = true,
        label = { Text("Countries") }, supportingText = { Text("Two-letter codes, like GB,IE. Empty for all.") },
        modifier = Modifier.fillMaxWidth(),
    )
    OutlinedTextField(
        value = d.tag, onValueChange = { d.tag = it }, singleLine = true,
        label = { Text("Tag") }, supportingText = { Text("Like jazz. Empty for any.") },
        modifier = Modifier.fillMaxWidth(),
    )
    Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
        OutlinedTextField(
            value = d.minBitrate, onValueChange = { d.minBitrate = it }, singleLine = true,
            label = { Text("Lowest bitrate") }, supportingText = { Text("kbps; empty for any") },
            keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Number),
            modifier = Modifier.weight(1f),
        )
        OutlinedTextField(
            value = d.most, onValueChange = { d.most = it }, singleLine = true,
            label = { Text("Most stations") }, supportingText = { Text("Most popular first; empty for all") },
            keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Number),
            modifier = Modifier.weight(1f),
        )
    }
    CheckRow(
        "Stations without coordinates",
        "About four in five have none. They're placed by their region or name, or in their country's " +
            "Country-wide place.",
        d.withoutCoords,
    ) { d.withoutCoords = it }
    OutlinedTextField(
        value = d.townKm, onValueChange = { d.townKm = it }, singleLine = true,
        label = { Text("Town distance (km)") },
        supportingText = { Text("How far a station can be from a town before it keeps its own position") },
        keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Decimal),
        modifier = Modifier.fillMaxWidth(),
    )
    CheckRow("Download the town names, regions and borders again", Native.downloadCacheInfo(), d.refresh) { d.refresh = it }
    Spacer(Modifier.height(12.dp))
    Button(onClick = {
        val err = d.start(context)
        if (err.isNotEmpty()) Toast.makeText(context, err, Toast.LENGTH_LONG).show()
    }) { Text("Download") }
}
