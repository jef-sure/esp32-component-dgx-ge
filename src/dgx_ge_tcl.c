/*
 * The commands in C of an actor of Tcl (src/tcl/dgx_ge_actor.tcmd, dgx_ge_music.tcmd, dgx_ge_timer.tcmd): the functions
 * dgx_tclc -H declares for them. The set is described and linked; the steps themselves come with the machine of the
 * actor, so each command here does nothing yet and answers OK, a field reads 0 and a param is taken.
 * Copyright (c) 2026 Anton Petrusevich
 *     Author: Anton Petrusevich
 */
#if DGX_GE_TCL

#include "dgx_ge_actor_cmds.h"
#include "dgx_ge_music_cmds.h"
#include "dgx_ge_timer_cmds.h"

dgx_tcl_number_t dgx_ge_tcl_field_get(void *owner, uint32_t field)
{
    (void)owner;
    (void)field;
    return dgx_tcl_number_int(0);
}

dgx_tcl_status_t dgx_ge_tcl_param_set(void *owner, uint32_t param, int32_t value)
{
    (void)owner;
    (void)param;
    (void)value;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_frame(dgx_tcl_call_t *call, int32_t img, int32_t ms, dgx_tcl_list_t at)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_dx(dgx_tcl_call_t *call, int32_t n)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_dy(dgx_tcl_call_t *call, int32_t n)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_flip(dgx_tcl_call_t *call)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_rotate(dgx_tcl_call_t *call, float degrees, bool to)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_velocity(dgx_tcl_call_t *call, float x, float y)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_accel(dgx_tcl_call_t *call, float x, float y)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_path(dgx_tcl_call_t *call, dgx_tcl_proc_t x, dgx_tcl_proc_t y)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_masks(dgx_tcl_call_t *call, dgx_tcl_list_t args)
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

dgx_tcl_status_t dgx_ge_tcl_signal(dgx_tcl_call_t *call, int32_t n)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_sound(dgx_tcl_call_t *call, int32_t n)
{
    (void)call;
    return DGX_TCL_OK;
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

dgx_tcl_status_t dgx_ge_tcl_hit(dgx_tcl_call_t *call, int32_t m, int32_t damage, int32_t event, int32_t recoil, dgx_tcl_list_t on)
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

dgx_tcl_status_t dgx_ge_tcl_goto(dgx_tcl_call_t *call, dgx_tcl_proc_t target)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_branch(dgx_tcl_call_t *call)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_hold(dgx_tcl_call_t *call)
{
    (void)call;
    return DGX_TCL_OK;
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

dgx_tcl_status_t dgx_ge_tcl_held(dgx_tcl_call_t *call, dgx_ge_tcl_b_t b)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_fresh(dgx_tcl_call_t *call, dgx_ge_tcl_b_t b)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_pressed(dgx_tcl_call_t *call, dgx_ge_tcl_b_t b)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_axis(dgx_tcl_call_t *call, dgx_ge_tcl_a_t a)
{
    (void)call;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_use(dgx_tcl_call_t *call, dgx_tcl_list_t args)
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
