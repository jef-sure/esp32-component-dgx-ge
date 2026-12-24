#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "dgx_screen.h"
#include "dgx_ge_anim.h"
#include "dgx_ge_graph.h"
#include "dgx_ge_image.h"
#include "dgx_ge_types.h"

#ifndef DGX_GE_FRAME_MAX_DIRTY
#define DGX_GE_FRAME_MAX_DIRTY 16
#endif

/*
 * What a window costs on the display, in pixels: two rectangles that would
 * send fewer pixels more than this as one are sent as one. Measured on a CYD
 * (ILI9341 on SPI at 40 MHz): a window ~58 us, a pixel ~0.52 us.
 */
#ifndef DGX_GE_FRAME_WINDOW_PIXELS
#define DGX_GE_FRAME_WINDOW_PIXELS 100
#endif

/*
 * Layers of tints, mixed into the palette one over another in their order: the game's and its scripts' (a setting of
 * brightness, a drunk hero, a flash), and the last one a transition's (dgx_ge_going_play: dark between two scenes).
 */
#define DGX_GE_TINT_LAYERS 4
#define DGX_GE_TINT_GOING  (DGX_GE_TINT_LAYERS - 1)

/*
 * The picture of the game: an 8-bit virtual screen of DGX, a palette of 256
 * colors for it and the rectangles that have changed since it was last shown.
 * Only those go to the display, through the palette, as the games of the time
 * did: a 320x200 frame takes 64 KB, its RGB565 copy would take 128 KB.
 */
typedef struct {
    dgx_screen_t *buffer;  /* 8-bit, linear */
    dgx_ge_canvas_t   canvas;  /* its pixels, clipped to the whole frame */
    dgx_screen_t *display; /* where it is shown */
    int           display_x, display_y;
    uint16_t      lut[256]; /* the palette in the format of the display */
    uint8_t       rgb[256][3]; /* the same as RGB888, what fades and flashes are counted from */
    uint16_t      colors_used; /* indices 1 .. colors_used are given to sets; 0 is the paper */
    uint32_t      tint_rgb;    /* a color mixed into the whole palette on the display (dgx_ge_frame_tint), RGB888 */
    uint8_t       tint;        /* how much of it, of 255; 0 none: the first layer of tints */
    uint8_t       tints[DGX_GE_TINT_LAYERS - 1];     /* the layers after it (dgx_ge_frame_tint_layer), how much, 0 none */
    uint32_t      tints_rgb[DGX_GE_TINT_LAYERS - 1]; /* and their colors */
    /*
     * Upside down (a potion of the game): the picture shown with its rows the
     * other way. Where the display can do it itself (a driver: the ILI9341's
     * row order), the platform gives orient, and the rows go to their mirrored
     * places as they are; else they are sent one by one, the other way round.
     */
    bool          upside;
    bool        (*orient)(dgx_screen_t *display, bool upside); /* the display's own; NULL none */
    bool          wiping;      /* a wipe going (dgx_ge_frame_wipe): only the columns left of wipe_x go to the display */
    int16_t       wipe_x;
    dgx_ge_rect_t     dirty[DGX_GE_FRAME_MAX_DIRTY];
    int           dirty_count;
    uint32_t      pixels_sent; /* since the frame was made, for statistics */
    /*
     * The scale: pixels of the display a point of the frame, each way (dgx_ge_frame_scale). The frame stays the
     * size of the scene in RAM; a point becomes a square of scale x scale pixels as it is sent, through scaled, a
     * strip of scale rows the width of the display part (8-bit, NULL at 1), or a band of more rows of the frame at
     * once, as many as band bytes hold (dgx_ge_frame_band: the board's choice). At a scale of 1.5 scale is 1, its
     * whole part, and scale16 24: a point in sixteenths of a pixel, at every scale (dgx_ge_frame_pixels), as
     * dgx_ui_init16() and DGX_FONTS_SCALE16 count; every 2 x 2 points are 3 x 3 pixels of mixed colors, so scaled is
     * of 16 bits then, its rows threes, and the overlays are drawn into it in colors (item_colors: room for those of
     * a picture of 8 bits, 1 KB; NULL at a whole scale).
     */
    uint8_t       scale, scale16;
    uint32_t     *item_colors;
    dgx_screen_t *scaled;
    uint32_t      band;
    /*
     * Overlays: items in pixels of the display (a layer of the scene in pixels: text, a dialog), laid over the
     * frame as it is sent, inside the strip, at the display's own resolution. The lists live from the first
     * overlay on; shown is what went to the display last, for what changed to be marked under it, with the box
     * each covered then (its picture may have changed in place since: a text laid anew).
     */
    dgx_ge_item_t *overlays, *shown_overlays;
    dgx_ge_rect_t *shown_boxes;
    uint8_t        overlay_count, shown_overlay_count, overlay_capacity;
    uint8_t        smooth; /* at a scale of 1.5, 2, 3 or 4: how the points are scaled, DGX_GE_SMOOTH_* (dgx_ge_frame_smooth) */
    dgx_ge_rect_t  cover;  /* pixels of the display something else draws on (dgx_ge_frame_cover): not sent; w 0 none */
    /*
     * A tree of dgx-ui over it all (dgx_ge_frame_ui): the tree and its paint, the palette packed for it (256 colors,
     * the paint's table), the band of 16 bits a part of the display it lies on is composed in, and where its root
     * lay when it was last told; NULL none.
     */
    struct dgx_ui_t       *ui;
    struct dgx_ui_paint_t *ui_paint;
    uint32_t              *ui_colors;
    dgx_screen_t          *ui_band;
    dgx_ge_rect_t          ui_box;
} dgx_ge_frame_t;

