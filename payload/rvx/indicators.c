/* SPDX-License-Identifier: GPL-3.0-only */

/* Status indicators on Now Playing.
 *
 * Now Playing asks for the shuffle icon as a bitmap. The runtime hands back
 * one bitmap with the extensions' indicators in front of the shuffle icon.
 *
 * Indicators take the shuffle icon's colour, so themes and dark mode apply.
 *
 * Now Playing keeps drawing the old bitmap until it asks again, so a replaced
 * one is freed one answer later. */

#include "internal.h"
#include "osos.h"
#include "screen.h"
#include "../../rvx-sdk/osos-2.0.5.h"
#include "../../rvx-sdk/rv_api.h"
#include "../../rvx-sdk/rv_sites.h"

enum {
    HEIGHT = 14,    /* the shuffle icon's */
    ICON_WIDTH = 32,
    ICON_GAP = 3,   /* between an indicator's text and its icon */
    CHAIN_GAP = 5,  /* between indicators, as between shuffle and repeat */
    MAX_WIDTH = 160,
    PARTS = 8,
    LEVELS = 33,
    INK = 0xce,       /* the shuffle icon's most opaque level */
    SCRATCH_W = 64,   /* text wider than this is clipped */
    SCRATCH_H = 24,
    FONT_SIZE = 0x40, /* bold, as tall as the glyphs beside it */
};

typedef void *(*bitmap_fn)(void *);
typedef void *(*source_fn)(void *, void *, const void *);

static uint32_t font[2];
static uint8_t font_built, bound, stale;
static uint8_t *built, *previous; /* the bitmap handed out last, and the one before */
static u32 built_key;

/* One indicator ready to copy: its text as opacity bytes, text_w per row,
 * and its icon bitmap, owned by icon_owner. Either may be missing. */
struct part {
    uint8_t *text;
    int text_w, text_h;
    Pkg *icon_owner;
    uint8_t *icon;
    int icon_w, icon_h, width;
};

static u32 word(const uint8_t *p)
{
    return p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}

static void put_word(uint8_t *p, u32 value)
{
    for (unsigned i = 0; i < 4; i++)
        p[i] = (uint8_t)(value >> (8 * i));
}

/* FNV-1a over the four bytes of `value`. */
static u32 mix(u32 hash, u32 value)
{
    for (unsigned i = 0; i < 4; i++)
        hash = (hash ^ (uint8_t)(value >> (8 * i))) * 16777619u;
    return hash;
}

/* A zeroed block counted to the runtime. */
static uint8_t *zeroed(u32 bytes)
{
    uint8_t *b = rvx_alloc(NULL, bytes);
    if (b)
        NATIVE_CALL(Memory_Zero)(b, (int32_t)bytes);
    return b;
}

/* Fills in a bitmap header. The block arrives zeroed. */
static void header(uint8_t *b, uint16_t format, uint16_t stride, uint16_t depth, u32 width,
                   u32 height, u32 payload)
{
    b[BMap_format] = (uint8_t)format;
    b[BMap_format + 1] = (uint8_t)(format >> 8);
    b[BMap_stride] = (uint8_t)stride;
    b[BMap_stride + 1] = (uint8_t)(stride >> 8);
    b[BMap_depth] = (uint8_t)depth;
    put_word(b + BMap_bounds + 8, height);
    put_word(b + BMap_bounds + 12, width);
    put_word(b + BMap_payload_bytes, payload);
}

/* Draws `text` and returns one opacity byte per pixel, cropped to
 * *ink_w x *ink_h. NULL when nothing was drawn. */
