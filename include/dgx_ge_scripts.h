#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "dgx_ge_anim.h"
#include "dgx_ge_game.h"
#include "dgx_ge_pack.h"

/*
 * The scripts of a pack whose kinds are written in Tcl (dgx_ge_pack.py, Pack.add_kinds): one module for all of them, the
 * blob SCRIPTS, that DGX's interpreter runs. A game opens it by one call once it has the pack and its variables, and
 * gives it to its kinds:
 *
 *     dgx_ge_vars_open(&vars, blob, size);                                          the blob VARIABLES
 *     dgx_ge_game_vars = &vars;                                                     as for scripts of .anim
 *     dgx_ge_scripts_open(&scripts, &pack, GAME_BLOB_SCRIPTS, 48 * 1024, &vars);
 *     dgx_ge_kinds_init(&kinds, &pack, 16);
 *     kinds.scripts = &scripts;                                                     before the first kind is asked for
 *
 * From then on dgx_ge_kind gives the kinds of both languages alike, and the actors of them live side by side.
 *
 * Nothing of the pack is copied: the module, the blobs of the kinds and the names of the variables are read where they lie.
 * So the pack stays where it is while the scripts are open, at an address divisible by 4 (dgx_ge_embed_pack puts it at
 * one). The kinds point into dgx_ge_scripts_t: it stays where it is, neither copied nor moved, while a kind of its lives.
 *
 * The heap: what the interpreter holds for the module, its variables and the scripts that run, and beside it the record of
 * the interpreter itself and 12 bytes a variable of the game.
 */
#if DGX_GE_TCL
typedef struct dgx_ge_scripts {
    struct dgx_tcl_t    *tcl;  /* the interpreter that runs them: its own, or the game's */
    dgx_tcl_unit_t       unit; /* their module in it */
    const dgx_ge_pack_t *pack;
    /* the rest is its own */
    struct dgx_ge_scripts_tcl *own;         /* its own interpreter; NULL: the game's */
    const uint8_t             *param_names; /* the blob PARAM_NAMES, checked; NULL none */
} dgx_ge_scripts_t;

/*
 * The scripts of a pack (its blob <PREFIX>_BLOB_SCRIPTS) in an interpreter of their own, that takes no more than memory
 * bytes of the heap (0: no limit); vars: the game's variables, which the scripts name $::game(<name>), open already, or
 * NULL when the pack has none. The errors of the scripts go to the log; what they print with puts goes nowhere (a game
 * that wants it sets up an interpreter itself: dgx_ge_scripts_load).
 *
 * The top of the files, what is outside their classes and procedures, is run here, once and to its end.
 *
 * False, with the cause in the log and nothing left open: no such blob, a pack at an address not divisible by 4, a module
 * that is damaged or calls a command the firmware has not, a pack with variables and no vars, or vars of another number of
 * them, or without their names (of a pack made before kinds of Tcl), an error at the top of the files, or a top that waits
 * or never ends, a damaged blob PARAM_NAMES, no memory. Of the variables only their number is compared: as many of
 * another pack are taken.
 *
 * vars stays open and where it is until the scripts are closed. Scripts write a variable as those of .anim do: a rehearsal
 * (dgx_ge_actor_rehearse) writes none, and goes on as though it had; a change tells the game (DGX_GE_ANIM_VAR) before the
 * next command that does something is made (dx, sound, frame; not a question, as rnd), or as the script stops, each variable
 * once, by their numbers, after the params changed. A script of no actor writes them and tells nobody. The expressions of
 * .anim and dialogs read the store dgx_ge_game_vars points at: point it at the same one.
 */
bool dgx_ge_scripts_open(dgx_ge_scripts_t *s, const dgx_ge_pack_t *pack, int blob, size_t memory, dgx_ge_vars_t *vars);

/*
 * The same in an interpreter of the game, set up by it (dgx_tcl_init, its memory, its output, its error function), which
 * stays its own; the engine adds its commands to it. For a game with commands of its own, added before this. An
 * interpreter takes the scripts of one pack, once, before anything else in it runs: this runs its first dgx_tcl_step.
 * An error of the scripts goes to its error function (to the log when it has none). When this is false the interpreter
 * may have a part of what was added: the game ends it (dgx_tcl_deinit). The variables stay open until the interpreter ends.
 */
bool dgx_ge_scripts_load(dgx_ge_scripts_t *s, struct dgx_tcl_t *tcl, const dgx_ge_pack_t *pack, int blob, dgx_ge_vars_t *vars);

/*
 * The scripts closed, their own interpreter ended; that of a game goes on, and is the game's to end. No actor of their kinds
 * is played after it, and the dgx_ge_kinds_t they were given to is freed first or after, but not asked. Closed already, or
 * not opened (all 0): nothing.
 */
void dgx_ge_scripts_close(dgx_ge_scripts_t *s);

/*
 * A kind of theirs by its number in the pack, for a game with no dgx_ge_kinds_t; false when it is none of Tcl (the log has
 * the cause, at every call).
 */
bool dgx_ge_scripts_kind(const dgx_ge_scripts_t *s, dgx_ge_anim_t *kind, int id);
#endif

#ifdef __cplusplus
}
#endif
