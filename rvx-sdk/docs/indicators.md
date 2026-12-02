# Status indicators

A status indicator is a short mark on Now Playing, in the top-right corner before Apple's shuffle and repeat glyphs. Sleep Timer shows the minutes left and a moon there.

```c
static const struct rv_indicator indicators[] = {
    {.text = minutes_left, .icon = RV_BITMAP("moon"), .available = running},
};

static const struct rv_descriptor extension = {
    .size = sizeof extension,
    RV_INDICATORS(indicators),
};
```

| Field | |
|---|---|
| `text` | the text, such as `"30"`; NULL, or a NULL or empty result, for none |
| `icon` | a `kind = "indicator"` asset, drawn after the text |
| `available` | 0 hides the indicator; NULL shows it always |

The core draws the text in the glyphs' font and both parts in the glyphs' ink. A theme and dark mode reach the indicators as they reach the glyphs. Indicators follow the extensions' load order, then their order in the list. Only the main module declares indicators.

The core asks `available` and `text`, with only `ctx->self` set, on the UI task: whenever Now Playing asks for its glyphs, and on `rv_ui_refresh(self, NULL)`. Call that when the text or the availability changes, for example from a timer. `available` and `text` must not call `rv_ui_refresh`.

| Limit | |
|---|---|
| Indicators shown | 8 in all; those past 160 px are left out |
| Text | one line of about 60 px |

## Icon

An indicator icon is a mask of at most 32 x 14, made like a Settings icon: the PNG's alpha, or the gray level of an opaque grayscale PNG. Its `preload` must be `always`, so Now Playing draws it without reading the disk. See [Assets](assets.md).

```toml
[[asset]]
name = "moon"
file = "assets/moon.png"
kind = "indicator"
```

## Memory

The core holds the composed image Now Playing shows and the one before it. Each text is drawn on a scratch that is freed before the next one.
