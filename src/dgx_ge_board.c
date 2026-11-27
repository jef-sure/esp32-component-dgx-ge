/*
 * The buttons of a board of jef-sure/boards as the engine's keys (dgx_ge_board.h). Compiled by the game's main with the
 * touch of the display (dgx_ge_di.cmake); nothing when the game has no jef-sure/boards.
 */
#if __has_include("boards.h")
#include <stdbool.h>

#include "boards.h"
#include "dgx_ge_board.h"
#include "dgx_ge_input.h"

uint32_t dgx_ge_board_keys(uint32_t unnamed)
{
    uint32_t held = 0;
    for (int i = 0; i < board_button_count(); ++i) {
        bool down = false;
        if (!board_button_at(i, &down) || !down) continue;
        const uint32_t key = dgx_ge_key_named(board_button_name(i));
        held |= key ? key : unnamed;
    }
    return held;
}

uint32_t dgx_ge_board_key_set(void)
{
    uint32_t keys = 0;
    for (int i = 0; i < board_button_count(); ++i) keys |= dgx_ge_key_named(board_button_name(i));
    return keys;
}
#endif
