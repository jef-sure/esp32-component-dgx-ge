/* A board of jef-sure/boards as test_board.c makes it: its buttons and their names (boards.h's calls of them). */
#pragma once
#include <stdbool.h>
int         board_button_count(void);
const char *board_button_name(int index);
bool        board_button_at(int index, bool *pressed);
