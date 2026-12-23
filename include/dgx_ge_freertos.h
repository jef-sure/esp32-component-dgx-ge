#pragma once

/*
 * What a game does alike on FreeRTOS, whatever its board: the end of a pass of its loop, here, and its sound filled by a
 * task of the board while the game plays, fm_synth_output_open of fm-synthesizer (fm_synth_freertos.h). The board itself
 * is the hardware: jef-sure/boards (boards.h), or the game's own.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "dgx_ge_mixer.h"
#include "dgx_ge_sound.h"
#include "fm_synth_freertos.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * The end of a pass of the game's loop that began at t0_us (esp_timer_get_time): the rest of period_us waited, and the
 * processor given up for a tick at least however long the pass took, so that the board's other tasks run (and its
 * watchdog is fed) and, on the computer, the window is shown and the input read (DGX's window: in vTaskDelay). A pass
 * that took longer goes on after that one tick: the game moves by time, a step late is not made up.
 */
void dgx_ge_pace(int64_t t0_us, uint32_t period_us);

/*
 * The names the engine had for the start of the sound up to 0.7, kept for all of 0.8.x; they leave in 0.9.0. Write
 * instead:
 *     dgx_ge_sound_open                              fm_synth_output_open
 *     dgx_ge_sound_source_t, dgx_ge_sound_start_t    fm_synth_source_t, fm_synth_start_t
 */
typedef fm_synth_source_t dgx_ge_sound_source_t;
typedef fm_synth_start_t  dgx_ge_sound_start_t;

#define dgx_ge_sound_open fm_synth_output_open

#ifdef __cplusplus
}
#endif
