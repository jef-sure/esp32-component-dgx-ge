#include <stdlib.h>
#include <string.h>

#include "dgx_draw.h"
#include "dgx_ge_frame.h"
#include "dgx_lut.h"
#include "dgx_ui.h"
#include "dgx_ui_paint.h"
#include "dgx_vscreen.h"

/* the overlay layer of DGX 0.6.6 (dgx_overlay.h); before it, nothing to ask */
#if defined(__has_include)
#if __has_include("dgx_overlay.h")
#include "dgx_overlay.h"
#define DGX_GE_HAS_OVERLAY 1
#endif
#endif

/* DGX puts a picture half again as large since 0.12.25; one before it would cut 1.5 to 1 */
#define HALF_TAKEN (DGX_VSCREEN_SCALE(1.5) != DGX_VSCREEN_SCALE(1))

/*
 * At a scale of 1.5 every 2 x 2 points of the frame are 3 x 3 pixels, whose colors DGX mixes: a place is sent by whole
 * twos of points, and a band holds colors, not indices.
 */
static inline bool half(const dgx_ge_frame_t *f)
{
    return f->scale16 == 24;
}

/* A scale in sixteenths, 0 for what is none: a whole one of 1 to 8 or 1.5. */
static int sixteenths(float scale)
{
    if (!(scale >= 1 && scale <= 8)) return 0;
    const int n = (int)(scale * 2);
    return (float)n != scale * 2 || (n % 2 && (n != 3 || !HALF_TAKEN)) ? 0 : n * 8;
}

dgx_ge_frame_t *dgx_ge_frame_create(dgx_screen_t *display, int x, int y, int width, int height)
{
    dgx_ge_frame_t *frame = calloc(1, sizeof(*frame));
    if (!frame) return NULL;
    frame->buffer = dgx_vscreen_init(width, height, 8, DgxScreenRGB);
    if (!frame->buffer) {
        free(frame);
        return NULL;
    }
    frame->canvas.pixels = ((dgx_vscreen_t *)frame->buffer)->v_array;
    frame->canvas.stride = width;
    frame->canvas.clip   = dgx_ge_rect(0, 0, width, height);
    memset(frame->canvas.pixels, 0, (size_t)width * height);
    frame->display   = display;
    frame->display_x = x;
    frame->display_y = y;
    frame->scale     = 1;
    frame->scale16   = 16;
    dgx_ge_frame_invalidate_all(frame);
    return frame;
}

void dgx_ge_frame_destroy(dgx_ge_frame_t **frame)
{
    if (!*frame) return;
    dgx_screen_destroy(&(*frame)->buffer);
    if ((*frame)->scaled) dgx_screen_destroy(&(*frame)->scaled);
    free((*frame)->overlays);
    free((*frame)->shown_overlays);
    free((*frame)->shown_boxes);
    if ((*frame)->ui_band) dgx_screen_destroy(&(*frame)->ui_band);
    free((*frame)->ui_colors);
    free((*frame)->item_colors);
    free(*frame);
    *frame = NULL;
}

/*
 * The buffer a scale sends through: a band of rows of the frame, scaled, as many as band bytes hold (a strip of one at
 * least; at 1.5 twos of rows, in the 16 bits of the display).
 */
static dgx_screen_t *scaled_buffer(const dgx_ge_frame_t *frame, int scale16, uint32_t bytes)
{
    const bool halves = scale16 == 24;
    const int  w = dgx_ge_frame_width(frame) * scale16 / 16;
    /* rows of the frame a step of the band, the rows of pixels they are, and how many such steps */
    const int  points = halves ? 2 : 1, high = points * scale16 / 16, most = dgx_ge_frame_height(frame) / points;
    const int  steps = (int)(bytes / ((uint32_t)w * (uint32_t)high * (halves ? 2u : 1u)));
    return dgx_vscreen_init(w, (steps < 1 ? 1 : steps > most ? most : steps) * high, halves ? 16 : 8, halves ? frame->display->rgb_order : DgxScreenRGB);
}

bool dgx_ge_frame_band(dgx_ge_frame_t *frame, uint32_t bytes)
{
    if (frame->scale16 > 16) {
        dgx_screen_t *scaled = scaled_buffer(frame, frame->scale16, bytes);
        if (!scaled) return false;
        if (frame->scaled) dgx_screen_destroy(&frame->scaled);
        frame->scaled = scaled;
    }
    frame->band = bytes;
    return true;
}

bool dgx_ge_frame_scale(dgx_ge_frame_t *frame, float scale)
{
    const int scale16 = sixteenths(scale);
    if (!scale16) return false;
    if (scale16 == frame->scale16) return true;
    dgx_screen_t *scaled = NULL;
    uint32_t     *colors = NULL;
    if (scale16 == 24) {
        if (dgx_ge_frame_width(frame) % 2 || dgx_ge_frame_height(frame) % 2) return false;
        if (!(colors = malloc(256 * sizeof *colors))) return false;
    }
    if (scale16 > 16) {
        /* the band the board asked for; no room for it: a strip */
        scaled = scaled_buffer(frame, scale16, frame->band);
        if (!scaled && frame->band) scaled = scaled_buffer(frame, scale16, 0);
        if (!scaled) {
            free(colors);
            return false;
        }
    }
    if (frame->scaled) dgx_screen_destroy(&frame->scaled);
    free(frame->item_colors);
    frame->scaled      = scaled;
    frame->item_colors = colors;
    frame->scale       = (uint8_t)(scale16 / 16);
    frame->scale16     = (uint8_t)scale16;
    dgx_ge_frame_invalidate_all(frame);
    return true;
}

