#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "dgx_ge_anim.h"
#include "dgx_ge_cells.h"
#include "dgx_ge_graph.h"
#include "dgx_ge_pockets.h"
#include "dgx_ge_scene.h"
#include "dgx_ge_things.h"
#include "dgx_ge_tiles.h"
#include "dgx_ge_touch.h"

/*
 * The rooms of a map: scenes of one size in cells, that join by the sides of the graph of scenes (dgx_ge_graph.h). A grid
 * of tiles (dgx_ge_tiles.h) knows the cells of one scene; here are those of every room of the map, and what lies beyond
 * the edge of one is found in the next:
 *
 * - the tile and the modifier of every cell of the map, as they are now, 2 bytes a cell; they begin as the data of the
 *   map have them;
 * - the room shown: its grid, the pieces of its tiles as the neighbours make them, laid in the set of a scene; with it, if
 *   the game asks, the bottom row of the room above along the top edge. A cell changed anywhere in the map is drawn anew
 *   if it is seen, and only what looks otherwise is;
 * - the lives of the cells (dgx_ge_cells.h) over the whole map: a gate closes in a room nobody looks at;
 * - what is solid in any room and beyond its edges, for the bodies of the game and for the things of a scene
 *   (dgx_ge_things.h), and where a point beyond the edge is;
 * - a floor gone from under what lay on it: the thing is sent an event;
 * - the commands of scripts that ask of cells: cell at, tile, mod, put, floor; scene shown, beside.
 *
 * A cell is a number: (the number of its room in the map - first) * cols * rows + row * cols + column; -1 beyond the map.
 *
 * Beyond the edge the rooms are found by the sides of the graph, not by any plan of the map, which need not lie flat: the
 * way across comes first, then the way up or down. A corner reached by the second way only (there is no room beside, but
 * one above, and one beside that) is seen there, as it is drawn, but does not stop anybody: for the bodies and the scripts
 * the map ends where the first way does.
 *
 * Nothing of it is in a game that does not call it. Memory: 2 bytes a cell and a bit, 2 bytes a room, and for the room
 * shown about 8 bytes a cell; all of it is taken at the create.
 */
typedef struct {
    uint8_t  tile, mod;
    uint32_t variant;
} dgx_ge_room_cell_t;

/* What stands where the map has no room, by the way to it from the room asked of: [above, level, below][left, within, right]. */
typedef uint8_t dgx_ge_beyond_t[3][3];

typedef struct dgx_ge_rooms dgx_ge_rooms_t;

/*
 * The ground of a scene, for one who asks: the grid of what is solid there, whose every cell is asked of the map as it is
 * now, those beyond the edges too, and the same as a terrain (an actor is taken as its point).
 */
typedef struct {
    const dgx_ge_rooms_t *rooms;
    int                   scene, map, room; /* the room it is in that map, from 0 */
    unsigned              asking;  /* the masks asked for, a bit each (dgx_ge_grid_solid_for); 0: those of the actor that are active, with none every one */
    dgx_ge_grid_t         grid;
    dgx_ge_terrain_t      terrain;
} dgx_ge_ground_t;

