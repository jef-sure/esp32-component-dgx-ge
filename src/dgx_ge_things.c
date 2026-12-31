#include <stdlib.h>
#include <string.h>

#include "esp_log.h"

#include "dgx_ge_glue.h"
#include "dgx_ge_script.h"
#include "dgx_ge_things.h"

static const char *TAG = "dgx-ge";

#define HOPS 8 /* so many scenes a thing may go through in one play: neighbours that lead into each other for ever are the game's mistake */

bool dgx_ge_things_create(dgx_ge_things_t *t, dgx_ge_world_t *world, dgx_ge_kinds_t *kinds, int capacity)
{
    memset(t, 0, sizeof(*t));
    t->scene  = -1;
    t->places = world && kinds && capacity > 0 ? calloc((size_t)capacity, sizeof(dgx_ge_thing_t)) : NULL;
    if (!t->places) return false;
    t->world    = world;
    t->kinds    = kinds;
    t->capacity = capacity;
    return true;
}

/* ---- places ---- */

/* Nothing of it is here any more: it vanished, or is in the pockets of who held it. */
static bool over(const dgx_ge_thing_t *p)
{
    return p->gone || !p->actor.amount;
}

static void give_up(dgx_ge_things_t *t, int i)
{
    dgx_ge_thing_t *p = &t->places[i];
    if (!p->used) return;
    dgx_ge_actor_drop(&p->actor);
    if (t->bodies) dgx_ge_collisions_remove(t->bodies, t->first + i);
    p->used = false;
}

/* A free place, taken, with no record; -1: none, told once. */
static int take_place(dgx_ge_things_t *t)
{
    for (int i = 0; i < t->capacity; ++i) {
        dgx_ge_thing_t *p = &t->places[i];
        if (p->used) continue;
        memset(p, 0, sizeof(*p));
        p->used   = true;
        p->handle = -1;
        return i;
    }
    if (!t->told_full) ESP_LOGW(TAG, "things: no place for one more (of %d)", t->capacity);
    t->told_full = true;
    return -1;
}

void dgx_ge_things_clear(dgx_ge_things_t *t)
{
    for (int i = 0; i < t->capacity; ++i) give_up(t, i);
    t->scene     = -1;
    t->told_full = false;
}

void dgx_ge_things_destroy(dgx_ge_things_t *t)
{
    dgx_ge_things_clear(t);
    free(t->places);
    t->places   = NULL;
    t->capacity = 0;
}

/* What it stands on, and the scene its script is told it is in: that of its place. */
static void ground(const dgx_ge_things_t *t, dgx_ge_thing_t *p)
{
    p->actor.scene   = (int16_t)p->scene;
    p->actor.terrain = p->actor.holder || !t->terrain ? NULL : t->terrain(p->scene, t->ctx);
}

/* ---- what a thing says ---- */

static void said(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    dgx_ge_things_t *t   = ctx;
    const size_t     at  = (size_t)((const uint8_t *)a - (const uint8_t *)t->places);
    const bool       its = (const uint8_t *)a >= (const uint8_t *)t->places && at < (size_t)t->capacity * sizeof(dgx_ge_thing_t);
    if (its && what == DGX_GE_ANIM_VANISH) {
        ((dgx_ge_thing_t *)(void *)a)->gone = true;
        return;
    }
    if (its && what == DGX_GE_ANIM_TELL) {
        if (a->holder) dgx_ge_actor_event(a->holder, value, at_ms, said, t);
        return;
    }
    if (t->say) t->say(a, what, value, at_ms, t->say_ctx);
}

typedef struct {
    dgx_ge_anim_say_fn say;
    void              *ctx;
} heard_t;

/* Who hears what the things say from now on; the one before, to be put back: this may be inside a play. */
static heard_t hears(dgx_ge_things_t *t, dgx_ge_anim_say_fn say, void *ctx)
{
    const heard_t was = {t->say, t->say_ctx};
    t->say = say, t->say_ctx = ctx;
    return was;
}

/* a thing caught up from its record says nothing, but may have vanished meanwhile */
static void vanished(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    (void)value, (void)at_ms, (void)ctx;
    if (what == DGX_GE_ANIM_VANISH) ((dgx_ge_thing_t *)(void *)a)->gone = true;
}

