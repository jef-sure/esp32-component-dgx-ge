/*
 * The header the descriptions of the actor's commands (the .tcmd files of src/tcl) name in their include line, which the headers
 * dgx_tclc -H makes include in turn: the actor's type and the engine's header that declares it.
 * Copyright (c) 2026 Anton Petrusevich
 *     Author: Anton Petrusevich
 */
#pragma once

#include "dgx_ge_anim.h"
#include "dgx_ge_command.h"
#include "dgx_ge_game.h"
#include "dgx_ge_step.h"

typedef struct dgx_ge_actor dgx_ge_actor_t;

/*
 * The variables the owner line of src/tcl/dgx_ge_actor.tcmd gives the actor's commands: the interpreter reads a class's
 * variables straight from params[], so the count must be that of the array. The stock description says 4, the default
 * of DGX_GE_ANIM_PARAMS. In a build of ESP-IDF dgx_ge_params_of_pack (project_include.cmake) makes the description with
 * the count of the pack and says it here; another build with another count does both itself (the host tests' Makefile
 * does), or it does not compile.
 */
#ifndef DGX_GE_TCL_OWNER_PARAMS
#define DGX_GE_TCL_OWNER_PARAMS 4
#endif
_Static_assert(DGX_GE_TCL_OWNER_PARAMS == DGX_GE_ANIM_PARAMS, "the owner line of dgx_ge_actor.tcmd must hold DGX_GE_ANIM_PARAMS variables: make the description with that count and pass DGX_GE_TCL_OWNER_PARAMS");

/* True when the owner the commands were generated with holds no more variables than an actor has params (checks the generated table itself). */
bool dgx_ge_tcl_owner_fits(void);

/*
 * The variables of the game linked to the scripts as the structure ::game: $::game(score) reads values[] itself, set and
 * incr write it, with no copy. desc has an int32 for each variable in the order of their numbers: the number of a field is
 * the number of the variable. Before a module that names ::game is loaded; false, and nothing linked, without the store,
 * for a description of anything but its variables, all of them, or when the interpreter refuses the name (its error function
 * told). As long as the interpreter lives, the store and desc stay where they are.
 */
bool dgx_ge_game_vars_link(struct dgx_tcl_t *tcl, const dgx_ge_vars_t *vars, const dgx_tcl_struct_t *desc);

/* The method of a script of a kind, by the number of the script, one the kind has. */
dgx_tcl_proc_t dgx_ge_anim_method(const dgx_ge_anim_t *kind, int script);

/*
 * May the command `name` do what only a step of the script may: true in one; false, the error of Tcl set, in a script
 * that no actor runs (call->owner NULL), "<name>: no actor runs this script", and in a method the engine calls for its
 * answer, "<name>: not in a method the engine calls". Every command of a step begins with this, and then with
 * dgx_ge_actor_tcl_tell_changes, before it looks at the actor.
 */
bool dgx_ge_tcl_in_step(dgx_tcl_call_t *call, const char *name);

/*
 * What the engine calls a method of a kind for, to take its answer at once, and what that method may do besides
 * arithmetic: nothing, for the place of a path by t, which depends on t and the params alone; for a condition of sense,
 * ask and read the fields; for the one that takes what sense has found, write params and variables of the game too; for
 * the rules of the keys of a script, what a condition may, and besides send the actor events, use buttons and tell the
 * game signals. None of them makes a step of the script. A dialog runs its methods so too (dgx_ge_actor_tcl_talk): it
 * writes and tells the game what it likes, and does nothing that is of an actor.
 */
typedef enum {
    ASK_NOTHING, /* no such call: a step of a script, or a script of no actor */
    ASK_FORMULA,
    ASK_CONDITION,
    ASK_TAKING,
    ASK_KEYS,
    ASK_TALK,
} ask_t;

/* What the engine is asking a method of this owner (of a light context, or of a call from C) for now. */
ask_t dgx_ge_actor_tcl_asked(const void *owner);

/*
 * The light context of a dialog (dgx_ge_talk_t.self) run on, as DGX runs it: its commands know it for one of a dialog,
 * and what they tell say hears, a variable of the game changed too, but not the variables of the dialog.
 */
dgx_tcl_light_status_t dgx_ge_actor_tcl_talk(dgx_ge_actor_t *self, dgx_ge_anim_say_fn say, void *ctx, int32_t *value);

/* What the light context of a dialog pauses with: a line is said, a choice is shown. */
enum { TCL_PAUSE_SAY = 1, TCL_PAUSE_CHOOSE };

/*
 * The command `name` of a dialog does something besides asking and answering: true, and it is remembered until the next
 * method; false, the error of Tcl set, while the method of a page of settings is run again.
 */
bool dgx_ge_talk_tcl_acts(dgx_tcl_call_t *call, const char *name);

/* The same for a write (what: a param, a variable of the game) by the owner of a dialog, where no error can be set. */
bool dgx_ge_talk_tcl_writes(void *owner, const char *what);

