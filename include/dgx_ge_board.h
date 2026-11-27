#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/*
 * The buttons of a board of jef-sure/boards as the engine's keys (dgx_ge_input.h): a button of a gamepad's name (up,
 * left, a, start…: board_button_name, on the computer its keys) is its bit (dgx_ge_key_named). Compiled with the touch
 * of the display, by the game's main (dgx_ge_di.cmake), when the game has jef-sure/boards; a game of its own hardware
 * reads its buttons itself.
 */

/* The keys held now: those of the buttons of names; a button of no such name (BOOT) gives unnamed (0: nothing). */
uint32_t dgx_ge_board_keys(uint32_t unnamed);

/* The keys the board has buttons for, of names (0: none: a game of buttons wants its pad on the display). */
uint32_t dgx_ge_board_key_set(void);

#ifdef __cplusplus
}
#endif