/* ---- records ---- */

static uint32_t mix(uint32_t h, uint32_t v)
{
    return (h ^ v) * 16777619u;
}

static uint32_t mark_of(const dgx_ge_object_t *o)
{
    uint32_t h = mix(2166136261u, (uint32_t)o->scene | (uint32_t)o->kind << 16);
    h          = mix(h, (uint32_t)o->script | (uint32_t)o->count << 8 | (uint32_t)o->box << 16 | (uint32_t)o->flip << 24 | (uint32_t)o->turn << 25);
    h          = mix(mix(mix(h, (uint32_t)o->x), (uint32_t)o->y), o->since_ms);
    for (int i = 0; i < DGX_GE_WORLD_PARAMS; ++i) h = mix(h, (uint32_t)o->params[i]);
    return h;
}

/* A thing as it is now into its record; how many lie there and its box are the world's, and stay. */
static void keep(dgx_ge_things_t *t, dgx_ge_thing_t *p)
{
    dgx_ge_object_t o;
    if (p->handle < 0 || !dgx_ge_world_get(t->world, p->handle, &o)) return;
    const uint8_t count = o.count;
    dgx_ge_object_of(&o, &p->actor);
    o.scene = p->scene;
    o.count = count;
    p->kept = mark_of(&o);
    dgx_ge_world_put(t->world, p->handle, &o);
}

static bool moves(const dgx_ge_actor_t *a)
{
    return a->vx || a->vy || a->ax || a->ay || a->path;
}

/* A thing that has moved past the edge of its scene is in the next one; false: nowhere any more. */
static bool leave(dgx_ge_things_t *t, dgx_ge_thing_t *p)
{
    for (int n = 0; n < HOPS; ++n) {
        int scene = p->scene, dx = 0, dy = 0;
        if (!t->leaves(&scene, dgx_ge_actor_x(&p->actor), dgx_ge_actor_y(&p->actor), &dx, &dy, t->ctx)) return false;
        if (scene == p->scene && !dx && !dy) return true;
        dgx_ge_actor_shift(&p->actor, -dx, -dy);
        p->scene       = (uint16_t)scene;
        p->actor.scene = (int16_t)scene;
    }
    return true;
}

/* A place is the thing of a record, as it is now; false: its kind is none, the place is free again. */
static bool make(dgx_ge_things_t *t, int i, int32_t handle, const dgx_ge_object_t *o, uint32_t now_ms)
{
    dgx_ge_thing_t      *p    = &t->places[i];
    const dgx_ge_anim_t *anim = dgx_ge_kind(t->kinds, o->kind);
    if (!anim) {
        give_up(t, i);
        return false;
    }
    dgx_ge_object_actor(o, anim, &p->actor);
    p->handle = handle;
    p->scene  = o->scene;
    p->gone   = false;
    p->taker  = NULL;
    if (t->bodies) dgx_ge_collisions_remove(t->bodies, t->first + i); /* another body, met anew */
    ground(t, p);
    dgx_ge_actor_rehearse_said(&p->actor, now_ms, vanished, NULL);
    /* its script may have taken it over the edge since, at rest there already */
    if (t->leaves && (p->actor.x != o->x || p->actor.y != o->y) && !leave(t, p)) p->gone = true;
    keep(t, p);
    return true;
}

static bool shown(const dgx_ge_things_t *t, int32_t handle)
{
    for (int i = 0; i < t->capacity; ++i)
        if (t->places[i].used && t->places[i].handle == handle) return true;
    return false;
}

/* The records of the scene as actors: those the game has changed or taken away looked at, the new ones shown. */
static void look(dgx_ge_things_t *t, uint32_t now_ms)
{
    dgx_ge_object_t o;
    for (int i = 0; i < t->capacity; ++i) {
        dgx_ge_thing_t *p = &t->places[i];
        if (!p->used || p->handle < 0) continue;
        if (!dgx_ge_world_get(t->world, p->handle, &o)) give_up(t, i);
        else if (mark_of(&o) == p->kept) continue;
        else if (o.scene != t->scene) give_up(t, i);
        else make(t, i, p->handle, &o, now_ms);
    }
    for (int32_t h = t->scene < 0 ? -1 : dgx_ge_world_next(t->world, t->scene, -1); h >= 0; h = dgx_ge_world_next(t->world, t->scene, h)) {
        if (shown(t, h) || !dgx_ge_world_get(t->world, h, &o) || (t->thing && !t->thing(&o, t->ctx)) || !dgx_ge_kind(t->kinds, o.kind)) continue;
        const int i = take_place(t);
        if (i < 0) return;
        make(t, i, h, &o, now_ms);
    }
}

