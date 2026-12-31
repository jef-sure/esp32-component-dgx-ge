#include <stdlib.h>
#include <string.h>

#include "esp_log.h"

#include "dgx_ge_glue.h"
#include "dgx_ge_roamers.h"

static const char *TAG = "dgx-ge";

#define HOPS 8 /* so many edges one may go over in one play: rooms that lead into each other for ever are the game's mistake */

bool dgx_ge_roamers_create(dgx_ge_roamers_t *r, const dgx_ge_rooms_t *rooms, dgx_ge_kinds_t *kinds, int capacity)
{
    memset(r, 0, sizeof(*r));
    if (!rooms || !kinds || capacity < 1) return false;
    r->rooms    = rooms;
    r->kinds    = kinds;
    r->capacity = capacity;
    return true;
}

/* Those gone given back. */
static void sweep(dgx_ge_roamers_t *r)
{
    for (dgx_ge_roamer_t **at = &r->first; *at;) {
        dgx_ge_roamer_t *m = *at;
        if (!m->gone) {
            at = &m->next;
            continue;
        }
        *at = m->next;
        free(m);
        --r->count;
    }
}

void dgx_ge_roamers_clear(dgx_ge_roamers_t *r)
{
    for (dgx_ge_roamer_t *m = r->first; m; m = m->next) m->gone = true;
    if (!r->steps) sweep(r); /* else one of them is making a step */
    r->told_full = false;
}

void dgx_ge_roamers_destroy(dgx_ge_roamers_t *r)
{
    dgx_ge_roamers_clear(r);
    r->capacity = 0;
}

/* The ground of the room one is in is what they all stand on, while it is its turn. */
static void over(dgx_ge_roamers_t *r, dgx_ge_actor_t *a)
{
    a->terrain = a->scene < 0 ? NULL : &r->ground.terrain;
    if (a->scene >= 0) dgx_ge_rooms_ground(r->rooms, &r->ground, a->scene, r->asking);
}

static dgx_ge_roamer_t *of(const dgx_ge_roamers_t *r, const dgx_ge_actor_t *a)
{
    dgx_ge_roamer_t *m = r->first;
    while (m && &m->actor != a) m = m->next;
    return m;
}

dgx_ge_actor_t *dgx_ge_roamers_add(dgx_ge_roamers_t *r, int kind, int script, int scene, int x, int y, uint32_t at_ms)
{
    const dgx_ge_anim_t *anim = r->kinds ? dgx_ge_kind(r->kinds, (uint16_t)kind) : NULL;
    if (!anim) return NULL;
    int               alive = 0;
    dgx_ge_roamer_t **end   = &r->first;
    for (; *end; end = &(*end)->next) alive += !(*end)->gone;
    dgx_ge_roamer_t *m = alive < r->capacity ? calloc(1, sizeof *m) : NULL;
    if (!m) {
        if (!r->told_full) ESP_LOGW(TAG, "roamers: no %s for one more (%d of %d live)", alive < r->capacity ? "memory" : "place", alive, r->capacity);
        r->told_full = true;
        return NULL;
    }
    dgx_ge_actor_start(&m->actor, anim, script, x, y, at_ms);
    m->actor.scene = (int16_t)scene;
    m->kind        = (uint16_t)kind;
    *end           = m;
    ++r->count;
    return &m->actor;
}

static void said(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx);

/* An event to one of them, perhaps in the say of another, whose ground is given back to it. */
static void told(dgx_ge_roamers_t *r, dgx_ge_actor_t *a, int event, uint32_t at_ms)
{
    const int was = r->ground.scene;
    over(r, a);
    dgx_ge_actor_event(a, event, at_ms, said, r);
    if (r->ground.rooms && r->ground.scene != was) dgx_ge_rooms_ground(r->rooms, &r->ground, was, r->asking);
}

/* One more, by what is being said. */
static void appears(dgx_ge_roamers_t *r, uint8_t event, uint32_t at_ms)
{
    dgx_ge_actor_t *a = dgx_ge_roamers_add(r, dgx_ge_anim_said(2), 0, dgx_ge_anim_said(4), dgx_ge_anim_said(0), dgx_ge_anim_said(1), at_ms);
    if (!a) return;
    a->flip = a->entered_flip = dgx_ge_anim_said(3) != 0;
    dgx_ge_anim_said_params(a);
    told(r, a, event, at_ms);
}

static void said(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    dgx_ge_roamers_t *r   = ctx;
    dgx_ge_roamer_t  *its = of(r, a);
    if (its && what == DGX_GE_ANIM_APPEAR) {
        appears(r, value, at_ms);
    } else if (its && what == DGX_GE_ANIM_VANISH) {
        its->gone = true;
    } else if (its && what == DGX_GE_ANIM_ENTER) {
        a->scene = (int16_t)dgx_ge_anim_said(0);
        dgx_ge_actor_shift(a, -dgx_ge_anim_said(1), -dgx_ge_anim_said(2));
        over(r, a);
    } else if (r->say) {
        r->say(a, what, value, at_ms, r->say_ctx);
    }
}

