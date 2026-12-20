package systems.hiraeth.ensoradio

import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import android.net.Uri
import android.widget.Toast
import androidx.compose.foundation.clickable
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
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.text.selection.SelectionContainer
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext

private fun toast(context: Context, text: String) = Toast.makeText(context, text, Toast.LENGTH_LONG).show()

/** The station on the Station and Place pages (by address), or -1 if it has
 * gone from the list. */
@Composable
private fun detailStation(): Int {
    val url = Nav.detailUrl
    return remember(url, UiState.libVersion) { if (url.isEmpty()) -1 else Native.findUrl(url) }
}

/** The notes as a person reads them: without the list tools' "rb:" ids and
 * the "web:" link, which is shown on its own. */
private fun readableNotes(notes: String) =
    notes.split(Regex("\\s+")).filter { it.isNotEmpty() && !it.startsWith("rb:") && !it.startsWith("web:") }.joinToString(" ")

// ---- A station's details (touch and hold a station) ----

@Composable
fun StationPage() {
    val si = detailStation()
    val context = LocalContext.current
    Column(Modifier.fillMaxSize().windowInsetsPadding(WindowInsets.safeDrawing)) {
        PageTop("Station")
        if (si < 0) {
            Text("This station is no longer in your list.", Modifier.padding(24.dp))
            return
        }
        val s = remember(si, UiState.libVersion) { Lib.station(si) }
        Column(Modifier.verticalScroll(rememberScrollState()).padding(horizontal = 24.dp)) {
            Text(s.name, style = MaterialTheme.typography.headlineMedium)
            if (s.english.isNotEmpty() && Prefs.names == Native.NAMES_ENGLISH)
                Text(s.ownName, style = MaterialTheme.typography.titleMedium)
            Text(
                if (s.place >= 0) Lib.placeLabel(s.place) else "Not on the globe yet",
                style = MaterialTheme.typography.titleMedium, color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
            Spacer(Modifier.height(16.dp))
            FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                Button(onClick = { playStation(si); Nav.close() }) { Text("Play") }
                OutlinedButton(onClick = { Nav.push(Page.EditStation) }) { Text("Edit") }
                OutlinedButton(onClick = { Nav.push(Page.PlaceStation) }) { Text(if (s.place < 0) "Give it a town" else "Change town") }
                OutlinedButton(onClick = {
                    val cm = context.getSystemService(ClipboardManager::class.java)
                    cm?.setPrimaryClip(ClipData.newPlainText("Stream address", s.url))
                }) { Text("Copy address") }
            }
            Row(verticalAlignment = Alignment.CenterVertically) {
                FavouriteButton(si)
                Text("Favourite", style = MaterialTheme.typography.bodyLarge)
            }
            SectionTitleFlat("Details")
            if (s.genre.isNotEmpty()) Detail("Genre", s.genre)
            readableNotes(s.notes).takeIf { it.isNotEmpty() }?.let { Detail("Notes", it) }
            val site = s.website
            if (site.startsWith("http://") || site.startsWith("https://")) {
                Row(
                    Modifier
                        .fillMaxWidth()
                        .clickable(role = Role.Button, onClickLabel = "Open the station's website") {
                            runCatching { context.startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(site))) }
                        }
                        .padding(vertical = 6.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    Column(Modifier.weight(1f)) {
                        Text("Website", style = MaterialTheme.typography.labelMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
                        Text(site, maxLines = 1, overflow = TextOverflow.Ellipsis, color = MaterialTheme.colorScheme.primary)
                    }
                    Icon(Icons.OpenInNew, null)
                }
            }
            Text("Stream address", style = MaterialTheme.typography.labelMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
            SelectionContainer { Text(s.url, style = MaterialTheme.typography.bodyMedium) }
            if (s.file.isNotEmpty()) {
                // stations.txt, or a playlist in import/.
                val file = if (s.file == "stations.txt") s.file else "import/${s.file}"
                Detail("From", if (s.line > 0) "$file, line ${s.line}" else file)
            }
            Spacer(Modifier.height(32.dp))
        }
    }
}

// ---- Give a station a town (Place This Station) ----

/** "51.62" or "51,62" in [min, max], or null. */
private fun coord(text: String, min: Double, max: Double): Double? =
    text.trim().replace(',', '.').toDoubleOrNull()?.takeIf { it in min..max }

@Composable
fun PlaceStationPage() {
    val si = detailStation()
    val context = LocalContext.current
    Column(Modifier.fillMaxSize().windowInsetsPadding(WindowInsets.safeDrawing)) {
        PageTop(if (si >= 0 && Lib.station(si).place >= 0) "Change town" else "Give it a town")
        if (si < 0) {
            Text("This station is no longer in your list.", Modifier.padding(24.dp))
            return
        }
        val s = remember(si) { Lib.station(si) }
        var town by remember(si) { mutableStateOf(s.city) }
        var country by remember(si) { mutableStateOf(s.country) }
        var lat by remember(si) { mutableStateOf("") }
        var lon by remember(si) { mutableStateOf("") }
        var find by remember { mutableStateOf("") }
        var found by remember { mutableStateOf(IntArray(0)) }
        LaunchedEffect(find) {
            if (find.isBlank()) {
                found = IntArray(0)
                return@LaunchedEffect
            }
            delay(120)
            val r = withContext(Dispatchers.Default) { Native.search(find, 30) }
            val n = r.firstOrNull() ?: 0
            found = if (r.isEmpty()) IntArray(0) else r.copyOfRange(1, 1 + n).filter { !Lib.place(it).countryWide }.toIntArray()
        }
        Column(Modifier.verticalScroll(rememberScrollState()).padding(horizontal = 24.dp).imePadding()) {
            Text(s.name, style = MaterialTheme.typography.titleLarge)
            Text(
                "Its town and position are saved in edits.txt, which a new station list keeps, and the " +
                    "station moves there. Pick a town already in your list, or type one with its position.",
                style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant,
                modifier = Modifier.padding(vertical = 8.dp),
            )
            OutlinedTextField(
                value = find, onValueChange = { find = it }, singleLine = true,
                label = { Text("Find a town in your list") }, modifier = Modifier.fillMaxWidth(),
            )
            found.take(8).forEach { pl ->
                val p = Lib.place(pl)
                Text(
                    p.label,
                    Modifier
                        .fillMaxWidth()
                        .clickable(onClickLabel = "Use this town") {
                            town = p.name
                            country = p.country
                            lat = "%.4f".format(java.util.Locale.ROOT, p.lat)
                            lon = "%.4f".format(java.util.Locale.ROOT, p.lon)
                            find = ""
                        }
                        .padding(vertical = 10.dp),
                    style = MaterialTheme.typography.bodyLarge,
                )
            }
            Spacer(Modifier.height(12.dp))
            OutlinedTextField(
                value = town, onValueChange = { town = it }, singleLine = true,
                label = { Text("Town") }, modifier = Modifier.fillMaxWidth(),
            )
            OutlinedTextField(
                value = country, onValueChange = { country = it }, singleLine = true,
                label = { Text("Country") }, modifier = Modifier.fillMaxWidth(),
            )
            Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                OutlinedTextField(
                    value = lat, onValueChange = { lat = it }, singleLine = true,
                    label = { Text("Latitude") }, supportingText = { Text("51.62; south is minus") },
                    keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Text),
                    modifier = Modifier.weight(1f),
                )
                OutlinedTextField(
                    value = lon, onValueChange = { lon = it }, singleLine = true,
                    label = { Text("Longitude") }, supportingText = { Text("-3.94; west is minus") },
                    keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Text),
                    modifier = Modifier.weight(1f),
                )
            }
            Spacer(Modifier.height(12.dp))
            Button(onClick = {
                val la = coord(lat, -90.0, 90.0)
                val lo = coord(lon, -180.0, 180.0)
                when {
                    town.isBlank() -> toast(context, "Please type a town.")
                    la == null || lo == null ->
                        toast(context, "The latitude must be a number from -90 to 90, and the longitude from -180 to 180.")
                    StationEdit.of(s.url).copy(town = town.trim(), country = country.trim(), lat = la, lon = lo).save(s.url) -> {
                        toast(context, "Saved ${s.name} in ${town.trim()}")
                        Nav.close()
                        Nav.tab = Nav.TAB_HERE
                    }
                    else -> toast(context, "Couldn't write edits.txt.")
                }
            }) { Text("Save") }
            Spacer(Modifier.height(32.dp))
        }
    }
}

