/*
 * The sounds of a pack as the packer makes them (make_test_pack.py: Pack.add_sound), found by the numbers of the pack's
 * header and played by the mixer of fm-synthesizer, whose own tests are of the mixer itself: the blob SOUNDS of the pack
 * opens; a name with no samples plays nothing; 8 bits, IMA ADPCM as decoded apart from both, stereo as the middle and
 * the side, a sound going round, one made quieter. And its music (make_synth_pack.py: Pack.add_music), written apart from
 * the pack: a song of every synthesizer, of the project's and of its own, plays by its number.
 */
#include <string.h>

#include "check.h"
#include "dgx_ge_pack.h"
#include "fm_synth_mixer.h"
#include "synth_pack.h"
#include "test_pack.h"
#include "test_sounds.h"

static uint8_t file[4 << 20], songs[1 << 20];

static size_t read_file(const char *path, uint8_t *data, size_t room)
{
    FILE *f = path ? fopen(path, "rb") : NULL;
    if (!f) return 0;
    const size_t n = fread(data, 1, room, f);
    fclose(f);
    return n;
}

/* A sound of the pack from its start, by a mixer of its own at its own rate: count frames of it into out; whether it still sounds. */
static bool play(const fm_synth_sounds_t *sounds, int sound, int channels, int16_t *out, int count)
{
    uint16_t         rate;
    fm_synth_mixer_t m;
    CHECK(fm_synth_sounds_length(sounds, sound, &rate) > 0 && fm_synth_mixer_init(&m, sounds, 1, rate, channels));
    CHECK(fm_synth_mixer_play(&m, sound, 255, 0) == 0);
    fm_synth_mixer_fill(&m, out, count);
    const bool on = fm_synth_mixer_busy(&m);
    fm_synth_mixer_free(&m);
    return on;
}

int main(int argc, char **argv)
{
    const size_t  n = read_file(argc > 1 ? argv[1] : NULL, file, sizeof file);
    dgx_ge_pack_t pack;
    CHECK(n && dgx_ge_pack_open(&pack, file, n));
    size_t            size;
    const uint8_t    *blob = dgx_ge_pack_blob(&pack, TEST_BLOB_SOUNDS, &size);
    fm_synth_sounds_t sounds;
    CHECK(blob && fm_synth_sounds_open(&sounds, blob, size) && sounds.count == TEST_SOUND_COUNT && sounds.musics == 0);

    /* lengths and rates, by the numbers of the header; a name only has none, and no voice */
    uint16_t rate;
    CHECK(fm_synth_sounds_length(&sounds, TEST_SOUND_STEP, &rate) == 0 && rate == 0);
    CHECK(fm_synth_sounds_length(&sounds, TEST_SOUND_SPLASH, &rate) == 0 && rate == 0);
    CHECK(fm_synth_sounds_length(&sounds, TEST_SOUND_TONE, &rate) == 6 && rate == 8000);
    CHECK(fm_synth_sounds_length(&sounds, TEST_SOUND_BEEP, &rate) == 200 && rate == 8000);
    CHECK(fm_synth_sounds_length(&sounds, TEST_SOUND_WIDE, &rate) == 64 && rate == 22050);
    CHECK(fm_synth_sounds_length(&sounds, TEST_SOUND_HUM, &rate) == 4 && rate == 8000);
    CHECK(fm_synth_sounds_length(&sounds, TEST_SOUND_HUSH, &rate) == 4 && rate == 8000);
    fm_synth_mixer_t m;
    CHECK(fm_synth_mixer_init(&m, &sounds, 1, 8000, 1) && fm_synth_mixer_play(&m, TEST_SOUND_STEP, 255, 0) == -1);
    fm_synth_mixer_free(&m);

    int16_t out[256];
    /* 8 bits: the samples themselves, then silence */
    CHECK(!play(&sounds, TEST_SOUND_TONE, 1, out, 8) && memcmp(out, tone_given, sizeof(tone_given)) == 0 && !out[6] && !out[7]);
    /* ADPCM: as decoded apart, and near what was given */
    play(&sounds, TEST_SOUND_BEEP, 1, out, 200);
    CHECK(memcmp(out, beep_decoded, sizeof(beep_decoded)) == 0);
    int worst = 0;
    for (int i = 0; i < 200; ++i) worst = abs(out[i] - beep_given[i]) > worst ? abs(out[i] - beep_given[i]) : worst;
    CHECK(worst < 600); /* a tone of 9000: within a few percent */
    /* stereo as the middle and the side, the side at half the rate */
    play(&sounds, TEST_SOUND_WIDE, 2, out, 64);
    bool wide = true;
    for (int i = 0; i < 64; ++i) wide &= out[2 * i] == wide_decoded[i][0] && out[2 * i + 1] == wide_decoded[i][1];
    CHECK(wide);
    /* going round: the four samples again and again */
    bool round = play(&sounds, TEST_SOUND_HUM, 1, out, 10);
    for (int i = 0; i < 10; ++i) round &= out[i] == hum_given[i % 4];
    CHECK(round);
    /* made quieter in the pack (its gain, a half) */
    play(&sounds, TEST_SOUND_HUSH, 1, out, 4);
    CHECK(out[0] == 0 && out[1] == 256 && out[2] == 256 && out[3] == 512);

    /* the songs of a pack, in a file of their own: each sounds by its number */
    const size_t ssize = read_file(argc > 2 ? argv[2] : NULL, songs, sizeof songs);
    CHECK(ssize && fm_synth_sounds_open(&sounds, songs, ssize) && sounds.count == 0 && sounds.musics == SY_MUSIC_COUNT);
    for (int music = 0; music < SY_MUSIC_COUNT; ++music) {
        CHECK(fm_synth_mixer_init(&m, &sounds, 1, 8000, 1) && fm_synth_mixer_music(&m, music, 0) && fm_synth_mixer_music_now(&m) == music);
        bool heard = false;
        for (int k = 0; k < 8; ++k) {
            fm_synth_mixer_fill(&m, out, 256);
            for (int i = 0; i < 256; ++i) heard |= abs(out[i]) > 256;
        }
        CHECK(heard);
        fm_synth_mixer_free(&m);
    }
    CHECK_DONE();
}
