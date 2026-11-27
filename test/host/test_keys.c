/*
 * The keys rules of an animation (keys of the language, dgx_ge_actor_control), with build/keys/keys.pack made by
 * make_keys_pack.py: a line's event at now and the buttons it uses, fresh again once let go; key() against fresh();
 * forward and back by the way the actor faces, mirrored and turned; a piece included in every row (stop when dead); a
 * table of pictures; a signal the game answers, with an event of its own; lines that go on, reading the actor in the
 * script an event led to; a button read by a step of a script; a kind with no rules; a table of rules out of its code
 * refused. The input's used buttons (dgx_ge_input_use).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "dgx_ge_anim.h"
#include "dgx_ge_pack.h"
#include "keys_pack.h"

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

/* What the game hears: the signals, in order, and when; a signal it answers with an event of its own. */
static struct {
    int      signals[8];
    uint32_t at[8];
    int      count;
    int      answer_with; /* the event to send on signal 7, -1 none */
} heard;

static void say(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    if (what != DGX_GE_ANIM_SIGNAL) return;
    if (heard.count < 8) heard.signals[heard.count] = value, heard.at[heard.count] = at_ms, ++heard.count;
    if (value == 7 && heard.answer_with >= 0) dgx_ge_actor_event(actor, heard.answer_with, at_ms, say, ctx);
}

static void hear_none(void)
{
    memset(&heard, 0, sizeof heard);
    heard.answer_with = -1;
}

/* An input whose buttons are these now, as a tick gives them. */
static void press(dgx_ge_input_t *in, uint32_t held)
{
    dgx_ge_input_update(in, held);
}

