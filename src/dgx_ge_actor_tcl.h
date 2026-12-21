/*
 * The header the descriptions of the actor's commands (the .tcmd files of src/tcl) name in their include line, which the headers
 * dgx_tclc -H makes include in turn: the actor's type and the engine's header that declares it.
 * Copyright (c) 2026 Anton Petrusevich
 *     Author: Anton Petrusevich
 */
#pragma once

#include "dgx_ge_anim.h"

typedef struct dgx_ge_actor dgx_ge_actor_t;

#if DGX_GE_TCL
/*
 * For the commands of src/dgx_ge_tcl.c, at a frame: the next event at once waiting taken, in turn, where the script
 * this one leads to ends the step; true when the actor is in a new script (whose method runs from its start).
 */
bool dgx_ge_actor_tcl_take_now(dgx_ge_actor_t *a);
#endif
