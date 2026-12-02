/* SPDX-License-Identifier: GPL-3.0-only */
/* Adapted from RepriseOS payload/eq_canvas.c (d640115, 93f6a45) by lgreitis. */

#include "rv_canvas.h"

/* A legend swatch is as tall as the labels' capitals and sits on their
 * baseline: the text font's caps are 9 px, 6 px under the header line's top. */
enum { HEADER_TOP = 3, HEADER_HEIGHT = 24, SWATCH = 9, SWATCH_TOP = HEADER_TOP + 6, SCALE_WIDTH = 38 };

/* The colour role of each canvas colour before the zero line. */
static const uint8_t roles[RV_CANVAS_ZERO] = {
    RV_COLOR_BACKGROUND, RV_COLOR_ACCENT_TEXT, RV_COLOR_TEXT, RV_COLOR_HIGHLIGHT_TEXT,
    RV_COLOR_PARAGRAPH,  RV_COLOR_DIM,         RV_COLOR_SEPARATOR, RV_COLOR_FILL,
    RV_COLOR_ACCENT_WASH,
};

void rv_canvas_begin(struct rv_canvas *canvas, int width, int height)
{
    rv_color *colors = canvas->colors;
    canvas->width = width;
    canvas->height = height;
    for (unsigned int i = 0; i < sizeof roles; i++)
        colors[i] = rv_gfx_color(roles[i]);
    colors[RV_CANVAS_ZERO] = rv_gfx_mix(colors[RV_CANVAS_SEPARATOR], colors[RV_CANVAS_DIM], 128);
}

void rv_canvas_rect(const struct rv_canvas *canvas, int x, int y, int width, int height,
                    uint8_t color)
{
    struct rv_rect r = {(int16_t)x, (int16_t)y, (int16_t)width, (int16_t)height};
    rv_gfx_fill(&r, canvas->colors[color]);
}

void rv_canvas_text(const struct rv_canvas *canvas, int x, int y, int width, int height,
                    const char *text, int large, int8_t align, uint8_t color)
{
    struct rv_rect r = {(int16_t)x, (int16_t)y, (int16_t)width, (int16_t)height};
    uint8_t font = large && rv_gfx_measure(RV_FONT_LARGE, text) <= width - 8 ? RV_FONT_LARGE
                                                                          : RV_FONT_TEXT;
    rv_gfx_text_in(&r, font, canvas->colors[color], text, align);
}

void rv_canvas_header(const struct rv_canvas *canvas, const char *title,
                      const struct rv_canvas_legend *legend, unsigned int count)
{
    rv_canvas_text(canvas, 8, HEADER_TOP, canvas->width - 16, HEADER_HEIGHT, title, 0,
                   RV_ALIGN_LEFT, RV_CANVAS_TEXT);
    int x = canvas->width - 8;
    while (count--) {
        int width = rv_gfx_measure(RV_FONT_TEXT, legend[count].label);
        x -= width;
        rv_canvas_text(canvas, x, HEADER_TOP, width, HEADER_HEIGHT, legend[count].label, 0,
                       RV_ALIGN_LEFT, RV_CANVAS_PARAGRAPH);
        x -= 4 + SWATCH;
        rv_canvas_rect(canvas, x, SWATCH_TOP, SWATCH, SWATCH, legend[count].color);
        x -= 10;
    }
}

/* Rounded to the nearest row, a half row away from the row of value 0: a
 * value above zero goes up, one below goes down. */
int rv_plot_y(const struct rv_plot *plot, int value)
{
    int range = plot->top_value - plot->bottom_value, height = plot->bottom - plot->top;
    if (value > plot->top_value)
        value = plot->top_value;
    if (value < plot->bottom_value)
        value = plot->bottom_value;
    int twice = 2 * (plot->top_value - value) * height + range;
    return plot->top + (value > 0 ? twice - 1 : twice) / (2 * range);
}

void rv_plot_grid(const struct rv_canvas *canvas, const struct rv_plot *plot,
                  const char *const *scale, unsigned int lines)
{
    for (unsigned int i = 0; i < lines; i++) {
        int y = plot->top + (int)i * (plot->bottom - plot->top) / ((int)lines - 1);
        rv_canvas_rect(canvas, plot->left, y, plot->points, 1, RV_CANVAS_FILL);
        rv_canvas_text(canvas, 0, y - 9, SCALE_WIDTH, 18, scale[i], 0, RV_ALIGN_CENTER,
                       RV_CANVAS_PARAGRAPH);
    }
}

