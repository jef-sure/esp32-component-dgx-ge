#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * The ticks of a game that goes by them: every one is played, at its own moment, however the game is called.
 *
 * - The loop of the board calls dgx_ge_ticks_frame as often as it likes. Between two ticks nothing is played. A call that
 *   comes late (a room drawn anew took longer than a tick) plays the ticks missed one by one, and only the last of them is
 *   to be seen: what the game looks at once a tick (the floor under one's feet, a wall) is looked at after every step, and
 *   the game goes the same on a fast board and on a slow one.
 * - There are two clocks. That of the world is what everything of the game lives by. While a dialog that stops the game is
 *   open (stands) it stands, and that of the dialog goes on ahead of it; else they are one.
 *
 * What a tick does, and in which order, is the game's. A game that steps by the milliseconds that passed needs none of this.
 */
typedef struct dgx_ge_ticks dgx_ge_ticks_t;
struct dgx_ge_ticks {
    /* the game's, set before the first call; the rest is 0 */
    uint32_t period_ms; /* a tick every so many ms */
    void (*tick)(const dgx_ge_ticks_t *ticks, uint32_t now_ms, bool seen, void *ctx); /* a tick: the moment of the world; seen: to be drawn */
    bool (*stands)(void *ctx); /* asked as a tick begins: does the world stand? (dgx_ge_talk_pauses); NULL: never */
    void *ctx;                 /* of these functions */
    /* its own, for the game to read */
    bool     begun, playing;
    bool     standing; /* the world stood in the last tick */
    uint32_t next_ms;  /* when the next tick is, by the clock of the calls */
    uint32_t real_ms;  /* the last tick by that clock */
    uint32_t world_ms; /* by the clock of the world */
    uint32_t talk_ms;  /* and by that of the dialogs */
    uint32_t stood_ms; /* for how long the world has stood in all: real_ms - world_ms */
};

/* The first tick is at this moment, with the next call; not called, it is at the first call. Both clocks begin with it. */
void dgx_ge_ticks_begin(dgx_ge_ticks_t *ticks, uint32_t now_ms);

/* On to now: the ticks that have come, one by one, the last of them seen. False when there was none. In a tick: nothing. */
bool dgx_ge_ticks_frame(dgx_ge_ticks_t *ticks, uint32_t now_ms);

#ifdef __cplusplus
}
#endif