void dgx_ge_things_show(dgx_ge_things_t *t, int scene, uint32_t now_ms)
{
    for (int i = 0; i < t->capacity; ++i) {
        dgx_ge_thing_t *p = &t->places[i];
        dgx_ge_object_t o;
        if (!p->used || p->handle < 0 || p->falls) continue;
        /* as events sent since the play have made it, unless the game has changed the record itself */
        if (dgx_ge_world_get(t->world, p->handle, &o) && mark_of(&o) == p->kept) keep(t, p);
        give_up(t, i);
    }
    t->scene = scene;
    look(t, now_ms);
}

/* ---- in hands and in flight ---- */

/* A thing where its holder holds it: at the point of the picture he shows, by its own point of that name; a picture without one leaves it where it is. */
static void to_hand(const dgx_ge_things_t *t, const dgx_ge_actor_t *holder, dgx_ge_actor_t *a)
{
    dgx_ge_point_t at, grip = {0};
    if (holder->image < 0 || !dgx_ge_pack_point(t->kinds->pack, holder->image, a->held_at, &at)) return;
    if (a->image >= 0) dgx_ge_pack_point(t->kinds->pack, a->image, a->held_at, &grip);
    int     x, y;
    int32_t dx = at.x - grip.x, dy = at.y - grip.y;
    dgx_ge_actor_picture_at(holder, &x, &y);
    dgx_ge_orient_apply(dgx_ge_actor_orient(holder), &dx, &dy);
    a->x    = (x + dx) * 256;
    a->y    = (y + dy) * 256;
    a->flip = holder->flip;
    a->turn = holder->turn;
}

/* Let go of, a thing begins its script anew where it is: there its record has it, not where it was taken. */
static void enter_here(dgx_ge_actor_t *a, uint32_t at_ms)
{
    a->entered_ms   = at_ms;
    a->entered_x    = a->x;
    a->entered_y    = a->y;
    a->entered_flip = a->flip;
    a->entered_turn = a->turn;
    memcpy(a->entered_params, a->params, sizeof(a->entered_params));
}

/*
 * One in a hand goes with it, in the scene shown. Out of it otherwise than by a release (dropped, its holder begun anew)
 * it lies where it is; put away into the pockets, it is there: amount 0.
 */
static void in_hand(dgx_ge_things_t *t, dgx_ge_thing_t *p, uint32_t now_ms)
{
    dgx_ge_actor_t *a = &p->actor;
    if (t->scene >= 0) p->scene = (uint16_t)t->scene;
    if (a->holder && dgx_ge_actor_held(a->holder, a->held_at) == a) {
        to_hand(t, a->holder, a);
        return;
    }
    a->holder = NULL;
    p->held   = false;
    enter_here(a, now_ms);
}

/* One that is free and has come to rest is a record; the world full of what is kept, it is tried again while its scene is shown. */
static void settle(dgx_ge_things_t *t, dgx_ge_thing_t *p)
{
    dgx_ge_object_t o = {.scene = p->scene};
    dgx_ge_object_of(&o, &p->actor);
    p->handle = dgx_ge_world_add(t->world, &o);
    p->kept   = mark_of(&o);
}

