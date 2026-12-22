/* The variables of the game of the tests as the scripts of Tcl see them, ::game (tcl_game.tcmd), in the order of their numbers. */
#pragma once

#include <stdint.h>

typedef struct {
    int32_t score, lives, light;
} tcl_game_t;
