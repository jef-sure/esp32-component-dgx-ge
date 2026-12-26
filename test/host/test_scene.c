/* The scene: layers and their order, the window, clips, and drawing only what has changed. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__has_include)
#if __has_include("dgx_overlay.h")
#include "dgx_overlay.h"
#endif
#endif
#include "check.h"
#include "dgx_ge_scene.h"
#include "dgx_draw.h"
#include "dgx_lut.h"
#include "dgx_vscreen.h"

#define W 32
#define H 16

/* an open space for the test: everything right of x 12 is hidden; it tells what it was asked */
static dgx_ge_rect_t asked_body;
static int           asked_x, asked_y, asked;
static bool          asked_inside;
static dgx_ge_rect_t left_of_12(const void *space, dgx_ge_rect_t body, int feet_x, int feet_y, bool inside)
{
    (void)space;
    asked_body = body, asked_x = feet_x, asked_y = feet_y, asked_inside = inside, ++asked;
    return dgx_ge_rect(-100, -100, 112, 400);
}

/* what hides an actor, for the test, and what it was asked for; as many as there is room for, and how many there are */
static dgx_ge_cut_t cuts_of[5];
static int          cuts_given;
static unsigned     cuts_asked;
static dgx_ge_rect_t cuts_over;
static int          cuts_feet_x, cuts_feet_y;
static bool         cuts_here; /* they hide who is behind nothing too, as those of the cell one stands in */
static int          some_cuts(const void *space, dgx_ge_rect_t body, int feet_x, int feet_y, unsigned what, dgx_ge_cut_t *cuts, int max)
{
    (void)space;
    cuts_asked = what, cuts_over = body, cuts_feet_x = feet_x, cuts_feet_y = feet_y;
    if (!what && !cuts_here) return 0;
    for (int i = 0; i < cuts_given && i < max; ++i) cuts[i] = cuts_of[i % 5];
    return cuts_given;
}

/* a wall from x 10 on, there for a body that reaches it */
static int wall_at_10(const void *space, dgx_ge_rect_t body, int feet_x, int feet_y, unsigned what, dgx_ge_cut_t *cuts, int max)
{
    (void)space, (void)feet_x, (void)feet_y;
    if (!what || body.x + body.w <= 10 || max < 1) return 0;
    cuts[0] = (dgx_ge_cut_t){.box = dgx_ge_rect(10, 0, 40, 40)};
    return 1;
}

/* A point in a cut, said by itself: in its box, and not past the slanted side, which goes run points across in rise rows. */
static bool hidden_by(const dgx_ge_cut_t *c, int x, int y)
{
    if (x < c->box.x || y < c->box.y || x >= c->box.x + c->box.w || y >= c->box.y + c->box.h) return false;
    if (c->image) {
        const int at = x - c->box.x, bits = c->image->format, row = (c->image->width * bits + 7) / 8;
        const int byte = c->image->data[(y - c->box.y) * row + at * bits / 8];
        return bits == 8 ? byte != 0 : bits == 4 ? (at % 2 ? byte & 15 : byte >> 4) != 0 : (byte >> (7 - at % 8) & 1) != 0;
    }
    if (!c->rise || !c->run) return true;
    const int row = c->rise > 0 ? c->box.y + c->box.h - 1 - y : y - c->box.y;
    const int in  = c->run > 0 ? x - c->box.x : c->box.x + c->box.w - 1 - x;
    return in >= row * abs(c->run) / abs(c->rise);
}

static uint8_t at(dgx_ge_frame_t *f, int x, int y)
{
    return f->canvas.pixels[y * W + x];
}

static uint32_t item_dice;
static int item_roll(int n)
{
    item_dice = item_dice * 1103515245u + 12345u;
    return (int)((item_dice >> 16) % (uint32_t)n);
}

