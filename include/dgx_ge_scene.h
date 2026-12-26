#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "dgx_ge_frame.h"
#include "dgx_ge_image.h"
#include "dgx_ge_pack.h"

/*
 * The 2.5D of the engine: a scene is pictures in layers, drawn layer after
 * layer, the first one at the back. How many layers and what each is, the
 * game says: a game of rooms has its floor and walls behind the hero, the
 * hero, and the fronts of walls and columns before him; a game that scrolls
 * may have far hills that move slower than the ground.
 *
 * - A layer moves with the window of the scene by its factor: 256 moves as the
 *   window does, 128 half as far (further away), 0 not at all (a sky, a panel).
 * - Within a layer pictures go in the order they were given, or by a key, a
 *   larger key nearer: the y of the feet, for a game seen from above.
 * - A picture stands with its origin at x, y of the scene and may have a clip
 *   of its own, a rectangle of the scene it is not drawn outside of: a hero
 *   under a ledge, in a doorway.
 *
 * Two kinds of pictures:
 *
 * - the set: what a scene is made of, given once when the scene is shown. A
 *   piece of it can be changed later through its handle: a flame, a gate.
 * - the actors: everything that moves, given anew for every frame between
 *   dgx_ge_scene_actors_begin() and dgx_ge_scene_render().
 *
 * Nothing is drawn at once. dgx_ge_scene_render() finds the places that have
 * changed: where an actor was and is, a piece of the set that changed, all of
 * it when the window moved. Every such place is drawn anew from the paper up,
 * every picture that touches it cut by it, and sent to the display. Nothing is
 * kept from under a sprite: the frame is in RAM, a place is made again.
 */
#define DGX_GE_SCENE_MAX_LAYERS 8

typedef enum {
    DGX_GE_ORDER_ADDED = 0, /* the order pictures were given in, the set before the actors */
    DGX_GE_ORDER_KEY   = 1, /* by key, the smaller first; equal keys as they were given */
} dgx_ge_order_t;

/*
 * What of a body is seen where it stands (dgx_ge_space_clip of a grid of
 * tiles, or the game's own): a clip in points of the scene. body: its
 * outline; feet: the point it stands at; inside: gone into an opening
 * (DGX_GE_ITEM_INSIDE).
 */
typedef dgx_ge_rect_t (*dgx_ge_space_fn)(const void *space, dgx_ge_rect_t body, int feet_x, int feet_y, bool inside);

/*
 * What hides an actor that is behind something there (dgx_ge_space_hides of a grid of tiles, or the game's own): cuts
 * in points of the scene, max of them written, and how many there are. body: the box of its picture, its children with it;
 * feet: the point it stands at, as for its open space; what: what it is behind, bits of the game's, with them
 * DGX_GE_BEHIND_UPPER (only what lies over the upper half of body then, (h + 1) / 2 rows), or 0: asked for every actor of
 * the layer, for what hides there without a word (here of a tile's hides).
 */
typedef int (*dgx_ge_hides_fn)(const void *space, dgx_ge_rect_t body, int feet_x, int feet_y, unsigned what, dgx_ge_cut_t *cuts, int max);

typedef struct {
    int16_t         factor;   /* of the window, 256 = 1 */
    uint8_t         order;    /* dgx_ge_order_t */
    dgx_ge_space_fn space_fn; /* the open space actors of this layer are seen in; NULL none */
    const void     *space;
    dgx_ge_hides_fn hides_fn; /* what hides the actors of this layer that are behind it, in the same space; NULL none */
    bool            pixels;   /* in pixels of the display (dgx_ge_scene_layer_pixels) */
} dgx_ge_layer_t;


typedef struct {
    dgx_ge_frame_t *frame;
    uint8_t         paper;
    uint8_t         layer_count;
    dgx_ge_layer_t  layers[DGX_GE_SCENE_MAX_LAYERS];
    int16_t         window_x, window_y; /* the point of the scene at the top-left of the frame, for a factor of 256 */
    int16_t         shown_window_x, shown_window_y;
    bool            window_shown;
    bool            quiet; /* the set is being given anew: what is added marks nothing */
    dgx_ge_item_t  *set;
    uint16_t        set_count, set_capacity;
    dgx_ge_item_t  *actors;
    int8_t         *actor_z; /* of each actor: 0 a carrier or one on its own, else the z of a child next to its carrier */
    dgx_ge_item_t  *shown; /* the actors as they were drawn last, pointing at shown_images */
    dgx_image_t    *shown_images; /* their pictures as they were: the game may write another into its own meanwhile */
    uint16_t        actor_count, shown_count, actor_capacity;
    uint16_t        group_start; /* where the last carrier given and its children begin among the actors */
    struct dgx_ge_scene_cuts *cuts; /* what hides the actors, and those shown last (dgx_ge_scene_actor_behind); NULL until a layer has it */
    uint32_t       *order; /* set and actors in the order they are drawn, see dgx_ge_scene.c */
} dgx_ge_scene_t;

