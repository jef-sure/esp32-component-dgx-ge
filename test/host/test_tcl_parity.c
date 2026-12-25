/*
 * The machine of actors on the scripts of the class PARITY of tcl_parity.tcl, played by tapes of events: every 5 ms all a
 * game sees of the actor, of its dice, variables and pockets and of the things drawn out of them, and all it was told, with
 * the params the actors it makes appear are given, are what traces/parity.txt has recorded (trace.h). Some scripts have
 * rules of keys, and are played by them. Then what the logs do not show: messages said one inside another, words that are
 * wrong, rehearsals.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_tcl.h"
#include "trace.h"
#include "dgx_ge_actor_tcl.h"
#include "dgx_ge_music_tcl.h"
#include "dgx_ge_timer_tcl.h"
#include "dgx_ge_game.h"
#include "dgx_ge_input.h"
#include "dgx_ge_mask.h"
#include "dgx_ge_pack.h"
#include "dgx_ge_pockets.h"
#include "dgx_ge_script.h"
#include "dgx_ge_tiles.h"
#include "dgx_ge_timers.h"
#include "tcl_game_desc.h"
#include "tcl_parity_kind.h"
#include "test_pack.h"

#define EVERY_MS  5
#define MESSAGES  512

/* an event of the tape, by its number in the pack, sent before the actors are moved on to its moment (a multiple of EVERY_MS) */
typedef struct {
    uint32_t ms;
    int      event;
} step_t;

typedef struct {
    int      what, value;
    uint32_t at_ms;
    uint32_t state; /* of the actor as it says it: what its steps have made of it till then (state_of) */
    int32_t  said[4];
    /* of an appear: how many params the one that appeared was given, and all it has then, now and as it entered its script */
    int      given;
    int32_t  params[PARITY_PARAMS], entered[PARITY_PARAMS];
} message_t;

typedef struct {
    message_t messages[MESSAGES];
    int       count;
    int       answered; /* the game answers messages of this kind (what + 1, 0 none) with a hit, at once, to the one that said it */
} log_t;

static dgx_ge_anim_t walker, stranger; /* the kind, and the same of another number in the pack */
static bool          visited[PARITY_SCRIPTS];
static int           changes[PARITY_PARAMS]; /* the moments of the last run at which a param was another than before */

/* what the scripts change of the game: its dice, its variables, its pockets and the things drawn out of them; and those the actors may sense */
enum { VARS = sizeof(tcl_game_t) / sizeof(int32_t), PLACES = 3, HERD = 5 };
typedef struct {
    uint32_t         dice;
    int32_t          values[VARS];
    dgx_ge_vars_t    vars;
    dgx_ge_kinds_t   kinds; /* the kind alone */
    dgx_ge_pocket_t  places[PLACES];
    dgx_ge_actor_t   hands[DGX_GE_ANIM_CARRIED];
    dgx_ge_pockets_t pockets;
    dgx_ge_actor_t   herd[HERD];
    dgx_ge_collisions_t *bodies;
} store_t;
static store_t store = {.vars    = {.values = store.values, .count = VARS},
                        .kinds   = {.anims = &walker, .capacity = 1},
                        .pockets = {.kinds = &store.kinds, .places = store.places, .capacity = PLACES, .hands = store.hands, .hand_count = DGX_GE_ANIM_CARRIED}};

static int script_number(const char *script)
{
    for (int i = 0; i < PARITY_SCRIPTS; i++)
        if (!strcmp(parity_scripts[i], script)) return i;
    CHECK(!"a script of tcl_parity.tcl");
    return 0;
}

static void herd_begins(void);

/* the game as it begins; the pockets: things that stand, two on their way with params of their own, some of a kind of shots */
static void store_begins(void)
{
    static const int32_t  begin[VARS]    = {30, 40, 50};
    const dgx_ge_pocket_t places[PLACES] = {{.kind = PARITY_KIND, .count = 3},
                                            {.kind = PARITY_KIND, .script = (uint8_t)script_number("walk"), .count = 2, .params = {4, 5}},
                                            {.kind = 8, .count = 2}};
    store.dice = 20261222;
    memcpy(store.values, begin, sizeof begin);
    memcpy(store.places, places, sizeof places);
    memset(store.hands, 0, sizeof store.hands);
    herd_begins();
}

/* the rest of the game, which the scripts only ask */
static dgx_ge_input_t  input;
static dgx_ge_timers_t timers;
static int             music_playing;
static uint32_t        pockets_ms = 100; /* from this moment on the actor has pockets */

/*
 * The ground of the scripts, by the mask that asks (1/256 of a point): for the tip (2) water alone, from y 130 down, up to
 * x 250; for the others a floor at y 200 that ends at x 240, the ground under all at y 260, and a wall at x 300.
 */
static bool solid(int mask, int32_t x, int32_t y)
{
    if (mask == 2) return y >= 130 * 256 && x < 250 * 256;
    return (y >= 200 * 256 && x < 240 * 256) || y >= 260 * 256 || x >= 300 * 256;
}

static bool ground_touches(const dgx_ge_actor_t *actor, int32_t x, int32_t y, dgx_ge_contact_t *contact, void *ctx)
{
    (void)actor, (void)ctx;
    contact->x = x, contact->y = y;
    return solid(0, x, y);
}

/* a mask is a point where the actor is */
static uint8_t ground_sides(const dgx_ge_actor_t *actor, int32_t x, int32_t y, int mask, int reach, void *ctx)
{
    (void)actor, (void)ctx;
    if (solid(mask, x, y)) return DGX_GE_TOUCH_INSIDE;
    const int32_t r = reach * 256;
    return (uint8_t)((solid(mask, x, y + r) ? DGX_GE_TOUCH_BELOW : 0) | (solid(mask, x, y - r) ? DGX_GE_TOUCH_ABOVE : 0) |
                     (solid(mask, x - r, y) ? DGX_GE_TOUCH_LEFT : 0) | (solid(mask, x + r, y) ? DGX_GE_TOUCH_RIGHT : 0));
}

/*
 * What the actors of a scene sense, round 160, 100: the bodies of the herd, and cells of 8 by 8 from
 * 120, 76, 12 across: a hedge no look goes through at 184, 100, and some others, grown 1, 2 or 3 (mod).
 */
enum { COLS = 12, ROWS = 6 };
static dgx_ge_pack_t    pack;
static dgx_ge_tileset_t tiles;
static uint16_t         cells[ROWS * COLS] = {[1 * COLS] = TEST_TILES_TILE_FLOOR, [3 * COLS + 6] = TEST_TILES_TILE_BLOCK, [3 * COLS + 8] = TEST_TILES_TILE_HEDGE,
                                              [3 * COLS + 9] = TEST_TILES_TILE_FLOOR, [5 * COLS + 1] = TEST_TILES_TILE_FLOOR};
static uint8_t          mods[ROWS * COLS] = {[1 * COLS] = 3, [3 * COLS + 6] = 1, [3 * COLS + 9] = 2, [5 * COLS + 1] = 1};
static dgx_ge_grid_t    field = {.tileset = &tiles, .cells = cells, .mods = mods, .cols = COLS, .rows = ROWS, .x = 120, .y = 76};
static int              sensed; /* how many senses have found one since this was last 0 */

static void herd_begins(void)
{
    static const struct {
        int     x, y, script, image;
        int32_t steps, hurts;
    } them[HERD] = {{170, 100, 0, 1, 50, 1}, {140, 90, 1, 3, 300, 4}, {200, 100, 0, 1, -7, 5}, {163, 104, 0, 2, 6, 6}, {160, 160, 0, 4, 11, 9}};

    if (!store.bodies) store.bodies = dgx_ge_collisions_create(HERD, HERD);
    for (int i = 0; i < HERD; i++) {
        dgx_ge_actor_t     *a    = &store.herd[i];
        const dgx_ge_body_t body = {.pack = &pack, .image = TEST_IMG_ONE, .x = (int16_t)them[i].x, .y = (int16_t)them[i].y};
        dgx_ge_actor_start(a, i == 3 ? &stranger : &walker, them[i].script, them[i].x, them[i].y, 0);
        a->image = (int16_t)them[i].image, a->params[0] = them[i].steps, a->params[1] = them[i].hurts;
        if (i == 1) a->flip = true, a->turn = 1, a->vx = 896, a->vy = -7 * 256;
        dgx_ge_collisions_set(store.bodies, i, &body, (uint16_t)(i + 2), 1);
        dgx_ge_collisions_actor(store.bodies, i, a);
    }
}