int main(void)
{
    dgx_screen_t   *display = dgx_vscreen_init(W, H, 16, DgxScreenRGB);
    dgx_ge_frame_t *frame   = dgx_ge_frame_create(display, 0, 0, W, H);
    CHECK(display && frame);
    dgx_ge_scene_t *scene = dgx_ge_scene_create(frame, 3, 8, 8);
    CHECK(scene);

    /* a square of 4x4 with its origin at the bottom-left, a 1-bit one of 2x2 */
    static const uint8_t sq_px[] = {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11};
    static const uint8_t dot_px[] = {0xC0, 0xC0};
    dgx_image_t sq  = {.width = 4, .height = 4, .origin_x = 0, .origin_y = 3, .format = DGX_IMAGE_4BPP, .data = sq_px};
    dgx_image_t dot = {.width = 2, .height = 2, .origin_x = 0, .origin_y = 1, .format = DGX_IMAGE_1BPP, .data = dot_px};
    static const uint8_t red[15] = {5}, blue[15] = {6};

    /* the set: a red square in layer 0 at (2, 5); a blue one in layer 2 at (4, 5), before anything of layer 1 */
    CHECK(dgx_ge_scene_add(scene, &(dgx_ge_item_t){.image = &sq, .map = red, .x = 2, .y = 5, .layer = 0}) == 0);
    CHECK(dgx_ge_scene_add(scene, &(dgx_ge_item_t){.image = &sq, .map = blue, .x = 4, .y = 5, .layer = 2}) == 1);
    dgx_ge_scene_reset(scene, 1);
    CHECK(scene->set_count == 0);
    dgx_ge_scene_add(scene, &(dgx_ge_item_t){.image = &sq, .map = red, .x = 2, .y = 5, .layer = 0});
    int front = dgx_ge_scene_add(scene, &(dgx_ge_item_t){.image = &sq, .map = blue, .x = 4, .y = 5, .layer = 2});

    /* an actor in layer 1, between them: a dot of 7 at (5, 4) */
    dgx_ge_scene_actors_begin(scene);
    CHECK(dgx_ge_scene_actor(scene, &(dgx_ge_item_t){.image = &dot, .x = 5, .y = 4, .layer = 1, .color = 7}));
    dgx_ge_scene_render(scene);
    CHECK(at(frame, 0, 0) == 1);                     /* the paper */
    CHECK(at(frame, 2, 2) == 5 && at(frame, 3, 5) == 5); /* red, behind */
    CHECK(at(frame, 5, 3) == 6 && at(frame, 6, 4) == 6); /* blue in front of the dot */
    CHECK(at(frame, 7, 5) == 6 && at(frame, 8, 5) == 1);
    CHECK(frame->dirty_count == 0 && frame->pixels_sent == W * H);

    /* the dot moves out from behind the blue square: only where it was and is is drawn */
    uint32_t sent = frame->pixels_sent;
    dgx_ge_scene_actors_begin(scene);
    dgx_ge_scene_actor(scene, &(dgx_ge_item_t){.image = &dot, .x = 20, .y = 10, .layer = 1, .color = 7});
    dgx_ge_scene_render(scene);
    CHECK(at(frame, 20, 9) == 7 && at(frame, 21, 10) == 7);
    CHECK(at(frame, 5, 3) == 6); /* the blue square is whole where the dot was */
    CHECK(frame->pixels_sent - sent <= 2 * 4 + 100); /* two dots, merged at most */

    /* nothing changed: nothing is sent */
    sent = frame->pixels_sent;
    dgx_ge_scene_actors_begin(scene);
    dgx_ge_scene_actor(scene, &(dgx_ge_item_t){.image = &dot, .x = 20, .y = 10, .layer = 1, .color = 7});
    dgx_ge_scene_render(scene);
    CHECK(frame->pixels_sent == sent);

    /* a clip of its own: the dot cut to its right column */
    dgx_ge_scene_actors_begin(scene);
    dgx_ge_scene_actor(scene, &(dgx_ge_item_t){.image = &dot, .x = 20, .y = 10, .layer = 1, .color = 7, .clip = {21, 0, 5, 16}});
    dgx_ge_scene_render(scene);
    CHECK(at(frame, 20, 9) == 1 && at(frame, 21, 9) == 7);

    /* a piece of the set changed: the front square gone */
    dgx_ge_scene_change(scene, front, &(dgx_ge_item_t){.image = NULL, .layer = 2});
    dgx_ge_scene_actors_begin(scene);
    dgx_ge_scene_render(scene);
    CHECK(at(frame, 6, 4) == 1 && at(frame, 3, 4) == 5 && at(frame, 21, 9) == 1);

    /* by key: in a layer ordered so, a larger key is nearer */
    dgx_ge_scene_layer(scene, 1, 256, DGX_GE_ORDER_KEY);
    dgx_ge_scene_actors_begin(scene);
    dgx_ge_scene_actor(scene, &(dgx_ge_item_t){.image = &dot, .x = 10, .y = 10, .layer = 1, .color = 8, .key = 5});
    dgx_ge_scene_actor(scene, &(dgx_ge_item_t){.image = &dot, .x = 10, .y = 10, .layer = 1, .color = 9, .key = -5});
    dgx_ge_scene_render(scene);
    CHECK(at(frame, 10, 10) == 8);

    /* the window: a layer of factor 256 moves with it, one of 0 stays */
    dgx_ge_scene_layer(scene, 0, 0, DGX_GE_ORDER_ADDED);
    dgx_ge_scene_window(scene, 4, 0);
    dgx_ge_scene_actors_begin(scene);
    dgx_ge_scene_actor(scene, &(dgx_ge_item_t){.image = &dot, .x = 10, .y = 10, .layer = 1, .color = 8});
    dgx_ge_scene_render(scene);
    CHECK(at(frame, 2, 5) == 5);              /* the red square stays */
    CHECK(at(frame, 6, 10) == 8 && at(frame, 10, 10) == 1); /* the dot moved 4 left */

    /* a fill and a card: a strip of 3 over everything, the dot on a card of 4 */
    dgx_ge_scene_window(scene, 0, 0);
    dgx_ge_scene_layer(scene, 0, 256, DGX_GE_ORDER_ADDED);
    dgx_ge_scene_actors_begin(scene);
    dgx_ge_scene_actor(scene, &(dgx_ge_item_t){.flags = DGX_GE_ITEM_FILL, .clip = {0, 14, W, 2}, .layer = 2, .color = 3});
    static const uint8_t ring_px[] = {0x11, 0x10, 0x10, 0x10, 0x11, 0x10}; /* 3x3, the middle empty */
    static const uint8_t ink7[15]  = {7};
    dgx_image_t       ring      = {.width = 3, .height = 3, .origin_x = 0, .origin_y = 2, .format = DGX_IMAGE_4BPP, .data = ring_px};
    dgx_ge_scene_actor(scene, &(dgx_ge_item_t){.image = &ring, .map = ink7, .x = 2, .y = 5, .layer = 1, .color = 0, .flags = DGX_GE_ITEM_CARD});
    dgx_ge_scene_render(scene);
    CHECK(at(frame, 0, 14) == 3 && at(frame, 31, 15) == 3 && at(frame, 0, 13) == 1);
    CHECK(at(frame, 2, 3) == 7 && at(frame, 3, 4) == 0 && at(frame, 4, 5) == 7); /* the hole of the ring shows the card, not the red square */

    /* the set given anew quietly: only the place marked is drawn and sent */
    dgx_ge_scene_actors_begin(scene);
    dgx_ge_scene_render(scene);
    uint32_t quiet_sent = frame->pixels_sent;
    dgx_ge_scene_set_begin(scene);
    dgx_ge_scene_add(scene, &(dgx_ge_item_t){.image = &sq, .map = blue, .x = 20, .y = 5, .layer = 0});
    dgx_ge_scene_add(scene, &(dgx_ge_item_t){.image = &sq, .map = red, .x = 26, .y = 5, .layer = 0});
    dgx_ge_scene_set_end(scene);
    dgx_ge_scene_invalidate(scene, 0, dgx_ge_rect(20, 2, 4, 4));
    dgx_ge_scene_actors_begin(scene);
    dgx_ge_scene_render(scene);
    CHECK(frame->pixels_sent - quiet_sent == 16);
    CHECK(at(frame, 20, 2) == 6 && at(frame, 26, 2) != 5); /* the unmarked square waits for its place to be drawn */

    /* a carried picture stands from the carrier as it is drawn, turns round with it, shares its layer, key and clip */
    const dgx_ge_item_t carrier = {.image = &sq, .map = red, .x = 10, .y = 20, .key = 3, .clip = dgx_ge_rect(0, 0, 15, 30), .layer = 2,
                                   .flags = DGX_GE_ITEM_CARD | DGX_GE_BLIT_SILHOUETTE, .color = 4};
    dgx_ge_item_t       held    = dgx_ge_item_child(&carrier, &ring, ink7, 5, -2);
    CHECK(held.x == 15 && held.y == 18 && held.key == 3 && held.layer == 2 && dgx_ge_rect_equal(held.clip, carrier.clip));
    CHECK(held.flags == DGX_GE_BLIT_SILHOUETTE && held.color == 4 && held.image == &ring && held.map == ink7);
    dgx_ge_item_t turned = carrier;
    turned.flags |= DGX_GE_BLIT_FLIP_X;
    held = dgx_ge_item_child(&turned, &ring, ink7, 5, -2);
    CHECK(held.x == 5 && held.y == 18 && (held.flags & DGX_GE_BLIT_FLIP_X));

    /* children next to their carrier by z, never between it and another actor */
    dgx_ge_scene_actors_begin(scene);
    const dgx_ge_item_t first = {.image = &dot, .x = 40, .y = 40, .layer = 1, .color = 1};
    const dgx_ge_item_t body  = {.image = &dot, .x = 50, .y = 40, .layer = 1, .color = 2};
    CHECK(!dgx_ge_scene_actor_child(scene, &body, 1)); /* no carrier yet */
    CHECK(dgx_ge_scene_actor(scene, &first));
    CHECK(dgx_ge_scene_actor(scene, &body));
    dgx_ge_item_t ahead = dgx_ge_item_child(&body, &dot, NULL, 1, 0), behind = dgx_ge_item_child(&body, &dot, NULL, -1, 0), nearer = ahead;
    ahead.color = 3, behind.color = 4, nearer.color = 5;
    CHECK(dgx_ge_scene_actor_child(scene, &ahead, 1) && dgx_ge_scene_actor_child(scene, &behind, -1) && dgx_ge_scene_actor_child(scene, &nearer, 2));
    CHECK(dgx_ge_scene_actor(scene, &(dgx_ge_item_t){.image = &dot, .x = 60, .y = 40, .layer = 1, .color = 6}));
    CHECK(scene->actor_count == 6);
    CHECK(scene->actors[0].color == 1 && scene->actors[1].color == 4 && scene->actors[2].color == 2 && scene->actors[3].color == 3 &&
          scene->actors[4].color == 5 && scene->actors[5].color == 6);

    /* the display and the scene: the frame at 10, 20, the window at 6, 0, a far layer at half the window */
    frame->display_x = 10, frame->display_y = 20;
    dgx_ge_scene_window(scene, 6, 0);
    dgx_ge_scene_layer(scene, 2, 128, DGX_GE_ORDER_ADDED);
    int px, py, dx, dy;
    CHECK(dgx_ge_scene_point_at(scene, 1, 13, 24, &px, &py) && px == 9 && py == 4);
    CHECK(dgx_ge_scene_point_at(scene, 2, 13, 24, &px, &py) && px == 6 && py == 4); /* the far layer has moved by 3 */
    dgx_ge_scene_pixel_at(scene, 1, 9, 4, &dx, &dy);
    CHECK(dx == 13 && dy == 24);
    CHECK(!dgx_ge_scene_point_at(scene, 1, 9, 24, &px, &py) && px == 5);   /* left of the frame */
    CHECK(!dgx_ge_scene_point_at(scene, 1, 10 + W, 24, &px, &py));          /* right of it */
    CHECK(dgx_ge_frame_scale(frame, 3));                                     /* x3: three pixels a point */
    CHECK(dgx_ge_scene_point_at(scene, 1, 17, 28, &px, &py) && px == 8 && py == 2);
    CHECK(dgx_ge_scene_point_at(scene, 1, 10 + 3 * W - 1, 20, &px, &py) && px == 6 + W - 1);
    CHECK(!dgx_ge_scene_point_at(scene, 1, 9, 20, &px, &py) && px == 5);    /* a pixel left of the frame is the point before */
    dgx_ge_scene_pixel_at(scene, 1, 8, 2, &dx, &dy);
    CHECK(dx == 16 && dy == 26);
    CHECK(dgx_ge_frame_scale(frame, 1) && !frame->scaled);

    /*
     * The window moved a little with every layer at 256: the frame scrolls — its pixels move, the display moves its
     * picture (the virtual screen is read back), only the strip that came in is marked and drawn; an actor that did
     * not move with the window is drawn anew where it was and is
     */
    {
        dgx_ge_scene_t *roll = dgx_ge_scene_create(frame, 2, 4, 4);
        CHECK(roll);
        frame->display_x = frame->display_y = 0;
        dgx_ge_frame_set_palette(frame, 2, 4, (const uint8_t[][3]){{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 0}}); /* colors seen on the display */
        CHECK(dgx_ge_scene_add(roll, &(dgx_ge_item_t){.image = &dot, .x = 10, .y = 4, .layer = 1, .color = 2}) >= 0);
        CHECK(dgx_ge_scene_add(roll, &(dgx_ge_item_t){.image = &dot, .x = 2, .y = 8, .layer = 0, .color = 3}) >= 0);
        dgx_ge_scene_actors_begin(roll);
        CHECK(dgx_ge_scene_actor(roll, &(dgx_ge_item_t){.image = &dot, .x = 20, .y = 12, .layer = 1, .color = 4}));
        dgx_ge_scene_render(roll);
        CHECK(at(frame, 10, 4) == 2 && at(frame, 2, 8) == 3 && at(frame, 20, 12) == 4 && dgx_get_pixel(display, 10, 4) == frame->lut[2]);
        dgx_ge_scene_window(roll, 3, 0); /* the window 3 to the right: the picture 3 to the left, a strip of 3 comes in at the right */
        frame->pixels_sent = 0;
        dgx_ge_scene_actors_begin(roll);
        CHECK(dgx_ge_scene_actor(roll, &(dgx_ge_item_t){.image = &dot, .x = 20, .y = 12, .layer = 1, .color = 4})); /* the same place of the scene: it moves with the window */
        dgx_ge_scene_draw(roll);
        CHECK(frame->dirty_count == 1 && frame->dirty[0].x == W - 3 && frame->dirty[0].w == 3 && frame->dirty[0].h == H);
        CHECK(at(frame, 7, 4) == 2 && at(frame, 10, 4) != 2 && at(frame, 17, 12) == 4);           /* the pixels moved in the frame */
        CHECK(dgx_get_pixel(display, 7, 4) == frame->lut[2] && dgx_get_pixel(display, 10, 4) != frame->lut[2]); /* and on the display, before anything was sent */
        dgx_ge_frame_present(frame);
        CHECK(frame->pixels_sent == 3 * H);
        /* the far corner: the dot that came in with the strip is drawn there */
        CHECK(dgx_ge_scene_add(roll, &(dgx_ge_item_t){.image = &dot, .x = W + 1, .y = 2, .layer = 1, .color = 5}) >= 0);
        dgx_ge_scene_window(roll, 4, 1);
        dgx_ge_scene_actors_begin(roll);
        dgx_ge_scene_render(roll);
        CHECK(at(frame, W - 3, 1) == 5 && at(frame, 6, 3) == 2 && dgx_get_pixel(display, 6, 3) == frame->lut[2]);
        CHECK(at(frame, 17, 12) != 4 && at(frame, 16, 11) != 4); /* the actor gone: not given this time */
        /* a layer that moves otherwise: no scroll, all of it anew */
        dgx_ge_scene_layer(roll, 0, 128, DGX_GE_ORDER_ADDED);
        dgx_ge_scene_window(roll, 6, 1);
        dgx_ge_scene_actors_begin(roll);
        dgx_ge_scene_draw(roll);
        CHECK(frame->dirty_count == 1 && frame->dirty[0].w == W && frame->dirty[0].h == H);
        dgx_ge_frame_present(frame);
        dgx_ge_scene_destroy(&roll);
    }

    /*
     * The origin moved by 256: the set, the actors as shown and the window go
     * with it, a layer of half the factor by 128; nothing is drawn anew, and
     * drawing all anew gives the same picture.
     */
    frame->display_x = frame->display_y = 0;
    dgx_ge_scene_reset(scene, 0);
    dgx_ge_scene_window(scene, 300, 0);
    CHECK(dgx_ge_scene_add(scene, &(dgx_ge_item_t){.image = &dot, .x = 305, .y = 4, .layer = 1, .color = 2}) >= 0);
    CHECK(dgx_ge_scene_add(scene, &(dgx_ge_item_t){.image = &dot, .x = 153, .y = 6, .layer = 2, .color = 3}) >= 0); /* the far layer sees 150 */
    CHECK(dgx_ge_scene_add(scene, &(dgx_ge_item_t){.flags = DGX_GE_ITEM_FILL, .clip = dgx_ge_rect(301, 9, 3, 2), .layer = 1, .color = 5}) >= 0);
    dgx_ge_scene_actors_begin(scene);
    CHECK(dgx_ge_scene_actor(scene, &(dgx_ge_item_t){.image = &dot, .x = 310, .y = 8, .layer = 1, .color = 4}));
    dgx_ge_scene_draw(scene);
    static uint8_t before[W * H];
    for (int i = 0; i < W * H; ++i) before[i] = frame->canvas.pixels[i];
    CHECK(!dgx_ge_scene_shift(scene, 101, 0)); /* 101 * 128 / 256 is no whole point */
    CHECK(scene->window_x == 300 && scene->set[0].x == 305);                       /* and nothing moved */
    CHECK(dgx_ge_scene_shift(scene, 256, 0));
    CHECK(scene->window_x == 44 && scene->set[0].x == 305 - 256 && scene->set[1].x == 153 - 128 && scene->set[2].clip.x == 301 - 256);
    frame->dirty_count = 0;
    dgx_ge_scene_actors_begin(scene);
    CHECK(dgx_ge_scene_actor(scene, &(dgx_ge_item_t){.image = &dot, .x = 310 - 256, .y = 8, .layer = 1, .color = 4}));
    dgx_ge_scene_draw(scene);
    CHECK(frame->dirty_count == 0);
    dgx_ge_scene_invalidate(scene, 1, dgx_ge_rect(44, 0, W, H));
    dgx_ge_scene_draw(scene);
    bool same = true;
    for (int i = 0; i < W * H; ++i) same = same && before[i] == frame->canvas.pixels[i];
    CHECK(same && frame->dirty_count > 0);

    /*
     * Actors seen in the open space of their layer: the scene asks with the
     * body (the box of the picture, or the clip given) and the middle of its
     * bottom, and puts the answer as the clip; a child gets its carrier's.
     */
    dgx_ge_scene_window(scene, 0, 0);
    dgx_ge_scene_space(scene, 1, left_of_12, NULL);
    dgx_ge_scene_actors_begin(scene);
    asked = 0;
    CHECK(dgx_ge_scene_actor(scene, &(dgx_ge_item_t){.image = &dot, .x = 10, .y = 8, .layer = 1, .flags = DGX_GE_ITEM_OPEN_SPACE}));
    const dgx_ge_rect_t dot_box = dgx_ge_image_box(&dot, 10, 8, false);
    CHECK(asked == 1 && dgx_ge_rect_equal(asked_body, dot_box) && asked_x == dot_box.x + dot_box.w / 2 && asked_y == dot_box.y + dot_box.h - 1);
    CHECK(scene->actors[0].clip.x == -100 && scene->actors[0].clip.w == 112 && !(scene->actors[0].flags & DGX_GE_ITEM_OPEN_SPACE));
    dgx_ge_item_t carried = dgx_ge_item_child(&(dgx_ge_item_t){.image = &dot, .x = 10, .y = 8, .layer = 1, .flags = DGX_GE_ITEM_OPEN_SPACE}, &dot, NULL, 3, 0);
    CHECK(dgx_ge_scene_actor_child(scene, &carried, -1) && asked == 1); /* not asked again */
    CHECK(scene->actors[0].clip.w == 112 && scene->actor_z[0] == -1 && !(scene->actors[0].flags & DGX_GE_ITEM_OPEN_SPACE));
    CHECK(dgx_ge_scene_actor(scene, &(dgx_ge_item_t){.image = &dot, .x = 30, .y = 8, .layer = 1, .clip = dgx_ge_rect(28, 2, 4, 6), .flags = DGX_GE_ITEM_OPEN_SPACE}));
    CHECK(asked == 2 && asked_body.x == 28 && asked_body.w == 4 && asked_x == 30 && asked_y == 7);
    CHECK(dgx_ge_scene_actor(scene, &(dgx_ge_item_t){.image = &dot, .x = 30, .y = 8, .layer = 1, .clip = dgx_ge_rect(28, 2, 4, 6), .feet_dx = -3,
                                                     .flags = DGX_GE_ITEM_OPEN_SPACE}));
    CHECK(asked == 3 && asked_x == 27 && !asked_inside); /* its feet where it stands, not at the middle of its body */
    /* gone into an opening: the space is told; the flag is spent there, a child of it takes the clip as it is */
    const dgx_ge_item_t in = {.image = &dot, .x = 30, .y = 8, .layer = 1, .flags = DGX_GE_ITEM_OPEN_SPACE | DGX_GE_ITEM_INSIDE};
    CHECK(dgx_ge_scene_actor(scene, &in) && asked == 4 && asked_inside && !(scene->actors[3].flags & (DGX_GE_ITEM_OPEN_SPACE | DGX_GE_ITEM_INSIDE)));
    carried = dgx_ge_item_child(&in, &dot, NULL, 3, 0);
    CHECK((carried.flags & DGX_GE_ITEM_INSIDE) && dgx_ge_scene_actor_child(scene, &carried, 1) && asked == 4);
    CHECK(scene->actors[4].clip.w == 112 && !(scene->actors[4].flags & (DGX_GE_ITEM_OPEN_SPACE | DGX_GE_ITEM_INSIDE)));
    scene->actor_count = 3;
    CHECK(dgx_ge_scene_actor(scene, &(dgx_ge_item_t){.image = &dot, .x = 40, .y = 8, .layer = 2, .flags = DGX_GE_ITEM_OPEN_SPACE}));
    CHECK(asked == 4 && dgx_ge_rect_empty(scene->actors[3].clip)); /* a layer of no space: nothing hides it */
    dgx_ge_scene_space(scene, 1, NULL, NULL);

    /*
     * An actor behind something: what the layer says hides it (boxes, a side of one slanted) is cut out of its picture,
     * a child's too, whatever way they lie; every point is as a look at each cut says. The next frame draws only what
     * changed, and comes out as one drawn anew.
     */
    {
        static uint8_t full_px[6 * 9], comb_px[4 * 7], bars_px[5 * 6], spots_px[7 * 5];
        memset(full_px, 0xFF, sizeof full_px);
        const dgx_image_t big = {.width = 11, .height = 9, .origin_x = 3, .origin_y = 8, .format = DGX_IMAGE_1BPP, .data = full_px};
        const dgx_image_t broad = {.width = 31, .height = 9, .origin_x = 15, .origin_y = 8, .format = DGX_IMAGE_1BPP, .data = full_px};
        /* pictures that hide by their points: every other one of a row, bars alike in every row, spots of 0 and 1..3 */
        for (size_t i = 0; i < sizeof comb_px; ++i) comb_px[i] = i / 4 % 2 ? 0xAA : 0x55;
        for (size_t i = 0; i < sizeof bars_px; ++i) bars_px[i] = i % 5 == 1 ? 0x12 : i % 5 == 4 ? 0x30 : 0;
        for (size_t i = 0; i < sizeof spots_px; ++i) spots_px[i] = (uint8_t)item_roll(4);
        const dgx_image_t masks[3] = {{.width = 29, .height = 7, .format = DGX_IMAGE_1BPP, .data = comb_px},
                                      {.width = 9, .height = 6, .format = DGX_IMAGE_4BPP, .data = bars_px},
                                      {.width = 7, .height = 5, .format = DGX_IMAGE_8BPP, .data = spots_px}};
        dgx_ge_scene_reset(scene, 0);
        CHECK(!dgx_ge_scene_actor_behind(scene, 1)); /* no actor yet */
        CHECK(dgx_ge_scene_hides(scene, 1, some_cuts));
        for (int round = 0; round < 400; ++round) {
            const int      n = item_roll(5);
            dgx_ge_item_t  who = {.image = item_roll(4) ? &big : &broad, .x = (int16_t)(8 + item_roll(16)), .y = (int16_t)(8 + item_roll(8)), .layer = 1, .color = 3,
                                  .flags = item_roll(2) ? DGX_GE_BLIT_FLIP_X : 0, .turn = (uint8_t)item_roll(4)};
            cuts_given = n;
            for (int i = 0; i < n; ++i)
                cuts_of[i] = (dgx_ge_cut_t){dgx_ge_rect(item_roll(28), item_roll(14), 1 + item_roll(14), 1 + item_roll(8)), (int8_t)(item_roll(7) - 3),
                                            (int8_t)(item_roll(5) - 2), NULL};
            for (int i = 0; i < n; ++i) {
                if (item_roll(2)) continue;
                const dgx_image_t *by = &masks[item_roll(3)];
                cuts_of[i]            = (dgx_ge_cut_t){.box = dgx_ge_rect(item_roll(28) - 4, item_roll(14) - 2, by->width, by->height), .image = by};
            }
            if (round % 3 == 2) who.clip = dgx_ge_rect(item_roll(20), item_roll(10), 12, 6);
            dgx_ge_item_t child = dgx_ge_item_child(&who, &sq, blue, 5, -3);
            const bool    behind = round % 5 != 4, early = item_roll(2);
            dgx_ge_scene_actors_begin(scene);
            CHECK(dgx_ge_scene_actor(scene, &who));
            if (early) CHECK(dgx_ge_scene_actor_child(scene, &child, item_roll(2) ? 1 : -1));
            if (behind) CHECK(dgx_ge_scene_actor_behind(scene, 6) && cuts_asked == 6);
            if (!early) CHECK(dgx_ge_scene_actor_child(scene, &child, item_roll(2) ? 1 : -1));
            dgx_ge_scene_draw(scene);
            uint8_t after[W * H], whole[W * H];
            memcpy(after, frame->canvas.pixels, sizeof after);
            /* the same with nothing hidden, then the cuts taken out point by point */
            if (behind) cuts_given = 0, dgx_ge_scene_actor_behind(scene, 6);
            dgx_ge_scene_draw(scene);
            memcpy(whole, frame->canvas.pixels, sizeof whole);
            bool right = true;
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x) {
                    bool hidden = false;
                    for (int i = 0; behind && i < n; ++i) hidden = hidden || hidden_by(&cuts_of[i], x, y);
                    right = right && after[y * W + x] == (hidden ? 0 : whole[y * W + x]);
                }
            CHECK(right);
        }
        /* the same actor, only what hides it other: it is drawn again; nothing other, nothing drawn */
        const dgx_ge_item_t still = {.image = &big, .x = 12, .y = 12, .layer = 1, .color = 3};
        cuts_given = 1, cuts_of[0] = (dgx_ge_cut_t){dgx_ge_rect(12, 6, 6, 4), 1, 1, NULL};
        for (int k = 0; k < 3; ++k) {
            if (k == 2) cuts_of[0].run = 2;
            dgx_ge_scene_actors_begin(scene);
            dgx_ge_scene_actor(scene, &still);
            dgx_ge_scene_actor_behind(scene, 1);
            frame->dirty_count = 0;
            dgx_ge_scene_draw(scene);
            CHECK((frame->dirty_count != 0) == (k != 1));
        }
        /* as much hidden by another picture: drawn again */
        for (int k = 0; k < 3; ++k) {
            cuts_of[0] = (dgx_ge_cut_t){.box = dgx_ge_rect(12, 6, 6, 4), .image = k ? &masks[1] : &masks[2]};
            dgx_ge_scene_actors_begin(scene);
            dgx_ge_scene_actor(scene, &still);
            dgx_ge_scene_actor_behind(scene, 1);
            frame->dirty_count = 0;
            dgx_ge_scene_draw(scene);
            CHECK((frame->dirty_count != 0) == (k != 2));
        }
        /* the origin moved: the cuts go with it, nothing is drawn */
        frame->dirty_count = 0;
        CHECK(dgx_ge_scene_shift(scene, 256, 256));
        cuts_of[0].box = dgx_ge_rect(12 - 256, 6 - 256, 6, 4); /* the picture too */
        dgx_ge_scene_actors_begin(scene);
        dgx_ge_scene_actor(scene, &(dgx_ge_item_t){.image = &big, .x = 12 - 256, .y = 12 - 256, .layer = 1, .color = 3});
        dgx_ge_scene_actor_behind(scene, 1);
        dgx_ge_scene_draw(scene);
        CHECK(frame->dirty_count == 0);
        dgx_ge_scene_shift(scene, -256, -256);
        /* a child is hidden where it reaches out of its carrier, given before the word or after; a fill and a repeated picture by their whole place */
        for (int k = 0; k < 4; ++k) {
            dgx_ge_item_t who  = {.image = &sq, .map = blue, .x = 2, .y = 8, .layer = 1};
            dgx_ge_item_t hand = {.image = &sq, .map = blue, .x = 10, .y = 8, .layer = 1};
            if (k == 2) who = (dgx_ge_item_t){.flags = DGX_GE_ITEM_FILL, .color = 4, .clip = dgx_ge_rect(2, 5, 12, 4), .layer = 1};
            if (k == 3) who.flags = DGX_GE_ITEM_REPEAT, who.clip = dgx_ge_rect(2, 5, 12, 4);
            for (int shown = 0; shown < 2; ++shown) {
                dgx_ge_scene_actors_begin(scene);
                dgx_ge_scene_actor(scene, &who);
                if (k == 0) dgx_ge_scene_actor_child(scene, &hand, 1);
                if (shown) CHECK(dgx_ge_scene_hides(scene, 1, wall_at_10) && dgx_ge_scene_actor_behind(scene, 1));
                if (k == 1) dgx_ge_scene_actor_child(scene, &hand, 1);
                dgx_ge_scene_draw(scene);
                CHECK((frame->canvas.pixels[7 * W + 11] != 0) == !shown && frame->canvas.pixels[7 * W + 3] != 0);
            }
        }
        /* only what lies over the upper half of it: the word goes to what hides, with all of the body, also for a child given later */
        dgx_ge_scene_hides(scene, 1, some_cuts);
        cuts_given = 0;
        for (int k = 0; k < 2; ++k) {
            const dgx_ge_item_t hand = {.image = &sq, .map = blue, .x = 12, .y = 22, .layer = 1};
            dgx_ge_scene_actors_begin(scene);
            dgx_ge_scene_actor(scene, &still);
            CHECK(dgx_ge_scene_actor_behind(scene, 6) && dgx_ge_rect_equal(cuts_over, dgx_ge_rect(9, 4, 11, 9)));
            CHECK(dgx_ge_scene_actor_behind(scene, 6 | DGX_GE_BEHIND_UPPER) && cuts_asked == (6 | DGX_GE_BEHIND_UPPER) && dgx_ge_rect_equal(cuts_over, dgx_ge_rect(9, 4, 11, 9)));
            const dgx_ge_rect_t all = dgx_ge_rect_union(dgx_ge_rect(9, 4, 11, 9), dgx_ge_image_box(&sq, 12, 22, 0));
            CHECK(dgx_ge_scene_actor_child(scene, &hand, k ? 1 : -1) && cuts_asked == (6 | DGX_GE_BEHIND_UPPER) && dgx_ge_rect_equal(cuts_over, all));
        }
        /*
         * Where it stands is told too, and an actor nothing was said of is hidden by what hides there, its child with
         * it: the feet at the middle of the bottom of its picture, or of its body in open space, feet_dx from there; a
         * child does not move them, and what the actor is behind comes and goes beside that.
         */
        cuts_given = 1, cuts_of[0] = (dgx_ge_cut_t){.box = dgx_ge_rect(0, 0, 12, H)}, cuts_here = true;
        for (int k = 0; k < 3; ++k) {
            dgx_ge_item_t      who  = {.image = &big, .x = 12, .y = 12, .layer = 1, .color = 3, .feet_dx = (int8_t)(2 * k)};
            const dgx_ge_item_t hand = {.image = &sq, .map = blue, .x = 10, .y = 8, .layer = 1};
            if (k == 2) who.flags = DGX_GE_ITEM_OPEN_SPACE, who.clip = dgx_ge_rect(0, 2, 24, 20);
            const int x = k == 2 ? 16 : 14 + 2 * k, y = k == 2 ? 21 : 12;
            dgx_ge_scene_actors_begin(scene);
            CHECK(dgx_ge_scene_actor(scene, &who) && cuts_asked == 0 && cuts_feet_x == x && cuts_feet_y == y);
            CHECK(dgx_ge_rect_equal(cuts_over, dgx_ge_rect(9, 4, 11, 9)));
            cuts_feet_x = cuts_feet_y = 0;
            CHECK(dgx_ge_scene_actor_child(scene, &hand, 1) && cuts_feet_x == x && cuts_feet_y == y);
            CHECK(dgx_ge_scene_actor_behind(scene, 1) && cuts_asked == 1 && cuts_feet_x == x && dgx_ge_scene_actor_behind(scene, 0) && cuts_asked == 0);
            dgx_ge_scene_draw(scene);
            CHECK(frame->canvas.pixels[7 * W + 11] == 0 && frame->canvas.pixels[7 * W + 13] != 0);
        }
        cuts_here = false;
        /* an actor the scene did not take (of a layer in pixels, one too many) is not the one given before it */
        dgx_ge_scene_hides(scene, 1, some_cuts);
        cuts_given = 1, cuts_of[0] = (dgx_ge_cut_t){.box = dgx_ge_rect(0, 0, W, H)};
        dgx_ge_scene_layer_pixels(scene, 2, true);
        dgx_ge_scene_actors_begin(scene);
        dgx_ge_scene_actor(scene, &still);
        dgx_ge_scene_actor(scene, &(dgx_ge_item_t){.image = &sq, .map = blue, .x = 4, .y = 5, .layer = 2});
        CHECK(!dgx_ge_scene_actor_behind(scene, 1));
        dgx_ge_scene_layer_pixels(scene, 2, false);
        while (dgx_ge_scene_actor(scene, &still)) {}
        CHECK(!dgx_ge_scene_actor_behind(scene, 1));
        dgx_ge_scene_draw(scene);
        CHECK(frame->canvas.pixels[12 * W + 12] == 3);
        /* more than there is room for: the first are cut, and it says so */
        cuts_given = 99;
        dgx_ge_scene_actors_begin(scene);
        dgx_ge_scene_actor(scene, &still);
        CHECK(!dgx_ge_scene_actor_behind(scene, 1));
        dgx_ge_scene_draw(scene);
        dgx_ge_scene_hides(scene, 1, NULL);
    }

    /*
     * Repeated: a picture of a point and a gap laid over its clip from its
     * origin, a step its width; begun before the clip, its steps still from
     * the origin (the clip only cuts); drawn anew where it lies.
     */
    static const uint8_t dash_px[] = {0x80};
    dgx_image_t          dash = {.width = 2, .height = 1, .origin_x = 0, .origin_y = 0, .format = DGX_IMAGE_1BPP, .data = dash_px};
    dgx_ge_scene_reset(scene, 0);
    dgx_ge_scene_window(scene, 0, 0);
    CHECK(dgx_ge_scene_add(scene, &(dgx_ge_item_t){.image = &dash, .x = 3, .y = 2, .clip = dgx_ge_rect(3, 2, 7, 3), .layer = 1, .flags = DGX_GE_ITEM_REPEAT,
                                                   .color = 7}) >= 0);
    CHECK(dgx_ge_scene_add(scene, &(dgx_ge_item_t){.image = &dash, .x = 1, .y = 8, .clip = dgx_ge_rect(4, 8, 7, 1), .layer = 1, .flags = DGX_GE_ITEM_REPEAT,
                                                   .color = 7}) >= 0);
    dgx_ge_scene_actors_begin(scene);
    dgx_ge_scene_draw(scene);
    bool laid = true;
    for (int y = 0; y < 10; ++y)
        for (int x = 0; x < 14; ++x) {
            const bool first = y >= 2 && y < 5 && x >= 3 && x < 10 && (x - 3) % 2 == 0, second = y == 8 && x >= 4 && x < 11 && (x - 1) % 2 == 0;
            laid = laid && (at(frame, x, y) == 7) == (first || second);
        }
    CHECK(laid);
    frame->dirty_count = 0;
    dgx_ge_scene_change(scene, 0, &(dgx_ge_item_t){.image = &dash, .x = 3, .y = 2, .clip = dgx_ge_rect(3, 2, 7, 3), .layer = 1, .flags = DGX_GE_ITEM_REPEAT,
                                                   .color = 6});
    CHECK(frame->dirty_count == 1 && frame->dirty[0].x == 3 && frame->dirty[0].w == 7 && frame->dirty[0].h == 3); /* its clip, not its picture */

    /* colors of sets in the frame */
    uint8_t map[3];
    CHECK(dgx_ge_frame_add_colors(frame, (const uint8_t[][3]){{10, 20, 30}, {1, 2, 3}, {10, 20, 30}}, 3, map));
    CHECK(map[0] == 1 && map[1] == 2 && map[2] == 1 && frame->colors_used == 2);
    CHECK(dgx_ge_frame_add_colors(frame, (const uint8_t[][3]){{1, 2, 3}, {7, 7, 7}}, 2, map) && map[0] == 2 && map[1] == 3);
    dgx_ge_frame_forget_colors(frame);
    CHECK(dgx_ge_frame_add_colors(frame, (const uint8_t[][3]){{7, 7, 7}}, 1, map) && map[0] == 1);
    /* no room: no index taken, every color the nearest the frame has (one that is there: its own) */
    {
        uint8_t many[254][3], many_map[254];
        for (int i = 0; i < 254; ++i) many[i][0] = (uint8_t)i, many[i][1] = 0, many[i][2] = 100;
        CHECK(dgx_ge_frame_add_colors(frame, many, 254, many_map) && frame->colors_used == 255 && many_map[200] == 202);
        CHECK(!dgx_ge_frame_add_colors(frame, (const uint8_t[][3]){{7, 7, 9}, {200, 1, 99}, {7, 7, 7}}, 3, map) && frame->colors_used == 255);
        CHECK(map[0] == 1 && map[1] == 202 && map[2] == 1);
        dgx_ge_frame_forget_colors(frame);
        CHECK(dgx_ge_frame_add_colors(frame, (const uint8_t[][3]){{7, 7, 7}}, 1, map) && map[0] == 1);
    }
    /* a tint: the palette on the display mixed with a color, the colors given later too; none: as they are */
    /* a frame shown x3: a point a square of 3x3 pixels of the display at the frame's place, as many pixels sent; upside down the rows mirrored */
    {
        dgx_screen_t   *big   = dgx_vscreen_init(3 * W + 2, 3 * H + 4, 16, DgxScreenRGB);
        dgx_ge_frame_t *large = dgx_ge_frame_create(big, 2, 4, W, H);
        CHECK(big && large && dgx_ge_frame_scale(large, 3) && large->scaled && large->scaled->width == 3 * W);
        dgx_ge_frame_set_palette(large, 0, 2, (const uint8_t[][3]){{0, 0, 0}, {255, 255, 255}});
        large->canvas.pixels[5 * W + 7] = 1;
        dgx_ge_frame_present(large);
        CHECK(large->pixels_sent == 9 * W * H);
        CHECK(dgx_get_pixel(big, 2 + 7 * 3, 4 + 5 * 3) == large->lut[1] && dgx_get_pixel(big, 2 + 7 * 3 + 2, 4 + 5 * 3 + 2) == large->lut[1]);
        CHECK(dgx_get_pixel(big, 2 + 7 * 3 - 1, 4 + 5 * 3) == large->lut[0] && dgx_get_pixel(big, 2 + 7 * 3 + 3, 4 + 5 * 3) == large->lut[0]);
        CHECK(dgx_get_pixel(big, 2 + 7 * 3, 4 + 5 * 3 - 1) == large->lut[0] && dgx_get_pixel(big, 2 + 7 * 3, 4 + 5 * 3 + 3) == large->lut[0]);
        dgx_ge_frame_upside_down(large, true);
        dgx_ge_frame_present(large);
        CHECK(dgx_get_pixel(big, 2 + 7 * 3, 4 + (H - 1 - 5) * 3) == large->lut[1] && dgx_get_pixel(big, 2 + 7 * 3, 4 + 5 * 3) == large->lut[0]);
        dgx_ge_frame_upside_down(large, false);
        dgx_ge_frame_present(large);
        /*
         * A layer in pixels of the display: its actors overlays of the frame, drawn at the display's resolution over
         * the scaled frame (a dot of 2x1 at display 5, 7: those two pixels alone), the frame under them marked when
         * they come, move or go; the scaled point shows again where the overlay left
         */
        dgx_ge_scene_t *over = dgx_ge_scene_create(large, 2, 4, 4);
        dgx_ge_scene_layer_pixels(over, 1, true);
        dgx_ge_frame_set_palette(large, 2, 1, (const uint8_t[][3]){{255, 0, 0}});
        CHECK(dgx_ge_scene_add(over, &(dgx_ge_item_t){.flags = DGX_GE_ITEM_FILL, .clip = dgx_ge_rect(7, 5, 1, 1), .layer = 0, .color = 1}) >= 0); /* the white point, of the scene now */
        dgx_ge_scene_actors_begin(over);
        CHECK(dgx_ge_scene_actor(over, &(dgx_ge_item_t){.image = &dot, .x = 5, .y = 7, .layer = 1, .color = 2}));
        CHECK(over->actor_count == 0 && large->overlay_count == 1);
        dgx_ge_scene_render(over);
        CHECK(dgx_get_pixel(big, 5, 7) == large->lut[2] && dgx_get_pixel(big, 6, 7) == large->lut[2]);
        CHECK(dgx_get_pixel(big, 7, 7) != large->lut[2] && dgx_get_pixel(big, 5, 8) != large->lut[2] && dgx_get_pixel(big, 4, 7) != large->lut[2]);
        CHECK(dgx_get_pixel(big, 2 + 7 * 3, 4 + 5 * 3) == large->lut[1]); /* the scaled frame around it as before */
        large->pixels_sent = 0;
        dgx_ge_scene_actors_begin(over);
        CHECK(dgx_ge_scene_actor(over, &(dgx_ge_item_t){.image = &dot, .x = 2 + 7 * 3, .y = 4 + 5 * 3, .layer = 1, .color = 2}));
        dgx_ge_scene_render(over);
        CHECK(dgx_get_pixel(big, 5, 7) != large->lut[2]);                                                       /* gone from there */
        CHECK(dgx_get_pixel(big, 2 + 7 * 3, 4 + 5 * 3) == large->lut[2] && dgx_get_pixel(big, 2 + 7 * 3 + 2, 4 + 5 * 3) == large->lut[1]); /* over the white point */
        CHECK(large->pixels_sent <= 48 * 9); /* only the points under the two places went again (the dot is 2x2: two rows of points; merged into one rectangle at most) */
        dgx_ge_scene_actors_begin(over);
        dgx_ge_scene_render(over);
        CHECK(dgx_get_pixel(big, 2 + 7 * 3, 4 + 5 * 3) == large->lut[1]); /* no overlay: the frame as it is */
        /* an overlay whose picture changes in place (a text laid anew, narrower): the box it covered is marked, not the box its picture has now */
        static const uint8_t bar_px[] = {0xF0};
        dgx_image_t          bar      = {.width = 4, .height = 1, .origin_x = 0, .origin_y = 0, .format = DGX_IMAGE_1BPP, .data = bar_px};
        dgx_ge_scene_actors_begin(over);
        CHECK(dgx_ge_scene_actor(over, &(dgx_ge_item_t){.image = &bar, .x = 5, .y = 7, .layer = 1, .color = 2}));
        dgx_ge_scene_render(over);
        CHECK(dgx_get_pixel(big, 8, 7) == large->lut[2]);
        bar.width = 2;
        dgx_ge_scene_actors_begin(over);
        CHECK(dgx_ge_scene_actor(over, &(dgx_ge_item_t){.image = &bar, .x = 5, .y = 7, .layer = 1, .color = 2}));
        dgx_ge_scene_render(over);
        CHECK(dgx_get_pixel(big, 6, 7) == large->lut[2] && dgx_get_pixel(big, 8, 7) != large->lut[2]); /* the right half gone from the display */
        dgx_ge_scene_actors_begin(over);
        dgx_ge_scene_render(over);
        dgx_ge_scene_destroy(&over);
        dgx_ge_frame_destroy(&large);
        /*
         * Smoothing (Scale2x): two white points at (3,3) and (4,4), a step of a slanted line, at x2 get their inner
         * corners filled (the pixel right of the first point's bottom-right and the one left of the second's top-left
         * are white) and nothing else near; off, the same points are plain blocks
         */
        dgx_screen_t   *two = dgx_vscreen_init(2 * W, 2 * H, 16, DgxScreenRGB);
        dgx_ge_frame_t *half = dgx_ge_frame_create(two, 0, 0, W, H);
        CHECK(two && half && dgx_ge_frame_scale(half, 2));
        dgx_ge_frame_set_palette(half, 0, 2, (const uint8_t[][3]){{0, 0, 0}, {255, 255, 255}});
        half->canvas.pixels[3 * W + 3] = 1, half->canvas.pixels[4 * W + 4] = 1;
        dgx_ge_frame_present(half);
        CHECK(dgx_get_pixel(two, 7, 7) == half->lut[1] && dgx_get_pixel(two, 8, 8) == half->lut[1]);
        CHECK(dgx_get_pixel(two, 8, 7) == half->lut[0] && dgx_get_pixel(two, 7, 8) == half->lut[0]); /* blocks: the corners between them empty */
        CHECK(dgx_ge_frame_smooth(half, true) && half->smooth);
        dgx_ge_frame_present(half);
        CHECK(dgx_get_pixel(two, 7, 7) == half->lut[1] && dgx_get_pixel(two, 8, 8) == half->lut[1]);
        CHECK(dgx_get_pixel(two, 8, 7) == half->lut[1] && dgx_get_pixel(two, 7, 8) == half->lut[1]); /* the step filled in */
        CHECK(dgx_get_pixel(two, 6, 7) == half->lut[1] && dgx_get_pixel(two, 9, 8) == half->lut[1]); /* the points themselves still there */
        CHECK(dgx_get_pixel(two, 5, 7) == half->lut[0] && dgx_get_pixel(two, 6, 8) == half->lut[0] && dgx_get_pixel(two, 9, 7) == half->lut[0]); /* and no more */
        /* at x4 the same, twice: the two points joined along the slant, the far corners empty */
        dgx_screen_t   *four = dgx_vscreen_init(4 * W, 4 * H, 16, DgxScreenRGB);
        dgx_ge_frame_t *quart = dgx_ge_frame_create(four, 0, 0, W, H);
        CHECK(four && quart && dgx_ge_frame_scale(quart, 4) && dgx_ge_frame_smooth(quart, true) && quart->smooth == DGX_GE_SMOOTH_ON);
        dgx_ge_frame_set_palette(quart, 0, 2, (const uint8_t[][3]){{0, 0, 0}, {255, 255, 255}});
        quart->canvas.pixels[3 * W + 3] = 1, quart->canvas.pixels[4 * W + 4] = 1;
        dgx_ge_frame_present(quart);
        CHECK(dgx_get_pixel(four, 15, 15) == quart->lut[1] && dgx_get_pixel(four, 16, 16) == quart->lut[1] && dgx_get_pixel(four, 16, 15) == quart->lut[1]);
        CHECK(dgx_get_pixel(four, 13, 12) == quart->lut[1] && dgx_get_pixel(four, 12, 13) == quart->lut[1] && dgx_get_pixel(four, 18, 19) == quart->lut[1]);
        CHECK(dgx_get_pixel(four, 12, 12) == quart->lut[0] && dgx_get_pixel(four, 19, 19) == quart->lut[0]); /* the outer corners rounded off by the second pass */
        CHECK(dgx_get_pixel(four, 19, 12) == quart->lut[0] && dgx_get_pixel(four, 12, 19) == quart->lut[0]); /* the far corners of the blocks: empty */
        CHECK(dgx_get_pixel(four, 11, 15) == quart->lut[0] && dgx_get_pixel(four, 20, 16) == quart->lut[0]);
        dgx_ge_frame_destroy(&half), dgx_ge_frame_destroy(&quart);
        dgx_screen_destroy(&two), dgx_screen_destroy(&four);
        CHECK(!dgx_ge_frame_smooth(frame, 3) && dgx_ge_frame_smooth(frame, DGX_GE_SMOOTH_NONE)); /* no such way */
        /*
         * A part under an overlay goes through the band, one without straight to the display: at 2, 3 and 4, as
         * blocks, smoothed and SFX, the display the same outside the overlay either way. Points of three colors by
         * dice, over the edges too (the neighbours beyond them), slanted runs and lone points among them.
         */
        uint8_t  dots[W * H];
        uint32_t dice = 12345;
        for (int i = 0; i < W * H; ++i) dice = dice * 1103515245u + 12345u, dots[i] = (uint8_t)((dice >> 16) % 3);
        for (int h2 = 3; h2 <= 8; h2 += h2 == 3 ? 1 : 2) /* 1.5, 2, 3, 4: in halves */
            for (int how = DGX_GE_SMOOTH_NONE; how <= DGX_GE_SMOOTH_SFX; ++how) {
                /* smoothed by Scale2x and its kin in the other order of colors; the fill of the paper's index, 0, as any other */
                const dgx_color_order_t order = how == DGX_GE_SMOOTH_ON ? DgxScreenBGR : DgxScreenRGB;
                const uint8_t           ink   = how == DGX_GE_SMOOTH_SFX ? 0 : 2;
                dgx_screen_t   *straight = dgx_vscreen_init(h2 * W / 2, h2 * H / 2, 16, order), *banded = dgx_vscreen_init(h2 * W / 2, h2 * H / 2, 16, order);
                dgx_ge_frame_t *fs = dgx_ge_frame_create(straight, 0, 0, W, H), *fb = dgx_ge_frame_create(banded, 0, 0, W, H);
                CHECK(fs && fb && dgx_ge_frame_scale(fs, h2 / 2.0f) && dgx_ge_frame_scale(fb, h2 / 2.0f) && dgx_ge_frame_smooth(fs, how) && dgx_ge_frame_smooth(fb, how));
                for (dgx_ge_frame_t *f = fs; f; f = f == fs ? fb : NULL) {
                    dgx_ge_frame_set_palette(f, 0, 3, (const uint8_t[][3]){{0, 0, 0}, {255, 255, 255}, {255, 0, 0}});
                    memcpy(f->canvas.pixels, dots, sizeof dots);
                }
                const dgx_ge_rect_t over = dgx_ge_rect(h2 * 5 / 2, h2 * 3 / 2, 3, 2); /* a fill of 3 x 2 pixels of the display */
                dgx_ge_frame_overlays_begin(fb);
                CHECK(dgx_ge_frame_overlay(fb, &(dgx_ge_item_t){.flags = DGX_GE_ITEM_FILL, .clip = over, .color = ink}));
                dgx_ge_frame_overlays_end(fb);
                dgx_ge_frame_present(fs), dgx_ge_frame_present(fb);
                int differ = 0;
                for (int y = 0; y < h2 * H / 2; ++y)
                    for (int x = 0; x < h2 * W / 2; ++x)
                        if (!(x >= over.x && x < over.x + over.w && y >= over.y && y < over.y + over.h) &&
                            dgx_get_pixel(straight, x, y) != dgx_get_pixel(banded, x, y))
                            ++differ;
                CHECK(differ == 0 && dgx_get_pixel(banded, h2 * 5 / 2, h2 * 3 / 2) == fb->lut[ink]);
                if (differ) printf("x%.1f, smoothing %d: %d pixels differ\n", h2 / 2.0, how, differ);
                dgx_ge_frame_destroy(&fs), dgx_ge_frame_destroy(&fb);
                dgx_screen_destroy(&straight), dgx_screen_destroy(&banded);
            }
        /*
         * A part of the display covered (a keyboard drawing there itself): nothing of the frame goes into it, to the
         * pixel, at every scale, straight and through the band (an overlay elsewhere), smoothed or not, upside down
         * too; the rest as without it. Uncovered, it is drawn anew as the frame has it.
         */
        for (int h2 = 2; h2 <= 8; h2 += h2 < 4 ? 1 : 2)
            for (int way = 0; way < 4; ++way) {
                dgx_screen_t   *plain = dgx_vscreen_init(h2 * W / 2, h2 * H / 2, 16, DgxScreenRGB), *hidden = dgx_vscreen_init(h2 * W / 2, h2 * H / 2, 16, DgxScreenRGB);
                dgx_ge_frame_t *fp = dgx_ge_frame_create(plain, 0, 0, W, H), *fh = dgx_ge_frame_create(hidden, 0, 0, W, H);
                CHECK(fp && fh && dgx_ge_frame_scale(fp, h2 / 2.0f) && dgx_ge_frame_scale(fh, h2 / 2.0f));
                for (dgx_ge_frame_t *f = fp; f; f = f == fp ? fh : NULL) {
                    dgx_ge_frame_set_palette(f, 0, 3, (const uint8_t[][3]){{0, 0, 0}, {255, 255, 255}, {255, 0, 0}});
                    memcpy(f->canvas.pixels, dots, sizeof dots);
                    if (way == 1) dgx_ge_frame_smooth(f, DGX_GE_SMOOTH_ON);
                    if (way == 2) { /* an overlay beside the cover and one across its edge: through the band */
                        dgx_ge_frame_overlays_begin(f);
                        CHECK(dgx_ge_frame_overlay(f, &(dgx_ge_item_t){.flags = DGX_GE_ITEM_FILL, .clip = dgx_ge_rect(1, 1, 3, 2), .color = 2}));
                        CHECK(dgx_ge_frame_overlay(f, &(dgx_ge_item_t){.flags = DGX_GE_ITEM_FILL, .clip = dgx_ge_rect(h2 * W / 4 - 1, h2 * H / 4, 4, 3), .color = 2}));
                        dgx_ge_frame_overlays_end(f);
                    }
                    if (way == 3) dgx_ge_frame_upside_down(f, true); /* no orient of the display's: rows one by one */
                }
                /* odd edges: not on the points of the frame */
                const dgx_ge_rect_t cover = dgx_ge_rect(h2 * W / 4 - 3, h2 * H / 4 - 1, h2 * 3 / 2 + 2, h2 * 2 / 2 + 1);
                dgx_fill_rectangle(hidden, cover.x, cover.y, cover.w, cover.h, 0x1234);
                dgx_ge_frame_cover(fh, cover);
                dgx_ge_frame_present(fp), dgx_ge_frame_present(fh);
                int differ = 0, sent_in = 0;
                for (int y = 0; y < h2 * H / 2; ++y)
                    for (int x = 0; x < h2 * W / 2; ++x) {
                        const bool in = x >= cover.x && x < cover.x + cover.w && y >= cover.y && y < cover.y + cover.h;
                        if (in && dgx_get_pixel(hidden, x, y) != 0x1234) ++sent_in;
                        if (!in && dgx_get_pixel(plain, x, y) != dgx_get_pixel(hidden, x, y)) ++differ;
                    }
                CHECK(sent_in == 0 && differ == 0);
                if (sent_in || differ) printf("covered, x%.1f, way %d: %d pixels sent into it, %d differ round it\n", h2 / 2.0, way, sent_in, differ);
                CHECK(!dgx_ge_frame_scroll(fh, 1, 0)); /* the display does not move its picture: all drawn again */
                memcpy(fh->canvas.pixels, dots, sizeof dots), fh->dirty_count = 0;
                dgx_ge_frame_cover(fh, dgx_ge_rect(0, 0, 0, 0)); /* uncovered: what was under it drawn as the frame has it */
                CHECK(fh->dirty_count == 1);
                dgx_ge_frame_present(fh);
                differ = 0;
                for (int y = 0; y < h2 * H / 2; ++y)
                    for (int x = 0; x < h2 * W / 2; ++x) differ += dgx_get_pixel(plain, x, y) != dgx_get_pixel(hidden, x, y);
                CHECK(differ == 0);
                dgx_ge_frame_destroy(&fp), dgx_ge_frame_destroy(&fh);
                dgx_screen_destroy(&plain), dgx_screen_destroy(&hidden);
            }
        dgx_screen_destroy(&big);
    }

    const uint16_t gray = frame->lut[1];
    frame->dirty_count  = 0;
    dgx_ge_frame_tint(frame, 0x000000, 255);
    CHECK(frame->lut[1] == 0 && frame->dirty_count == 1 && frame->rgb[1][0] == 7); /* shown black; the frame keeps its color */
    CHECK(dgx_ge_frame_add_colors(frame, (const uint8_t[][3]){{200, 100, 50}}, 1, map) && frame->lut[map[0]] == 0);
    dgx_ge_frame_tint(frame, 0, 0);
    CHECK(frame->lut[1] == gray && frame->lut[map[0]] != 0);

    /* upside down: a row of the frame goes to the mirrored row of the display; with no display's own way, row by row */
    memset(frame->canvas.pixels, 0, (size_t)W * H);
    frame->canvas.pixels[0 * W + 3] = 1; /* the top row */
    dgx_ge_frame_upside_down(frame, true);
    CHECK(frame->upside && frame->dirty_count == 1); /* all of it anew */
    dgx_ge_frame_present(frame);
    CHECK(display->get_pixel(display, 3, H - 1) == frame->lut[1] && display->get_pixel(display, 3, 0) == frame->lut[0]);
    dgx_ge_frame_upside_down(frame, false);
    dgx_ge_frame_present(frame);
    CHECK(display->get_pixel(display, 3, 0) == frame->lut[1] && display->get_pixel(display, 3, H - 1) == frame->lut[0]);

    /* a wipe: the new picture goes left to right, what is right of the wipe waits, marked; over, all of it goes */
    memset(frame->canvas.pixels, 0, (size_t)W * H);
    dgx_ge_frame_invalidate_all(frame);
    dgx_ge_frame_present(frame);
    memset(frame->canvas.pixels, 1, (size_t)W * H);
    dgx_ge_frame_invalidate_all(frame);
    dgx_ge_frame_wipe(frame, 10);
    dgx_ge_frame_present(frame);
    CHECK(display->get_pixel(display, 9, 5) == frame->lut[1] && display->get_pixel(display, 10, 5) == frame->lut[0] && frame->dirty_count == 1);
    dgx_ge_frame_wipe(frame, 20);
    dgx_ge_frame_present(frame); /* nothing new changed: the wipe alone goes on */
    CHECK(display->get_pixel(display, 19, 5) == frame->lut[1] && display->get_pixel(display, 20, 5) == frame->lut[0]);
    dgx_ge_frame_wipe(frame, -1);
    dgx_ge_frame_present(frame);
    CHECK(display->get_pixel(display, W - 1, H - 1) == frame->lut[1] && frame->dirty_count == 0 && !frame->wiping);

    /* a game that keeps one picture an actor and writes another into it each frame: the scene draws by what it showed */
    {
        dgx_ge_scene_t *keep = dgx_ge_scene_create(frame, 2, 0, 2);
        CHECK(keep);
        dgx_ge_scene_reset(keep, 1);
        dgx_image_t       mine  = sq;                                      /* the game's own, given by pointer */
        const dgx_image_t small = {.width = 2, .height = 2, .origin_x = 0, .origin_y = 1, .format = DGX_IMAGE_4BPP, .data = sq_px};    /* the same pixels, 2 x 2 */
        dgx_ge_scene_actors_begin(keep);
        dgx_ge_scene_actor(keep, &(dgx_ge_item_t){.image = &mine, .map = red, .x = 24, .y = 12, .layer = 1});
        dgx_ge_scene_render(keep);
        CHECK(at(frame, 24, 9) == 5 && at(frame, 27, 12) == 5);
        /* the square becomes the small one in the same struct, the same place: what it covered and no more is paper */
        mine = small;
        dgx_ge_scene_actors_begin(keep);
        dgx_ge_scene_actor(keep, &(dgx_ge_item_t){.image = &mine, .map = red, .x = 24, .y = 12, .layer = 1});
        dgx_ge_scene_render(keep);
        CHECK(at(frame, 27, 9) == 1 && at(frame, 24, 9) == 1 && at(frame, 27, 12) == 1);
        CHECK(at(frame, 24, 12) == 5 && at(frame, 25, 11) == 5);
        /* and back: a change of the picture alone, at the same place, is drawn */
        mine = sq;
        dgx_ge_scene_actors_begin(keep);
        dgx_ge_scene_actor(keep, &(dgx_ge_item_t){.image = &mine, .map = red, .x = 24, .y = 12, .layer = 1});
        dgx_ge_scene_render(keep);
        CHECK(at(frame, 27, 9) == 5);
        /* the same again: nothing sent */
        const uint32_t before = frame->pixels_sent;
        dgx_ge_scene_actors_begin(keep);
        dgx_ge_scene_actor(keep, &(dgx_ge_item_t){.image = &mine, .map = red, .x = 24, .y = 12, .layer = 1});
        dgx_ge_scene_render(keep);
        CHECK(frame->pixels_sent == before);
        dgx_ge_scene_destroy(&keep);
    }
    {
        /*
         * More than 4095 pieces (a layer of tiles of 16 on 1280 x 800: 81 x 51 cells): drawn in order still, the last
         * of the set above the rest of its layer, an actor above the set of its layer, a later layer above the actor.
         */
        static const uint8_t seven[15] = {7};
        dgx_ge_scene_t      *big       = dgx_ge_scene_create(frame, 2, 81 * 51, 8);
        CHECK(big && !dgx_ge_scene_create(frame, 2, 65535, 1)); /* 65535 at most, set and actors */
        if (big) {
            for (int i = 0; i < 81 * 51 - 2; ++i) dgx_ge_scene_add(big, &(dgx_ge_item_t){.image = &sq, .map = i & 1 ? red : blue, .x = 20, .y = 5});
            CHECK(dgx_ge_scene_add(big, &(dgx_ge_item_t){.image = &sq, .map = seven, .x = 20, .y = 5}) == 81 * 51 - 2);
            CHECK(dgx_ge_scene_add(big, &(dgx_ge_item_t){.image = &sq, .map = blue, .x = 24, .y = 5, .layer = 1}) == 81 * 51 - 1);
            dgx_ge_scene_actors_begin(big);
            CHECK(dgx_ge_scene_actor(big, &(dgx_ge_item_t){.image = &sq, .map = red, .x = 22, .y = 5}));
            dgx_ge_scene_render(big);
            CHECK(at(frame, 20, 4) == 7 && at(frame, 22, 4) == 5 && at(frame, 24, 4) == 6 && at(frame, 27, 4) == 6);
        }
        dgx_ge_scene_destroy(&big);
    }
    dgx_ge_scene_destroy(&scene);
    dgx_ge_frame_destroy(&frame);
    dgx_screen_destroy(&display);
    /*
     * A scale of 1.5: every 2 x 2 points are 3 x 3 pixels, mixed by DGX. What is no scale is refused and the frame stays
     * as it was; a frame of 320 x 200 stands in the middle of a display of 480 x 320; 0 takes a whole scale still
     */
    {
        dgx_screen_t   *lcd = dgx_vscreen_init(480, 320, 16, DgxScreenRGB);
        dgx_ge_frame_t *f   = dgx_ge_frame_fit(lcd, 320, 200, 1.5f, 0);
        CHECK(lcd && f && f->scale16 == 24 && f->scale == 1 && f->display_x == 0 && f->display_y == 10);
        CHECK(dgx_ge_frame_pixels(f, 320) == 480 && dgx_ge_frame_pixels(f, 200) == 300 && dgx_ge_frame_pixels(f, 3) == 4 && dgx_ge_frame_pixels(f, -1) == -2);
        CHECK(!dgx_ge_frame_scale(f, 1.25f) && !dgx_ge_frame_scale(f, 2.5f) && !dgx_ge_frame_scale(f, 0.5f) && !dgx_ge_frame_scale(f, 9) && !dgx_ge_frame_scale(f, 0));
        CHECK(!dgx_ge_frame_scale(f, __builtin_nanf("")) && f->scale16 == 24);
        /* all of it sent, straight: what DGX makes of the whole frame; the pixels sent are those of the display */
        dgx_ge_frame_set_palette(f, 0, 4, (const uint8_t[][3]){{0, 0, 0}, {255, 255, 255}, {255, 0, 0}, {0, 128, 255}});
        for (int i = 0; i < 320 * 200; ++i) f->canvas.pixels[i] = (uint8_t)((i * 7 + i / 320 * 3) % 4);
        f->pixels_sent = 0;
        dgx_ge_frame_present(f);
        CHECK(f->pixels_sent == 480 * 300);
        dgx_screen_t *same = dgx_vscreen_init(480, 320, 16, DgxScreenRGB);
        CHECK(dgx_vscreen8_to_screen16(same, 0, 10, f->buffer, f->lut, DGX_VSCREEN_EXACT | DGX_VSCREEN_SCALE(1.5)) == ESP_OK);
        CHECK(memcmp(((dgx_vscreen_t *)lcd)->v_array, ((dgx_vscreen_t *)same)->v_array, 480 * 320 * 2) == 0);
        /* points and pixels of the display: a pixel two points share is the first one's */
        dgx_ge_scene_t *sc = dgx_ge_scene_create(f, 1, 2, 2);
        int             x, y, dx, dy;
        CHECK(dgx_ge_scene_point_at(sc, 0, 0, 10, &x, &y) && x == 0 && y == 0);
        CHECK(dgx_ge_scene_point_at(sc, 0, 479, 309, &x, &y) && x == 319 && y == 199);
        CHECK(!dgx_ge_scene_point_at(sc, 0, 100, 310, &x, &y) && y == 200);
        CHECK(!dgx_ge_scene_point_at(sc, 0, 100, 9, &x, &y) && y == -1);
        dgx_ge_scene_pixel_at(sc, 0, 100, 100, &dx, &dy);
        CHECK(dx == 150 && dy == 160);
        dgx_ge_scene_pixel_at(sc, 0, 101, 199, &dx, &dy);
        CHECK(dx == 151 && dy == 308 && dgx_ge_scene_point_at(sc, 0, dx + 1, dy + 1, &x, &y) && x == 101 && y == 199);
        dgx_ge_scene_destroy(&sc);
        /* a wipe with its edge at an odd point, the scale set in the middle of it: nothing old stays */
        for (int from = 0; from < 2; ++from) {
            CHECK(dgx_ge_frame_scale(f, from ? 1 : 1.5f));
            dgx_fill_rectangle(lcd, 0, 0, 480, 320, 0);
            dgx_ge_frame_invalidate_all(f);
            dgx_ge_frame_wipe(f, 101), dgx_ge_frame_present(f);
            if (!from) { /* the pixels the point 100 has a part in wait: nothing right of the edge is seen ahead of it */
                int ahead = 0, there = 0;
                for (int py = 10; py < 310; ++py)
                    for (int c = 0; c < 480; ++c) *(c < 150 ? &there : &ahead) += dgx_get_pixel(lcd, c, py) != 0;
                CHECK(ahead == 0 && there > 0);
            }
            CHECK(dgx_ge_frame_scale(f, 1.5f));
            dgx_ge_frame_present(f), dgx_ge_frame_wipe(f, 207), dgx_ge_frame_present(f), dgx_ge_frame_wipe(f, -1), dgx_ge_frame_present(f);
            CHECK(memcmp(((dgx_vscreen_t *)lcd)->v_array, ((dgx_vscreen_t *)same)->v_array, 480 * 320 * 2) == 0);
        }
        /* bands of so many bytes, 16 bits a pixel: whole threes of rows, no more bytes than asked, a strip of three when even that is more */
        CHECK(dgx_ge_frame_band(f, 10000) && f->scaled->color_bits == 16 && f->scaled->width == 480 && f->scaled->height == 9);
        CHECK(dgx_ge_frame_band(f, 100) && f->scaled->height == 3 && dgx_ge_frame_band(f, 1u << 20) && f->scaled->height == 300);
        CHECK(dgx_ge_frame_scale(f, 1) && !f->scaled && f->scale16 == 16 && dgx_ge_frame_scale(f, 2) && f->scale16 == 32 && f->scaled->color_bits == 8);
        dgx_ge_frame_destroy(&f);
        /* the largest whole one for 0; a fraction refused; a side of an odd number of points has no 1.5 */
        f = dgx_ge_frame_fit(lcd, 320, 200, 0, 0);
        CHECK(f && f->scale16 == 16 && f->display_x == 80 && f->display_y == 60);
        dgx_ge_frame_destroy(&f);
        CHECK(!dgx_ge_frame_fit(lcd, 320, 200, 1.75f, 0) && !dgx_ge_frame_fit(lcd, 321, 200, 1.5f, 0) && !dgx_ge_frame_fit(lcd, 320, 199, 1.5f, 0));
        dgx_screen_destroy(&lcd), dgx_screen_destroy(&same);
    }
    /*
     * An item drawn in colors on a screen of 16 bits (a band of the frame at a scale of 1.5) is the one drawn in
     * indices on a screen of 8 and put through the table: pictures of 1, 4 and 8 bits, by a map or by values,
     * silhouettes, mirrored and turned, larger, repeated, on a card, fills, cut by a clip; index 0 a color as any
     * other where a fill or a map gives it; in either order of colors
     */
    {
        enum { IW = 40, IH = 30, ROUNDS = 4000 };
        static uint8_t data[9 * 9], map[255];
        static uint32_t table[256];
        uint16_t lut[256];
        uint8_t  rgb[256][3];
        item_dice = 99;
        for (int i = 0; i < 256; ++i) rgb[i][0] = (uint8_t)(i * 7), rgb[i][1] = (uint8_t)(255 - i), rgb[i][2] = (uint8_t)(i * 31 + 8);
        dgx_lut_from_rgb(lut, 0, 256, (const uint8_t (*)[3])rgb);
        int wrong = 0;
        for (int order = 0; order < 2; ++order) {
            const dgx_color_order_t of = order ? DgxScreenBGR : DgxScreenRGB;
            dgx_screen_t *indices = dgx_vscreen_init(IW, IH, 8, DgxScreenRGB), *through = dgx_vscreen_init(IW, IH, 16, of), *colors = dgx_vscreen_init(IW, IH, 16, of);
            CHECK(indices && through && colors);
            for (int k = 0; k < ROUNDS; ++k) {
                static const uint8_t formats[] = {1, 4, 8};
                for (int i = 0; i < (int)sizeof data; ++i) data[i] = (uint8_t)(item_roll(3) ? item_roll(256) : 0);
                for (int i = 0; i < 255; ++i) map[i] = (uint8_t)(item_roll(8) ? item_roll(256) : 0);
                const dgx_image_t im = {.width = (uint16_t)(1 + item_roll(9)), .height = (uint16_t)(1 + item_roll(9)), .origin_x = (int16_t)(item_roll(12) - 2),
                                        .origin_y = (int16_t)(item_roll(12) - 2), .format = formats[item_roll(3)], .data = data};
                dgx_ge_item_t item;
                memset(&item, 0, sizeof item);
                item.image = item_roll(8) ? &im : NULL, item.map = item_roll(2) ? map : NULL, item.color = (uint8_t)(item_roll(4) ? item_roll(256) : 0);
                item.scale = (uint8_t)item_roll(4), item.turn = (uint8_t)item_roll(4);
                item.flags = (uint8_t)((item_roll(2) ? DGX_GE_BLIT_FLIP_X : 0) | (item_roll(4) ? 0 : DGX_GE_BLIT_SILHOUETTE) | (item_roll(4) ? 0 : DGX_GE_ITEM_CARD) |
                                       (item_roll(4) ? 0 : DGX_GE_ITEM_REPEAT) | (item.image ? 0 : DGX_GE_ITEM_FILL));
                const int           x = item_roll(IW + 20) - 10, y = item_roll(IH + 20) - 10;
                /* the clip inside the screen, as the frame gives it */
                const dgx_ge_rect_t clip = dgx_ge_rect_intersect(dgx_ge_rect(item_roll(IW), item_roll(IH), 1 + item_roll(IW), 1 + item_roll(IH)), dgx_ge_rect(0, 0, IW, IH));
                const dgx_ge_rect_t box  = item.image ? dgx_ge_image_box_scaled(&im, x, y, dgx_ge_item_orient(&item), item.scale) : dgx_ge_rect(x, y, 1 + item_roll(20), 1 + item_roll(20));
                const uint8_t under = (uint8_t)item_roll(256);
                memset(((dgx_vscreen_t *)indices)->v_array, under, IW * IH);
                dgx_fill_rectangle(colors, 0, 0, IW, IH, lut[under]);
                dgx_ge_item_draw(indices, &item, x, y, box, clip);
                dgx_ge_item_draw_colors(colors, &item, x, y, box, clip, lut, table);
                dgx_vscreen8_to_screen16(through, 0, 0, indices, lut, DGX_VSCREEN_EXACT);
                wrong += memcmp(((dgx_vscreen_t *)through)->v_array, ((dgx_vscreen_t *)colors)->v_array, IW * IH * 2) != 0;
            }
            dgx_screen_destroy(&indices), dgx_screen_destroy(&through), dgx_screen_destroy(&colors);
        }
        CHECK(wrong == 0);
        if (wrong) printf("items in colors: %d of %d differ from the same in indices\n", wrong, 2 * ROUNDS);
    }
    /*
     * A picture larger (an item's scale: a picture in display pixels at the frame's scale): each pixel a square of the
     * scale, its origin where it is put, mirrored round the origin, cut by the clip, 0 transparent; 1 bit: the color, 4
     * and 8 bits: the map or the value, a silhouette: the color; repeated a step the larger size; the box as large; at
     * scale 0 and 1 drawn just as DGX draws it
     */
    {
        dgx_screen_t *s8 = dgx_vscreen_init(16, 12, 8, DgxScreenRGB);
        uint8_t      *px = ((dgx_vscreen_t *)s8)->v_array;
#define PX(x, y) px[(y) * 16 + (x)]
        static const uint8_t one_bits[] = {0xA0, 0x60}; /* 3 x 2: 101 / 011 */
        const dgx_image_t    one = {.width = 3, .height = 2, .origin_x = 0, .origin_y = 1, .format = 1, .data = one_bits};
        const dgx_ge_rect_t  all = dgx_ge_rect(0, 0, 16, 12);
        memset(px, 9, 16 * 12);
        dgx_ge_item_draw(s8, &(dgx_ge_item_t){.image = &one, .color = 7, .scale = 2}, 4, 4, all, all); /* the origin (0, 1) at 4, 4: from 4, 2 */
        CHECK(PX(4, 2) == 7 && PX(5, 3) == 7 && PX(6, 2) == 9 && PX(7, 3) == 9 && PX(8, 2) == 7 && PX(9, 3) == 7);
        CHECK(PX(4, 4) == 9 && PX(5, 5) == 9 && PX(6, 4) == 7 && PX(9, 5) == 7 && PX(10, 2) == 9 && PX(4, 6) == 9 && PX(3, 2) == 9 && PX(4, 1) == 9);
        CHECK(dgx_ge_rect_equal(dgx_ge_image_box_scaled(&one, 4, 4, false, 2), dgx_ge_rect(4, 2, 6, 4)));
        memset(px, 9, 16 * 12);
        dgx_ge_item_draw(s8, &(dgx_ge_item_t){.image = &one, .color = 7, .scale = 2, .flags = DGX_GE_BLIT_FLIP_X}, 4, 4, all, all); /* mirrored: 101 / 110 */
        CHECK(dgx_ge_rect_equal(dgx_ge_image_box_scaled(&one, 4, 4, true, 2), dgx_ge_rect(0, 2, 6, 4)));
        CHECK(PX(0, 2) == 7 && PX(2, 2) == 9 && PX(4, 2) == 7 && PX(5, 3) == 7 && PX(0, 4) == 7 && PX(2, 5) == 7 && PX(4, 4) == 9 && PX(6, 2) == 9);
        memset(px, 9, 16 * 12);
        dgx_ge_item_draw(s8, &(dgx_ge_item_t){.image = &one, .color = 7, .scale = 2}, 4, 4, all, dgx_ge_rect(5, 3, 2, 2)); /* cut */
        CHECK(PX(4, 2) == 9 && PX(5, 3) == 7 && PX(6, 3) == 9 && PX(6, 4) == 7 && PX(5, 4) == 9 && PX(8, 2) == 9 && PX(7, 4) == 9);
        static const uint8_t four_bits[] = {0x30, 0x0F}; /* 2 x 2 of 4 bits: 3 0 / 0 15 */
        const dgx_image_t    four = {.width = 2, .height = 2, .origin_x = 0, .origin_y = 0, .format = 4, .data = four_bits};
        static uint8_t       map[15];
        map[2] = 42, map[14] = 43;
        memset(px, 9, 16 * 12);
        dgx_ge_item_draw(s8, &(dgx_ge_item_t){.image = &four, .map = map, .scale = 3}, 0, 0, all, all);
        CHECK(PX(0, 0) == 42 && PX(2, 2) == 42 && PX(3, 0) == 9 && PX(0, 3) == 9 && PX(3, 3) == 43 && PX(5, 5) == 43 && PX(6, 6) == 9);
        dgx_ge_item_draw(s8, &(dgx_ge_item_t){.image = &four, .scale = 3, .flags = DGX_GE_BLIT_SILHOUETTE, .color = 5}, 8, 0, all, all);
        CHECK(PX(8, 0) == 5 && PX(11, 3) == 5 && PX(11, 0) == 9);
        static const uint8_t eight_bits[] = {200, 0};    /* 2 x 1 of 8 bits */
        const dgx_image_t    eight = {.width = 2, .height = 1, .origin_x = 0, .origin_y = 0, .format = 8, .data = eight_bits};
        dgx_ge_item_draw(s8, &(dgx_ge_item_t){.image = &eight, .scale = 2}, 0, 8, all, all);
        CHECK(PX(0, 8) == 200 && PX(1, 9) == 200 && PX(2, 8) == 9);
        static const uint8_t dot_bits[] = {0x80};       /* 2 x 1: 10, repeated a step of 4 (twice its width) along a clip */
        const dgx_image_t    dot = {.width = 2, .height = 1, .origin_x = 0, .origin_y = 0, .format = 1, .data = dot_bits};
        memset(px, 9, 16 * 12);
        dgx_ge_item_draw(s8, &(dgx_ge_item_t){.image = &dot, .color = 1, .scale = 2, .flags = DGX_GE_ITEM_REPEAT, .clip = dgx_ge_rect(0, 10, 11, 2)}, 0, 10,
                         dgx_ge_rect(0, 10, 11, 2), dgx_ge_rect(0, 10, 11, 2));
        CHECK(PX(0, 10) == 1 && PX(1, 11) == 1 && PX(2, 10) == 9 && PX(4, 10) == 1 && PX(8, 11) == 1 && PX(9, 10) == 1 && PX(10, 10) == 9 && PX(11, 10) == 9);
        /* repeated, of an origin not at its top-left (1, 3 of a brick 4 x 4): the clip covered to its right and bottom edges, mirrored too */
        static const uint8_t brick_bits[] = {0xF0, 0xF0, 0xF0, 0xF0};
        const dgx_image_t    brick = {.width = 4, .height = 4, .origin_x = 1, .origin_y = 3, .format = 1, .data = brick_bits};
        for (int k = 0; k < 4; ++k) {
            const bool flip = k & 1;
            const int  n = k < 2 ? 1 : 2, h = k < 2 ? 7 : 9;
            memset(px, 9, 16 * 12);
            dgx_ge_item_draw(s8, &(dgx_ge_item_t){.image = &brick, .color = 1, .scale = (uint8_t)n, .flags = DGX_GE_ITEM_REPEAT | (flip ? DGX_GE_BLIT_FLIP_X : 0)},
                             flip ? 2 * n : n, 3 * n, dgx_ge_rect(0, 0, 13, h), dgx_ge_rect(0, 0, 13, h));
            bool covered = true;
            for (int y = 0; y < 12; ++y)
                for (int x = 0; x < 16; ++x) covered = covered && (PX(x, y) == 1) == (x < 13 && y < h);
            CHECK(covered);
        }
        /* scale 0 and 1: as DGX draws it */
        static uint8_t by_dgx[16 * 12];
        memset(px, 9, 16 * 12);
        dgx_image_blit(s8, 5, 5, &one, &(dgx_image_blit_t){.color = 7, .orientation = DgxOutputMirrorX});
        memcpy(by_dgx, px, sizeof by_dgx);
        for (int k = 0; k < 2; ++k) {
            memset(px, 9, 16 * 12);
            dgx_ge_item_draw(s8, &(dgx_ge_item_t){.image = &one, .color = 7, .scale = (uint8_t)k, .flags = DGX_GE_BLIT_FLIP_X}, 5, 5, all, all);
            CHECK(!memcmp(px, by_dgx, sizeof by_dgx));
        }
#undef PX
        dgx_screen_destroy(&s8);
    }