/* A dialog goes on in another method, which has done nothing yet. */
void dgx_ge_talk_tcl_left(void *owner);

/* The number of a param of a kind by its name; -1 none of it, as for any name of a kind whose names are not known. */
int dgx_ge_anim_param_named(const dgx_ge_anim_t *kind, dgx_tcl_str_t name);

/* The moment the script asks at: that of its step, or in the rules of keys that of the tick. */
uint32_t dgx_ge_actor_tcl_moment(const dgx_ge_actor_t *a);

/*
 * What the rules of keys do, and nobody else (of an owner that is asked for ASK_KEYS), at the moment of the tick: an event of
 * the pack sent to the actor, whose steps are made at once, before the rules go on; buttons used (DGX_GE_KEY_* bits, bit 30
 * the arrow forward, 31 back, as it faces now), of those held; something told to the game (a signal, an event for another, a
 * dialog asked for), said its number for dgx_ge_anim_said(0), which the game may answer with events of its own.
 */
void dgx_ge_actor_tcl_send(dgx_ge_actor_t *a, int event);
void dgx_ge_actor_tcl_use(dgx_ge_actor_t *a, uint32_t keys);
void dgx_ge_actor_tcl_keys_say(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, int32_t said);

/* A formula of a path has read this field of its actor: whatever it answers, it has no number. */
void dgx_ge_actor_tcl_field_read(const char *name);

/* A method the engine calls was refused to write this: the log says so when the call ends with an error. */
void dgx_ge_actor_tcl_write_refused(const char *what);

/*
 * What the script has changed since the last step it made, told to the game now, before the next is made: the params
 * first, then the variables of the game, each in the order of their numbers (one written twice in between, once). An
 * event at once the answers give leads into its script from here: true then, and the step that was to be made is not. With nothing changed it is one test.
 */
bool dgx_ge_actor_tcl_tell_changes(dgx_ge_actor_t *a);

/*
 * For the commands of src/dgx_ge_tcl.c, at a frame: the next event at once waiting taken, in turn, where the script
 * this one leads to ends the step; true when the actor is in a new script (whose method runs from its start).
 */
bool dgx_ge_actor_tcl_take_now(dgx_ge_actor_t *a);

/*
 * The picture of the frame that is about to pause the light context, and where it is moved to, forward and down: shown,
 * and the frame counted, once the pause is taken, for the interpreter may refuse it.
 */
void dgx_ge_actor_tcl_frame(const dgx_ge_actor_t *a, int16_t image, int8_t dx, int8_t dy);

/* What a hold pauses the light context with, where a frame gives its ms, 1..65535: the actor holds once the pause is taken. */
#define TCL_PAUSE_HOLD (-1)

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
 * The nearest of what is looked for, answered by the terrain of the actor: actors of a kind of the pack by its number, or of
 * any, or cells, within a radius (points, rounded, within 0..65535), with seen only those a look reaches; with cond (NULL
 * none) those of which that method gives a number that is not 0. Then into is called with the distance, -1 nobody found,
 * and the offset along the axes of the actor, whole points; what it writes is told as the script's own changes are. NULL,
 * or what failed: the condition, and then into is not called, or into itself, and then what it wrote before stays.
 */
enum { SENSE_ANY = -1, SENSE_CELL = -2 };
const char *dgx_ge_actor_tcl_sense(dgx_ge_actor_t *a, int32_t what, float radius, const dgx_tcl_proc_t *cond, dgx_tcl_proc_t into, bool seen);

/*
 * Of the one a sense has found (dgx_ge_ask_its, not NULL), by name: a param as its kind names it, or what every actor has:
 * its velocity along the axes of the one looking, picture, script, flip, rotation; of a cell its tile, mod and number. A
 * name that is both is the param when the sense looks for a kind, and what every actor has when it looks for any. False:
 * it has none such.
 */
bool dgx_ge_actor_tcl_its(dgx_tcl_str_t name, dgx_tcl_number_t *v);

/* The masks of collisions active from now, a bit each; the hits said before are no more. */
void dgx_ge_actor_tcl_masks(dgx_ge_actor_t *a, uint16_t masks);

/* What of the tiles it is behind from now, bits 0..7 and DGX_GE_BEHIND_UPPER; until the script ends. */
void dgx_ge_actor_tcl_behind(dgx_ge_actor_t *a, uint16_t what);

/* Contacts with the terrain looked for from now, or not; the event sent at one going in, 0xFF none. */
/* The thing let go of, in the say of a release (DGX_GE_ANIM_RELEASE); NULL: what was let go is a picture alone. */
dgx_ge_actor_t *dgx_ge_anim_said_thing(void);
/* A rehearsal (dgx_ge_actor_rehearse) that is heard: what its script says goes to say, for one who must know that it has vanished. */
void dgx_ge_actor_rehearse_said(dgx_ge_actor_t *a, uint32_t now_ms, dgx_ge_anim_say_fn say, void *ctx);
void dgx_ge_actor_tcl_contact(dgx_ge_actor_t *a, bool on, uint8_t event, uint8_t beside);

