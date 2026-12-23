/*
 * The names the sound of the engine had up to 0.7 (dgx_ge_sound.h, dgx_ge_mixer.h, dgx_ge_synth.h, dgx_ge_freertos.h):
 * every type, field, function and constant of them where a game puts it - globals and their initializers, members,
 * parameters, pointers to functions, sizeof, the preprocessor, a declaration before any header - so that a game of 0.7
 * builds as it is. As C it is linked and run; as C++ checked. NEW_NAMES: 1 the headers of fm-synthesizer before those of
 * the engine, 2 after them, and the two sets of names used for one another. (With 1 the structures have the tags of
 * fm-synthesizer: struct dgx_ge_mixer is not there.)
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#if NEW_NAMES != 1
/* a header of the game that takes pointers only and includes nothing for them */
struct dgx_ge_mixer;
struct dgx_ge_music;
typedef struct dgx_ge_mixer dgx_ge_mixer_t;
struct game_sound {
    struct dgx_ge_mixer *mixer;
    struct dgx_ge_music *song;
};
static void game_quiet(struct dgx_ge_mixer *mixer);
#endif

#if NEW_NAMES == 1
#include "fm_synth.h"
#include "fm_synth_freertos.h"
#include "fm_synth_mixer.h"
#include "fm_synth_output.h"
#endif
#ifdef BACKWARDS
#include "dgx_ge_freertos.h"
#include "dgx_ge_synth.h"
#include "dgx_ge_mixer.h"
#include "dgx_ge_sound.h"
#else
#include "dgx_ge_sound.h"
#include "dgx_ge_mixer.h"
#include "dgx_ge_synth.h"
#include "dgx_ge_freertos.h"
#endif
#if NEW_NAMES == 2
#include "fm_synth.h"
#include "fm_synth_freertos.h"
#include "fm_synth_mixer.h"
#include "fm_synth_output.h"
#endif

#include <string.h>

#include "check.h"
#include "esp_timer.h"
#include "freertos/task.h"

#if !defined(DGX_GE_SYNTH_CHIP) || !defined(DGX_GE_SYNTH_NES) || !defined(DGX_GE_SYNTH_FM)
#error "the synthesizers of the build have no names"
#endif

/* ---- as games keep them: globals of nothing, members, an output of the game's own */
static dgx_ge_sounds_t sounds;
static dgx_ge_mixer_t  mixer;
static dgx_ge_sound_t  sound;
static dgx_ge_sound_t  silent = {0};
static dgx_ge_voice_t  voice;

typedef struct {
    dgx_ge_sound_t        out;
    const dgx_ge_sound_t *borrowed;
    dgx_ge_sound_start_t  start;
    dgx_ge_song_player_t *player;
} game_t;

static int      played = -1, stopped = -2, music = -1, level = -1;
static uint32_t music_ms;

static void own_play(void *ctx, int s) { (void)ctx, played = s; }
static void own_stop(void *ctx, int s) { (void)ctx, stopped = s; }
static void own_music(void *ctx, int m, uint32_t fade_ms) { (void)ctx, music = m, music_ms = fade_ms; }
static int  own_music_now(void *ctx) { return (void)ctx, music; }
static void own_music_level(void *ctx, int percent, uint32_t ms) { (void)ctx, level = percent, music_ms = ms; }

static const dgx_ge_sound_t by_place = {own_play, own_stop, NULL, own_music, own_music_now, own_music_level};
static const dgx_ge_sound_t by_name  = {.play = own_play, .stop = own_stop, .ctx = NULL, .music = own_music, .music_now = own_music_now, .music_level = own_music_level};

/* ---- the board's, as jef-sure/boards has it: no name of the engine in its types */
typedef void (*board_sound_source_t)(void *ctx, int16_t *samples, size_t count);
static board_sound_source_t board_source;
static void                *board_ctx;

static bool board_sound_start(board_sound_source_t source, void *ctx, uint32_t *rate_out)
{
    if (rate_out) *rate_out = 8000;
    board_source = source, board_ctx = ctx;
    return true;
}

