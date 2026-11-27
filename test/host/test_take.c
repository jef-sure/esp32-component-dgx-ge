/*
 * Things taken as their kinds say (take on <event>: dgx_ge_take_rule, dgx_ge_take), with build/test.pack: coins into
 * the taker's pockets, as many of a stack as go, the rest left lying, the taker told, a talk for the game; a sabre into
 * the pockets and drawn into the hand; a flask held in the hand, the taker told to drink; a crate searched; venom, of no
 * rule, not taken; no pockets, no room: not taken. A blob of no rules, and one whose rules lie out of its code.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "dgx_ge_pack.h"
#include "dgx_ge_pockets.h"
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

int main(int argc, char **argv)
{
    size_t   size = 0;
    uint8_t *data = read_file(argc > 1 ? argv[1] : "build/test.pack", &size);
    dgx_ge_pack_t pack;
    CHECK(data && dgx_ge_pack_open(&pack, data, size));
    dgx_ge_kinds_t kinds;
    CHECK(dgx_ge_kinds_init(&kinds, &pack, 16));
    const dgx_ge_anim_t *coin = dgx_ge_kind(&kinds, TEST_BLOB_COIN), *sabre = dgx_ge_kind(&kinds, TEST_BLOB_SABRE),
                        *flask = dgx_ge_kind(&kinds, TEST_BLOB_FLASK), *crate = dgx_ge_kind(&kinds, TEST_BLOB_CRATE),
                        *venom = dgx_ge_kind(&kinds, TEST_BLOB_VENOM), *taker_kind = dgx_ge_kind(&kinds, TEST_BLOB_TAKER);
    CHECK(coin && sabre && flask && crate && venom && taker_kind);

    /* the rules as the kinds say them */
    dgx_ge_take_t rule;
    CHECK(dgx_ge_take_rule(coin, TEST_EVENT_PICKED, &rule) && rule.how == DGX_GE_TAKE_POCKETS && rule.point == -1 && rule.event == TEST_EVENT_GOT &&
          rule.talk == TEST_BLOB_TALE);
    CHECK(dgx_ge_take_rule(sabre, TEST_EVENT_PICKED, &rule) && rule.how == DGX_GE_TAKE_POCKETS && rule.point == TEST_POINT_HAND && rule.talk == -1);
    CHECK(dgx_ge_take_rule(flask, TEST_EVENT_PICKED, &rule) && rule.how == DGX_GE_TAKE_HAND && rule.point == TEST_POINT_HAND && rule.event == TEST_EVENT_DRINK);
    CHECK(dgx_ge_take_rule(crate, TEST_EVENT_PICKED, &rule) && rule.how == DGX_GE_TAKE_SEARCH && rule.event == -1);
    CHECK(!dgx_ge_take_rule(venom, TEST_EVENT_PICKED, &rule) && !venom->takes);
    CHECK(!dgx_ge_take_rule(coin, TEST_EVENT_GOT, &rule) && !dgx_ge_take_rule(coin, -1, &rule) && !dgx_ge_take_rule(NULL, TEST_EVENT_PICKED, &rule));
    CHECK(!taker_kind->takes && !taker_kind->keys);

    dgx_ge_actor_t    taker, thing;
    dgx_ge_pockets_t *p = dgx_ge_pockets_create(&kinds, taker_kind->pockets, DGX_GE_ANIM_CARRIED);
    CHECK(p && p->capacity == 3);
    dgx_ge_actor_start(&taker, taker_kind, TEST_TAKER_SCRIPT_IDLE, 0, 0, 0);
    taker.pockets = p;
    dgx_ge_taken_t taken;

    /* seven coins lying: a place of five and the next of two; the taker glad, the game a talk to start */
    dgx_ge_actor_start(&thing, coin, TEST_COIN_SCRIPT_LYING, 10, 0, 0);
    thing.amount = 7;
    CHECK(dgx_ge_take(&taker, &thing, TEST_EVENT_PICKED, 100, NULL, NULL, &taken));
    CHECK(taken.count == 7 && taken.gone && thing.amount == 0 && taken.rule.talk == TEST_BLOB_TALE);
    CHECK(dgx_ge_pockets_count(p, TEST_BLOB_COIN) == 7 && taker.params[TEST_TAKER_PARAM_GLAD] == 1 && taker.script == TEST_TAKER_SCRIPT_IDLE);
    /* ten more: three into the second place, five into the third, two lie on */
    dgx_ge_actor_start(&thing, coin, TEST_COIN_SCRIPT_LYING, 10, 0, 0);
    thing.amount = 10;
    CHECK(dgx_ge_take(&taker, &thing, TEST_EVENT_PICKED, 200, NULL, NULL, &taken) && taken.count == 8 && !taken.gone && thing.amount == 2);
    CHECK(dgx_ge_pockets_count(p, TEST_BLOB_COIN) == 15 && taker.params[TEST_TAKER_PARAM_GLAD] == 2);
    /* the pockets full: not taken, nobody told */
    CHECK(!dgx_ge_take(&taker, &thing, TEST_EVENT_PICKED, 300, NULL, NULL, &taken) && thing.amount == 2 && taker.params[TEST_TAKER_PARAM_GLAD] == 2);

    /* a sabre: into the pockets, and drawn into the hand */
    dgx_ge_pockets_clear(p);
    dgx_ge_actor_start(&thing, sabre, TEST_SABRE_SCRIPT_LYING, 10, 0, 0);
    dgx_ge_actor_event(&thing, TEST_EVENT_PICKED, 400, NULL, NULL); /* the game sent its hit's event: held */
    CHECK(thing.script == TEST_SABRE_SCRIPT_HELD);
    CHECK(dgx_ge_take(&taker, &thing, TEST_EVENT_PICKED, 400, NULL, NULL, &taken) && taken.count == 1 && taken.gone);
    const dgx_ge_actor_t *in_hand = dgx_ge_actor_held(&taker, TEST_POINT_HAND);
    CHECK(in_hand && in_hand->anim == sabre && dgx_ge_pockets_count(p, TEST_BLOB_SABRE) == 0 && taker.params[TEST_TAKER_PARAM_GLAD] == 3);
    dgx_ge_pockets_stow(&taker, TEST_POINT_HAND);

    /* a flask: the thing's actor itself held, the taker drinking */
    dgx_ge_actor_t flask_actor;
    dgx_ge_actor_start(&flask_actor, flask, TEST_FLASK_SCRIPT_LYING, 10, 0, 0);
    CHECK(dgx_ge_take(&taker, &flask_actor, TEST_EVENT_PICKED, 500, NULL, NULL, &taken) && taken.count == 1 && taken.gone);
    CHECK(dgx_ge_actor_held(&taker, TEST_POINT_HAND) == &flask_actor && flask_actor.holder == &taker && taker.script == TEST_TAKER_SCRIPT_DRINKING);
    dgx_ge_actor_drop(&flask_actor);

    /* a crate: searched, nothing moved, the game shows what it holds */
    dgx_ge_actor_start(&taker, taker_kind, TEST_TAKER_SCRIPT_IDLE, 0, 0, 600);
    taker.pockets = p;
    dgx_ge_actor_start(&thing, crate, TEST_CRATE_SCRIPT_CLOSED, 10, 0, 600);
    CHECK(dgx_ge_take(&taker, &thing, TEST_EVENT_PICKED, 600, NULL, NULL, &taken) && taken.rule.how == DGX_GE_TAKE_SEARCH && taken.count == 0 && !taken.gone);
    /* venom: no rule, not taken; no pockets: a coin not taken */
    dgx_ge_actor_start(&thing, venom, TEST_VENOM_SCRIPT_LYING, 10, 0, 600);
    CHECK(!dgx_ge_take(&taker, &thing, TEST_EVENT_PICKED, 600, NULL, NULL, &taken));
    taker.pockets = NULL;
    dgx_ge_actor_start(&thing, coin, TEST_COIN_SCRIPT_LYING, 10, 0, 600);
    CHECK(!dgx_ge_take(&taker, &thing, TEST_EVENT_PICKED, 600, NULL, NULL, &taken) && taker.params[TEST_TAKER_PARAM_GLAD] == 0);

    /* the rules out of the code: the blob is refused */
    {
        const uint8_t *b = dgx_ge_pack_blob(&pack, TEST_BLOB_COIN, &size);
        uint8_t       *copy = malloc(size);
        memcpy(copy, b, size);
        const uint32_t code_size = (uint32_t)(copy[12] | copy[13] << 8), keys = (uint32_t)(copy[18] | copy[19] << 8) - 1;
        uint8_t       *code = copy + 20 + 2 * coin->scripts + 2 * coin->params + 2 * coin->scripts * coin->events;
        const uint32_t past = keys + 2 * coin->scripts;
        dgx_ge_anim_t  t;
        CHECK(dgx_ge_anim_open(&t, copy, size) && t.takes);
        code[past] = (uint8_t)(code_size + 1), code[past + 1] = (uint8_t)((code_size + 1) >> 8); /* its rules past the code's end */
        CHECK(!dgx_ge_anim_open(&t, copy, size));
        code[past] = (uint8_t)(past + 3), code[past + 1] = (uint8_t)((past + 3) >> 8); /* where they are, */
        code[past + 2] = 200;                                                           /* but 200 of them: past the end */
        CHECK(!dgx_ge_anim_open(&t, copy, size));
        code[past] = code[past + 1] = 0; /* none */
        CHECK(dgx_ge_anim_open(&t, copy, size) && !t.takes);
        free(copy);
    }

    dgx_ge_pockets_destroy(&p);
    dgx_ge_kinds_free(&kinds);
    free(data);
    CHECK_DONE();
}
