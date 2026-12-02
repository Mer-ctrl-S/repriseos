# Device

| Call | |
|---|---|
| `eapp_alloc`, `eapp_realloc`, `eapp_free` | Blocks of the app's heap of `HEAP_KIB`. They return NULL when no block fits. All blocks are freed when the app ends |
| `eapp_ticks_ms` | Milliseconds since the app's init |
| `eapp_sleep_ms` | Blocks for at least that long. 0 yields |
| `eapp_platform` | iPod video, nano 3G or classic. The emulator reports the classic |
| `eapp_external_power` | 1 while a computer or charger powers the iPod over the cable. The emulator counts only its adapter mode |
| `eapp_battery_level` | 0 to 100 in the host's 22 steps, -1 before the host has a reading. The host is asked at most once a second |
| `eapp_language` | The locale code of the Settings > Language entry, below |
| `eapp_name` | The package's name as Extras lists it, in the current language when the manifest has it |
| `eapp_log`, `eapp_logf` | A line on the host's debug console, `qemu.log` in the emulator's run folder |
| `eapp_format`, `eapp_format_list` | `%d %i %u %x %X %c %s %%` with the `-` and `0` flags, a width and a precision for `%s`, into a buffer. Returns the whole length like `snprintf` |

## Clock

`eapp_date_time` fills year, month, day, hour, minute and second in local time. Until the user sets the clock, the host reports a fixed default date. `eapp_clock_24h` reads the clock setting.

`eapp_format_time` writes the time in at most `EAPP_TIME_TEXT_SIZE` bytes. In 12-hour mode it writes "9:05 PM", without a leading zero. In 24-hour mode it writes "21:05", with two-digit hours. The SDK font has every character it writes.

## Backlight

`eapp_set_backlight_level` (0 to 100) changes the user's Brightness setting. The setting stays after the app ends. The level query reports only what the app set, so an app cannot restore the user's level. Set the level only when the user asks.

`eapp_set_backlight_dimmed(1)` caps the level at 20. The cap ends with `eapp_set_backlight_dimmed(0)` or when the app ends. The backlight timer of Settings keeps running. An app cannot keep the backlight on or turn it off.

## Languages

`eapp_language` returns one of en_US, da_DK, de_CH, de_DE, es_ES, fi_FI, fr_BE, fr_CH, fr_FR, it_IT, ja_JP, ko_KR, nl_BE, nl_NL, no_NO, pt_PT, sv_SE, zh_CN, zh_TW, cs_CZ, el_GR, hu_HU, pl_PL, ru_RU and tr_TR.