static bool ground_sense(const dgx_ge_actor_t *actor, const dgx_ge_sense_t *query, dgx_ge_sensed_t *found, void *ctx)
{
    (void)ctx;
    const bool any = query->cells ? dgx_ge_sense_cells(&field, actor, query, found)
                                  : dgx_ge_sense_bodies(store.bodies, 1, actor, query, found);
    sensed += any;
    return any;
}

static int ground_sight(int x0, int y0, int x1, int y1, int radius, void *ctx)
{
    (void)ctx;
    return dgx_ge_grid_sight(&field, x0, y0, x1, y1, radius);
}

static const dgx_ge_terrain_t ground = {.touches = ground_touches, .sides = ground_sides, .sense = ground_sense, .sight = ground_sight};
static uint32_t               ground_ms; /* from this moment on the actor has it */

static int music_now(void *ctx)
{
    return *(int *)ctx;
}

/* the answers of the game, by the questions of parity.anim; strength is of the one who asks */
static float answer_to(int what, const dgx_ge_actor_t *who, void *ctx)
{
    CHECK(ctx == &input);
    switch (what) {
    case 0: return (float)(who->image + 10);
    case 1: return 0.25f;
    case 2: return 3e12f;
    case 3: return -2147483648.0f;
    default: CHECK(!"a question of the game"); return 0;
    }
}

/* the buttons, the axes and the music of a moment, by its number; the clock goes from 100 ms, is held from 200 to 300, stops at 400 */
static void world_at(uint32_t t)
{
    const uint32_t mix = (t / EVERY_MS + 1) * 2654435761u;
    input = (dgx_ge_input_t){.held = mix >> 8 & 0x1FFFF, .pressed = mix >> 11 & 0x1FFFF, .used = mix >> 14 & 0x1FFFF};
    input.pointer.down    = mix >> 20 & 1;
    input.pointer.pressed = mix >> 21 & 1;
    for (int i = 0; i < DGX_GE_AXES; i++) input.axes[i] = (int16_t)(mix >> (2 * i));
    music_playing = (int)(t / 70 % 3) - 1;
    if (t == 0) dgx_ge_timers_stop(&timers, 0, DGX_GE_OWNER_GAME, 0);
    if (t == 100) dgx_ge_timers_start(&timers, &(dgx_ge_timer_t){.kind = DGX_GE_TIMER_EVERY, .period_ms = 100000}, t);
    if (t == 200 || t == 300) dgx_ge_timers_hold(&timers, 0, DGX_GE_OWNER_GAME, 0, t == 200, t);
    if (t == 400) dgx_ge_timers_stop(&timers, 0, DGX_GE_OWNER_GAME, 0);
}

/* how many numbers dgx_ge_anim_said has for a message */
static int numbers_of(dgx_ge_anim_say_t what)
{
    switch (what) {
    case DGX_GE_ANIM_APPEAR: return 4;
    case DGX_GE_ANIM_CELL:
    case DGX_GE_ANIM_TINT: return 2;
    case DGX_GE_ANIM_PRESS:
    case DGX_GE_ANIM_CLEAR:
    case DGX_GE_ANIM_MUSIC:
    case DGX_GE_ANIM_MUSIC_LEVEL: return 1;
    default: return 0;
    }
}

/* the one an appear being said makes, of the kind of the one that says it, in its first script; what dgx_ge_anim_said_params answers */
static int make_child(dgx_ge_actor_t *child, const dgx_ge_actor_t *parent, uint32_t at_ms)
{
    dgx_ge_actor_start(child, parent->anim, 0, dgx_ge_anim_said(0), dgx_ge_anim_said(1), at_ms);
    return dgx_ge_anim_said_params(child);
}

/* whole numbers put into one, by their order */
static uint32_t mixed(uint32_t h, int n, const int32_t *v)
{
    for (int i = 0; i < n; i++) h = (h ^ (uint32_t)v[i]) * 16777619u, h ^= h >> 15;
    return h;
}
#define MIX(h, ...) mixed(h, (int)(sizeof((int32_t[]){__VA_ARGS__}) / sizeof(int32_t)), (int32_t[]){__VA_ARGS__})

/* what the steps make of an actor, besides its params and the script it is in, as one number: another after any of them that changes something */
static uint32_t made_of(const dgx_ge_actor_t *a)
{
    uint32_t h = MIX(2166136261u, a->x, a->y, a->vx, a->vy, a->ax, a->ay, a->flip, a->turn, a->path != 0, a->holding, a->masks, a->contact, a->contact_event,
                     a->released.image, a->released.vx, a->released.vy, a->shot.kind, a->shot.vx, a->shot.vy);
    for (int i = 0; i < DGX_GE_ANIM_CONTACTS; i++)
        h = MIX(h, a->contacts[i].mask, a->contacts[i].from, a->contacts[i].reach, a->contacts[i].on, a->contacts[i].off, a->contacts[i].first);
    for (int i = 0; i < DGX_GE_ANIM_CARRIED; i++) h = MIX(h, a->carried[i], a->carried_at[i], a->items[i] != NULL);
    for (int i = 0; a->pockets && i < a->pockets->capacity; i++) h = MIX(h, a->pockets->places[i].kind, a->pockets->places[i].count);
    return h;
}

/* the same with what a script's own steps change: its picture, its hits, that it is kept, the script and when it was entered */
static uint32_t state_of(const dgx_ge_actor_t *a)
{
    uint32_t h = MIX(made_of(a), a->image, a->image_dx, a->image_dy, a->script, (int32_t)a->entered_ms, a->keep);
    for (int mask = 0; mask < 16; mask++)
        for (int on = 0; on < 16; on++) {
            dgx_ge_hit_t hit;
            if (dgx_ge_actor_hit(a, mask, on, &hit)) h = MIX(h, mask, on, hit.damage, hit.event, hit.recoil);
        }
    return h;
}

/*
 * A message written into the log, with the numbers it has. An appear makes an actor, which gets its params and is told its
 * event: what that one says is written after.
 */
static void write_down(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    log_t         *log = ctx;
    dgx_ge_actor_t child;
    CHECK(log->count < MESSAGES);
    if (log->count >= MESSAGES) return;
    message_t *m = &log->messages[log->count++];
    *m           = (message_t){.what = what, .value = value, .at_ms = at_ms, .state = state_of(actor)};
    for (int i = 0; i < numbers_of(what); i++) m->said[i] = dgx_ge_anim_said(i);
    /* these two have their numbers in the actor, which another of the same step may write over */
    if (what == DGX_GE_ANIM_RELEASE) m->said[0] = actor->released.image, m->said[1] = actor->released.vx, m->said[2] = actor->released.vy;
    if (what == DGX_GE_ANIM_SHOOT) m->said[0] = actor->shot.kind, m->said[1] = actor->shot.vx, m->said[2] = actor->shot.vy;
    if (what == DGX_GE_ANIM_APPEAR) {
        m->given = make_child(&child, actor, at_ms);
        memcpy(m->params, child.params, sizeof m->params);
        memcpy(m->entered, child.entered_params, sizeof m->entered);
        dgx_ge_actor_event(&child, value, at_ms, write_down, log);
    }
    if (log->answered == (int)what + 1) dgx_ge_actor_event(actor, PARITY_EV_HIT, at_ms, write_down, log);
}

/* the messages of the log, in their order, as a part of what the trace has seen */
static void log_seen(const log_t *log)
{
    TRACE(log->count);
    for (int i = 0; i < log->count; i++) {
        const message_t *m = &log->messages[i];
        TRACE((int32_t)m->what, m->value, (int32_t)m->at_ms, (int32_t)m->state, m->said[0], m->said[1], m->said[2], m->said[3], m->given);
        trace_ints(m->params, PARITY_PARAMS), trace_ints(m->entered, PARITY_PARAMS);
    }
}

