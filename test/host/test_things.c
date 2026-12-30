/*
 * The things of a scene (dgx_ge_things.h), with build/test.pack. Two rooms side by side, 200 points wide, a floor at 200,
 * walls at both ends: records are shown and go back, one the game adds, changes or removes is seen; a bottle taken into
 * the hand, thrown, dropped by a wall, broken on the floor, a record again; thrown into the room beside, seen or not;
 * pebbles into the pockets, as many as go in, the rest as they lay; nothing taken with no room for it; one at a time;
 * a chest searched; one drawn out of the pockets and thrown; one that vanishes; more things than places; a world saved.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "pack_scripts.h"
#include "dgx_ge_things.h"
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

enum { LEFT = 1, RIGHT = 2, W = 200, FLOOR = 200 };

/* ---- the rooms ---- */

static int ground_of; /* the scene the ground is of now, as a game with one grid has it */

static bool room_touches(const dgx_ge_actor_t *a, int32_t x, int32_t y, dgx_ge_contact_t *c, void *ctx)
{
    (void)a, (void)ctx;
    const int px = x >> 8, py = y >> 8;
    if (ground_of == LEFT ? px >= 0 : px < W) {
        if (py < FLOOR) return false;
        c->x = x, c->y = y, c->nx = 0, c->ny = -1, c->surface = 1;
        return true;
    }
    c->x = x, c->y = y, c->nx = px < 0 ? 1 : -1, c->ny = 0, c->surface = 2;
    return true;
}

static const dgx_ge_terrain_t room = {.touches = room_touches};

static const dgx_ge_terrain_t *room_of(int scene, void *ctx)
{
    (void)ctx;
    ground_of = scene;
    return &room;
}

static bool beside(int *scene, int x, int y, int *dx, int *dy, void *ctx)
{
    (void)y, (void)dy, (void)ctx;
    if (*scene == LEFT && x >= W) *scene = RIGHT, *dx = -W;
    else if (*scene == RIGHT && x < 0) *scene = LEFT, *dx = W;
    return y < 1000;
}

/* ---- the game ---- */

static dgx_ge_things_t things;
static int             taken_times, taken_how, taken_count;
static int32_t         taken_handle;
static int             released_event = TEST_EVENT_THROWN;
static dgx_ge_actor_t *thrown;
static int             unheard; /* what the things are to do themselves, and the game was told */

static void was_taken(dgx_ge_things_t *t, const dgx_ge_actor_t *thing, int32_t handle, dgx_ge_actor_t *taker, const dgx_ge_taken_t *taken, uint32_t now_ms, void *ctx)
{
    (void)t, (void)taker, (void)now_ms, (void)ctx;
    CHECK(thing && thing->anim);
    ++taken_times, taken_how = taken->rule.how, taken_count = taken->count, taken_handle = handle;
}

static void hero_says(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    (void)value;
    if (dgx_ge_things_said_held(&things, a, what, value, at_ms, hero_says, ctx)) return;
    unheard += what == DGX_GE_ANIM_HELD || what == DGX_GE_ANIM_VANISH || what == DGX_GE_ANIM_TELL;
    if (what == DGX_GE_ANIM_RELEASE) thrown = dgx_ge_things_release(&things, a, LEFT, released_event, at_ms, hero_says, ctx);
}

static bool no_flasks(const dgx_ge_object_t *o, void *ctx)
{
    (void)ctx;
    return o->kind != TEST_BLOB_FLASK;
}

static dgx_ge_hit_verdict_t nobody(int by, dgx_ge_actor_t *a, int on, dgx_ge_actor_t *b, dgx_ge_hit_t *hit, void *ctx)
{
    (void)by, (void)a, (void)on, (void)b, (void)hit, (void)ctx;
    return DGX_GE_HIT_PASS;
}

/* the thing of a record; NULL: it is not shown */
static dgx_ge_thing_t *thing_of(int32_t handle)
{
    for (int i = 0; i < things.capacity; ++i)
        if (things.places[i].used && things.places[i].handle == handle) return &things.places[i];
    return NULL;
}

static int used(void)
{
    int n = 0;
    for (int i = 0; i < things.capacity; ++i) n += things.places[i].used;
    return n;
}

