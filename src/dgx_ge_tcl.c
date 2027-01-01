/*
 * The commands in C of an actor of Tcl (src/tcl/dgx_ge_actor.tcmd, dgx_ge_music.tcmd, dgx_ge_timer.tcmd): the functions
 * dgx_tclc -H declares for them. The owner of each is the actor whose light context runs the method of its script
 * (dgx_ge_anim.c, tcl_steps). A frame, the moves between frames, paths by formulas and steering, what a script tells the
 * game (signals, sounds, music, tints, timers, cells, its holder, others that appear), its masks, contacts and hits, its
 * hands and pockets, what it senses, the transitions, and what it asks (the game, its dice, keys, timers, music, how many
 * of a kind it has), with the params, the variables of the game, the fields, the turns and the velocities; send, key use
 * and signal are for the rules of keys.
 * Copyright (c) 2026 Anton Petrusevich
 *     Author: Anton Petrusevich
 */

#include <math.h>
#include <string.h>

#include "dgx_ge_actor_tcl.h"
#include "dgx_ge_ask.h"
#include "dgx_ge_frame.h"
#include "dgx_ge_game.h"
#include "dgx_ge_mask.h"
#include "dgx_ge_music_tcl.h"
#include "dgx_ge_pockets.h"
#include "dgx_ge_script.h"
#include "dgx_ge_step.h"
#include "dgx_ge_timer_tcl.h"

/*
 * The method of the script the actor is in now run in place of the one that runs, from its start: the light context
 * goes on in it, not entered again. As DGX has it for any jump, one made inside a catch or a try, or in a body that a
 * command of C runs, takes effect only when that procedure ends. A jump made in a procedure or a method that the script
 * called replaces only that one, so the transitions belong in the method of the script itself.
 */
DGX_GE_STEP static dgx_tcl_status_t into_script(dgx_tcl_call_t *call, dgx_ge_actor_t *a)
{
    a->entering = false;
    return dgx_tcl_jump(call, dgx_ge_anim_method(a->anim, a->script));
}

bool dgx_ge_tcl_owner_fits(void)
{
    return dgx_ge_tcl_commands.owner && dgx_ge_tcl_commands.owner->nparams <= DGX_GE_ANIM_PARAMS;
}

/* a command of an actor, or a question about it, in a script that has one; false, the error of Tcl set, in one no actor runs */
DGX_GE_STEP static bool of_actor(dgx_tcl_call_t *call, const char *name)
{
    if (call->owner) return true;
    dgx_tcl_errorf(call, "%s: no actor runs this script", name);
    return false;
}

DGX_GE_STEP bool dgx_ge_command_event(dgx_tcl_call_t *call, const char *name, int32_t word, int32_t *event)
{
    if (!of_actor(call, name)) return false;
    const dgx_ge_anim_t *kind = ((const dgx_ge_actor_t *)call->owner)->anim;
    if (word < -1 || word >= kind->event_names) {
        dgx_tcl_errorf(call, "%s: no event %d", name, (int)word);
        return false;
    }
    *event = word < 0 ? word : kind->event_of[word];
    return true;
}

DGX_GE_STEP bool dgx_ge_tcl_in_step(dgx_tcl_call_t *call, const char *name)
{
    if (!of_actor(call, name)) return false;
    const ask_t asked = dgx_ge_actor_tcl_asked(call->owner);
    if (asked == ASK_NOTHING) return true;
    dgx_tcl_errorf(call, asked == ASK_TALK ? "%s: not in a dialog" : "%s: not in a method the engine calls", name);
    return false;
}

/* in a method of a dialog? */
DGX_GE_STEP static bool in_talk(const dgx_tcl_call_t *call)
{
    return call->owner && dgx_ge_actor_tcl_asked(call->owner) == ASK_TALK;
}

/* may the question `name` be asked here: anywhere but in the formula of a path; false, the error of Tcl set, there */
DGX_GE_STEP static bool may_ask(dgx_tcl_call_t *call, const char *name)
{
    if (dgx_ge_actor_tcl_asked(call->owner) != ASK_FORMULA) return true;
    dgx_tcl_errorf(call, "%s: not in the formula of a path: the place depends on t and the params alone", name);
    return false;
}

/* in the rules of keys of an actor? */
DGX_GE_STEP static bool in_keys(const dgx_tcl_call_t *call)
{
    return call->owner && dgx_ge_actor_tcl_asked(call->owner) == ASK_KEYS;
}

/* may the command `name`, which the rules of keys alone do, be done here; false, the error of Tcl set, anywhere else */
DGX_GE_STEP static bool of_keys(dgx_tcl_call_t *call, const char *name)
{
    if (!of_actor(call, name)) return false;
    if (in_keys(call)) return true;
    dgx_tcl_errorf(call, "%s: only in the rules of keys", name);
    return false;
}

/*
 * The beginning of every command that makes a step of the actor (all but the questions), before it looks at its words or
 * at the actor: true, go on; false, the command returns *end. A script that may make no step here is an error. What the
 * script has changed since its last step is told to the game first, and when an event at once in the answer leads into
 * another script, that one goes on from here and this step is not made, as in the code.
 */
DGX_GE_STEP static bool begins(dgx_tcl_call_t *call, const char *name, dgx_tcl_status_t *end)
{
    *end = DGX_TCL_ERROR;
    if (!dgx_ge_tcl_in_step(call, name)) return false;
    if (!dgx_ge_actor_tcl_tell_changes(call->owner)) return true;
    *end = into_script(call, call->owner);
    return false;
}

bool dgx_ge_command_step(dgx_tcl_call_t *call, const char *name, dgx_tcl_status_t *end)
{
    return begins(call, name, end);
}

dgx_ge_actor_t *dgx_ge_command_actor(const dgx_tcl_call_t *call)
{
    return in_talk(call) ? NULL : call->owner;
}

uint32_t dgx_ge_command_moment(const dgx_tcl_call_t *call)
{
    return call->owner ? dgx_ge_actor_tcl_moment(call->owner) : 0;
}

/* The same for a command that tells the game something, which a dialog may do as well as a step of an actor. */
DGX_GE_STEP static bool begins_to_tell(dgx_tcl_call_t *call, const char *name, dgx_tcl_status_t *end)
{
    if (!in_talk(call)) return begins(call, name, end);
    *end = DGX_TCL_ERROR;
    if (!dgx_ge_talk_tcl_acts(call, name)) return false;
    dgx_ge_actor_tcl_tell_changes(call->owner); /* no event leads the actor of a dialog anywhere */
    return true;
}

/* an event the command tells: one there is, none of it an error too (255 is none in what is said) */
DGX_GE_STEP static bool told_event(dgx_tcl_call_t *call, const char *name, int32_t word, int32_t *event)
{
    if (!dgx_ge_command_event(call, name, word, event)) return false;
    if (*event >= 0 && *event < 0xFF) return true;
    dgx_tcl_errorf(call, "%s: no event %d", name, (int)word);
    return false;
}

/* an event the command may name: one there is, or -1 for none */
DGX_GE_STEP static bool named_event(dgx_tcl_call_t *call, const char *name, int32_t word, int32_t *event)
{
    *event = -1;
    return word == -1 || told_event(call, name, word, event);
}

/* a number of the command within its limits */
DGX_GE_STEP static bool within(dgx_tcl_call_t *call, const char *name, int32_t n, int32_t low, int32_t high)
{
    if (n >= low && n <= high) return true;
    dgx_tcl_errorf(call, "%s: %d, not within %d..%d", name, (int)n, (int)low, (int)high);
    return false;
}

/* a point of the pictures, as an actor keeps it */
static bool a_point(dgx_tcl_call_t *call, const char *name, int32_t p)
{
    return within(call, name, p, 0, 255);
}

/* a kind of the pack; 65535 is none */
static bool a_kind(dgx_tcl_call_t *call, const char *name, int32_t k)
{
    return within(call, name, k, 0, UINT16_MAX - 1);
}

/*
 * What the scripts read of the actor: the place in whole points of the scene, as x and y of the code are (between two,
 * the one to the left, the one above), the velocity along its own axes, the time of the step, in the rules of keys that
 * of the tick. The interpreter takes no refusal here, so in the formula of a path a field is no number, any arithmetic
 * with which is an error of Tcl, and one that is read ends the path even when the script catches that error or does not
 * use it.
 */
