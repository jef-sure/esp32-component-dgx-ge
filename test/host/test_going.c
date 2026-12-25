/*
 * Tints of the frame in layers and transitions between scenes played on it (dgx_ge_going_*), with build/test.pack (its
 * graph, the script TINTER): one layer alone as one tint was, two mixed one over another, the layer of transitions; a
 * fade dark by its middle, told to arrive there, bright again and over; a wipe told to arrive at once, wiping across;
 * a cut and a seamless one at once; the step tint of a script reaching the frame through the game's say.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "pack_scripts.h"
#include "dgx_ge_frame.h"
#include "dgx_ge_pack.h"
#include "dgx_lut.h"
#include "dgx_vscreen.h"
#include "test_pack.h"

#define W 32
#define H 8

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

static const uint8_t colors[4][3] = {{0, 0, 0}, {255, 255, 255}, {200, 40, 10}, {12, 140, 250}};

static uint8_t mix(unsigned a, unsigned b, unsigned t)
{
    return (uint8_t)((a * (255u - t) + b * t + 127u) / 255u);
}

/* The palette of the display after these tints, as the frame's colors mixed with them in order, the last by DGX. */
static void expect(uint16_t *lut, int n, const uint32_t *rgb, const uint8_t *amount)
{
    uint8_t c[4][3];
    memcpy(c, colors, sizeof c);
    for (int k = 0; k < n - 1; ++k)
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 3; ++j) c[i][j] = mix(c[i][j], rgb[k] >> (16 - 8 * j) & 0xFF, amount[k]);
    dgx_lut_mix_color(lut, 0, 4, (const uint8_t (*)[3])c, rgb[n - 1], amount[n - 1]);
}

static dgx_ge_frame_t *frame;

static void say(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    dgx_ge_frame_said(frame, what, value);
}

