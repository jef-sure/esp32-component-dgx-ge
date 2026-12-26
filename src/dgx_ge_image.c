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

/* A row of a picture: whole bytes, the leftmost pixel in the high bits. */
static const uint8_t *row_of(const dgx_image_t *im, int py)
{
    return im->data + (size_t)py * (((size_t)im->width * im->format + 7) / 8);
}

/* A pixel of a row of so many bits a pixel: its value, 0 transparent. */
static inline unsigned pixel_in(const uint8_t *row, unsigned bits, int px)
{
    if (bits == 1) return (row[px >> 3] >> (7 - (px & 7))) & 1u;
    if (bits == 4) return (row[px >> 1] >> (px & 1 ? 0 : 4)) & 15u;
    return row[px];
}

/* A pixel of a picture: its value. */
static unsigned pixel_of(const dgx_image_t *im, int px, int py)
{
    return pixel_in(row_of(im, py), im->format, px);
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

/* How many points are kept at a time as an actor is drawn over them, on the stack. */
#define KEPT 256

/* The points of row y a cut hides between left and right (not that one), put back as they were: out, was: the row and what it was, from left on. */
static void put_back(const dgx_ge_cut_t *cut, int dx, int y, int left, int right, uint8_t *out, const uint8_t *was)
{
    int x0, x1;
    if (!dgx_ge_cut_row(cut, y, &x0, &x1)) return;
    x0 += dx, x1 += dx;
    if (x0 < left) x0 = left;
    if (x1 > right) x1 = right;
    if (x0 >= x1) return;
    const dgx_image_t *im = cut->image;
    if (!im) {
        memcpy(out + (x0 - left), was + (x0 - left), (size_t)(x1 - x0));
        return;
    }
    const uint8_t *row = row_of(im, y - cut->box.y);
    const int      px  = cut->box.x + dx;
    for (int x = x0; x < x1; ++x)
        if (pixel_in(row, im->format, x - px)) out[x - left] = was[x - left];
}

void dgx_ge_item_draw_cut(dgx_screen_t *into, const dgx_ge_item_t *item, int x, int y, dgx_ge_rect_t box, dgx_ge_rect_t clip, const dgx_ge_cut_t *cuts,
                          int count, int dx, int dy)
{
    const dgx_ge_rect_t r = dgx_ge_rect_intersect(dgx_ge_rect_intersect(box, clip), dgx_ge_rect(0, 0, into->width, into->height));
    if (dgx_ge_rect_empty(r)) return;
    /* where the cuts may hide something of it; the rows over it and under it are drawn as they are */
    dgx_ge_rect_t hidden = dgx_ge_rect(0, 0, 0, 0);
    for (int i = 0; i < count; ++i)
        hidden = dgx_ge_rect_union(hidden, dgx_ge_rect_intersect(r, dgx_ge_rect(cuts[i].box.x + dx, cuts[i].box.y + dy, cuts[i].box.w, cuts[i].box.h)));
    if (dgx_ge_rect_empty(hidden)) {
        dgx_ge_item_draw(into, item, x, y, box, r);
        return;
    }
    const int end = hidden.y + hidden.h;
    if (hidden.y > r.y) dgx_ge_item_draw(into, item, x, y, box, dgx_ge_rect(r.x, r.y, r.w, hidden.y - r.y));
    if (r.y + r.h > end) dgx_ge_item_draw(into, item, x, y, box, dgx_ge_rect(r.x, end, r.w, r.y + r.h - end));
    /* a part of it at a time: what is there is kept, it is drawn over, and the hidden points are put back */
    uint8_t   kept[KEPT];
    uint8_t  *all = ((dgx_vscreen_t *)into)->v_array;
    const int w = r.w < KEPT ? r.w : KEPT, h = KEPT / w;
    for (int py = hidden.y; py < end; py += h)
        for (int px = r.x; px < r.x + r.w; px += w) {
            const int pw = r.x + r.w - px < w ? r.x + r.w - px : w, ph = end - py < h ? end - py : h;
            for (int row = 0; row < ph; ++row) memcpy(kept + row * pw, all + (size_t)(py + row) * into->width + px, (size_t)pw);
            dgx_ge_item_draw(into, item, x, y, box, dgx_ge_rect(px, py, pw, ph));
            for (int row = 0; row < ph; ++row)
                for (int i = 0; i < count; ++i)
                    put_back(&cuts[i], dx, py + row - dy, px, px + pw, all + (size_t)(py + row) * into->width + px, kept + row * pw);
        }
}
