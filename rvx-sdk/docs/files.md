# Files

Each extension has a data folder, `/Reprise/Data/Extensions/<id>/`. Games and apps keep theirs in `/Reprise/Data/Games/gamedata_RW/<id>/` and `/Reprise/Data/Apps/appdata_RW/<id>/`. A file name is a path inside the data folder, such as `presets/rock.bin`. A name with a `..` step returns `RV_BAD_ARGUMENT`.

For files the listener copies onto the iPod, an extension names a content folder in its manifest, `content = "Themes"` (or a list). It then reads `/Reprise/Themes/` with `rv_content_open` and `rv_content_list`, using names such as `Themes/example.rvt`. Content folders are read-only and have one owner. A second enabled extension naming the same folder does not load and shows Conflict in Settings > Extensions.

`rv_firmware_open` opens the booted firmware, `/Reprise/Firmware/reprise.bin`, where themes read stock artwork. Handles from `rv_content_open`, `rv_firmware_open` and `rv_asset_open` ([Assets](assets.md)) work with `rv_file_read`, `rv_file_seek` and `rv_file_close`.

For anything else on the disk, use Apple's file functions from the symbols header.

| Call | |
|---|---|
| `rv_file_open(self, name, mode, &file)` | opens a path inside the folder for reading or writing; writing creates the folders above it |
| `rv_file_read`, `rv_file_write`, `rv_file_seek`, `rv_file_close` | work on the handle |
| `rv_file_delete` | removes a file |
| `rv_folder_list` | lists a folder |
| `rv_content_open(self, name, &file)` | opens a file of a content folder for reading |
| `rv_content_list(self, name, each, arg)` | lists a content folder, or a folder inside it |
| `rv_firmware_open(self, &file)` | opens the booted firmware image for reading |