typedef struct {
    dgx_ge_anim_say_fn say;
    void              *ctx;
} heard_t;

/* They make steps, and this is who hears what they say; the one before, for ended(): this may be inside a play. */
static heard_t begun(dgx_ge_roamers_t *r, dgx_ge_anim_say_fn say, void *ctx)
{
    const heard_t was = {r->say, r->say_ctx};
    r->say = say, r->say_ctx = ctx;
    ++r->steps;
    return was;
}

static void ended(dgx_ge_roamers_t *r, heard_t was)
{
    r->say = was.say, r->say_ctx = was.ctx;
    --r->steps;
}

void dgx_ge_roamers_event(dgx_ge_roamers_t *r, dgx_ge_actor_t *a, int event, uint32_t at_ms, dgx_ge_anim_say_fn say, void *ctx)
{
    if (!of(r, a)) return;
    const heard_t was = begun(r, say, ctx);
    told(r, a, event, at_ms);
    ended(r, was);
}

bool dgx_ge_roamers_said(dgx_ge_roamers_t *r, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, dgx_ge_anim_say_fn say, void *ctx)
{
    if (what != DGX_GE_ANIM_APPEAR) return false;
    const heard_t was = begun(r, say, ctx);
    appears(r, value, at_ms);
    ended(r, was);
    return true;
}

/* One that has moved past an edge of its room is in the next one; false: the map has none there. */
static bool leaves(dgx_ge_roamers_t *r, dgx_ge_actor_t *a)
{
    for (int n = 0; n < HOPS; ++n) {
        int scene = a->scene, dx = 0, dy = 0;
        if (!dgx_ge_rooms_leaves(&scene, dgx_ge_actor_x(a), dgx_ge_actor_y(a), &dx, &dy, (void *)r->rooms)) return false;
        if (scene == a->scene && !dx && !dy) return true;
        dgx_ge_actor_shift(a, -dx, -dy);
        a->scene = (int16_t)scene;
    }
    return true;
}

void dgx_ge_roamers_play(dgx_ge_roamers_t *r, uint32_t now_ms, dgx_ge_anim_say_fn say, void *ctx)
{
    if (!r->first || r->steps) return; /* in the say of one of them: its step is not over */
    const heard_t was = begun(r, say, ctx);
    /* one that appears goes to the end: its turn comes too */
    for (dgx_ge_roamer_t *m = r->first; m; m = m->next) {
        if (m->gone) continue;
        over(r, &m->actor);
        dgx_ge_actor_advance(&m->actor, now_ms, said, r);
        if (r->over_edges && !m->gone && m->actor.scene >= 0 && !leaves(r, &m->actor)) m->gone = true;
    }
    ended(r, was);
    sweep(r);
}

/* ---- drawn ---- */

bool dgx_ge_roamers_items(dgx_ge_roamers_t *r, const uint8_t *const *maps, int layer, uint8_t color, dgx_ge_scene_t *scene)
{
    const dgx_ge_rooms_t *rooms = r->rooms;
    if (!r->first || rooms->scene < 0 || !rooms->grid.tileset) return true;
    const int           cell_h = rooms->grid.tileset->cell_h, w = rooms->cols * rooms->grid.tileset->cell_w, h = rooms->rows * cell_h;
    const int           strip  = rooms->has_strip ? cell_h : 0;
    const dgx_ge_rect_t shown  = dgx_ge_rect(rooms->grid.x, rooms->grid.y - strip, w, h + strip);
    bool                all    = true;
    for (dgx_ge_roamer_t *m = r->first; m; m = m->next) {
        const int number = m->gone ? -1 : dgx_ge_rooms_number(rooms, m->actor.scene);
        if (number < 0) continue;
        dgx_ge_item_t item = {.layer = (uint8_t)layer, .color = color};
        if (!dgx_ge_item_actor(&item, &m->actor, r->kinds->pack, maps, &m->image)) continue;
        /* its room may lie on more than one side of the one shown */
        const int x = item.x, y = item.y;
        for (int dr = -1; dr <= 1; ++dr)
            for (int dc = -1; dc <= 1; ++dc) {
                if (rooms->around[dr + 1][dc + 1] != number - rooms->first) continue;
                const dgx_ge_rect_t seen =
                    dgx_ge_rect_intersect(dgx_ge_image_box(&m->image, x + dc * w, y + dr * h, dgx_ge_actor_orient(&m->actor)), shown);
                if (seen.w <= 0 || seen.h <= 0) continue;
                item.x = (int16_t)(x + dc * w), item.y = (int16_t)(y + dr * h);
                if (!dgx_ge_scene_actor(scene, &item)) all = false;
                else if (m->actor.behind) dgx_ge_scene_actor_behind(scene, m->actor.behind);
            }
    }
    return all;
}