static const char  *ended;      /* the script the last run came to */
static const log_t *last_heard; /* what the actor told in the last run */
static int         ended_x, ended_y; /* where the actor was then */
static int         drawn, flown; /* the things looked at in the last run, a moment each: all, and those let go that fly */
static int         on_paths; /* the moments of the last run at which the actor went by a formula */
static int         struck; /* the moments of the last run at which some mask did something to another */

/* what each pair of masks does when they meet */
static void hits_seen(const dgx_ge_actor_t *a)
{
    bool any = false;
    for (int mask = 0; mask < 16; mask++)
        for (int on = 0; on < 16; on++) {
            dgx_ge_hit_t hit = {0};
            if (!dgx_ge_actor_hit(a, mask, on, &hit)) continue;
            TRACE(mask, on, hit.mask, hit.on, hit.damage, hit.event, hit.recoil);
            any = true;
        }
    struck += any;
}

/* which of the things drawn this one is, -1 none of them */
static int thing_of(const dgx_ge_actor_t *thing)
{
    for (int i = 0; i < DGX_GE_ANIM_CARRIED; i++)
        if (thing == &store.hands[i]) return i;
    return -1;
}

/* the fields a game sees in an actor */
static void actor_seen(uint32_t t, const dgx_ge_actor_t *a)
{
    TRACE(a->image, a->image_dx, a->image_dy, a->x, a->y, a->vx, a->vy, a->ax, a->ay, a->flip, a->turn, a->masks);
    TRACE(a->script, a->holding, a->keep, (int32_t)a->due_ms, (int32_t)a->entered_ms, a->entered_x, a->entered_y);
    trace_ints(a->params, PARITY_PARAMS);
    TRACE(a->contact, a->contact_event, a->touching, (int32_t)a->looked_ms);
    for (int i = 0; i < DGX_GE_ANIM_CONTACTS; i++)
        TRACE(a->contacts[i].mask, a->contacts[i].from, a->contacts[i].reach, a->contacts[i].on, a->contacts[i].off, a->contacts[i].was, a->contacts[i].first);
    for (int i = 0; i < DGX_GE_ANIM_CARRIED; i++) TRACE(a->carried[i], a->carried_at[i], thing_of(a->items[i]));
    TRACE(a->released.image, a->released.vx, a->released.vy, a->shot.kind, a->shot.vx, a->shot.vy, a->amount, a->held_at, a->holder != NULL, a->path != 0);
    if (a->path) {
        TRACE(a->path_orient, (int32_t)a->path_ms, a->path_x, a->path_y);
        on_paths++;
    }
    /* where it was a little before this moment, and where it will be a little after it */
    for (int off = -3; off <= 3; off += 6) {
        int32_t s[4];
        dgx_ge_actor_state_at(a, t + off, &s[0], &s[1], &s[2], &s[3]);
        trace_ints(s, 4);
    }
    hits_seen(a);
}

/* the things a script changes of the game */
static void store_seen(uint32_t t)
{
    TRACE((int32_t)store.dice);
    trace_ints(store.values, VARS);
    for (int i = 0; i < PLACES; i++) {
        const dgx_ge_pocket_t *p = &store.places[i];
        TRACE(p->count, p->kind, p->script);
        for (int k = 0; k < DGX_GE_POCKET_PARAMS; k++) TRACE(p->params[k]);
    }
    for (int i = 0; i < DGX_GE_ANIM_CARRIED; i++) {
        const dgx_ge_actor_t *a = &store.hands[i];
        TRACE(a->anim != NULL);
        if (!a->anim) continue;
        TRACE(dgx_ge_held_image(a));
        actor_seen(t, a);
        drawn++, flown += !a->holder && (a->vx || a->vy);
    }
}

/* the things drawn moved on, in a hand and after they are let go */
static void things_advance(uint32_t t, log_t *log)
{
    for (int i = 0; i < DGX_GE_ANIM_CARRIED; i++)
        if (store.hands[i].anim) dgx_ge_actor_advance(&store.hands[i], t, write_down, log);
}

/*
 * The buttons of a player for the rules of keys, one after another, PRESS_MS each: those held, and whether a finger is on the
 * display. They are an input of their own, since the rules mark in it the buttons they have used.
 */
enum { PRESS_MS = 35 };
typedef struct {
    uint32_t held;
    bool     touched;
} press_t;
static const press_t *pressed; /* what is pressed in the next runs, NULL: nobody plays, and the rules are not looked at */
static int            pressed_count;
static int            uses, takes; /* the ticks of the last run at which some button was used, and at which an event of the rules was taken */

static void press_at(dgx_ge_input_t *in, uint32_t t)
{
    const press_t *p = &pressed[t / PRESS_MS % (uint32_t)pressed_count];
    dgx_ge_input_pointer(in, 1, 1, p->touched);
    dgx_ge_input_update(in, p->held);
}

/*
 * An actor from the start of the script on: sent the events of the tape at their moments and moved on by 5 ms at a time to
 * until_ms, as the trace has it at each of those moments, with the dice and the variables of the game, and by what it has
 * told the game, which answers the messages of a kind (answered: what + 1, 0 none) with a hit at once. It has pockets from
 * pockets_ms on, and the ground from ground_ms on; it is two things in one (a stack), and what it draws out of its pockets
 * goes on after it. While somebody presses buttons (pressed), the rules of keys are looked at before each move.
 */
enum { MARK_MS = 100 }; /* so often the trace has a mark */
static void same(const char *script, const step_t *tape, int n, uint32_t until_ms, int answered)
{
    static log_t   heard;
    char           run[64];
    dgx_ge_actor_t a;
    dgx_ge_input_t in   = {0};
    int            sent = 0;

    snprintf(run, sizeof run, "%s %u answered %d", script, (unsigned)until_ms, answered);
    trace_begin(run);
    uses = takes = 0;
    errors = heard.count = struck = drawn = flown = on_paths = 0;
    heard.answered = answered;
    store_begins();
    memset(changes, 0, sizeof changes);
    dgx_ge_actor_start(&a, &walker, script_number(script), 160, 100, 0);
    a.amount = 2;
    for (uint32_t t = 0; t <= until_ms; t += EVERY_MS) {
        int32_t was[PARITY_PARAMS];
        memcpy(was, a.params, sizeof was);
        world_at(t);
        if (t == pockets_ms) a.pockets = &store.pockets;
        if (t == ground_ms) a.terrain = &ground;
        for (; sent < n && tape[sent].ms == t; sent++) TRACE(dgx_ge_actor_event(&a, tape[sent].event, t, write_down, &heard));
        if (pressed) {
            press_at(&in, t);
            const bool took = dgx_ge_actor_control(&a, &in, t, write_down, &heard);
            TRACE(took, (int32_t)in.used);
            CHECK(dgx_ge_expr_input == &input);
            uses += in.used != 0, takes += took;
        }
        dgx_ge_actor_advance(&a, t, write_down, &heard);
        things_advance(t, &heard);
        actor_seen(t, &a);
        store_seen(t);
        if (t % MARK_MS == 0) trace_mark(t);
        for (int i = 0; i < PARITY_PARAMS; i++) changes[i] += a.params[i] != was[i];
        visited[a.script] = true;
    }
    ended      = parity_scripts[a.script];
    ended_x    = dgx_ge_actor_x(&a), ended_y = dgx_ge_actor_y(&a);
    last_heard = &heard;
    log_seen(&heard);
    trace_mark(until_ms);
    CHECK(trace_end());
    CHECK(sent == n); /* a moment of the tape out of order, or past the end, or no multiple of 5 ms, is never sent */
    CHECK(errors == 0);
    if (answered && !pressed) CHECK(!strcmp(ended, "fallen")); /* the answer led there */
}
#define SAME_ON(script, until_ms, ...)                                      \
    do {                                                                    \
        static const step_t tape[] = {__VA_ARGS__};                         \
        same(script, tape, (int)(sizeof tape / sizeof tape[0]), until_ms, 0); \
    } while (0)

/* how many messages of a kind the last run heard */
static int told_of(dgx_ge_anim_say_t what)
{
    int n = 0;
    for (int i = 0; i < last_heard->count; i++) n += last_heard->messages[i].what == (int)what;
    return n;
}

