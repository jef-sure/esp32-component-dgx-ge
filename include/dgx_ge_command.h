#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "dgx_ge_anim.h"
#include "dgx_tcl.h"

/*
 * For the commands of a game's own in C, beside those of the engine (dgx_ge_scripts_load). Their description, a file .tcmd,
 * may take the words of the engine's commands, event, talk, image, kind, mask, point, exit, style, timer, music, who, by
 * the names the scripts write; a misspelt one stops the build:
 *
 *     prefix game_
 *     command person strike {who enum kid guard} {e event}
 *
 * C gets a number, int32_t. Those of an event and of a question (game) are of the file of the script, the rest of the pack.
 *
 *     dgx_tcl_status_t game_person_strike(dgx_tcl_call_t *call, game_who_t who, int32_t e)
 *     {
 *         int32_t          event;
 *         dgx_tcl_status_t end;
 *         if (!dgx_ge_command_step(call, "person strike", &end)) return end;
 *         if (!dgx_ge_command_event(call, "person strike", e, &event)) return DGX_TCL_ERROR;
 *         dgx_ge_actor_event(people[who], event, dgx_ge_command_moment(call), say, NULL);
 *         return DGX_TCL_OK;
 *     }
 *
 * The header of such a description is made with those of the engine beside it: dgx_tcl_commands() of ESP-IDF does it, by
 * hand it is dgx_tclc -H game.tcmd -c <engine>/src/tcl/dgx_ge_actor.tcmd -c ...
 */

/*
 * The beginning of a command that does something, before it looks at anything: true, go on; false, it returns *end. Only a
 * step of a script may do such a thing: with no actor, in a dialog and in a method the engine calls for its answer (the
 * rules of keys, a condition of sense, a formula of a path) it is an error of Tcl. What the script has changed, params and
 * variables, is told to the game first; when an event of its answer leads into another script, the command is not done.
 * A command that only asks needs none of it.
 */
bool dgx_ge_command_step(dgx_tcl_call_t *call, const char *name, dgx_tcl_status_t *end);

/*
 * A word of the kind event as the command `name` got it: true and the event by its number in the pack, as
 * dgx_ge_actor_event takes it; -1, a default for none, stays -1. False, the error of Tcl set, when the kind of the actor
 * has no such event, or no actor runs the script.
 */
bool dgx_ge_command_event(dgx_tcl_call_t *call, const char *name, int32_t word, int32_t *event);

/*
 * The actor whose script calls the command; NULL: none, or a dialog. An event the command sends to it is taken at the next
 * frame of its script, as one sent from what it says.
 */
dgx_ge_actor_t *dgx_ge_command_actor(const dgx_tcl_call_t *call);

/* The moment it calls it at, that of the step, or of the tick in the rules of keys: that of the events it sends. 0 with no actor. */
uint32_t dgx_ge_command_moment(const dgx_tcl_call_t *call);

#ifdef __cplusplus
}
#endif
