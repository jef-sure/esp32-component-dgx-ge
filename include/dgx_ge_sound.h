#pragma once

#include "fm_synth_output.h"

/*
 * The output of sounds of a game is that of fm-synthesizer, fm_synth_output_t (fm_synth_output.h tells of it: its
 * functions, an output that is not there, one of the game's own). What of it is the engine's:
 *
 * A sound is a number of the pack (<PREFIX>_SOUND_<name>, Pack.add_sound). The steps "sound N" of scripts reach the
 * game (DGX_GE_ANIM_SOUND), which hands them on to its output. Mostly the output is the mixer of fm-synthesizer
 * (fm_synth_mixer_output, fm_synth_output_open), whose samples a board sends to its speaker (jef-sure/boards).
 *
 * A music (<PREFIX>_MUSIC_<name>, Pack.add_music) plays one at a time, apart from the sounds: "music <name>", "music
 * stop" and "music volume" of scripts reach the game (DGX_GE_ANIM_MUSIC, DGX_GE_ANIM_MUSIC_LEVEL), which hands them on
 * to its output (dgx_ge_anim_said_sound does it all). Which one plays now (music_now) is what the expression "music" of
 * scripts reads (dgx_ge_expr_sound), so a script waits for a music to end with no C. With an output without music none
 * plays.
 *
 * The names below are those of the engine up to 0.7, kept for all of 0.8.x: each is the new name written another way,
 * so the two may stand side by side. They leave in 0.9.0. Write instead:
 *     dgx_ge_sound_t                 fm_synth_output_t
 *     dgx_ge_sound_play, _stop       fm_synth_output_play, _stop
 *     dgx_ge_sound_music*            fm_synth_output_music*
 */
typedef fm_synth_output_t dgx_ge_sound_t;

#define dgx_ge_sound_play        fm_synth_output_play
#define dgx_ge_sound_stop        fm_synth_output_stop
#define dgx_ge_sound_music       fm_synth_output_music
#define dgx_ge_sound_music_level fm_synth_output_music_level
#define dgx_ge_sound_music_now   fm_synth_output_music_now
