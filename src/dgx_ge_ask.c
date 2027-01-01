#include "dgx_ge_ask.h"
#include "dgx_ge_step.h"
#include "dgx_ge_timers.h"

uint32_t                *dgx_ge_dice;
const dgx_ge_its_t      *dgx_ge_ask_its;
dgx_ge_ask_rooms_of_t    dgx_ge_ask_rooms;
const dgx_ge_ask_touch_t *dgx_ge_ask_touch;
const dgx_ge_ask_life_t *dgx_ge_ask_lives;
dgx_ge_ask_fn            dgx_ge_expr_ask;
void                    *dgx_ge_expr_ask_ctx;
const dgx_ge_input_t    *dgx_ge_expr_input;
const fm_synth_output_t *dgx_ge_expr_sound;
dgx_ge_vars_t           *dgx_ge_game_vars; /* dgx_ge_game.h */

DGX_GE_STEP uint32_t dgx_ge_ask_arrow(const dgx_ge_actor_t *who, bool back)
{
    if (!who) return 0;
    int32_t x = back ? -1 : 1, y = 0;
    dgx_ge_orient_apply(dgx_ge_actor_orient(who), &x, &y);
    return x > 0 ? DGX_GE_KEY_RIGHT : x < 0 ? DGX_GE_KEY_LEFT : y > 0 ? DGX_GE_KEY_DOWN : DGX_GE_KEY_UP;
}

DGX_GE_STEP bool dgx_ge_ask_key(unsigned code, const dgx_ge_actor_t *who)
{
    const dgx_ge_input_t *in = dgx_ge_expr_input;
    const unsigned        k = code & 31u, how = code >> 5 & 3u;
    const uint32_t        key = k == KEY_FWD ? dgx_ge_ask_arrow(who, false) : k == KEY_BACK ? dgx_ge_ask_arrow(who, true) : k < 30 ? 1u << k : 0;
    if (!in) return false;
    if (k == KEY_TAP) return how == KEY_PRESSED ? in->pointer.pressed : in->pointer.down; /* the pointer: used by none */
    const uint32_t keys = how == KEY_HELD ? in->held : how == KEY_FRESH ? in->held & ~in->used : how == KEY_PRESSED ? in->pressed : 0;
    return (keys & key) != 0;
}

DGX_GE_STEP float dgx_ge_ask_axis(unsigned axis)
{
    return dgx_ge_expr_input && axis < DGX_GE_AXES ? dgx_ge_expr_input->axes[axis] * (1.0f / DGX_GE_AXIS_MAX) : 0;
}

DGX_GE_STEP int32_t dgx_ge_ask_rnd(int32_t n)
{
    if (!dgx_ge_dice || n < 0) return 0;
    *dgx_ge_dice = *dgx_ge_dice * 214013u + 2531011u;
    return (int32_t)((*dgx_ge_dice >> 16) % ((uint32_t)n + 1));
}

int32_t dgx_ge_ask_timer(unsigned name, uint32_t at_ms)
{
    return dgx_ge_timers_elapsed(dgx_ge_timers_seen, (int)name, at_ms);
}

int32_t dgx_ge_ask_music(void)
{
    return fm_synth_output_music_now(dgx_ge_expr_sound);
}
