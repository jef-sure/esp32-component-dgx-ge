#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "dgx_ge_anim.h"
#include "dgx_ge_mask.h"
#include "dgx_ge_tiles.h"

/*
 * What the masks of an actor touch, asked by its script: touch look, get, mask, gap, out. A script then rules by itself what
 * it does at a wall, at the edge of a floor, under a ceiling; here is only what is there. The bodies of the tiles are looked
 * at (bodies of a tile of Pack.add_tileset), not other actors.
 *
 * The questions are answered by the terrain of the actor (standing of dgx_ge_terrain_t), which says where he stands: in what
 * grid, by what picture, at what point. The rooms of a map and a crowd give it themselves when a game asks for it
 * (dgx_ge_rooms_touch, dgx_ge_crowd_touch); one with a grid of its own, dgx_ge_grid_standing.
 * Nothing of this is in a game that does not ask: there the commands are an error of the script.
 *
 * Memory, for the whole game, about 640 bytes: the touches of the last look, DGX_GE_TOUCHES of them, and the lists of tiles
 * that contact watch -only and -except have been given, DGX_GE_ONLY_LISTS different ones, each kept once, for good.
 */
#define DGX_GE_TOUCHES    12 /* kept of one look; the rest are dropped, and the log says so once */
#define DGX_GE_ONLY_LISTS 16
#define DGX_GE_ONLY_TILES 8 /* in one */

/*
 * The body of an actor put at x, y (1/256 of a point), for a mask of it: the pack, the picture, where its origin stands and
 * its orientation (active is set by the engine). False: it has none now.
 */
typedef bool (*dgx_ge_body_fn)(const dgx_ge_actor_t *actor, int32_t x, int32_t y, int mask, dgx_ge_body_t *body, void *ctx);

/* The row of cells an actor put at x, y counts as standing in, for contact watch -row. */
typedef int (*dgx_ge_row_fn)(const dgx_ge_actor_t *actor, int32_t x, int32_t y, void *ctx);

/* Where an actor stands among what is solid. */
typedef struct dgx_ge_standing {
    const dgx_ge_grid_t *grid;
    dgx_ge_body_t        body;
    dgx_ge_row_fn        row; /* ctx of the terrain; NULL: the row its y is in */
    int (*cell)(int col, int row, void *ctx); /* the number of a cell of the grid, -1 none; ctx of the terrain. NULL: row * cols + col of the grid */
} dgx_ge_standing_t;

/* The body of an actor as it is drawn by dgx_ge_scene_actor: its picture, of this pack, at x, y. False: no picture yet. */
bool dgx_ge_actor_body(const dgx_ge_actor_t *actor, const dgx_ge_pack_t *pack, int32_t x, int32_t y, dgx_ge_body_t *body);

/*
 * The standing of a terrain whose ctx is a grid (as of dgx_ge_grid_touches): the actor by its picture, of the pack of the
 * tiles, where it stands. A game with a grid of its own gives it beside the others and calls dgx_ge_touch_use() once;
 * it needs no sides of its own then, the masks are watched by it too.
 */
bool dgx_ge_grid_standing(const dgx_ge_actor_t *actor, int32_t x, int32_t y, int mask, dgx_ge_standing_t *out, void *ctx);

/* The scripts of this game may ask: for one that gives the standing of a terrain itself. */
void dgx_ge_touch_use(void);

#ifdef __cplusplus
}
#endif