static uint8_t *draw_text(const char *text, int *ink_w, int *ink_h)
{
    uint8_t *scratch = zeroed(BMap_payload + SCRATCH_W * SCRATCH_H * 4);
    if (!scratch)
        return NULL;
    header(scratch, BMapFormat_BGRA8888, SCRATCH_W * 4, 32, SCRATCH_W, SCRATCH_H,
           SCRATCH_W * SCRATCH_H * 4);
    u32 storage[Bitmap_bytes / 4], context[GraphicsContext_bytes / 4];
    ((bitmap_fn)ADDR_Bitmap_Construct)(storage);
    ((source_fn)ADDR_GraphicsContext_InitFromBitmapResource)(context, storage, scratch);
    uint8_t *pixels = scratch + BMap_payload;
    for (int i = 0; i < SCRATCH_W * SCRATCH_H * 4; i++)
        pixels[i] = 0xff;
    static const uint8_t black[4] = {0, 0, 0, 0xff};
    if (!font_built) {
        osos_font_construct(font, "Helvetica", FONT_SIZE, 1);
        font_built = 1;
    }
    osos_graphics_set_font(context, font);
    osos_graphics_set_color(context, black);
    osos_graphics_set_mode(context, GraphicsDrawMode_Text);
    osos_graphics_set_pen(context, 2, 2 + osos_graphics_font_ascent(context));
    osos_graphics_draw_text(context, text);
    ((bitmap_fn)ADDR_GraphicsContext_Destroy)(context);
    ((bitmap_fn)ADDR_Bitmap_Destroy)(storage);

    /* Written in place: each byte goes at or before the pixel it comes from. */
    int left = SCRATCH_W, right = -1, top = SCRATCH_H, bottom = -1;
    for (int i = 0; i < SCRATCH_W * SCRATCH_H; i++) {
        uint8_t c = 0xff - pixels[i * 4 + 2];
        scratch[i] = c;
        if (c) {
            int x = i % SCRATCH_W, y = i / SCRATCH_W;
            left = x < left ? x : left;
            right = x > right ? x : right;
            top = y < top ? y : top;
            bottom = y > bottom ? y : bottom;
        }
    }
    int w = right - left + 1, h = bottom - top + 1;
    uint8_t *ink = right < 0 ? NULL : rvx_alloc(NULL, (u32)(w * h));
    for (int y = 0; ink && y < h; y++)
        for (int x = 0; x < w; x++)
            ink[y * w + x] = scratch[(top + y) * SCRATCH_W + left + x];
    rvx_free(NULL, scratch);
    if (ink) {
        *ink_w = w;
        *ink_h = h;
    }
    return ink;
}

static uint8_t level(u32 coverage)
{
    return (uint8_t)((coverage * (LEVELS - 1) + 127) / 255);
}

/* 1 when the shuffle icon is in a format this file can copy. */
static int glyph_usable(const uint8_t *g, int *w, int *h)
{
    const int32_t top = (int32_t)word(g + BMap_bounds), left = (int32_t)word(g + BMap_bounds + 4);
    *h = (int32_t)word(g + BMap_bounds + 8) - top;
    *w = (int32_t)word(g + BMap_bounds + 12) - left;
    return g[BMap_format] == (uint8_t)BMapFormat_Indexed8 && !g[BMap_format + 1] &&
           g[BMap_depth] == 8 && !top && !left && *w > 0 && *h > 0 && *h <= HEIGHT &&
           word(g + BMap_payload) <= 256;
}

/* The opacity of the shuffle icon at (x, y), as one of our levels. */
static uint8_t glyph_level(const uint8_t *g, int x, int y)
{
    u32 colors = word(g + BMap_payload), stride = g[BMap_stride] | g[BMap_stride + 1] << 8;
    uint8_t index = g[BMap_payload + 4 + colors * 4 + y * stride + x];
    if (index >= colors)
        return 0;
    u32 alpha = g[BMap_payload + 4 + index * 4 + 3];
    u32 l = (alpha * (LEVELS - 1) + INK / 2) / INK;
    return (uint8_t)(l < LEVELS ? l : LEVELS - 1);
}

/* The shuffle icon's colour; black when it can't be read. */
static u32 glyph_ink(const uint8_t *g)
{
    int w, h;
    if (!g || !glyph_usable(g, &w, &h))
        return 0;
    u32 colors = word(g + BMap_payload), best = 0, ink = 0;
    for (u32 i = 0; i < colors; i++) {
        const uint8_t *entry = g + BMap_payload + 4 + i * 4;
        if (entry[3] > best) {
            best = entry[3];
            ink = word(entry) & 0xffffff;
        }
    }
    return ink;
}

static const struct rv_indicator *indicators_of(const Pkg *p, u32 *count)
{
    const struct rvx_descriptor *d =
        p->state == 2 && !p->modules[0].loading ? p->modules[0].desc : NULL;
    *count = d ? d->indicator_count : 0;
    return d ? (const struct rv_indicator *)d->indicators : NULL;
}

/* Asks each running extension which indicators show and what they say. Fills
 * in at most PARTS texts, icons and owners and returns the count. */
