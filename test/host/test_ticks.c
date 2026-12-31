/*
 * The ticks of a game (dgx_ge_ticks.h): each once and at its own moment, those missed one by one and the last seen; the world
 * that stands while a dialog is open, whose own clock goes on; a clock that goes over its end.
 */
#include <string.h>

#include "check.h"
#include "dgx_ge_ticks.h"

typedef struct {
    uint32_t at[16], talk[16], real[16];
    bool     seen[16];
    int      count, within;
    bool     open; /* the dialog */
} played_t;

static void tick(const dgx_ge_ticks_t *t, uint32_t now_ms, bool seen, void *ctx)
{
    played_t *p = ctx;
    CHECK(now_ms == t->world_ms && t->standing == p->open && t->real_ms - t->world_ms == t->stood_ms);
    if (p->count < 16) p->at[p->count] = now_ms, p->talk[p->count] = t->talk_ms, p->real[p->count] = t->real_ms, p->seen[p->count] = seen;
    ++p->count;
    if (p->within++ == 0) CHECK(!dgx_ge_ticks_frame((dgx_ge_ticks_t *)t, t->real_ms + 1000)); /* a call in a tick: nothing */
    --p->within;
}

static bool stands(void *ctx) { return ((played_t *)ctx)->open; }

static void once_each(void)
{
    played_t       p = {0};
    dgx_ge_ticks_t t = {.period_ms = 83, .tick = tick, .ctx = &p};
    /* the first call is the first tick; till the next one nothing */
    CHECK(dgx_ge_ticks_frame(&t, 1000) && p.count == 1 && p.at[0] == 1000 && p.seen[0]);
    CHECK(!dgx_ge_ticks_frame(&t, 1000) && !dgx_ge_ticks_frame(&t, 1082) && p.count == 1);
    CHECK(dgx_ge_ticks_frame(&t, 1083) && p.count == 2 && p.at[1] == 1083 && p.seen[1]);
    /* late by three and a half: each at its moment, the last seen */
    CHECK(dgx_ge_ticks_frame(&t, 1083 + 3 * 83 + 40) && p.count == 5);
    CHECK(p.at[2] == 1166 && p.at[3] == 1249 && p.at[4] == 1332 && !p.seen[2] && !p.seen[3] && p.seen[4]);
    CHECK(!dgx_ge_ticks_frame(&t, 1414) && dgx_ge_ticks_frame(&t, 1415) && p.at[5] == 1415);
}

static void begun(void)
{
    /* begun before the first call, which comes late */
    played_t       p = {0};
    dgx_ge_ticks_t t = {.period_ms = 50, .tick = tick, .ctx = &p};
    dgx_ge_ticks_begin(&t, 100);
    CHECK(p.count == 0 && !dgx_ge_ticks_frame(&t, 99));
    CHECK(dgx_ge_ticks_frame(&t, 210) && p.count == 3 && p.at[0] == 100 && p.at[2] == 200 && p.seen[2] && !p.seen[1]);
    /* begun anew: the clocks are one again */
    p.open   = true;
    t.stands = stands;
    CHECK(dgx_ge_ticks_frame(&t, 250) && t.stood_ms == 50);
    p.open = false;
    dgx_ge_ticks_begin(&t, 1000);
    CHECK(dgx_ge_ticks_frame(&t, 1000) && t.stood_ms == 0 && t.world_ms == 1000 && t.talk_ms == 1000);
}

static void standing(void)
{
    played_t       p = {0};
    dgx_ge_ticks_t t = {.period_ms = 100, .tick = tick, .stands = stands, .ctx = &p};
    dgx_ge_ticks_frame(&t, 0);
    dgx_ge_ticks_frame(&t, 100);
    p.open = true;
    dgx_ge_ticks_frame(&t, 300);
    CHECK(p.count == 4 && p.at[2] == 100 && p.at[3] == 100 && p.talk[2] == 200 && p.talk[3] == 300 && p.real[3] == 300);
    p.open = false;
    dgx_ge_ticks_frame(&t, 500);
    CHECK(p.count == 6 && p.at[4] == 200 && p.at[5] == 300 && p.talk[4] == 200 && p.talk[5] == 300 && t.stood_ms == 200);
    /* another dialog: its clock is ahead by its own time, not by that of the one before */
    p.open = true;
    dgx_ge_ticks_frame(&t, 600);
    CHECK(p.at[6] == 300 && p.talk[6] == 400 && t.stood_ms == 300);
}

/* a dialog open from the first tick: no time has gone by yet for it to stand */
static void standing_at_once(void)
{
    played_t       p = {.open = true};
    dgx_ge_ticks_t t = {.period_ms = 100, .tick = tick, .stands = stands, .ctx = &p};
    CHECK(dgx_ge_ticks_frame(&t, 1000) && t.stood_ms == 0 && t.world_ms == 1000 && t.talk_ms == 1000);
    CHECK(dgx_ge_ticks_frame(&t, 1100) && t.stood_ms == 100 && t.world_ms == 1000 && t.talk_ms == 1100);
}

static void over_the_end(void)
{
    played_t       p = {0};
    dgx_ge_ticks_t t = {.period_ms = 100, .tick = tick, .ctx = &p};
    dgx_ge_ticks_frame(&t, 0xFFFFFF80u);
    CHECK(dgx_ge_ticks_frame(&t, 100) && p.count == 3 && p.at[1] == 0xFFFFFFE4u && p.at[2] == 72);
    /* no period: no ticks, and no loop without an end */
    dgx_ge_ticks_t none = {.tick = tick, .ctx = &p};
    CHECK(!dgx_ge_ticks_frame(&none, 100) && p.count == 3);
}

int main(void)
{
    once_each();
    begun();
    standing();
    standing_at_once();
    over_the_end();
    CHECK_DONE();
}