// ---- Edit a station (edits.txt) ----

@Composable
fun EditStationPage() {
    val si = detailStation()
    val context = LocalContext.current
    Column(Modifier.fillMaxSize().windowInsetsPadding(WindowInsets.safeDrawing)) {
        PageTop("Edit station")
        if (si < 0) {
            Text("This station is no longer in your list.", Modifier.padding(24.dp))
            return
        }
        val s = remember(si) { Lib.station(si) }
        val saved = remember(si) { StationEdit.of(s.url) }
        var name by remember(si) { mutableStateOf(s.ownName) }
        var english by remember(si) { mutableStateOf(saved.english) }
        var genre by remember(si) { mutableStateOf(s.genre) }
        var site by remember(si) { mutableStateOf(s.website) }
        Column(Modifier.verticalScroll(rememberScrollState()).padding(horizontal = 24.dp).imePadding()) {
            Text(
                "Your changes are saved in edits.txt, matched by the stream's address, so a new station list " +
                    "keeps them. Settings chooses whether translated names show as \"Original · English\", " +
                    "English only, or as they were.",
                style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant,
                modifier = Modifier.padding(vertical = 8.dp),
            )
            OutlinedTextField(
                value = name, onValueChange = { name = it }, singleLine = true,
                label = { Text("Name") }, modifier = Modifier.fillMaxWidth(),
            )
            OutlinedTextField(
                value = english, onValueChange = { english = it }, singleLine = true,
                label = { Text("English name") }, supportingText = { Text("A translation, shown with the name or instead of it") },
                modifier = Modifier.fillMaxWidth(),
            )
            if (Latin.needs(name) && english.isBlank()) {
                val l = remember(name) { Latin.of(name) }
                if (l.isNotEmpty()) TextButton(onClick = { english = l }) { Text("Start from the Latin spelling: $l") }
            }
            OutlinedTextField(
                value = genre, onValueChange = { genre = it }, singleLine = true,
                label = { Text("Genre") }, supportingText = { Text("Several with commas: jazz, soul") },
                modifier = Modifier.fillMaxWidth(),
            )
            OutlinedTextField(
                value = site, onValueChange = { site = it }, singleLine = true,
                label = { Text("Website") }, placeholder = { Text("https://…") },
                keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Uri),
                modifier = Modifier.fillMaxWidth(),
            )
            Spacer(Modifier.height(12.dp))
            FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                Button(onClick = {
                    val w = site.trim()
                    // A field left as the station had it isn't saved, so a new list's value shows through.
                    fun changed(v: String, own: String, was: String) = if (v.trim() == own && was.isEmpty()) "" else v.trim()
                    when {
                        name.isBlank() -> toast(context, "Please give the station a name.")
                        w.isNotEmpty() && !w.startsWith("http://") && !w.startsWith("https://") ->
                            toast(context, "The website must start with http:// or https://.")
                        saved.copy(
                            name = changed(name, s.ownName, saved.name),
                            english = english.trim(),
                            genre = changed(genre, s.genre, saved.genre),
                            website = changed(w, s.website, saved.website),
                        ).save(s.url) -> {
                            toast(context, "Saved")
                            Nav.back()
                        }
                        else -> toast(context, "Couldn't write edits.txt.")
                    }
                }) { Text("Save") }
                if (saved.name.isNotEmpty() || saved.english.isNotEmpty() || saved.genre.isNotEmpty() ||
                    saved.website.isNotEmpty() || saved.hasPos
                ) {
                    OutlinedButton(onClick = {
                        if (StationEdit("", "", "", "", "", "", null, null).save(s.url)) {
                            toast(context, "Back as the station list has it")
                            Nav.back()
                        }
                    }) { Text("Undo my changes") }
                }
            }
            Spacer(Modifier.height(32.dp))
        }
    }
}