DGX_GE_STEP dgx_tcl_number_t dgx_ge_tcl_field_get(void *owner, uint32_t field)
{
    const dgx_ge_actor_t *a = owner;
    float                 vx = (float)a->vx / 256.0f, vy = (float)a->vy / 256.0f;

    if (dgx_ge_actor_tcl_asked(a) == ASK_FORMULA) {
        dgx_ge_actor_tcl_field_read(dgx_ge_tcl_commands.owner->fields[field]);
        return dgx_tcl_number_float(NAN);
    }
    switch ((dgx_ge_tcl_field_t)field) {
    case DGX_GE_TCL_FIELD_X: return dgx_tcl_number_int(dgx_ge_actor_x(a));
    case DGX_GE_TCL_FIELD_Y: return dgx_tcl_number_int(dgx_ge_actor_y(a));
    case DGX_GE_TCL_FIELD_VX:
    case DGX_GE_TCL_FIELD_VY:
        dgx_ge_orient_apply_f(dgx_ge_orient_inverse(dgx_ge_actor_orient(a)), &vx, &vy);
        return dgx_tcl_number_float(field == DGX_GE_TCL_FIELD_VX ? vx : vy);
    case DGX_GE_TCL_FIELD_NOW: return dgx_tcl_number_float((float)((double)dgx_ge_actor_tcl_moment(a) / 1000.0));
    case DGX_GE_TCL_FIELD_IMAGE: return dgx_tcl_number_int(a->image);
    case DGX_GE_TCL_FIELD_AMOUNT: return dgx_tcl_number_int(a->amount);
    case DGX_GE_TCL_FIELD_ROTATION: return dgx_tcl_number_int(dgx_ge_actor_rotation(a));
    }
    return dgx_tcl_number_int(0);
}

/*
 * May a script of this owner write a param or a variable of the game now: in a step, and of the methods the engine calls in
 * the one that takes what a sense has found; in a dialog, but in a page of settings run again; false, the log to tell what
 * it was, in the others.
 */
DGX_GE_STEP static bool may_write(const void *owner, const char *what)
{
    const ask_t asked = dgx_ge_actor_tcl_asked(owner);
    if (asked == ASK_NOTHING || asked == ASK_TAKING || (asked == ASK_TALK && dgx_ge_talk_tcl_writes((void *)(uintptr_t)owner, what))) return true;
    dgx_ge_actor_tcl_write_refused(what);
    return false;
}

/* A param written by a script: the game is told of the change, a rehearsal tells nobody. */
DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_param_set(void *owner, uint32_t param, int32_t value)
{
    if (param >= DGX_GE_ANIM_PARAMS) return DGX_TCL_ERROR; /* never: a class with more variables than the actor holds is not loaded */
    if (!may_write(owner, "a param")) return DGX_TCL_ERROR;
    dgx_ge_actor_tcl_param_set(owner, (int)param, value);
    return DGX_TCL_OK;
}

#define N_NOT_GIVEN INT32_MIN /* the value -n has when it is not given (src/tcl/dgx_ge_actor.tcmd) */

/*
 * The picture a word names: one, kept within -1..32767, or that of a series (first | how many << 16) which n says, from 0,
 * kept within the series, its first when n is not given. ok false, the error of Tcl set: n of a single picture, or a
 * number that is neither, a series whose pictures go past 32767.
 */
DGX_GE_STEP static int32_t picture_of(dgx_tcl_call_t *call, const char *name, int32_t img, int32_t n, bool *ok)
{
    const int32_t first = img & 0xFFFF, last = first + (img >> 16) - 1;

    if (img <= UINT16_MAX) {
        *ok = n == N_NOT_GIVEN;
        if (!*ok) dgx_tcl_errorf(call, "%s: -n %d of %d, which is no series of pictures", name, (int)n, (int)img);
        return img < -1 ? -1 : img > INT16_MAX ? INT16_MAX : img;
    }
    *ok = last <= INT16_MAX;
    if (!*ok) dgx_tcl_errorf(call, "%s: %d, no picture and no series of them", name, (int)img);
    return n <= 0 ? first : n > last - first ? last : first + n;
}

/*
 * A picture for so many ms, moved by -at {dx dy} from the actor (forward and down of its axes): the step ends, the
 * light context pauses, and the machine then shows the picture and adds the time (a pause refused shows nothing). An
 * event at once waiting is taken first, in turn: when it leads into a new script, that script goes on from this moment
 * instead, with no picture of this one. The time is kept within 1..65535 ms and the picture within -1..32767, as those
 * of the code are; n: which one of a series.
 */
DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_frame(dgx_tcl_call_t *call, int32_t img, int32_t ms, dgx_tcl_list_t at, int32_t n)
{
    dgx_ge_actor_t *a     = call->owner;
    const size_t    words = dgx_tcl_list_count(at);
    int32_t         dx = 0, dy = 0;
    bool            ok;
    dgx_tcl_status_t end;

    if (!begins(call, "frame", &end)) return end;
    if (words != 0 && words != 2) return dgx_tcl_errorf(call, "frame -at: {dx dy}, not %d words", (int)words);
    if (words == 2 && (dgx_tcl_list_int(call, at, 0, &dx) != DGX_TCL_OK || dgx_tcl_list_int(call, at, 1, &dy) != DGX_TCL_OK)) return DGX_TCL_ERROR;
    if (dx < -128 || dx > 127 || dy < -128 || dy > 127) return dgx_tcl_errorf(call, "frame -at: %d %d, not within -128..127", (int)dx, (int)dy);
    const int32_t picture = picture_of(call, "frame", img, n, &ok);
    if (!ok) return DGX_TCL_ERROR;
    if (dgx_ge_actor_tcl_take_now(a)) return into_script(call, a);
    dgx_ge_actor_tcl_frame(a, (int16_t)picture, (int8_t)dx, (int8_t)dy);
    return dgx_tcl_light_pause(call, ms < 1 ? 1 : ms > 65535 ? 65535 : ms);
}

/* moved forward and down so many points, of its axes as it faces now; a path goes on from the new place */
DGX_GE_STEP static void move_by(dgx_ge_actor_t *a, int32_t dx, int32_t dy)
{
    dgx_ge_orient_apply(dgx_ge_actor_orient(a), &dx, &dy);
    a->x += dx, a->y += dy;
    a->path_x += dx, a->path_y += dy;
}

/* points of a move, as many as a step of the code moves by */
DGX_GE_STEP static bool a_move(dgx_tcl_call_t *call, const char *name, int32_t n)
{
    return within(call, name, n, -128, 127);
}

DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_dx(dgx_tcl_call_t *call, int32_t n)
{
    dgx_tcl_status_t end;
    if (!begins(call, "dx", &end)) return end;
    if (!a_move(call, "dx", n)) return DGX_TCL_ERROR;
    move_by(call->owner, n * 256, 0);
    return DGX_TCL_OK;
}

DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_dy(dgx_tcl_call_t *call, int32_t n)
{
    dgx_tcl_status_t end;
    if (!begins(call, "dy", &end)) return end;
    if (!a_move(call, "dy", n)) return DGX_TCL_ERROR;
    move_by(call->owner, 0, n * 256);
    return DGX_TCL_OK;
}

DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_flip(dgx_tcl_call_t *call)
{
    dgx_tcl_status_t end;
    if (!begins(call, "flip", &end)) return end;
    dgx_ge_actor_t *a = call->owner;
    a->flip           = !a->flip;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_rotate(dgx_tcl_call_t *call, float degrees, bool to)
{
    dgx_tcl_status_t end;
    if (!begins(call, "rotate", &end)) return end;
    dgx_ge_actor_tcl_rotate(call->owner, degrees, to);
    return DGX_TCL_OK;
}

DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_velocity(dgx_tcl_call_t *call, float x, float y)
{
    dgx_tcl_status_t end;
    if (!begins(call, "velocity", &end)) return end;
    dgx_ge_actor_tcl_move_by(call->owner, x, y, false);
    return DGX_TCL_OK;
}

DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_accel(dgx_tcl_call_t *call, float x, float y)
{
    dgx_tcl_status_t end;
    if (!begins(call, "accel", &end)) return end;
    dgx_ge_actor_tcl_move_by(call->owner, x, y, true);
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_path(dgx_tcl_call_t *call, dgx_tcl_proc_t x, dgx_tcl_proc_t y)
{
    dgx_tcl_status_t end;
    if (!begins(call, "path", &end)) return end;
    dgx_ge_actor_tcl_path(call->owner, x, y);
    return DGX_TCL_OK;
}

/* numbers 0..top, 15 at most, as a bit each */
DGX_GE_STEP static bool bits_of(dgx_tcl_call_t *call, const char *name, dgx_tcl_ints_t list, int top, uint16_t *bits)
{
    *bits = 0;
    for (uint32_t i = 0; i < list.count; ++i) {
        if (!within(call, name, list.items[i], 0, top)) return false;
        *bits |= (uint16_t)(1u << list.items[i]);
    }
    return true;
}

DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_masks(dgx_tcl_call_t *call, dgx_tcl_ints_t list)
{
    uint16_t         bits;
    dgx_tcl_status_t end;
    if (!begins(call, "masks", &end)) return end;
    if (!bits_of(call, "masks: mask", list, 15, &bits)) return DGX_TCL_ERROR;
    dgx_ge_actor_tcl_masks(call->owner, bits);
    return DGX_TCL_OK;
}

DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_behind(dgx_tcl_call_t *call, bool upper, dgx_tcl_ints_t of)
{
    uint16_t         bits;
    dgx_tcl_status_t end;
    if (!begins(call, "behind", &end)) return end;
    if (!bits_of(call, "behind: what hides it", of, 7, &bits)) return DGX_TCL_ERROR;
    dgx_ge_actor_tcl_behind(call->owner, (uint16_t)(bits | (bits && upper ? DGX_GE_BEHIND_UPPER : 0)));
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_carry(dgx_tcl_call_t *call, int32_t p, int32_t img)
{
    bool             ok;
    dgx_tcl_status_t end;
    if (!begins(call, "carry", &end)) return end;
    if (!a_point(call, "carry: point", p)) return DGX_TCL_ERROR;
    const int32_t picture = picture_of(call, "carry", img, N_NOT_GIVEN, &ok);
    if (!ok) return DGX_TCL_ERROR;
    dgx_ge_actor_carry(call->owner, p, picture); /* no hand free: not held, as in the code */
    return DGX_TCL_OK;
}

/*
 * Something told to the game at the moment of the step: led, an event at once that its answer sent to the actor leads
 * into the new script from here, the rest of this method not run.
 */
DGX_GE_STEP static dgx_tcl_status_t told(dgx_tcl_call_t *call, bool led)
{
    return led ? into_script(call, call->owner) : DGX_TCL_OK;
}

/* a message of one number, within 0..255 */
DGX_GE_STEP static dgx_tcl_status_t say(dgx_tcl_call_t *call, const char *name, dgx_ge_anim_say_t what, int32_t n)
{
    dgx_tcl_status_t end;
    if (!begins_to_tell(call, name, &end)) return end;
    if (!within(call, name, n, 0, 255)) return DGX_TCL_ERROR;
    return told(call, dgx_ge_actor_tcl_say(call->owner, what, (uint8_t)n));
}

/*
 * The velocity of what is let go or fired, whole points a second; the actor keeps it in 16 bits along the axes of the
 * scene, so one they do not hold, turned as the actor faces, is an error.
 */
static bool a_throw(dgx_tcl_call_t *call, const char *name, float x, float y, int32_t *vx, int32_t *vy)
{
    if (fabsf(x) <= 32769.0f && fabsf(y) <= 32769.0f) { /* false when not a number */
        int32_t sx = *vx = (int32_t)lroundf(x), sy = *vy = (int32_t)lroundf(y);
        dgx_ge_orient_apply(dgx_ge_actor_orient(call->owner), &sx, &sy);
        if (sx >= INT16_MIN && sx <= INT16_MAX && sy >= INT16_MIN && sy <= INT16_MAX) return true;
    }
    dgx_tcl_errorf(call, "%s: velocity %g %g, more than 16 bits hold", name, (double)x, (double)y);
    return false;
}

dgx_tcl_status_t dgx_ge_tcl_release(dgx_tcl_call_t *call, int32_t p, float vx, float vy)
{
    int32_t          x, y;
    dgx_tcl_status_t end;
    if (!begins(call, "release", &end)) return end;
    if (!a_point(call, "release: point", p) || !a_throw(call, "release", vx, vy, &x, &y)) return DGX_TCL_ERROR;
    return told(call, dgx_ge_actor_tcl_release(call->owner, (uint8_t)p, x, y));
}

dgx_tcl_status_t dgx_ge_tcl_shoot(dgx_tcl_call_t *call, int32_t p, int32_t k, float vx, float vy)
{
    int32_t          x, y;
    dgx_tcl_status_t end;
    if (!begins(call, "shoot", &end)) return end;
    if (!a_point(call, "shoot: point", p) || !a_kind(call, "shoot: kind", k) || !a_throw(call, "shoot", vx, vy, &x, &y)) return DGX_TCL_ERROR;
    return told(call, dgx_ge_actor_tcl_shoot(call->owner, (uint8_t)p, (uint16_t)k, x, y));
}

DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_signal(dgx_tcl_call_t *call, int32_t n)
{
    if (!in_keys(call)) return say(call, "signal", DGX_GE_ANIM_SIGNAL, n);
    if (!within(call, "signal", n, 0, 255)) return DGX_TCL_ERROR;
    dgx_ge_actor_tcl_keys_say(call->owner, DGX_GE_ANIM_SIGNAL, (uint8_t)n, 0);
    return DGX_TCL_OK;
}

DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_sound(dgx_tcl_call_t *call, int32_t n)
{
    return say(call, "sound", DGX_GE_ANIM_SOUND, n);
}

dgx_tcl_status_t dgx_ge_tcl_tint(dgx_tcl_call_t *call, int32_t layer, int32_t rgb, int32_t amount)
{
    dgx_tcl_status_t end;
    if (!begins(call, "tint", &end)) return end;
    if (!within(call, "tint: layer", layer, 0, DGX_GE_TINT_GOING - 1)) return DGX_TCL_ERROR; /* the last is the transitions' */
    return told(call, dgx_ge_actor_tcl_tint(call->owner, (uint8_t)layer, rgb, amount));
}

DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_contact_on(dgx_tcl_call_t *call, int32_t e, int32_t beside)
{
    int32_t          event, beside_event;
    dgx_tcl_status_t end;
    if (!begins(call, "contact on", &end)) return end;
    if (!named_event(call, "contact on", e, &event) || !named_event(call, "contact on: -beside", beside, &beside_event)) return DGX_TCL_ERROR;
    dgx_ge_actor_tcl_contact(call->owner, true, (uint8_t)event, (uint8_t)beside_event); /* none: 0xFF */
    return DGX_TCL_OK;
}

DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_contact_off(dgx_tcl_call_t *call)
{
    dgx_tcl_status_t end;
    if (!begins(call, "contact off", &end)) return end;
    dgx_ge_actor_tcl_contact(call->owner, false, 0xFF, 0xFF);
    return DGX_TCL_OK;
}

/* the sides of contact watch, as the steps of the code have them (dgx_ge_actor_tcl_watch) */
DGX_GE_STEP static uint8_t sides_of(dgx_ge_tcl_side_t side)
{
    switch (side) {
    case DGX_GE_TCL_SIDE_INSIDE: return DGX_GE_TOUCH_INSIDE;
    case DGX_GE_TCL_SIDE_BELOW: return DGX_GE_TOUCH_BELOW;
    case DGX_GE_TCL_SIDE_ABOVE: return DGX_GE_TOUCH_ABOVE;
    case DGX_GE_TCL_SIDE_LEFT: return DGX_GE_TOUCH_LEFT;
    case DGX_GE_TCL_SIDE_RIGHT: return DGX_GE_TOUCH_RIGHT;
    case DGX_GE_TCL_SIDE_BESIDE: return DGX_GE_TOUCH_LEFT | DGX_GE_TOUCH_RIGHT;
    case DGX_GE_TCL_SIDE_FRONT: return 32;
    case DGX_GE_TCL_SIDE_BACK: return 64;
    case DGX_GE_TCL_SIDE_ANY: break;
    }
    return DGX_GE_TOUCH_INSIDE | DGX_GE_TOUCH_BELOW | DGX_GE_TOUCH_ABOVE | DGX_GE_TOUCH_LEFT | DGX_GE_TOUCH_RIGHT;
}

/* the numbers of the tiles that count, of -only, or that do not, of -except, by the names of the two in a mistake; false, the error
 * of Tcl set, there are too many, they are none or both are given */
DGX_GE_STEP static bool only_of(dgx_tcl_call_t *call, const char *only_name, const char *except_name, dgx_tcl_list_t these, dgx_tcl_list_t but, dgx_ge_only_t *only)
{
    const bool           except = dgx_tcl_list_count(but) > 0;
    const dgx_tcl_list_t list   = except ? but : these;
    const char *const    name   = except ? except_name : only_name;
    const size_t         n      = dgx_tcl_list_count(list);
    *only                       = (dgx_ge_only_t){.except = except};
    if (except && dgx_tcl_list_count(these)) {
        dgx_tcl_errorf(call, "%s: -only is given too", name);
        return false;
    }
    if (n > DGX_GE_ONLY_TILES) {
        dgx_tcl_errorf(call, "%s: %d tiles, %d at most", name, (int)n, DGX_GE_ONLY_TILES);
        return false;
    }
    for (size_t i = 0; i < n; ++i) {
        int32_t tile;
        if (dgx_tcl_list_int(call, list, i, &tile) != DGX_TCL_OK || !within(call, name, tile, 0, UINT16_MAX)) return false;
        only->tiles[only->count++] = (uint16_t)tile;
    }
    return true;
}

DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_contact_watch(dgx_tcl_call_t *call, int32_t m, dgx_ge_tcl_side_t side, int32_t reach, int32_t on, int32_t off, int32_t first,
                                                      dgx_tcl_list_t only, dgx_tcl_list_t except, bool row)
{
    static const char name[] = "contact watch";
    int32_t           on_event, off_event;
    dgx_ge_only_t     tiles;
    dgx_tcl_status_t  end;

    if (!begins(call, name, &end)) return end;
    if (!within(call, "contact watch: mask", m, 0, 15) || !within(call, "contact watch: -within", reach, 0, 255) ||
        (first != -1 && !within(call, "contact watch: -first", first, 1, 255)) || !named_event(call, "contact watch: -on", on, &on_event) ||
        !named_event(call, "contact watch: -off", off, &off_event) || !only_of(call, "contact watch: -only", "contact watch: -except", only, except, &tiles))
        return DGX_TCL_ERROR;
    if (on_event < 0 && off_event < 0) return dgx_tcl_errorf(call, "%s: no event, neither -on nor -off", name);
    if (first != -1 && off_event < 0) return dgx_tcl_errorf(call, "%s: -first with no -off", name);
    const char *const which = tiles.except ? "-except" : "-only";
    if ((tiles.count || row) && !dgx_ge_ask_touch) return dgx_tcl_errorf(call, "%s: %s: the game has not given the scripts what is solid", name, row ? "-row" : which);
    const int list = tiles.count ? dgx_ge_ask_touch->keep(&tiles) : 0;
    if (list < 0) return dgx_tcl_errorf(call, "%s: %s: more than %d different lists of tiles in a game (DGX_GE_ONLY_LISTS)", name, which, DGX_GE_ONLY_LISTS);
    dgx_ge_actor_tcl_watch(call->owner, (uint8_t)m, (uint8_t)(sides_of(side) | (row ? 128 : 0)), (uint8_t)reach, (uint8_t)on_event, (uint8_t)off_event,
                           first == -1 ? 0 : (uint8_t)first, (uint8_t)list);
    return DGX_TCL_OK;
}

/* asked by one that is somewhere: an actor, not a dialog */
static bool somewhere(dgx_tcl_call_t *call, const char *name)
{
    if (!in_talk(call)) return of_actor(call, name) && may_ask(call, name);
    dgx_tcl_errorf(call, "%s: not in a dialog", name);
    return false;
}

/* may this actor ask what its masks touch; false, the error of Tcl set, one that is none or in a game that does not give it */
static bool may_touch(dgx_tcl_call_t *call, const char *name)
{
    if (!somewhere(call, name)) return false;
    if (dgx_ge_ask_touch) return true;
    dgx_tcl_errorf(call, "%s: the game has not given the scripts what is solid", name);
    return false;
}

_Static_assert((int)DGX_GE_TCL_ABOUT_INSIDE == DGX_GE_TOUCH_INSIDE && (int)DGX_GE_TCL_ABOUT_BELOW == DGX_GE_TOUCH_BELOW &&
                   (int)DGX_GE_TCL_ABOUT_ABOVE == DGX_GE_TOUCH_ABOVE && (int)DGX_GE_TCL_ABOUT_LEFT == DGX_GE_TOUCH_LEFT &&
                   (int)DGX_GE_TCL_ABOUT_RIGHT == DGX_GE_TOUCH_RIGHT,
               "the sides in the bits of dgx_ge_mask.h");

/* the sides named, as bits DGX_GE_TOUCH_* of the scene; with none named every one */
static bool sides_about(dgx_tcl_call_t *call, const char *name, dgx_tcl_ints_t words, unsigned *sides)
{
    const dgx_ge_actor_t *a = call->owner;
    *sides = words.count ? 0 : DGX_GE_TCL_ABOUT_ANY;
    for (uint32_t i = 0; i < words.count; ++i) {
        if (!within(call, name, words.items[i], 1, 127)) return false;
        *sides |= (unsigned)words.items[i];
    }
    if (*sides & DGX_GE_TCL_ABOUT_FRONT) *sides |= dgx_ge_actor_side(a, 1);
    if (*sides & DGX_GE_TCL_ABOUT_BACK) *sides |= dgx_ge_actor_side(a, -1);
    return true;
}

dgx_tcl_status_t dgx_ge_tcl_touch_look(dgx_tcl_call_t *call, int32_t m, int32_t reach, int32_t dx, int32_t dy, dgx_tcl_ints_t words)
{
    unsigned sides;
    if (!may_touch(call, "touch look") || !within(call, "touch look: mask", m, 0, 15) || !within(call, "touch look: -within", reach, 0, 255) ||
        !within(call, "touch look: -dx", dx, INT16_MIN, INT16_MAX) || !within(call, "touch look: -dy", dy, INT16_MIN, INT16_MAX) ||
        !sides_about(call, "touch look: side", words, &sides))
        return DGX_TCL_ERROR;
    return dgx_tcl_return_int(call, dgx_ge_ask_touch->look(call->owner, m, sides, reach, dx, dy));
}

_Static_assert((int)DGX_GE_TCL_WHAT_SIDE == DGX_GE_ASK_TOUCHED_SIDE && (int)DGX_GE_TCL_WHAT_LEFT == DGX_GE_ASK_TOUCHED_AT &&
                   (int)DGX_GE_TCL_WHAT_SOLID_LEFT == DGX_GE_ASK_TOUCHED_AT + DGX_GE_ASK_EDGES && (int)DGX_GE_TCL_EDGE_BOTTOM == DGX_GE_ASK_EDGE_BOTTOM,
               "the words of touch get in the order of dgx_ge_ask.h");

dgx_tcl_status_t dgx_ge_tcl_touch_get(dgx_tcl_call_t *call, int32_t n, dgx_ge_tcl_what_t what)
{
    if (!may_touch(call, "touch get")) return DGX_TCL_ERROR;
    const int count = dgx_ge_ask_touch->touches(call->owner);
    if (count < 0) return dgx_tcl_errorf(call, "touch get: the last look was another's");
    if (n < 0 || n >= count) return dgx_tcl_errorf(call, "touch get: no touch %d, the last look found %d", (int)n, count);
    const int32_t v = dgx_ge_ask_touch->get(n, (dgx_ge_ask_touched_t)what);
    if (what != DGX_GE_TCL_WHAT_SIDE) return dgx_tcl_return_int(call, v);
    const char *word = v == DGX_GE_TOUCH_INSIDE ? "inside" : v == DGX_GE_TOUCH_BELOW ? "below" : v == DGX_GE_TOUCH_ABOVE ? "above" : v == DGX_GE_TOUCH_LEFT ? "left" : "right";
    return dgx_tcl_return_str(call, word, strlen(word));
}

dgx_tcl_status_t dgx_ge_tcl_touch_mask(dgx_tcl_call_t *call, int32_t m, dgx_ge_tcl_edge_t edge)
{
    if (!may_touch(call, "touch mask") || !within(call, "touch mask", m, 0, 15)) return DGX_TCL_ERROR;
    return dgx_tcl_return_int(call, dgx_ge_ask_touch->mask_edge(call->owner, m, (dgx_ge_ask_edge_t)edge));
}

dgx_tcl_status_t dgx_ge_tcl_touch_gap(dgx_tcl_call_t *call, int32_t m, dgx_ge_tcl_toward_t toward, int32_t reach, int32_t dx, int32_t dy, dgx_tcl_list_t only,
                                      dgx_tcl_list_t except)
{
    dgx_ge_only_t tiles;
    unsigned      side = 0;
    if (!may_touch(call, "touch gap") || !within(call, "touch gap: mask", m, 0, 15) || !within(call, "touch gap: -within", reach, 0, 255) ||
        !within(call, "touch gap: -dx", dx, INT16_MIN, INT16_MAX) || !within(call, "touch gap: -dy", dy, INT16_MIN, INT16_MAX) ||
        !only_of(call, "touch gap: -only", "touch gap: -except", only, except, &tiles))
        return DGX_TCL_ERROR;
    switch (toward) {
    case DGX_GE_TCL_TOWARD_BELOW: side = DGX_GE_TOUCH_BELOW; break;
    case DGX_GE_TCL_TOWARD_ABOVE: side = DGX_GE_TOUCH_ABOVE; break;
    case DGX_GE_TCL_TOWARD_LEFT: side = DGX_GE_TOUCH_LEFT; break;
    case DGX_GE_TCL_TOWARD_RIGHT: side = DGX_GE_TOUCH_RIGHT; break;
    case DGX_GE_TCL_TOWARD_FRONT: side = dgx_ge_actor_side(call->owner, 1); break;
    case DGX_GE_TCL_TOWARD_BACK: side = dgx_ge_actor_side(call->owner, -1); break;
    }
    return dgx_tcl_return_int(call, dgx_ge_ask_touch->gap(call->owner, m, side, reach, dx, dy, &tiles));
}

dgx_tcl_status_t dgx_ge_tcl_touch_out(dgx_tcl_call_t *call, int32_t m, int32_t way, int32_t most, dgx_tcl_list_t only, dgx_tcl_list_t except)
{
    dgx_ge_only_t tiles;
    if (!may_touch(call, "touch out") || !within(call, "touch out: mask", m, 0, 15) || !within(call, "touch out: way", way, 0, 2) ||
        !within(call, "touch out: -within", most, 0, 255) || !only_of(call, "touch out: -only", "touch out: -except", only, except, &tiles))
        return DGX_TCL_ERROR;
    return dgx_tcl_return_int(call, dgx_ge_ask_touch->out(call->owner, m, way == DGX_GE_TCL_WAY_LEFT ? -1 : way == DGX_GE_TCL_WAY_RIGHT, most, &tiles));
}

DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_contact_unwatch(dgx_tcl_call_t *call, int32_t m)
{
    dgx_tcl_status_t end;
    if (!begins(call, "contact unwatch", &end)) return end;
    if (!within(call, "contact unwatch: mask", m, 0, 15)) return DGX_TCL_ERROR;
    dgx_ge_actor_tcl_watch(call->owner, (uint8_t)m, 0, 0, 0xFF, 0xFF, 0, 0);
    return DGX_TCL_OK;
}

DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_hit(dgx_tcl_call_t *call, int32_t m, int32_t damage, int32_t event, int32_t recoil, dgx_tcl_ints_t on)
{
    uint16_t         bits;
    int32_t          sent, back;
    dgx_tcl_status_t end;

    if (!begins(call, "hit", &end)) return end;
    if (!within(call, "hit: mask", m, 0, 15) || !bits_of(call, "hit: mask", on, 15, &bits) || !within(call, "hit: -damage", damage, INT16_MIN, INT16_MAX) ||
        !named_event(call, "hit: -event", event, &sent) || !named_event(call, "hit: -recoil", recoil, &back))
        return DGX_TCL_ERROR;
    if (!bits) return dgx_tcl_errorf(call, "hit: mask %d on what?", (int)m);
    const dgx_ge_hit_t hit = {.mask = (uint8_t)m, .on = bits, .damage = (int16_t)damage, .event = (int16_t)sent, .recoil = (int16_t)back};
    if (!dgx_ge_actor_tcl_hit(call->owner, &hit)) return dgx_tcl_errorf(call, "hit: more than %d in one step (DGX_GE_ANIM_HITS)", DGX_GE_ANIM_HITS);
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_pocket_draw(dgx_tcl_call_t *call, int32_t p, int32_t k)
{
    dgx_tcl_status_t end;
    if (!begins(call, "pocket draw", &end)) return end;
    if (!a_point(call, "pocket draw: point", p) || !a_kind(call, "pocket draw: kind", k)) return DGX_TCL_ERROR;
    dgx_ge_actor_t *a = call->owner;
    dgx_ge_pockets_draw(a, p, k, a->due_ms); /* none there, or no hand free: nothing, as in the code */
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_pocket_stow(dgx_tcl_call_t *call, int32_t p)
{
    dgx_tcl_status_t end;
    if (!begins(call, "pocket stow", &end)) return end;
    if (!a_point(call, "pocket stow: point", p)) return DGX_TCL_ERROR;
    dgx_ge_pockets_stow(call->owner, p); /* nothing held there, or no room: nothing */
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_pocket_count(dgx_tcl_call_t *call, int32_t k)
{
    if (in_talk(call)) return dgx_tcl_errorf(call, "pocket count: not in a dialog, which has role count");
    if (!of_actor(call, "pocket count") || !may_ask(call, "pocket count") || !a_kind(call, "pocket count", k)) return DGX_TCL_ERROR;
    return dgx_tcl_return_int(call, dgx_ge_actor_tcl_count(call->owner, (uint16_t)k));
}

dgx_tcl_status_t dgx_ge_tcl_world_keep(dgx_tcl_call_t *call)
{
    dgx_tcl_status_t end;
    if (!begins(call, "world keep", &end)) return end;
    ((dgx_ge_actor_t *)call->owner)->keep = true;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_tell_holder(dgx_tcl_call_t *call, int32_t e)
{
    int32_t          event;
    dgx_tcl_status_t end;
    if (!begins(call, "tell holder", &end)) return end;
    if (!told_event(call, "tell holder", e, &event)) return DGX_TCL_ERROR;
    return told(call, dgx_ge_actor_tcl_say(call->owner, DGX_GE_ANIM_TELL, (uint8_t)event));
}

dgx_tcl_status_t dgx_ge_tcl_cell_tell(dgx_tcl_call_t *call, int32_t c, int32_t e, int32_t value)
{
    int32_t          event;
    dgx_tcl_status_t end;
    if (!begins(call, "cell tell", &end)) return end;
    if (!told_event(call, "cell tell", e, &event)) return DGX_TCL_ERROR;
    return told(call, dgx_ge_actor_tcl_say_with(call->owner, DGX_GE_ANIM_CELL, (uint8_t)event, (int32_t[DGX_GE_SAID]){c, value}));
}

dgx_tcl_status_t dgx_ge_tcl_cell_press(dgx_tcl_call_t *call, int32_t c)
{
    dgx_tcl_status_t end;
    if (!begins(call, "cell press", &end)) return end;
    return told(call, dgx_ge_actor_tcl_say_with(call->owner, DGX_GE_ANIM_PRESS, 0, (int32_t[DGX_GE_SAID]){c}));
}

dgx_tcl_status_t dgx_ge_tcl_cell_clear(dgx_tcl_call_t *call, int32_t c)
{
    dgx_tcl_status_t end;
    if (!begins(call, "cell clear", &end)) return end;
    return told(call, dgx_ge_actor_tcl_say_with(call->owner, DGX_GE_ANIM_CLEAR, 0, (int32_t[DGX_GE_SAID]){c}));
}

/* a question to the rooms of the map, or a word to them; an error in a game that has none */
static bool rooms_asked(dgx_tcl_call_t *call, const char *name, dgx_ge_ask_rooms_t what, int32_t a, int32_t b, int32_t c, int32_t *answer)
{
    if (!may_ask(call, name)) return false;
    if (!dgx_ge_ask_rooms.asks) {
        dgx_tcl_errorf(call, "%s: the game has given the scripts no rooms", name);
        return false;
    }
    *answer = dgx_ge_ask_rooms.asks(dgx_ge_ask_rooms.ctx, what, a, b, c);
    return true;
}

dgx_tcl_status_t dgx_ge_tcl_cell_at(dgx_tcl_call_t *call, int32_t room, int32_t column, int32_t row)
{
    int32_t v;
    return rooms_asked(call, "cell at", DGX_GE_ASK_CELL_AT, room, column, row, &v) ? dgx_tcl_return_int(call, v) : DGX_TCL_ERROR;
}

dgx_tcl_status_t dgx_ge_tcl_cell_tile(dgx_tcl_call_t *call, int32_t c)
{
    int32_t v;
    return rooms_asked(call, "cell tile", DGX_GE_ASK_CELL_TILE, c, 0, 0, &v) ? dgx_tcl_return_int(call, v) : DGX_TCL_ERROR;
}

dgx_tcl_status_t dgx_ge_tcl_cell_mod(dgx_tcl_call_t *call, int32_t c)
{
    int32_t v;
    return rooms_asked(call, "cell mod", DGX_GE_ASK_CELL_MOD, c, 0, 0, &v) ? dgx_tcl_return_int(call, v) : DGX_TCL_ERROR;
}

dgx_tcl_status_t dgx_ge_tcl_cell_put(dgx_tcl_call_t *call, int32_t c, int32_t tile, int32_t mod)
{
    int32_t          v;
    dgx_tcl_status_t end;
    if (!in_keys(call) && !begins(call, "cell put", &end)) return end;
    if (!within(call, "cell put", tile, 0, 255) || !within(call, "cell put", mod, 0, 255)) return DGX_TCL_ERROR;
    return rooms_asked(call, "cell put", DGX_GE_ASK_CELL_PUT, c, tile, mod, &v) ? DGX_TCL_OK : DGX_TCL_ERROR;
}

dgx_tcl_status_t dgx_ge_tcl_cell_floor(dgx_tcl_call_t *call, int32_t c)
{
    int32_t v;
    return rooms_asked(call, "cell floor", DGX_GE_ASK_CELL_FLOOR, c, 0, 0, &v) ? dgx_tcl_return_bool(call, v) : DGX_TCL_ERROR;
}

dgx_tcl_status_t dgx_ge_tcl_scene_shown(dgx_tcl_call_t *call)
{
    int32_t v;
    return rooms_asked(call, "scene shown", DGX_GE_ASK_SCENE_SHOWN, 0, 0, 0, &v) ? dgx_tcl_return_int(call, v) : DGX_TCL_ERROR;
}

_Static_assert(DGX_GE_TCL_BY_LEFT == (int)DGX_GE_SIDE_LEFT && DGX_GE_TCL_BY_RIGHT == (int)DGX_GE_SIDE_RIGHT && DGX_GE_TCL_BY_UP == (int)DGX_GE_SIDE_UP &&
                   DGX_GE_TCL_BY_DOWN == (int)DGX_GE_SIDE_DOWN,
               "the sides of a scene in the order of the graph");

dgx_tcl_status_t dgx_ge_tcl_scene_beside(dgx_tcl_call_t *call, int32_t room, dgx_ge_tcl_by_t by)
{
    int32_t v;
    return rooms_asked(call, "scene beside", DGX_GE_ASK_SCENE_BESIDE, room, by, 0, &v) ? dgx_tcl_return_int(call, v) : DGX_TCL_ERROR;
}

/* the cell whose life runs this script; -1: it is no life */
static int own_cell(const dgx_tcl_call_t *call)
{
    for (const dgx_ge_ask_life_t *l = dgx_ge_ask_lives; l; l = l->outer)
        if (l->actor == call->owner) return l->cell;
    return -1;
}

/* the scene of the graph the one that runs this script is in: a life, that of its cell; -1 not known */
static int own_scene(const dgx_tcl_call_t *call)
{
    const int cell = own_cell(call);
    if (cell < 0) return ((const dgx_ge_actor_t *)call->owner)->scene;
    return dgx_ge_ask_rooms.asks ? dgx_ge_ask_rooms.asks(dgx_ge_ask_rooms.ctx, DGX_GE_ASK_CELL_SCENE, cell, 0, 0) : -1;
}

dgx_tcl_status_t dgx_ge_tcl_cell_here(dgx_tcl_call_t *call)
{
    return somewhere(call, "cell here") ? dgx_tcl_return_int(call, own_cell(call)) : DGX_TCL_ERROR;
}

dgx_tcl_status_t dgx_ge_tcl_scene_here(dgx_tcl_call_t *call)
{
    int32_t v;
    if (!somewhere(call, "scene here") || !rooms_asked(call, "scene here", DGX_GE_ASK_SCENE_NUMBER, own_scene(call), 0, 0, &v)) return DGX_TCL_ERROR;
    return dgx_tcl_return_int(call, v);
}

dgx_tcl_status_t dgx_ge_tcl_scene_enter(dgx_tcl_call_t *call, int32_t room, int32_t dx, int32_t dy)
{
    int32_t          scene;
    dgx_tcl_status_t end;
    if (!begins(call, "scene enter", &end)) return end;
    if (!within(call, "scene enter", dx, INT16_MIN, INT16_MAX) || !within(call, "scene enter", dy, INT16_MIN, INT16_MAX) ||
        !rooms_asked(call, "scene enter", DGX_GE_ASK_SCENE_NUMBERED, room, 0, 0, &scene))
        return DGX_TCL_ERROR;
    return told(call, dgx_ge_actor_tcl_say_with(call->owner, DGX_GE_ANIM_ENTER, 0, (int32_t[DGX_GE_SAID]){scene, dx, dy}));
}

dgx_tcl_status_t dgx_ge_tcl_appear(dgx_tcl_call_t *call, int32_t k, int32_t e, float x, float y, bool left, dgx_tcl_list_t with, int32_t in)
{
    const size_t     n = dgx_tcl_list_count(with);
    int32_t          event;
    dgx_tcl_status_t end;

    if (!begins(call, "appear", &end)) return end;
    if (!a_kind(call, "appear: kind", k) || !told_event(call, "appear", e, &event)) return DGX_TCL_ERROR;
    /* a place of whole points within 32 bits; not a number is none */
    if (!(fabsf(x) < 2147483648.0f && fabsf(y) < 2147483648.0f)) return dgx_tcl_errorf(call, "appear: no place %g %g", (double)x, (double)y);
    if (n % 2) return dgx_tcl_errorf(call, "appear -with: {name number ...}, not %d words", (int)n);
    for (size_t i = 0; i < n; i += 2) {
        dgx_tcl_str_t name;
        int32_t       v;
        if (dgx_tcl_value_str(call, dgx_tcl_list_item(with, i), &name) != DGX_TCL_OK) return DGX_TCL_ERROR;
        if (dgx_tcl_list_int(call, with, i + 1, &v) != DGX_TCL_OK) return dgx_tcl_errorf(call, "appear -with: %s: not a whole number", name.text);
    }
    int32_t scene;
    if (in == INT32_MIN) scene = own_scene(call);
    else if (!rooms_asked(call, "appear -in", DGX_GE_ASK_SCENE_NUMBERED, in, 0, 0, &scene)) return DGX_TCL_ERROR;
    return told(call, dgx_ge_actor_tcl_appear(call->owner, (uint16_t)k, (uint8_t)event, x, y, left, scene, call, with));
}

dgx_tcl_status_t dgx_ge_tcl_vanish(dgx_tcl_call_t *call)
{
    dgx_tcl_status_t end;
    if (!begins(call, "vanish", &end)) return end;
    return told(call, dgx_ge_actor_tcl_say(call->owner, DGX_GE_ANIM_VANISH, 0));
}

/* the nearest one looked for, given to a method; cond NULL: any will do. The error of a method that failed is told already; the command ends with one too */
DGX_GE_STEP static dgx_tcl_status_t sense(dgx_tcl_call_t *call, const char *name, int32_t what, float radius, const dgx_tcl_proc_t *cond, dgx_tcl_proc_t into, bool seen)
{
    dgx_tcl_status_t end;
    if (!begins(call, name, &end)) return end;
    if (!within(call, name, what, SENSE_CELL, UINT16_MAX - 1)) return DGX_TCL_ERROR; /* 65535 is no kind */
    const char *const failed = dgx_ge_actor_tcl_sense(call->owner, what, radius, cond, into, seen);
    return failed ? dgx_tcl_errorf(call, "%s: its %s failed", name, failed) : DGX_TCL_OK;
}

DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_sense_find(dgx_tcl_call_t *call, int32_t what, float radius, dgx_tcl_proc_t into, bool seen)
{
    return sense(call, "sense find", what, radius, NULL, into, seen);
}

DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_sense_where(dgx_tcl_call_t *call, int32_t what, float radius, dgx_tcl_proc_t cond, dgx_tcl_proc_t into, bool seen)
{
    return sense(call, "sense where", what, radius, &cond, into, seen);
}

/* of the one a sense of this actor has found, in the methods that sense calls; elsewhere an error, whatever another looks for meanwhile */
DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_its(dgx_tcl_call_t *call, dgx_tcl_str_t name)
{
    dgx_tcl_number_t v;
    if (!of_actor(call, "its") || !may_ask(call, "its")) return DGX_TCL_ERROR;
    const ask_t asked = dgx_ge_actor_tcl_asked(call->owner);
    if (asked != ASK_CONDITION && asked != ASK_TAKING) return dgx_tcl_errorf(call, "its: %s is read only in the methods that sense calls", name.text);
    if (!dgx_ge_ask_its) return dgx_tcl_errorf(call, "its: %s of nobody: the sense has found none", name.text);
    if (!dgx_ge_actor_tcl_its(name, &v)) return dgx_tcl_errorf(call, "its: the one found has no %s", name.text);
    return v.is_float ? dgx_tcl_return_float(call, v.f) : dgx_tcl_return_int(call, v.i);
}

/* the velocity steered one of the ways, by the numbers of it */
static dgx_tcl_status_t steer(dgx_tcl_call_t *call, const char *name, unsigned way, const float v[STEER_EXPRS])
{
    dgx_tcl_status_t end;
    if (!begins(call, name, &end)) return end;
    dgx_ge_actor_tcl_steer(call->owner, way, v, 0);
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_steer_seek(dgx_tcl_call_t *call, float speed, float force, float dx, float dy)
{
    return steer(call, "steer seek", STEER_SEEK, (float[STEER_EXPRS]){speed, force, dx, dy});
}

dgx_tcl_status_t dgx_ge_tcl_steer_flee(dgx_tcl_call_t *call, float speed, float force, float dx, float dy)
{
    return steer(call, "steer flee", STEER_FLEE, (float[STEER_EXPRS]){speed, force, dx, dy});
}

dgx_tcl_status_t dgx_ge_tcl_steer_arrive(dgx_tcl_call_t *call, float speed, float force, float radius, float dx, float dy)
{
    return steer(call, "steer arrive", STEER_ARRIVE, (float[STEER_EXPRS]){speed, force, radius, dx, dy});
}

dgx_tcl_status_t dgx_ge_tcl_steer_pursue(dgx_tcl_call_t *call, float speed, float force, float dx, float dy, float vx, float vy)
{
    return steer(call, "steer pursue", STEER_PURSUE, (float[STEER_EXPRS]){speed, force, dx, dy, vx, vy});
}

dgx_tcl_status_t dgx_ge_tcl_steer_evade(dgx_tcl_call_t *call, float speed, float force, float dx, float dy, float vx, float vy)
{
    return steer(call, "steer evade", STEER_EVADE, (float[STEER_EXPRS]){speed, force, dx, dy, vx, vy});
}

/* the angle it goes at from now is the answer: the script keeps it for the next time */
dgx_tcl_status_t dgx_ge_tcl_steer_wander(dgx_tcl_call_t *call, float speed, float force, float spread, float angle)
{
    dgx_tcl_status_t end;
    if (!begins(call, "steer wander", &end)) return end;
    return dgx_tcl_return_int(call, dgx_ge_actor_tcl_steer(call->owner, STEER_WANDER, (float[STEER_EXPRS]){speed, force, spread}, angle));
}

/*
 * The end of the script, as the end of its method is: a transition waiting is taken first. Else on in the target, from
 * its start: a script (a method the class exports), whose row of the rules the actor is in from now, or a label (one it
 * does not), in the same script.
 */
DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_goto(dgx_tcl_call_t *call, dgx_tcl_proc_t target)
{
    dgx_tcl_status_t end;
    if (in_talk(call)) {
        if (!begins_to_tell(call, "goto", &end)) return end;
        dgx_ge_talk_tcl_left(call->owner);
        return dgx_tcl_jump(call, target);
    }
    if (!begins(call, "goto", &end)) return end;
    dgx_ge_actor_t      *a    = call->owner;
    const dgx_ge_anim_t *kind = a->anim;

    if (dgx_ge_actor_tcl_take_pending(a, true)) return into_script(call, a);
    for (int i = 0; i < kind->scripts; ++i)
        if (dgx_ge_anim_method(kind, i).id == target.id) {
            dgx_ge_actor_tcl_enter(a, i);
            return into_script(call, a);
        }
    return dgx_tcl_jump(call, target);
}

/* a branch point: a transition waiting for one is taken here, the rest of the method not run */
DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_branch(dgx_tcl_call_t *call)
{
    dgx_tcl_status_t end;
    if (!begins(call, "branch", &end)) return end;
    dgx_ge_actor_t *a = call->owner;
    return dgx_ge_actor_tcl_take_pending(a, false) ? into_script(call, a) : DGX_TCL_OK;
}

/*
 * The actor stays on its last frame until an event its rules name comes, whenever they say it is taken; a transition
 * waiting, or an event at once waiting, is taken here first.
 */
DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_hold(dgx_tcl_call_t *call)
{
    dgx_tcl_status_t end;
    if (!begins(call, "hold", &end)) return end;
    if (dgx_ge_actor_tcl_hold(call->owner)) return into_script(call, call->owner);
    return dgx_tcl_light_pause(call, TCL_PAUSE_HOLD);
}

dgx_tcl_status_t dgx_ge_tcl_go(dgx_tcl_call_t *call, int32_t e)
{
    if (!dgx_ge_tcl_in_step(call, "go")) return DGX_TCL_ERROR;
    return say(call, "go", DGX_GE_ANIM_SIGNAL, e);
}

/* the answer of the game: an integer when it is whole and within 32 bits, else a float */
DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_game(dgx_tcl_call_t *call, int32_t q)
{
    if (!may_ask(call, "game") || !within(call, "game", q, 0, 255)) return DGX_TCL_ERROR;
    const float v = dgx_ge_expr_ask ? dgx_ge_expr_ask(q, call->owner, dgx_ge_expr_ask_ctx) : 0;
    return v >= -2147483648.0f && v < 2147483648.0f && v == truncf(v) ? dgx_tcl_return_int(call, (int32_t)v) : dgx_tcl_return_float(call, v);
}

DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_rnd(dgx_tcl_call_t *call, int32_t n)
{
    if (!may_ask(call, "rnd")) return DGX_TCL_ERROR;
    return dgx_tcl_return_int(call, dgx_ge_ask_rnd(n));
}

/*
 * A number the scripts call a button by, last the greatest the command takes: those past the buttons of a pad and before
 * the pointer are none.
 */
DGX_GE_STEP static bool a_button(dgx_tcl_call_t *call, const char *name, int32_t b, int32_t last)
{
    if ((b >= 0 && b <= DGX_GE_TCL_BUTTON_R3) || (b >= DGX_GE_TCL_BUTTON_TAP && b <= last)) return true;
    dgx_tcl_errorf(call, "%s: %d, no button", name, (int)b);
    return false;
}

/* a button read one of the ways KEY_*: one of a pad, the pointer, or an arrow by the way it faces; the four arrows (32) are no one button */
DGX_GE_STEP static dgx_tcl_status_t key(dgx_tcl_call_t *call, const char *name, int32_t b, unsigned how)
{
    if (!may_ask(call, name) || !a_button(call, name, b, DGX_GE_TCL_BUTTON_BACK)) return DGX_TCL_ERROR;
    if ((b == KEY_FWD || b == KEY_BACK) && !of_actor(call, name)) return DGX_TCL_ERROR;
    return dgx_tcl_return_bool(call, dgx_ge_ask_key((unsigned)b | how << 5, call->owner));
}

DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_key_held(dgx_tcl_call_t *call, int32_t b)
{
    return key(call, "key held", b, KEY_HELD);
}

DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_key_fresh(dgx_tcl_call_t *call, int32_t b)
{
    return key(call, "key fresh", b, KEY_FRESH);
}

DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_key_pressed(dgx_tcl_call_t *call, int32_t b)
{
    return key(call, "key pressed", b, KEY_PRESSED);
}

_Static_assert(DGX_GE_TCL_A_LX == (int)DGX_GE_AXIS_LX && DGX_GE_TCL_A_LY == (int)DGX_GE_AXIS_LY && DGX_GE_TCL_A_RX == (int)DGX_GE_AXIS_RX &&
                   DGX_GE_TCL_A_RY == (int)DGX_GE_AXIS_RY && DGX_GE_TCL_A_LT == (int)DGX_GE_AXIS_LT && DGX_GE_TCL_A_RT == (int)DGX_GE_AXIS_RT,
               "the axes of key axis are those of the input, in its order");
DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_key_axis(dgx_tcl_call_t *call, dgx_ge_tcl_a_t a)
{
    if (!may_ask(call, "key axis")) return DGX_TCL_ERROR;
    return dgx_tcl_return_float(call, dgx_ge_ask_axis(a));
}

_Static_assert(DGX_GE_TCL_BUTTON_FWD == (int)KEY_FWD && DGX_GE_TCL_BUTTON_BACK == (int)KEY_BACK && DGX_GE_TCL_BUTTON_TAP == (int)KEY_TAP,
               "fwd and back are bits of the buttons used, tap is none of them");
DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_key_use(dgx_tcl_call_t *call, dgx_tcl_ints_t keys)
{
    uint32_t bits = 0;
    if (!of_keys(call, "key use")) return DGX_TCL_ERROR;
    if (!keys.count) return dgx_tcl_errorf(call, "key use: no button");
    for (uint32_t i = 0; i < keys.count; ++i) {
        const int32_t b = keys.items[i];
        if (b == DGX_GE_TCL_BUTTON_TAP) return dgx_tcl_errorf(call, "key use: %d, the pointer: no button", (int)b);
        if (!a_button(call, "key use", b, DGX_GE_TCL_BUTTON_ARROWS)) return DGX_TCL_ERROR;
        bits |= b == DGX_GE_TCL_BUTTON_ARROWS ? DGX_GE_KEY_LEFT | DGX_GE_KEY_RIGHT | DGX_GE_KEY_UP | DGX_GE_KEY_DOWN : 1u << b;
    }
    dgx_ge_actor_tcl_use(call->owner, bits);
    return DGX_TCL_OK;
}

/* something told to the game with one number beside it, by a step or by the rules of keys, which `begins` has let be */
DGX_GE_STEP static dgx_tcl_status_t tell_from(dgx_tcl_call_t *call, dgx_ge_anim_say_t what, uint8_t value, int32_t said)
{
    if (!in_keys(call)) return told(call, dgx_ge_actor_tcl_say_with(call->owner, what, value, (int32_t[DGX_GE_SAID]){said}));
    dgx_ge_actor_tcl_keys_say(call->owner, what, value, said);
    return DGX_TCL_OK;
}

#define WHO_ITSELF (-2)              /* send with no -to */
#define NOT_HELD   (-2147483647 - 1) /* send with no -held */

/* to itself, the steps of the script the event leads to are made here, inside the method, which goes on after them */
DGX_GE_STEP dgx_tcl_status_t dgx_ge_tcl_send(dgx_tcl_call_t *call, int32_t e, int32_t to, int32_t held)
{
    int32_t          event;
    dgx_tcl_status_t end;
    if (to == WHO_ITSELF && held == NOT_HELD) {
        if (!of_keys(call, "send") || !told_event(call, "send", e, &event)) return DGX_TCL_ERROR;
        dgx_ge_actor_tcl_send(call->owner, event);
        return DGX_TCL_OK;
    }
    if (!in_keys(call) && !begins(call, "send", &end)) return end;
    if (!told_event(call, "send", e, &event)) return DGX_TCL_ERROR;
    if (held != NOT_HELD) {
        if (to != WHO_ITSELF) return dgx_tcl_errorf(call, "send: both -to and -held");
        if (!a_point(call, "send: -held", held)) return DGX_TCL_ERROR;
        return dgx_ge_actor_held(call->owner, held) ? tell_from(call, DGX_GE_ANIM_HELD, (uint8_t)event, held) : DGX_TCL_OK;
    }
    if (!within(call, "send: -to", to, DGX_GE_TCL_WHO_HOLDER, 254)) return DGX_TCL_ERROR;
    return to == DGX_GE_TCL_WHO_HOLDER ? tell_from(call, DGX_GE_ANIM_TELL, (uint8_t)event, 0) : tell_from(call, DGX_GE_ANIM_SEND, (uint8_t)event, to);
}

dgx_tcl_status_t dgx_ge_tcl_talk(dgx_tcl_call_t *call, int32_t t)
{
    dgx_tcl_status_t end;
    if (!in_keys(call) && !begins(call, "talk", &end)) return end;
    if (!within(call, "talk", t, 0, UINT16_MAX - 1)) return DGX_TCL_ERROR; /* 65535 is none, as for a thing taken */
    return tell_from(call, DGX_GE_ANIM_TALK, 0, t);
}

#define NO_MUSIC 255 /* the number that stops the music */

/* a message of the music: its number, up to the most it may be, and the ms of the fade */
static dgx_tcl_status_t music(dgx_tcl_call_t *call, const char *name, dgx_ge_anim_say_t what, int32_t n, int32_t most, int32_t fade)
{
    dgx_tcl_status_t end;
    if (!begins_to_tell(call, name, &end)) return end;
    if (!within(call, name, n, 0, most)) return DGX_TCL_ERROR;
    if (fade < 0 || fade > UINT16_MAX) return dgx_tcl_errorf(call, "%s: -fade %d, not within 0..65535", name, (int)fade);
    return told(call, dgx_ge_actor_tcl_say_with(call->owner, what, (uint8_t)n, (int32_t[DGX_GE_SAID]){fade}));
}

dgx_tcl_status_t dgx_ge_tcl_music_play(dgx_tcl_call_t *call, int32_t m, int32_t fade)
{
    return music(call, "music play", DGX_GE_ANIM_MUSIC, m, NO_MUSIC - 1, fade);
}

dgx_tcl_status_t dgx_ge_tcl_music_stop(dgx_tcl_call_t *call, int32_t fade)
{
    return music(call, "music stop", DGX_GE_ANIM_MUSIC, NO_MUSIC, NO_MUSIC, fade);
}

dgx_tcl_status_t dgx_ge_tcl_music_volume(dgx_tcl_call_t *call, int32_t percent, int32_t fade)
{
    return music(call, "music volume", DGX_GE_ANIM_MUSIC_LEVEL, percent, 100, fade);
}

dgx_tcl_status_t dgx_ge_tcl_music_playing(dgx_tcl_call_t *call)
{
    if (!may_ask(call, "music playing")) return DGX_TCL_ERROR;
    return dgx_tcl_return_int(call, dgx_ge_ask_music());
}

/* a message of a timer of the pack, one of its 255 at most */
static dgx_tcl_status_t timer(dgx_tcl_call_t *call, const char *name, dgx_ge_anim_say_t what, int32_t t)
{
    dgx_tcl_status_t end;
    if (!begins_to_tell(call, name, &end)) return end;
    if (!within(call, name, t, 0, 254)) return DGX_TCL_ERROR;
    return told(call, dgx_ge_actor_tcl_say(call->owner, what, (uint8_t)t));
}

dgx_tcl_status_t dgx_ge_tcl_timer_start(dgx_tcl_call_t *call, int32_t t)
{
    return timer(call, "timer start", DGX_GE_ANIM_TIMER_START, t);
}

dgx_tcl_status_t dgx_ge_tcl_timer_stop(dgx_tcl_call_t *call, int32_t t)
{
    return timer(call, "timer stop", DGX_GE_ANIM_TIMER_STOP, t);
}

dgx_tcl_status_t dgx_ge_tcl_timer_hold(dgx_tcl_call_t *call, int32_t t)
{
    return timer(call, "timer hold", DGX_GE_ANIM_TIMER_HOLD, t);
}

dgx_tcl_status_t dgx_ge_tcl_timer_go(dgx_tcl_call_t *call, int32_t t)
{
    return timer(call, "timer go", DGX_GE_ANIM_TIMER_GO, t);
}

/* at the moment of the step or of the tick */
dgx_tcl_status_t dgx_ge_tcl_timer_ms(dgx_tcl_call_t *call, int32_t t)
{
    if (!of_actor(call, "timer ms") || !may_ask(call, "timer ms") || !within(call, "timer ms", t, 0, 254)) return DGX_TCL_ERROR;
    return dgx_tcl_return_int(call, dgx_ge_ask_timer((unsigned)t, dgx_ge_actor_tcl_moment(call->owner)));
}

/* before a script writes a variable of the game: a rehearsal leaves it as it is, one that may not is refused; ctx, the values */
DGX_GE_STEP static dgx_tcl_write_t var_write(void *ctx, void *owner, int field, const dgx_tcl_field_value_t *value)
{
    const int32_t *values = ctx;
    if (!may_write(owner, "a variable of the game")) return DGX_TCL_WRITE_REFUSE;
    return dgx_ge_actor_tcl_var_set(owner, field, value->number.i != values[field]) ? DGX_TCL_WRITE_IT : DGX_TCL_WRITE_SKIP;
}

bool dgx_ge_game_vars_link(struct dgx_tcl_t *tcl, const dgx_ge_vars_t *vars, const dgx_tcl_struct_t *desc)
{
    if (!vars || !desc || desc->count != vars->count) return false;
    for (int i = 0; i < desc->count; ++i)
        if (desc->fields[i].kind != DGX_TCL_FIELD_INT32 || desc->fields[i].offset != (uint32_t)i * sizeof vars->values[0]) return false;
    return dgx_tcl_link_struct(tcl, "game", vars->values, desc, NULL, vars->values) == DGX_TCL_OK &&
           dgx_tcl_link_before(tcl, "game", var_write) == DGX_TCL_OK;
}

