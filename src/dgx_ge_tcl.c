/*
 * The commands in C of an actor of Tcl (src/tcl/dgx_ge_actor.tcmd, dgx_ge_music.tcmd, dgx_ge_timer.tcmd): the functions
 * dgx_tclc -H declares for them. The owner of each is the actor whose light context runs the method of its script
 * (dgx_ge_anim.c, tcl_steps). A frame, the moves between frames, signals and sounds, and the transitions do what the
 * steps of the code do, with the params, the fields, the turns and the velocities; the other commands do nothing yet
 * and answer OK.
 * Copyright (c) 2026 Anton Petrusevich
 *     Author: Anton Petrusevich
 */
#if DGX_GE_TCL

#include "dgx_ge_actor_cmds.h"
#include "dgx_ge_actor_tcl.h"
#include "dgx_ge_music_cmds.h"
#include "dgx_ge_timer_cmds.h"

/*
 * The method of the script the actor is in now run in place of the one that runs, from its start: the light context
 * goes on in it, not entered again. As DGX has it for any jump, one made inside a catch or a try, or in a body that a
 * command of C runs, takes effect only when that procedure ends. A jump made in a procedure or a method that the script
 * called replaces only that one, so the transitions belong in the method of the script itself.
 */
static dgx_tcl_status_t into_script(dgx_tcl_call_t *call, dgx_ge_actor_t *a)
{
    a->entering = false;
    return dgx_tcl_jump(call, a->anim->methods[a->script]);
}

bool dgx_ge_tcl_owner_fits(void)
{
    return dgx_ge_tcl_commands.owner && dgx_ge_tcl_commands.owner->nparams <= DGX_GE_ANIM_PARAMS;
}

bool dgx_ge_tcl_event(dgx_tcl_call_t *call, const char *name, int32_t word, int32_t *event)
{
    const dgx_ge_anim_t *kind  = ((const dgx_ge_actor_t *)call->owner)->anim;
    const int            count = kind->event_of ? kind->event_names : kind->events;

    if (word < -1 || word >= count) {
        dgx_tcl_errorf(call, "%s: no event %d", name, (int)word);
        return false;
    }
    *event = word < 0 || !kind->event_of ? word : kind->event_of[word];
    return true;
}

bool dgx_ge_tcl_in_step(dgx_tcl_call_t *call, const char *name)
{
    /* the engine calls no method but those of the scripts, so every command is made in a step */
    (void)call, (void)name;
    return true;
}

/* what the scripts read of the actor: the place in points of the scene, the velocity along its own axes, the time of the step */
dgx_tcl_number_t dgx_ge_tcl_field_get(void *owner, uint32_t field)
{
    const dgx_ge_actor_t *a = owner;
    float                 vx = (float)a->vx / 256.0f, vy = (float)a->vy / 256.0f;

    switch ((dgx_ge_tcl_field_t)field) {
    case DGX_GE_TCL_FIELD_X: return dgx_tcl_number_float((float)a->x / 256.0f);
    case DGX_GE_TCL_FIELD_Y: return dgx_tcl_number_float((float)a->y / 256.0f);
    case DGX_GE_TCL_FIELD_VX:
    case DGX_GE_TCL_FIELD_VY:
        dgx_ge_orient_apply_f(dgx_ge_orient_inverse(dgx_ge_actor_orient(a)), &vx, &vy);
        return dgx_tcl_number_float(field == DGX_GE_TCL_FIELD_VX ? vx : vy);
    case DGX_GE_TCL_FIELD_NOW: return dgx_tcl_number_float((float)((double)a->due_ms / 1000.0));
    case DGX_GE_TCL_FIELD_IMAGE: return dgx_tcl_number_int(a->image);
    case DGX_GE_TCL_FIELD_AMOUNT: return dgx_tcl_number_int(a->amount);
    case DGX_GE_TCL_FIELD_ROTATION: return dgx_tcl_number_int(dgx_ge_actor_rotation(a));
    }
    return dgx_tcl_number_int(0);
}

/* a param written by a script: the game is told of the change, a rehearsal tells nobody */
dgx_tcl_status_t dgx_ge_tcl_param_set(void *owner, uint32_t param, int32_t value)
{
    if (param >= DGX_GE_ANIM_PARAMS) return DGX_TCL_ERROR; /* never: a class with more variables than the actor holds is not loaded */
    dgx_ge_actor_tcl_param_set(owner, (int)param, value);
    return DGX_TCL_OK;
}

/*
 * A picture for so many ms, moved by -at {dx dy} from the actor (forward and down of its axes): the step ends, the
 * light context pauses and the machine adds the time. An event at once waiting is taken first, in turn: when it leads
 * into a new script, that script goes on from this moment instead, with no picture of this one. The time is kept
 * within 1..65535 ms and the picture within -1..32767, as those of the code are.
 */