int main(int argc, char **argv)
{
    size_t   size;
    uint8_t *data = read_file(argc > 1 ? argv[1] : "build/keys/keys.pack", &size);
    dgx_ge_pack_t pack;
    CHECK(data && dgx_ge_pack_open(&pack, data, size));
    size_t         n;
    const uint8_t *blob = dgx_ge_pack_blob(&pack, KY_BLOB_HERO, &n);
    dgx_ge_anim_t  hero, plain;
    CHECK(blob && dgx_ge_anim_open(&hero, blob, n) && hero.keys);
    const uint8_t *plain_blob = dgx_ge_pack_blob(&pack, KY_BLOB_PLAIN, &n);
    CHECK(plain_blob && dgx_ge_anim_open(&plain, plain_blob, n) && !plain.keys);

    /* the input: used only of those held; held still, not fresh; let go, fresh again */
    {
        dgx_ge_input_t in = {0};
        CHECK(sizeof(dgx_ge_input_t) == 48);
        press(&in, DGX_GE_KEY_UP | DGX_GE_KEY_A);
        dgx_ge_input_use(&in, DGX_GE_KEY_UP | DGX_GE_KEY_DOWN);
        CHECK(in.used == DGX_GE_KEY_UP);
        press(&in, DGX_GE_KEY_UP);
        CHECK(in.used == DGX_GE_KEY_UP && in.held == DGX_GE_KEY_UP);
        press(&in, 0);
        CHECK(in.used == 0);
        press(&in, DGX_GE_KEY_UP);
        CHECK(in.used == 0 && in.pressed == DGX_GE_KEY_UP);
    }

    dgx_ge_actor_t a;
    dgx_ge_input_t in;

    /* forward and up, both fresh: a jump at now, the two used; held on, they are not fresh: the arrow alone goes */
    hear_none();
    memset(&in, 0, sizeof in);
    dgx_ge_actor_start(&a, &hero, KY_HERO_SCRIPT_STAND, 50, 50, 0);
    press(&in, DGX_GE_KEY_RIGHT | DGX_GE_KEY_UP);
    CHECK(dgx_ge_actor_control(&a, &in, 100, say, NULL));
    CHECK(a.script == KY_HERO_SCRIPT_LEAP && a.image == KY_IMG_LEAP && a.entered_ms == 100);
    CHECK(in.used == (DGX_GE_KEY_RIGHT | DGX_GE_KEY_UP));
    dgx_ge_actor_start(&a, &hero, KY_HERO_SCRIPT_STAND, 50, 50, 100);
    press(&in, DGX_GE_KEY_RIGHT | DGX_GE_KEY_UP);
    CHECK(dgx_ge_actor_control(&a, &in, 200, say, NULL));
    CHECK(a.script == KY_HERO_SCRIPT_WENT && a.params[KY_HERO_PARAM_WENT] == 1); /* key(fwd): held, used or not */
    /* let go and pressed anew: a jump again */
    press(&in, 0);
    press(&in, DGX_GE_KEY_RIGHT | DGX_GE_KEY_UP);
    dgx_ge_actor_start(&a, &hero, KY_HERO_SCRIPT_STAND, 50, 50, 200);
    CHECK(dgx_ge_actor_control(&a, &in, 300, say, NULL) && a.script == KY_HERO_SCRIPT_LEAP);
    CHECK(heard.count == 0);

    /* mirrored: forward is the left arrow, back the right; the turn uses the arrows held */
    memset(&in, 0, sizeof in);
    dgx_ge_actor_start(&a, &hero, KY_HERO_SCRIPT_STAND, 50, 50, 0);
    a.flip = true;
    press(&in, DGX_GE_KEY_LEFT);
    CHECK(dgx_ge_actor_control(&a, &in, 100, say, NULL) && a.script == KY_HERO_SCRIPT_WENT);
    dgx_ge_actor_start(&a, &hero, KY_HERO_SCRIPT_STAND, 50, 50, 100);
    a.flip = true;
    press(&in, 0);
    press(&in, DGX_GE_KEY_RIGHT | DGX_GE_KEY_A);
    CHECK(dgx_ge_actor_control(&a, &in, 200, say, NULL) && a.script == KY_HERO_SCRIPT_TURNED);
    CHECK(!a.flip && in.used == DGX_GE_KEY_RIGHT); /* the script turned it round; only arrows used, A not */
    /* now facing right: the right arrow is forward (its rows' rules go on: a go, then nothing more) */
    press(&in, 0);
    press(&in, DGX_GE_KEY_RIGHT);
    CHECK(dgx_ge_actor_control(&a, &in, 300, say, NULL) && a.script == KY_HERO_SCRIPT_WENT);

    /* turned a quarter clockwise, facing down: forward is the down arrow, not the right one */
    memset(&in, 0, sizeof in);
    dgx_ge_actor_start(&a, &hero, KY_HERO_SCRIPT_DOWN_TURNED, 50, 50, 0);
    dgx_ge_actor_advance(&a, 10, say, NULL);
    CHECK(dgx_ge_actor_rotation(&a) == 90);
    press(&in, DGX_GE_KEY_RIGHT);
    CHECK(!dgx_ge_actor_control(&a, &in, 100, say, NULL) && a.script == KY_HERO_SCRIPT_DOWN_TURNED);
    press(&in, DGX_GE_KEY_DOWN);
    CHECK(dgx_ge_actor_control(&a, &in, 200, say, NULL) && a.script == KY_HERO_SCRIPT_WENT);

    /* the piece every row includes: dead, no button does anything */
    memset(&in, 0, sizeof in);
    dgx_ge_actor_start(&a, &hero, KY_HERO_SCRIPT_STAND, 50, 50, 0);
    a.params[KY_HERO_PARAM_DEAD] = 1;
    press(&in, DGX_GE_KEY_RIGHT | DGX_GE_KEY_UP | DGX_GE_KEY_SELECT);
    CHECK(!dgx_ge_actor_control(&a, &in, 100, say, NULL) && a.script == KY_HERO_SCRIPT_STAND && in.used == 0 && heard.count == 0);

    /* a crouch only from the pictures of its table */
    memset(&in, 0, sizeof in);
    dgx_ge_actor_start(&a, &hero, KY_HERO_SCRIPT_STAND, 50, 50, 0);
    dgx_ge_actor_advance(&a, 150, say, NULL);
    CHECK(a.image == KY_IMG_STAND_2);
    press(&in, DGX_GE_KEY_DOWN);
    CHECK(dgx_ge_actor_control(&a, &in, 150, say, NULL) && a.script == KY_HERO_SCRIPT_CROUCH);
    dgx_ge_actor_start(&a, &hero, KY_HERO_SCRIPT_STAND, 50, 50, 0);
    a.image = KY_IMG_LEAP; /* as if it showed another picture */
    CHECK(!dgx_ge_actor_control(&a, &in, 50, say, NULL) && a.script == KY_HERO_SCRIPT_STAND);

    /* a signal goes on to the lines after it: the game told at now, and the jump made in the same tick */
    hear_none();
    memset(&in, 0, sizeof in);
    dgx_ge_actor_start(&a, &hero, KY_HERO_SCRIPT_STAND, 50, 50, 0);
    press(&in, DGX_GE_KEY_SELECT | DGX_GE_KEY_RIGHT | DGX_GE_KEY_UP);
    CHECK(dgx_ge_actor_control(&a, &in, 120, say, NULL) && a.script == KY_HERO_SCRIPT_LEAP);
    CHECK(heard.count == 1 && heard.signals[0] == 7 && heard.at[0] == 120);
    /* held on, not pressed this tick: no signal */
    hear_none();
    dgx_ge_actor_start(&a, &hero, KY_HERO_SCRIPT_STAND, 50, 50, 120);
    press(&in, DGX_GE_KEY_SELECT);
    CHECK(!dgx_ge_actor_control(&a, &in, 200, say, NULL) && heard.count == 0);
    /* the game answers the signal with an event of its own: taken at now, and the lines after it read the actor there */
    hear_none();
    heard.answer_with = KY_HERO_EVENT_GO;
    memset(&in, 0, sizeof in);
    dgx_ge_actor_start(&a, &hero, KY_HERO_SCRIPT_STAND, 50, 50, 0);
    press(&in, DGX_GE_KEY_SELECT | DGX_GE_KEY_RIGHT | DGX_GE_KEY_UP);
    CHECK(!dgx_ge_actor_control(&a, &in, 130, say, NULL)); /* the jump of the line after it means nothing in went */
    /* the line's use is done all the same, as the line says: whether its event was taken is the matrix's */
    CHECK(a.script == KY_HERO_SCRIPT_WENT && a.entered_ms == 130 && in.used == (DGX_GE_KEY_RIGHT | DGX_GE_KEY_UP));

    /* a line that goes on: the next reads the actor in the script its event led to */
    hear_none();
    memset(&in, 0, sizeof in);
    dgx_ge_actor_start(&a, &hero, KY_HERO_SCRIPT_RUNNING, 50, 50, 0);
    press(&in, DGX_GE_KEY_A);
    CHECK(dgx_ge_actor_control(&a, &in, 100, say, NULL) && a.script == KY_HERO_SCRIPT_RAN);
    CHECK(heard.count == 1 && heard.signals[0] == 9);
    hear_none();
    dgx_ge_actor_start(&a, &hero, KY_HERO_SCRIPT_RUNNING, 50, 50, 0);
    press(&in, 0);
    CHECK(!dgx_ge_actor_control(&a, &in, 100, say, NULL) && heard.count == 0);

    /* a tap: the pointer just down, not held down (key(tap) is that) */
    hear_none();
    memset(&in, 0, sizeof in);
    dgx_ge_actor_start(&a, &hero, KY_HERO_SCRIPT_RUNNING, 50, 50, 0);
    dgx_ge_input_pointer(&in, 5, 5, true);
    press(&in, 0);
    CHECK(!dgx_ge_actor_control(&a, &in, 100, say, NULL) && heard.count == 1 && heard.signals[0] == 11);
    hear_none();
    dgx_ge_input_pointer(&in, 5, 5, true); /* still down: no tap */
    CHECK(!dgx_ge_actor_control(&a, &in, 200, say, NULL) && heard.count == 0);

    /* a script with no rules, a kind with none, no input: nothing */
    dgx_ge_actor_start(&a, &hero, KY_HERO_SCRIPT_LEAP, 50, 50, 0);
    press(&in, DGX_GE_KEY_RIGHT | DGX_GE_KEY_UP);
    CHECK(!dgx_ge_actor_control(&a, &in, 100, say, NULL) && a.script == KY_HERO_SCRIPT_LEAP);
    dgx_ge_actor_start(&a, &plain, KY_PLAIN_SCRIPT_STAND, 50, 50, 0);
    CHECK(!dgx_ge_actor_control(&a, &in, 100, say, NULL) && a.script == KY_PLAIN_SCRIPT_STAND);
    dgx_ge_actor_start(&a, &hero, KY_HERO_SCRIPT_STAND, 50, 50, 0);
    CHECK(!dgx_ge_actor_control(&a, NULL, 100, say, NULL) && a.script == KY_HERO_SCRIPT_STAND);

    /* a step of a script reads the game's input; within dgx_ge_actor_control the given one stands in for it, then back */
    {
        dgx_ge_input_t player = {0};
        dgx_ge_expr_input     = &player;
        dgx_ge_actor_start(&a, &hero, KY_HERO_SCRIPT_WAITS, 50, 50, 0);
        dgx_ge_actor_advance(&a, 250, say, NULL);
        CHECK(a.params[KY_HERO_PARAM_SEEN] == 0);
        press(&player, DGX_GE_KEY_A);
        dgx_ge_actor_advance(&a, 350, say, NULL);
        CHECK(a.params[KY_HERO_PARAM_SEEN] == 1);
        dgx_ge_actor_start(&a, &hero, KY_HERO_SCRIPT_STAND, 50, 50, 0);
        dgx_ge_actor_control(&a, &in, 100, say, NULL);
        CHECK(dgx_ge_expr_input == &player);
        dgx_ge_expr_input = NULL;
    }

    /* the table of the rules out of the code, or a block it names: the blob is refused; with none, it opens as before */
    {
        const uint8_t *hb = dgx_ge_pack_blob(&pack, KY_BLOB_HERO, &n);
        uint8_t       *copy = malloc(n);
        memcpy(copy, hb, n);
        dgx_ge_anim_t t;
        const uint32_t code_size = (uint32_t)(copy[12] | copy[13] << 8 | copy[14] << 16 | (uint32_t)copy[15] << 24);
        copy[18] = (uint8_t)(code_size & 0xFF), copy[19] = (uint8_t)(code_size >> 8); /* its table past the end */
        CHECK(!dgx_ge_anim_open(&t, copy, n));
        memcpy(copy, hb, n);
        const uint32_t table = (uint32_t)(copy[18] | copy[19] << 8) - 1;
        uint8_t       *row   = copy + 20 + 2 * hero.scripts + 2 * hero.params + 2 * hero.scripts * hero.events + table;
        row[0] = (uint8_t)((code_size + 1) & 0xFF), row[1] = (uint8_t)((code_size + 1) >> 8); /* a block past the end */
        CHECK(!dgx_ge_anim_open(&t, copy, n));
        memcpy(copy, hb, n);
        copy[18] = copy[19] = 0;
        CHECK(dgx_ge_anim_open(&t, copy, n) && !t.keys);
        free(copy);
    }

    free(data);
    CHECK_DONE();
}
