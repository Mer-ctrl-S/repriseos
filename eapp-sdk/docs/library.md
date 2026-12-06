# Library

`eapp_media.h` reads the iPod's music library, songs only. Videos, podcasts, audiobooks and iTunes U are left out.

## Selection

Reads work on a selection that starts as the whole library. `eapp_media_select(list, index)` narrows it by a list entry, such as an artist, an album or a playlist. Selections add up. `eapp_media_reset` returns to the whole library. To go back one level, reset and select again. An index is valid until the next select, reset, order change or playlist edit. Selections leave the Music menus unchanged.

The lists are `EAPP_MEDIA_ARTISTS`, `ALBUMS`, `GENRES`, `COMPOSERS`, `TV_SHOWS`, `SEASONS`, `TRACKS` and `PLAYLISTS`. `eapp_media_count(list)` builds the list for the selection. `eapp_media_name(list, index, out, capacity)` reads an entry. The first count after a selection walks every track and is slow on a large library. Later counts and reads are quick. Count once, then read the visible rows.

`eapp_media_set_order` sorts the tracks list by title, artist, album or genre. `EAPP_MEDIA_ORDER_LIST` keeps the list's own order. After selecting an unshuffled playlist, that is the playlist's order. A reset keeps the order. Music > Songs and the Music playlists keep their own order. Set the order before reading the list.

## Tracks and playlists

| Call | |
|---|---|
| `eapp_media_track_open(index)` | A track of the selection |
| `eapp_media_track_find(id)` | By the iTunes persistent id from `eapp_media_track_id` |
| `eapp_media_playlist_open(index)`, `eapp_media_playlist_find(id)` | The same for playlists |
| `eapp_media_track_close`, `eapp_media_playlist_close` | Close one |
| `eapp_media_track_valid`, `eapp_media_playlist_valid` | Returns 1 while the object stands for its entry. A sync or a library edit can end that |
| `eapp_media_track_set_rating`, `set_bookmark_ms`, `count_play`, `count_skip` | Write to the library. Ratings are 0 to `EAPP_MEDIA_RATING_MAX` |
| `eapp_media_playlist_remove_track` | Removes an entry from a playlist |

Objects live in the iPod's memory, outside the app's heap. Close each one when it leaves the screen. Keep open only the objects on screen. The host frees the rest when the app ends.

Text fields are copied as UTF-8. A field that is too long is cut before the first character that overflows. The call returns the full length. A result of `capacity` or more means the text was cut. `EAPP_MEDIA_TEXT_SIZE` fits every track field except a podcast URL.

## Covers and photos

A `struct eapp_media_image` comes from one of these calls:

| Call | Image |
|---|---|
| `eapp_media_artwork_find(track_id)` | A track's cover |
| `eapp_media_album_artwork_open(index)` | An album's cover |
| `eapp_media_photo_open(album, index)` | A photo by album and index |
| `eapp_media_photo_find(id)` | A photo by id |

`eapp_media_image_load(image, max_width, max_height)` reads the largest thumbnail within that size, or the smallest when none fits. It reads from disk on the app's task. Only plain RGB565 thumbnails load. `eapp_media_picture_bitmap` returns the pixels as a `struct eapp_bitmap` for [drawing](drawing.md). The pixels take about width x height x 2 bytes of the iPod's memory until `eapp_media_picture_free`. A 200 x 200 cover takes 80 KB.

## Players

`eapp_user_count`, `id`, `name`, `add`, `rename` and `remove` edit the host's player list. Every game shares this list. A player has a fixed id and a name shorter than `EAPP_USER_NAME_SIZE` bytes. Indexes shift when a player is removed. The host writes the list to disk when the iPod enters or leaves disk mode, and at a few other events. A restart before that can lose a change. Keep scores and other per-player data in the app's data files, keyed by the id.