/* every message of a script answered, kind by kind: the hit leads out from the step that said it, the rest of the step not made */
static void same_answered(const char *script, int n, const dgx_ge_anim_say_t *kinds)
{
    for (int i = 0; i < n; i++) same(script, NULL, 0, 400, (int)kinds[i] + 1);
}
#define ANSWERED_ON(script, ...) \
    same_answered(script, (int)(sizeof((dgx_ge_anim_say_t[]){__VA_ARGS__}) / sizeof(dgx_ge_anim_say_t)), (dgx_ge_anim_say_t[]){__VA_ARGS__})

/* Every script rehearsed, by 5 ms at a time, with pockets: the variables of the game stay as they were. */
static void rehearsed(void)
{
    errors = 0;
    trace_begin("rehearsed");
    for (int i = 0; i < PARITY_SCRIPTS; i++) {
        dgx_ge_actor_t a;

        store_begins();
        dgx_ge_actor_start(&a, &walker, i, 160, 100, 0);
        a.terrain = &ground;
        a.pockets = &store.pockets;
        for (uint32_t t = 0; t <= 400; t += EVERY_MS) {
            world_at(t);
            dgx_ge_actor_rehearse(&a, t);
            actor_seen(t, &a);
            store_seen(t);
            CHECK(store.values[0] == 30 && store.values[1] == 40 && store.values[2] == 50);
        }
        trace_mark((uint32_t)i);
        CHECK(a.image >= 0 && (a.holding || a.due_ms > 400)); /* it has stepped all the way */
    }
    CHECK(trace_end());
    CHECK(errors == 0);
}

/* fifty steps of steer wander: at each a cast of the dice and another angle, by way of every side */
static void wandered(void)
{
    static log_t   heard;
    dgx_ge_actor_t a;
    int            turned = 0, ahead = 0, back = 0;

    errors = heard.count = heard.answered = 0;
    trace_begin("wanders");
    store_begins();
    dgx_ge_actor_start(&a, &walker, script_number("wanders"), 160, 100, 0);
    for (uint32_t t = 0; t < 500; t += 10) {
        const int32_t  was  = a.params[0];
        const uint32_t dice = store.dice;
        dgx_ge_actor_advance(&a, t, write_down, &heard);
        actor_seen(t, &a);
        store_seen(t);
        CHECK(a.params[0] >= -180 && a.params[0] < 180 && store.dice != dice);
        turned += a.params[0] != was, ahead += a.params[0] > 90, back += a.params[0] < -90;
    }
    log_seen(&heard);
    trace_mark(500);
    CHECK(trace_end());
    CHECK(turned == 50 && ahead > 3 && back > 3);
    CHECK(heard.count == 100 && errors == 0);
    visited[a.script] = true;
}

/* the params the senses of the script leave, one after another: those of the one meant to be found */
static void sensed_right(void)
{
    static const int32_t found[][2] = {{22, -20}, {3, 4}, {5, 3}, {40, -7}, {60, 15}, {10, 20}, {700, -350}, {36, -4}, {36, 12}, {13, 11}, {13, -1}, {-1, 0}};
    dgx_ge_actor_t       a;

    store_begins();
    dgx_ge_actor_start(&a, &walker, script_number("senses"), 160, 100, 0);
    a.terrain = &ground;
    for (int i = 0; i < (int)(sizeof found / sizeof found[0]); i++) {
        dgx_ge_actor_advance(&a, 10 * (uint32_t)i, NULL, NULL);
        if (a.params[0] != found[i][0] || a.params[1] != found[i][1]) fprintf(stderr, "sense %d: %d %d\n", i, (int)a.params[0], (int)a.params[1]);
        CHECK(a.params[0] == found[i][0] && a.params[1] == found[i][1]);
    }
}

/* how many signals of a number the last run heard */
static int signals_of(int number)
{
    int n = 0;
    for (int i = 0; i < last_heard->count; i++) n += last_heard->messages[i].what == DGX_GE_ANIM_SIGNAL && last_heard->messages[i].value == number;
    return n;
}

/*
 * A hero by the buttons, on the rules of keys: events, buttons used and signals, and the lines that go on after
 * an event read the actor where it has led. Then the game answers the signals with an event of its own.
 */
static void played(void)
{
    enum { L = DGX_GE_KEY_LEFT, R = DGX_GE_KEY_RIGHT, U = DGX_GE_KEY_UP, D = DGX_GE_KEY_DOWN, A = DGX_GE_KEY_A, B = DGX_GE_KEY_B,
           SELECT = DGX_GE_KEY_SELECT, START = DGX_GE_KEY_START };
    static const press_t many[]  = {{R | U, false}, {R | U, false}, {R | U | A, false}, {R, true}, {R, false}, {0, false}, {D, false}, {D, false}, {0, false},
                                    {SELECT, false}, {SELECT | R | U | A, false}, {R, false}, {R | D, true}, {0, false}, {L, false}, {L, false}, {0, false},
                                    {R | L | B, false}, {START, false}, {0, true}, {L | U, false}, {L, false}, {L, false}, {B | D, false}, {D, false}, {0, false}},
                         one[]   = {{R | U, false}}, turns[] = {{L, false}, {R, false}}, none[] = {{0, false}};

    pressed = many, pressed_count = sizeof many / sizeof many[0];
    SAME_ON("ready", 6000);
    CHECK(uses > 200 && takes > 40);
    for (int n = 5; n <= 10; n++) {
        if (n == 6) continue;
        if (!signals_of(n)) fprintf(stderr, "no signal %d\n", n);
        CHECK(signals_of(n) > 0);
    }
    same("ready", NULL, 0, 6000, DGX_GE_ANIM_SIGNAL + 1);
    CHECK(uses > 100 && takes > 15 && signals_of(7) > 0);

    /* one press held on, one leap, though it comes back to where another could begin */
    pressed = one, pressed_count = 1;
    SAME_ON("ready", 100);
    CHECK(signals_of(5) == 1 && takes == 1);
    SAME_ON("paces", 500);
    CHECK(signals_of(11) > 5 && signals_of(12) == 3); /* at 305, 310 and 315 */
    /* turned round at each press till it has had enough, and the rules end where they begin */
    pressed = turns, pressed_count = 2;
    SAME_ON("ready", 3000);
    CHECK(changes[1] == 9);
    pressed = none, pressed_count = 1;
    SAME_ON("paces", 300);
    CHECK(!strcmp(ended, "ready") && uses == 0);
    SAME_ON("stand", 300); /* of no rules */
    CHECK(takes == 0);
    pressed = NULL;
}

/* the game looks at the buttons of an actor in the middle of its step, when it hears the signal 5 of it */
static void control_in_say(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    dgx_ge_input_t in = {0};
    write_down(actor, what, value, at_ms, ctx);
    if (what != DGX_GE_ANIM_SIGNAL || value != 5) return;
    dgx_ge_input_pointer(&in, 1, 1, true);
    dgx_ge_input_update(&in, DGX_GE_KEY_DOWN);
    CHECK(dgx_ge_actor_control(actor, &in, at_ms, control_in_say, ctx));
}

/*
 * The rules of keys looked at from what the actor's own step says: their events wait as those the game sends there, in turn,
 * the first taken before the next step of the script, the second where the script that led to would end its step.
 */
static void control_in_step(void)
{
    static log_t   heard;
    dgx_ge_actor_t a;

    errors = heard.count = 0;
    trace_begin("control in a step");
    store_begins();
    world_at(0);
    dgx_ge_actor_start(&a, &walker, script_number("leaps"), 160, 100, 0);
    dgx_ge_actor_advance(&a, 0, control_in_say, &heard);
    actor_seen(0, &a);
    store_seen(0);
    log_seen(&heard);
    trace_mark(0);
    CHECK(trace_end() && errors == 0);
    /* by way of ducks, whose picture was not shown, to ready; nothing of the leap past its signal is made */
    CHECK(!strcmp(parity_scripts[a.script], "ready") && a.image == 2 && dgx_ge_actor_x(&a) == 160 && a.due_ms == 40 && !a.now[0]);
}

/* the game sends on what a thing tells its holder, at once */
static void to_holder(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    write_down(actor, what, value, at_ms, ctx);
    if (what == DGX_GE_ANIM_TELL && actor->holder) CHECK(dgx_ge_actor_event(actor->holder, value, at_ms, to_holder, ctx));
}