dgx_ge_actor_t *dgx_ge_things_release(dgx_ge_things_t *t, dgx_ge_actor_t *holder, int scene, int event, uint32_t at_ms, dgx_ge_anim_say_fn say, void *ctx)
{
    dgx_ge_actor_t *a = dgx_ge_anim_said_thing();
    if (!a) return NULL;
    dgx_ge_thing_t *p = NULL;
    for (int i = 0; i < t->capacity && !p; ++i)
        if (t->places[i].used && &t->places[i].actor == a) p = &t->places[i];
    if (!p) {
        /* out of the pockets: the hand it was drawn into is needed for the next one */
        const int i = dgx_ge_actor_stepping(a) ? -1 : take_place(t);
        if (i < 0) return NULL;
        p        = &t->places[i];
        p->actor = *a;
    }
    a        = &p->actor;
    p->held  = false;
    p->scene = (uint16_t)scene;
    to_hand(t, holder, a);
    ground(t, p);
    dgx_ge_actor_restart(a, at_ms, a->x, a->y, a->vx, a->vy);
    enter_here(a, at_ms);
    const heard_t was = hears(t, say, ctx);
    if (event >= 0) dgx_ge_actor_event(a, event, at_ms, said, t);
    hears(t, was.say, was.ctx);
    return a;
}

bool dgx_ge_things_said_held(dgx_ge_things_t *t, dgx_ge_actor_t *holder, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, dgx_ge_anim_say_fn say, void *ctx)
{
    if (what != DGX_GE_ANIM_HELD) return false;
    const heard_t was = hears(t, say, ctx);
    dgx_ge_anim_said_held(holder, what, value, at_ms, said, t);
    hears(t, was.say, was.ctx);
    return true;
}

/* ---- taking ---- */

/* Is there room for one of a thing where its rule says? */
static bool room_for(const dgx_ge_actor_t *taker, const dgx_ge_actor_t *thing, const dgx_ge_take_t *rule)
{
    dgx_ge_pocket_t record;
    if (rule->how == DGX_GE_TAKE_POCKETS)
        return taker->pockets && dgx_ge_pocket_of(&record, thing) && dgx_ge_pockets_fits(taker->pockets, &record, 1) == 1;
    if (rule->how != DGX_GE_TAKE_HAND) return true;
    if (rule->point < 0 || dgx_ge_actor_held(taker, rule->point)) return false;
    bool free = dgx_ge_actor_carried(taker, rule->point) >= 0;
    for (int i = 0; i < DGX_GE_ANIM_CARRIED; ++i) free |= taker->carried[i] < 0 && !taker->items[i];
    return free;
}

static dgx_ge_hit_verdict_t judged(int by, dgx_ge_actor_t *a, int on, dgx_ge_actor_t *b, dgx_ge_hit_t *hit, void *ctx)
{
    dgx_ge_things_t           *t = ctx;
    const dgx_ge_hit_verdict_t v = t->judge ? t->judge(by, a, on, b, hit, t->ctx) : DGX_GE_HIT_SEND;
    const int                  i = on - t->first;
    dgx_ge_take_t              rule;
    if (v != DGX_GE_HIT_SEND || i < 0 || i >= t->capacity || hit->event < 0 || !dgx_ge_take_rule(b->anim, hit->event, &rule)) return v;
    for (int k = 0; k < t->capacity; ++k)
        if (t->places[k].used && t->places[k].taker == a) return DGX_GE_HIT_PASS; /* it has one already */
    if (t->places[i].taker || t->places[i].gone || !room_for(a, b, &rule)) return DGX_GE_HIT_PASS;
    t->places[i].taker = a;
    t->places[i].event = hit->event;
    return v;
}