dgx_ge_frame_t *dgx_ge_frame_fit(dgx_screen_t *display, int width, int height, float scale, uint32_t band)
{
    if (!display || width < 1 || height < 1) return NULL;
    int scale16 = sixteenths(scale);
    if (scale <= 0) {
        const int sx = display->width / width, sy = display->height / height, n = sx < sy ? sx : sy;
        scale16      = (n < 1 ? 1 : n > 8 ? 8 : n) * 16;
    }
    if (!scale16) return NULL;
    dgx_ge_frame_t *frame = dgx_ge_frame_create(display, (display->width - width * scale16 / 16) / 2, (display->height - height * scale16 / 16) / 2, width, height);
    if (frame && !dgx_ge_frame_scale(frame, (float)scale16 / 16)) dgx_ge_frame_destroy(&frame);
    if (frame && band) dgx_ge_frame_band(frame, band); /* no room for it: the strip stays */
    return frame;
}

bool dgx_ge_frame_smooth(dgx_ge_frame_t *frame, int how)
{
    if (how < DGX_GE_SMOOTH_NONE || how > DGX_GE_SMOOTH_SFX) return false;
    frame->smooth = (uint8_t)how;
    dgx_ge_frame_invalidate_all(frame);
    return true;
}

/* How DGX scales the points of the frame: smoothed at 1.5, 2, 3 and 4 as the frame says, else as blocks. */
static uint32_t scaling(const dgx_ge_frame_t *f)
{
    if (f->scale16 == 16) return 0;
    const uint32_t smooth = f->scale > 4 ? 0 : f->smooth == DGX_GE_SMOOTH_SFX ? DGX_VSCREEN_SMOOTH_SFX : f->smooth ? DGX_VSCREEN_SMOOTH : 0;
    /* upside down by rows sent one by one (at 1.5 two by two): the rows of pixels each makes, where they differ, the other way round too */
    const uint32_t turn = (smooth || half(f)) && f->upside && !f->orient ? DGX_VSCREEN_ORIENTED(DgxOutputMirrorY) : 0;
    return (half(f) ? DGX_VSCREEN_SCALE(1.5) : DGX_VSCREEN_SCALE(f->scale)) | smooth | turn;
}

/*
 * How far a change of a point reaches on the display, in points: smoothed, the squares of its neighbours look at it
 * (Scale2x and Scale3x, 1.5 made by it, one point around, their SFX kin and Scale2x twice at 4 two), so a place of
 * changed points is sent with that much around it; as blocks nothing.
 */
static int reach(const dgx_ge_frame_t *f)
{
    if (!(scaling(f) & DGX_VSCREEN_SMOOTH)) return 0;
    return f->smooth == DGX_GE_SMOOTH_SFX || f->scale == 4 ? 2 : 1;
}

/*
 * Mark points of the frame to be sent, no more: the display over them changed, not they (an overlay, a cover, a move).
 * A change of the points is marked by dgx_ge_frame_invalidate, as far as it reaches.
 */
static void mark(dgx_ge_frame_t *frame, dgx_ge_rect_t r);

/* The box of an overlay on the display: its clip for a fill or a repeated picture, else its picture inside its clip. */
static dgx_ge_rect_t overlay_box(const dgx_ge_item_t *item)
{
    const bool    fill = item->flags & DGX_GE_ITEM_FILL, over_clip = fill || (item->flags & DGX_GE_ITEM_REPEAT);
    if (!item->image && !fill) return dgx_ge_rect(0, 0, 0, 0);
    dgx_ge_rect_t box = over_clip ? item->clip : dgx_ge_image_box_scaled(item->image, item->x, item->y, dgx_ge_item_orient(item), item->scale);
    return dgx_ge_rect_empty(item->clip) ? box : dgx_ge_rect_intersect(box, item->clip);
}

