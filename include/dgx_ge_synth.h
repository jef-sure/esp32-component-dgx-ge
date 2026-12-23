#pragma once

/* struct dgx_ge_music, the player of a song, declared by a game of 0.7 before this header: as in dgx_ge_mixer.h */
#define fm_synth_music dgx_ge_music
#include "fm_synth.h"
#undef fm_synth_music

/*
 * The synthesizers of music by notes and a song played alone are those of fm-synthesizer (fm_synth.h).
 *
 * The names below are those of the engine up to 0.7, kept for all of 0.8.x; they leave in 0.9.0. Write instead:
 *     DGX_GE_SYNTH_CHIP, _NES, _FM          FM_SYNTH_CHIP, _NES, _FM (in a build for the computer too: it is
 *                                           FM_SYNTH_<NAME>=1 that chooses the synthesizers)
 *     DGX_GE_SYNTH_IS_*                     FM_SYNTH_IS_*
 *     dgx_ge_synth_built                    fm_synth_built
 *     dgx_ge_song_player_t, dgx_ge_song_*   fm_synth_song_player_t, fm_synth_song_*
 *     dgx_ge_music_render                   fm_synth_music_render
 *     struct dgx_ge_music                   struct fm_synth_music
 * and dgx_ge_synths(chip fm) of a CMakeLists.txt is fm_synth_use(chip fm).
 */
#if DGX_GE_SYNTH_CHIP && !FM_SYNTH_CHIP
#error "DGX_GE_SYNTH_CHIP=1 does not choose a synthesizer any more: write FM_SYNTH_CHIP=1 among the definitions of the build"
#endif
#if DGX_GE_SYNTH_NES && !FM_SYNTH_NES
#error "DGX_GE_SYNTH_NES=1 does not choose a synthesizer any more: write FM_SYNTH_NES=1 among the definitions of the build"
#endif
#if DGX_GE_SYNTH_FM && !FM_SYNTH_FM
#error "DGX_GE_SYNTH_FM=1 does not choose a synthesizer any more: write FM_SYNTH_FM=1 among the definitions of the build"
#endif
#undef DGX_GE_SYNTH_CHIP /* dgx_ge_synths says them to the build as well */
#undef DGX_GE_SYNTH_NES
#undef DGX_GE_SYNTH_FM
#define DGX_GE_SYNTH_CHIP FM_SYNTH_CHIP
#define DGX_GE_SYNTH_NES  FM_SYNTH_NES
#define DGX_GE_SYNTH_FM   FM_SYNTH_FM

#define DGX_GE_SYNTH_IS_CHIP FM_SYNTH_IS_CHIP
#define DGX_GE_SYNTH_IS_NES  FM_SYNTH_IS_NES
#define DGX_GE_SYNTH_IS_FM   FM_SYNTH_IS_FM

typedef fm_synth_song_player_t dgx_ge_song_player_t;

#define dgx_ge_synth_built      fm_synth_built
#define dgx_ge_song_check       fm_synth_song_check
#define dgx_ge_song_player_new  fm_synth_song_player_new
#define dgx_ge_song_render      fm_synth_song_render
#define dgx_ge_song_player_free fm_synth_song_player_free
#define dgx_ge_music_render     fm_synth_music_render