int main(int argc, char **argv)
{
    dgx_screen_t *display = dgx_vscreen_init(W, H, 16, DgxScreenRGB);
    frame                 = display ? dgx_ge_frame_create(display, 0, 0, W, H) : NULL;
    CHECK(frame != NULL);
    if (!frame) CHECK_DONE();
    dgx_ge_frame_set_palette(frame, 0, 4, colors);
    uint16_t want[4];

    /* one layer alone, whichever: as one tint is (dgx_ge_frame_tint, the first layer) */
    dgx_ge_frame_tint_layer(frame, 2, 0xFF40C0, 90);
    expect(want, 1, (const uint32_t[]){0xFF40C0}, (const uint8_t[]){90});
    CHECK(!memcmp(frame->lut, want, sizeof want) && frame->tint == 0 && frame->tints[1] == 90);
    dgx_ge_frame_tint_layer(frame, 2, 0, 0);
    dgx_ge_frame_tint(frame, 0xFF40C0, 90);
    CHECK(!memcmp(frame->lut, want, sizeof want));
    /* two: the second over what the first made; three, the last the transitions' */
    dgx_ge_frame_tint_layer(frame, 1, 0x00FF00, 128);
    expect(want, 2, (const uint32_t[]){0xFF40C0, 0x00FF00}, (const uint8_t[]){90, 128});
    CHECK(!memcmp(frame->lut, want, sizeof want));
    dgx_ge_frame_tint_layer(frame, DGX_GE_TINT_GOING, 0, 200);
    expect(want, 3, (const uint32_t[]){0xFF40C0, 0x00FF00, 0}, (const uint8_t[]){90, 128, 200});
    CHECK(!memcmp(frame->lut, want, sizeof want));
    /* a layer that is none, and one out of the range, do nothing */
    dgx_ge_frame_tint_layer(frame, 4, 0xFFFFFF, 255);
    dgx_ge_frame_tint_layer(frame, -1, 0xFFFFFF, 255);
    CHECK(!memcmp(frame->lut, want, sizeof want));
    /* all off: the colors as they are */
    dgx_ge_frame_tint(frame, 0, 0), dgx_ge_frame_tint_layer(frame, 1, 0, 0), dgx_ge_frame_tint_layer(frame, DGX_GE_TINT_GOING, 0, 0);
    dgx_lut_from_rgb(want, 0, 4, colors);
    CHECK(!memcmp(frame->lut, want, sizeof want));
    /* a tint changed marks the whole frame to be sent */
    dgx_ge_frame_present(frame);
    dgx_ge_frame_tint_layer(frame, 1, 0x123456, 7);
    CHECK(frame->dirty_count == 1 && frame->dirty[0].w == W && frame->dirty[0].h == H);
    dgx_ge_frame_tint_layer(frame, 1, 0, 0);
    dgx_ge_frame_present(frame);

    /* a fade of 200 ms each half: dark by the middle, told to arrive there once, bright again, over, no tint left */
    dgx_ge_going_t going;
    dgx_ge_going_start(&going, &(dgx_ge_go_t){.scene = 2, .transition = DGX_GE_GO_FADE, .ms = 200}, 1000);
    CHECK(going.going && !dgx_ge_going_play(&going, frame, 1000) && frame->tints[DGX_GE_TINT_GOING - 1] == 0);
    CHECK(!dgx_ge_going_play(&going, frame, 1100) && frame->tints[DGX_GE_TINT_GOING - 1] == 127);
    CHECK(dgx_ge_going_play(&going, frame, 1200) && frame->tints[DGX_GE_TINT_GOING - 1] == 255 && going.there);
    CHECK(!dgx_ge_going_play(&going, frame, 1250) && frame->tints[DGX_GE_TINT_GOING - 1] == 191);
    CHECK(going.going && !dgx_ge_going_play(&going, frame, 1400) && !going.going && frame->tints[DGX_GE_TINT_GOING - 1] == 0);
    CHECK(!dgx_ge_going_play(&going, frame, 1500));
    /* the game's own tint stays under it */
    dgx_ge_frame_tint(frame, 0, 180);
    dgx_ge_going_start(&going, &(dgx_ge_go_t){.transition = DGX_GE_GO_FADE, .ms = 200}, 0);
    dgx_ge_going_play(&going, frame, 100);
    CHECK(frame->tint == 180 && frame->tints[DGX_GE_TINT_GOING - 1] == 127);
    dgx_ge_going_play(&going, frame, 400);
    CHECK(frame->tint == 180 && frame->tints[DGX_GE_TINT_GOING - 1] == 0);
    dgx_ge_frame_tint(frame, 0, 0);
    /* passed by in one call (a long tick): told to arrive, and over */
    dgx_ge_going_start(&going, &(dgx_ge_go_t){.transition = DGX_GE_GO_FADE, .ms = 200}, 0);
    CHECK(dgx_ge_going_play(&going, frame, 5000) && !going.going && frame->tints[DGX_GE_TINT_GOING - 1] == 0);

    /* a wipe of 400 ms: told to arrive at once, the new picture across the frame, then the wipe gone */
    dgx_ge_going_start(&going, &(dgx_ge_go_t){.transition = DGX_GE_GO_WIPE, .ms = 400}, 0);
    CHECK(dgx_ge_going_play(&going, frame, 0) && frame->wiping && frame->wipe_x == 0);
    CHECK(!dgx_ge_going_play(&going, frame, 100) && frame->wiping && frame->wipe_x == W / 4);
    CHECK(!dgx_ge_going_play(&going, frame, 300) && frame->wipe_x == 3 * W / 4 && going.going);
    CHECK(!dgx_ge_going_play(&going, frame, 400) && !frame->wiping && !going.going);
    /* at once, and as one is: arrive and over in the same tick, nothing on the frame */
    for (int how = DGX_GE_GO_CUT; how <= DGX_GE_GO_SEAMLESS; how += DGX_GE_GO_SEAMLESS) {
        dgx_ge_going_start(&going, &(dgx_ge_go_t){.transition = (uint8_t)how}, 0);
        CHECK(dgx_ge_going_play(&going, frame, 0) && !going.going && !frame->wiping && frame->tints[DGX_GE_TINT_GOING - 1] == 0);
    }

    /* a script's tint: the layer, the color and how much worked out at the step (to the nearest within range) */
    size_t   size;
    uint8_t *data = read_file(argc > 1 ? argv[1] : "build/test.pack", &size);
    dgx_ge_pack_t pack;
    CHECK(data && dgx_ge_pack_open(&pack, data, size));
    open_pack_scripts(&pack, TEST_BLOB_SCRIPTS, TEST_BLOB_VARIABLES);
    size_t         n;
    const uint8_t *blob = dgx_ge_pack_blob(&pack, TEST_BLOB_TINTER, &n);
    dgx_ge_anim_t  anim;
    CHECK(blob && open_kind(&anim, blob, n));
    dgx_ge_actor_t a;
    dgx_ge_actor_start(&a, &anim, 0, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, say, NULL);
    CHECK(frame->tints[0] == 30 && frame->tints_rgb[0] == 0xFF40C0);
    dgx_ge_actor_advance(&a, 100, say, NULL);
    CHECK(frame->tints[1] == 255 && frame->tints_rgb[1] == 0);
    dgx_ge_actor_advance(&a, 200, say, NULL);
    CHECK(frame->tints[0] == 0 && frame->tints[1] == 255);
    /* what is no tint is not the frame's */
    CHECK(!dgx_ge_frame_said(frame, DGX_GE_ANIM_SIGNAL, 1));

    close_pack_scripts();
    free(data);
    CHECK_DONE();
}