#if defined(__has_include)
#if __has_include("dgx_overlay.h")
    /*
     * The display's overlay layer (DGX 0.6.6): a still game, nothing of the frame changed, yet a layer laid shows — mixed
     * where it lies (black at half over white), nowhere else, the frame under its change sent again at x4 — and taken
     * away, the frame shows there again
     */
    {
        dgx_screen_t   *shown = dgx_vscreen_init(40, 24, 16, DgxScreenRGB);
        dgx_ge_frame_t *f     = dgx_ge_frame_create(shown, 0, 0, 10, 6);
        dgx_screen_t   *layer = dgx_vscreen_init(6, 6, 8, DgxScreenRGB);
        static const uint16_t black[256];
        CHECK(shown && f && layer && dgx_ge_frame_scale(f, 4));
        dgx_ge_frame_set_palette(f, 0, 1, (const uint8_t[][3]){{255, 255, 255}});
        dgx_ge_frame_present(f);
        const uint32_t white = f->lut[0];
        CHECK(dgx_get_pixel(shown, 9, 9) == white && !f->dirty_count);
        dgx_fill_rectangle(layer, 0, 0, 6, 6, 1);
        CHECK(dgx_overlay_set(shown, layer, 9, 9, black, 128) == ESP_OK);
        dgx_ge_frame_present(f);
        const uint32_t mixed = dgx_get_pixel(shown, 9, 9);
        CHECK(mixed != white && mixed != 0 && dgx_get_pixel(shown, 14, 14) == mixed);
        CHECK(dgx_get_pixel(shown, 8, 9) == white && dgx_get_pixel(shown, 15, 15) == white && dgx_get_pixel(shown, 30, 20) == white);
        dgx_overlay_clear(shown);
        dgx_ge_frame_present(f);
        CHECK(dgx_get_pixel(shown, 9, 9) == white && dgx_get_pixel(shown, 14, 14) == white);
        dgx_screen_destroy(&layer);
        dgx_ge_frame_destroy(&f);
        dgx_screen_destroy(&shown);
    }
#else
    printf("test_scene.c: this DGX has no overlay layer (dgx_overlay.h, 0.6.6): not checked\n");
#endif
#endif
    CHECK_DONE();
}