/*
 * A mask watched for touching anything solid on these sides (DGX_GE_TOUCH_* bits, 32 front, 64 back; 0: watched no
 * more) within reach points, the events as it touches and as it lets go (0xFF none); first: with nothing within so many
 * points as it begins, let go at once (0: no matter); only: the number of the list of the tiles that count, and with 128 of the sides those of the row it
 * stands in. More masks than an actor watches are passed by, the log told once.
 */
void dgx_ge_actor_tcl_watch(dgx_ge_actor_t *a, uint8_t mask, uint8_t from, uint8_t reach, uint8_t on, uint8_t off, uint8_t first,
                            uint8_t only);

/*
 * What a mask does when it meets others, beside those said in the same step; the first of a step takes the place of
 * those of the steps before. False when the actor holds no more of them (DGX_GE_ANIM_HITS).
 */
bool dgx_ge_actor_tcl_hit(dgx_ge_actor_t *a, const dgx_ge_hit_t *hit);

/*
 * What the step says, told to the one that hears it (the say of the step), at the moment of the step; true when an
 * event at once its answer gave leads into a new script, whose method runs from here instead of the rest of this one.
 */
bool dgx_ge_actor_tcl_say(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value);

/* The numbers a message has at most. */
#define DGX_GE_SAID 5

/* The same with the numbers of the message: dgx_ge_anim_said answers them in this say only, those before it again after it. */
bool dgx_ge_actor_tcl_say_with(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, const int32_t said[DGX_GE_SAID]);

/* A tint said, the color and how much of it kept within their limits. */
bool dgx_ge_actor_tcl_tint(dgx_ge_actor_t *a, uint8_t layer, int32_t rgb, int32_t amount);

/*
 * An appear said, the place rounded to whole points; with: the params given to the one that appears, a name and a whole
 * number each (the command has checked that), read by the names of its kind as the game calls dgx_ge_anim_said_params.
 */
bool dgx_ge_actor_tcl_appear(dgx_ge_actor_t *a, uint16_t kind, uint8_t event, float x, float y, bool left, int scene, dgx_tcl_call_t *call, dgx_tcl_list_t with);

/*
 * What is held at a point let go, and a shot of a kind fired from one, at a velocity in whole points a second along the
 * axes of the actor, which as it faces fits 16 bits (the caller has checked that): said when something was held there,
 * and when its pockets, if it has any, had one of the kind.
 */
bool dgx_ge_actor_tcl_release(dgx_ge_actor_t *a, uint8_t point, int32_t vx, int32_t vy);
bool dgx_ge_actor_tcl_shoot(dgx_ge_actor_t *a, uint8_t point, uint16_t kind, int32_t vx, int32_t vy);

/*
 * A param of the actor set at the moment of the step: the game told of a change, unless the step is a rehearsal; told
 * before the next step of the script is made, or as the light context stops (dgx_ge_actor_tcl_tell_changes), since the
 * write runs inside the interpreter, where the game may not step an actor of Tcl.
 */
void dgx_ge_actor_tcl_param_set(dgx_ge_actor_t *a, int param, int32_t value);

/*
 * May a script write a variable of the game now, whose owner (of the light context, or of the call from C) is given;
 * changes: the value is another than it has. False in a rehearsal of that actor. In a step the game hears, a change is
 * marked, to be told as the params are, after them. Of no actor that steps, NULL too: true, and nobody is told.
 */
bool dgx_ge_actor_tcl_var_set(const void *owner, int var, bool changes);

/* How many of a kind the actor has in its pockets, 0 with none; kind 0xFFFF: how many it is itself. */
int dgx_ge_actor_tcl_count(const dgx_ge_actor_t *a, uint16_t kind);

/* Turned by so many degrees (to the nearest multiple of 90, a half away from zero), from where it faces, or with `to` from none. */
void dgx_ge_actor_tcl_rotate(dgx_ge_actor_t *a, float degrees, bool to);

/* Its velocity, or with `accel` its acceleration, set in points a second along its own axes (x forward); a path ends. */
void dgx_ge_actor_tcl_move_by(dgx_ge_actor_t *a, float x, float y, bool accel);

/*
 * On a path from here and now, along its axes as it faces: x and y, methods the class exports, give the place forward and
 * down in points for t, the seconds from now, as often as the actor is moved. One that gives no finite number ends the
 * path, the actor at rest where it was last.
 */
void dgx_ge_actor_tcl_path(dgx_ge_actor_t *a, dgx_tcl_proc_t x, dgx_tcl_proc_t y);

/*
 * Its velocity steered one of the ways STEER_*, by the numbers of that way; an acceleration and a path end. Answers the
 * angle of wander, moved by the dice of the game from the one given (to a whole number): degrees, -180..179; of another
 * way 0.
 */
int dgx_ge_actor_tcl_steer(dgx_ge_actor_t *a, unsigned way, const float v[STEER_EXPRS], float angle);
