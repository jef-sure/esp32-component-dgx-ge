/*
 * The frame's marks against a full redraw: random series of changes of the set, actors, overlays and moves of the
 * window, drawn by the marks into one display and drawn whole every time into another; the two displays, and the two
 * frames, the same after every frame of the series. At every scale, 1.5 among them, blocks, smoothed and SFX. A tree of dgx-ui over
 * the frame too (dgx_ge_frame_ui): its changes told by its painter and composed into the bands they meet.
 */
#include <stdio.h>
#include <string.h>

#include "check.h"
#include "dgx_draw.h"
#include "dgx_ge_scene.h"
#include "dgx_ui_paint.h"
#include "dgx_ui_text.h"
#include "dgx_vscreen.h"
#include "fonts/GLCD5x7.h"

#define W      24
#define H      16
#define WORLD_W 64
#define WORLD_H 40
#define SERIES 24
#define STEPS  30
#define CHANGES 6 /* pieces of the set that change */

/* what a series may do: the kinds of change, alone and together, to tell which one leaves old pixels */
/* EARLY: now and then the window moved before the changes of its frame, else after; UPSIDE: now and then turned over */
/* TREE: a tree of dgx-ui over the frame, its text changed, moved, taken away and given again now and then */
enum { CHANGE = 1, SCROLL = 2, OVERLAY = 4, EARLY = 8, UPSIDE = 16, TREE = 32 };

static uint32_t dice;
static int roll(int n)
{
    dice = dice * 1103515245u + 12345u;
    return (int)((dice >> 16) % (uint32_t)n);
}

static uint8_t       noise_px[WORLD_W / 2 * WORLD_H];
static const uint8_t map3[15] = {1, 2, 3};
static const dgx_image_t noise = {.width = WORLD_W, .height = WORLD_H, .origin_x = 0, .origin_y = 0, .format = DGX_IMAGE_4BPP, .data = noise_px};
static const uint8_t     dot_px[] = {0xC0, 0x40}; /* a step: a point, and one below right of it */
static const dgx_image_t dot      = {.width = 2, .height = 2, .origin_x = 0, .origin_y = 0, .format = DGX_IMAGE_1BPP, .data = dot_px};

static dgx_ge_item_t fill(int x, int y, int w, int h, int layer, int color)
{
    dgx_ge_item_t item;
    memset(&item, 0, sizeof item);
    item.flags = DGX_GE_ITEM_FILL, item.clip = dgx_ge_rect(x, y, w, h), item.layer = (uint8_t)layer, item.color = (uint8_t)color;
    return item;
}

static dgx_ge_item_t a_change(void)
{
    if (roll(2)) return fill(roll(WORLD_W), roll(WORLD_H), 1 + roll(5), 1 + roll(5), 0, 1 + roll(5));
    dgx_ge_item_t item;
    memset(&item, 0, sizeof item);
    item.image = &dot, item.x = (int16_t)roll(WORLD_W), item.y = (int16_t)roll(WORLD_H), item.color = (uint8_t)(1 + roll(5));
    return item;
}

/* the tree: a frame of a border (its default look: fill 2, border 3) and a line of text in it */
static const dgx_ui_font_variant_t glcd[]   = {{.font = &GLCD5x7, .points = true}};
static const dgx_ui_text_style_t   in_glcd  = {.fonts = glcd, .count = 1};
static const char *const           words[] = {"A", "Hi", "On", "Go!", ""};

typedef struct {
    dgx_screen_t     *display;
    dgx_ge_frame_t   *frame;
    dgx_ge_scene_t   *scene;
    dgx_ui_t          ui;
    dgx_ui_node_t     nodes[4];
    dgx_ui_paint_t    paint;
    dgx_ui_textbox_t  box;
    char              text[8];
    dgx_ui_widget_t   root, label;
    bool              shown;
} side_t;

/* the scales gone through, in sixteenths, and pixels of the display so many points take at one */
static const int scales[] = {16, 24, 32, 48, 64};
#define SCALES ((int)(sizeof scales / sizeof scales[0]))
#define PX(points) ((points) * n / 16)

