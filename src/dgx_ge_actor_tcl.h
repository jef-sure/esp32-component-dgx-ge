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

/* A transition waiting taken: at the end of the script (goto) any, at a branch point one for it; true when taken. */
bool dgx_ge_actor_tcl_take_pending(dgx_ge_actor_t *a, bool at_end);

/* Into a script at the moment of the step, as an event would lead there (goto to a script). */
void dgx_ge_actor_tcl_enter(dgx_ge_actor_t *a, int script);

/*
 * At a hold: a transition waiting for the end taken, or else the first event at once waiting that the script it is in
 * answers, at any time of the rule; true when it is in a new script.
 */
bool dgx_ge_actor_tcl_hold(dgx_ge_actor_t *a);

/*
 * What the step says, told to the one that hears it (the say of the step), at the moment of the step; true when an
 * event at once its answer gave leads into a new script, whose method runs from here instead of the rest of this one.
 */
bool dgx_ge_actor_tcl_say(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value);

/* A param of the actor set at the moment of the step: the game told of a change, unless the step is a rehearsal. */
void dgx_ge_actor_tcl_param_set(dgx_ge_actor_t *a, int param, int32_t value);

/* Turned by so many degrees (to the nearest multiple of 90, a half away from zero), from where it faces, or with `to` from none. */
void dgx_ge_actor_tcl_rotate(dgx_ge_actor_t *a, float degrees, bool to);

/* Its velocity, or with `accel` its acceleration, set in points a second along its own axes (x forward); a path ends. */
void dgx_ge_actor_tcl_move_by(dgx_ge_actor_t *a, float x, float y, bool accel);
#endif