static void take(dgx_ge_things_t *t, int i, uint32_t now_ms)
{
    dgx_ge_thing_t *p     = &t->places[i];
    dgx_ge_actor_t *taker = p->taker;
    dgx_ge_taken_t  taken;
    dgx_ge_object_t o;
    int32_t         left = -1; /* where the rest of it lies */
    p->taker = NULL;
    if (p->gone) return;
    /* in a hand it has no record; it is out of the world before the taker is told, who may let go of it at once */
    dgx_ge_take_t rule;
    if (!dgx_ge_take_rule(p->actor.anim, p->event, &rule)) return;
    if (rule.how == DGX_GE_TAKE_HAND) {
        /* one goes into a hand: of more, the rest lies as its record has it, shown by another place at the next play */
        if (p->actor.amount > 1 && dgx_ge_world_get(t->world, p->handle, &o)) {
            left    = p->handle;
            o.count = (uint8_t)(p->actor.amount - 1);
            dgx_ge_world_put(t->world, left, &o);
            p->actor.amount = 1;
        } else {
            dgx_ge_world_remove(t->world, p->handle);
        }
        p->handle        = -1;
        p->actor.terrain = NULL;
        dgx_ge_actor_restart(&p->actor, p->actor.moved_ms, p->actor.x, p->actor.y, 0, 0);
        p->actor.ax = p->actor.ay = 0;
        if (t->bodies) dgx_ge_collisions_remove(t->bodies, t->first + i);
    }
    if (!dgx_ge_take(taker, &p->actor, p->event, now_ms, said, t, &taken)) return;
    p->held = rule.how == DGX_GE_TAKE_HAND && p->actor.holder;
    if (left >= 0) taken.gone = false;
    if (taken.gone && rule.how == DGX_GE_TAKE_POCKETS) {
        dgx_ge_world_remove(t->world, p->handle);
        p->handle = -1;
    }
    if (t->taken) t->taken(t, &p->actor, left >= 0 ? left : p->handle, taker, &taken, now_ms, t->ctx);
    if (rule.how != DGX_GE_TAKE_POCKETS) return;
    if (taken.gone) {
        give_up(t, i);
    } else if (p->handle >= 0 && dgx_ge_world_get(t->world, p->handle, &o)) {
        /* what is left lies as it lay: as its record has it, not as the one that was taken */
        o.count = p->actor.amount;
        dgx_ge_world_put(t->world, p->handle, &o);
        make(t, i, p->handle, &o, now_ms);
    }
}

/* ---- a play ---- */

static void meet(dgx_ge_things_t *t, uint32_t now_ms)
{
    for (int i = 0; i < t->capacity; ++i) {
        dgx_ge_thing_t *p = &t->places[i];
        if (p->used && !over(p) && !p->actor.holder && p->scene == t->scene)
            dgx_ge_collisions_set_actor(t->bodies, t->first + i, t->kinds->pack, &p->actor, 0, t->side);
        else
            dgx_ge_collisions_remove(t->bodies, t->first + i);
    }
    dgx_ge_collisions_hits(t->bodies, now_ms, judged, said, t);
    for (int i = 0; i < t->capacity; ++i)
        if (t->places[i].used && t->places[i].taker) take(t, i, now_ms);
}

void dgx_ge_things_play(dgx_ge_things_t *t, uint32_t now_ms, dgx_ge_anim_say_fn say, void *ctx)
{
    if (!t->places) return;
    t->say = say, t->say_ctx = ctx;
    look(t, now_ms);
    for (int i = 0; i < t->capacity; ++i) {
        dgx_ge_thing_t *p = &t->places[i];
        if (!p->used || p->gone) continue; /* gone: it vanished while nobody looked */
        ground(t, p);
        /* it may go over the edge and come to rest there within this play, or be let go of by a hand beyond it */
        const int32_t x = p->actor.x, y = p->actor.y;
        bool          went = p->held || moves(&p->actor);
        dgx_ge_actor_advance(&p->actor, now_ms, said, t);
        went |= p->actor.x != x || p->actor.y != y || moves(&p->actor);
        if (p->held || p->actor.holder) in_hand(t, p, now_ms);
        if (t->leaves && went && !p->actor.holder && !leave(t, p)) p->gone = true;
    }
    /* what is sent to those of the scene from here on is over its ground again */
    if (t->terrain && t->scene >= 0) t->terrain(t->scene, t->ctx);
    if (t->bodies) meet(t, now_ms);
    for (int i = 0; i < t->capacity; ++i) {
        dgx_ge_thing_t *p = &t->places[i];
        if (!p->used) continue;
        if (over(p)) {
            dgx_ge_world_remove(t->world, p->handle);
            give_up(t, i);
            continue;
        }
        if (p->actor.holder) continue;
        if (p->handle >= 0) keep(t, p);
        else if (!moves(&p->actor) && !p->actor.pending) settle(t, p);
        else continue;
        /* in a scene nobody looks at a record is enough, once it lies */
        p->falls &= moves(&p->actor) || p->actor.pending;
        if (p->scene != t->scene && !p->falls) give_up(t, i);
    }
    t->say = NULL, t->say_ctx = NULL;
}

/* ---- the ground gone ---- */