static int records(const dgx_ge_world_t *w, int scene)
{
    int n = 0;
    for (int32_t h = dgx_ge_world_next(w, scene, -1); h >= 0; h = dgx_ge_world_next(w, scene, h)) ++n;
    return n;
}

/* the hero anew, with the pockets he has */
static void hero_at(dgx_ge_actor_t *hero, const dgx_ge_anim_t *kind, int script, int x, int y, uint32_t ms)
{
    dgx_ge_pockets_t *pockets = hero->pockets;
    dgx_ge_actor_start(hero, kind, script, x, y, ms);
    hero->pockets = pockets;
}

static int32_t lay(dgx_ge_world_t *w, int scene, int kind, int script, int x, int count, uint32_t ms)
{
    return dgx_ge_world_add(w, &(dgx_ge_object_t){.scene = (uint16_t)scene, .kind = (uint16_t)kind, .script = (uint8_t)script, .count = (uint8_t)count,
                                                  .x = x * 256, .y = FLOOR * 256, .since_ms = ms});
}

int main(int argc, char **argv)
{
    size_t        size = 0;
    uint8_t      *data = read_file(argc > 1 ? argv[1] : "build/test.pack", &size);
    dgx_ge_pack_t pack;
    CHECK(data && dgx_ge_pack_open(&pack, data, size));
    open_pack_scripts(&pack, TEST_BLOB_SCRIPTS, TEST_BLOB_VARIABLES);
    dgx_ge_kinds_t kinds;
    CHECK(dgx_ge_kinds_init(&kinds, &pack, 16));
    kinds.scripts = &pack_scripts;
    dgx_ge_world_t      *w      = dgx_ge_world_create(16);
    dgx_ge_collisions_t *bodies = dgx_ge_collisions_create(8, 4);
    dgx_ge_meets_t       meets;
    CHECK(w && bodies && dgx_ge_pack_meets(&pack, &meets));
    dgx_ge_collisions_meets(bodies, &meets);
    CHECK(!dgx_ge_things_create(&things, w, &kinds, 0));
    CHECK(dgx_ge_things_create(&things, w, &kinds, 4));
    dgx_ge_things_play(&things, 0, NULL, NULL); /* no scene yet */

    /* ---- shown and back ---- */
    const int32_t bottle = lay(w, LEFT, TEST_BLOB_BOTTLE, TEST_BOTTLE_SCRIPT_LYING, 50, 0, 0), far = lay(w, RIGHT, TEST_BLOB_BOTTLE, TEST_BOTTLE_SCRIPT_BROKEN, 20, 1, 1000);
    const int32_t flask  = lay(w, LEFT, TEST_BLOB_FLASK, TEST_FLASK_SCRIPT_LYING, 80, 1, 0);
    things.thing = no_flasks;
    dgx_ge_things_show(&things, LEFT, 1000);
    CHECK(used() == 1 && thing_of(bottle) && thing_of(bottle)->actor.image == TEST_IMG_ONE && !thing_of(far) && !thing_of(flask));
    things.thing = NULL;
    dgx_ge_things_play(&things, 1000, NULL, NULL);
    CHECK(used() == 2 && thing_of(flask));
    dgx_ge_things_show(&things, RIGHT, 1050); /* broken at 1000, its second picture after 100 ms */
    CHECK(used() == 1 && thing_of(far)->actor.image == TEST_IMG_EIGHT);
    dgx_ge_things_play(&things, 1100, NULL, NULL);
    CHECK(thing_of(far)->actor.image == TEST_IMG_FOUR);
    dgx_ge_object_t o;
    CHECK(dgx_ge_world_get(w, far, &o) && o.since_ms == 1000 && o.script == TEST_BOTTLE_SCRIPT_BROKEN && o.x == 20 * 256);
    dgx_ge_world_remove(w, flask);

    /* what the game changes in the world is seen at the next play; what an event did stays in the record */
    dgx_ge_things_show(&things, LEFT, 1100);
    CHECK(used() == 1 && dgx_ge_world_get(w, bottle, &o) && o.keep); /* world keep of its script, though the record was without */
    o.x = 60 * 256;
    dgx_ge_world_put(w, bottle, &o);
    const int32_t more = lay(w, LEFT, TEST_BLOB_PEBBLE, TEST_PEBBLE_SCRIPT_LYING, 150, 1, 1100);
    dgx_ge_things_play(&things, 1200, NULL, NULL);
    CHECK(used() == 2 && dgx_ge_actor_x(&thing_of(bottle)->actor) == 60 && thing_of(more));
    dgx_ge_world_remove(w, more);
    dgx_ge_things_play(&things, 1300, NULL, NULL);
    CHECK(used() == 1 && !thing_of(more));
    dgx_ge_actor_event(&thing_of(bottle)->actor, TEST_EVENT_PICKED, 1400, NULL, NULL);
    dgx_ge_things_show(&things, RIGHT, 1400);
    CHECK(dgx_ge_world_get(w, bottle, &o) && o.script == TEST_BOTTLE_SCRIPT_HELD && o.since_ms == 1400);
    o.script = TEST_BOTTLE_SCRIPT_LYING;
    dgx_ge_world_put(w, bottle, &o);

    /* ---- into the hand, thrown, broken ---- */
    const dgx_ge_anim_t *reacher = dgx_ge_kind(&kinds, TEST_BLOB_REACHER);
    dgx_ge_actor_t       hero    = {0};
    hero_at(&hero, reacher, TEST_REACHER_SCRIPT_IDLE, 58, FLOOR, 1400);
    hero.pockets    = dgx_ge_pockets_create(&kinds, reacher->pockets, 1);
    things.bodies   = bodies;
    things.first    = 1;
    things.side     = 1; /* of his side: the pack lets masks 1 meet there */
    things.terrain  = room_of;
    things.leaves   = beside;
    things.taken    = was_taken;
    uint32_t t = 1500;
#define PLAY(ms)                                                                          \
    do {                                                                                  \
        t = (ms);                                                                         \
        dgx_ge_actor_advance(&hero, t, hero_says, NULL);                                  \
        dgx_ge_collisions_set_actor(bodies, 0, &pack, &hero, 1, 1);                       \
        dgx_ge_things_play(&things, t, hero_says, NULL);                                  \
    } while (0)
    dgx_ge_things_show(&things, LEFT, 1500);
    PLAY(1500);
    CHECK(!thing_of(bottle)->actor.holder && !taken_times); /* he does not reach yet */
    /* the game judges: this hit is none */
    things.judge = nobody;
    dgx_ge_actor_event(&hero, TEST_EVENT_REACH, 1600, hero_says, NULL);
    PLAY(1600);
    CHECK(!taken_times && thing_of(bottle) && thing_of(bottle)->actor.script == TEST_BOTTLE_SCRIPT_LYING);
    things.judge = NULL;
    dgx_ge_collisions_remove(bodies, 0); /* given anew, it is looked at anew */
    PLAY(1700);
    CHECK(taken_times == 1 && taken_how == DGX_GE_TAKE_HAND && taken_handle == -1);
    dgx_ge_actor_t *held = dgx_ge_actor_held(&hero, TEST_POINT_HAND);
    CHECK(held && held->script == TEST_BOTTLE_SCRIPT_HELD && hero.params[TEST_REACHER_PARAM_GLAD] == 1);
    CHECK(records(w, LEFT) == 0 && used() == 1); /* out of the world, in his hand */
    PLAY(1800);
    /* his hand is at 3, -2 of the picture, the bottle's own point at -1, 0 */
    CHECK(dgx_ge_actor_x(held) == 58 + 4 && dgx_ge_actor_y(held) == FLOOR - 2);
    dgx_ge_things_show(&things, RIGHT, 1850);
    CHECK(dgx_ge_actor_held(&hero, TEST_POINT_HAND) == held); /* another scene shown: it stays in the hand */
    dgx_ge_things_show(&things, LEFT, 1850);
    dgx_ge_actor_event(&hero, TEST_EVENT_THROW, 1900, hero_says, NULL);
    CHECK(thrown == held && !held->holder && held->script == TEST_BOTTLE_SCRIPT_FLYING && held->vx == 60 * 256);
    PLAY(2000);
    CHECK(records(w, LEFT) == 0 && dgx_ge_actor_x(held) == 62 + 6); /* in flight it is no record */
    PLAY(4000);
    /* up 40 a second, down 400 a second in a second, from 2 points over the floor: about 240 ms, 14 points on */
    CHECK(records(w, LEFT) == 1 && used() == 1);
    int32_t broken = dgx_ge_world_next(w, LEFT, -1);
    CHECK(dgx_ge_world_get(w, broken, &o) && o.script == TEST_BOTTLE_SCRIPT_BROKEN && o.x / 256 >= 75 && o.x / 256 <= 78 && o.y / 256 == FLOOR);
    CHECK(o.since_ms > 2130 && o.since_ms < 2150 && thing_of(broken)->actor.image == TEST_IMG_FOUR);
    /* made again from its record it is the same */
    dgx_ge_things_show(&things, LEFT, 4000);
    CHECK(thing_of(broken)->actor.image == TEST_IMG_FOUR && dgx_ge_actor_x(&thing_of(broken)->actor) == o.x / 256);
    dgx_ge_world_remove(w, broken);

    /* against the wall behind him, facing it: down along it */
    int32_t b = lay(w, LEFT, TEST_BLOB_BOTTLE, TEST_BOTTLE_SCRIPT_LYING, 13, 1, 4000);
    hero_at(&hero, reacher, TEST_REACHER_SCRIPT_REACHING, 11, FLOOR, 4100);
    PLAY(4100);
    held = dgx_ge_actor_held(&hero, TEST_POINT_HAND);
    CHECK(held);
    hero.flip = true;
    hero.x    = 10 * 256;
    hero.y    = (FLOOR - 90) * 256; /* high enough for the wall to be first */
    dgx_ge_actor_event(&hero, TEST_EVENT_THROW, 4200, hero_says, NULL);
    CHECK(held->vx == -60 * 256 && held->flip && dgx_ge_actor_x(held) == 10 - 4);
    PLAY(4400);
    CHECK(held->script == TEST_BOTTLE_SCRIPT_DROPS && dgx_ge_actor_x(held) == 0 && held->vx == 0);
    PLAY(7000);
    b = dgx_ge_world_next(w, LEFT, -1);
    CHECK(records(w, LEFT) == 1 && dgx_ge_world_get(w, b, &o) && o.x / 256 == 0 && o.script == TEST_BOTTLE_SCRIPT_BROKEN && o.flip);
    dgx_ge_world_remove(w, b);

    /* ---- into the room beside ---- */
    for (int seen = 0; seen < 2; ++seen) {
        /* thrown at 190 to the right; once the left room is shown to the end, once he goes after it */
        dgx_ge_world_remove(w, dgx_ge_world_next(w, RIGHT, -1));
        CHECK(records(w, RIGHT) == 0);
        const uint32_t from = 8000 + 4000 * seen;
        lay(w, LEFT, TEST_BLOB_BOTTLE, TEST_BOTTLE_SCRIPT_LYING, 192, 1, from);
        dgx_ge_things_show(&things, LEFT, from);
        hero_at(&hero, reacher, TEST_REACHER_SCRIPT_REACHING, 190, FLOOR, from);
        PLAY(from);
        held = dgx_ge_actor_held(&hero, TEST_POINT_HAND);
        CHECK(held);
        dgx_ge_actor_event(&hero, TEST_EVENT_THROW, from + 100, hero_says, NULL);
        PLAY(from + 250); /* 9 points on from 194 */
        CHECK(((dgx_ge_thing_t *)(void *)held)->scene == RIGHT && dgx_ge_actor_x(held) == 3 && held->script == TEST_BOTTLE_SCRIPT_FLYING);
        if (seen) dgx_ge_things_show(&things, RIGHT, from + 250);
        PLAY(from + 2000);
        CHECK(records(w, LEFT) == 0 && records(w, RIGHT) == 1 && used() == seen);
        b = dgx_ge_world_next(w, RIGHT, -1);
        CHECK(dgx_ge_world_get(w, b, &o) && o.x / 256 >= 7 && o.x / 256 <= 10 && o.y / 256 == FLOOR);
        /* the ground asked for last is that of the scene shown */
        CHECK(ground_of == (seen ? RIGHT : LEFT));
    }
    dgx_ge_world_clear(w);
    /* over the edge and at rest there within one play: thrown and broken; let go by a hand beyond it; rolled there unseen */
    for (int way = 0; way < 3; ++way) {
        const uint32_t from = 16000 + 1000 * way;
        lay(w, LEFT, TEST_BLOB_BOTTLE, way == 2 ? TEST_BOTTLE_SCRIPT_ROLLS : TEST_BOTTLE_SCRIPT_LYING, way == 2 ? 150 : 192, 1, way == 2 ? 0 : from);
        dgx_ge_things_show(&things, LEFT, from);
        hero_at(&hero, reacher, way == 2 ? TEST_REACHER_SCRIPT_IDLE : TEST_REACHER_SCRIPT_REACHING, 190, FLOOR, from);
        dgx_ge_collisions_remove(bodies, 0);
        PLAY(from);
        if (way < 2) {
            held = dgx_ge_actor_held(&hero, TEST_POINT_HAND);
            CHECK(held);
            if (way == 0) dgx_ge_actor_event(&hero, TEST_EVENT_THROW, from + 10, hero_says, NULL);
            if (way == 1) {
                hero.x = 198 * 256;
                PLAY(from + 10);
                dgx_ge_actor_drop(held);
            }
            PLAY(from + 900);
        }
        CHECK(records(w, LEFT) == 0 && records(w, RIGHT) == 1 && used() == 0);
        dgx_ge_things_show(&things, RIGHT, from + 900);
        const int x = used() ? dgx_ge_actor_x(&things.places[0].actor) : -1;
        CHECK(way == 0 ? x >= 7 && x <= 10 : x == (way == 1 ? 2 : 50));
        dgx_ge_world_clear(w);
    }
    /* one that lay and was set going: into the room beside, its record with it */
    b = lay(w, LEFT, TEST_BLOB_BOTTLE, TEST_BOTTLE_SCRIPT_LYING, 100, 1, 20000);
    dgx_ge_things_show(&things, LEFT, 20000);
    dgx_ge_actor_event(&thing_of(b)->actor, TEST_EVENT_KNOCKED, 20000, NULL, NULL);
    dgx_ge_things_play(&things, 20900, NULL, NULL);
    CHECK(thing_of(b) && dgx_ge_actor_x(&thing_of(b)->actor) == 190);
    dgx_ge_things_play(&things, 21200, NULL, NULL);
    CHECK(used() == 0 && dgx_ge_world_get(w, b, &o) && o.scene == RIGHT && o.x == -100 * 256 && o.since_ms == 20000);
    dgx_ge_things_show(&things, RIGHT, 21300);
    CHECK(dgx_ge_actor_x(&thing_of(b)->actor) == 30);
    dgx_ge_world_clear(w);

    /* ---- into the pockets: one place, of two pebbles ---- */
    hero_at(&hero, reacher, TEST_REACHER_SCRIPT_REACHING, 48, FLOOR, 22000);
    taken_times    = 0;
    int32_t stones = lay(w, LEFT, TEST_BLOB_PEBBLE, TEST_PEBBLE_SCRIPT_LYING, 50, 5, 22000);
    dgx_ge_things_show(&things, LEFT, 22000);
    PLAY(22000);
    CHECK(taken_times == 1 && taken_how == DGX_GE_TAKE_POCKETS && taken_count == 2 && taken_handle == stones);
    CHECK(dgx_ge_pockets_count(hero.pockets, TEST_BLOB_PEBBLE) == 2 && hero.params[TEST_REACHER_PARAM_GLAD] == 1);
    CHECK(dgx_ge_world_get(w, stones, &o) && o.count == 3 && thing_of(stones)->actor.amount == 3 && o.script == TEST_PEBBLE_SCRIPT_LYING);
    /* the pockets full: not touched, he is not told; with room for one it is one */
    dgx_ge_actor_event(&hero, TEST_EVENT_REACH, 22100, hero_says, NULL);
    PLAY(22100);
    CHECK(taken_times == 1 && hero.params[TEST_REACHER_PARAM_GLAD] == 1 && hero.script == TEST_REACHER_SCRIPT_REACHING);
    dgx_ge_pockets_take(hero.pockets, 0, 1, NULL);
    dgx_ge_collisions_remove(bodies, 0);
    PLAY(22200);
    CHECK(taken_times == 2 && taken_count == 1 && dgx_ge_world_get(w, stones, &o) && o.count == 2);
    /* the last ones: the record is gone */
    dgx_ge_pockets_clear(hero.pockets);
    dgx_ge_actor_event(&hero, TEST_EVENT_REACH, 22300, hero_says, NULL);
    PLAY(22300);
    CHECK(taken_times == 3 && taken_count == 2 && taken_handle == -1 && !dgx_ge_world_get(w, stones, &o) && used() == 0);
    /* laid out again, onto the floor: seen at the next play */
    stones = dgx_ge_pockets_lay(hero.pockets, 0, 2, w, LEFT, 120, FLOOR, 0, -1, 22400, NULL);
    PLAY(22400);
    CHECK(stones >= 0 && thing_of(stones) && thing_of(stones)->actor.amount == 2);
    dgx_ge_world_clear(w);

    /* ---- one at a time; a full hand; a chest ---- */
    taken_times = 0;
    lay(w, LEFT, TEST_BLOB_BOTTLE, TEST_BOTTLE_SCRIPT_LYING, 50, 1, 23000);
    const int32_t second = lay(w, LEFT, TEST_BLOB_BOTTLE, TEST_BOTTLE_SCRIPT_LYING, 50, 1, 23000);
    dgx_ge_actor_event(&hero, TEST_EVENT_REACH, 23000, hero_says, NULL);
    PLAY(23000);
    CHECK(taken_times == 1 && dgx_ge_actor_held(&hero, TEST_POINT_HAND) && used() == 2);
    CHECK(thing_of(second) && thing_of(second)->actor.script == TEST_BOTTLE_SCRIPT_LYING);
    dgx_ge_actor_event(&hero, TEST_EVENT_REACH, 23100, hero_says, NULL);
    PLAY(23100);
    CHECK(taken_times == 1 && thing_of(second)->actor.script == TEST_BOTTLE_SCRIPT_LYING);
    dgx_ge_world_clear(w);
    dgx_ge_things_clear(&things); /* the game begins anew: his hand is empty */
    CHECK(used() == 0 && !dgx_ge_actor_held(&hero, TEST_POINT_HAND));
    const int32_t chest = lay(w, LEFT, TEST_BLOB_CHESTNUT, TEST_CHESTNUT_SCRIPT_CLOSED, 50, 1, 23200);
    dgx_ge_things_show(&things, LEFT, 23200);
    dgx_ge_collisions_remove(bodies, 0);
    PLAY(23200);
    CHECK(taken_times == 2 && taken_how == DGX_GE_TAKE_SEARCH && taken_handle == chest && thing_of(chest)->actor.script == TEST_CHESTNUT_SCRIPT_OPEN);
    dgx_ge_world_clear(w);

    /* ---- out of the hand otherwise than thrown: put away, dropped, its holder begun anew; one of a heap ---- */
    for (int way = 0; way < 3; ++way) {
        dgx_ge_pockets_clear(hero.pockets);
        hero_at(&hero, reacher, TEST_REACHER_SCRIPT_REACHING, 48, FLOOR, 23300 + 100 * way);
        const int32_t heap = lay(w, LEFT, TEST_BLOB_BOTTLE, TEST_BOTTLE_SCRIPT_LYING, 50, 3, 23300 + 100 * way);
        dgx_ge_collisions_remove(bodies, 0);
        PLAY(23300 + 100 * way);
        held = dgx_ge_actor_held(&hero, TEST_POINT_HAND);
        CHECK(held && held->amount == 1 && taken_count == 1 && taken_handle == heap);
        CHECK(dgx_ge_world_get(w, heap, &o) && o.count == 2 && o.script == TEST_BOTTLE_SCRIPT_LYING && o.x == 50 * 256);
        hero.x = 100 * 256;
        PLAY(23310 + 100 * way);
        CHECK(used() == 2 && thing_of(heap) && thing_of(heap)->actor.amount == 2 && dgx_ge_actor_x(held) == 104);
        dgx_ge_world_remove(w, heap);
        if (way == 0) CHECK(dgx_ge_pockets_stow(&hero, TEST_POINT_HAND));
        if (way == 1) dgx_ge_actor_drop(held);
        if (way == 2) hero_at(&hero, reacher, TEST_REACHER_SCRIPT_IDLE, 150, FLOOR, 23320 + 100 * way);
        PLAY(23320 + 100 * way);
        CHECK(dgx_ge_pockets_count(hero.pockets, TEST_BLOB_BOTTLE) == (way == 0));
        CHECK(records(w, LEFT) == (way != 0) && used() == (way != 0));
        if (way) {
            CHECK(dgx_ge_world_get(w, dgx_ge_world_next(w, LEFT, -1), &o) && o.x == 104 * 256 && o.count == 1 && o.since_ms == t);
            CHECK(!held->holder);
        }
        dgx_ge_world_clear(w);
        PLAY(23330 + 100 * way);
    }

    /* ---- in the hand and told by its holder: it answers him in the middle of his step, and vanishes in his hand ---- */
    for (int way = 0; way < 2; ++way) {
        const uint32_t at = 23600 + 200 * (uint32_t)way;
        hero_at(&hero, reacher, TEST_REACHER_SCRIPT_REACHING, 48, FLOOR, at);
        hero.params[TEST_REACHER_PARAM_GLAD] = 0;
        lay(w, LEFT, TEST_BLOB_BOTTLE, TEST_BOTTLE_SCRIPT_LYING, 50, 1, at);
        dgx_ge_collisions_remove(bodies, 0);
        PLAY(at);
        held = dgx_ge_actor_held(&hero, TEST_POINT_HAND);
        CHECK(held && hero.script == TEST_REACHER_SCRIPT_IDLE && hero.params[TEST_REACHER_PARAM_GLAD] == 1);
        dgx_ge_actor_event(&hero, way ? TEST_EVENT_CRUSH : TEST_EVENT_SIP, at + 5, hero_says, NULL);
        if (way == 0) {
            CHECK(held->script == TEST_BOTTLE_SCRIPT_EMPTY && held->entered_ms == at + 5 && held->params[TEST_BOTTLE_PARAM_FILL] == -1);
            CHECK(hero.script == TEST_REACHER_SCRIPT_IDLE && hero.params[TEST_REACHER_PARAM_GLAD] == 2);
            dgx_ge_things_play(&things, at + 60, hero_says, NULL);
            CHECK(dgx_ge_actor_held(&hero, TEST_POINT_HAND) == held);
            dgx_ge_things_play(&things, at + 99, hero_says, NULL);
            CHECK(dgx_ge_actor_held(&hero, TEST_POINT_HAND) == held);
        }
        dgx_ge_things_play(&things, at + 110, hero_says, NULL);
        CHECK(!dgx_ge_actor_held(&hero, TEST_POINT_HAND) && used() == 0 && records(w, LEFT) == 0 && !unheard);
        /* an empty hand: nothing */
        hero_at(&hero, reacher, TEST_REACHER_SCRIPT_IDLE, 48, FLOOR, at + 110);
        CHECK(dgx_ge_actor_event(&hero, TEST_EVENT_SIP, at + 110, hero_says, NULL) && hero.script == TEST_REACHER_SCRIPT_SIPS && !unheard);
    }

    /* ---- drawn out of the pockets and thrown: the hand is free for the next ---- */
    dgx_ge_pockets_clear(hero.pockets);
    hero_at(&hero, reacher, TEST_REACHER_SCRIPT_IDLE, 100, FLOOR - 50, 24000);
    dgx_ge_pockets_put(hero.pockets, &(dgx_ge_pocket_t){.kind = TEST_BLOB_PEBBLE, .script = TEST_PEBBLE_SCRIPT_FLYING}, 2);
    dgx_ge_things_play(&things, 24000, NULL, NULL); /* the chest is seen to be gone */
    released_event = -1;
    dgx_ge_actor_advance(&hero, 24000, hero_says, NULL);
    for (int n = 0; n < 2; ++n) {
        CHECK(dgx_ge_pockets_draw(&hero, TEST_POINT_HAND, TEST_BLOB_PEBBLE, 24000));
        thrown = NULL;
        dgx_ge_actor_event(&hero, TEST_EVENT_THROW, 24000, hero_says, NULL);
        CHECK(thrown && thrown == &things.places[n].actor && thrown->vx == 60 * 256 && dgx_ge_actor_y(thrown) == FLOOR - 52);
        hero_at(&hero, reacher, TEST_REACHER_SCRIPT_IDLE, 100, FLOOR - 50, 24000);
        dgx_ge_actor_advance(&hero, 24000, hero_says, NULL);
    }
    CHECK(used() == 2 && dgx_ge_pockets_count(hero.pockets, TEST_BLOB_PEBBLE) == 0);
    things.places[0].actor.ay = things.places[1].actor.ay = 400 * 256;
    dgx_ge_things_play(&things, 26000, NULL, NULL);
    CHECK(records(w, LEFT) == 2 && used() == 2);
    dgx_ge_world_clear(w);

    /* ---- a thing that vanishes, seen or not; more than there are places ---- */
    const int32_t dust = lay(w, LEFT, TEST_BLOB_CHESTNUT, TEST_CHESTNUT_SCRIPT_DUST, 30, 1, 27000), old = lay(w, RIGHT, TEST_BLOB_CHESTNUT, TEST_CHESTNUT_SCRIPT_DUST, 30, 1, 27000);
    dgx_ge_things_play(&things, 27100, NULL, NULL);
    CHECK(thing_of(dust) && used() == 1);
    dgx_ge_things_play(&things, 27300, NULL, NULL);
    CHECK(used() == 0 && !dgx_ge_world_get(w, dust, &o));
    dgx_ge_things_show(&things, RIGHT, 28000);
    CHECK(used() == 1 && things.places[0].gone); /* not drawn, before a play too: below */
    dgx_ge_things_play(&things, 28000, NULL, NULL);
    CHECK(used() == 0 && !dgx_ge_world_get(w, old, &o));
    int32_t many[6];
    for (int i = 0; i < 6; ++i) many[i] = lay(w, RIGHT, TEST_BLOB_BOTTLE, TEST_BOTTLE_SCRIPT_LYING, 20 + 30 * i, 1, 28000);
    dgx_ge_things_play(&things, 28100, NULL, NULL);
    CHECK(used() == 4 && thing_of(many[0]) && thing_of(many[3]) && !thing_of(many[4]));
    dgx_ge_world_remove(w, many[1]);
    dgx_ge_things_play(&things, 28200, NULL, NULL);
    CHECK(used() == 4 && thing_of(many[4]) && !thing_of(many[5]) && records(w, RIGHT) == 5);

    /* ---- in the scene: what nobody holds, on its layer ---- */
    dgx_screen_t   *display = dgx_vscreen_init(200, 210, 16, DgxScreenRGB);
    dgx_ge_frame_t *frame   = dgx_ge_frame_create(display, 0, 0, 200, 210);
    dgx_ge_scene_t *scene   = dgx_ge_scene_create(frame, 2, 0, 8);
    dgx_ge_scene_actors_begin(scene);
    CHECK(dgx_ge_things_items(&things, NULL, 1, 7, scene) && scene->actor_count == 4);
    CHECK(scene->actors[0].layer == 1 && scene->actors[0].x == 20 && scene->actors[0].y == FLOOR && scene->actors[0].color == 7);
    dgx_ge_actor_hold(&hero, TEST_POINT_HAND, &things.places[0].actor);
    dgx_ge_scene_actors_begin(scene);
    CHECK(dgx_ge_things_items(&things, NULL, 1, 7, scene) && scene->actor_count == 3);
    dgx_ge_scene_destroy(&scene);
    dgx_ge_frame_destroy(&frame);
    dgx_screen_destroy(&display);

    dgx_ge_things_destroy(&things);
    CHECK(!things.places && !dgx_ge_actor_held(&hero, TEST_POINT_HAND));
    dgx_ge_pockets_destroy(&hero.pockets);
    dgx_ge_collisions_destroy(&bodies);
    dgx_ge_world_destroy(&w);
    dgx_ge_kinds_free(&kinds);
    close_pack_scripts();
    free(data);
    CHECK_DONE();
}
