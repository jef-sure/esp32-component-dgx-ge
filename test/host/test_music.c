/*
 * Music and the scripts that play it (make_music_pack.py: Pack.add_music): the songs of a pack written apart from it, as
 * a board with sound takes them, in the mixer of fm-synthesizer, whose own tests are of the music itself; a script's
 * music, its fade, its level and music stop reaching the game's output, and the script waiting on the expression music
 * for its end.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "pack_scripts.h"
#include "dgx_ge_anim.h"
#include "dgx_ge_pack.h"
#include "fm_synth_mixer.h"
#include "music_pack.h"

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

static int16_t           out[1200];
static fm_synth_output_t output;
static int               signals;
static uint32_t          signal_at;

static void say(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    (void)actor, (void)ctx;
    if (dgx_ge_anim_said_sound(&output, what, value)) return; /* the music, its fade and level: the engine's */
    if (what == DGX_GE_ANIM_SIGNAL) ++signals, signal_at = at_ms;
}

int main(int argc, char **argv)
{
    char path[512];
    size_t ssize, psize;
    snprintf(path, sizeof path, "%s/music.sounds", argc > 1 ? argv[1] : ".");
    uint8_t *blob = read_file(path, &ssize);
    snprintf(path, sizeof path, "%s/music.pack", argc > 1 ? argv[1] : ".");
    uint8_t *file = read_file(path, &psize);
    CHECK(blob && file);
    if (!blob || !file) return 1;
    fm_synth_sounds_t sounds;
    CHECK(fm_synth_sounds_open(&sounds, blob, ssize) && sounds.count == MU_SOUND_COUNT && sounds.musics == MU_MUSIC_COUNT);
    CHECK(blob[4] == 2); /* version 2: with music */
    uint16_t rate;
    CHECK(fm_synth_sounds_length(&sounds, MU_SOUND_CLICK, &rate) == 200 && rate == 8000); /* the sounds with it */
    fm_synth_mixer_t m;
    CHECK(fm_synth_mixer_init(&m, &sounds, 1, 8000, 1) && m.music);
    output = fm_synth_mixer_output(&m);

    /* a script plays a music and waits for its end on the expression music, then says so; music stop stops it */
    dgx_ge_pack_t pack;
    CHECK(dgx_ge_pack_open(&pack, file, psize));
    open_pack_scripts(&pack, MU_BLOB_SCRIPTS, -1);
    size_t         n;
    const uint8_t *anim_blob = dgx_ge_pack_blob(&pack, MU_BLOB_PLAYER, &n);
    dgx_ge_anim_t  anim;
    CHECK(anim_blob && open_kind(&anim, anim_blob, n));
    dgx_ge_expr_sound = &output;
    dgx_ge_actor_t a;
    dgx_ge_actor_start(&a, &anim, MU_PLAYER_SCRIPT_GO, 0, 0, 0);
    int heard = -2;
    for (uint32_t t = 0; t <= 400; t += 10) {
        dgx_ge_actor_advance(&a, t, say, NULL);
        if (t == 0) heard = fm_synth_mixer_music_now(&m);
        fm_synth_mixer_fill(&m, out, 80); /* 10 ms at 8000 */
    }
    /* the theme: four sixteenths at 240, 250 ms; the script sees it over at its next look */
    CHECK(heard == MU_MUSIC_THEME && signals == 1 && signal_at > 250 && signal_at <= 270 && fm_synth_mixer_music_now(&m) == -1);
    fm_synth_mixer_music(&m, MU_MUSIC_ROUND, 0);
    dgx_ge_actor_start(&a, &anim, MU_PLAYER_SCRIPT_QUIET, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, say, NULL);
    CHECK(fm_synth_mixer_music_now(&m) == -1);
    /* a script's change by a fade and its level: the music out, the other in; the level half */
    fm_synth_mixer_music(&m, MU_MUSIC_SQUARE, 0);
    dgx_ge_actor_start(&a, &anim, MU_PLAYER_SCRIPT_CHANGE, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, say, NULL);
    fm_synth_mixer_fill(&m, out, 400);
    CHECK(fm_synth_mixer_music_now(&m) == MU_MUSIC_SQUARE && abs(out[399]) > 3950 && abs(out[399]) < 4150);
    fm_synth_mixer_fill(&m, out, 1200);
    CHECK(fm_synth_mixer_music_now(&m) == MU_MUSIC_NOISE && abs(out[1199]) > 8100);
    dgx_ge_actor_start(&a, &anim, MU_PLAYER_SCRIPT_DIM, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, say, NULL);
    fm_synth_mixer_fill(&m, out, 800);
    CHECK(abs(out[799]) > 4050 && abs(out[799]) < 4150);
    CHECK(!dgx_ge_anim_said_sound(&output, DGX_GE_ANIM_SIGNAL, 1)); /* not of sound: the game's */
    dgx_ge_expr_sound = NULL;
    fm_synth_mixer_free(&m);
    close_pack_scripts();
    free(blob), free(file);
    CHECK_DONE();
}