void rv_plot_ticks(const struct rv_canvas *canvas, const struct rv_plot *plot,
                   const char *const *labels, unsigned int count, int y, int height)
{
    int span = plot->points - 1, steps = (int)count - 1;
    for (unsigned int i = 0; i < count; i++) {
        int x = plot->left + ((int)i * span + steps / 2) / steps;
        rv_canvas_rect(canvas, x, plot->top, 1, plot->bottom - plot->top + 1, RV_CANVAS_FILL);
        /* The last label would run off the canvas centred on its tick, so its
         * box leans left and reaches the edge. */
        if (i + 1 < count)
            rv_canvas_text(canvas, x - 21, y, 42, height, labels[i], 0, RV_ALIGN_CENTER,
                           RV_CANVAS_PARAGRAPH);
        else
            rv_canvas_text(canvas, x - 33, y, canvas->width - (x - 33), height, labels[i], 0,
                           RV_ALIGN_CENTER, RV_CANVAS_PARAGRAPH);
    }
}

/* The row of `value` in 1/256 px, clamped to the plot: rv_plot_y before
 * rounding. The remainder takes the fraction, so no product passes 2^31. */
static int plot_y_q8(const struct rv_plot *plot, int value)
{
    int range = plot->top_value - plot->bottom_value, height = plot->bottom - plot->top;
    if (value > plot->top_value)
        value = plot->top_value;
    if (value < plot->bottom_value)
        value = plot->bottom_value;
    int scaled = (plot->top_value - value) * height;
    return (plot->top << 8) + scaled / range * 256 + scaled % range * 256 / range;
}

