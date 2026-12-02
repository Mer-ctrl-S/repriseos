# Media items

`rv_media.h` reads a context menu action's `ctx->item`, the player's current item and the rows of a song model. The helpers are inline and run on the UI task.

A MediaItem is a non-owning view of a library record. `rv_player_current` and `rv_model_item` fill an item the caller provides. Give it `MediaItem_bytes` of the extension's own storage. Destroy it with `MediaItem_Destroy` when done.

| Call | |
|---|---|
| `rv_item_valid(item)` | the item views a record that is still in the library |
| `rv_item_same(a, b)` | the two view the same record; a record slot reused after a library reload does not match |
| `rv_item_value(item, slot)` | a getter of the item's vtable that returns a word, such as `MediaItem_duration_method` |
| `rv_item_text(item, slot, string)` | a getter that fills a NativeString, such as `MediaItem_title_method`: its UTF-8, NULL when empty; the caller destroys `string` once done with the text |
| `rv_player_lock()`, `rv_player_unlock(player)` | `lock` takes the MediaPlayer's mutex, which stops the playback task changing the track or list during a read, and returns the player; `unlock` releases it |
| `rv_player_playing()` | 1 while the player plays, 0 when it is stopped or paused |
| `rv_input_idle_ms()` | milliseconds since the backlight timer last restarted. Every button or wheel input restarts it, on battery and on external power. Playback does not restart it. It counts up to about 71 minutes and then starts again from 0 |
| `rv_player_current(player, item)` | the playing item, invalid when nothing plays |
| `rv_model_item(model, row, item)` | a row of a song model |
| `rv_player_position_of(player, item, &ms)` | with the player locked: 1 when `item` views the record that plays, with `ms` its position |
| `rv_controller_push(ctx->controller, screen)` | pushes an Apple screen controller above the one a callback runs in |
| `RV_METHOD(object, offset, type)` (`rv_api.h`) | the method at a vtable offset of the symbols header as a function pointer of `type` |

Copy a title into a buffer with `rv_copy_utf8`; see [Value formatting](README.md#value-formatting).

`rv_input_idle_ms()` with `rv_player_playing()` tells whether the iPod is in use, for work that should wait until it is not.

## Library reload

`rv_media_library_reload(self)` runs Apple's music reload, the same one that follows disk mode.

- Playback stops.
- The core's loading screen shows the load's progress, titled with the extension's name. It is a [progress screen](ui.md#progress-screens).
- The load ends on the main menu.

| Returns | When |
|---|---|
| `RV_OK` | the reload started |
| `RV_CONFLICT` | a sync, disk mode or a load is in progress |
| `RV_NO_MEMORY` | the loading screen fails to open |

Call it when the extension's import hooks missed a library that loaded before the extension was turned on. Its hooks then see every record.

`rv_media_library_reload_offer(self, title, detail, later, arg)` asks first. The core's dialog shows "Reload the music library?" under `title`, with `detail` beneath. Its buttons are Reload and Later, with Later highlighted.

- Reload starts the reload. Its loading screen opens above the dialog under `title`. The load's finish pops both.
- Later calls `later(arg)` and closes the dialog. `later` may be NULL. It must not push or pop a screen.
- Menu closes the dialog without calling `later`.
- Keep `title` and `detail` valid while the dialog is open. When the module or heap block holding them goes, the dialog forgets them and closes if it is on top.

| Returns | When |
|---|---|
| `RV_OK` | the dialog opened |
| `RV_CONFLICT` | the dialog is open or the library is busy |
| `RV_NO_MEMORY` | the dialog fails to open |
| `RV_BAD_ARGUMENT` | `title` is NULL |