/* ---- the functions by their addresses, each of the type its header gave it */
static void (*const f_play)(const dgx_ge_sound_t *, int)                         = dgx_ge_sound_play;
static void (*const f_stop)(const dgx_ge_sound_t *, int)                         = &dgx_ge_sound_stop;
static void (*const f_music)(const dgx_ge_sound_t *, int, uint32_t)              = dgx_ge_sound_music;
static void (*const f_music_level)(const dgx_ge_sound_t *, int, uint32_t)        = dgx_ge_sound_music_level;
static int (*const f_music_now)(const dgx_ge_sound_t *)                          = dgx_ge_sound_music_now;
static bool (*const f_open)(dgx_ge_sounds_t *, const void *, size_t)             = dgx_ge_sounds_open;
static uint32_t (*const f_length)(const dgx_ge_sounds_t *, int, uint16_t *)      = dgx_ge_sounds_length;
static bool (*const m_init)(dgx_ge_mixer_t *, const dgx_ge_sounds_t *, int, uint32_t, int) = dgx_ge_mixer_init;
static void (*const m_free)(dgx_ge_mixer_t *)                                    = dgx_ge_mixer_free;
static int (*const m_play)(dgx_ge_mixer_t *, int, uint8_t, int8_t)               = dgx_ge_mixer_play;
static void (*const m_stop)(dgx_ge_mixer_t *, int)                               = dgx_ge_mixer_stop;
static void (*const m_volume)(dgx_ge_mixer_t *, uint8_t)                         = dgx_ge_mixer_volume;
static void (*const m_effects)(dgx_ge_mixer_t *, uint8_t)                        = dgx_ge_mixer_effects_volume;
static bool (*const m_busy)(const dgx_ge_mixer_t *)                              = dgx_ge_mixer_busy;
static bool (*const m_music)(dgx_ge_mixer_t *, int, uint32_t)                    = dgx_ge_mixer_music;
static int (*const m_music_now)(const dgx_ge_mixer_t *)                          = dgx_ge_mixer_music_now;
static void (*const m_music_volume)(dgx_ge_mixer_t *, uint8_t)                   = dgx_ge_mixer_music_volume;
static void (*const m_music_level)(dgx_ge_mixer_t *, int, uint32_t)              = dgx_ge_mixer_music_level;
static void (*const m_fill)(dgx_ge_mixer_t *, int16_t *, int)                    = dgx_ge_mixer_fill;
static dgx_ge_sound_t (*const m_output)(dgx_ge_mixer_t *)                        = dgx_ge_mixer_output;
static bool (*const s_built)(int)                                                = dgx_ge_synth_built;
static int (*const s_check)(const uint8_t *, size_t)                             = dgx_ge_song_check;
static dgx_ge_song_player_t *(*const s_new)(const uint8_t *, size_t, uint32_t)   = dgx_ge_song_player_new;
static size_t (*const s_render)(dgx_ge_song_player_t *, int16_t *, size_t)       = dgx_ge_song_render;
static void (*const s_free)(dgx_ge_song_player_t *)                              = dgx_ge_song_player_free;
static size_t (*const s_at_once)(const uint8_t *, size_t, uint32_t, int16_t *, size_t) = dgx_ge_music_render;
static dgx_ge_sound_t (*const f_sound_open)(dgx_ge_mixer_t *, dgx_ge_sounds_t *, const void *, size_t, int, uint32_t, uint8_t,
                                            dgx_ge_sound_start_t)                = dgx_ge_sound_open;
static void (*const f_pace)(int64_t, uint32_t)                                   = dgx_ge_pace;

/* what the loop's pace is over */
int64_t esp_timer_get_time(void) { return 0; }
void    vTaskDelay(TickType_t ticks) { (void)ticks; }

static void game_quiet(dgx_ge_mixer_t *m)
{
    dgx_ge_mixer_stop(m, -1);
}

static const char *synth_name(int synth)
{
    switch (synth) {
    case DGX_GE_SYNTH_IS_CHIP: return "chip";
    case DGX_GE_SYNTH_IS_NES: return "nes";
    case DGX_GE_SYNTH_IS_FM: return "fm";
    default: return "none";
    }
}

