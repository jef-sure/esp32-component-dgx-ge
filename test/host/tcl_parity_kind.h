/*
 * The parts of the kind PARITY (tcl_parity.tcl) that test_tcl_parity.c gives the engine by hand: its scripts, events of the
 * pack and params in their order, the values the params start with, its rules of events (event, script or group, script led
 * to + 1, when) with their groups, a bit a script, its pockets and stack.
 */
#pragma once

#include <stdint.h>

static const char *const parity_scripts[] = {
    "stand", "walk", "turned", "fallen", "tints", "tells", "cells", "appears", "gifts", "kept", "timers", "musics", "leaves", "dice", "edges", "asks",
    "keys", "waits", "bag", "hands", "draws", "shoots", "hurries", "arms", "holds", "stows", "throws", "stowed", "thrown", "scores", "strikes",
    "watches", "touches", "soaked", "landed", "dives", "ashore", "drops", "rests", "paths", "steers", "wanders", "senses", "ready", "leaps", "turns",
    "ducks", "paces", "crosses",
};
static const char *const parity_events[]  = {"stop", "hit", "go"};
static const char *const parity_params[]  = {"steps", "hurts"};
static const int32_t     parity_initial[] = {2, 0};
static const uint8_t     parity_rules[]   = {
    0, 1, 1, 1, 0, 2, 1, 2, 0, 24, 27, 0, 0, 34, 36, 0, 0, 37, 39, 0, 0, 39, 1, 0, 0, 43, 47, 0, 0, 44, 47, 0, 0, 47, 44, 1, 1, 24, 26, 0,
    1, 32, 34, 0, 1, 35, 37, 0, 1, 43, 46, 0, 1, 47, 46, 0, 1, 0, 4, 128, 2, 0, 2, 0, 2, 3, 1, 2, 2, 33, 35, 0, 2, 36, 38, 0, 2, 43, 45, 0,
    2, 46, 44, 0,
};
static const uint8_t     parity_groups[]  = {247, 255, 255, 96, 192, 5, 0};

#define PARITY_SCRIPTS 49
#define PARITY_EVENTS 3
#define PARITY_PARAMS 2
#define PARITY_RULES 21
#define PARITY_GROUPS 1
#define PARITY_POCKETS 3
#define PARITY_STACK 3
#define PARITY_EV_STOP 0
#define PARITY_EV_HIT 1
#define PARITY_EV_GO 2
#define PARITY_KIND 7
