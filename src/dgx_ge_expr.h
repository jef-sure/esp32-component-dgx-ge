#pragma once

/*
 * Expressions of the blobs of the engine, made by the assembler of
 * animations (tools/dgx_ge_anim.py, Expr): its length u8, then steps for a
 * stack of floats (a whole number exact up to 2^24: a param past it is
 * rounded, as a float rounds it): NUM f32, PARAM u8, T, the operators + - * / and NEG, MIN
 * MAX ABS SIN COS SQRT EXP, VX VY, the comparisons LT LE GT GE EQ NE and AND
 * OR NOT (1 or 0), NOW (the moment of the step, seconds of the clock of the
 * game), COUNT u16 kind (how many of a kind the actor has in its pockets),
 * AMOUNT (how many the actor itself is: a stack lying), MOD AND OR of
 * whole numbers (% & |), RND (rnd(n): the dice of the game, 0..n), TIMER
 * u8 name (timer(name): milliseconds from the start of a timer of the game,
 * dgx_ge_timers.h; -1 when none such is going), COND (c ? a : b: of the three
 * on the stack, a where c is not 0, else b), X Y (where the actor is: points of the scene),
 * and FIELD u8 word, u8 first bit, u8 bits:
 * a field of a word of 32 bits given by the caller (of a cell of tiles: its
 * modifier, its variant), exact. SMOOTH: smoothstep of 0..1.
 *
 * Bits of whole numbers (int32 from the stack, a negative one in two's
 * complement): XOR, BITS (how many ones), BIT (2^n; n outside 0..30: 0),
 * BITFIELD (x, first, count: (x >> first) & (2^count - 1); first outside
 * 0..31 or count <= 0: 0, count >= 32: all from first). TABLE u16: a table
 * of the animation at that offset of its tables (u16 length, int16 values),
 * read at the whole part of the index on the stack; outside: 0. ITS u8:
 * of the one a sense found (dgx_ge_expr_its): its param k, or below
 * ITS_VX and on: its velocity, picture, script, mirror (flip), a cell's
 * tile, modifier, number, its turn (degrees); 0 when nothing is found or it has none. GAME u8: the
 * game's answer to its question of that number, asked by who (dgx_ge_expr_ask; none: 0).
 * AXIS u8: an axis of the pad of the input the game gave (dgx_ge_expr_input:
 * DGX_GE_AXIS_*), -1..1 (a trigger 0..1); no input, no such axis: 0.
 * MUSIC: the music the game's output plays now (dgx_ge_expr_sound), -1 none.
 * VAR u8: a variable of the game by its number (game_var.<name>: dgx_ge_game_vars), as it is now; none such: 0.
 * ROTATION: the turn of the actor whose expression it is, degrees clockwise (0, 90, 180, 270; no actor: 0).
 * KEY u8: a button of the input the game gave (dgx_ge_expr_input; in dgx_ge_actor_control, the one given there), 1 or
 * 0: bits 0-4 the button, its bit's number of DGX_GE_KEY_* (KEY_FWD, KEY_BACK: the arrow forward, back, by the way the
 * actor faces; KEY_TAP: the pointer, a finger on the display), bits 5-6 how (KEY_HELD held now, KEY_FRESH held and not
 * used by a move, KEY_PRESSED went down since the last look; the pointer: down, down, went down); no input: 0.
 * IMAGE: the picture the actor whose expression it is shows now (-1 none; no actor: -1).
 * IN u16: 1 when the number on the stack is one of a table of the animation (at that offset of its tables), else 0.
 *
 * and, or and c ? a : b are lazy, as in C: the part not needed is jumped
 * over, never worked out (it matters to rnd, the one that changes
 * anything: the dice). a and b: a, AND_THEN u8 skip (a 0: 0 stays, jump
 * so many bytes; else a goes), b, TRUTH (1 or 0); a or b: the same with
 * OR_ELSE (a not 0: 1 stays, jump); c ? a : b: c, IF_NOT u8 skip (c taken;
 * 0: jump to b), a, JUMP u8 skip (over b), b. AND, OR, COND (all worked
 * out) are of blobs made before; the assembler writes them no more.
 * Inside the engine only.
 */
#include <stdint.h>

#include "dgx_ge_anim.h"
#include "dgx_ge_game.h"