/*
 * Rows of the frame a band holds at a scale of 1 when a tree of dgx-ui lies over it (dgx_ge_frame_ui): the tree is
 * composed into a band at a time, so a band of more rows walks the tree fewer times. Two bands' worth of RAM: 8 bits
 * and 16 a point of the display. At 1.5 as many rows of the frame too, in one band of 16 bits.
 */
#ifndef DGX_GE_FRAME_UI_ROWS
#define DGX_GE_FRAME_UI_ROWS 16
#endif

#ifndef DGX_GE_FRAME_OVERLAYS
#define DGX_GE_FRAME_OVERLAYS 24
#endif

/*
 * The overlays of a frame: given anew every frame of the game between begin and end (as the actors of a scene are;
 * dgx_ge_scene_actors_begin and dgx_ge_scene_draw call these for a layer in pixels). x, y, clip of an item in pixels
 * of the display; a fill fills its clip. end marks the frame under every overlay that changed, came or went. False
 * when there is no room (DGX_GE_FRAME_OVERLAYS) or no memory.
 */
void dgx_ge_frame_overlays_begin(dgx_ge_frame_t *frame);
bool dgx_ge_frame_overlay(dgx_ge_frame_t *frame, const dgx_ge_item_t *item);
void dgx_ge_frame_overlays_end(dgx_ge_frame_t *frame);

/*
 * At a scale of 1.5, 2, 3 or 4, the points scaled smooth instead of as blocks, on the indices of the palette, by DGX
 * (DGX_VSCREEN_SMOOTH, _SMOOTH_SFX), the same with overlays and without: DGX_GE_SMOOTH_ON, Scale2x (EPX) at 2,
 * Scale3x at 3 (and at 1.5, two pixels of it then mixed into one each way), Scale2x twice at 4 — a corner of points that lie like a step is filled in, so a slanted edge loses its
 * stairs; DGX_GE_SMOOTH_SFX, their SFX variants (Scale2xSFX, Scale3xSFX), which keep thin slanted lines whole and cost
 * more. No new colors, no blur, at a whole scale. The look of the game changes (it is the smoothing of the emulators), so it is a
 * choice of the game or the player, off by default (true is DGX_GE_SMOOTH_ON). At other scales it does nothing.
 * Smoothed, a square looks at the points around its own: a changed place is sent with one point more around it, two
 * with SFX or at 4 (dgx_ge_frame_invalidate); a place under an overlay, as it is.
 */
enum { DGX_GE_SMOOTH_NONE, DGX_GE_SMOOTH_ON, DGX_GE_SMOOTH_SFX };
bool dgx_ge_frame_smooth(dgx_ge_frame_t *frame, int how);

/*
 * The picture moved by dx, dy points (a scene whose window went the other way): the frame's own pixels move in
 * RAM, the display moves its picture itself when it can (dgx_scroll_no_fill: a panel along its own axis, a display
 * read back; else all of the frame is sent again), what was marked moves with it, and the strips that came in at
 * the edges are marked for the scene to draw. The overlays stay where they are: the frame under them is marked, and
 * where the display moved them along.
 * Upside down, wiping, a move as large as the frame, or at a scale of 1.5 one by an odd number of points: all of it is drawn again. True when the display moved it.
 */
bool dgx_ge_frame_scroll(dgx_ge_frame_t *frame, int dx, int dy);

/*
 * A rectangle of the display (pixels) covered by something that draws there itself (a keyboard on the display, DGX-DI's):
 * the frame sends nothing into it, to the pixel, whatever the scale, overlays and the way up, and does not move the
 * display's picture itself (dgx_ge_frame_scroll draws all again). A rectangle of no size: nothing covered; what was
 * covered is marked, drawn anew as the frame has it. One at a time: another replaces it.
 */
void dgx_ge_frame_cover(dgx_ge_frame_t *frame, dgx_ge_rect_t display);