// ---- Add Station by Address ----

@Composable
fun AddStationPage() {
    val context = LocalContext.current
    var name by remember { mutableStateOf("") }
    var url by remember { mutableStateOf("") }
    Column(Modifier.fillMaxSize().windowInsetsPadding(WindowInsets.safeDrawing)) {
        PageTop("Add station by address")
        Column(Modifier.verticalScroll(rememberScrollState()).padding(horizontal = 24.dp).imePadding()) {
            Text(
                "The station goes in import/added-by-url.m3u and shows under Browse, Unplaced, where you can " +
                    "give it a town. The address can be the stream itself, a playlist (.m3u, .pls) or an HLS " +
                    "stream (.m3u8).",
                style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant,
                modifier = Modifier.padding(vertical = 8.dp),
            )
            OutlinedTextField(
                value = name, onValueChange = { name = it }, singleLine = true,
                label = { Text("Name") }, modifier = Modifier.fillMaxWidth(),
            )
            OutlinedTextField(
                value = url, onValueChange = { url = it }, singleLine = true,
                label = { Text("Address") }, placeholder = { Text("https://…") },
                keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Uri),
                modifier = Modifier.fillMaxWidth(),
            )
            Spacer(Modifier.height(12.dp))
            Button(onClick = {
                val u = url.trim()
                val known = if (u.isEmpty()) -1 else Native.findUrl(u)
                when {
                    !u.startsWith("http://", true) && !u.startsWith("https://", true) ->
                        toast(context, "The address must start with http:// or https://.")
                    known >= 0 -> {
                        toast(context, "${Lib.station(known).name} is already in your list; playing it.")
                        playStation(known)
                        Nav.close()
                    }
                    Native.addStation(name.trim().ifEmpty { u }, u, true) -> {
                        toast(context, "Added under Unplaced")
                        Nav.showUnplaced()
                    }
                    else -> toast(context, "Couldn't write import/added-by-url.m3u.")
                }
            }) { Text("Add and play") }
        }
    }
}