/* a sound of four samples of 8 bits, going round: SOUNDS version 1, its entry (where, samples, rate, codec, the side's shift) */
static const uint8_t blob[] = {'D', 'G', 'S', 'N', 1, 0, 1, 0, 20, 0, 0, 0, 4, 0, 0, 0, 0x40, 0x1F, 0x81, 0, 129, 130, 131, 132};

static void test_output(void)
{
    game_t game = {.out = by_name, .borrowed = &by_place, .start = board_sound_start, .player = NULL};
    dgx_ge_sound_play(&silent, 1), dgx_ge_sound_play(NULL, 1);
    CHECK(played == -1);
    dgx_ge_sound_play(&game.out, 3), dgx_ge_sound_stop(game.borrowed, -1);
    dgx_ge_sound_music(&game.out, 2, 500);
    CHECK(played == 3 && stopped == -1 && dgx_ge_sound_music_now(&game.out) == 2 && music_ms == 500);
    dgx_ge_sound_music_level(&game.out, 40, 300);
    CHECK(level == 40 && music_ms == 300 && !game.player);
    f_play(&by_name, 4), f_stop(&by_name, 5), f_music(&by_name, 6, 7), f_music_level(&by_name, 8, 9);
    CHECK(played == 4 && stopped == 5 && f_music_now(&by_name) == 6 && level == 8 && music_ms == 9);
    game.out = silent;
    CHECK(!game.out.play && !game.out.stop && !game.out.ctx && !game.out.music && !game.out.music_now && !game.out.music_level);
    CHECK(sizeof(dgx_ge_sound_t) == 6 * sizeof(void *) && sizeof game.out == sizeof(dgx_ge_sound_t));
}

static void test_mixer(void)
{
    uint16_t rate = 0;
    CHECK(f_open(&sounds, blob, sizeof blob) && sounds.blob == blob && sounds.size == sizeof blob && sounds.count == 1 && sounds.musics == 0);
    CHECK(f_length(&sounds, 0, &rate) == 4 && rate == 8000);
    CHECK(m_init(&mixer, &sounds, 2, 8000, 1) && mixer.sounds == &sounds && mixer.voices && mixer.voice_count == 2 && mixer.channels == 1);
    CHECK(mixer.volume == 255 && mixer.effects == 255 && mixer.rate == 8000 && !mixer.lock && !mixer.music);
    CHECK(m_play(&mixer, 0, 255, 0) == 0 && m_busy(&mixer) && mixer.ages);
    int16_t out[4];
    m_fill(&mixer, out, 4);
    CHECK(out[0] == 256 && out[1] == 512 && out[3] == 1024);
    dgx_ge_voice_t *v = &mixer.voices[0];
    voice             = *v;
    CHECK(voice.data && voice.stream[0] && voice.frames == 4 && voice.frame < 4 && voice.frac == 0 && voice.step == 65536 && voice.age < mixer.ages && voice.sound == 0);
    CHECK(voice.codec == 1 && voice.channels == 1 && !voice.mid_side && !voice.shift && voice.loop && voice.volume == 255 && !voice.pan);
    (void)voice.taken[0], (void)voice.now[0], (void)voice.pred[0], (void)voice.index[0];
#if NEW_NAMES != 1
    /* through the pointers the game declared before the engine's headers */
    struct game_sound    held = {&mixer, NULL};
    struct dgx_ge_mixer *same = held.mixer;
    game_quiet(same);
    held.song = mixer.music;
    CHECK(!held.song);
#else
    game_quiet(&mixer);
#endif
    CHECK(!dgx_ge_mixer_busy(&mixer));
    m_stop(&mixer, -1), m_volume(&mixer, 9), m_effects(&mixer, 8), m_music_volume(&mixer, 7), m_music_level(&mixer, 50, 0);
    CHECK(mixer.volume == 9 && mixer.effects == 8 && !m_music(&mixer, 0, 0) && m_music_now(&mixer) == -1);
    sound = m_output(&mixer);
    CHECK(sound.play && sound.ctx == &mixer);
    m_free(&mixer);
    CHECK(!mixer.voices);
}