static u32 collect(const char **texts, const struct rv_bitmap **icons, Pkg **from)
{
    u32 n = 0;
    for (Pkg *p = rvx_packages; p; p = p->next) {
        u32 count;
        const struct rv_indicator *list = indicators_of(p, &count);
        for (u32 i = 0; i < count && n < PARTS; i++) {
            const struct rv_indicator *d = &list[i];
            struct context ctx = {p, NULL, NULL, NULL, -1, NULL};
            u32 outer = rvx_enter(p);
            int shown = !d->available || d->available((const struct rv_context *)&ctx);
            const char *text = shown && d->text ? d->text((const struct rv_context *)&ctx) : NULL;
            rvx_leave(outer);
            const struct rv_bitmap *icon = d->icon && d->icon->asset ? d->icon : NULL;
            if (!shown || ((!text || !*text) && !icon))
                continue;
            texts[n] = text && *text ? text : NULL;
            icons[n] = icon;
            from[n] = p;
            n++;
        }
    }
    return n;
}

/* An indicator's icon bitmap, owned by `p`: one opacity byte per pixel, at
 * most ICON_WIDTH x HEIGHT. NULL when it is missing or has another format. */
static uint8_t *icon_load(Pkg *p, const struct rv_bitmap *bitmap)
{
    u32 bytes = 0;
    uint8_t *b = rvx_bitmap_load(p, bitmap->asset, &bytes);
    if (!b)
        return NULL;
    const int32_t *bounds = (const int32_t *)(b + BMap_bounds);
    u32 stride = bytes >= BMap_payload ? *(const uint16_t *)(b + BMap_stride) : 0;
    if (bytes >= BMap_payload && *(const uint16_t *)(b + BMap_format) == BMapFormat_Mask8 &&
        *(const uint16_t *)(b + BMap_depth) == 8 && !bounds[0] && !bounds[1] &&
        bounds[2] > 0 && bounds[2] <= HEIGHT && bounds[3] > 0 && bounds[3] <= ICON_WIDTH &&
        stride >= (u32)bounds[3] && stride * (u32)bounds[2] <= bytes - BMap_payload)
        return b;
    rvx_free(p, b);
    return NULL;
}

static void release(struct part *parts, u32 n)
{
    for (u32 i = 0; i < n; i++) {
        if (parts[i].text)
            rvx_free(NULL, parts[i].text);
        if (parts[i].icon)
            rvx_free(parts[i].icon_owner, parts[i].icon);
    }
}

/* The opacity of one indicator at (x, y). */
static uint8_t part_level(const struct part *p, int x, int y)
{
    if (x < p->text_w) {
        int ty = (HEIGHT - p->text_h) / 2; /* text taller than HEIGHT is cut off */
        return y >= ty && y < ty + p->text_h ? level(p->text[(y - ty) * p->text_w + x]) : 0;
    }
    int ix = p->text_w + (p->text ? ICON_GAP : 0), iy = (HEIGHT - p->icon_h) / 2;
    if (!p->icon || x < ix || y < iy || y >= iy + p->icon_h)
        return 0;
    u32 stride = p->icon[BMap_stride] | p->icon[BMap_stride + 1] << 8;
    return level(p->icon[BMap_payload + (u32)(y - iy) * stride + (u32)(x - ix)]);
}

/* Records `image` as the bitmap handed out, NULL when Now Playing gets
 * Apple's own icon. Frees the bitmap from two answers ago, which Now Playing
 * no longer uses. */
static void hand_out(uint8_t *image)
{
    if (image == built)
        return;
    if (previous)
        rvx_free(NULL, previous);
    previous = built;
    built = image;
}

/* The combined bitmap: the indicators, then Apple's `shuffle` icon of
 * glyph_w x glyph_h (NULL while shuffle is off). Reused while nothing
 * changed. NULL when no indicator shows or memory ran out. */
