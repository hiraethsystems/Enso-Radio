package systems.hiraeth.ensoradio

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp

/** How to use: short, plain instructions for each part of the app.
 *  Opened from the menu (⋮ › How to use). Keep it in step with the app. */
@Composable
fun HelpPage() {
    Column(Modifier.fillMaxSize().windowInsetsPadding(WindowInsets.safeDrawing)) {
        PageTop("How to use")
        Column(Modifier.verticalScroll(rememberScrollState())) {
            Para(
                "Turn the globe, hold the ring over a place, and you'll hear live radio from there."
            )

            SectionTitle("The globe")
            Points(
                "Drag to turn the globe. Pinch to zoom, or double-tap to zoom in and tap with two fingers to zoom out.",
                "Each dot is a place with stations: amber for a town, light blue for a country's Country-wide " +
                    "stations. The place playing now is green.",
                "Rest the ring in the middle on a dot and, after a moment, that place starts playing. You can " +
                    "also tap a dot.",
                "The shuffle button flies to a random place. When you've moved away from the station that's " +
                    "playing, the target button takes you back to it.",
            )

            SectionTitle("Finding stations")
            Points(
                "Pull up the panel at the bottom to see the lists. Here shows the stations at the place under " +
                    "the ring; tap one to play it. Places with many stations have a filter at the top.",
                "Browse lists stations by country and by genre. Unplaced holds stations from your own " +
                    "playlists that don't have a town yet.",
                "Favourites holds the stations you've starred, and Recent the ones you've played lately.",
                "Use the search bar at the top to find a station or a place by name.",
                "Touch and hold any station to open its page: play it, star it, copy its address, open its " +
                    "website, or give it a town.",
            )

            SectionTitle("While it plays")
            Points(
                "The player above the lists has play and pause, a star for Favourites, and a pin. Tap it to " +
                    "see what's playing, with details of the stream.",
                "The pin holds the station: it keeps playing while you look around the globe, and the place " +
                    "under the ring won't take over. Tap the pin again to let go.",
                "Radio keeps playing when you leave the app or lock the phone. Use the notification, the " +
                    "lock screen or Bluetooth controls to pause it or play it again.",
                "Add the Ensō Radio tile to your Quick Settings (pull down twice, then the pencil) to pause " +
                    "and play from anywhere.",
                "⋮ › Songs heard lists the songs you've listened to, when stations send their titles. Tap " +
                    "one to copy it, or touch and hold to share it. They're kept in history.txt.",
                "Tap the player bar for the sleep timer: the radio fades out over the last half minute and " +
                    "stops. The time left shows in the player bar and the notification.",
            )

            SectionTitle("Your own stations")
            Points(
                "⋮ › Add station by address plays a stream from its web address and keeps it under Unplaced.",
                "Open an M3U or PLS playlist from a file or a link and choose Ensō Radio. Its stations are " +
                    "kept, under Unplaced if they have no town.",
                "To put an unplaced station on the globe, touch and hold it, choose Give it a town, and find " +
                    "the town. Change town moves a station that's in the wrong place.",
                "Touch and hold a station and choose Edit to change its name, genre or website, or to give it " +
                    "an English name. Settings chooses whether translated names show as \"Original · English\", " +
                    "English only, or as they were.",
                "Your edits and towns are kept in edits.txt, so a new station list doesn't lose them. Undo my " +
                    "changes puts a station back as the list has it.",
                "⋮ › Download station list builds a fresh list from the Radio Browser directory. It only " +
                    "happens when you ask, and your old list is kept as a backup.",
                "Your station list, favourites and playlists are in Android/data/systems.hiraeth.ensoradio/files " +
                    "on the phone's storage. You can copy and edit them from a computer over USB.",
            )

            SectionTitle("Settings")
            Points(
                "Turn map lines and place names on or off, and choose daylight everywhere instead of the " +
                    "night side with its city lights.",
                "Turn off \"Play the place under the ring\" if you'd rather tap to play.",
                "Even volume brings quiet stations up and loud ones down, so you don't have to reach for the " +
                    "volume as you go from place to place.",
                "Latin spelling adds a Latin-letter spelling to names in other scripts, such as Радио МИР " +
                    "(Radio MIR). It's a spelling, not a translation; to translate a name, use Edit.",
                "Full detail downloads sharper NASA imagery for close zooms (254 MB, once).",
                "Sharper close-up images downloads satellite pictures of about 10 m a pixel as you zoom in " +
                    "close. It's off until you turn it on: EOX, who provide them, see your IP address and " +
                    "which areas you look at.",
                "You can also pick the colours, light or dark, and how much to buffer before playing.",
            )
            Spacer(Modifier.height(32.dp))
        }
    }
}

@Composable
private fun Para(text: String) {
    Text(
        text, Modifier.padding(horizontal = 16.dp, vertical = 4.dp),
        style = MaterialTheme.typography.bodyLarge,
    )
}

@Composable
private fun Points(vararg items: String) {
    Column(
        Modifier.padding(start = 16.dp, end = 16.dp, top = 2.dp),
        verticalArrangement = Arrangement.spacedBy(8.dp),
    ) {
        items.forEach { item ->
            Row {
                Text("•", style = MaterialTheme.typography.bodyLarge, color = MaterialTheme.colorScheme.primary)
                Spacer(Modifier.width(10.dp))
                Text(item, style = MaterialTheme.typography.bodyLarge)
            }
        }
    }
}