/*
 * A thing in a hand tells its holder something from its own step, and the holder puts it away (stows) or lets it go and
 * draws another before that step is over: the other is drawn beside it, with a hand to spare, else not at all, and each
 * is itself. The actor that holds is left in *a, what is told in log.
 */
static void drawn_in_step(bool stows, bool spare, dgx_ge_actor_t *a, log_t *log)
{
    dgx_ge_actor_t *const pot = &store.hands[0], *const other = &store.hands[1];

    memset(store.places, 0, sizeof store.places);
    store.places[0] = (dgx_ge_pocket_t){.kind = PARITY_KIND, .script = (uint8_t)script_number("strikes"), .count = 1, .params = {4, 5}};
    dgx_ge_actor_start(a, &walker, script_number("holds"), 160, 100, 0);
    a->pockets = &store.pockets;
    dgx_ge_actor_advance(a, 0, to_holder, log);
    dgx_ge_actor_start(pot, &walker, script_number(stows ? "stowed" : "thrown"), 170, 90, 0);
    CHECK(dgx_ge_actor_hold(a, 4, pot));
    if (!spare) {
        dgx_ge_actor_start(other, &walker, script_number("stand"), 150, 90, 0);
        CHECK(dgx_ge_actor_hold(a, 0, other));
    }
    dgx_ge_actor_advance(pot, 0, to_holder, log);

    visited[a->script] = visited[pot->script] = true;
    CHECK(!strcmp(parity_scripts[a->script], stows ? "stows" : "throws") && a->image == (stows ? 2 : 3) && a->due_ms == 1000 && !a->holding);
    /* the thing, its step made to the end */
    CHECK(pot->script == script_number(stows ? "stowed" : "thrown") && pot->image == 4 && dgx_ge_actor_x(pot) == 220 && dgx_ge_actor_y(pot) == 90);
    CHECK(!pot->holder && !pot->holding && pot->due_ms == 1000 && pot->params[0] == 2 && pot->vx == (stows ? 0 : 10 * 256));
    CHECK(dgx_ge_pockets_count(&store.pockets, PARITY_KIND) == (spare ? 0 : 1) + (stows ? 1 : 0));
    if (spare) {
        CHECK(dgx_ge_actor_held(a, 4) == other && other->script == script_number("strikes") && other->image == 1 && other->masks == 5);
        CHECK(other->params[0] == 4 && other->params[1] == 5 && dgx_ge_actor_x(other) == 160 && other->due_ms == 20 && !other->holding);
    } else {
        CHECK(!dgx_ge_actor_held(a, 4) && dgx_ge_actor_held(a, 0) == other && store.places[0].count == 1);
        /* the step over, its place is free again */
        CHECK(dgx_ge_pockets_draw(a, 4, PARITY_KIND, 10) && dgx_ge_actor_held(a, 4) == pot && pot->script == script_number("strikes") && pot->masks == 5);
    }
}

static void hand_in_step(void)
{
    static log_t heard;

    errors = 0;
    trace_begin("a hand in a step");
    for (int way = 0; way < 4; way++) {
        const bool     stows = way & 1, spare = way & 2;
        dgx_ge_actor_t a;

        store_begins();
        heard.count = 0;
        drawn_in_step(stows, spare, &a, &heard);
        actor_seen(0, &a);
        store_seen(0);
        log_seen(&heard);
        trace_mark((uint32_t)way);
        CHECK(heard.count == (stows ? 1 : 2));
    }
    CHECK(trace_end());
    CHECK(errors == 0);
}

/* a game that has given nothing to ask: no function, dice, buttons, timers, music */
static void nothing_to_ask(void)
{
    const dgx_ge_timers_t *const   seen     = dgx_ge_timers_seen;
    const fm_synth_output_t *const sound    = dgx_ge_expr_sound;
    static const char *const       asking[] = {"dice", "edges", "asks", "keys", "waits", "bag", "wanders", "senses"};

    dgx_ge_timers_seen = NULL, dgx_ge_expr_sound = NULL, dgx_ge_expr_input = NULL, dgx_ge_expr_ask = NULL;
    dgx_ge_dice = NULL;
    errors      = 0;
    trace_begin("nothing to ask");
    for (int i = 0; i < (int)(sizeof asking / sizeof asking[0]); i++) {
        dgx_ge_actor_t a;
        dgx_ge_actor_start(&a, &walker, script_number(asking[i]), 0, 0, 0);
        for (uint32_t t = 0; t <= 100; t += EVERY_MS) {
            dgx_ge_actor_advance(&a, t, NULL, NULL);
            actor_seen(t, &a);
        }
        trace_mark((uint32_t)i);
    }
    CHECK(trace_end());
    CHECK(errors == 0);
    dgx_ge_dice = &store.dice;
    dgx_ge_timers_seen = seen, dgx_ge_expr_sound = sound, dgx_ge_expr_input = &input, dgx_ge_expr_ask = answer_to;
}

/* the scripts of the class SAYS by their numbers */
enum { SAYS_TOLD, SAYS_BEARS, SAYS_BEARS_OTHER, SAYS_BEARS_STRANGE, SAYS_DYES, SAYS_SCRIPTS };
static dgx_ge_anim_t says_kind;

/* an event of the file goes to another by its number in the pack: the first the file names is the last of the pack */
static void event_to_another(void)
{
    static log_t   log;
    dgx_ge_actor_t a;

    CHECK(says_kind.event_of[0] == 2 && says_kind.event_of[1] == 0 && says_kind.event_of[2] == 1);
    errors = log.count = 0;
    dgx_ge_actor_start(&a, &says_kind, SAYS_TOLD, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, write_down, &log);
    CHECK(log.count == 1 && log.messages[0].what == DGX_GE_ANIM_TELL && log.messages[0].value == 2);
    CHECK(errors == 0);
}

/* an actor of a kind of Tcl in one of its scripts, with the pockets as they begin and one of the things there in its hand (4) */
static void start_laden(dgx_ge_actor_t *a, const dgx_ge_anim_t *kind, int script)
{
    store_begins();
    dgx_ge_actor_start(a, kind, script, 0, 0, 0);
    a->pockets = &store.pockets;
    CHECK(dgx_ge_pockets_draw(a, 4, PARITY_KIND, 0));
}

/* one so started has done nothing with its masks, contacts, hands and pockets */
static bool untouched(const dgx_ge_actor_t *a)
{
    const dgx_ge_actor_t  *thing = &store.hands[0];
    const dgx_ge_pocket_t *p     = store.places;
    return a->masks == 0 && !a->contact && a->contacts[0].mask == 0xFF && a->contacts[1].mask == 0xFF && a->items[0] == thing && thing->holder == a &&
           a->carried[0] == -1 && a->carried_at[0] == 4 && !a->items[1] && a->carried[1] == -1 && a->released.image == -1 && a->shot.kind == 0 &&
           a->shot.vx == 0 && thing->image == 1 && thing->vx == 0 && !store.hands[1].anim && p[0].count == 2 && p[1].count == 2 && p[2].count == 2;
}

