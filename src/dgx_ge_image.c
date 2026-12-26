#include <string.h>

#include "dgx_draw.h"
#include "dgx_ge_image.h"
#include "dgx_vscreen.h"

void dgx_ge_canvas_fill(const dgx_ge_canvas_t *canvas, dgx_ge_rect_t r, uint8_t color)
{
    r = dgx_ge_rect_intersect(r, canvas->clip);
    if (dgx_ge_rect_empty(r)) return;
    uint8_t *row = canvas->pixels + r.y * canvas->stride + r.x;
    for (int i = 0; i < r.h; ++i, row += canvas->stride) memset(row, color, (size_t)r.w);
}

/* a / b rounded down, b > 0 */
static int floor_div(int a, int b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

/* A pixel of a picture: its value, 0 transparent (rows of whole bytes, the leftmost pixel in the high bits). */
static unsigned pixel_of(const dgx_image_t *im, int px, int py)
{
    const uint8_t *row = im->data + (size_t)py * (((size_t)im->width * im->format + 7) / 8);
    if (im->format == 1) return (row[px >> 3] >> (7 - (px & 7))) & 1u;
    if (im->format == 4) return (row[px >> 1] >> (px & 1 ? 0 : 4)) & 15u;
    return row[px];
}

/*
 * A picture with its origin at x, y, each of its pixels a square of n, into a linear 8-bit screen, inside clip: as
 * dgx_image_blit draws it (1 bit: the color; 4, 8 bits: the map, or the value; a silhouette: the color; mirrored and
 * turned round its origin), only larger. DGX does not scale pictures.
 */
static void blit_scaled(dgx_screen_t *into, int x, int y, const dgx_image_t *im, const dgx_ge_item_t *item, dgx_ge_rect_t clip, int n)
{
    if (!im->data || (im->format != 1 && im->format != 4 && im->format != 8)) return;
    const unsigned      o          = dgx_ge_item_orient(item);
    const bool          silhouette = item->flags & DGX_GE_BLIT_SILHOUETTE;
    const dgx_ge_rect_t box        = dgx_ge_image_box_scaled(im, x, y, o, n);
    const dgx_ge_rect_t r          = dgx_ge_rect_intersect(dgx_ge_rect_intersect(box, clip), dgx_ge_rect(0, 0, into->width, into->height));
    uint8_t            *out        = ((dgx_vscreen_t *)into)->v_array;
    for (int dy = r.y; dy < r.y + r.h; ++dy) {
        uint8_t *row = out + (size_t)dy * into->width;
        for (int dx = r.x; dx < r.x + r.w; ++dx) {
            int px, py;
            dgx_ge_orient_back(o, im->width, im->height, (dx - box.x) / n, (dy - box.y) / n, &px, &py);
            const unsigned v = pixel_of(im, px, py);
            if (v) row[dx] = silhouette || im->format == 1 ? item->color : item->map ? item->map[v - 1] : (uint8_t)v;
        }
    }
}

/*
 * An item into a screen of 8 bits (lut NULL), or in colors into one of 16 through lut; table: 256 places for the colors
 * of a picture of 8 bits.
 */
static void item_draw(dgx_screen_t *into, const dgx_ge_item_t *item, int x, int y, dgx_ge_rect_t box, dgx_ge_rect_t clip, const uint16_t *lut,
                      uint32_t *table)
{
    if (dgx_ge_rect_empty(clip)) return;
    if (item->flags & (DGX_GE_ITEM_FILL | DGX_GE_ITEM_CARD)) {
        if (lut) {
            const dgx_ge_rect_t r = dgx_ge_rect_intersect(box, clip);
            if (!dgx_ge_rect_empty(r)) dgx_fill_rectangle(into, r.x, r.y, r.w, r.h, lut[item->color]);
        } else {
            const dgx_ge_canvas_t canvas = {((dgx_vscreen_t *)into)->v_array, into->width, clip};
            dgx_ge_canvas_fill(&canvas, box, item->color);
        }
    }
    const dgx_image_t *im = item->image;
    if (!im || (item->flags & DGX_GE_ITEM_FILL)) return;
    const int        n   = item->scale > 1 ? item->scale : 1;
    dgx_image_blit_t how = {
        .flags       = DGX_IMAGE_CLIP | (item->flags & DGX_GE_BLIT_SILHOUETTE ? DGX_IMAGE_SILHOUETTE : 0u),
        .map         = item->map,
        .color       = item->color,
        .orientation = dgx_ge_orient_output(dgx_ge_item_orient(item)),
        .clip_x      = clip.x,
        .clip_y      = clip.y,
        .clip_w      = clip.w,
        .clip_h      = clip.h,
    };
    uint32_t few[16];
    if (lut) {
        how.map = NULL, how.color = lut[item->color], how.scale = (uint8_t)n;
        if (!(how.flags & DGX_IMAGE_SILHOUETTE) && im->format != 1) {
            /* the color of every value; the value 0 stays a hole */
            const int       count  = im->format == 4 ? 16 : 256;
            uint32_t *const colors = count == 16 ? few : table;
            colors[0]              = 0;
            for (int v = 1; v < count; ++v) colors[v] = lut[item->map ? item->map[v - 1] : v];
            how.colors = colors;
        }
    }
    /* in indices a larger one is drawn by the engine */
    const bool own = !lut && n > 1;
    if (!(item->flags & DGX_GE_ITEM_REPEAT)) {
        if (own) blit_scaled(into, x, y, im, item, clip, n);
        else dgx_image_blit(into, x, y, im, &how);
        return;
    }
    /* repeated: from the first picture that reaches into what is drawn, a step its size; a picture lies off its origin by the box of one there */
    const dgx_ge_rect_t one = dgx_ge_image_box_scaled(im, 0, 0, dgx_ge_item_orient(item), n);
    const int           w = one.w, h = one.h;
    if (w < 1 || h < 1) return;
    const int x0 = x + floor_div(clip.x - x - one.x, w) * w, y0 = y + floor_div(clip.y - y - one.y, h) * h;
    for (int ty = y0 > y ? y0 : y; ty + one.y < clip.y + clip.h; ty += h)
        for (int tx = x0 > x ? x0 : x; tx + one.x < clip.x + clip.w; tx += w) {
            if (own) blit_scaled(into, tx, ty, im, item, clip, n);
            else dgx_image_blit(into, tx, ty, im, &how);
        }
}

void dgx_ge_item_draw(dgx_screen_t *into, const dgx_ge_item_t *item, int x, int y, dgx_ge_rect_t box, dgx_ge_rect_t clip)
{
    item_draw(into, item, x, y, box, clip, NULL, NULL);
}

void dgx_ge_item_draw_colors(dgx_screen_t *into, const dgx_ge_item_t *item, int x, int y, dgx_ge_rect_t box, dgx_ge_rect_t clip, const uint16_t lut[256],
                             uint32_t table[256])
{
    item_draw(into, item, x, y, box, clip, lut, table);
}

/* What is seen of row y between left and right (not that one), cuts taken out: spans of x, from and to, in their order; how many. */
static int seen_in_row(const dgx_ge_cut_t *cuts, int count, int dx, int y, int left, int right, int16_t spans[][2])
{
    int n = 0;
    while (left < right) {
        /* where the next hidden point is; a run of them may be of several cuts */
        int from = right, to = right;
        for (int i = 0; i < count; ++i) {
            int x0, x1;
            if (!dgx_ge_cut_row(&cuts[i], y, &x0, &x1)) continue;
            x0 += dx, x1 += dx;
            if (x1 <= left || x0 >= from) continue;
            from = x0 > left ? x0 : left, to = x1;
        }
        if (from > left) spans[n][0] = (int16_t)left, spans[n][1] = (int16_t)from, ++n;
        left = to;
    }
    return n;
}

void dgx_ge_item_draw_cut(dgx_screen_t *into, const dgx_ge_item_t *item, int x, int y, dgx_ge_rect_t box, dgx_ge_rect_t clip, const dgx_ge_cut_t *cuts,
                          int count, int dx, int dy)
{
    if (count > DGX_GE_MAX_CUTS) count = DGX_GE_MAX_CUTS;
    if (count <= 0) {
        dgx_ge_item_draw(into, item, x, y, box, clip);
        return;
    }
    const dgx_ge_rect_t r = dgx_ge_rect_intersect(box, clip);
    int16_t             spans[2][DGX_GE_MAX_CUTS + 1][2]; /* of the rows gathered, and of the next one */
    int                 of = 0, n = 0, top = r.y;
    for (int row = r.y; row <= r.y + r.h; ++row) {
        const bool end  = row == r.y + r.h;
        const int  next = end ? 0 : seen_in_row(cuts, count, dx, row - dy, r.x, r.x + r.w, spans[!of]);
        if (!end && row > top && next == n && !memcmp(spans[0], spans[1], (size_t)n * sizeof(spans[0][0]))) continue;
        for (int i = 0; i < n; ++i)
            dgx_ge_item_draw(into, item, x, y, box, dgx_ge_rect(spans[of][i][0], top, spans[of][i][1] - spans[of][i][0], row - top));
        of = !of, n = next, top = row;
    }
}