/*
 * A tree of dgx-ui over the frame (a talk: dgx_ge_talk_view.h), in pixels of the display, over the overlays too: a
 * part of the display its root lies on is made in 16 bits, the frame through its palette and the overlays as always,
 * then the tree composed over them (dgx_ui_paint_area_to()), and sent once; the rest goes as it went. Its paint draws
 * on the display (scr), in the frame's palette (colors: frame->ui_colors, 256, packed for the display: the maps of
 * the pack's pictures are its indices), over what lies under it (a background that leaves the frame where it is).
 * The paint is the game's, the rest of it set here. Takes RAM for the band while a tree is given: a band of the
 * scale's rows (DGX_GE_FRAME_UI_ROWS at 1) in 16 bits. NULL: none; the place it lay on is sent again. False when
 * there is no memory (no tree then).
 */
struct dgx_ui_t;
struct dgx_ui_paint_t;
bool dgx_ge_frame_ui(dgx_ge_frame_t *frame, struct dgx_ui_t *ui, struct dgx_ui_paint_t *paint);

/*
 * What changed in the tree marked for the frame to send (dgx_ui_paint_changes()): once a frame of the game, before
 * dgx_ge_frame_present, at the moment the tree's looks count by. True when a look asks for time (letters coming, a
 * text scrolling): the next frame calls it again.
 */
bool dgx_ge_frame_ui_changes(dgx_ge_frame_t *frame, uint32_t now_ms);

/* Mark the frame under a rectangle of the display (pixels), whatever the scale and the way up: sent again, nothing of it changed. */
void dgx_ge_frame_invalidate_pixels(dgx_ge_frame_t *frame, dgx_ge_rect_t display);

dgx_ge_frame_t *dgx_ge_frame_create(dgx_screen_t *display, int x, int y, int width, int height);
void        dgx_ge_frame_destroy(dgx_ge_frame_t **frame);

/*
 * Shown scale times larger: every point of the frame a square of scale x scale pixels of the display, from the
 * frame's place on it (a frame of 320x200 at 4 fills 1280x800). Nothing of the frame or the scene changes: the
 * pictures stay as they are, the motion goes in steps of scale pixels, as the games of the time went on larger
 * screens. 1 to 8, whole, or 1.5; the whole frame is sent again. False for another scale, or when there is no memory
 * for the strip (the scale stays).
 *
 * At 1.5 a frame of 320x200 is 480x300 of a display of 480x320. Every 2 x 2 points are 3 x 3 pixels, a pixel between
 * two points a mix of their colors (DGX_VSCREEN_SCALE(1.5), in DGX since 0.12.25; false with one before it): the
 * frame's width and height are even, else false. Write 1.5: 3 / 2 is 1 in C.
 */
bool dgx_ge_frame_scale(dgx_ge_frame_t *frame, float scale);

/*
 * The scaled frame sent in bands of up to so many bytes (of 8-bit points of the display) rather than a strip of a
 * row of the frame at a time: a display that takes large pieces faster (a turned DSI panel, by DMA) wants it, at
 * that cost of RAM while the frame is scaled. 0: a strip, as it is made. False when there is no room for the band
 * (the strip stays).
 */
bool dgx_ge_frame_band(dgx_ge_frame_t *frame, uint32_t bytes);

/*
 * A frame of width x height points made for the display, as a game makes one: scale times larger (dgx_ge_frame_scale),
 * 0 the largest whole scale at which all of it is seen (1 when even that is too large, 8 at most; never 1.5, which a game
 * asks for itself), in the middle of the display; then sent in bands of band bytes (dgx_ge_frame_band; the board's choice: 128 KB to a panel of MIPI-DSI, whose
 * bus_type is DGX_BUS_DSI, 0 a strip to a panel on a bus). The scale it took is frame->scale (frame->scale16); a band there was no room
 * for leaves a strip, frame->band 0. NULL when there is no memory for the frame or for its strip (nothing is kept), or
 * for a scale dgx_ge_frame_scale does not take.
 */
dgx_ge_frame_t *dgx_ge_frame_fit(dgx_screen_t *display, int width, int height, float scale, uint32_t band);

static inline int dgx_ge_frame_width(const dgx_ge_frame_t *f)
{
    return f->buffer->width;
}

static inline int dgx_ge_frame_height(const dgx_ge_frame_t *f)
{
    return f->buffer->height;
}

/* So many points of the frame in pixels of the display at its scale, rounded down (at 1.5 an odd number of points ends in the middle of a pixel). */
static inline int dgx_ge_frame_pixels(const dgx_ge_frame_t *f, int points)
{
    return points * f->scale16 >> 4;
}

/*
 * The colors of a set of pictures given indices of the frame: a color the
 * frame has already shares its index, a new one takes the next free index.
 * map gets the index of every color, as dgx_image_blit() takes it. False
 * when the 255 indices are not enough; then no index is taken and map gets,
 * for every color, the nearest the frame has (0 when it has none). Only count
 * bytes of map are written, but dgx_image_blit() reads 15 of them for a picture
 * of 4 bits and 255 for one of 8: a map to draw by is as long.
 */
