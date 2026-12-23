/*
 * A game on the names of fm-synthesizer beside the headers of the engine that stay: the step of its loop is
 * dgx_ge_pace.h, which has no name of the sound, so struct fm_synth_mixer is the same structure in a file of the game that
 * includes a header of the engine and in one that does not. As C and as C++, where the names of the types are in those of
 * the functions; the other file is test_new_names_board.c. ENGINE_HEADER: that header instead, and nothing linked.
 */
#ifdef ENGINE_HEADER
#include ENGINE_HEADER
#include "fm_synth_freertos.h"
#include "fm_synth_mixer.h"

struct fm_synth_mixer *game_mixer(fm_synth_mixer_t *mixer);
struct fm_synth_mixer *game_mixer(fm_synth_mixer_t *mixer)
{
    return mixer;
}
#else
/* the header of the game's board: a pointer, and nothing included for it */
struct fm_synth_mixer;
int board_volume(struct fm_synth_mixer *mixer);

#include "dgx_ge_pace.h"
#include "fm_synth_freertos.h"
#include "fm_synth_mixer.h"

#include "check.h"

bool setup(fm_synth_mixer_t *mixer, const fm_synth_sounds_t *sounds);

/* what the pace is over: the clock and the pause of the board */
#ifdef __cplusplus
extern "C" {
#endif
static uint32_t delayed;
int64_t         esp_timer_get_time(void) { return 5000; }
void            vTaskDelay(uint32_t ticks) { delayed = ticks; }
#ifdef __cplusplus
}
#endif

int main(void)
{
    static fm_synth_mixer_t  mixer;
    static fm_synth_sounds_t sounds;
    CHECK(setup(&mixer, &sounds) && mixer.sounds == &sounds && board_volume(&mixer) == 9);
    dgx_ge_pace(5000, 16000);
    CHECK(delayed == 17);
    CHECK_DONE();
}
#endif