/* A scene of layers, all moving with the window and in the order given, that holds so many pieces of the set and actors (65535 at most in all). */
dgx_ge_scene_t *dgx_ge_scene_create(dgx_ge_frame_t *frame, int layers, int set_capacity, int actor_capacity);
void            dgx_ge_scene_destroy(dgx_ge_scene_t **scene);

static inline void dgx_ge_scene_layer(dgx_ge_scene_t *scene, int layer, int factor, dgx_ge_order_t order)
{
    if (layer < 0 || layer >= scene->layer_count) return;
    scene->layers[layer].factor = (int16_t)factor;
    scene->layers[layer].order  = (uint8_t)order;
}

/* Forget the set and the actors; the frame gets the paper everywhere when it is drawn next: a new room. */
void dgx_ge_scene_reset(dgx_ge_scene_t *scene, uint8_t paper);

/*
 * A layer in pixels of the display, not points of the scene: drawn at the display's own resolution whatever the
 * frame's scale (dgx_ge_frame_scale), over everything of the frame but a tree of dgx-ui (a talk: dgx_ge_frame_ui).
 * Its actors go to the frame as overlays (dgx_ge_frame_overlay): x, y and clip in pixels of the display; no window, no
 * factor, no open space, nothing that hides them, no children; a picture at its item's scale.
 */
static inline void dgx_ge_scene_layer_pixels(dgx_ge_scene_t *scene, int layer, bool pixels)
{
    if (layer >= 0 && layer < scene->layer_count) scene->layers[layer].pixels = pixels;
}

/* The open space the actors of a layer are seen in (DGX_GE_ITEM_OPEN_SPACE): fn and what it looks at, kept by the game; NULL none (space is given
 * all the same when the layer has what hides, dgx_ge_scene_hides). */
void dgx_ge_scene_space(dgx_ge_scene_t *scene, int layer, dgx_ge_space_fn fn, const void *space);

/*
 * What hides the actors of a layer that are behind it (dgx_ge_scene_actor_behind) or stand in its cell, looked for in
 * the space given to dgx_ge_scene_space; NULL none. The first of a scene takes a little RAM: 544 bytes and 4 for each
 * actor it holds.
 * False without it.
 */
bool dgx_ge_scene_hides(dgx_ge_scene_t *scene, int layer, dgx_ge_hides_fn fn);

/*
 * Where the window of the scene is: the point at the top-left of the frame. It moves as the scene is drawn next: what
 * changes before that is drawn where it is, given before the window or after it.
 */
void dgx_ge_scene_window(dgx_ge_scene_t *scene, int x, int y);
/*
 * Moved a little, with every layer of factor 256 (or in pixels of the display), the frame scrolls instead
 * (dgx_ge_frame_scroll: the display moves its picture itself when it can) and only the strips that came in are
 * drawn; a layer of another factor makes all of it drawn anew.
 */

/*
 * Move the origin of the scene by dx, dy points: the set, the window and what
 * was shown last go dx, dy towards it, so nothing on the display changes and
 * nothing is drawn anew. Points of the scene are int16: a world without end
 * (a flight over a land made as it goes) moves its origin before its window
 * runs out of them, and keeps where the origin is itself, best as a number
 * that goes round (uint32): only differences mean anything. The actors, the
 * grid (x, y) and the bodies of collisions go with it by their own calls
 * (dgx_ge_actor_shift, dgx_ge_collisions_shift). A layer of a factor f moves
 * by d * f / 256: false, and nothing moved, unless that is whole for every
 * layer; a shift by a multiple of 256 always is.
 */
bool dgx_ge_scene_shift(dgx_ge_scene_t *scene, int dx, int dy);

/*
 * Give the set anew without drawing all of it anew: between these two, what
 * is added marks nothing changed, and the game marks the places that did with
 * dgx_ge_scene_invalidate(). For a world that changes a tile at a time: build
 * it all again, it is quick; send only the tile.
 */
void dgx_ge_scene_set_begin(dgx_ge_scene_t *scene);
void dgx_ge_scene_set_end(dgx_ge_scene_t *scene);

/* A place of a layer of the scene has changed: it is drawn anew. */
void dgx_ge_scene_invalidate(dgx_ge_scene_t *scene, int layer, dgx_ge_rect_t place);

/* Add a piece of the set; returns its handle, or -1 when the scene is full. */
int dgx_ge_scene_add(dgx_ge_scene_t *scene, const dgx_ge_item_t *item);

/* Show a piece of the set otherwise: another frame of a flame, a gate raised. */
void dgx_ge_scene_change(dgx_ge_scene_t *scene, int handle, const dgx_ge_item_t *item);

/* Begin the actors of a frame: those of the last one are taken away. */
void dgx_ge_scene_actors_begin(dgx_ge_scene_t *scene);

/* An actor of this frame; false when there is no room for it. */
bool dgx_ge_scene_actor(dgx_ge_scene_t *scene, const dgx_ge_item_t *item);