static uint32_t isqrt(uint32_t n)
{
    uint32_t root = 0, bit = 1u << 30;
    while (bit > n)
        bit >>= 2;
    while (bit) {
        if (n >= root + bit) {
            n -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
        bit >>= 2;
    }
    return root;
}

/* Pixels down column `at`, or along row `at` when `along_row`, added in order
 * from `start`. Each pixel blends in by the share of it a shape covers. The
 * share is rounded to 32 steps. Neighbours with the same step take one fill. */
struct run {
    const struct rv_canvas *canvas;
    int at, along_row, start, alpha;
    uint8_t color;
};

static void run_flush(struct run *run, int end)
{
    if (run->alpha <= 0 || end <= run->start)
        return;
    int16_t at = (int16_t)run->at, start = (int16_t)run->start, length = (int16_t)(end - run->start);
    struct rv_rect r = run->along_row ? (struct rv_rect){start, at, length, 1}
                                      : (struct rv_rect){at, start, 1, length};
    rv_color c = run->canvas->colors[run->color];
    rv_gfx_fill(&r, run->alpha >= 255 ? c : (c & 0xffffff) | (rv_color)run->alpha << 24);
}

/* `coverage` from 0 to 256 at `position`, the pixel after the last added. */
static void run_add(struct run *run, int position, int coverage)
{
    int steps = (coverage * 32 + 128) >> 8;
    int alpha = steps >= 32 ? 255 : steps <= 0 ? 0 : steps * 8;
    if (alpha != run->alpha) {
        run_flush(run, position);
        run->start = position;
        run->alpha = alpha;
    }
}

/* A segment from (ax, ay) by (dx, dy), in 1/16 px. `inverse` is 2^18 over
 * its length. It measures distances across the segment without a division per
 * pixel. The product of a cross product and `inverse` stays within 32 bits for
 * a distance up to 1024 px. */
struct segment {
    int ax, ay, dx, dy, length2, inverse;
};

static void segment_set(struct segment *segment, int ax, int ay, int bx, int by)
{
    int dx = bx - ax, dy = by - ay, length2 = dx * dx + dy * dy;
    *segment = (struct segment){ax, ay, dx, dy, length2,
                                length2 ? (1 << 18) / (int)isqrt((uint32_t)length2) : 0};
}

/* The square of the distance from (px, py) to the segment, in 1/16 px. */
static int segment_distance2(const struct segment *segment, int px, int py)
{
    int x = px - segment->ax, y = py - segment->ay;
    int dot = x * segment->dx + y * segment->dy;
    if (dot >= segment->length2 && segment->length2) {
        x -= segment->dx;
        y -= segment->dy;
    }
    if (dot <= 0 || dot >= segment->length2)
        return x * x + y * y;
    int cross = x * segment->dy - y * segment->dx;
    int across = (int)(((uint32_t)(cross < 0 ? -cross : cross) * (uint32_t)segment->inverse) >> 18);
    return across * across;
}

/* The share of a pixel, 0 to 256, that a stroke covers. The stroke reaches
 * `half` either side of its centre line. The pixel's centre lies `distance`
 * from that line. Both are in 1/16 px. */
static int stroke_coverage(int distance, int half)
{
    int coverage = (half + 8 - distance) * 16;
    return coverage < 0 ? 0 : coverage > 256 ? 256 : coverage;
}

/* The centre of a plot's stroke at half step `k`, in 1/16 px. It lies
 * `thickness` / 2 under the curve. Even steps are the values' points. An odd
 * step lies halfway between two points, on the cubic through them and their
 * neighbours. A turn between two equal values comes out round. */
static void plot_point(const struct rv_plot *plot, const int16_t *values, int k, int thickness,
                       int *x, int *y)
{
    int i = k >> 1, last = plot->points - 1;
    *x = (plot->left + i) * 16 + 8 + (k & 1) * 8;
    int row = plot_y_q8(plot, values[i]);
    if (k & 1) {
        int before = plot_y_q8(plot, values[i ? i - 1 : 0]);
        int next = plot_y_q8(plot, values[i + 1]);
        int after = plot_y_q8(plot, values[i + 2 <= last ? i + 2 : last]);
        row = (9 * (row + next) - before - after) / 16;
        int top = plot->top << 8, bottom = plot->bottom << 8;
        row = row < top ? top : row > bottom ? bottom : row;
    }
    *y = (row + thickness * 128) >> 4;
}

/* Column by column, each pixel covered by its distance to the nearest of the
 * segments between the half steps. A stroke reaches `reach` half steps either
 * side of a column. A thickness up to 7 keeps `reach` within REACH_MAX. */
enum { REACH_MAX = 8 };
void rv_plot_curve(const struct rv_canvas *canvas, const struct rv_plot *plot,
                   const int16_t *values, int thickness, uint8_t color)
{
    int steps = 2 * plot->points - 1, half = thickness * 8, reach = 2 * ((half + 8 + 15) >> 4);
    if (reach > REACH_MAX)
        reach = REACH_MAX;
    struct segment segments[2 * REACH_MAX];
    for (int i = 0; i < plot->points; i++) {
        int first = 2 * i - reach < 0 ? 0 : 2 * i - reach;
        int last = 2 * i + reach >= steps ? steps - 1 : 2 * i + reach;
        int ax, ay, bx, by, count = 0;
        plot_point(plot, values, first, thickness, &ax, &ay);
        int top = ay, bottom = ay;
        for (int k = first; k < last; k++, count++) {
            plot_point(plot, values, k + 1, thickness, &bx, &by);
            segment_set(&segments[count], ax, ay, bx, by);
            top = by < top ? by : top;
            bottom = by > bottom ? by : bottom;
            ax = bx;
            ay = by;
        }
        /* A plot of one point is a dot. */
        if (!count)
            segment_set(&segments[count++], ax, ay, ax, ay);
        int px = (plot->left + i) * 16 + 8;
        int row = (top - half - 8) >> 4, end = (bottom + half + 8 + 15) >> 4;
        struct run run = {canvas, plot->left + i, 0, row, 0, color};
        for (; row < end; row++) {
            int py = row * 16 + 8, nearest = 0x7fffffff;
            for (int j = 0; j < count; j++) {
                int d = segment_distance2(&segments[j], px, py);
                nearest = d < nearest ? d : nearest;
            }
            run_add(&run, row, stroke_coverage((int)isqrt((uint32_t)nearest), half));
        }
        run_flush(&run, end);
    }
}

/* The line walks its longer axis u a pixel at a time. For a steep line u is
 * y. Each pixel across it within reach is covered by its distance to the
 * line. */
void rv_canvas_line(const struct rv_canvas *canvas, int x0, int y0, int x1, int y1,
                    int thickness, uint8_t color)
{
    int steep = (y1 > y0 ? y1 - y0 : y0 - y1) > (x1 > x0 ? x1 - x0 : x0 - x1);
    int u0 = steep ? y0 : x0, v0 = steep ? x0 : y0, u1 = steep ? y1 : x1, v1 = steep ? x1 : y1;
    if (u0 > u1) {
        int t = u0;
        u0 = u1;
        u1 = t;
        t = v0;
        v0 = v1;
        v1 = t;
    }
    int half = thickness * 8, du = u1 - u0, dv = v1 - v0;
    struct segment segment;
    segment_set(&segment, u0, v0, u1, v1);
    /* Across the line a stroke spans at most sqrt 2 times its width. */
    int spread = (half + 8) * 3 / 2 + 8;
    for (int u = (u0 - half - 8) >> 4; u * 16 <= u1 + half + 8; u++) {
        int pu = u * 16 + 8, along = pu < u0 ? u0 : pu > u1 ? u1 : pu;
        int v = du ? v0 + dv * (along - u0) / du : v0;
        int first = (v - spread) >> 4, end = (v + spread + 15) >> 4;
        struct run run = {canvas, u, steep, first, 0, color};
        for (int w = first; w < end; w++) {
            int d = (int)isqrt((uint32_t)segment_distance2(&segment, pu, w * 16 + 8));
            run_add(&run, w, stroke_coverage(d, half));
        }
        run_flush(&run, end);
    }
}

/* Whether direction (x, y) lies on the turn from `from` to `to`, the way the
 * arc goes, all with y pointing up. */
static int on_turn(int x, int y, int from_x, int from_y, int to_x, int to_y)
{
    int turn = from_x * to_y - from_y * to_x;
    int after_from = from_x * y - from_y * x >= 0, before_to = x * to_y - y * to_x >= 0;
    if (turn > 0 || (turn == 0 && from_x * to_x + from_y * to_y < 0))
        return after_from && before_to;
    if (turn == 0)
        return 1;
    return after_from || before_to;
}

/* Row by row over the ring's span, each pixel covered by how far its centre
 * lies from the circle, in 1/16 px. */
void rv_canvas_arc(const struct rv_canvas *canvas, int cx, int cy, int radius, int from_x,
                   int from_y, int to_x, int to_y, int thickness, uint8_t color)
{
    int half = thickness * 8, inner = radius - half - 16, outer = radius + half + 16;
    for (int y = (cy - outer) >> 4; y * 16 <= cy + outer; y++) {
        int dy = y * 16 + 8 - cy, above = dy < 0 ? -dy : dy;
        if (above > outer)
            continue;
        int far = (int)isqrt((uint32_t)(outer * outer - dy * dy));
        int near = above < inner ? (int)isqrt((uint32_t)(inner * inner - dy * dy)) : 0;
        /* The left and right parts of the ring on this row, or one across the
         * centre where they meet. */
        int spans[2][2] = {{(cx - far) >> 4, (cx - near) >> 4}, {(cx + near) >> 4, (cx + far) >> 4}};
        int count = 2;
        if (spans[0][1] + 1 >= spans[1][0]) {
            spans[0][1] = spans[1][1];
            count = 1;
        }
        for (int s = 0; s < count; s++) {
            struct run run = {canvas, y, 1, spans[s][0], 0, color};
            for (int x = spans[s][0]; x <= spans[s][1]; x++) {
                int dx = x * 16 + 8 - cx;
                int coverage = 0;
                if (on_turn(dx, -dy, from_x, -from_y, to_x, -to_y)) {
                    int off = (int)isqrt((uint32_t)(dx * dx + dy * dy)) - radius;
                    coverage = stroke_coverage(off < 0 ? -off : off, half);
                }
                run_add(&run, x, coverage);
            }
            run_flush(&run, spans[s][1] + 1);
        }
    }
}

static void cells(const struct rv_canvas *canvas, int y, int height, const char *const *titles,
                  const char *const *values, const uint8_t *states, unsigned int count,
                  int stacked)
{
    int width = canvas->width;
    rv_canvas_rect(canvas, 0, y - 1, width, 1, RV_CANVAS_SEPARATOR);
    for (unsigned int i = 0; i < count; i++) {
        int left = (int)i * width / (int)count;
        int cell_width = (int)(i + 1) * width / (int)count - left;
        uint8_t state = states[i] & ~RV_CELL_MUTED;
        uint8_t title_color = RV_CANVAS_PARAGRAPH;
        uint8_t value_color = states[i] & RV_CELL_MUTED ? RV_CANVAS_DIM : RV_CANVAS_TEXT;
        if (i)
            rv_canvas_rect(canvas, left, y, 1, height, RV_CANVAS_SEPARATOR);
        if (state == RV_CELL_EDITING) {
            /* The bar covers the border row above with its top line and the
             * row below with its bottom line, which the next row's border or
             * the canvas edge then takes. */
            struct rv_rect r = {(int16_t)left, (int16_t)(y - 1), (int16_t)cell_width,
                                (int16_t)(height + 2)};
            rv_gfx_bar(&r);
            title_color = value_color = RV_CANVAS_ON_BAR;
        } else if (state == RV_CELL_SELECTED) {
            rv_canvas_rect(canvas, left, y, cell_width, height, RV_CANVAS_ACCENT_WASH);
        }
        if (stacked) {
            rv_canvas_text(canvas, left, y + 5, cell_width, 16, titles[i], 0, RV_ALIGN_CENTER,
                           title_color);
            rv_canvas_text(canvas, left, y + 21, cell_width, 22, values[i], 1, RV_ALIGN_CENTER,
                           value_color);
        } else {
            rv_canvas_text(canvas, left + 12, y, cell_width - 24, height, titles[i], 0,
                           RV_ALIGN_LEFT, title_color);
            rv_canvas_text(canvas, left + 12, y, cell_width - 24, height, values[i], 0,
                           RV_ALIGN_RIGHT, value_color);
        }
    }
}

void rv_canvas_cells(const struct rv_canvas *canvas, int y, int height,
                     const char *const *titles, const char *const *values,
                     const uint8_t *states, unsigned int count)
{
    cells(canvas, y, height, titles, values, states, count, 1);
}

void rv_canvas_fields(const struct rv_canvas *canvas, int y, int height,
                      const char *const *titles, const char *const *values,
                      const uint8_t *states, unsigned int count)
{
    cells(canvas, y, height, titles, values, states, count, 0);
}

enum rv_editor_event rv_editor_input(struct rv_editor *editor, const struct rv_input *input)
{
    switch (input->kind) {
    case RV_INPUT_WHEEL:
        return RV_EDITOR_WHEEL;
    case RV_INPUT_HOLD:
        return RV_EDITOR_CONSUMED;
    case RV_INPUT_PRESS:
        if (input->button == RV_BUTTON_CENTER)
            return RV_EDITOR_CONSUMED;
        if (input->button == RV_BUTTON_MENU && editor->depth) {
            editor->depth--;
            return RV_EDITOR_BACK;
        }
        return RV_EDITOR_IGNORED;
    case RV_INPUT_RELEASE:
        if (input->button != RV_BUTTON_CENTER)
            return RV_EDITOR_IGNORED;
        if (editor->depths <= 1)
            return RV_EDITOR_CONSUMED;
        if (editor->depth + 1 < editor->depths) {
            editor->depth++;
            return RV_EDITOR_DEEPER;
        }
        editor->depth--;
        return RV_EDITOR_BACK;
    case RV_INPUT_LONG_PRESS:
        return input->button == RV_BUTTON_CENTER ? RV_EDITOR_RESET : RV_EDITOR_IGNORED;
    default:
        return RV_EDITOR_IGNORED;
    }
}

uint16_t *rv_canvas_bmap(void *block, int width, int height)
{
    uint8_t *b = block;
    uint32_t stride = 2 * RV_CANVAS_BMAP_PITCH(width);
    int32_t *bounds = (int32_t *)(b + BMap_bounds);
    memset(b, 0, BMap_payload);
    *(uint16_t *)(b + BMap_format) = BMapFormat_RGB565;
    *(uint16_t *)(b + BMap_stride) = (uint16_t)stride;
    *(uint16_t *)(b + BMap_depth) = 16;
    bounds[0] = 0;
    bounds[1] = 0;
    bounds[2] = height;
    bounds[3] = width;
    *(uint32_t *)(b + BMap_payload_bytes) = stride * (uint32_t)height;
    return (uint16_t *)(b + BMap_payload);
}