static bool side_make(side_t *s, int n, int how)
{
    /* the frame a little in from the corner of the display: its edges are not the display's */
    s->display = dgx_vscreen_init(PX(W) + 3, PX(H) + 2, 16, DgxScreenRGB);
    s->frame   = s->display ? dgx_ge_frame_create(s->display, 2, 1, W, H) : NULL;
    s->scene   = s->frame ? dgx_ge_scene_create(s->frame, 3, 1 + CHANGES, 4) : NULL;
    if (!s->scene || !dgx_ge_frame_scale(s->frame, (float)n / 16) || !dgx_ge_frame_smooth(s->frame, how)) return false;
    dgx_ge_frame_set_palette(s->frame, 0, 6, (const uint8_t[][3]){{0, 0, 0}, {255, 255, 255}, {255, 0, 0}, {0, 0, 255}, {0, 255, 0}, {255, 255, 0}});
    dgx_ge_scene_layer_pixels(s->scene, 2, true);
    dgx_ge_scene_add(s->scene, &(dgx_ge_item_t){.image = &noise, .map = map3});
    for (int i = 0; i < CHANGES; ++i) dgx_ge_scene_add(s->scene, &(dgx_ge_item_t){.layer = 0});
    /* the tree, a point of it as many pixels as the frame's: given to the frame when a series shows it */
    memset(&s->paint, 0, sizeof s->paint);
    dgx_ui_init16(&s->ui, s->nodes, 4, n);
    CHECK(dgx_ui_pixels_half(&s->ui) == (n == 24));
    dgx_ui_textbox_init(&s->box, s->text, sizeof s->text, 1, &in_glcd);
    s->root  = (dgx_ui_widget_t){.kind = DGX_UI_FRAME, .pad = 1};
    s->label = (dgx_ui_widget_t){.kind = DGX_UI_LABEL, .flags = DGX_UI_STRETCH, .text = &s->box};
    s->shown = false;
    return dgx_ui_add(&s->ui, -1, &s->root) == 0 && dgx_ui_add(&s->ui, 0, &s->label) == 1;
}

static void side_free(side_t *s)
{
    dgx_ge_frame_ui(s->frame, NULL, NULL);
    dgx_ui_paint_free(&s->paint);
    dgx_ui_free(&s->ui);
    dgx_ge_scene_destroy(&s->scene);
    dgx_ge_frame_destroy(&s->frame);
    dgx_screen_destroy(&s->display);
}

/* pixels of the two displays that differ, and points of the two frames */
static int differ(const side_t *a, const side_t *b)
{
    int d = 0;
    for (int y = 0; y < a->display->height; ++y)
        for (int x = 0; x < a->display->width; ++x) d += dgx_get_pixel(a->display, x, y) != dgx_get_pixel(b->display, x, y);
    for (int i = 0; i < W * H; ++i) d += a->frame->canvas.pixels[i] != b->frame->canvas.pixels[i];
    return d;
}

