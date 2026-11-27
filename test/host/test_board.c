/*
 * The buttons of a board of jef-sure/boards as the engine's keys (dgx_ge_board.c), over a board of four buttons made
 * here (board_stub/boards.h): a button of a gamepad's name its bit, one of no such name what the game says (or
 * nothing), one that cannot be read nothing; the keys the board has.
 */
#include <stdio.h>
#include <string.h>

#include "boards.h"
#include "check.h"
#include "dgx_ge_board.h"
#include "dgx_ge_input.h"

static const char *names[] = {"left", "a", "BOOT", "start", NULL};
static bool        down[5];

int board_button_count(void)
{
    return 5;
}

const char *board_button_name(int index)
{
    return index >= 0 && index < 5 ? names[index] : NULL;
}

bool board_button_at(int index, bool *pressed)
{
    if (index < 0 || index >= 4) return false; /* the fifth is gone (a line of the Ethernet) */
    *pressed = down[index];
    return true;
}

int main(void)
{
    CHECK(dgx_ge_board_key_set() == (DGX_GE_KEY_LEFT | DGX_GE_KEY_A | DGX_GE_KEY_START));
    CHECK(dgx_ge_board_keys(DGX_GE_KEY_A) == 0);
    down[0] = down[3] = true;
    CHECK(dgx_ge_board_keys(0) == (DGX_GE_KEY_LEFT | DGX_GE_KEY_START));
    down[2] = true; /* BOOT: what the game says, or nothing */
    CHECK(dgx_ge_board_keys(DGX_GE_KEY_B) == (DGX_GE_KEY_LEFT | DGX_GE_KEY_START | DGX_GE_KEY_B));
    CHECK(dgx_ge_board_keys(0) == (DGX_GE_KEY_LEFT | DGX_GE_KEY_START));
    memset(down, 1, sizeof down); /* the fifth, unread, is not held */
    CHECK(dgx_ge_board_keys(0) == (DGX_GE_KEY_LEFT | DGX_GE_KEY_A | DGX_GE_KEY_START));
    CHECK_DONE();
}
