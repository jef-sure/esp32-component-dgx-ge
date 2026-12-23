/* The other file of the game of test_new_names.c: fm-synthesizer alone, no header of the engine. */
#include "fm_synth_mixer.h"

bool setup(fm_synth_mixer_t *mixer, const fm_synth_sounds_t *sounds);
int  board_volume(struct fm_synth_mixer *mixer);

bool setup(fm_synth_mixer_t *mixer, const fm_synth_sounds_t *sounds)
{
    mixer->sounds = sounds, mixer->volume = 9;
    return true;
}

int board_volume(struct fm_synth_mixer *mixer)
{
    return mixer->volume;
}