/* a word out of range is an error that names its command: the actor holds, its hands and pockets as they were, the game has heard nothing */
static void out_of_range(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs, const uint8_t *event_of, uint16_t event_names)
{
    static const char *const names[] = {"layer_past", "layer_below", "holder_past", "holder_none", "cell_past",  "cell_none",
                                        "appear_past", "appear_none", "kind_past",  "kind_below",  "kind_none",  "place_past", "with_odd",
                                        "with_word",  "exit_past",   "timer_past",  "timer_below", "music_past", "play_fade",
                                        "stop_fade",  "level_past",  "level_below", "level_fade",
                                        "held_arrows", "fresh_arrows", "pressed_arrows", "held_past", "held_below",
                                        "held_between", "fresh_between", "pressed_between",
                                        "game_past",  "game_below",  "count_past",  "count_below", "ms_past",    "ms_below",
                                        "masks_past", "masks_below", "hit_mask",    "hit_nothing", "hit_other",  "hit_damage",
                                        "hit_heals",  "hit_event",   "hit_recoil",  "hit_fifth",   "contact_past",
                                        "watch_mask", "watch_no_event", "watch_far", "watch_near", "watch_on",   "watch_off",
                                        "watch_first", "watch_first_none", "watch_first_below", "watch_first_on", "unwatch_past",
                                        "carry_point", "carry_series", "release_point", "release_speed", "release_least",
                                        "release_turned", "release_far", "shoot_point", "shoot_kind", "shoot_below",
                                        "shoot_speed", "draw_point", "draw_kind", "draw_below", "stow_point",
                                        "picture_n", "hidden_n", "series_first", "series_last",
                                        "find_past", "find_below", "where_past", "its_outside", "sends_itself", "uses"};
    static const char *const commands[] = {"tint:",   "tint:",   "tell holder:", "tell holder:", "cell tell:",   "cell tell:",
                                           "appear:", "appear:", "appear:",      "appear:",      "appear:",      "appear:",      "appear -with:",
                                           "appear -with:", "go:", "timer start:", "timer go:",  "music play:",  "music play:",
                                           "music stop:", "music volume:", "music volume:", "music volume:",
                                           "key held:", "key fresh:", "key pressed:", "key held:", "key held:",
                                           "key held:", "key fresh:", "key pressed:",
                                           "game:",   "game:",   "pocket count:", "pocket count:", "timer ms:", "timer ms:",
                                           "masks:",  "masks:",  "hit:",         "hit:",         "hit:",         "hit:",
                                           "hit:",    "hit: -event:", "hit: -recoil:", "hit:",   "contact on:",
                                           "contact watch:", "contact watch:", "contact watch:", "contact watch:", "contact watch: -on:", "contact watch: -off:",
                                           "contact watch:", "contact watch:", "contact watch:", "contact watch:", "contact unwatch:",
                                           "carry:", "carry:", "release:", "release:", "release:",
                                           "release:", "release:", "shoot:", "shoot:", "shoot:",
                                           "shoot:", "pocket draw:", "pocket draw:", "pocket draw:", "pocket stow:",
                                           "frame:", "frame:", "frame:", "frame:",
                                           "sense find:", "sense find:", "sense where:", "its:", "send:", "key use:"};
    enum { WORDS = sizeof names / sizeof names[0] };
    _Static_assert(WORDS == sizeof commands / sizeof commands[0], "a command for every script");
    static log_t  log;
    dgx_ge_anim_t kind;

    kind_of(&kind, tcl, unit, procs, "WRONG", names, WORDS,
            (test_kind_t){.events = PARITY_EVENTS, .event_of = event_of, .event_names = event_names});
    for (int i = 0; i < WORDS; i++) {
        dgx_ge_actor_t a;
        errors = log.count = 0;
        last_error[0] = 0;
        start_laden(&a, &kind, i);
        dgx_ge_actor_advance(&a, 50, write_down, &log);
        const bool refused = errors == 1 && !strncmp(last_error, commands[i], strlen(commands[i])) && a.holding && log.count == 0 && a.image == -1 &&
                             a.due_ms == 0 && untouched(&a);
        if (!refused) fprintf(stderr, "%s: %d errors, %d messages: %s\n", names[i], errors, log.count, last_error);
        CHECK(refused);
    }
    errors = 0;
}

/*
 * A param changed before each step of the actor there is: the game hears of it before the step does anything, and when
 * it answers with an event at once, the actor is in the new script and the step was not made.
 */