static void test_synth(void)
{
    CHECK(DGX_GE_SYNTH_IS_CHIP == 0 && DGX_GE_SYNTH_IS_NES == 1 && DGX_GE_SYNTH_IS_FM == 2 && !strcmp(synth_name(DGX_GE_SYNTH_IS_FM), "fm"));
    /* what the preprocessor says is what is in the build */
#if DGX_GE_SYNTH_CHIP
    CHECK(dgx_ge_synth_built(DGX_GE_SYNTH_IS_CHIP));
#else
    CHECK(!dgx_ge_synth_built(DGX_GE_SYNTH_IS_CHIP));
#endif
#if DGX_GE_SYNTH_NES
    CHECK(s_built(DGX_GE_SYNTH_IS_NES));
#else
    CHECK(!s_built(DGX_GE_SYNTH_IS_NES));
#endif
#if DGX_GE_SYNTH_FM
    CHECK(s_built(DGX_GE_SYNTH_IS_FM));
#else
    CHECK(!s_built(DGX_GE_SYNTH_IS_FM));
#endif
    int16_t               out[2];
    dgx_ge_song_player_t *player = s_new(blob, sizeof blob, 8000); /* no song */
#if NEW_NAMES != 1
    struct dgx_ge_music *song = player;
    CHECK(!song);
#endif
    CHECK(s_check(blob, sizeof blob) == 1 && !player && s_at_once(blob, sizeof blob, 8000, out, 2) == 0);
    if (player) s_render(player, out, 2);
    s_free(player);
}

static void test_freertos(void)
{
    dgx_ge_sound_source_t source = NULL;
    dgx_ge_sound_start_t  start  = board_sound_start;
    sound = dgx_ge_sound_open(&mixer, &sounds, blob, sizeof blob, 2, 8000, 100, board_sound_start);
    CHECK(sound.play && mixer.volume == 100 && mixer.lock);
    source = board_source;
    dgx_ge_sound_play(&sound, 0);
    int16_t out[2] = {0, 0};
    source(board_ctx, out, 2);
    CHECK(out[0] && out[1]);
    dgx_ge_mixer_free(&mixer);
    sound = f_sound_open(&mixer, &sounds, NULL, 0, 2, 8000, 100, start);
    CHECK(!sound.play);
    f_pace(0, 1000);
}

#if NEW_NAMES
/* a game half way to the new names: a type or a function of one set where the other is asked */
static void test_both(void)
{
    static fm_synth_mixer_t  new_mixer;
    static fm_synth_sounds_t new_sounds;
    const fm_synth_output_t  out  = by_name;
    const dgx_ge_sound_t    *old  = &out;
    dgx_ge_mixer_t          *m    = &new_mixer;
    fm_synth_voice_t        *v    = &voice;
    fm_synth_song_player_t  *none = dgx_ge_song_player_new(NULL, 0, 8000);
    dgx_ge_song_player_free(none);
    fm_synth_output_play(old, 11);
    CHECK(played == 11 && v->frames == 4);
    CHECK(dgx_ge_sounds_open(&new_sounds, blob, sizeof blob) && fm_synth_mixer_init(m, &new_sounds, 1, 8000, 1));
    game_quiet(&mixer);
    fm_synth_mixer_free(m);
    fm_synth_source_t     from  = board_source;
    dgx_ge_sound_source_t taken = from;
    fm_synth_start_t      start = (dgx_ge_sound_start_t)board_sound_start;
    CHECK(taken && !fm_synth_output_open(m, &new_sounds, NULL, 0, 1, 8000, 1, start).play);
    CHECK(DGX_GE_SYNTH_IS_NES == FM_SYNTH_IS_NES && DGX_GE_SYNTH_FM == FM_SYNTH_FM && DGX_GE_SYNTH_CHIP == FM_SYNTH_CHIP && DGX_GE_SYNTH_NES == FM_SYNTH_NES);
}
#endif

int main(void)
{
    test_output();
    test_mixer();
    test_synth();
    test_freertos();
#if NEW_NAMES
    test_both();
#endif
    CHECK_DONE();
}
