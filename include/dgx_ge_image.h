#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "dgx_image.h"
#include "dgx_ge_types.h"

/*
 * Pictures are those of DGX (dgx_image.h): unpacked, 1, 4 or 8 bits a pixel,
 * 0 always transparent, an origin they stand by and are mirrored and turned about, and
 * a map of their values to indices of the frame. dgx_image_blit() draws them.
 * Here is what the engine adds: the frame as rows of indices to fill, and
 * where a picture lies.
 */

/* The flags of a picture in a scene, besides those of dgx_ge_scene.h. */
#define DGX_GE_BLIT_FLIP_X     1u /* mirrored left to right about the column of its origin */
#define DGX_GE_BLIT_SILHOUETTE 2u /* every pixel that is not 0 becomes the color, whatever the map */

/*
 * Where a picture drawn with its origin at x, y lies, in an orientation (dgx_ge_orient: mirrored, turned; a bool flip
 * as before), each of its pixels a square of scale (0, 1: as it is). A quarter turn swaps its width and height.
 */
static inline dgx_ge_rect_t dgx_ge_image_box_scaled(const dgx_image_t *image, int x, int y, unsigned orient, int scale)
{
    const int           n = scale > 1 ? scale : 1;
    const dgx_ge_rect_t r = dgx_ge_orient_rect(orient, 0, 0, -image->origin_x, -image->origin_y, image->width, image->height);
    return dgx_ge_rect(x + r.x * n, y + r.y * n, r.w * n, r.h * n);
}

/* Where a picture drawn with its origin at x, y lies. */
static inline dgx_ge_rect_t dgx_ge_image_box(const dgx_image_t *image, int x, int y, unsigned orient)
{
    return dgx_ge_image_box_scaled(image, x, y, orient, 1);
}

/* The orientation of DGX that draws a picture so (dgx_image_blit_t.orientation). */
static inline dgx_output_orientation_t dgx_ge_orient_output(unsigned orient)
{
    static const dgx_output_orientation_t of[8] = {DgxOutputNormal,     DgxOutputMirrorX,   DgxOutputRotate90CW,  DgxOutputTransverse,
                                                   DgxOutputRotate180,  DgxOutputMirrorY,   DgxOutputRotate90CCW, DgxOutputTranspose};
    return of[orient & 7u];
}

/* Rows of indices and the rectangle that may be changed. */
typedef struct {
    uint8_t      *pixels;
    int           stride;
    dgx_ge_rect_t clip;
} dgx_ge_canvas_t;

/* Fill a rectangle of the canvas, cut by its clip. */
void dgx_ge_canvas_fill(const dgx_ge_canvas_t *canvas, dgx_ge_rect_t r, uint8_t color);

/*
 * Besides the flags of the blit (DGX_GE_BLIT_*), an item may be:
 * - a fill: no picture, its clip filled with its color: a strip of black a
 *   game wipes a place with, a brick of a color;
 * - on a card: its picture drawn on a rectangle of its color as large as the
 *   picture, as a game of old drew a picture that hides what is behind it.
 */
#define DGX_GE_ITEM_FILL 0x40u
#define DGX_GE_ITEM_CARD 0x80u
/*
 * Repeated: its picture laid again and again over its clip, the first with
 * its origin at x, y, the next a picture's width on, a height down (the edge
 * of a frame, a floor of tiles of one picture), each about its origin as one
 * picture alone (mirrored and turned round it too). Its clip is where it lies.
 */
#define DGX_GE_ITEM_REPEAT 0x10u
/*
 * An actor seen only in the open space it is in, as the space of its layer
 * says (dgx_ge_scene_space): a person under a ceiling, behind a wall. Its clip
 * is its body (empty: the box of its picture), its feet at the bottom of the
 * body, feet_dx from its middle (where it stands, which may not be the middle
 * of what it shows); the scene puts there what of it is seen. A child of it
 * (dgx_ge_item_child) is seen where its carrier is.
 */
#define DGX_GE_ITEM_OPEN_SPACE 0x20u
/*
 * Seen in open space, and gone into an opening (dgx_ge_tiles.h: a door it
 * goes up the stairs behind): seen only through the opening by its feet as
 * well. The game says when, as it makes the item: by the picture of the frame.
 */
#define DGX_GE_ITEM_INSIDE 0x04u

