#pragma once

#include "dgx_ge_sound.h"
#include "dgx_ge_synth.h" /* the synthesizers of the mixer, and the check that the build says them by their names of now */

/*
 * A game of 0.7 may have declared struct dgx_ge_mixer or struct dgx_ge_music before this header, for a pointer: the
 * structures of fm-synthesizer have those tags here, unless its own header came first.
 */
#define fm_synth_mixer dgx_ge_mixer
#define fm_synth_music dgx_ge_music
#include "fm_synth_mixer.h"
#undef fm_synth_mixer
#undef fm_synth_music

/*
 * The mixer of the sounds and the music of a pack is that of fm-synthesizer (fm_synth_mixer.h). A pack keeps them in its
 * blob SOUNDS: its sounds (Pack.add_sound), then its music by notes (Pack.add_music), by the numbers the header of the
 * pack gives them.
 *
 * The names below are those of the engine up to 0.7, kept for all of 0.8.x; they leave in 0.9.0. Write instead:
 *     dgx_ge_sounds_t, dgx_ge_sounds_*    fm_synth_sounds_t, fm_synth_sounds_*
 *     dgx_ge_voice_t                      fm_synth_voice_t
 *     dgx_ge_mixer_t, dgx_ge_mixer_*      fm_synth_mixer_t, fm_synth_mixer_*
 *     struct dgx_ge_mixer                 struct fm_synth_mixer
 *     struct dgx_ge_music                 struct fm_synth_music
 * A structure has one tag: in a file that includes this header before fm_synth_mixer.h, the one on the left. So a file
 * that says struct fm_synth_mixer includes fm_synth_mixer.h and not this header.
 */
typedef fm_synth_sounds_t dgx_ge_sounds_t;
typedef fm_synth_voice_t  dgx_ge_voice_t;
typedef fm_synth_mixer_t  dgx_ge_mixer_t;

#define dgx_ge_sounds_open   fm_synth_sounds_open
#define dgx_ge_sounds_length fm_synth_sounds_length

#define dgx_ge_mixer_init           fm_synth_mixer_init
#define dgx_ge_mixer_free           fm_synth_mixer_free
#define dgx_ge_mixer_play           fm_synth_mixer_play
#define dgx_ge_mixer_stop           fm_synth_mixer_stop
#define dgx_ge_mixer_volume         fm_synth_mixer_volume
#define dgx_ge_mixer_effects_volume fm_synth_mixer_effects_volume
#define dgx_ge_mixer_busy           fm_synth_mixer_busy
#define dgx_ge_mixer_music          fm_synth_mixer_music
#define dgx_ge_mixer_music_now      fm_synth_mixer_music_now
#define dgx_ge_mixer_music_volume   fm_synth_mixer_music_volume
#define dgx_ge_mixer_music_level    fm_synth_mixer_music_level
#define dgx_ge_mixer_fill           fm_synth_mixer_fill
#define dgx_ge_mixer_output         fm_synth_mixer_output