/* One series: the same frames on both sides, the second drawn whole every time. The number of frames that differ. */
static int series(int n, int how, int kinds, uint32_t seed, uint32_t *sent, uint32_t *sent_whole)
{
    side_t marks, whole;
    CHECK(side_make(&marks, n, how) && side_make(&whole, n, how));
    int wrong = 0, wx = 0, wy = 0;
    dice = seed;
    dgx_ge_item_t actors[4], overlays[2];
    int           actor_count = 0, overlay_count = 0;
    bool          tree = false;
    dgx_ui_rect_t root = {0};
    for (int step = 0; step < STEPS; ++step) {
        /* what this frame does, by dice, the same on both sides */
        int nx = wx, ny = wy;
        if ((kinds & SCROLL) && roll(3)) {
            const int far = roll(8) ? 3 : W; /* now and then too far to move: all drawn again */
            nx += roll(2 * far + 1) - far, ny += roll(2 * far + 1) - far;
            nx = nx < 0 ? 0 : nx > WORLD_W - W ? WORLD_W - W : nx;
            ny = ny < 0 ? 0 : ny > WORLD_H - H ? WORLD_H - H : ny;
        }
        const bool    early = (kinds & EARLY) && roll(2), turn = (kinds & UPSIDE) && roll(10) == 0;
        dgx_ge_item_t changed[2];
        int           handles[2], change_count = (kinds & CHANGE) ? roll(3) : 0;
        for (int i = 0; i < change_count; ++i) handles[i] = 1 + roll(CHANGES), changed[i] = a_change();
        if (step == 0 || roll(3) == 0) { /* the actors move now and then, else they stand */
            actor_count = roll(4);
            for (int i = 0; i < actor_count; ++i) actors[i] = fill(nx + roll(W) - 2, ny + roll(H) - 2, 1 + roll(4), 1 + roll(4), 1, 1 + roll(5));
        }
        if ((kinds & OVERLAY) && (step == 0 || roll(4) == 0)) { /* the overlays mostly stand still */
            overlay_count = roll(3);
            for (int i = 0; i < overlay_count; ++i) overlays[i] = fill(roll(PX(W)), roll(PX(H)), 1 + roll(PX(3)), 1 + roll(PX(3)), 2, 1 + roll(5));
        }
        /* the tree: shown or not, now and then elsewhere (partly off the frame too), its text another */
        const bool give = (kinds & TREE) && (step == 0 || roll(6) == 0), move = (kinds & TREE) && roll(5) == 0;
        if (give) tree = roll(4) != 0;
        if (give || move) root = dgx_ui_rect(roll(PX(W)) - 2, roll(PX(H)) - 2, PX(6) + roll(PX(14)), PX(9) + roll(PX(6)));
        const char *word = (kinds & TREE) && roll(3) == 0 ? words[roll(5)] : NULL;
        for (side_t *s = &marks; s; s = s == &marks ? &whole : NULL) {
            if (give && tree != s->shown) {
                CHECK(dgx_ge_frame_ui(s->frame, tree ? &s->ui : NULL, tree ? &s->paint : NULL));
                s->shown = tree;
            }
            if (give || move) dgx_ui_set_root(&s->ui, root.x, root.y, root.w, root.h);
            if (word) dgx_ui_text_set(&s->ui, 1, word);
            dgx_ge_frame_ui_changes(s->frame, (uint32_t)step * 40u);
            if (turn) dgx_ge_frame_upside_down(s->frame, !s->frame->upside);
            if (early) dgx_ge_scene_window(s->scene, nx, ny);
            for (int i = 0; i < change_count; ++i) dgx_ge_scene_change(s->scene, handles[i], &changed[i]);
            if (!early) dgx_ge_scene_window(s->scene, nx, ny);
            dgx_ge_scene_actors_begin(s->scene);
            for (int i = 0; i < actor_count; ++i) dgx_ge_scene_actor(s->scene, &actors[i]);
            for (int i = 0; i < overlay_count; ++i) dgx_ge_scene_actor(s->scene, &overlays[i]);
            if (s == &whole) dgx_ge_frame_invalidate_all(s->frame);
            dgx_ge_scene_render(s->scene);
        }
        wx = nx, wy = ny;
        wrong += differ(&marks, &whole) != 0;
    }
    *sent += marks.frame->pixels_sent, *sent_whole += whole.frame->pixels_sent;
    side_free(&marks), side_free(&whole);
    return wrong;
}

/*
 * Upside down with no way of the display's own (rows one by one): the picture the upright one mirrored, to the pixel,
 * smoothed too (the rows a point is made into the other way round as well), straight and through the band (a fill
 * over it, where it is mirrored on the upright display).
 */