struct dgx_ge_rooms {
    /*
     * The game's, set after the create, which clears them all: first before the map, the grid before the lives play or a room
     * is shown; the rest at any time, for what is drawn or asked from then on.
     *
     * How the room is drawn: tileset, maps, layer_of, steps, bottom_up, edge, draw of the grid, and x, y, where the cells of a
     * room begin in its scene; one may give the whole grid with these alone. The tileset may be another one for each map.
     */
    dgx_ge_grid_t   grid;
    uint32_t        strip_skip;      /* the steps the strip of the room above is laid without (skip of a grid) */
    uint8_t         strip_tile;      /* the strip where there is no room above: this tile */
    uint8_t         first;           /* the number in its map of the room the cells begin with */
    uint8_t         empty_tile;      /* the tile that is an empty cell: 0, or one of the set that has nothing in it */
    uint8_t         empty_mod;       /* the modifier a cell gets when it becomes empty */
    dgx_ge_beyond_t solid;           /* what stands beyond the map: for the bodies */
    dgx_ge_beyond_t drawn;           /* and as the edge of a room is drawn */
    int16_t         floor_x, floor_y; /* the point of a cell where its floor is looked for (dgx_ge_rooms_floor): from its top-left */
    unsigned        floor_asking;    /* by which masks, a bit each; 0 every one */
    unsigned        things_asking;   /* what stops the things (dgx_ge_rooms_terrain), as asking of a ground */
    /* The decoration of a room (the variants of its cells) or of the strip along its top, by its number in the map; NULL: none. */
    const uint32_t *(*variants)(int room, bool strip, void *ctx);
    /*
     * A cell beyond the room, as its tiles or those of the strip see it (col, row from the top-left of the room shown),
     * otherwise than the map has it: true, it is as written into cell. NULL, false: as the map has it.
     */
    bool (*seen)(const dgx_ge_rooms_t *rooms, bool strip, int col, int row, dgx_ge_room_cell_t *cell, void *ctx);
    /* What the lives of the cells say (dgx_ge_cells_io_t); NULL: not heard. */
    void (*signal)(dgx_ge_rooms_t *rooms, int cell, int value, uint32_t at_ms, void *ctx);
    void (*sound)(dgx_ge_rooms_t *rooms, int cell, int sound, uint32_t at_ms, void *ctx);
    /* and whatever else but of timers: another that appears (dgx_ge_roamers_said), a cell told (dgx_ge_rooms_said), an event sent */
    void (*said)(dgx_ge_rooms_t *rooms, int cell, dgx_ge_actor_t *life, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx);
    void *ctx; /* of these functions */
    /* its own */
    dgx_ge_body_fn        body_of; /* of an actor (dgx_ge_rooms_touch) */
    void                 *body_ctx;
    dgx_ge_row_fn         row_of; /* the game's, set at any time: the row an actor counts as standing in (contact watch -row), with the ctx given to
                                     dgx_ge_rooms_touch; NULL: the one its y is in. One who has stepped off an edge may still be in the row he left */
    bool (*standing)(const dgx_ge_actor_t *actor, int32_t x, int32_t y, int mask, dgx_ge_standing_t *out, void *ctx);
    dgx_ge_cells_t        lives; /* a game that has timers sets lives.timers */
    dgx_ge_grid_t         strip;
    dgx_ge_ground_t       ground; /* of the things */
    const dgx_ge_graph_t *graph;
    int                   map, scene; /* the scene shown; -1 none */
    int16_t               around[3][3]; /* the rooms round the one shown, from 0; -1 none */
    uint16_t              capacity, count, cols, rows; /* rooms there is place for, rooms of this map; cells of a room */
    bool                  has_strip, changed, anew, lost;
    uint16_t             *shown; /* the cells of the grid and the strip as they are laid, and where */
    uint8_t              *tiles, *mods;
    uint8_t              *gone;    /* a bit a cell: it has lost its floor */
    uint8_t              *marks;   /* of the cells of the room shown and those round it: changed, how */
    int16_t              *scenes;  /* of the rooms of the map; -1 none of that number */
};

/*
 * Rooms of cols x rows cells, so many of them at most in one map; strip: the bottom row of the room above is seen along the
 * top edge of a room. False when there is no memory. The cells are of no map yet (dgx_ge_rooms_map).
 */
bool dgx_ge_rooms_create(dgx_ge_rooms_t *rooms, const dgx_ge_graph_t *graph, int capacity, int cols, int rows, bool strip);
void dgx_ge_rooms_destroy(dgx_ge_rooms_t *rooms);

/* The lives of the cells: of the kinds of a pack, so many at once (dgx_ge_cells_init). False when there is no memory. */
bool dgx_ge_rooms_lives(dgx_ge_rooms_t *rooms, dgx_ge_kinds_t *kinds, int capacity);

/* These are the rooms the scripts ask of; NULL: there are none. */
void dgx_ge_rooms_use(dgx_ge_rooms_t *rooms);

/*
 * The scripts of the actors in these rooms may ask what their masks touch (touch ...): said once, before the grounds are made.
 * body_of: where the body of an actor is, for a game whose actors have other units than points, or are drawn elsewhere than
 * they stand; NULL: their picture, of the pack of the tiles, where they stand.
 */
void dgx_ge_rooms_touch(dgx_ge_rooms_t *rooms, dgx_ge_body_fn body_of, void *ctx);

/*
 * The rooms of a map as they begin: the tiles and the modifiers (NULL: all 0) of its cells by their numbers, copied; every
 * life ended, no room shown. False when the graph has no such map or it has more rooms than there is place for.
 */
bool dgx_ge_rooms_map(dgx_ge_rooms_t *rooms, int map, const uint8_t *tiles, const uint8_t *mods);

/* ---- the cells ---- */

/* The cell at a column and a row of a scene, which may lie in the rooms around it; -1 beyond the map. */
int dgx_ge_rooms_at(const dgx_ge_rooms_t *rooms, int scene, int col, int row);

static inline bool dgx_ge_rooms_has(const dgx_ge_rooms_t *rooms, int cell)
{
    return cell >= 0 && cell < rooms->count * rooms->cols * rooms->rows;
}

/* The tile and the modifier of a cell, 0 beyond the map. */
static inline int dgx_ge_rooms_tile(const dgx_ge_rooms_t *rooms, int cell)
{
    return dgx_ge_rooms_has(rooms, cell) ? rooms->tiles[cell] : 0;
}

static inline int dgx_ge_rooms_mod(const dgx_ge_rooms_t *rooms, int cell)
{
    return dgx_ge_rooms_has(rooms, cell) ? rooms->mods[cell] : 0;
}