/* Does a thing at rest lie in a place with nothing solid under it? */
static bool hangs(const dgx_ge_things_t *t, int scene, const dgx_ge_actor_t *a, dgx_ge_rect_t place)
{
    const int x = dgx_ge_actor_x(a), y = dgx_ge_actor_y(a);
    if (a->holder || moves(a) || x < place.x || x >= place.x + place.w || y + 1 < place.y || y >= place.y + place.h) return false;
    const dgx_ge_terrain_t *g = t->terrain ? t->terrain(scene, t->ctx) : NULL;
    dgx_ge_contact_t        c;
    return !g || !g->touches || !(g->touches(a, a->x, a->y, &c, g->ctx) || g->touches(a, a->x, a->y + 256, &c, g->ctx));
}

/* One with no place among the things: its record is told, by an actor made of it for that. */
static void told_record(dgx_ge_things_t *t, int32_t handle, dgx_ge_object_t *o, dgx_ge_rect_t place, int event, uint32_t at_ms)
{
    dgx_ge_thing_t       p    = {.scene = o->scene, .handle = handle};
    const dgx_ge_anim_t *anim = dgx_ge_kind(t->kinds, o->kind);
    if (!anim) return;
    dgx_ge_object_actor(o, anim, &p.actor);
    ground(t, &p);
    dgx_ge_actor_rehearse_said(&p.actor, at_ms, vanished, NULL);
    if (!p.gone && hangs(t, o->scene, &p.actor, place)) {
        ground(t, &p);
        dgx_ge_actor_event(&p.actor, event, at_ms, vanished, NULL);
        if (!p.gone) keep(t, &p);
    }
    if (p.gone) dgx_ge_world_remove(t->world, handle);
}

void dgx_ge_things_ground_gone(dgx_ge_things_t *t, int scene, dgx_ge_rect_t place, int event, uint32_t at_ms, dgx_ge_anim_say_fn say, void *ctx)
{
    if (!t->places || event < 0) return;
    const heard_t was = hears(t, say, ctx);
    for (int32_t h = dgx_ge_world_next(t->world, scene, -1), next; h >= 0; h = next) {
        dgx_ge_object_t o;
        next = dgx_ge_world_next(t->world, scene, h);
        if (!dgx_ge_world_get(t->world, h, &o) || (t->thing && !t->thing(&o, t->ctx)) || !dgx_ge_kind(t->kinds, o.kind)) continue;
        int i = 0;
        while (i < t->capacity && !(t->places[i].used && t->places[i].handle == h)) ++i;
        const bool here = i < t->capacity;
        if (!here && (i = take_place(t)) < 0) {
            told_record(t, h, &o, place, event, at_ms);
            continue;
        }
        dgx_ge_thing_t *p = &t->places[i];
        if (!here && !make(t, i, h, &o, at_ms)) continue;
        if (!p->gone && p->scene == scene && hangs(t, scene, &p->actor, place)) {
            ground(t, p);
            dgx_ge_actor_event(&p->actor, event, at_ms, said, t);
            p->falls = moves(&p->actor) || p->actor.pending;
            keep(t, p);
        }
        if (p->gone) dgx_ge_world_remove(t->world, h);
        if (p->gone || (!here && !p->falls)) give_up(t, i);
    }
    if (t->terrain && t->scene >= 0) t->terrain(t->scene, t->ctx);
    hears(t, was.say, was.ctx);
}

bool dgx_ge_things_items(dgx_ge_things_t *t, const uint8_t *const *maps, int layer, uint8_t color, dgx_ge_scene_t *scene)
{
    bool all = true;
    for (int i = 0; i < t->capacity; ++i) {
        dgx_ge_thing_t *p = &t->places[i];
        if (!p->used || over(p) || p->actor.holder || p->scene != t->scene) continue;
        dgx_ge_item_t item = {.layer = (uint8_t)layer, .color = color};
        if (!dgx_ge_item_actor(&item, &p->actor, t->kinds->pack, maps, &p->image)) continue;
        if (!dgx_ge_scene_actor(scene, &item)) all = false;
        else if (p->actor.behind) dgx_ge_scene_actor_behind(scene, p->actor.behind);
    }
    return all;
}