static void upside_down(int n, int how, bool over)
{
    side_t up, down;
    CHECK(side_make(&up, n, how) && side_make(&down, n, how));
    for (int i = 0; i < W * H; ++i) up.frame->canvas.pixels[i] = down.frame->canvas.pixels[i] = (uint8_t)(roll(3) ? roll(3) : 1);
    dgx_ge_frame_upside_down(down.frame, true);
    if (over) {
        /* on the frame's part of the display (it begins at 2, 1), and where that is mirrored */
        const dgx_ge_rect_t box = dgx_ge_rect(PX(3) + 1, PX(2) + 1, PX(4), PX(1) + 1);
        dgx_ge_item_t       a = fill(box.x, box.y, box.w, box.h, 2, 4), b = fill(box.x, 2 * 1 + PX(H) - box.y - box.h, box.w, box.h, 2, 4);
        dgx_ge_frame_overlays_begin(up.frame), dgx_ge_frame_overlays_begin(down.frame);
        CHECK(dgx_ge_frame_overlay(up.frame, &a) && dgx_ge_frame_overlay(down.frame, &b));
        dgx_ge_frame_overlays_end(up.frame), dgx_ge_frame_overlays_end(down.frame);
    }
    dgx_ge_frame_present(up.frame), dgx_ge_frame_present(down.frame);
    int differ = 0;
    for (int y = 0; y < PX(H); ++y)
        for (int x = 0; x < PX(W); ++x) differ += dgx_get_pixel(up.display, 2 + x, 1 + y) != dgx_get_pixel(down.display, 2 + x, 1 + PX(H) - 1 - y);
    CHECK(differ == 0);
    if (differ) printf("upside down, x%g, smoothing %d%s: %d pixels not mirrored\n", n / 16.0, how, over ? ", under an overlay" : "", differ);
    side_free(&up), side_free(&down);
}

int main(void)
{
    /* the world behind: points of three colors, runs of one color now and then, for the smoothing to find steps in */
    dice = 777;
    for (int i = 0; i < (int)sizeof noise_px; ++i) {
        const int a = roll(4) ? 1 + roll(3) : 1, b = roll(2) ? a : 1 + roll(3);
        noise_px[i] = (uint8_t)(a << 4 | b);
    }
    static const struct {
        int         kinds;
        const char *name;
    } plans[] = {
        {CHANGE, "changes"},
        {CHANGE | SCROLL, "changes and scrolls"},
        {SCROLL | OVERLAY, "scrolls under overlays"},
        {CHANGE | SCROLL | EARLY, "changes after the window moved"},
        {CHANGE | SCROLL | OVERLAY | EARLY | UPSIDE, "all of it, turned over now and then"},
        {CHANGE | TREE, "changes under a tree of dgx-ui"},
        {CHANGE | SCROLL | OVERLAY | TREE, "a tree of dgx-ui over scrolls and overlays"},
        {CHANGE | SCROLL | OVERLAY | EARLY | UPSIDE | TREE, "all of it with a tree, turned over now and then"},
    };
    for (int p = 0; p < (int)(sizeof plans / sizeof plans[0]); ++p)
        for (int k16 = 0; k16 < SCALES; ++k16)
            for (int how = DGX_GE_SMOOTH_NONE; how <= (scales[k16] == 16 ? DGX_GE_SMOOTH_NONE : DGX_GE_SMOOTH_SFX); ++how) {
                int      wrong_series = 0;
                uint32_t sent = 0, sent_whole = 0;
                for (int k = 0; k < SERIES; ++k) wrong_series += series(scales[k16], how, plans[p].kinds, 1000u * (uint32_t)p + (uint32_t)k, &sent, &sent_whole) != 0;
                CHECK(wrong_series == 0);
                if (wrong_series) printf("%s, x%g, smoothing %d: %d of %d series differ from a full redraw\n", plans[p].name, scales[k16] / 16.0, how, wrong_series, SERIES);
                /* the marks send less than all of it, smoothed too */
                CHECK(sent < sent_whole);
            }
    dice = 4242;
    for (int k16 = 0; k16 < SCALES; ++k16)
        for (int how = DGX_GE_SMOOTH_NONE; how <= DGX_GE_SMOOTH_SFX; ++how) upside_down(scales[k16], how, false), upside_down(scales[k16], how, true);
    CHECK_DONE();
}