static const void *compose(const uint8_t *shuffle, int glyph_w, int glyph_h)
{
    const char *texts[PARTS];
    const struct rv_bitmap *icons[PARTS];
    Pkg *from[PARTS];
    u32 n = collect(texts, icons, from);
    if (!n) {
        hand_out(NULL);
        return NULL;
    }
    const uint8_t *stock =
        shuffle ? shuffle
                : NATIVE_CALL(ResourceService_GetBitmap)(NATIVE_CALL(UI_GetResourceService)(),
                                                         RES_NowPlaying_Classic_Shuffle_Image);
    u32 ink = glyph_ink(stock);
    u32 key = mix(mix(2166136261u, ink), (u32)shuffle);
    for (u32 i = 0; i < n; i++) {
        key = mix(mix(key, (u32)from[i]), icons[i] ? (u32)icons[i]->asset : 0);
        for (const char *c = texts[i]; c && *c; c++)
            key = (key ^ (uint8_t)*c) * 16777619u;
        key = mix(key, 0);
    }
    if (built && !stale && key == built_key)
        return built;

    struct part parts[PARTS];
    int width = shuffle ? CHAIN_GAP + glyph_w : 0;
    u32 shown = 0;
    for (u32 i = 0; i < n; i++) {
        struct part *p = &parts[shown];
        NATIVE_CALL(Memory_Zero)(p, sizeof *p);
        if (texts[i])
            p->text = draw_text(texts[i], &p->text_w, &p->text_h);
        if (icons[i] && (p->icon = icon_load(from[i], icons[i]))) {
            p->icon_owner = from[i];
            p->icon_h = (int32_t)word(p->icon + BMap_bounds + 8);
            p->icon_w = (int32_t)word(p->icon + BMap_bounds + 12);
        }
        p->width = p->text_w + (p->text && p->icon ? ICON_GAP : 0) + p->icon_w;
        int add = p->width + (shown ? CHAIN_GAP : 0);
        if (!p->width || width + add > MAX_WIDTH) {
            release(p, 1);
            continue;
        }
        width += add;
        shown++;
    }
    u32 pixels = BMap_payload + 4 + LEVELS * 4;
    uint8_t *b = shown ? zeroed(pixels + (u32)(width * HEIGHT)) : NULL;
    if (!b) {
        release(parts, shown);
        hand_out(NULL);
        return NULL;
    }
    header(b, BMapFormat_Indexed8, (uint16_t)width, 8, (u32)width, HEIGHT,
           4 + LEVELS * 4 + (u32)(width * HEIGHT));
    put_word(b + BMap_payload, LEVELS);
    for (unsigned i = 0; i < LEVELS; i++)
        put_word(b + BMap_payload + 4 + i * 4, ink | (u32)(i * INK / (LEVELS - 1)) << 24);
    uint8_t *out = b + pixels; /* zeroed, so the gaps stay transparent */
    int x0 = 0;
    for (u32 i = 0; i < shown; i++) {
        for (int y = 0; y < HEIGHT; y++)
            for (int x = 0; x < parts[i].width; x++)
                out[y * width + x0 + x] = part_level(&parts[i], x, y);
        x0 += parts[i].width + CHAIN_GAP;
    }
    if (shuffle)
        for (int y = 0; y < glyph_h; y++)
            for (int x = 0; x < glyph_w; x++)
                out[y * width + x0 + x] = glyph_level(shuffle, x, y);
    release(parts, shown);
    hand_out(b);
    built_key = key;
    stale = 0;
    return built;
}

/* (model, type, property, out): Now Playing asks its model for a property.
 * The shuffle icon is swapped for the combined bitmap. */
static u32 property(u32 model, u32 type, u32 which, u32 out, const void *next)
{
    u32 handled = rvx_next(next, model, type, which, out, 0, 0);
    if (type != Property_Bitmap || which != Property_ShuffleImage)
        return handled;
    const uint8_t *shuffle = handled ? *(const uint8_t **)out : NULL;
    int w = 0, h = 0;
    if (shuffle && !glyph_usable(shuffle, &w, &h))
        return handled;
    const void *image = compose(shuffle, w, h);
    if (!image)
        return handled;
    *(const void **)out = image;
    return 1;
}

/* Runs first, so it sees the icon other filters return. */
static const struct rvx_hook property_hook = {RV_SITE_NowPlayingModel_Property_slot,
                                              (u32)property, INT16_MIN, 0, 0};

/* Tells Now Playing to ask for the shuffle icon again. */
static void notify(void)
{
    void *model = *(void **)ADDR_NowPlayingModel_Instance;
    if (model)
        NATIVE_CALL(Model_Notify)(model, Property_Bitmap, Property_ShuffleImage);
}

void rvx_indicators_bind(void)
{
    for (Pkg *p = rvx_packages; p && !bound; p = p->next) {
        u32 count;
        if (indicators_of(p, &count) && count) {
            rvx_bind_core(&property_hook);
            bound = 1;
        }
    }
}

void rvx_indicators_refresh(Pkg *p)
{
    u32 count;
    if (!bound || (p && (!indicators_of(p, &count) || !count)))
        return;
    stale = 1;
    notify();
}