dgx_tcl_status_t dgx_ge_tcl_frame(dgx_tcl_call_t *call, int32_t img, int32_t ms, dgx_tcl_list_t at)
{
    dgx_ge_actor_t *a  = call->owner;
    int32_t         dx = 0, dy = 0;
    const size_t    n  = dgx_tcl_list_count(at);

    if (n != 0 && n != 2) return dgx_tcl_errorf(call, "frame -at: {dx dy}, not %d words", (int)n);
    if (n == 2 && (dgx_tcl_list_int(call, at, 0, &dx) != DGX_TCL_OK || dgx_tcl_list_int(call, at, 1, &dy) != DGX_TCL_OK)) return DGX_TCL_ERROR;
    if (dx < -128 || dx > 127 || dy < -128 || dy > 127) return dgx_tcl_errorf(call, "frame -at: %d %d, not within -128..127", (int)dx, (int)dy);
    if (dgx_ge_actor_tcl_take_now(a)) return into_script(call, a);
    a->image    = (int16_t)(img < -1 ? -1 : img > INT16_MAX ? INT16_MAX : img);
    a->image_dx = (int8_t)dx;
    a->image_dy = (int8_t)dy;
    a->framed   = true;
    ++a->made;
    return dgx_tcl_light_pause(call, ms < 1 ? 1 : ms > 65535 ? 65535 : ms);
}

/* moved forward and down so many points, of its axes as it faces now; a path goes on from the new place */
static void move_by(dgx_ge_actor_t *a, int32_t dx, int32_t dy)
{
    dgx_ge_orient_apply(dgx_ge_actor_orient(a), &dx, &dy);
    a->x += dx, a->y += dy;
    a->path_x += dx, a->path_y += dy;
}

/* points of a move, as many as a step of the code moves by */
static bool a_move(dgx_tcl_call_t *call, const char *name, int32_t n)
{
    if (n >= -128 && n <= 127) return true;
    dgx_tcl_errorf(call, "%s: %d, not within -128..127", name, (int)n);
    return false;
}

