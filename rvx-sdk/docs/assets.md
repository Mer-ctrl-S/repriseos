# Assets

`[[asset]]` tables in `manifest.toml` put files into the `.rvx`. A `.png` becomes a bitmap, anything else data.

| Key | Meaning |
|---|---|
| `name` | how the extension refers to it, `[a-z0-9_-]{1,31}` |
| `file` | the source file |
| `preload` | when the asset is read into RAM with the main module: `always`, for what a hook needs without disk access; `optional` (the default), read on request; `never` (the default with `compress = false`), read on request, for large or rarely used assets |
| `kind` | what the bitmap is drawn as; see the table below |
| `compress = false` | data only: stored raw so `rv_asset_read` can seek in it; `preload` must be `never`. Bitmaps are always compressed |

| `kind` | Bitmap |
|---|---|
| `"icon"` | a 78 x 121 Settings icon mask the system draws in its own colour, from the PNG's alpha or, if opaque grayscale, its gray level |
| `"picture"` | a colour picture of 119 x 119, 142 x 87, 130 x 128, 146 x 110 or 132 x 145; the size picks the pane's shape (see [Menu placement](menus.md#the-pane)) |
| `"badge"` | the 20 x 16 badge before the 146 x 110 pane's count line |
| `"indicator"` | a mask of at most 32 x 14 for a [status indicator](indicators.md), made like an icon; its `preload` must be `always`, so Now Playing draws it without reading the disk |

The packer rejects other sizes.

| Call | |
|---|---|
| `rv_asset_load(self, name, &bytes)` | a decoded copy, freed with `rv_free` |
| `rv_asset_read(self, name, offset, out, bytes, &got)` | part of an asset stored with `compress = false`; `got` is the count copied |
| `rv_asset_open(self, name, &file)` | such an asset, with `preload = "never"`, as a handle for `rv_file_read`, `rv_file_seek` and `rv_file_close`, offsets from its start |
| `RV_BITMAP("name")` | a bitmap for `rv_gfx_bitmap`, pane `.bitmap` fields and an indicator's `.icon` |

Decoded bitmaps count against the extension's memory. Of its pane pictures, a menu holds only the one on screen decoded. A canvas holds its bitmaps decoded while it is open. `rv_gfx_bitmap` decodes a bitmap on its first draw only.

## Asset provider

`rv_asset_set_provider(self, &provider)` lets a theme replace any extension's bitmap assets, Settings icons and canvas bitmaps alike. The `struct rv_asset_provider` of `rv_theme.h` has three optional functions. The core calls them with the owner extension's id hash and the asset's name hash, both 32-bit FNV-1a. The core's own bitmaps are owned by the hash of `"reprise"`.

| Function | Called |
|---|---|
| `replacement` | before the core decodes a bitmap; reports whether the theme has one and how it is stored (`struct rv_asset_stream`: raw or one lz stream in the package format, with stored and decoded sizes) |
| `replacement_read` | to read the replacement's stored bytes; they decode to a whole BMap, its 28-byte header and its rows; returning 0 leaves the core to decode the extension's own |
| `adjust` | on every decoded bitmap, replacements included; may alter it in place, for example to tint a picture or strip an icon's reflection |

- A replacement counts against the holder's memory.
- One extension holds the provider at a time.
- Passing NULL releases it, as does unloading the module or freeing the block that holds the table.
- Setting or releasing it decodes the bitmaps on screen again.

Themes override an asset at `extensions/<id>/<asset>.png`. Keep asset names stable.
