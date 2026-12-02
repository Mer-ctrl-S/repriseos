# Music

`eapp_music_*` drives the iPod's player.

## Commands

`play_pause`, `stop`, `next`, `previous`, `play_track`, `seek`, `scan_forward`, `scan_backward`, `scan_stop` and the setters are queued. The host applies them after the frame returns. `set_volume` applies immediately.

| Read | Returns |
|---|---|
| `eapp_music_state`, `track_count`, `repeat_mode`, `shuffle_mode`, `eq`, `speed`, `gain` | The new value immediately |
| `position`, `duration`, `track_index`, `scanning` | The old value for one more frame |

Transport commands and the repeat, shuffle, EQ and speed setters need a playlist. Without one (`has_playlist` returns 0) they do nothing. `stop` ends playback and drops the playlist. Use `play_pause` to pause. After a `stop`, repeat and shuffle read as off until set again. `play_track` takes an index from 0. It ignores an index past the end.

## Settings

| Setting | |
|---|---|
| Volume | 0 to `EAPP_MUSIC_VOLUME_MAX`, clamped to the user's limit (`volume_limit`) |
| Speed | `EAPP_MUSIC_SPEED_MIN` to `EAPP_MUSIC_SPEED_MAX` per mille, the audiobook speed. Values out of range are ignored |
| Gain | -`EAPP_MUSIC_GAIN_MAX` to `EAPP_MUSIC_GAIN_MAX` in the host's unit |
| EQ | `set_eq_until_exit` or `set_eq` |

On exit the host restores repeat, shuffle, speed, gain and an EQ set with `set_eq_until_exit`. An EQ set with `set_eq` stays after exit. Settings > EQ keeps showing the user's choice. The host keeps the volume the app set. Restore the volume in `shutdown` if the app changed it.

## Buttons

Play, Next and Previous releases go to the player unless the app sets `handles_music_buttons`. Such an app passes the buttons it leaves unused to `eapp_music_pass_button`. The host acts only on releases of those three. [Input](input.md) describes the button events.

## The app's own list

| Call | |
|---|---|
| `eapp_music_clear_list` | Empties the list |
| `eapp_music_append(track)` | Adds a library track. The app can close the track right after |
| `eapp_music_append_file(name, duration_ms)` | Adds a package file. The player shows `duration_ms` as its length |
| `eapp_music_remove(index)` | Removes an entry |
| `eapp_music_play_track(index)` | Starts the list at that entry |
| `eapp_music_track_open(index)` | Returns an entry as a track object from a later frame on. The object has no title, artist, album or id |
| `eapp_music_keep_list_on_exit` | Keeps the list as the player's list after the app ends. Call it after the last clear, append or remove |

Now Playing shows no title, artist or artwork for the list's entries. Play and skip counts change only if the app counts them. A missing file is left out, and later entries move up. When the app ends, the host empties the list unless `eapp_music_keep_list_on_exit` came after the last change. Play then brings back the user's own list.
