package systems.hiraeth.ensoradio

import android.app.PendingIntent
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.graphics.drawable.Icon
import android.service.quicksettings.Tile
import android.service.quicksettings.TileService

/**
 * The Quick Settings tile: plays or pauses the radio from the pull-down
 * panel, showing the station. With nothing to play (the app not running,
 * or nothing played yet) it opens the app.
 */
class RadioTile : TileService() {
    override fun onStartListening() {
        super.onStartListening()
        update()
    }

    override fun onClick() {
        super.onClick()
        when (Playback.state) {
            Playback.PLAYING, Playback.CONNECTING -> Playback.tileCommand(Playback.CMD_PAUSE)
            Playback.PAUSED -> Playback.tileCommand(Playback.CMD_PLAY)
            else -> {
                val pi = PendingIntent.getActivity(
                    this, 1,
                    Intent(this, MainActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK),
                    PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT,
                )
                startActivityAndCollapse(pi)
                return
            }
        }
        update()
    }

    private fun update() {
        val t = qsTile ?: return
        val playing = Playback.state == Playback.PLAYING || Playback.state == Playback.CONNECTING
        t.icon = Icon.createWithResource(this, R.drawable.ic_notification)
        t.label = getString(R.string.app_name)
        t.subtitle = when (Playback.state) {
            Playback.PLAYING -> Playback.station
            Playback.CONNECTING -> getString(R.string.tile_connecting)
            Playback.PAUSED -> getString(R.string.tile_paused, Playback.station)
            else -> getString(R.string.tile_open)
        }
        t.state = if (playing) Tile.STATE_ACTIVE else Tile.STATE_INACTIVE
        t.updateTile()
    }

    companion object {
        /** Asks Android to refresh the tile (playback changed). */
        fun refresh(context: Context) {
            runCatching { requestListeningState(context, ComponentName(context, RadioTile::class.java)) }
        }
    }
}