enum { E_NUM = 1, E_PARAM, E_T, E_ADD, E_SUB, E_MUL, E_DIV, E_NEG, E_MIN, E_MAX, E_ABS, E_SIN, E_COS, E_SQRT, E_EXP, E_VX, E_VY, E_FIELD,
       E_LT, E_LE, E_GT, E_GE, E_EQ, E_NE, E_AND, E_OR, E_NOT, E_NOW, E_COUNT, E_AMOUNT,
       E_MOD, E_BAND, E_BOR, E_RND, E_TIMER, E_COND, E_X, E_Y, E_SMOOTH,
       E_XOR, E_BITS, E_BIT, E_BITFIELD, E_TABLE, E_ITS, E_GAME,
       E_AND_THEN, E_OR_ELSE, E_TRUTH, E_IF_NOT, E_JUMP, E_AXIS, E_MUSIC, E_VAR, E_ROTATION, E_KEY, E_IMAGE, E_IN };

/* KEY: the arrow forward and back, by the way the actor faces; how the button is read (bits 5-6). */
enum { KEY_TAP = 29, KEY_FWD = 30, KEY_BACK = 31 };
enum { KEY_HELD = 0, KEY_FRESH = 1, KEY_PRESSED = 2 };

/* What ITS reads beyond the params of the one found. */
enum { ITS_VX = 0xF0, ITS_VY, ITS_IMAGE, ITS_SCRIPT, ITS_FLIP, ITS_TILE, ITS_MOD, ITS_CELL, ITS_ROTATION };

/*
 * The one a sense found, for its. while its expression is worked out, or the method of a kind of Tcl a sense calls; NULL
 * otherwise, and in the method that takes what is found when nobody is.
 */
typedef struct {
    const int32_t *params;
    int            count;
    float          vx, vy; /* points a second, x forward of the one looking */
    int            image, script, flip, tile, mod, cell;
    int            rotation; /* its turn, degrees clockwise */
#if DGX_GE_TCL
    const dgx_ge_actor_t *actor; /* the actor it is, whose kind names its params: NULL none */
    bool                  is_cell;
    bool                  of_any; /* looked for as one of any kind */
#endif
} dgx_ge_its_t;
extern const dgx_ge_its_t *dgx_ge_expr_its;

/* How many of a kind (a blob of the pack) one has: count(KIND); kind 0xFFFF: how many it is itself (amount). */
typedef int (*dgx_ge_expr_count_fn)(const dgx_ge_actor_t *who, unsigned kind);

/*
 * What an expression reads beside its code: its params, words (NULL: none), the tables of its animation (NULL: none),
 * the time t, a velocity vx, vy, a place x, y, the moment now (ms), counts of kinds (NULL: 0), the actor whose expression
 * it is (NULL: none; who asks game.<name>). Made once by whoever
 * works out several expressions of one owner (the pieces of a cell, a path's four): a call takes a pointer, not
 * fifteen numbers (past the sixth, a number of a call goes through the stack of an Xtensa).
 */
typedef struct {
    const int32_t       *params;
    int                  param_count;
    const uint32_t      *words;
    int                  word_count;
    const uint8_t       *tables;
    uint32_t             tables_size;
    float                t, vx, vy, x, y;
    uint32_t             now_ms;
    dgx_ge_expr_count_fn count;
    const dgx_ge_actor_t *who;
} dgx_ge_expr_ctx_t;

/* The arrow forward of an actor as it faces now in the scene (DGX_GE_KEY_*), or back; NULL: 0. */
uint32_t dgx_ge_expr_arrow(const dgx_ge_actor_t *who, bool back);

/*
 * What the steps RND, KEY, AXIS, TIMER and MUSIC answer, for the commands of Tcl too. The next number of the dice of the
 * game, 0..n; n 0 casts them as any other, below 0 (or with no dice given) they stay, and the answer is 0.
 */
int32_t dgx_ge_expr_rnd(int32_t n);

/* A button by the code of KEY (0..31, how in bits 5-6), fwd and back by the way who faces: 1 or 0. */
float dgx_ge_expr_key(unsigned code, const dgx_ge_actor_t *who);

/* An axis of the pad, DGX_GE_AXIS_*: -1..1, a trigger 0..1. */
float dgx_ge_expr_axis(unsigned axis);

/* Milliseconds from the start of a timer of the game to a moment, that of the step which asks; -1 when none such goes. */
int32_t dgx_ge_expr_timer(unsigned name, uint32_t at_ms);

/* The music playing, -1 none. */
int32_t dgx_ge_expr_music(void);

/* The value of an expression at p, of what c gives; 0 when it is broken. */
float dgx_ge_expr_eval(const uint8_t *p, const dgx_ge_expr_ctx_t *c);