static void changes_first(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs, const uint8_t *event_of, uint16_t event_names)
{
    static const char *const names[] = {"led",       "shows",      "moves_x",     "moves_y",  "flips",     "rotates", "flies",   "falls",
                                        "masked",    "carries",    "releases",    "shoots",   "signals",   "sounds",  "tints",   "contact_on",
                                        "contact_off", "watches",  "unwatches",   "hits",     "draws",     "stows",   "keeps",   "tells",
                                        "tells_cell", "presses",   "clears",      "appears",  "vanishes",  "leads",   "branches", "holds",
                                        "leaves",    "plays",      "hushes",      "loudens",  "starts",    "stops",   "waits",   "goes",
                                        "paths",     "seeks",      "flees",       "arrives",  "pursues",   "evades",  "wanders",
                                        "finds",     "finds_where"};
    enum { STEPS = sizeof names / sizeof names[0] };
    static const uint8_t  rules[] = {PARITY_EV_HIT, 0, 0 + 1, DGX_GE_ANIM_RULE_GROUP | DGX_GE_WHEN_NOW}, groups[(STEPS + 7) / 8] = {0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    static log_t          log;
    dgx_ge_anim_t         kind;

    kind_of(&kind, tcl, unit, procs, "CHANGES", names, STEPS,
            (test_kind_t){.initial     = parity_initial,
                          .params      = PARITY_PARAMS,
                          .rules       = rules,
                          .rule_count  = 1,
                          .groups      = groups,
                          .group_count = 1,
                          .events      = PARITY_EVENTS,
                          .event_of    = event_of,
                          .event_names = event_names});
    errors = 0;
    for (int i = 1; i < STEPS; i++) {
        dgx_ge_actor_t a;
        start_laden(&a, &kind, i);
        a.terrain = &ground;
        /* something for contact off and unwatch to take away */
        a.contact = true, a.contact_event = PARITY_EV_STOP;
        a.contacts[0].mask = 1, a.contacts[0].from = DGX_GE_TOUCH_BELOW, a.contacts[0].reach = 1, a.contacts[0].on = PARITY_EV_STOP, a.contacts[0].off = 0xFF;
        const uint32_t before = made_of(&a), in = state_of(&a);
        log.count = 0, log.answered = DGX_GE_ANIM_PARAM + 1;
        dgx_ge_actor_advance(&a, 0, write_down, &log);
        const bool first = log.count == 1 && log.messages[0].what == DGX_GE_ANIM_PARAM && log.messages[0].value == 1 && log.messages[0].state == in &&
                           made_of(&a) == before && a.script == 0 && a.image == 5 && a.due_ms == 100 && !a.holding;
        if (!first) fprintf(stderr, "%s: the step was made before the change was told: %d messages, script %s, picture %d\n", names[i], log.count, names[a.script], a.image);
        CHECK(first);
    }
    CHECK(errors == 0);
}

/* the numbers of the message being said are these */
static bool numbers_are(int32_t n0, int32_t n1, int32_t n2, int32_t n3)
{
    return dgx_ge_anim_said(0) == n0 && dgx_ge_anim_said(1) == n1 && dgx_ge_anim_said(2) == n2 && dgx_ge_anim_said(3) == n3;
}

/* params of the kinds of the test: steps, hurts */
static bool params_are(const dgx_ge_actor_t *a, int32_t steps, int32_t hurts)
{
    return a->params[0] == steps && a->params[1] == hurts && a->entered_params[0] == steps && a->entered_params[1] == hurts;
}

static void hear_tint(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    (void)actor, (void)at_ms;
    CHECK(what == DGX_GE_ANIM_TINT && value == 1 && numbers_are(10, 20, 0, 0));
    ++*(int *)ctx;
}

/* the appear of bears_other: its one is given hurts alone */
static void hear_other(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    dgx_ge_actor_t child;
    CHECK(what == DGX_GE_ANIM_APPEAR && value == PARITY_EV_STOP && numbers_are(1, 2, PARITY_KIND, 1));
    CHECK(make_child(&child, actor, at_ms) == 1 && params_are(&child, 2, 9));
    ++*(int *)ctx;
}

/* the message an actor says while others speak: its numbers and the params it gives, the same after each of them */
typedef struct {
    int32_t said[4], steps, hurts;
    int     heard;
} outer_t;

static void speak_inside(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    outer_t       *o = ctx;
    dgx_ge_actor_t other, child;
    int            tints = 0, others = 0;

    (void)value;
    if (what != DGX_GE_ANIM_APPEAR || o->heard++) return;
    CHECK(numbers_are(o->said[0], o->said[1], o->said[2], o->said[3]));
    dgx_ge_actor_start(&other, &says_kind, SAYS_DYES, 0, 0, at_ms);
    dgx_ge_actor_advance(&other, at_ms, hear_tint, &tints);
    CHECK(tints == 1);
    CHECK(numbers_are(o->said[0], o->said[1], o->said[2], o->said[3]));
    dgx_ge_actor_start(&other, &says_kind, SAYS_BEARS_OTHER, 0, 0, at_ms);
    dgx_ge_actor_advance(&other, at_ms, hear_other, &others);
    CHECK(others == 1);
    CHECK(numbers_are(o->said[0], o->said[1], o->said[2], o->said[3]));
    CHECK(make_child(&child, actor, at_ms) == 2 && params_are(&child, o->steps, o->hurts));
}

/*
 * The numbers of a message, and the params an appear gives, are those of the one being said again after another actor
 * has spoken inside its say. None are given past the say.
 */
static void said_restored(void)
{
    outer_t        o = {.said = {200, 55, PARITY_KIND, 0}, .steps = 5, .hurts = 6};
    dgx_ge_actor_t a, child;

    errors = 0;
    dgx_ge_actor_start(&a, &says_kind, SAYS_BEARS, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, speak_inside, &o);
    CHECK(o.heard == 1);
    CHECK(numbers_are(0, 0, 0, 0));
    dgx_ge_actor_start(&child, &walker, 0, 0, 0, 0);
    CHECK(dgx_ge_anim_said_params(&child) == 0 && params_are(&child, 2, 0));

    CHECK(errors == 0);
}

typedef struct {
    const dgx_ge_anim_t *kind; /* of the one that appears */
    int                  given;
    dgx_ge_actor_t       child;
} birth_t;

static void give_birth(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    birth_t *b = ctx;
    (void)actor, (void)value;
    if (what != DGX_GE_ANIM_APPEAR) return;
    dgx_ge_actor_start(&b->child, b->kind, 0, 0, 0, at_ms);
    b->given = dgx_ge_anim_said_params(&b->child);
}

static void bear_strange(void *arg)
{
    dgx_ge_actor_t a;
    dgx_ge_actor_start(&a, &says_kind, SAYS_BEARS_STRANGE, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, give_birth, arg);
    CHECK(!a.holding && a.image == 1);
}

/* a name that is no param of the kind that appears is passed by, the others given, the log told once */
static void unknown_param(void)
{
    birth_t b = {.kind = &walker};

    errors = 0;
    CHECK(log_lines_with(bear_strange, &b, "wings") == 1);
    CHECK(b.given == 2 && params_are(&b.child, 4, 6));
    CHECK(errors == 0);
}

/* the pack's number of each event the file of the class names, by the names: into event_of; how many */
static uint16_t events_of_file(const char *procs, uint8_t event_of[256])
{
    char     line[256], name[64];
    int      number;
    uint16_t count = 0;
    FILE    *f     = fopen(procs, "r");

    CHECK(f != NULL);
    while (f && fgets(line, sizeof line, f)) {
        if (sscanf(line, "enum %*s event %63s %d", name, &number) != 2 || number < 0 || number > 255) continue;
        int event = -1;
        for (int i = 0; i < PARITY_EVENTS; i++)
            if (!strcmp(parity_events[i], name)) event = i;
        CHECK(event >= 0);
        event_of[number] = (uint8_t)event;
        if (number >= count) count = (uint16_t)(number + 1);
    }
    if (f) fclose(f);
    return count;
}

int main(int argc, char **argv)
{
    static dgx_tcl_t        tcl;
    static dgx_tcl_unit_t   unit;
    static dgx_tcl_memory_t memory = DGX_TCL_MEMORY_HEAP(64 * 1024);
    static uint8_t          event_of[256];
    const dgx_tcl_config_t  config = {.memory = &memory, .error = on_error};
    size_t                  size;

    if (argc < 5) {
        fprintf(stderr, "usage: %s tcl_parity.dgxt tcl_parity.procs test.pack trace\n", argv[0]);
        return EXIT_FAILURE;
    }
    uint8_t *module = read_file(argv[1], &size);
    CHECK(module != NULL);
    if (!module) return EXIT_FAILURE;
    CHECK(dgx_tcl_init(&tcl, &config) == DGX_TCL_OK);
    CHECK(dgx_tcl_add_commands(&tcl, &dgx_ge_tcl_commands, NULL) == DGX_TCL_OK);
    CHECK(dgx_tcl_add_commands(&tcl, &dgx_ge_tcl_music_commands, NULL) == DGX_TCL_OK);
    CHECK(dgx_tcl_add_commands(&tcl, &dgx_ge_tcl_timer_commands, NULL) == DGX_TCL_OK);
    dgx_ge_game_vars = &store.vars, dgx_ge_dice = &store.dice;
    CHECK(dgx_ge_game_vars_link(&tcl, &store.vars, &game_desc));
    CHECK(dgx_tcl_load(&tcl, module, size, &unit) == DGX_TCL_OK);

    const fm_synth_output_t sound = {.ctx = &music_playing, .music_now = music_now};
    CHECK(dgx_ge_timers_init(&timers, 1, NULL, NULL));
    dgx_ge_timers_seen  = &timers;
    dgx_ge_expr_sound   = &sound;
    dgx_ge_expr_input   = &input;
    dgx_ge_expr_ask     = answer_to;
    dgx_ge_expr_ask_ctx = &input;

    size_t         tiles_size;
    uint8_t *const pack_data = read_file(argv[3], &size);
    CHECK(pack_data && dgx_ge_pack_open(&pack, pack_data, size));
    const uint8_t *const tiles_data = dgx_ge_pack_blob(&pack, TEST_BLOB_TILES, &tiles_size);
    CHECK(tiles_data && dgx_ge_tileset_open(&tiles, &pack, tiles_data, tiles_size));

    const uint16_t event_names = events_of_file(argv[2], event_of);
    /* the rules of keys: of each script the method of its name with keys_ before it, when there is one */
    static uint16_t keys[PARITY_SCRIPTS];
    int             with_keys = 0;
    for (int i = 0; i < PARITY_SCRIPTS; i++) {
        char name[64];
        snprintf(name, sizeof name, "keys_%s", parity_scripts[i]);
        const int number = method_number(argv[2], "PARITY", name);
        if (number >= 0) keys[i] = (uint16_t)(number + 1), with_keys++;
    }
    CHECK(with_keys == 4);
    kind_of(&walker, &tcl, &unit, argv[2], "PARITY", parity_scripts, PARITY_SCRIPTS,
            (test_kind_t){.initial     = parity_initial,
                          .param_names = parity_params,
                          .params      = PARITY_PARAMS,
                          .rules       = parity_rules,
                          .rule_count  = PARITY_RULES,
                          .groups      = parity_groups,
                          .group_count = PARITY_GROUPS,
                          .events      = PARITY_EVENTS,
                          .event_of    = event_of,
                          .event_names = event_names,
                          .keys        = keys,
                          .pockets     = PARITY_POCKETS,
                          .stack       = PARITY_STACK});
    CHECK(walker.pockets == PLACES && walker.stack == 3);
    walker.id = PARITY_KIND; /* a thing of a pocket is made of the kind of its number */
    stranger    = walker;
    stranger.id = PARITY_KIND + 1;
    /* numbered otherwise in the file, or a command that takes a number of the file for one of the pack passes unseen */
    CHECK(event_names == PARITY_EVENTS && event_of[0] != 0);
    trace_open(argv[4]);

    /* a stop between strides, from the middle of one; at once into a stride, and out of it; a hold until an event */
    SAME_ON("walk", 4000, {130, PARITY_EV_STOP}, {500, PARITY_EV_GO}, {760, PARITY_EV_HIT}, {1300, PARITY_EV_GO}, {1400, PARITY_EV_STOP},
            {1500, PARITY_EV_GO}, {2300, PARITY_EV_STOP}, {2305, PARITY_EV_HIT}, {2310, PARITY_EV_GO});
    /* rounds of turns and speeds; a stop at the end of one; a fall from the middle of another */
    SAME_ON("turned", 3000, {1000, PARITY_EV_STOP}, {1600, PARITY_EV_HIT}, {2500, PARITY_EV_GO});
    SAME_ON("turned", 1000, {105, PARITY_EV_HIT});

    /* a place between two points, on both sides of zero */
    SAME_ON("crosses", 1000);
    CHECK(changes[0] > 60 && ended_x < -150 && ended_y < -80);

    /* what the scripts say, over some rounds of each; then with the game answering it */
    SAME_ON("tints", 500, {330, PARITY_EV_HIT});
    SAME_ON("tells", 500, {330, PARITY_EV_HIT});
    SAME_ON("cells", 500, {330, PARITY_EV_HIT});
    SAME_ON("appears", 500, {330, PARITY_EV_HIT});
    SAME_ON("gifts", 500, {330, PARITY_EV_HIT});
    SAME_ON("kept", 500, {330, PARITY_EV_HIT});
    SAME_ON("timers", 500, {330, PARITY_EV_HIT});
    SAME_ON("musics", 500, {330, PARITY_EV_HIT});
    SAME_ON("leaves", 500, {330, PARITY_EV_HIT});
    ANSWERED_ON("tints", DGX_GE_ANIM_TINT);
    ANSWERED_ON("tells", DGX_GE_ANIM_TELL);
    ANSWERED_ON("cells", DGX_GE_ANIM_CELL, DGX_GE_ANIM_PRESS, DGX_GE_ANIM_CLEAR);
    ANSWERED_ON("appears", DGX_GE_ANIM_APPEAR);
    ANSWERED_ON("gifts", DGX_GE_ANIM_APPEAR);
    ANSWERED_ON("kept", DGX_GE_ANIM_VANISH);
    ANSWERED_ON("timers", DGX_GE_ANIM_TIMER_START, DGX_GE_ANIM_TIMER_STOP, DGX_GE_ANIM_TIMER_HOLD, DGX_GE_ANIM_TIMER_GO);
    ANSWERED_ON("musics", DGX_GE_ANIM_MUSIC, DGX_GE_ANIM_MUSIC_LEVEL);
    ANSWERED_ON("leaves", DGX_GE_ANIM_SIGNAL);

    /* what the scripts ask: each answer another one from moment to moment */
    SAME_ON("dice", 1100, {1090, PARITY_EV_HIT});
    CHECK(changes[0] > 90 && changes[1] > 80);
    SAME_ON("edges", 200);
    CHECK(changes[0] == 21 && changes[1] == 0); /* the second cast is below 0, always 0 */
    SAME_ON("asks", 500);
    CHECK(changes[0] > 50 && changes[1] > 50);
    SAME_ON("keys", 1000);
    CHECK(changes[0] > 100 && changes[1] > 100);
    SAME_ON("waits", 500);
    CHECK(changes[0] > 25 && changes[1] > 5);
    SAME_ON("bag", 200);
    CHECK(changes[0] == 2 && changes[1] == 1);
    /* hands: frames carried and let go; things out of the pockets, before there are any too, and till the last is gone */
    SAME_ON("hands", 500, {330, PARITY_EV_HIT});
    CHECK(told_of(DGX_GE_ANIM_RELEASE) == 12); /* four of each round of 100 ms */
    ANSWERED_ON("hands", DGX_GE_ANIM_RELEASE, DGX_GE_ANIM_PARAM);
    SAME_ON("draws", 1000);
    pockets_ms = 0;
    SAME_ON("draws", 1000);
    CHECK(drawn > 300 && flown > 100 && changes[0] > 3 && changes[1] > 3);
    CHECK(store.places[0].count == 0 && store.places[1].count == 0 && store.places[2].count == 2);
    SAME_ON("draws", 300, {80, PARITY_EV_HIT});
    ANSWERED_ON("draws", DGX_GE_ANIM_RELEASE);
    SAME_ON("shoots", 500);
    CHECK(store.places[2].count == 0 && told_of(DGX_GE_ANIM_SHOOT) == 7); /* so many as the pockets have */
    ANSWERED_ON("shoots", DGX_GE_ANIM_SHOOT);
    pockets_ms = UINT32_MAX;
    SAME_ON("shoots", 235);
    CHECK(told_of(DGX_GE_ANIM_SHOOT) == 16); /* without pockets every one: four a round of 60 */
    ANSWERED_ON("shoots", DGX_GE_ANIM_PARAM); /* the param before the shot: led away, none fired */
    pockets_ms = 100;
    SAME_ON("scores", 1000, {530, PARITY_EV_HIT});
    ANSWERED_ON("scores", DGX_GE_ANIM_SIGNAL, DGX_GE_ANIM_VAR);

    /* the hits that hold, over rounds of the script; then of another script, which has none */
    SAME_ON("strikes", 500);
    CHECK(struck == 69); /* 16 moments of each round of 24, and the 5 after four rounds */
    SAME_ON("strikes", 300, {130, PARITY_EV_HIT});
    CHECK(struck == 18);
    /* contacts: all their words, then the way over the ground, from the start and with the ground given on the way */
    SAME_ON("watches", 500);
    SAME_ON("touches", 5000);
    CHECK(!strcmp(ended, "fallen"));
    ground_ms = 200;
    SAME_ON("touches", 5000);
    CHECK(!strcmp(ended, "fallen"));
    SAME_ON("drops", 1000);
    ground_ms = 0;
    /* a change before a step that says nothing: told first, and answered at once the step is not made */
    pockets_ms = 0;
    SAME_ON("hurries", 500, {330, PARITY_EV_HIT});
    CHECK(told_of(DGX_GE_ANIM_PARAM) == 35); /* four each round of 40 ms, two of the ninth, and one of fallen */
    ANSWERED_ON("hurries", DGX_GE_ANIM_PARAM);
    CHECK(ended_x == 160 && ended_y == 100 && told_of(DGX_GE_ANIM_PARAM) == 2);
    ANSWERED_ON("hurries", DGX_GE_ANIM_VAR);
    CHECK(ended_x == 165 && ended_y == 100);
    SAME_ON("arms", 500);
    CHECK(drawn > 0);
    ANSWERED_ON("arms", DGX_GE_ANIM_PARAM);
    CHECK(drawn == 0 && store.places[0].count == 3);
    pockets_ms = 100;
    SAME_ON("holds", 200, {150, PARITY_EV_HIT});
    SAME_ON("holds", 200, {150, PARITY_EV_STOP});
    hand_in_step();
    /* paths by formulas, over rounds of the script, out of one by a fall and into another script on it; the steering */
    SAME_ON("paths", 2000);
    CHECK(on_paths > 280 && changes[0] > 5 && changes[1] > 5);
    SAME_ON("paths", 700, {165, PARITY_EV_HIT});
    SAME_ON("paths", 700, {65, PARITY_EV_STOP}, {400, PARITY_EV_HIT});
    CHECK(on_paths > 60);
    ANSWERED_ON("paths", DGX_GE_ANIM_PARAM);
    SAME_ON("steers", 1000);
    CHECK(on_paths > 5);
    SAME_ON("steers", 500, {125, PARITY_EV_HIT});
    ANSWERED_ON("steers", DGX_GE_ANIM_PARAM);
    wandered();
    /* the senses: twelve a round of 120 ms, two of them of nobody; with no ground to answer them, none */
    sensed_right();
    sensed = 0;
    SAME_ON("senses", 595);
    CHECK(sensed == 5 * 10 && changes[0] > 40 && changes[1] > 40);
    SAME_ON("senses", 400, {165, PARITY_EV_HIT});
    ANSWERED_ON("senses", DGX_GE_ANIM_PARAM);
    ground_ms = UINT32_MAX;
    sensed    = 0;
    SAME_ON("senses", 240);
    CHECK(sensed == 0);
    ground_ms = 0;
    played();
    control_in_step();
    rehearsed();
    nothing_to_ask();

    static const char *const says[] = {"told", "bears", "bears_other", "bears_strange", "dyes"};
    kind_of(&says_kind, &tcl, &unit, argv[2], "SAYS", says, SAYS_SCRIPTS,
            (test_kind_t){.initial     = parity_initial,
                          .param_names = parity_params,
                          .params      = PARITY_PARAMS,
                          .events      = PARITY_EVENTS,
                          .event_of    = event_of,
                          .event_names = event_names});
    event_to_another();
    out_of_range(&tcl, &unit, argv[2], event_of, event_names);
    changes_first(&tcl, &unit, argv[2], event_of, event_names);
    said_restored();
    unknown_param();

    trace_close();

    /* every script was run by some tape */
    for (int i = 0; i < PARITY_SCRIPTS; i++) {
        if (!visited[i]) fprintf(stderr, "no tape runs the script %s\n", parity_scripts[i]);
        CHECK(visited[i]);
    }
    dgx_tcl_deinit(&tcl);
    dgx_ge_timers_free(&timers);
    dgx_ge_collisions_destroy(&store.bodies);
    dgx_ge_tileset_close(&tiles);
    free(pack_data);
    free(module);
    CHECK_DONE();
}
