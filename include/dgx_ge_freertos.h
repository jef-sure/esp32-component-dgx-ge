#pragma once

/*
 * What a game of 0.7 had for FreeRTOS in one header: the end of a pass of its loop and its sound filled by a task of the
 * board. The header is kept for all of 0.8.x, with the names of the sound it had; it leaves in 0.9.0. Write instead:
 *     #include "dgx_ge_freertos.h"                   #include "dgx_ge_pace.h" for dgx_ge_pace, which stays, and
 *                                                    #include "fm_synth_freertos.h" for the sound
 *     dgx_ge_sound_open                              fm_synth_output_open
 *     dgx_ge_sound_source_t, dgx_ge_sound_start_t    fm_synth_source_t, fm_synth_start_t
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "dgx_ge_mixer.h"
#include "dgx_ge_pace.h"
#include "dgx_ge_sound.h"
#include "fm_synth_freertos.h"

typedef fm_synth_source_t dgx_ge_sound_source_t;
typedef fm_synth_start_t  dgx_ge_sound_start_t;

#define dgx_ge_sound_open fm_synth_output_open