/*
 * A child of the actor given last (see dgx_ge_item_child()): drawn next to it,
 * behind it when z < 0, before it when z > 0, children by their z, the larger
 * nearer; never between it and another actor. The child should keep the
 * layer and key of its carrier. False when there is no room or no carrier.
 */
bool dgx_ge_scene_actor_child(dgx_ge_scene_t *scene, const dgx_ge_item_t *item, int z);

/*
 * The actor given last, its children too, is behind what hides it there: a person climbing over the edge of a floor,
 * or fallen off it, is seen only where the floor does not cover them. what: what they are behind, bits 0..7 that the
 * game and its tiles agree on (for of a tile's hides); 0: before all of it again. With DGX_GE_BEHIND_UPPER only what
 * lies over the upper half of them hides them. What hides whoever stands in its cell (here) does so without a word of
 * the game's, from dgx_ge_scene_actor on. The game says so in the frames it is so, as an actor on the floor stands
 * before the same edge; or its script does (the command behind), and the game gives actor->behind here. Nothing else is
 * drawn for it, and only the actor is cut.
 * False when there is no actor, its layer has nothing that hides, or it is hidden by more than there is room for,
 * DGX_GE_MAX_CUTS for all the actors of a frame: the first of them are cut then.
 */
bool dgx_ge_scene_actor_behind(dgx_ge_scene_t *scene, unsigned what);

/*
 * A picture carried by another: a sword in a hand, a stone held. It stands
 * at dx, dy from the origin of the carrier as its picture is drawn unturned
 * (right, down), so it turns round with it and is turned with it; it is in
 * the layer and at the key of the carrier, cut as it is, mirrored, turned and
 * a silhouette as it is. Give it with dgx_ge_scene_actor_child(), right after
 * its carrier.
 */
static inline dgx_ge_item_t dgx_ge_item_child(const dgx_ge_item_t *carrier, const dgx_image_t *image, const uint8_t *map, int dx, int dy)
{
    int32_t x = dx, y = dy;
    dgx_ge_orient_apply(dgx_ge_item_orient(carrier), &x, &y);
    return (dgx_ge_item_t){
        .image = image,
        .map   = map,
        .x     = (int16_t)(carrier->x + x),
        .y     = (int16_t)(carrier->y + y),
        .key   = carrier->key,
        .clip  = carrier->clip,
        .layer = carrier->layer,
        .flags = (uint8_t)(carrier->flags & (DGX_GE_BLIT_FLIP_X | DGX_GE_BLIT_SILHOUETTE | DGX_GE_ITEM_OPEN_SPACE | DGX_GE_ITEM_INSIDE)),
        .color = carrier->color,
        .turn  = carrier->turn,
    };
}

/*
 * A child held at a point of its carrier's picture (a sword in a hand,
 * dgx_ge_pack_point): the child's own point of that name, if its picture has
 * one (where it is held: the hilt), goes to it, else its origin; mirrored and
 * turned with the carrier, as dgx_ge_item_child. carrier_image, image: the numbers of the
 * pictures in the pack. z: the point's, for dgx_ge_scene_actor_child. False
 * when the carrier's picture has no such point: nothing is held in that frame.
 */
static inline bool dgx_ge_item_held(const dgx_ge_pack_t *pack, const dgx_ge_item_t *carrier, int carrier_image, int point, const dgx_image_t *image,
                                    const uint8_t *map, int image_id, dgx_ge_item_t *child, int *z)
{
    dgx_ge_point_t at, grip = {0, 0, 1};
    if (!dgx_ge_pack_point(pack, carrier_image, point, &at)) return false;
    dgx_ge_pack_point(pack, image_id, point, &grip);
    *child = dgx_ge_item_child(carrier, image, map, at.x - grip.x, at.y - grip.y);
    if (z) *z = at.z;
    return true;
}

/*
 * Between the display and the scene: where the frame is on the display, its
 * scale (dgx_ge_frame_scale: pixels a point), the window and the factor of
 * the layer, for a layer far behind moves slower than the window. A touch, a
 * pointer, a marker on the screen.
 */

/* The point of the scene under a pixel of the display, in a layer; false when the pixel is not on the frame. */
bool dgx_ge_scene_point_at(const dgx_ge_scene_t *scene, int layer, int display_x, int display_y, int *x, int *y);

/* The pixel of the display a point of the scene is at, in a layer; it may lie outside the frame. */
void dgx_ge_scene_pixel_at(const dgx_ge_scene_t *scene, int layer, int x, int y, int *display_x, int *display_y);

/* Draw what has changed into the frame only; dgx_ge_frame_present() sends it. */
void dgx_ge_scene_draw(dgx_ge_scene_t *scene);

/* Draw what has changed into the frame and send it to the display. */
static inline void dgx_ge_scene_render(dgx_ge_scene_t *scene)
{
    dgx_ge_scene_draw(scene);
    dgx_ge_frame_present(scene->frame);
}

#ifdef __cplusplus
}
#endif
