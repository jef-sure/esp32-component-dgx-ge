/*
 * What every game does alike on FreeRTOS, over a board of the test's own: the end of a pass of the loop (dgx_ge_pace)
 * against the line every game wrote, with the clock and vTaskDelay the board's; and a sound of a pack started and played
 * by fm-synthesizer. (The start of a sound is fm-synthesizer's,
 * and so are the tests of all it does.) The mutex of FreeRTOS is the stub's, stubs/freertos/semphr.h.
 */
#include <stdio.h>
#include <stdlib.h>

#include "check.h"
#include "dgx_ge_pace.h"
#include "dgx_ge_pack.h"
#include "fm_synth_freertos.h"
#include "fm_synth_mixer.h"
#include "freertos/task.h"
#include "test_pack.h"

/* the board's task: where it takes its samples */
static fm_synth_source_t source;
static void                 *given;

static bool board_sound_start(fm_synth_source_t from, void *ctx, uint32_t *rate_out)
{
    (void)rate_out;
    source = from, given = ctx;
    return true;
}

/* the board's clock and its pause: so many microseconds now, the ticks the loop gave */
static int64_t  now_us;
static int      delays;
static uint32_t delayed;

int64_t esp_timer_get_time(void)
{
    return now_us;
}

void vTaskDelay(TickType_t ticks)
{
    ++delays, delayed = ticks;
}

static uint8_t *read_file(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    *size = (size_t)ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *data = malloc(*size);
    if (data && fread(data, 1, *size, f) != *size) free(data), data = NULL;
    fclose(f);
    return data;
}

static void test_sound(const dgx_ge_pack_t *pack)
{
    static fm_synth_mixer_t  mixer;
    static fm_synth_sounds_t sounds;
    size_t                 size;
    const uint8_t         *blob  = dgx_ge_pack_blob(pack, TEST_BLOB_SOUNDS, &size);
    fm_synth_output_t         sound = fm_synth_output_open(&mixer, &sounds, blob, size, 3, 8000, 255, board_sound_start);
    CHECK(sound.play && given == &mixer && sounds.count == TEST_SOUND_COUNT);
    fm_synth_output_play(&sound, TEST_SOUND_HUM);
    int16_t samples[4] = {0};
    if (source) source(given, samples, 4);
    CHECK(samples[0] == 256 && samples[1] == 512 && samples[2] == 768 && samples[3] == 1024); /* its samples (make_test_pack.py) */
    fm_synth_output_stop(&sound, -1);
    CHECK(!fm_synth_mixer_busy(&mixer));
    /* a blob of the pack that is not SOUNDS: no output, and its calls do nothing */
    fm_synth_mixer_free(&mixer);
    blob  = dgx_ge_pack_blob(pack, TEST_BLOB_SHOW, &size);
    sound = fm_synth_output_open(&mixer, &sounds, blob, size, 3, 8000, 255, board_sound_start);
    CHECK(blob && !sound.play);
    fm_synth_output_play(&sound, TEST_SOUND_HUM);
}

static void test_pace(void)
{
    /* as every game wrote it, for periods of 16 and 20 ms and every pass from none to well past the period */
    static const uint32_t periods[] = {16000, 20000, 1000, 999};
    for (unsigned p = 0; p < sizeof periods / sizeof periods[0]; ++p)
        for (int64_t spent = 0; spent <= 3 * (int64_t)periods[p]; spent += 37) {
            const int64_t t0 = 1000000007LL; /* a board's clock does not begin at 0 */
            now_us = t0 + spent, delays = 0;
            dgx_ge_pace(t0, periods[p]);
            const int64_t STEP_US = periods[p];
            const uint32_t games  = spent < STEP_US ? pdMS_TO_TICKS((STEP_US - spent) / 1000) + 1 : 1;
            CHECK(delays == 1 && delayed == games && delayed >= 1);
            if (spent >= STEP_US) CHECK(delayed == 1); /* late: one tick, nothing made up */
        }
    /* a pass of none at 16 ms: 16 ms and a tick; of 15.5 ms: a tick only */
    now_us = 5000, dgx_ge_pace(5000, 16000);
    CHECK(delayed == 17);
    now_us = 5000 + 15500, dgx_ge_pace(5000, 16000);
    CHECK(delayed == 1);
}

int main(int argc, char **argv)
{
    size_t        size = 0;
    uint8_t      *data = read_file(argc > 1 ? argv[1] : "build/test.pack", &size);
    dgx_ge_pack_t pack;
    CHECK(data && dgx_ge_pack_open(&pack, data, size));
    if (!data) CHECK_DONE();
    test_sound(&pack);
    test_pace();
    free(data);
    CHECK_DONE();
}