/* The scene a cell is in, and where in it; -1 beyond the map. */
int dgx_ge_rooms_scene(const dgx_ge_rooms_t *rooms, int cell, int *col, int *row);

/* The scene of a room by its number in the map, as scripts name it; -1 there is none. And back, -1: the scene is not of this map. */
int dgx_ge_rooms_numbered(const dgx_ge_rooms_t *rooms, int number);
int dgx_ge_rooms_number(const dgx_ge_rooms_t *rooms, int scene);

/* Another tile and modifier put into a cell, not by its life: a life of another tile's ends there. */
void dgx_ge_rooms_put(dgx_ge_rooms_t *rooms, int cell, int tile, int mod);

/* Is there a floor in a cell: at floor_x, floor_y of it something solid to floor_asking, facing up? */
bool dgx_ge_rooms_floor(const dgx_ge_rooms_t *rooms, int cell);

/* ---- what is solid ---- */

/* The ground of a scene into g, for the masks asking (0: as said there); good as long as the rooms are. g is not moved: its terrain leads to it. */
void dgx_ge_rooms_ground(const dgx_ge_rooms_t *rooms, dgx_ge_ground_t *g, int scene, unsigned asking);

/*
 * For the things of a scene, whose ctx is then the rooms: things.terrain, things.leaves. A game whose own functions of the
 * things (judge, taken) want another ctx calls these two from functions of its own. A thing past the edge is in the room
 * the point of it is in; where the map has none it is lost.
 */
const dgx_ge_terrain_t *dgx_ge_rooms_terrain(int scene, void *rooms);
bool dgx_ge_rooms_leaves(int *scene, int x, int y, int *dx, int *dy, void *rooms);

/*
 * The cells that have lost their floor since the last call: what lies there with nothing solid under it now is sent an
 * event, in whichever room that is (dgx_ge_things_ground_gone), and what it does then is its script's: falls and lies a floor
 * below, or is gone. What it says goes to say.
 */
void dgx_ge_rooms_fall(dgx_ge_rooms_t *rooms, dgx_ge_things_t *things, int event, uint32_t now_ms, dgx_ge_anim_say_fn say, void *ctx);

/* ---- the room shown ---- */

/*
 * A scene of the map is shown: its cells are laid as the set of the scene, which the game has emptied (dgx_ge_scene_reset).
 * False when the pieces did not all fit, or there is no such scene in the map.
 */
bool dgx_ge_rooms_show(dgx_ge_rooms_t *rooms, int scene, dgx_ge_scene_t *into);

/*
 * What has changed since is drawn anew, once a frame: the pieces that look otherwise. When a cell has more or fewer of them
 * the whole set is laid again (what the game adds to the set itself it adds in the draw of the grid). False when they did not
 * all fit. now_ms: the time of the tiles whose pictures go round.
 */
bool dgx_ge_rooms_draw(dgx_ge_rooms_t *rooms, dgx_ge_scene_t *into, uint32_t now_ms);

/* ---- the lives ---- */

/*
 * The lives on to now. It does not catch up by itself: a game of ticks calls it once a tick, what it does before and after it
 * in its own order. An event told to a cell before is played in this call, one told after in the next.
 */
void dgx_ge_rooms_play(dgx_ge_rooms_t *rooms, uint32_t now_ms);

/* An event for the life of a cell, its first own param given a value first; false: its tile has none, or there is no place for one more. */
bool dgx_ge_rooms_tell(dgx_ge_rooms_t *rooms, int cell, int event, int32_t value, uint32_t now_ms);

/* What a script says to a cell (cell tell), done here at that moment; false for anything else said, which is the game's. */
bool dgx_ge_rooms_said(dgx_ge_rooms_t *rooms, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms);

/* The kind of the life of a cell, for links and timers (dgx_ge_links_fire, dgx_ge_cells_timer); ctx is the rooms. */
uint16_t dgx_ge_rooms_life_of(uint16_t cell, void *rooms);

/* ---- the save ---- */

/*
 * The cells as they are (a chunk ROOM) and back, into the same map; the lives are saved by themselves (dgx_ge_cells_save of
 * rooms.lives). A game that saves only where a map begins need not save them. Refused, nothing changed: another map, another
 * count of cells, a tile the set has not. Then the game shows its scene anew. The check alone changes nothing (not even l).
 */
struct dgx_ge_save;
struct dgx_ge_load;
void dgx_ge_rooms_save(const dgx_ge_rooms_t *rooms, struct dgx_ge_save *s);
bool dgx_ge_rooms_load(dgx_ge_rooms_t *rooms, struct dgx_ge_load *l);
bool dgx_ge_rooms_load_check(const dgx_ge_rooms_t *rooms, const struct dgx_ge_load *l);

#ifdef __cplusplus
}
#endif
