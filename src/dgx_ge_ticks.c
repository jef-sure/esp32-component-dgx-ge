#include "dgx_ge_ticks.h"

void dgx_ge_ticks_begin(dgx_ge_ticks_t *t, uint32_t now_ms)
{
    t->begun    = true;
    t->standing = false;
    t->next_ms = t->real_ms = t->world_ms = t->talk_ms = now_ms;
    t->stood_ms = 0;
}

bool dgx_ge_ticks_frame(dgx_ge_ticks_t *t, uint32_t now_ms)
{
    if (!t->tick || !t->period_ms) return false;
    if (!t->begun) dgx_ge_ticks_begin(t, now_ms);
    if (t->playing || (int32_t)(now_ms - t->next_ms) < 0) return false;
    t->playing = true;
    while ((int32_t)(now_ms - t->next_ms) >= 0) {
        const uint32_t past = t->next_ms - t->real_ms; /* 0: the first tick */
        t->real_ms          = t->next_ms;
        t->next_ms += t->period_ms;
        t->standing = t->stands && t->stands(t->ctx);
        if (t->standing) t->stood_ms += past;
        t->world_ms = t->real_ms - t->stood_ms;
        t->talk_ms  = t->standing ? t->talk_ms + past : t->world_ms;
        t->tick(t, t->world_ms, (int32_t)(now_ms - t->next_ms) < 0, t->ctx);
    }
    t->playing = false;
    return true;
}