/* The point of the frame a pixel so far from the frame's edge lies in (at 1.5 the first of the two that share it). */
static int points_of(const dgx_ge_frame_t *f, int pixels)
{
    const int a = pixels * 16, b = f->scale16;
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

void dgx_ge_frame_invalidate_pixels(dgx_ge_frame_t *f, dgx_ge_rect_t d)
{
    if (dgx_ge_rect_empty(d)) return;
    const int h  = dgx_ge_frame_height(f);
    const int x0 = points_of(f, d.x - f->display_x), x1 = points_of(f, d.x + d.w - 1 - f->display_x);
    int       y0 = points_of(f, d.y - f->display_y), y1 = points_of(f, d.y + d.h - 1 - f->display_y);
    if (f->upside) { /* the rows the other way round: as the display shows them */
        const int top = f->orient ? f->display->height - f->display_y - dgx_ge_frame_pixels(f, h) : f->display_y;
        y0 = points_of(f, d.y - top), y1 = points_of(f, d.y + d.h - 1 - top);
        if (!f->orient) { const int a = h - 1 - y1, b = h - 1 - y0; y0 = a, y1 = b; }
    }
    mark(f, dgx_ge_rect(x0, y0, x1 - x0 + 1, y1 - y0 + 1));
}

bool dgx_ge_frame_scroll(dgx_ge_frame_t *f, int dx, int dy)
{
    const int w = dgx_ge_frame_width(f), h = dgx_ge_frame_height(f);
    if (!dx && !dy) return true;
    /* a part of the display covered (dgx_ge_frame_cover): the display's own move would take what covers it along */
    /* at 1.5 a move by an odd number of points is no whole number of pixels, and mixes the points in other twos */
    if (dx <= -w || dx >= w || dy <= -h || dy >= h || f->upside || f->wiping || f->cover.w > 0 || (half(f) && ((dx | dy) & 1))) {
        dgx_ge_frame_invalidate_all(f);
        return false;
    }
    /* the pixels of the frame moved: the rows in the order that does not tread on what is still to move */
    const int ax = dx < 0 ? -dx : dx;
    for (int i = 0; i < h; ++i) {
        const int y = dy > 0 ? h - 1 - i : i, from = y - dy;
        if (from < 0 || from >= h) continue;
        memmove(f->canvas.pixels + (size_t)y * f->canvas.stride + (dx > 0 ? dx : 0), f->canvas.pixels + (size_t)from * f->canvas.stride + (dx < 0 ? -dx : 0),
                (size_t)(w - ax));
    }
    /* what was marked goes with it; the strips that came in are new */
    int kept = 0;
    for (int i = 0; i < f->dirty_count; ++i) {
        const dgx_ge_rect_t r = dgx_ge_rect_intersect(dgx_ge_rect(f->dirty[i].x + dx, f->dirty[i].y + dy, f->dirty[i].w, f->dirty[i].h), f->canvas.clip);
        if (!dgx_ge_rect_empty(r)) f->dirty[kept++] = r;
    }
    f->dirty_count = kept;
    const int  px = dgx_ge_frame_pixels(f, dx), py = dgx_ge_frame_pixels(f, dy);
    const bool moved = dgx_scroll_no_fill(f->display, f->display_x, f->display_y, dgx_ge_frame_pixels(f, w), dgx_ge_frame_pixels(f, h), px, py) == ESP_OK;
    if (!moved) {
        dgx_ge_frame_invalidate_all(f);
        return false;
    }
    if (dx) dgx_ge_frame_invalidate(f, dgx_ge_rect(dx > 0 ? 0 : w + dx, 0, ax, h));
    if (dy) dgx_ge_frame_invalidate(f, dgx_ge_rect(0, dy > 0 ? 0 : h + dy, w, dy < 0 ? -dy : dy));
    /* smoothed, the points by the edge the picture went to lost their neighbours beyond it: as far as a change reaches */
    const int k = reach(f);
    if (dx) mark(f, dgx_ge_rect(dx > 0 ? w - k : 0, 0, k, h));
    if (dy) mark(f, dgx_ge_rect(0, dy > 0 ? h - k : 0, w, k));
    /* the overlays stay, the display moved them along: drawn again where they are, the frame again where they went */
    for (int i = 0; i < f->shown_overlay_count; ++i) {
        const dgx_ge_rect_t box = f->shown_boxes[i];
        dgx_ge_frame_invalidate_pixels(f, box);
        dgx_ge_frame_invalidate_pixels(f, dgx_ge_rect(box.x + px, box.y + py, box.w, box.h));
    }
    /* the tree the same */
    if (f->ui) {
        dgx_ge_frame_invalidate_pixels(f, f->ui_box);
        dgx_ge_frame_invalidate_pixels(f, dgx_ge_rect(f->ui_box.x + px, f->ui_box.y + py, f->ui_box.w, f->ui_box.h));
    }
    return true;
}

void dgx_ge_frame_overlays_begin(dgx_ge_frame_t *f)
{
    f->overlay_count = 0;
}

bool dgx_ge_frame_overlay(dgx_ge_frame_t *f, const dgx_ge_item_t *item)
{
    if (!f->overlays) {
        f->overlays       = calloc(DGX_GE_FRAME_OVERLAYS, sizeof(dgx_ge_item_t));
        f->shown_overlays = calloc(DGX_GE_FRAME_OVERLAYS, sizeof(dgx_ge_item_t));
        f->shown_boxes    = calloc(DGX_GE_FRAME_OVERLAYS, sizeof(dgx_ge_rect_t));
        if (!f->overlays || !f->shown_overlays || !f->shown_boxes) {
            /* all or none: the next one tries again */
            free(f->overlays), free(f->shown_overlays), free(f->shown_boxes);
            f->overlays = f->shown_overlays = NULL, f->shown_boxes = NULL;
            return false;
        }
        f->overlay_capacity = DGX_GE_FRAME_OVERLAYS;
    }
    if (f->scale16 == 16 && !f->scaled) {
        /* overlays go into the strip: one row of it at the scale of 1 */
        f->scaled = dgx_vscreen_init(dgx_ge_frame_width(f), 1, 8, DgxScreenRGB);
        if (!f->scaled) return false;
    }
    if (f->overlay_count >= f->overlay_capacity) return false;
    f->overlays[f->overlay_count++] = *item;
    return true;
}

void dgx_ge_frame_overlays_end(dgx_ge_frame_t *f)
{
    if (!f->overlays) return;
    const int both = f->overlay_count > f->shown_overlay_count ? f->overlay_count : f->shown_overlay_count;
    for (int i = 0; i < both; ++i) {
        const bool          was = i < f->shown_overlay_count, is = i < f->overlay_count;
        const dgx_ge_rect_t box = is ? overlay_box(&f->overlays[i]) : dgx_ge_rect(0, 0, 0, 0);
        /* the same item over the same box: as it is (what changed inside it, its owner marks); the box shown is kept, not worked out again from a picture that may have changed since */
        if (was && is && memcmp(&f->shown_overlays[i], &f->overlays[i], sizeof(dgx_ge_item_t)) == 0 && dgx_ge_rect_equal(box, f->shown_boxes[i])) continue;
        if (was) dgx_ge_frame_invalidate_pixels(f, f->shown_boxes[i]);
        if (is) dgx_ge_frame_invalidate_pixels(f, box), f->shown_boxes[i] = box;
    }
    memcpy(f->shown_overlays, f->overlays, (size_t)f->overlay_count * sizeof(dgx_ge_item_t));
    f->shown_overlay_count = f->overlay_count;
}

/* The overlays over a strip of the display (dx, dy, w, h pixels), drawn into the strip's rows: in indices, in colors into a strip of 16 bits. */
static void overlay_strip(dgx_ge_frame_t *f, dgx_screen_t *into, int dx, int dy, int w, int h)
{
    const dgx_ge_rect_t strip = dgx_ge_rect(dx, dy, w, h);
    for (int i = 0; i < f->overlay_count; ++i) {
        const dgx_ge_item_t *item = &f->overlays[i];
        const dgx_ge_rect_t  box  = overlay_box(item);
        if (!dgx_ge_rect_overlap(box, strip)) continue;
        dgx_ge_rect_t clip = dgx_ge_rect_empty(item->clip) ? strip : dgx_ge_rect_intersect(item->clip, strip);
        clip.x -= dx, clip.y -= dy;
        const dgx_ge_rect_t at = dgx_ge_rect(box.x - dx, box.y - dy, box.w, box.h);
        if (into->color_bits == 16) dgx_ge_item_draw_colors(into, item, item->x - dx, item->y - dy, at, clip, f->lut, f->item_colors);
        else dgx_ge_item_draw(into, item, item->x - dx, item->y - dy, at, clip);
    }
}

/* Whether an overlay lies on a part of the display. */
static bool overlaid(const dgx_ge_frame_t *f, dgx_ge_rect_t part)
{
    for (int i = 0; i < f->overlay_count; ++i)
        if (dgx_ge_rect_overlap(overlay_box(&f->overlays[i]), part)) return true;
    return false;
}

/* Where the root of the tree over the frame lies on the display, as it was last laid; nothing without a tree. */
static dgx_ge_rect_t ui_box(const dgx_ge_frame_t *f)
{
    const dgx_ui_node_t *root = f->ui ? dgx_ui_node(f->ui, 0) : NULL;
    return root && root->widget ? dgx_ge_rect(root->x, root->y, root->w, root->h) : dgx_ge_rect(0, 0, 0, 0);
}

/* Whether the tree over the frame lies on a part of the display (where it lies now, or where it was last told). */
static bool ui_over(const dgx_ge_frame_t *f, dgx_ge_rect_t part)
{
    return f->ui && f->ui_band && (dgx_ge_rect_overlap(ui_box(f), part) || dgx_ge_rect_overlap(f->ui_box, part));
}

/*
 * The bands a tree is composed in: the 8-bit band of the scale (at a scale of 1 one of DGX_GE_FRAME_UI_ROWS rows, so
 * that the tree is walked once for so many rows), and a 16-bit one as large for the tree to be drawn on, in the
 * display's order of colors. At 1.5 the 16-bit one alone, all of it made there: of as many rows as the tree asks for,
 * or, when there is no room for them, as the band of the scale has. False when there is no memory for them.
 */
static bool ui_bands(dgx_ge_frame_t *f)
{
    const int w = dgx_ge_frame_pixels(f, dgx_ge_frame_width(f)), h = dgx_ge_frame_height(f);
    const int rows = DGX_GE_FRAME_UI_ROWS < h ? DGX_GE_FRAME_UI_ROWS : h;
    if (half(f) && f->scaled) {
        const int asked = dgx_ge_frame_pixels(f, (rows + 1) / 2 * 2), least = f->scaled->height, high = asked > least ? asked : least;
        if (f->ui_band && f->ui_band->width == w && f->ui_band->height % 3 == 0 && f->ui_band->height >= least) return true;
        if (f->ui_band) dgx_screen_destroy(&f->ui_band);
        f->ui_band = dgx_vscreen_init(w, high, 16, f->display->rgb_order);
        if (!f->ui_band && high > least) f->ui_band = dgx_vscreen_init(w, least, 16, f->display->rgb_order);
        return f->ui_band != NULL;
    }
    if (f->scale16 == 16 && (!f->scaled || f->scaled->height < rows)) {
        dgx_screen_t *band = dgx_vscreen_init(w, rows, 8, DgxScreenRGB);
        if (!band) return false;
        if (f->scaled) dgx_screen_destroy(&f->scaled);
        f->scaled = band;
    }
    if (!f->scaled) return false;
    if (f->ui_band && f->ui_band->width == f->scaled->width && f->ui_band->height == f->scaled->height) return true;
    if (f->ui_band) dgx_screen_destroy(&f->ui_band);
    f->ui_band = dgx_vscreen_init(f->scaled->width, f->scaled->height, 16, f->display->rgb_order);
    return f->ui_band != NULL;
}

/* What lies under the tree: the frame, in the band already when the tree is composed over it. */
static void ui_under(dgx_ui_paint_t *paint, int x, int y, int w, int h, void *ctx)
{
    (void)paint, (void)x, (void)y, (void)w, (void)h, (void)ctx;
}

/*
 * A part of the frame to the display at a pixel of it, through the palette; at a scale, every point a square of
 * pixels or smoothed (scaling). Blocks with nothing over them: the display scales the points itself (DGX: through the
 * palette, in its own order of pixels). Else a band of rows at a time: DGX scales them into the band as it would to
 * the display (a part as the whole: its neighbours from the whole frame), the overlays are drawn into the band where
 * they lie, the band is sent at once. Without a scale and overlays, straight from the frame.
 */
/* A region of a band to the display: an 8-bit one through the palette, the 16-bit one of a tree as it is. */
static void region(dgx_ge_frame_t *f, dgx_screen_t *from, int sx, int sy, int w, int h, int dx, int dy)
{
    if (from->color_bits == 16) dgx_vscreen_region_to_screen(f->display, dx, dy, from, sx, sy, w, h, 0);
    else dgx_vscreen8_region_to_screen16(f->display, dx, dy, from, sx, sy, w, h, f->lut, DGX_VSCREEN_EXACT);
}

/* Pixels of a band to the display, one to one, at dx, dy: all but those of the display covered (dgx_ge_frame_cover). */
static void put(dgx_ge_frame_t *f, dgx_screen_t *from, int sx, int sy, int w, int h, int dx, int dy)
{
    const dgx_ge_rect_t c = dgx_ge_rect_intersect(f->cover, dgx_ge_rect(dx, dy, w, h));
    if (dgx_ge_rect_empty(c)) {
        region(f, from, sx, sy, w, h, dx, dy);
        return;
    }
    /* above it, below it, then beside it on its rows */
    if (c.y > dy) region(f, from, sx, sy, w, c.y - dy, dx, dy);
    if (c.y + c.h < dy + h) region(f, from, sx, sy + c.y + c.h - dy, w, dy + h - c.y - c.h, dx, c.y + c.h);
    if (c.x > dx) region(f, from, sx, sy + c.y - dy, c.x - dx, c.h, dx, c.y);
    if (c.x + c.w < dx + w) region(f, from, sx + c.x + c.w - dx, sy + c.y - dy, dx + w - c.x - c.w, c.h, c.x + c.w, c.y);
}

static void send(dgx_ge_frame_t *f, int sx, int sy, int w, int h, int dx, int dy)
{
    const int           pw   = dgx_ge_frame_pixels(f, w);
    const dgx_ge_rect_t part = dgx_ge_rect(dx, dy, pw, dgx_ge_frame_pixels(f, h));
    const bool          tree = ui_over(f, part);
    if (((f->scale16 == 16 && !f->overlay_count) || !f->scaled) && !tree) {
        put(f, f->buffer, sx, sy, w, h, dx, dy);
        return;
    }
    /*
     * nothing over the part and nothing of it covered: DGX scales the points itself, as blocks or smoothed on the whole
     * frame's indices (a part that touches what is covered goes by bands, sent pixel by pixel round it)
     */
    if (f->scale16 > 16 && !tree && !overlaid(f, part) && dgx_ge_rect_empty(dgx_ge_rect_intersect(f->cover, part))) {
        dgx_vscreen8_region_to_screen16(f->display, dx, dy, f->buffer, sx, sy, w, h, f->lut, DGX_VSCREEN_EXACT | scaling(f));
        return;
    }
    /* at 1.5 all of it is made in colors, in the tree's larger band where the tree lies; else in indices, and in colors for the tree */
    dgx_screen_t *const into = half(f) && tree ? f->ui_band : f->scaled;
    const int           band = into->height * 16 / f->scale16; /* rows of the frame a band */
    for (int y0 = 0; y0 < h; y0 += band) {
        const int k = h - y0 < band ? h - y0 : band, y = dy + dgx_ge_frame_pixels(f, y0), ph = dgx_ge_frame_pixels(f, k);
        dgx_screen_t *made = into;
        if (half(f)) dgx_vscreen8_region_to_screen16(into, 0, 0, f->buffer, sx, sy + y0, w, k, f->lut, DGX_VSCREEN_EXACT | scaling(f));
        else dgx_vscreen_region_to_screen(into, 0, 0, f->buffer, sx, sy + y0, w, k, scaling(f));
        if (f->overlay_count) overlay_strip(f, into, dx, y, pw, ph);
        if (tree && ui_over(f, dgx_ge_rect(dx, y, pw, ph))) {
            /* the tree over it: the band in 16 bits through the palette, the tree composed on it where it lies */
            if (made != f->ui_band) dgx_vscreen8_region_to_screen16(f->ui_band, 0, 0, into, 0, 0, pw, ph, f->lut, DGX_VSCREEN_EXACT);
            made = f->ui_band;
            dgx_ui_paint_area_to(f->ui, f->ui_paint, made, NULL, dx, y, pw, ph);
        }
        put(f, made, 0, 0, pw, ph, dx, y);
    }
}

void dgx_ge_frame_cover(dgx_ge_frame_t *frame, dgx_ge_rect_t r)
{
    r = dgx_ge_rect_intersect(r, dgx_ge_rect(0, 0, frame->display->width, frame->display->height));
    if (dgx_ge_rect_empty(r)) r = dgx_ge_rect(0, 0, 0, 0);
    if (r.x == frame->cover.x && r.y == frame->cover.y && r.w == frame->cover.w && r.h == frame->cover.h) return;
    /* what was covered and is no more: the frame's again, drawn anew there */
    if (!dgx_ge_rect_empty(frame->cover)) dgx_ge_frame_invalidate_pixels(frame, frame->cover);
    frame->cover = r;
}

void dgx_ge_frame_set_color(dgx_ge_frame_t *frame, uint8_t index, uint8_t r, uint8_t g, uint8_t b)
{
    dgx_ge_frame_set_palette(frame, index, 1, (const uint8_t[][3]){{r, g, b}});
}

/* a of 255 - t and b of t, rounded to the nearest: as DGX mixes a palette (dgx_lut_mix_color) */
static inline uint8_t mix_channel(unsigned a, unsigned b, unsigned t)
{
    return (uint8_t)((a * (255u - t) + b * t + 127u) / 255u);
}

/*
 * The colors first.. of the frame into the palette of the display, with the tints of the frame: the layers before the
 * last one in force mixed here, color by color, the last by DGX as it mixes one tint (so one tint alone is what it was).
 */
static void to_lut(dgx_ge_frame_t *frame, int first, int count)
{
    if (count <= 0) return;
    int last = -1, used = 0;
    for (int k = 0; k < DGX_GE_TINT_LAYERS; ++k)
        if (k ? frame->tints[k - 1] : frame->tint) last = k, ++used;
    const uint32_t last_rgb = last > 0 ? frame->tints_rgb[last - 1] : frame->tint_rgb;
    const uint8_t  last_amount = last > 0 ? frame->tints[last - 1] : frame->tint;
    if (used == 0) {
        dgx_lut_from_rgb(frame->lut, first, count, (const uint8_t (*)[3])frame->rgb[first]);
    } else if (used == 1) {
        dgx_lut_mix_color(frame->lut, first, count, (const uint8_t (*)[3])frame->rgb[first], last_rgb, last_amount);
    } else {
        /* by pieces of 32 colors: the mixed ones on the stack, 96 bytes */
        uint8_t mixed[32][3];
        for (int at = first; at < first + count; at += 32) {
            const int n = first + count - at < 32 ? first + count - at : 32;
            memcpy(mixed, frame->rgb[at], (size_t)n * 3);
            for (int k = 0; k < last; ++k) {
                const uint8_t  t = k ? frame->tints[k - 1] : frame->tint;
                const uint32_t c = k ? frame->tints_rgb[k - 1] : frame->tint_rgb;
                for (int i = 0; t && i < n; ++i)
                    for (int j = 0; j < 3; ++j) mixed[i][j] = mix_channel(mixed[i][j], c >> (16 - 8 * j) & 0xFFu, t);
            }
            dgx_lut_mix_color(frame->lut, at, n, (const uint8_t (*)[3])mixed, last_rgb, last_amount);
        }
    }
    for (int i = first; frame->ui_colors && i < first + count && i < 256; ++i) frame->ui_colors[i] = frame->lut[i];
}

void dgx_ge_frame_set_palette(dgx_ge_frame_t *frame, int first, int count, const uint8_t (*rgb)[3])
{
    if (first < 0 || first > 255) return;
    if (count > 256 - first) count = 256 - first;
    memcpy(frame->rgb[first], rgb, (size_t)count * 3);
    to_lut(frame, first, count);
    dgx_ge_frame_invalidate_all(frame);
}

void dgx_ge_frame_tint(dgx_ge_frame_t *frame, uint32_t rgb, uint8_t amount)
{
    if (frame->tint == amount && (!amount || frame->tint_rgb == rgb)) return;
    frame->tint_rgb = rgb;
    frame->tint     = amount;
    to_lut(frame, 0, 256);
    dgx_ge_frame_invalidate_all(frame);
}

void dgx_ge_frame_tint_layer(dgx_ge_frame_t *frame, int layer, uint32_t rgb, uint8_t amount)
{
    if (layer < 0 || layer >= DGX_GE_TINT_LAYERS) return;
    if (layer == 0) {
        dgx_ge_frame_tint(frame, rgb, amount);
        return;
    }
    uint8_t *const t = &frame->tints[layer - 1];
    uint32_t *const c = &frame->tints_rgb[layer - 1];
    if (*t == amount && (!amount || *c == rgb)) return;
    *c = rgb, *t = amount;
    to_lut(frame, 0, 256);
    dgx_ge_frame_invalidate_all(frame);
}

/* The index of the color of the frame nearest to rgb (0 when it has none). */
static uint8_t nearest(const dgx_ge_frame_t *frame, const uint8_t rgb[3])
{
    int best = 0, least = 0x7FFFFFFF;
    for (int at = 1; at <= frame->colors_used; ++at) {
        const int dr = frame->rgb[at][0] - rgb[0], dg = frame->rgb[at][1] - rgb[1], db = frame->rgb[at][2] - rgb[2];
        const int d = dr * dr + dg * dg + db * db;
        if (d < least) least = d, best = at;
    }
    return (uint8_t)best;
}

bool dgx_ge_frame_add_colors(dgx_ge_frame_t *frame, const uint8_t (*rgb)[3], int count, uint8_t *map)
{
    int used = frame->colors_used;
    for (int i = 0; i < count; ++i) {
        int at = 1;
        while (at <= used && memcmp(frame->rgb[at], rgb[i], 3)) ++at;
        if (at > used) {
            if (used == 255) {
                /* no room: what was taken here is given back (used is not stored), every color the nearest the frame has */
                for (int k = 0; k < count; ++k) map[k] = nearest(frame, rgb[k]);
                return false;
            }
            memcpy(frame->rgb[at], rgb[i], 3);
            used = at;
        }
        map[i] = (uint8_t)at;
    }
    to_lut(frame, frame->colors_used + 1, used - frame->colors_used);
    frame->colors_used = (uint16_t)used;
    return true;
}

void dgx_ge_frame_forget_colors(dgx_ge_frame_t *frame)
{
    frame->colors_used = 0;
}

void dgx_ge_frame_invalidate_all(dgx_ge_frame_t *frame)
{
    frame->dirty[0]    = frame->canvas.clip;
    frame->dirty_count = 1;
}

/* What it costs to send two rectangles as one: the pixels sent besides theirs. */
static int merge_waste(dgx_ge_rect_t a, dgx_ge_rect_t b)
{
    return dgx_ge_rect_area(dgx_ge_rect_union(a, b)) - dgx_ge_rect_area(a) - dgx_ge_rect_area(b) +
           dgx_ge_rect_area(dgx_ge_rect_intersect(a, b));
}


static void mark(dgx_ge_frame_t *frame, dgx_ge_rect_t r)
{
    if (half(frame) && !dgx_ge_rect_empty(r)) {
        /* by whole twos of points, out from its edges (the frame's own sides are even) */
        const int x = r.x & ~1, y = r.y & ~1;
        r = dgx_ge_rect(x, y, ((r.x + r.w + 1) & ~1) - x, ((r.y + r.h + 1) & ~1) - y);
    }
    r = dgx_ge_rect_intersect(r, frame->canvas.clip);
    if (dgx_ge_rect_empty(r)) return;
    /* merge with every rectangle it overlaps or nearly does, again and again while it grows */
    for (int i = 0; i < frame->dirty_count;) {
        if (merge_waste(r, frame->dirty[i]) <= DGX_GE_FRAME_WINDOW_PIXELS) {
            r                  = dgx_ge_rect_union(r, frame->dirty[i]);
            frame->dirty[i]    = frame->dirty[--frame->dirty_count];
            i                  = 0;
        } else {
            ++i;
        }
    }
    if (frame->dirty_count < DGX_GE_FRAME_MAX_DIRTY) {
        frame->dirty[frame->dirty_count++] = r;
        return;
    }
    /* no place left: it goes together with the one it costs least with */
    int best = 0, best_waste = merge_waste(r, frame->dirty[0]);
    for (int i = 1; i < frame->dirty_count; ++i) {
        int waste = merge_waste(r, frame->dirty[i]);
        if (waste < best_waste) best = i, best_waste = waste;
    }
    r = dgx_ge_rect_union(r, frame->dirty[best]);
    frame->dirty[best] = frame->dirty[--frame->dirty_count];
    mark(frame, r);
}

void dgx_ge_frame_invalidate(dgx_ge_frame_t *frame, dgx_ge_rect_t r)
{
    const int k = reach(frame);
    if (k && !dgx_ge_rect_empty(r)) r = dgx_ge_rect(r.x - k, r.y - k, r.w + 2 * k, r.h + 2 * k);
    mark(frame, r);
}

void dgx_ge_frame_upside_down(dgx_ge_frame_t *frame, bool upside)
{
    if (frame->upside == upside) return;
    frame->upside = upside;
    if (frame->orient && !frame->orient(frame->display, upside)) frame->orient = NULL; /* it could not: rows one by one */
    dgx_ge_frame_invalidate_all(frame);
}

void dgx_ge_frame_wipe(dgx_ge_frame_t *frame, int x)
{
    frame->wiping = x >= 0;
    frame->wipe_x = (int16_t)(x < 0 ? 0 : x > dgx_ge_frame_width(frame) ? dgx_ge_frame_width(frame) : x);
}

void dgx_ge_frame_present(dgx_ge_frame_t *frame)
{
#if DGX_GE_HAS_OVERLAY
    /*
     * The display's overlay layer (DGX: buttons over the picture, someone else's virtual screen) changed: what lies
     * under its change goes again, and DGX mixes the layer in on the way. Asked before anything else, a still game
     * included, so that a button pressed is seen though nothing of the game moved.
     */
    int ox, oy, ow, oh;
    if (dgx_overlay_take_dirty(frame->display, &ox, &oy, &ow, &oh)) dgx_ge_frame_invalidate_pixels(frame, dgx_ge_rect(ox, oy, ow, oh));
#endif
    if (!frame->dirty_count) return;
    if (frame->ui && !ui_bands(frame)) dgx_ge_frame_ui(frame, NULL, NULL); /* no memory for its bands at this scale: no tree */
    dgx_screen_batch_begin(frame->display);
    const int h = dgx_ge_frame_height(frame);
    const int wipe = half(frame) ? frame->wipe_x & ~1 : frame->wipe_x, rows = half(frame) ? 2 : 1;
    int       waiting = 0; /* wiping: the parts right of the wipe, kept at the front of the list */
    for (int i = 0; i < frame->dirty_count; ++i) {
        dgx_ge_rect_t r = frame->dirty[i];
        if (frame->wiping && r.x + r.w > wipe) {
            const int left = wipe - r.x;
            frame->dirty[waiting++] = left > 0 ? dgx_ge_rect(wipe, r.y, r.w - left, r.h) : r;
            if (left <= 0) continue;
            r.w = left;
        }
        const int x = frame->display_x + dgx_ge_frame_pixels(frame, r.x);
        if (!frame->upside) {
            send(frame, r.x, r.y, r.w, r.h, x, frame->display_y + dgx_ge_frame_pixels(frame, r.y));
        } else if (frame->orient) {
            /* the display turns its rows itself (about its own height): the rows go where they come out mirrored in the frame */
            const int top = frame->display->height - frame->display_y - dgx_ge_frame_pixels(frame, h);
            send(frame, r.x, r.y, r.w, r.h, x, top + dgx_ge_frame_pixels(frame, r.y));
        } else {
            for (int y = r.y; y < r.y + r.h; y += rows) /* a row at a time (at 1.5 two), to its mirrored place */
                send(frame, r.x, y, r.w, rows, x, frame->display_y + dgx_ge_frame_pixels(frame, h - rows - y));
        }
        frame->pixels_sent += (uint32_t)dgx_ge_frame_pixels(frame, r.w) * (uint32_t)dgx_ge_frame_pixels(frame, r.h);
    }
    frame->dirty_count = waiting;
    dgx_screen_batch_end(frame->display);
}

bool dgx_ge_frame_ui(dgx_ge_frame_t *f, dgx_ui_t *ui, dgx_ui_paint_t *paint)
{
    if (ui == f->ui && paint == f->ui_paint) return true;
    /* the place the tree before lay on: the frame's again */
    if (f->ui) dgx_ge_frame_invalidate_pixels(f, f->ui_box), dgx_ge_frame_invalidate_pixels(f, ui_box(f));
    f->ui = NULL, f->ui_paint = NULL, f->ui_box = dgx_ge_rect(0, 0, 0, 0);
    if (!ui || !paint) {
        if (f->ui_band) dgx_screen_destroy(&f->ui_band);
        free(f->ui_colors), f->ui_colors = NULL;
        return true;
    }
    if (!f->ui_colors && !(f->ui_colors = malloc(256 * sizeof *f->ui_colors))) return false;
    for (int i = 0; i < 256; ++i) f->ui_colors[i] = f->lut[i];
    f->ui = ui, f->ui_paint = paint;
    if (!ui_bands(f)) {
        f->ui = NULL, f->ui_paint = NULL;
        return false;
    }
    paint->scr = f->display, paint->colors = f->ui_colors, paint->color_count = 256;
    dgx_ui_background_set(paint, ui_under, NULL);
    return true;
}

/* A rectangle of the display the tree told changed: the frame under it sent again, the tree composed over it. */
static void ui_told(void *ctx, dgx_ui_rect_t r)
{
    dgx_ge_frame_invalidate_pixels(ctx, dgx_ge_rect(r.x, r.y, r.w, r.h));
}

bool dgx_ge_frame_ui_changes(dgx_ge_frame_t *f, uint32_t now_ms)
{
    if (!f->ui) return false;
    const bool          more = dgx_ui_paint_changes(f->ui, f->ui_paint, now_ms, ui_told, f);
    const dgx_ge_rect_t box  = ui_box(f);
    if (!dgx_ge_rect_equal(box, f->ui_box)) {
        /* the root laid elsewhere, or first laid: where it lay and where it lies sent again */
        dgx_ge_frame_invalidate_pixels(f, f->ui_box);
        dgx_ge_frame_invalidate_pixels(f, box);
        f->ui_box = box;
    }
    return more;
}

void dgx_ge_going_start(dgx_ge_going_t *going, const dgx_ge_go_t *go, uint32_t now_ms)
{
    *going = (dgx_ge_going_t){.go = *go, .since_ms = now_ms, .going = true};
}

bool dgx_ge_going_play(dgx_ge_going_t *going, dgx_ge_frame_t *frame, uint32_t now_ms)
{
    if (!going->going) return false;
    const uint32_t t = now_ms - going->since_ms, ms = going->go.ms;
    const bool     fade = going->go.transition == DGX_GE_GO_FADE, wipe = going->go.transition == DGX_GE_GO_WIPE;
    bool           arrive = false;
    if (!going->there && (!fade || t >= ms)) going->there = arrive = true;
    if (wipe) {
        /* the frame is the new picture already: its columns left of the wipe go to the display */
        const int w = dgx_ge_frame_width(frame);
        dgx_ge_frame_wipe(frame, t >= ms || !ms ? -1 : (int)((uint64_t)t * (uint32_t)w / ms));
        if (t >= ms) going->going = false;
        return arrive;
    }
    if (!fade || t >= 2 * ms) {
        if (fade) dgx_ge_frame_tint_layer(frame, DGX_GE_TINT_GOING, 0, 0);
        going->going = false;
        return arrive;
    }
    const uint32_t dark = t < ms ? t : 2 * ms - t;
    dgx_ge_frame_tint_layer(frame, DGX_GE_TINT_GOING, 0, (uint8_t)(dark * 255 / ms));
    return arrive;
}
