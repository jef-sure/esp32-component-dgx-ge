#include <stdlib.h>
#include <string.h>

#include "dgx_ge_glue.h"
#include "dgx_ge_show.h"

#define HEADER_BYTES  12u
#define PICTURE_BYTES 10u
#define ACTOR_BYTES   10u
#define CUE_BYTES     8u

static uint16_t u16_at(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static int16_t  i16_at(const uint8_t *p) { return (int16_t)u16_at(p); }
static uint32_t u32_at(const uint8_t *p) { return (uint32_t)u16_at(p) | (uint32_t)u16_at(p + 2) << 16; }

bool dgx_ge_show_open(dgx_ge_show_t *s, const void *data, size_t size)
{
    memset(s, 0, sizeof(*s));
    const uint8_t *p = data;
    if (!p || size < HEADER_BYTES || u32_at(p) != DGX_GE_SHOW_MAGIC || u16_at(p + 4) != 2) return false;
    const uint16_t pictures = u16_at(p + 6), actors = u16_at(p + 8), cues = u16_at(p + 10);
    if (HEADER_BYTES + pictures * PICTURE_BYTES + actors * ACTOR_BYTES + cues * CUE_BYTES > size) return false;
    s->base = p, s->pictures = pictures, s->actors = actors, s->cues = cues;
    return true;
}

static const uint8_t *picture_at(const dgx_ge_show_t *s, int i) { return s->base + HEADER_BYTES + i * PICTURE_BYTES; }
static const uint8_t *actor_at(const dgx_ge_show_t *s, int i) { return s->base + HEADER_BYTES + s->pictures * PICTURE_BYTES + i * ACTOR_BYTES; }
static const uint8_t *cue_at(const dgx_ge_show_t *s, int i)
{
    return s->base + HEADER_BYTES + s->pictures * PICTURE_BYTES + s->actors * ACTOR_BYTES + i * CUE_BYTES;
}

/*
 * The shows being played, the latest first: what an actor of one says in its step may stop that show, or begin another
 * in its place. Its actors are then taken from the show, but given back only as the play ends that goes through them.
 */
typedef struct playing {
    dgx_ge_actor_t *cast;
    bool            taken; /* from the show: this play gives them back */
    struct playing *up;
} playing_t;
static playing_t *playing;

/* The outermost play that goes through these actors, NULL none: the one that ends last. */
static playing_t *play_of(const dgx_ge_actor_t *cast)
{
    playing_t *of = NULL;
    for (playing_t *p = playing; p; p = p->up)
        if (cast && p->cast == cast) of = p;
    return of;
}

void dgx_ge_show_stop(dgx_ge_show_t *s)
{
    playing_t *p = play_of(s->cast);
    if (p) {
        /* the one in its step comes to the end of it, and none makes another */
        for (int i = 0; i < s->actors; ++i) s->cast[i].holding = true;
        p->taken = true;
    } else {
        free(s->cast);
    }
    free(s->images);
    s->cast = NULL, s->images = NULL;
}

bool dgx_ge_show_start(dgx_ge_show_t *s, dgx_ge_kinds_t *kinds, uint32_t now_ms)
{
    dgx_ge_show_stop(s);
    s->start_ms = now_ms, s->next_cue = 0, s->over = false;
    s->cast     = s->actors ? calloc(s->actors, sizeof(dgx_ge_actor_t)) : NULL;
    s->images   = calloc((size_t)s->actors + s->pictures + 1, sizeof(dgx_image_t));
    if ((s->actors && !s->cast) || !s->images) {
        dgx_ge_show_stop(s);
        return false;
    }
    for (int i = 0; i < s->actors; ++i) {
        const uint8_t       *a    = actor_at(s, i);
        const dgx_ge_anim_t *anim = dgx_ge_kind(kinds, u16_at(a));
        if (!anim) {
            dgx_ge_show_stop(s);
            return false;
        }
        dgx_ge_actor_start(&s->cast[i], anim, a[6], i16_at(a + 2), i16_at(a + 4), now_ms);
        s->cast[i].flip = a[8] & 1;
        s->cast[i].turn = (uint8_t)(a[8] >> 1 & 3);
    }
    return true;
}

/* The actors moved on to a moment; false when what one said has taken them from the show. */
static bool move_on(const dgx_ge_show_t *s, const dgx_ge_actor_t *cast, uint32_t ms, dgx_ge_anim_say_fn say, void *ctx)
{
    for (int i = 0; s->cast == cast && i < s->actors; ++i) dgx_ge_actor_advance(&s->cast[i], ms, say, ctx);
    return s->cast == cast;
}

/* The cues come, each at its own moment, the actors up to it first, then told; then all on to now. */
static void go_on(dgx_ge_show_t *s, uint32_t now_ms, dgx_ge_anim_say_fn say, void *ctx)
{
    const dgx_ge_actor_t *cast = s->cast;
    while (s->next_cue < s->cues) {
        const uint8_t *c  = cue_at(s, s->next_cue);
        const uint32_t at = s->start_ms + u32_at(c);
        if ((int32_t)(now_ms - at) < 0) break;
        ++s->next_cue;
        if (c[4] == DGX_GE_SHOW_END) {
            s->over = true;
            return;
        }
        if (c[4] >= s->actors) continue;
        if (!move_on(s, cast, at, say, ctx)) return;
        dgx_ge_actor_event(&s->cast[c[4]], c[5], at, say, ctx);
        if (s->cast != cast) return;
    }
    move_on(s, cast, now_ms, say, ctx);
}

bool dgx_ge_show_play(dgx_ge_show_t *s, uint32_t now_ms, dgx_ge_anim_say_fn say, void *ctx)
{
    if (s->over || !s->images) return true; /* not begun (its pictures are kept from its start, actors or none) */
    playing_t me = {s->cast, false, playing};
    playing      = &me;
    go_on(s, now_ms, say, ctx);
    playing = me.up;
    if (me.taken) free(me.cast);
    return s->over || !s->images; /* stopped by what an actor said: over; begun anew: the new one is not */
}

void dgx_ge_show_skip(dgx_ge_show_t *s)
{
    s->over = true;
}

/* A picture of the pack as an item: by the map of its set (none: one of 1 bit, in its color). */
int dgx_ge_show_picture(const dgx_ge_show_t *s, int i)
{
    return s->base && i >= 0 && i < s->pictures ? u16_at(picture_at(s, i)) : -1;
}

void dgx_ge_show_backdrop(dgx_ge_show_t *s, const dgx_ge_pack_t *pack, const uint8_t *const *maps, dgx_ge_scene_t *scene)
{
    if (!s->images) return;
    for (int i = 0; i < s->pictures; ++i) {
        const uint8_t *p    = picture_at(s, i);
        dgx_ge_item_t  item = {.x = i16_at(p + 2), .y = i16_at(p + 4), .layer = p[6], .flags = p[7], .color = p[8], .turn = (uint8_t)(p[9] & 3)};
        if (dgx_ge_item_picture(&item, pack, maps, u16_at(p), &s->images[s->actors + i])) dgx_ge_scene_add(scene, &item);
    }
}

void dgx_ge_show_items(dgx_ge_show_t *s, const dgx_ge_pack_t *pack, const uint8_t *const *maps, dgx_ge_scene_t *scene, dgx_ge_show_place_fn place,
                       void *ctx)
{
    if (!s->cast) return;
    for (int i = 0; i < s->actors; ++i) {
        const dgx_ge_actor_t *a    = &s->cast[i];
        const uint8_t        *d    = actor_at(s, i);
        int                   x, y;
        dgx_ge_actor_picture_at(a, &x, &y);
        dgx_ge_item_t item = {.x = (int16_t)x, .y = (int16_t)y, .layer = d[7], .flags = a->flip ? DGX_GE_BLIT_FLIP_X : 0, .color = d[9], .turn = a->turn};
        const bool    shown = place ? place(a, u16_at(d), &item, ctx) : dgx_ge_item_picture(&item, pack, maps, a->image, &s->images[i]);
        if (shown && dgx_ge_scene_actor(scene, &item) && a->behind) dgx_ge_scene_actor_behind(scene, a->behind);
    }
}