typedef struct {
    const dgx_image_t *image; /* NULL: nothing is drawn, unless it is a fill */
    const uint8_t        *map;   /* the values 1.. to indices of the frame: 15 bytes are read at 4 bits, 255 at 8 */
    int16_t               x, y;  /* of the origin, in the scene (an overlay: pixels of the display) */
    int16_t               key;   /* in a layer ordered by key */
    dgx_ge_rect_t         clip;  /* in the scene (an overlay of the frame: in pixels of the display); empty: no clip of its own */
    uint8_t               layer;
    uint8_t               flags; /* DGX_GE_BLIT_*, DGX_GE_ITEM_* */
    uint8_t               color; /* of a 1-bit picture, a silhouette, a fill, a card */
    int8_t                feet_dx; /* its feet from the middle of the bottom of its body, of its picture when not in open space (no more room than the padding) */
    uint8_t               scale;   /* each pixel of its picture a square of so many (0, 1: as it is): a picture in display pixels at the frame's scale */
    uint8_t               turn;    /* quarter turns clockwise about its origin, 0..3, after the mirror of DGX_GE_BLIT_FLIP_X (no more room than the padding) */
} dgx_ge_item_t;

/* The orientation an item is drawn in (dgx_ge_orient): its mirror and its turn. */
static inline unsigned dgx_ge_item_orient(const dgx_ge_item_t *item)
{
    return dgx_ge_orient(item->flags & DGX_GE_BLIT_FLIP_X, item->turn);
}

/* Are two items drawn the same (where, what, how)? */
static inline bool dgx_ge_item_same(const dgx_ge_item_t *a, const dgx_ge_item_t *b)
{
    return a->image == b->image && a->map == b->map && a->x == b->x && a->y == b->y && a->key == b->key && dgx_ge_rect_equal(a->clip, b->clip) &&
           a->layer == b->layer && a->flags == b->flags && a->color == b->color && a->scale == b->scale && a->turn == b->turn;
}

/*
 * What hides a part of an actor behind it: a box, whole or with one slanted side, the edge of a floor seen at an angle;
 * or the points of a picture that are not 0, the bars of a gate.
 * The slanted side begins at a corner of the box and goes run points across in rise rows, into the box: run over 0 it is
 * the left side, under 0 the right one; rise over 0 it goes up from the bottom row, under 0 down from the top one. The
 * k-th row from there, 0 the first, hides from k * |run| / |rise| points in, rounded down. run or rise 0: the whole box.
 *
 * image: a picture of 1, 4 or 8 bits as it is, not mirrored, not turned, its top left at that of the box, the box as
 * large as it; there run and rise say nothing. The scene keeps the pointer until the next frame is
 * drawn, and tells a picture by it alone: its points stay as they are meanwhile. NULL: the box.
 */
typedef struct {
    dgx_ge_rect_t box;
    int8_t        run, rise;
    const dgx_image_t *image;
} dgx_ge_cut_t;

/* What a cut hides of row y: the points from *x0 up to *x1, not that one (of a picture, those among them that are not 0); false when nothing of it. */
static inline bool dgx_ge_cut_row(const dgx_ge_cut_t *cut, int y, int *x0, int *x1)
{
    const int down = y - cut->box.y;
    if (down < 0 || down >= cut->box.h) return false;
    *x0 = cut->box.x, *x1 = cut->box.x + cut->box.w;
    if (cut->run && cut->rise && !cut->image) {
        const int row = cut->rise > 0 ? cut->box.h - 1 - down : down;
        const int in  = row * (cut->run > 0 ? cut->run : -cut->run) / (cut->rise > 0 ? cut->rise : -cut->rise);
        if (cut->run > 0) *x0 += in;
        else *x1 -= in;
    }
    return *x0 < *x1;
}

/*
 * An item drawn into a screen of 8 bits (the frame's canvas, a strip of it): its origin at x, y of that screen, its
 * fill or card over box, all of it cut by clip (both in that screen's pixels); a repeated picture laid over the clip.
 */
void dgx_ge_item_draw(dgx_screen_t *into, const dgx_ge_item_t *item, int x, int y, dgx_ge_rect_t box, dgx_ge_rect_t clip);

/*
 * The same item with what count cuts hide left out (at most DGX_GE_MAX_CUTS), the cuts in that screen's pixels moved by
 * dx, dy: it is drawn a few rows at a time, and the hidden points are put back as they were (256 bytes of the stack).
 */
#define DGX_GE_MAX_CUTS 16
void dgx_ge_item_draw_cut(dgx_screen_t *into, const dgx_ge_item_t *item, int x, int y, dgx_ge_rect_t box, dgx_ge_rect_t clip, const dgx_ge_cut_t *cuts,
                          int count, int dx, int dy);

/*
 * The same item in colors into a screen of 16 bits, every index through lut (the frame's palette): a band of the frame
 * at a scale of 1.5, where the points are mixed and have no indices. table is room for the 256 colors of a picture of 8
 * bits (written here, nothing of it kept), too large for a small stack.
 */
void dgx_ge_item_draw_colors(dgx_screen_t *into, const dgx_ge_item_t *item, int x, int y, dgx_ge_rect_t box, dgx_ge_rect_t clip, const uint16_t lut[256],
                             uint32_t table[256]);

#ifdef __cplusplus
}
#endif
