/* A game of 0.7 that has the output of sounds from dgx_ge_anim.h alone, or from dgx_ge_layout.h: it never named dgx_ge_sound.h. */
#ifdef FROM_LAYOUT
#include "dgx_ge_layout.h"
#else
#include "dgx_ge_anim.h"
#endif

static dgx_ge_sound_t out = {.play = NULL};

void game_sound(int sound);
void game_sound(int sound)
{
    dgx_ge_expr_sound = &out;
    dgx_ge_sound_play(&out, sound);
    dgx_ge_anim_said_sound(&out, DGX_GE_ANIM_SOUND, (uint8_t)sound);
    dgx_ge_sound_music(dgx_ge_expr_sound, -1, 300);
}