dgx_tcl_status_t dgx_ge_tcl_dx(dgx_tcl_call_t *call, int32_t n)
{
    if (!a_move(call, "dx", n)) return DGX_TCL_ERROR;
    move_by(call->owner, n * 256, 0);
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_dy(dgx_tcl_call_t *call, int32_t n)
{
    if (!a_move(call, "dy", n)) return DGX_TCL_ERROR;
    move_by(call->owner, 0, n * 256);
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_flip(dgx_tcl_call_t *call)
{
    dgx_ge_actor_t *a = call->owner;
    a->flip           = !a->flip;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_rotate(dgx_tcl_call_t *call, float degrees, bool to)
{
    dgx_ge_actor_tcl_rotate(call->owner, degrees, to);
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_velocity(dgx_tcl_call_t *call, float x, float y)
{
    dgx_ge_actor_tcl_move_by(call->owner, x, y, false);
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_accel(dgx_tcl_call_t *call, float x, float y)
{
    dgx_ge_actor_tcl_move_by(call->owner, x, y, true);
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_path(dgx_tcl_call_t *call, dgx_tcl_proc_t x, dgx_tcl_proc_t y)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_masks(dgx_tcl_call_t *call, dgx_tcl_ints_t list)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_carry(dgx_tcl_call_t *call, int32_t p, int32_t img)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_release(dgx_tcl_call_t *call, int32_t p, float vx, float vy)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_shoot(dgx_tcl_call_t *call, int32_t p, int32_t k, float vx, float vy)
{
    (void)call;
    return DGX_TCL_OK;
}

/*
 * A signal or a sound told to the game at the moment of the step: an event at once that its answer sends to the actor
 * leads into the new script from here, the rest of this method not run.
 */
static dgx_tcl_status_t say(dgx_tcl_call_t *call, const char *name, dgx_ge_anim_say_t what, int32_t n)
{
    dgx_ge_actor_t *a = call->owner;
    if (n < 0 || n > 255) return dgx_tcl_errorf(call, "%s: %d, not within 0..255", name, (int)n);
    return dgx_ge_actor_tcl_say(a, what, (uint8_t)n) ? into_script(call, a) : DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_signal(dgx_tcl_call_t *call, int32_t n)
{
    return say(call, "signal", DGX_GE_ANIM_SIGNAL, n);
}

dgx_tcl_status_t dgx_ge_tcl_sound(dgx_tcl_call_t *call, int32_t n)
{
    return say(call, "sound", DGX_GE_ANIM_SOUND, n);
}

dgx_tcl_status_t dgx_ge_tcl_tint(dgx_tcl_call_t *call, int32_t layer, int32_t rgb, int32_t amount)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_on(dgx_tcl_call_t *call, int32_t e)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_off(dgx_tcl_call_t *call)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_watch(dgx_tcl_call_t *call, int32_t m, dgx_ge_tcl_side_t side, int32_t within, int32_t on, int32_t off, int32_t first)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_unwatch(dgx_tcl_call_t *call, int32_t m)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_hit(dgx_tcl_call_t *call, int32_t m, int32_t damage, int32_t event, int32_t recoil, dgx_tcl_ints_t on)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_draw(dgx_tcl_call_t *call, int32_t p, int32_t k)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_stow(dgx_tcl_call_t *call, int32_t p)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_count(dgx_tcl_call_t *call, int32_t k)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_keep(dgx_tcl_call_t *call)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_holder(dgx_tcl_call_t *call, int32_t e)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_tell(dgx_tcl_call_t *call, int32_t c, int32_t e, int32_t value)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_press(dgx_tcl_call_t *call, int32_t c)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_clear(dgx_tcl_call_t *call, int32_t c)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_appear(dgx_tcl_call_t *call, int32_t k, int32_t e, float x, float y, bool left, dgx_tcl_list_t with)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_vanish(dgx_tcl_call_t *call)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_find(dgx_tcl_call_t *call, dgx_tcl_str_t what, float radius, dgx_tcl_proc_t into, bool seen)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_where(dgx_tcl_call_t *call, dgx_tcl_str_t what, float radius, dgx_tcl_proc_t cond, dgx_tcl_proc_t into, bool seen)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_its(dgx_tcl_call_t *call, dgx_tcl_str_t name)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_seek(dgx_tcl_call_t *call, float speed, float force, float dx, float dy)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_flee(dgx_tcl_call_t *call, float speed, float force, float dx, float dy)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_arrive(dgx_tcl_call_t *call, float speed, float force, float radius, float dx, float dy)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_pursue(dgx_tcl_call_t *call, float speed, float force, float dx, float dy, float vx, float vy)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_evade(dgx_tcl_call_t *call, float speed, float force, float dx, float dy, float vx, float vy)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_wander(dgx_tcl_call_t *call, float speed, float force, float spread, float angle)
{
    (void)call;
    return DGX_TCL_OK;
}

/*
 * The end of the script, as the end of its method is: a transition waiting is taken first. Else on in the target, from
 * its start: a script (a method the class exports), whose row of the rules the actor is in from now, or a label (one it
 * does not), in the same script.
 */
dgx_tcl_status_t dgx_ge_tcl_goto(dgx_tcl_call_t *call, dgx_tcl_proc_t target)
{
    dgx_ge_actor_t      *a    = call->owner;
    const dgx_ge_anim_t *kind = a->anim;

    if (dgx_ge_actor_tcl_take_pending(a, true)) return into_script(call, a);
    for (int i = 0; i < kind->scripts; ++i)
        if (kind->methods[i].id == target.id) {
            dgx_ge_actor_tcl_enter(a, i);
            return into_script(call, a);
        }
    return dgx_tcl_jump(call, target);
}

/* a branch point: a transition waiting for one is taken here, the rest of the method not run */
dgx_tcl_status_t dgx_ge_tcl_branch(dgx_tcl_call_t *call)
{
    dgx_ge_actor_t *a = call->owner;
    return dgx_ge_actor_tcl_take_pending(a, false) ? into_script(call, a) : DGX_TCL_OK;
}

/*
 * The actor stays on its last frame until an event its rules name comes, whenever they say it is taken; a transition
 * waiting, or an event at once waiting, is taken here first.
 */
dgx_tcl_status_t dgx_ge_tcl_hold(dgx_tcl_call_t *call)
{
    dgx_ge_actor_t *a = call->owner;
    if (dgx_ge_actor_tcl_hold(a)) return into_script(call, a);
    a->holding = true;
    return dgx_tcl_light_pause(call, 0);
}

dgx_tcl_status_t dgx_ge_tcl_go(dgx_tcl_call_t *call, int32_t e)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_game(dgx_tcl_call_t *call, int32_t q)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_rnd(dgx_tcl_call_t *call, int32_t n)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_held(dgx_tcl_call_t *call, int32_t b)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_fresh(dgx_tcl_call_t *call, int32_t b)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_pressed(dgx_tcl_call_t *call, int32_t b)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_axis(dgx_tcl_call_t *call, dgx_ge_tcl_a_t a)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_use(dgx_tcl_call_t *call, dgx_tcl_ints_t keys)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_send(dgx_tcl_call_t *call, int32_t e)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_music_play(dgx_tcl_call_t *call, int32_t m, int32_t fade)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_music_stop(dgx_tcl_call_t *call, int32_t fade)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_music_volume(dgx_tcl_call_t *call, int32_t percent, int32_t fade)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_music_playing(dgx_tcl_call_t *call)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_timer_start(dgx_tcl_call_t *call, int32_t t)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_timer_stop(dgx_tcl_call_t *call, int32_t t)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_timer_hold(dgx_tcl_call_t *call, int32_t t)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_timer_go(dgx_tcl_call_t *call, int32_t t)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_timer_ms(dgx_tcl_call_t *call, int32_t t)
{
    (void)call;
    return DGX_TCL_OK;
}

#endif /* DGX_GE_TCL */
