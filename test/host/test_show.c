/* A show: its backdrop, its actors, the cues each at its moment however late the call, the end, a skip. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "pack_scripts.h"
#include "dgx_ge_show.h"
#include "dgx_vscreen.h"
#include "test_pack.h"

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

static int places;

static bool placed(const dgx_ge_actor_t *actor, int kind, dgx_ge_item_t *item, void *ctx)
{
    const dgx_ge_show_t *show = ctx;
    ++places;
    if (kind != TEST_BLOB_WAVE || !actor->flip) return false;
    item->image = &show->images[0]; /* any picture kept while the frame is drawn */
    item->x = 1, item->y = 2;
    return true;
}

/*
 * The game answers what an actor of a show says by ending the show, or by beginning one: the actor whose step it is
 * goes on to the end of its step, and the show plays no further.
 */
typedef enum { STOP, AGAIN, OTHER, STOP_AGAIN, PLAY_STOP } answer_t;

typedef struct {
    dgx_ge_show_t  *show;
    dgx_ge_kinds_t *kinds;
    const uint8_t  *other; /* the blob of another show */
    size_t          other_size;
    answer_t        answer;
    int             at;    /* the signal it answers, counted from 1 */
    int             heard; /* the signals */
    int             after; /* those after its answer */
    bool            answered;
} caller_t;

static void answers(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    caller_t *c = ctx;
    if (what != DGX_GE_ANIM_SIGNAL) return;
    c->after += c->answered;
    if (++c->heard != c->at) return;
    c->answered = true;
    switch (c->answer) {
    case STOP: dgx_ge_show_stop(c->show); break;
    case AGAIN: CHECK(dgx_ge_show_start(c->show, c->kinds, at_ms)); break;
    case OTHER:
        dgx_ge_show_stop(c->show);
        CHECK(dgx_ge_show_open(c->show, c->other, c->other_size) && dgx_ge_show_start(c->show, c->kinds, at_ms));
        break;
    case STOP_AGAIN:
        dgx_ge_show_stop(c->show);
        dgx_ge_show_stop(c->show);
        CHECK(dgx_ge_show_start(c->show, c->kinds, at_ms));
        dgx_ge_show_stop(c->show);
        CHECK(dgx_ge_show_start(c->show, c->kinds, at_ms));
        break;
    case PLAY_STOP: /* played from inside its own play, and stopped there */
        c->at = c->heard + 1, c->answer = STOP;
        dgx_ge_show_play(c->show, at_ms + 150 < 999 ? at_ms + 150 : 999, answers, c); /* short of its end */
        break;
    }
}

/* Every signal of the show answered in turn, on time and in one late call: at 0 and every 100 ms two actors, and the two cues. */
static void answered(const dgx_ge_pack_t *pack, dgx_ge_kinds_t *kinds)
{
    size_t         size, other_size;
    const uint8_t *blob = dgx_ge_pack_blob(pack, TEST_BLOB_CALLS, &size), *other = dgx_ge_pack_blob(pack, TEST_BLOB_SHOW, &other_size);
    dgx_ge_show_t  show;
    caller_t       all = {.show = &show, .at = -1};

    CHECK(dgx_ge_show_open(&show, blob, size) && dgx_ge_show_start(&show, kinds, 0));
    CHECK(!dgx_ge_show_play(&show, 900, answers, &all) && all.heard > 15);
    dgx_ge_show_stop(&show);
    for (answer_t answer = STOP; answer <= PLAY_STOP; ++answer)
        for (int at = 1; at < all.heard; ++at)
            for (int late = 0; late < 2; ++late) {
                caller_t c     = {.show = &show, .kinds = kinds, .other = other, .other_size = other_size, .answer = answer, .at = at};
                bool     ended = false;
                CHECK(dgx_ge_show_open(&show, blob, size) && dgx_ge_show_start(&show, kinds, 0));
                for (uint32_t ms = late ? 900 : 0; ms <= 900 && !c.answered; ms += 50) ended = dgx_ge_show_play(&show, ms, answers, &c);
                /* nothing is said after it, but by the play inside the play */
                CHECK(c.answered && (answer == PLAY_STOP || c.after == 0));
                if (answer == PLAY_STOP && c.heard < c.at) {
                    /* the actor in its step is not played from inside it, and nobody spoke after it: the show goes on */
                    CHECK(!ended && show.cast && show.images);
                } else if (answer == STOP || answer == PLAY_STOP) {
                    CHECK(ended && !show.cast && !show.images && dgx_ge_show_play(&show, 950, answers, &c));
                } else {
                    /* the new one begins whole, from its first moment */
                    CHECK(!ended && show.cast && show.next_cue == 0 && !show.over && show.actors == 2);
                    CHECK(show.cast[0].image == -1 && show.cast[1].image == -1 && !show.cast[0].holding);
                    CHECK(!dgx_ge_show_play(&show, show.start_ms + 50, NULL, NULL) && show.cast[1].image >= 0);
                    CHECK(dgx_ge_show_play(&show, show.start_ms + 2000, NULL, NULL));
                }
                dgx_ge_show_stop(&show);
            }
}

/* what hides an actor, for the test: what it was asked for last, and how many times */
static unsigned hides_asked;
static int      hides_times;
static int      hides_none(const void *space, dgx_ge_rect_t body, int feet_x, int feet_y, unsigned what, dgx_ge_cut_t *cuts, int max)
{
    (void)space, (void)body, (void)feet_x, (void)feet_y, (void)cuts, (void)max;
    if (what) hides_asked = what, ++hides_times;
    return 0;
}

