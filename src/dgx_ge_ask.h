#pragma once

/*
 * What scripts and dialogs ask the game and the engine: the dice, the buttons and the axes of the input the game gave, a
 * timer, the music playing, and the one a sense has found (its.). Inside the engine only: the commands of
 * src/tcl/dgx_ge_actor.tcmd answer by these. What the game points at its own is in dgx_ge_anim.h (dgx_ge_dice,
 * dgx_ge_expr_input, dgx_ge_expr_ask, dgx_ge_expr_sound) and dgx_ge_game.h (dgx_ge_game_vars).
 */
#include <stdint.h>

#include "dgx_ge_anim.h"
#include "dgx_ge_game.h"
#include "dgx_ge_touch.h"

/*
 * A button by its code: bits 0-4 the bit's number of DGX_GE_KEY_*, or the pointer, the arrow forward and back by the way
 * the actor faces; bits 5-6 how it is read: held now, held and not used by a move, went down since the last look (the
 * pointer: down, down, went down).
 */
enum { KEY_TAP = 29, KEY_FWD = 30, KEY_BACK = 31 };
enum { KEY_HELD = 0, KEY_FRESH = 1, KEY_PRESSED = 2 };

/*
 * The one a sense found, for its. while a method the sense calls runs; NULL otherwise, and in the method that takes what
 * is found when nobody is.
 */
typedef struct {
    const int32_t *params;
    int            count;
    float          vx, vy; /* points a second, x forward of the one looking */
    int            image, script, flip, tile, mod, cell;
    int            rotation; /* its turn, degrees clockwise */
    const dgx_ge_actor_t *actor; /* the actor it is, whose kind names its params: NULL none */
    bool                  is_cell;
    bool                  of_any; /* looked for as one of any kind */
} dgx_ge_its_t;
extern const dgx_ge_its_t *dgx_ge_ask_its;

/*
 * The rooms the scripts ask of (dgx_ge_rooms_use): what is asked, with up to three numbers; asks NULL, there are none. So the
 * commands do not bring the rooms into a game that has none.
 */
typedef enum {
    DGX_GE_ASK_CELL_AT,
    DGX_GE_ASK_CELL_TILE,
    DGX_GE_ASK_CELL_MOD,
    DGX_GE_ASK_CELL_PUT,
    DGX_GE_ASK_CELL_FLOOR,
    DGX_GE_ASK_SCENE_SHOWN,
    DGX_GE_ASK_SCENE_BESIDE,
    DGX_GE_ASK_SCENE_NUMBER,   /* of a scene of the graph: the number of its room; -1 */
    DGX_GE_ASK_SCENE_NUMBERED, /* and back */
    DGX_GE_ASK_CELL_SCENE,     /* the scene of the graph a cell is in; -1 */
} dgx_ge_ask_rooms_t;
typedef struct {
    int32_t (*asks)(void *ctx, dgx_ge_ask_rooms_t what, int32_t a, int32_t b, int32_t c);
    void *ctx;
} dgx_ge_ask_rooms_of_t;
extern dgx_ge_ask_rooms_of_t dgx_ge_ask_rooms;

/* What the masks of an actor touch (dgx_ge_touch_use); NULL, the game has not asked for it. The same way, for the same cause. */
typedef enum { DGX_GE_ASK_EDGE_LEFT, DGX_GE_ASK_EDGE_RIGHT, DGX_GE_ASK_EDGE_TOP, DGX_GE_ASK_EDGE_BOTTOM } dgx_ge_ask_edge_t;
#define DGX_GE_ASK_EDGES 4
typedef enum {
    DGX_GE_ASK_TOUCHED_COLUMN,
    DGX_GE_ASK_TOUCHED_ROW,
    DGX_GE_ASK_TOUCHED_CELL,
    DGX_GE_ASK_TOUCHED_TILE,
    DGX_GE_ASK_TOUCHED_SIDE, /* one DGX_GE_TOUCH_* */
    DGX_GE_ASK_TOUCHED_AT,   /* and on: the edges of where the mask touches, then those of the body touched */
} dgx_ge_ask_touched_t;
/* The tiles alone that count (-only), by their numbers, or all but these (-except); count 0: every one. */
typedef struct {
    uint8_t  count;
    bool     except;
    uint16_t tiles[DGX_GE_ONLY_TILES];
} dgx_ge_only_t;
typedef struct {
    int (*look)(const dgx_ge_actor_t *actor, int mask, unsigned sides, int reach, int32_t dx, int32_t dy); /* sides DGX_GE_TOUCH_*; dx, dy of its axes */
    int (*touches)(const dgx_ge_actor_t *actor);                                                            /* of the last look; -1, it was another's */
    int32_t (*get)(int i, dgx_ge_ask_touched_t what);                                                       /* i below that */
    int32_t (*mask_edge)(const dgx_ge_actor_t *actor, int mask, dgx_ge_ask_edge_t edge);                    /* -32768 it has no such mask now */
    /* the points between the mask and the nearest solid on these sides; 0 it touches it, -1 none within reach */
    int32_t (*gap)(const dgx_ge_actor_t *actor, int mask, unsigned sides, int reach, int32_t dx, int32_t dy, const dgx_ge_only_t *only);
    /* points to the right (left below 0) out of what the mask is in, by way -1 left, 1 right, 0 the nearer; 0 in none, or no way within so many */
    int32_t (*out)(const dgx_ge_actor_t *actor, int mask, int way, int most, const dgx_ge_only_t *only);
    /* the sides (DGX_GE_TOUCH_*) a mask of the actor put at x, y (1/256 of a point) touches such tiles on; row: of the row it stands in alone */
    unsigned (*sides)(const dgx_ge_actor_t *actor, int32_t x, int32_t y, int mask, int reach, uint8_t only, bool row);
    /* the number of a list of tiles for it, from now on: 0 of every one; -1, there is no place for one more */
    int (*keep)(const dgx_ge_only_t *only);
} dgx_ge_ask_touch_t;
extern const dgx_ge_ask_touch_t *dgx_ge_ask_touch;

/* The lives of cells being played now, the innermost first: the actor each is for the time, and its cell (cell here). */
typedef struct dgx_ge_ask_life {
    const dgx_ge_actor_t         *actor;
    int                           cell;
    const struct dgx_ge_ask_life *outer;
} dgx_ge_ask_life_t;
extern const dgx_ge_ask_life_t *dgx_ge_ask_lives;

/* The arrow forward of an actor as it faces now in the scene (DGX_GE_KEY_*), or back; NULL: 0. */
uint32_t dgx_ge_ask_arrow(const dgx_ge_actor_t *who, bool back);

/* The next number of the dice of the game, 0..n; n 0 casts them as any other, below 0 (or with no dice given) they stay, and the answer is 0. */
int32_t dgx_ge_ask_rnd(int32_t n);

/* Is a button down, by its code, fwd and back by the way who faces; no input: no. */
bool dgx_ge_ask_key(unsigned code, const dgx_ge_actor_t *who);

/* An axis of the pad, DGX_GE_AXIS_*: -1..1, a trigger 0..1; no input, no such axis: 0. */
float dgx_ge_ask_axis(unsigned axis);

/* Milliseconds from the start of a timer of the game to a moment, that of the step which asks; -1 when none such goes. */
int32_t dgx_ge_ask_timer(unsigned name, uint32_t at_ms);

/* The music playing, -1 none. */
int32_t dgx_ge_ask_music(void);
