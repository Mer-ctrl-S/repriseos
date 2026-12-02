# Settings

Settings are declared in the descriptor. The core stores them under the extension's id and keeps them across boots.

| Call | |
|---|---|
| `rv_setting_get_int(self, key)` | the value as the Settings rows show it, see [Labels](#labels) |
| `rv_setting_set_int(self, key, value)` | clamps to the declared range and stores; when the value changed, redraws the rows that show the setting and calls `setting_changed(key)` |
| `rv_setting_read(self, key, out, capacity)` | copies at most `capacity` bytes and returns how many, 0 when absent |
| `rv_setting_write(self, key, type, data, size)` | stores raw bytes, for strings and blobs; at most 255 |

## Labels

| Macro | Declares |
|---|---|
| `RV_SETTING_LABELLED(key, label, fallback, labels)` | an int setting with named values and no screen; its `RV_ROW_SETTING` row shows the chosen label and steps to the next one when chosen, after the last back to the first, as Settings > Shuffle does |
| `RV_SETTING_CHOICE` | a labelled setting with a choice screen, which the row opens |
| `RV_SETTING_SLIDER` | a labelled setting with a slider screen, which the row opens |
| `RV_SETTING_MULTI` | a labelled setting with a multi-choice screen, which the row opens |
| `RV_SETTING_LABELLED_SCREEN` | a labelled setting that takes the screen kind and the maximum itself |

A pane with `.caption_setting = key`, a menu entry's or a list row's, shows the value's label as its caption. With `.captions` it shows the value's caption (see below). For a bool or an unlabelled int it shows On or Off.

The generated screen shows the picture of the pane that opened it, the menu entry's or the list row's. A computed `.bitmap_for` gives it none. Declare an `RV_SCREEN_CHOICE`, `RV_SCREEN_SLIDER` or `RV_SCREEN_MULTI_CHOICE` for the key to give it an id, a transition, callbacks, a title, a picture or a caption of its own. A screen the main module declares for the key takes the generated one's place.

`.captions` after a labelled setting's arguments gives each value a line that describes it.

- A pane with `.caption_setting = key` shows the value's caption in place of its label.
- The setting's choice screen shows the highlighted choice's caption in its pane.
- Rows keep the labels.
- A multi-choice shows no captions.
- A NULL entry shows the label.

`.available = fn` after a labelled setting's arguments hides values. `fn(ctx, value)` decides whether value `value` shows, with only `ctx->self` set. The core asks it whenever a row, pane or screen reads the setting.

- A hidden value has no row on the choice or multi-choice screen, and a stepping row skips it.
- A stored value that is hidden stays stored. Rows, panes and `rv_setting_get_int` read it as the fallback, or as the first shown value when the fallback is hidden too.
- A multi-choice keeps its bits as they are.
- A slider shows every value.

`.label_text = fn` and `.caption_text = fn` after a labelled setting's arguments replace a value's label or caption at run time. `fn(ctx, value)` returns the text of value `value`, or NULL for the declared one, with only `ctx->self` set. The core asks it whenever a row, pane or screen shows the value. Rows and a slider ask for the label. A pane with `.caption_setting` and a choice screen's pane ask for the caption.

```c
static const char *const order_labels[] = {"Name", "Year"};
static const char *const order_captions[] = {"Albums A to Z", "Oldest Albums First"};
static const struct rv_setting settings[] = {
    RV_SETTING_CHOICE(KEY_ORDER, "Order", 0, order_labels, .captions = order_captions),
};
```

## `setting_changed`

The descriptor's `setting_changed(key)` runs after the user changes a setting. It also runs after the extension's own `rv_setting_set_int` or `rv_setting_write` changes one. It runs with `RV_SETTING_KEY_ALL` once the main module has loaded and after Reset All Settings. Build anything derived from settings, such as DSP coefficients, there.

A setting read in the main module's entry gets no fallback, because the declarations are unknown at that point.

## Visibility

| To hide | Use |
|---|---|
| a row of the extension's list screen | the screen's `.list.available` |
| an entry in Apple's menus, or a hosted row | `.shown_by`, a bool setting the user or the extension sets; the row shows while it is on |
| a context menu row | its `.available` |
| a value of a labelled setting | the setting's `.available` |
| a dynamic list row | the `count` and `row` callbacks |