int main(int argc, char **argv)
{
    size_t   size = 0;
    uint8_t *data = read_file(argc > 1 ? argv[1] : "build/test.pack", &size);
    dgx_ge_pack_t pack;
    CHECK(data && dgx_ge_pack_open(&pack, data, size));
    open_pack_scripts(&pack, TEST_BLOB_SCRIPTS, TEST_BLOB_VARIABLES);
    size_t         n;
    const uint8_t *blob = dgx_ge_pack_blob(&pack, TEST_BLOB_SHOW, &n);
    dgx_ge_show_t  show;
    CHECK(blob && dgx_ge_show_open(&show, blob, n) && show.pictures == 2 && show.actors == 2 && show.cues == 3);
    CHECK(!dgx_ge_show_open(&show, data, 12));
    CHECK(dgx_ge_show_open(&show, blob, n));

    dgx_ge_kinds_t kinds;
    CHECK(dgx_ge_kinds_init(&kinds, &pack, 16));
    kinds.scripts = &pack_scripts;
    CHECK(dgx_ge_show_start(&show, &kinds, 1000) && show.cast && !show.over);
    CHECK(show.cast[1].flip && dgx_ge_actor_x(&show.cast[1]) == 80);

    /* still until their cues; then waving from the cue's moment, however late the call */
    CHECK(!dgx_ge_show_play(&show, 1200, NULL, NULL) && show.cast[0].image == TEST_IMG_ONE && show.next_cue == 0);
    CHECK(!dgx_ge_show_play(&show, 1850, NULL, NULL) && show.next_cue == 2);
    CHECK(show.cast[0].script == TEST_WAVE_SCRIPT_WAVING && show.cast[0].image == TEST_IMG_EIGHT); /* from 1300: four, eight, ... at 1800 eight */
    CHECK(show.cast[1].script == TEST_WAVE_SCRIPT_WAVING && show.cast[1].image == TEST_IMG_EIGHT); /* from 1700 */

    /* drawn: the backdrop into the set, the actors into the frame (the one facing the other way flipped) */
    dgx_screen_t   *display = dgx_vscreen_init(320, 200, 16, DgxScreenRGB);
    dgx_ge_frame_t *frame   = dgx_ge_frame_create(display, 0, 0, 320, 200);
    dgx_ge_scene_t *scene   = dgx_ge_scene_create(frame, 2, 8, 8);
    dgx_ge_show_backdrop(&show, &pack, NULL, scene);
    CHECK(scene->set_count == 2 && scene->set[1].color == 3); /* one of 1 bit: no maps, its color as it is */
    CHECK(dgx_ge_show_picture(&show, 1) == TEST_IMG_ONE && dgx_ge_show_picture(&show, 2) == -1);
    /* with the maps of the sets: its color of its set (3: the third), as the frame has it */
    static const uint8_t hero_map[15] = {11, 22, 33};
    const uint8_t       *maps[TEST_SET_COUNT] = {0};
    maps[TEST_SET_HERO] = hero_map;
    dgx_ge_scene_reset(scene, 0);
    dgx_ge_show_backdrop(&show, &pack, maps, scene);
    CHECK(scene->set_count == 2 && scene->set[1].color == 33 && scene->set[0].map == hero_map);
    dgx_ge_scene_actors_begin(scene);
    dgx_ge_show_items(&show, &pack, NULL, scene, NULL, NULL);
    CHECK(scene->actor_count == 2);
    /* drawn the game's way: what it says (here: only the one facing the other way) */
    dgx_ge_scene_actors_begin(scene);
    dgx_ge_show_items(&show, &pack, NULL, scene, placed, &show);
    CHECK(scene->actor_count == 1 && places == 2);
    /* one whose script says it is behind something: the scene is told */
    for (int layer = 0; layer < 2; ++layer) CHECK(dgx_ge_scene_hides(scene, layer, hides_none));
    show.cast[0].behind = 9;
    dgx_ge_scene_actors_begin(scene);
    dgx_ge_show_items(&show, &pack, NULL, scene, NULL, NULL);
    CHECK(scene->actor_count == 2 && hides_asked == 9 && hides_times == 1);
    show.cast[0].behind = 0;

    /* the end at 2000; a skip ends it too */
    CHECK(dgx_ge_show_play(&show, 2000, NULL, NULL) && show.over);
    CHECK(dgx_ge_show_start(&show, &kinds, 5000) && !dgx_ge_show_play(&show, 5100, NULL, NULL));
    dgx_ge_show_skip(&show);
    CHECK(dgx_ge_show_play(&show, 5200, NULL, NULL));
    dgx_ge_show_stop(&show);
    CHECK(!show.cast && !show.images);

    /* pictures alone, no actors: it goes on until its end, not over at once */
    const uint8_t *still = dgx_ge_pack_blob(&pack, TEST_BLOB_STILL, &n);
    CHECK(still && dgx_ge_show_open(&show, still, n) && show.actors == 0 && dgx_ge_show_start(&show, &kinds, 100));
    CHECK(!dgx_ge_show_play(&show, 1500, NULL, NULL) && dgx_ge_show_play(&show, 2100, NULL, NULL));
    dgx_ge_show_stop(&show);

    answered(&pack, &kinds);

    dgx_ge_scene_destroy(&scene);
    dgx_ge_frame_destroy(&frame);
    display->destroy(&display);
    dgx_ge_kinds_free(&kinds);
    close_pack_scripts();
    free(data);
    CHECK_DONE();
}