bool dgx_ge_frame_add_colors(dgx_ge_frame_t *frame, const uint8_t (*rgb)[3], int count, uint8_t *map);

/* Forget the colors given to sets: a new room, a new level. The paper, index 0, stays. */
void dgx_ge_frame_forget_colors(dgx_ge_frame_t *frame);

/* A change of the palette changes every pixel on the display: the whole frame is sent again. */
void dgx_ge_frame_set_color(dgx_ge_frame_t *frame, uint8_t index, uint8_t r, uint8_t g, uint8_t b);
void dgx_ge_frame_set_palette(dgx_ge_frame_t *frame, int first, int count, const uint8_t (*rgb)[3]);

/*
 * The world in another color: so much of rgb (RGB888) mixed into every color
 * of the palette on the display, the colors given later too (a new room);
 * 0 none. The frame keeps its own colors: what is drawn does not change, only
 * how it is shown. The whole frame is sent again.
 */
void dgx_ge_frame_tint(dgx_ge_frame_t *frame, uint32_t rgb, uint8_t amount);

/*
 * A layer of tints (0..DGX_GE_TINT_LAYERS - 1; 0 is dgx_ge_frame_tint's): its rgb mixed so much into the colors the
 * layers before it made, so that a brightness, a drunk hero and a fade between scenes show together, none taking the
 * others' place. The last layer is the transitions' (dgx_ge_going_play). The whole frame is sent again when it changes.
 */
void dgx_ge_frame_tint_layer(dgx_ge_frame_t *frame, int layer, uint32_t rgb, uint8_t amount);

/*
 * What a script says of the frame (tint <layer>, <rgb>, <amount>: DGX_GE_ANIM_TINT) done to it, in the game's say:
 * true when it was that, false for anything else, as dgx_ge_anim_said_sound does for sounds.
 */
static inline bool dgx_ge_frame_said(dgx_ge_frame_t *frame, dgx_ge_anim_say_t what, uint8_t value)
{
    if (what != DGX_GE_ANIM_TINT) return false;
    dgx_ge_frame_tint_layer(frame, value, (uint32_t)dgx_ge_anim_said(0), (uint8_t)dgx_ge_anim_said(1));
    return true;
}

/*
 * Mark a rectangle as changed (smoothed, with the points around it whose squares look at it, dgx_ge_frame_smooth).
 * Close rectangles are merged, and when there are too many of them the two that cost least together become one.
 */
void dgx_ge_frame_invalidate(dgx_ge_frame_t *frame, dgx_ge_rect_t r);
void dgx_ge_frame_invalidate_all(dgx_ge_frame_t *frame);

/* Send what has changed to the display and forget it. */
void dgx_ge_frame_present(dgx_ge_frame_t *frame);

/*
 * A wipe, left to right (the games of the time: a new picture drawn over the
 * old one a strip at a time): the frame is the new picture already, and only
 * its columns left of x go to the display; what changed right of it waits,
 * marked, until the wipe gets there. The game moves x on as time goes; below
 * 0 the wipe is over and all that waits goes. Nothing is kept for it.
 */
void dgx_ge_frame_wipe(dgx_ge_frame_t *frame, int x);

/*
 * Going by an exit of the graph (dgx_ge_graph_exit), its transition played on the frame as long as the exit says:
 * at once (cut, seamless); dark by the middle and bright again (fade, the last layer of tints); there at once and the
 * new picture wiped over the old one left to right (wipe). Where to go and what to do there is the game's: it is told
 * when to arrive.
 */
typedef struct {
    dgx_ge_go_t go;       /* where to, how */
    uint32_t    since_ms; /* when it began */
    bool        going;    /* a transition is being played */
    bool        there;    /* told to arrive already */
} dgx_ge_going_t;

/* Begin going by an exit at now. */
void dgx_ge_going_start(dgx_ge_going_t *going, const dgx_ge_go_t *go, uint32_t now_ms);

/*
 * Once a tick: the transition on the frame as it is at now. True once, at the moment to arrive (cut, seamless, wipe:
 * the tick it began; fade: in the dark, at the middle): the game puts its scene and its hero there in this tick, and a
 * wipe goes on over the new picture. going->going is false once it is over, the frame as it was (no tint, no wipe).
 */
bool dgx_ge_going_play(dgx_ge_going_t *going, dgx_ge_frame_t *frame, uint32_t now_ms);

/* The picture upside down, or upright again: all of it shown anew (smoothed too: the upright picture mirrored, to the pixel). */
void dgx_ge_frame_upside_down(dgx_ge_frame_t *frame, bool upside);

#ifdef __cplusplus
}
#endif
