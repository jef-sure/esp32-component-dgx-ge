#pragma once

#include <stdint.h>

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

#ifdef __cplusplus
}
#endif
