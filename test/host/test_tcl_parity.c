/*
 * The two machines of actors side by side: the scripts of parity.anim, assembled into a blob of DGAN, and the class
 * PARITY of tcl_parity.tcl, whose methods are the same scripts, on the same tapes of events. Every 5 ms the two actors
 * must be the same in all a game sees of them, and what they have told the game must be the same, with the params the
 * actors they make appear are given. Each machine has dice, variables of the game and pockets of its own, the same too,
 * and what is drawn out of the pockets lives beside its actor as long as the run; the buttons the scripts ask for, the
 * timers, the music and the answers of the game are one for both. Some scripts have rules of keys, the same on both, and
 * are played by them. Then what the logs do not show: messages said one inside another, words that are wrong, rehearsals.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_tcl.h"
#include "dgx_ge_actor_cmds.h"
#include "dgx_ge_music_cmds.h"
#include "dgx_ge_timer_cmds.h"
#include "dgx_ge_game.h"
#include "dgx_ge_input.h"
#include "dgx_ge_mask.h"
#include "dgx_ge_pack.h"
#include "dgx_ge_pockets.h"
#include "dgx_ge_tiles.h"
#include "dgx_ge_timers.h"
#include "tcl_game_desc.h"
#include "parity_anim.h"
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

static dgx_ge_anim_t code, tcl_kind; /* the kind of DGAN and the same of Tcl */
static dgx_ge_anim_t stranger, stranger_tcl; /* the same of another number in the pack */
static bool          visited[PARITY_SCRIPTS];
static int           changes[PARITY_PARAMS]; /* the moments of the last run at which a param was another than before */

/* what a machine changes of the game: its dice, its variables, its pockets and the things drawn out of them; and those its actors may sense */
enum { VARS = sizeof(tcl_game_t) / sizeof(int32_t), PLACES = 3, HERD = 5 };
typedef struct {
    uint32_t         dice;
    int32_t          values[VARS];
    dgx_ge_vars_t    vars;
    dgx_ge_kinds_t   kinds; /* the kind of the machine alone */
    dgx_ge_pocket_t  places[PLACES];
    dgx_ge_actor_t   hands[DGX_GE_ANIM_CARRIED];
    dgx_ge_pockets_t pockets;
    dgx_ge_actor_t   herd[HERD];
    dgx_ge_collisions_t *bodies;
} store_t;
#define STORE_OF(s, kind)                                           \
    {.vars    = {.values = s.values, .count = VARS},                \
     .kinds   = {.anims = &kind, .capacity = 1},                    \
     .pockets = {.kinds = &s.kinds, .places = s.places, .capacity = PLACES, .hands = s.hands, .hand_count = DGX_GE_ANIM_CARRIED}}
static store_t store = STORE_OF(store, code), store_tcl = STORE_OF(store_tcl, tcl_kind);

/* the machine that plays now has the game of its own */
static void play_in(store_t *s)
{
    dgx_ge_dice      = &s->dice;
    dgx_ge_game_vars = &s->vars;
}

static int script_number(const char *script)
{
    for (int i = 0; i < PARITY_SCRIPTS; i++)
        if (!strcmp(parity_scripts[i], script)) return i;
    CHECK(!"a script of parity.anim");
    return 0;
}

static void herd_begins(store_t *s, const dgx_ge_anim_t *kind, const dgx_ge_anim_t *other);

/* both games as they begin; the pockets: things that stand, two on their way with params of their own, some of a kind of shots */
static void stores_begin(void)
{
    static const int32_t  begin[VARS]    = {30, 40, 50};
    const dgx_ge_pocket_t places[PLACES] = {{.kind = PARITY_KIND, .count = 3},
                                            {.kind = PARITY_KIND, .script = (uint8_t)script_number("walk"), .count = 2, .params = {4, 5}},
                                            {.kind = 8, .count = 2}};
    store.dice = store_tcl.dice = 20261222;
    memcpy(store.values, begin, sizeof begin);
    memcpy(store_tcl.values, begin, sizeof begin);
    memcpy(store.places, places, sizeof places);
    memcpy(store_tcl.places, places, sizeof places);
    memset(store.hands, 0, sizeof store.hands);
    memset(store_tcl.hands, 0, sizeof store_tcl.hands);
    herd_begins(&store, &code, &stranger);
    herd_begins(&store_tcl, &tcl_kind, &stranger_tcl);
}

/* the rest of the game, which the scripts only ask, the same for both machines at a moment */
static dgx_ge_input_t  input;
static dgx_ge_timers_t timers;
static int             music_playing;
static uint32_t        pockets_ms = 100; /* from this moment on the two actors have pockets */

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
 * What the actors of a scene sense, round 160, 100: the bodies of the herd of their machine, and cells of 8 by 8 from
 * 120, 76, 12 across: a hedge no look goes through at 184, 100, and some others, grown 1, 2 or 3 (mod).
 */
enum { COLS = 12, ROWS = 6 };
static dgx_ge_pack_t    pack;
static dgx_ge_tileset_t tiles;
static uint16_t         cells[ROWS * COLS] = {[1 * COLS] = TEST_TILES_TILE_FLOOR, [3 * COLS + 6] = TEST_TILES_TILE_BLOCK, [3 * COLS + 8] = TEST_TILES_TILE_HEDGE,
                                              [3 * COLS + 9] = TEST_TILES_TILE_FLOOR, [5 * COLS + 1] = TEST_TILES_TILE_FLOOR};
static uint8_t          mods[ROWS * COLS] = {[1 * COLS] = 3, [3 * COLS + 6] = 1, [3 * COLS + 9] = 2, [5 * COLS + 1] = 1};
static dgx_ge_grid_t    field = {.tileset = &tiles, .cells = cells, .mods = mods, .cols = COLS, .rows = ROWS, .x = 120, .y = 76};
static int              sensed; /* how many senses of either machine have found one since this was last 0 */

static void herd_begins(store_t *s, const dgx_ge_anim_t *kind, const dgx_ge_anim_t *other)
{
    static const struct {
        int     x, y, script, image;
        int32_t steps, hurts;
    } them[HERD] = {{170, 100, 0, 1, 50, 1}, {140, 90, 1, 3, 300, 4}, {200, 100, 0, 1, -7, 5}, {163, 104, 0, 2, 6, 6}, {160, 160, 0, 4, 11, 9}};

    if (!s->bodies) s->bodies = dgx_ge_collisions_create(HERD, HERD);
    for (int i = 0; i < HERD; i++) {
        dgx_ge_actor_t     *a    = &s->herd[i];
        const dgx_ge_body_t body = {.pack = &pack, .image = TEST_IMG_ONE, .x = (int16_t)them[i].x, .y = (int16_t)them[i].y};
        dgx_ge_actor_start(a, i == 3 ? other : kind, them[i].script, them[i].x, them[i].y, 0);
        a->image = (int16_t)them[i].image, a->params[0] = them[i].steps, a->params[1] = them[i].hurts;
        if (i == 1) a->flip = true, a->turn = 1, a->vx = 896, a->vy = -7 * 256;
        dgx_ge_collisions_set(s->bodies, i, &body, (uint16_t)(i + 2), 1);
        dgx_ge_collisions_actor(s->bodies, i, a);
    }
}

static bool ground_sense(const dgx_ge_actor_t *actor, const dgx_ge_sense_t *query, dgx_ge_sensed_t *found, void *ctx)
{
    (void)ctx;
    const bool any = query->cells ? dgx_ge_sense_cells(&field, actor, query, found)
                                  : dgx_ge_sense_bodies((actor->anim->is_tcl ? &store_tcl : &store)->bodies, 1, actor, query, found);
    sensed += any;
    return any;
}

static int ground_sight(int x0, int y0, int x1, int y1, int radius, void *ctx)
{
    (void)ctx;
    return dgx_ge_grid_sight(&field, x0, y0, x1, y1, radius);
}

static const dgx_ge_terrain_t ground = {.touches = ground_touches, .sides = ground_sides, .sense = ground_sense, .sight = ground_sight};
static uint32_t               ground_ms; /* from this moment on the two actors have it */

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

/* how many numbers dgx_ge_anim_said has for a message; past them it answers what an earlier message left there */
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

/* a blob of DGAN whose one script says an appear of these numbers, dgx_ge_anim_said 0 to 3, and holds */
#define APPEAR_BYTES 40
static void appear_blob(uint8_t blob[APPEAR_BYTES], float x, float y, uint16_t kind, uint8_t left)
{
    static const uint8_t empty[APPEAR_BYTES] = {
        'D', 'G', 'A', 'N', 13, 0,  /* magic, version */
        1, 0, 0, 0, 0, 0,           /* scripts, events, params */
        18, 0, 0, 0, 0, 0, 0, 0,    /* the code's size, rules, pockets, stack, keys */
        0, 0,                       /* where the script starts */
        37, 0, 0, 0, 0,             /* appear: kind, event, left */
        5, 1, 0, 0, 0, 0,           /* x, an expression of one number */
        5, 1, 0, 0, 0, 0,           /* y */
        12,                         /* hold */
    };
    memcpy(blob, empty, sizeof empty);
    blob[23] = (uint8_t)kind;
    blob[24] = (uint8_t)(kind >> 8);
    blob[26] = left;
    memcpy(blob + 29, &x, sizeof x);
    memcpy(blob + 35, &y, sizeof y);
}

/*
 * The numbers of a message (dgx_ge_anim_said) stay after it, one array for every actor of either machine: a command
 * that said its message and forgot to set them would show those the other machine has just left. So numbers no script
 * says are left there, by an actor of DGAN that says an appear of them to nobody.
 */
static void spoil_numbers(void)
{
    static uint8_t       blob[APPEAR_BYTES];
    static dgx_ge_anim_t kind;
    dgx_ge_actor_t       a;

    if (!kind.base) {
        appear_blob(blob, -30001, -30002, 65533, 0xA5);
        CHECK(dgx_ge_anim_open(&kind, blob, sizeof blob));
    }
    dgx_ge_actor_start(&a, &kind, 0, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, NULL, NULL);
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
 * A message written into the log, with the numbers it has; none of them left for the next one, of either machine. An
 * appear makes an actor, which gets its params and is told its event: what that one says is written after.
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
    spoil_numbers();
    if (log->answered == (int)what + 1) dgx_ge_actor_event(actor, PARITY_EV_HIT, at_ms, write_down, log);
}

static bool of_change(const message_t *m)
{
    return m->what == DGX_GE_ANIM_PARAM || m->what == DGX_GE_ANIM_VAR;
}

/* two changes told with no step between them */
static bool of_one_run(const message_t *x, const message_t *y)
{
    return of_change(x) && of_change(y) && x->at_ms == y->at_ms && x->state == y->state;
}

static int message_order(const void *x, const void *y)
{
    const message_t *a = x, *b = y;
    if (a->at_ms != b->at_ms) return a->at_ms < b->at_ms ? -1 : 1;
    return a->what != b->what ? a->what - b->what : a->value - b->value;
}

/*
 * The log as the two machines must agree on it. DGAN tells of a param or a variable of the game at once, at every
 * write; Tcl before the next step of the script is made or as it stops, the params by their numbers, then the variables
 * by theirs, each once however often it was written. So where changes of these are told one after another, with no step
 * of the actor between them (at one moment, the actor in one state), they may come in any order and any number of times:
 * they are put in order, each kept once. Nothing else is allowed for: a change told after what another step did, or on
 * the other side of another message, at another moment, or by one machine alone, and any other message out of its place,
 * is a difference.
 */
static void settle(log_t *log)
{
    int kept = 0;
    for (int i = 0, end; i < log->count; i = end) {
        for (end = i + 1; end < log->count && of_one_run(&log->messages[i], &log->messages[end]);) ++end;
        qsort(log->messages + i, (size_t)(end - i), sizeof log->messages[0], message_order);
        for (int k = i; k < end; k++)
            if (k == i || message_order(&log->messages[k], &log->messages[kept - 1])) log->messages[kept++] = log->messages[k];
    }
    log->count = kept;
}

static bool messages_differ(const message_t *x, const message_t *y)
{
    return x->what != y->what || x->value != y->value || x->at_ms != y->at_ms || x->state != y->state || memcmp(x->said, y->said, sizeof x->said) || x->given != y->given ||
           memcmp(x->params, y->params, sizeof x->params) || memcmp(x->entered, y->entered, sizeof x->entered);
}

/* where two settled logs first differ, -1 nowhere */
static int logs_differ(const log_t *a, const log_t *b)
{
    for (int i = 0; i < a->count || i < b->count; i++)
        if (i >= a->count || i >= b->count || messages_differ(&a->messages[i], &b->messages[i])) return i;
    return -1;
}

static void print_message(const char *whose, const log_t *log, int i)
{
    if (i >= log->count) fprintf(stderr, "    %s: nothing\n", whose);
    else {
        const message_t *m = &log->messages[i];
        fprintf(stderr, "    %s: what %d value %d at %u in state %08x, said %d %d %d %d\n", whose, m->what, m->value, m->at_ms, m->state, (int)m->said[0], (int)m->said[1], (int)m->said[2], (int)m->said[3]);
        if (m->what != DGX_GE_ANIM_APPEAR) return;
        fprintf(stderr, "        given %d params:", m->given);
        for (int k = 0; k < PARITY_PARAMS; k++) fprintf(stderr, " %s %d (entered %d)", parity_params[k], (int)m->params[k], (int)m->entered[k]);
        fprintf(stderr, "\n");
    }
}

/* 1 when a field of the two actors differs, printed then when it is to be */
static int field_differs(const char *script, uint32_t t, const char *field, long a, long b, bool print)
{
    if (a == b) return 0;
    if (print) fprintf(stderr, "%s at %u: %s %ld of DGAN, %ld of Tcl\n", script, t, field, a, b);
    return 1;
}

static const char  *ended;      /* the script the last run came to */
static const log_t *last_heard; /* what the actor of Tcl told in the last run */
static int         ended_x, ended_y; /* where the actor of Tcl was then */
static int         drawn, flown; /* the things looked at in the last run, a moment each: all, and those let go that fly */
static int         on_paths; /* the moments of the last run at which both went by a formula */
static int         struck; /* the moments of the last run at which some mask did something to another */

/* how many pairs of masks do not do the same when they meet, or one of them something and the other nothing */
static int hits_differ(const char *script, uint32_t t, const dgx_ge_actor_t *a, const dgx_ge_actor_t *b, bool print)
{
    int  n   = 0;
    bool any = false;
    for (int mask = 0; mask < 16; mask++)
        for (int on = 0; on < 16; on++) {
            dgx_ge_hit_t x = {0}, y = {0};
            const bool   hits = dgx_ge_actor_hit(a, mask, on, &x), hits_tcl = dgx_ge_actor_hit(b, mask, on, &y);
            any |= hits;
            if (hits == hits_tcl && x.mask == y.mask && x.on == y.on && x.damage == y.damage && x.event == y.event && x.recoil == y.recoil) continue;
            if (print && !n)
                fprintf(stderr, "%s at %u: mask %d on %d: %d (on %x damage %d event %d recoil %d) of DGAN, %d (on %x damage %d event %d recoil %d) of Tcl\n",
                        script, t, mask, on, hits, x.on, x.damage, x.event, x.recoil, hits_tcl, y.on, y.damage, y.event, y.recoil);
            n++;
        }
    struck += any;
    return n;
}

/* which of the things of a machine this one is, -1 none of them */
static int thing_of(const store_t *s, const dgx_ge_actor_t *thing)
{
    for (int i = 0; i < DGX_GE_ANIM_CARRIED; i++)
        if (thing == &s->hands[i]) return i;
    return -1;
}

/* how many of the fields a game sees in an actor differ */
static int actors_differ(const char *script, uint32_t t, const dgx_ge_actor_t *a, const dgx_ge_actor_t *b, bool print)
{
    int n = 0;
#define SAME(field) (n += field_differs(script, t, #field, (long)a->field, (long)b->field, print))
    SAME(image), SAME(image_dx), SAME(image_dy);
    SAME(x), SAME(y), SAME(vx), SAME(vy), SAME(ax), SAME(ay);
    SAME(flip), SAME(turn);
    SAME(masks);
    SAME(script), SAME(holding), SAME(keep), SAME(due_ms);
    for (int i = 0; i < PARITY_PARAMS; i++) n += field_differs(script, t, parity_params[i], a->params[i], b->params[i], print);
    SAME(entered_ms), SAME(entered_x), SAME(entered_y);
    SAME(contact), SAME(contact_event), SAME(touching), SAME(looked_ms);
    for (int i = 0; i < DGX_GE_ANIM_CONTACTS; i++) {
        SAME(contacts[i].mask), SAME(contacts[i].from), SAME(contacts[i].reach), SAME(contacts[i].on), SAME(contacts[i].off);
        SAME(contacts[i].was), SAME(contacts[i].first);
    }
    for (int i = 0; i < DGX_GE_ANIM_CARRIED; i++) SAME(carried[i]), SAME(carried_at[i]);
    SAME(released.image), SAME(released.vx), SAME(released.vy);
    SAME(shot.kind), SAME(shot.vx), SAME(shot.vy);
    SAME(amount), SAME(held_at);
    n += field_differs(script, t, "a path goes", a->path != 0, b->path != 0, print);
    if (a->path && b->path) {
        SAME(path_orient), SAME(path_ms), SAME(path_x), SAME(path_y);
        on_paths++;
    }
    /* where it was a little before this moment, and where it will be a little after it */
    for (int off = -3; off <= 3; off += 6) {
        int32_t s[4], s_tcl[4];
        dgx_ge_actor_state_at(a, t + off, &s[0], &s[1], &s[2], &s[3]);
        dgx_ge_actor_state_at(b, t + off, &s_tcl[0], &s_tcl[1], &s_tcl[2], &s_tcl[3]);
        for (int i = 0; i < 4; i++) n += field_differs(script, t + off, "a state asked for", s[i], s_tcl[i], print);
    }
#undef SAME
    n += field_differs(script, t, "held by another", a->holder != NULL, b->holder != NULL, print);
    for (int i = 0; i < DGX_GE_ANIM_CARRIED; i++) n += field_differs(script, t, "what a hand holds", thing_of(&store, a->items[i]), thing_of(&store_tcl, b->items[i]), print);
    return n + hits_differ(script, t, a, b, print);
}

/* how many of the things a script changes of the game differ */
static int stores_differ(const char *script, uint32_t t, bool print)
{
    static const char *const names[] = {"score", "lives", "light"};
    int                      n       = field_differs(script, t, "the dice", store.dice, store_tcl.dice, print);
    for (int i = 0; i < VARS; i++) n += field_differs(script, t, names[i], store.values[i], store_tcl.values[i], print);
    for (int i = 0; i < PLACES; i++) {
        const dgx_ge_pocket_t *a = &store.places[i], *b = &store_tcl.places[i];
        n += field_differs(script, t, "the count of a pocket", a->count, b->count, print);
        n += field_differs(script, t, "the kind of a pocket", a->kind, b->kind, print) + field_differs(script, t, "the script of a pocket", a->script, b->script, print);
        for (int k = 0; k < DGX_GE_POCKET_PARAMS; k++) n += field_differs(script, t, "a param of a pocket", a->params[k], b->params[k], print);
    }
    for (int i = 0; i < DGX_GE_ANIM_CARRIED; i++) {
        const dgx_ge_actor_t *a = &store.hands[i], *b = &store_tcl.hands[i];
        n += field_differs(script, t, "a thing was drawn", a->anim != NULL, b->anim != NULL, print);
        if (!a->anim || !b->anim) continue;
        n += field_differs(script, t, "the picture a thing is held by", dgx_ge_held_image(a), dgx_ge_held_image(b), print);
        n += actors_differ("a thing drawn", t, a, b, print);
        drawn++, flown += !a->holder && (a->vx || a->vy);
    }
    return n;
}

/* the things a machine has drawn moved on, in a hand and after they are let go */
static void things_advance(store_t *s, uint32_t t, log_t *log)
{
    for (int i = 0; i < DGX_GE_ANIM_CARRIED; i++)
        if (s->hands[i].anim) dgx_ge_actor_advance(&s->hands[i], t, write_down, log);
}

/*
 * The buttons of a player for the rules of keys, one after another, PRESS_MS each: those held, and whether a finger is on the
 * display. Each machine has an input of its own, since the rules mark in it the buttons they have used.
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

/* the rules of keys of both looked at, before they are moved on to the tick */
static void control(const char *script, uint32_t t, dgx_ge_actor_t *a, dgx_ge_actor_t *b, dgx_ge_input_t in[2], log_t *heard, log_t *heard_tcl)
{
    press_at(&in[0], t);
    press_at(&in[1], t);
    play_in(&store);
    const bool took = dgx_ge_actor_control(a, &in[0], t, write_down, heard);
    play_in(&store_tcl);
    const bool took_tcl = dgx_ge_actor_control(b, &in[1], t, write_down, heard_tcl);
    if (took != took_tcl || in[0].used != in[1].used)
        fprintf(stderr, "%s at %u: took %d, used %x of DGAN, %d, %x of Tcl\n", script, t, took, in[0].used, took_tcl, in[1].used);
    CHECK(took == took_tcl && in[0].used == in[1].used && dgx_ge_expr_input == &input);
    uses += in[0].used != 0, takes += took;
}

/*
 * Two actors, one of each machine, from the start of the script on: both sent the events of the tape at their moments
 * and moved on by 5 ms at a time to until_ms, the same at each of those moments, with the dice and the variables of
 * their games, and by what they have told the game, which answers the messages of a kind (answered: what + 1, 0 none)
 * with a hit at once. Both have pockets from pockets_ms on, and the ground from ground_ms on; each is two things in one
 * (a stack), and what it draws out of its pockets goes on after it. While somebody presses buttons (pressed), the rules of
 * keys are looked at before each move.
 */
static void same(const char *script, const step_t *tape, int n, uint32_t until_ms, int answered)
{
    static log_t   heard, heard_tcl;
    dgx_ge_actor_t a, b;
    dgx_ge_input_t in[2]  = {0};
    const int      first  = script_number(script);
    int            differ = 0, sent = 0;

    uses = takes = 0;
    errors = heard.count = heard_tcl.count = struck = drawn = flown = on_paths = 0;
    heard.answered = heard_tcl.answered = answered;
    spoil_numbers();
    stores_begin();
    memset(changes, 0, sizeof changes);
    dgx_ge_actor_start(&a, &code, first, 160, 100, 0);
    dgx_ge_actor_start(&b, &tcl_kind, first, 160, 100, 0);
    a.amount = b.amount = 2;
    for (uint32_t t = 0; t <= until_ms; t += EVERY_MS) {
        int32_t was[PARITY_PARAMS];
        memcpy(was, a.params, sizeof was);
        world_at(t);
        if (t == pockets_ms) a.pockets = &store.pockets, b.pockets = &store_tcl.pockets;
        if (t == ground_ms) a.terrain = b.terrain = &ground;
        for (; sent < n && tape[sent].ms == t; sent++) {
            play_in(&store);
            const bool taken = dgx_ge_actor_event(&a, tape[sent].event, t, write_down, &heard);
            play_in(&store_tcl);
            CHECK(dgx_ge_actor_event(&b, tape[sent].event, t, write_down, &heard_tcl) == taken);
        }
        if (pressed) control(script, t, &a, &b, in, &heard, &heard_tcl);
        play_in(&store);
        dgx_ge_actor_advance(&a, t, write_down, &heard);
        things_advance(&store, t, &heard);
        play_in(&store_tcl);
        dgx_ge_actor_advance(&b, t, write_down, &heard_tcl);
        things_advance(&store_tcl, t, &heard_tcl);
        if (actors_differ(script, t, &a, &b, differ < 3) + stores_differ(script, t, differ < 3)) differ++;
        for (int i = 0; i < PARITY_PARAMS; i++) changes[i] += a.params[i] != was[i];
        visited[a.script] = true;
    }
    ended      = parity_scripts[a.script];
    ended_x    = dgx_ge_actor_x(&b), ended_y = dgx_ge_actor_y(&b);
    last_heard = &heard_tcl;
    CHECK(differ == 0);
    CHECK(sent == n); /* a moment of the tape out of order, or past the end, or no multiple of 5 ms, is never sent */
    settle(&heard);
    settle(&heard_tcl);
    const int at = logs_differ(&heard, &heard_tcl);
    if (at >= 0) {
        fprintf(stderr, "%s: message %d differs\n", script, at);
        print_message("DGAN", &heard, at);
        print_message("Tcl", &heard_tcl, at);
    }
    CHECK(at < 0);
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

/*
 * Every script rehearsed by both machines, by 5 ms at a time, with pockets: the same actors, dice and things at each
 * moment, and the variables of the game as they were.
 */
static void rehearsed(void)
{
    errors = 0;
    for (int i = 0; i < PARITY_SCRIPTS; i++) {
        dgx_ge_actor_t a, b;
        int            differ = 0;

        stores_begin();
        dgx_ge_actor_start(&a, &code, i, 160, 100, 0);
        dgx_ge_actor_start(&b, &tcl_kind, i, 160, 100, 0);
        a.terrain = b.terrain = &ground;
        a.pockets = &store.pockets, b.pockets = &store_tcl.pockets;
        for (uint32_t t = 0; t <= 400; t += EVERY_MS) {
            world_at(t);
            play_in(&store);
            dgx_ge_actor_rehearse(&a, t);
            play_in(&store_tcl);
            dgx_ge_actor_rehearse(&b, t);
            if (actors_differ(parity_scripts[i], t, &a, &b, differ < 3) + stores_differ(parity_scripts[i], t, differ < 3)) differ++;
            CHECK(store_tcl.values[0] == 30 && store_tcl.values[1] == 40 && store_tcl.values[2] == 50);
        }
        CHECK(differ == 0);
        CHECK(a.image >= 0 && (a.holding || a.due_ms > 400)); /* it has stepped all the way */
    }
    CHECK(errors == 0);
}

/*
 * Fifty steps of steer wander on the same dice: the same angles and velocities. The code tells of the angle before it sets
 * the velocity, the script of Tcl writes the angle steer answers after it, so the states the changes are told in are
 * not compared.
 */
static void wandered(void)
{
    static log_t   heard, heard_tcl;
    dgx_ge_actor_t a, b;
    int            differ = 0, turned = 0, ahead = 0, back = 0;

    errors = heard.count = heard_tcl.count = heard.answered = heard_tcl.answered = 0;
    stores_begin();
    dgx_ge_actor_start(&a, &code, script_number("wanders"), 160, 100, 0);
    dgx_ge_actor_start(&b, &tcl_kind, script_number("wanders"), 160, 100, 0);
    for (uint32_t t = 0; t < 500; t += 10) {
        const int32_t  was  = b.params[0];
        const uint32_t dice = store_tcl.dice;
        play_in(&store);
        dgx_ge_actor_advance(&a, t, write_down, &heard);
        play_in(&store_tcl);
        dgx_ge_actor_advance(&b, t, write_down, &heard_tcl);
        if (actors_differ("wanders", t, &a, &b, differ < 3) + stores_differ("wanders", t, differ < 3)) differ++;
        CHECK(b.params[0] >= -180 && b.params[0] < 180 && store_tcl.dice != dice);
        turned += b.params[0] != was, ahead += b.params[0] > 90, back += b.params[0] < -90;
    }
    for (int i = 0; i < heard.count; i++) heard.messages[i].state = 0;
    for (int i = 0; i < heard_tcl.count; i++) heard_tcl.messages[i].state = 0;
    settle(&heard);
    settle(&heard_tcl);
    CHECK(differ == 0 && turned == 50 && ahead > 3 && back > 3);
    CHECK(heard.count == 50 && logs_differ(&heard, &heard_tcl) == -1);
    CHECK(errors == 0);
    visited[a.script] = true;
}

/* the params the senses of the script leave, one after another: those of the one meant to be found */
static void sensed_right(void)
{
    static const int32_t found[][2] = {{22, -20}, {3, 4}, {5, 3}, {40, -7}, {60, 15}, {10, 20}, {700, -350}, {36, -4}, {36, 12}, {13, 11}, {13, -1}, {-1, 0}};
    dgx_ge_actor_t       a;

    stores_begin();
    play_in(&store_tcl);
    dgx_ge_actor_start(&a, &tcl_kind, script_number("senses"), 160, 100, 0);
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
 * A hero by the buttons, on the rules of keys of both machines: the same events, buttons used and signals, and the lines that
 * go on after an event read the actor where it has led. Then the game answers the signals with an event of its own.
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
    static log_t   heard, heard_tcl;
    dgx_ge_actor_t a, b;

    errors = heard.count = heard_tcl.count = 0;
    stores_begin();
    world_at(0);
    play_in(&store);
    dgx_ge_actor_start(&a, &code, script_number("leaps"), 160, 100, 0);
    dgx_ge_actor_advance(&a, 0, control_in_say, &heard);
    play_in(&store_tcl);
    dgx_ge_actor_start(&b, &tcl_kind, script_number("leaps"), 160, 100, 0);
    dgx_ge_actor_advance(&b, 0, control_in_say, &heard_tcl);
    CHECK(actors_differ("leaps", 0, &a, &b, true) + stores_differ("leaps", 0, true) == 0);
    settle(&heard);
    settle(&heard_tcl);
    CHECK(logs_differ(&heard, &heard_tcl) == -1 && errors == 0);
    /* by way of ducks, whose picture was not shown, to ready; nothing of the leap past its signal is made */
    CHECK(!strcmp(parity_scripts[b.script], "ready") && b.image == 2 && dgx_ge_actor_x(&b) == 160 && b.due_ms == 40 && !b.now[0]);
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
 * is itself. On one machine; the actor that holds is left in *a, what is told in log.
 */
static void drawn_in_step(store_t *s, const dgx_ge_anim_t *kind, bool stows, bool spare, dgx_ge_actor_t *a, log_t *log)
{
    dgx_ge_actor_t *const pot = &s->hands[0], *const other = &s->hands[1];

    play_in(s);
    memset(s->places, 0, sizeof s->places);
    s->places[0] = (dgx_ge_pocket_t){.kind = PARITY_KIND, .script = (uint8_t)script_number("strikes"), .count = 1, .params = {4, 5}};
    dgx_ge_actor_start(a, kind, script_number("holds"), 160, 100, 0);
    a->pockets = &s->pockets;
    dgx_ge_actor_advance(a, 0, to_holder, log);
    dgx_ge_actor_start(pot, kind, script_number(stows ? "stowed" : "thrown"), 170, 90, 0);
    CHECK(dgx_ge_actor_hold(a, 4, pot));
    if (!spare) {
        dgx_ge_actor_start(other, kind, script_number("stand"), 150, 90, 0);
        CHECK(dgx_ge_actor_hold(a, 0, other));
    }
    dgx_ge_actor_advance(pot, 0, to_holder, log);

    visited[a->script] = visited[pot->script] = true;
    CHECK(!strcmp(parity_scripts[a->script], stows ? "stows" : "throws") && a->image == (stows ? 2 : 3) && a->due_ms == 1000 && !a->holding);
    /* the thing, its step made to the end */
    CHECK(pot->script == script_number(stows ? "stowed" : "thrown") && pot->image == 4 && dgx_ge_actor_x(pot) == 220 && dgx_ge_actor_y(pot) == 90);
    CHECK(!pot->holder && !pot->holding && pot->due_ms == 1000 && pot->params[0] == 2 && pot->vx == (stows ? 0 : 10 * 256));
    CHECK(dgx_ge_pockets_count(&s->pockets, PARITY_KIND) == (spare ? 0 : 1) + (stows ? 1 : 0));
    if (spare) {
        CHECK(dgx_ge_actor_held(a, 4) == other && other->script == script_number("strikes") && other->image == 1 && other->masks == 5);
        CHECK(other->params[0] == 4 && other->params[1] == 5 && dgx_ge_actor_x(other) == 160 && other->due_ms == 20 && !other->holding);
    } else {
        CHECK(!dgx_ge_actor_held(a, 4) && dgx_ge_actor_held(a, 0) == other && s->places[0].count == 1);
        /* the step over, its place is free again */
        CHECK(dgx_ge_pockets_draw(a, 4, PARITY_KIND, 10) && dgx_ge_actor_held(a, 4) == pot && pot->script == script_number("strikes") && pot->masks == 5);
    }
}

static void hand_in_step(void)
{
    static log_t heard, heard_tcl;

    errors = 0;
    for (int way = 0; way < 4; way++) {
        const bool     stows = way & 1, spare = way & 2;
        dgx_ge_actor_t a, b;

        stores_begin();
        heard.count = heard_tcl.count = 0;
        drawn_in_step(&store, &code, stows, spare, &a, &heard);
        drawn_in_step(&store_tcl, &tcl_kind, stows, spare, &b, &heard_tcl);
        CHECK(actors_differ(parity_scripts[a.script], 0, &a, &b, true) + stores_differ(parity_scripts[a.script], 0, true) == 0);
        settle(&heard);
        settle(&heard_tcl);
        CHECK(heard.count == (stows ? 1 : 2) && logs_differ(&heard, &heard_tcl) == -1);
    }
    CHECK(errors == 0);
}

static log_t log_of(int n, const message_t *messages)
{
    log_t log = {.count = n};
    memcpy(log.messages, messages, (size_t)n * sizeof messages[0]);
    settle(&log);
    return log;
}
#define LOG(...) log_of((int)(sizeof((message_t[]){__VA_ARGS__}) / sizeof(message_t)), (message_t[]){__VA_ARGS__})
#define PARAM(number, ms) {.what = DGX_GE_ANIM_PARAM, .value = number, .at_ms = ms}
#define VAR(number, ms) {.what = DGX_GE_ANIM_VAR, .value = number, .at_ms = ms}
#define SIGNAL(number, ms) {.what = DGX_GE_ANIM_SIGNAL, .value = number, .at_ms = ms}

/* what the comparison of the logs lets pass, and what it does not */
static void logs_compared(void)
{
    const log_t log = LOG(PARAM(1, 0), PARAM(0, 0), PARAM(1, 0), SIGNAL(4, 0), PARAM(0, 100), SIGNAL(4, 100), SIGNAL(5, 100));
    const log_t by_number = LOG(PARAM(0, 0), PARAM(1, 0), SIGNAL(4, 0), PARAM(0, 100), SIGNAL(4, 100), SIGNAL(5, 100));
    CHECK(logs_differ(&log, &by_number) == -1);
    /* a step between two changes: each told on its own side of it, the one after it not before, nor the one before it after */
#define PARAM_IN(number, in) {.what = DGX_GE_ANIM_PARAM, .value = number, .state = in}
    const log_t moved = LOG(PARAM_IN(1, 1), PARAM_IN(0, 1), PARAM_IN(1, 2), SIGNAL(4, 0)), moved_by_number = LOG(PARAM_IN(0, 1), PARAM_IN(1, 1), PARAM_IN(1, 2), SIGNAL(4, 0));
    CHECK(moved.count == 4 && logs_differ(&moved, &moved_by_number) == -1);
    const log_t moved_first = LOG(PARAM_IN(0, 2), PARAM_IN(1, 2), SIGNAL(4, 0)), moved_last = LOG(PARAM_IN(0, 1), PARAM_IN(1, 1), PARAM_IN(1, 1), SIGNAL(4, 0));
    CHECK(logs_differ(&moved, &moved_first) == 0 && logs_differ(&moved, &moved_last) == 2);
    const log_t past_signal = LOG(PARAM(0, 0), SIGNAL(4, 0), PARAM(1, 0), PARAM(0, 100), SIGNAL(4, 100), SIGNAL(5, 100));
    CHECK(logs_differ(&log, &past_signal) == 1);
    const log_t not_told = LOG(PARAM(0, 0), PARAM(1, 0), SIGNAL(4, 0), SIGNAL(4, 100), SIGNAL(5, 100));
    CHECK(logs_differ(&log, &not_told) == 3);
    const log_t later = LOG(PARAM(0, 0), PARAM(1, 0), SIGNAL(4, 0), PARAM(0, 95), SIGNAL(4, 100), SIGNAL(5, 100));
    CHECK(logs_differ(&log, &later) == 3);
    const log_t signals_turned = LOG(PARAM(0, 0), PARAM(1, 0), SIGNAL(4, 0), PARAM(0, 100), SIGNAL(5, 100), SIGNAL(4, 100));
    CHECK(logs_differ(&log, &signals_turned) == 4);
    const log_t shorter = LOG(PARAM(0, 0), PARAM(1, 0), SIGNAL(4, 0), PARAM(0, 100), SIGNAL(4, 100));
    CHECK(logs_differ(&log, &shorter) == 5 && logs_differ(&shorter, &log) == 5);
    const log_t vars = LOG(VAR(1, 0), PARAM(1, 0), VAR(0, 0), VAR(1, 0), SIGNAL(4, 0), VAR(1, 100));
    const log_t vars_by_number = LOG(PARAM(1, 0), VAR(0, 0), VAR(1, 0), SIGNAL(4, 0), VAR(1, 100));
    CHECK(logs_differ(&vars, &vars_by_number) == -1);
    const log_t var_past_signal = LOG(PARAM(1, 0), VAR(0, 0), SIGNAL(4, 0), VAR(1, 0), VAR(1, 100));
    CHECK(logs_differ(&vars, &var_past_signal) == 2);
    const log_t var_not_told = LOG(PARAM(1, 0), VAR(1, 0), SIGNAL(4, 0), VAR(1, 100));
    CHECK(logs_differ(&vars, &var_not_told) == 1);
    const log_t var_for_param = LOG(VAR(0, 0), VAR(1, 0), SIGNAL(4, 0), VAR(1, 100));
    CHECK(logs_differ(&vars, &var_for_param) == 0);
    const log_t var_later = LOG(PARAM(1, 0), VAR(0, 0), VAR(1, 0), SIGNAL(4, 0), VAR(1, 105));
    CHECK(logs_differ(&vars, &var_later) == 4);
    const message_t appear = {.what = DGX_GE_ANIM_APPEAR, .given = 1, .params = {3}, .entered = {3}};
    message_t       other[3] = {appear, appear, appear};
    other[0].given = 0, other[1].params[1] = 1, other[2].entered[0] = 2;
    const log_t given = LOG(appear);
    for (int i = 0; i < 3; i++) {
        const log_t given_other = LOG(other[i]);
        CHECK(logs_differ(&given, &given_other) == 0);
    }
}

/* a message said without setting its numbers is told from the same one with them, by each of them; one that has none is not */
static void stale_numbers(void)
{
    static log_t   set, stale;
    uint8_t        blob[APPEAR_BYTES];
    dgx_ge_anim_t  kind;
    dgx_ge_actor_t a;

    appear_blob(blob, 200, 55, 7, 1);
    CHECK(dgx_ge_anim_open(&kind, blob, sizeof blob));
    dgx_ge_actor_start(&a, &kind, 0, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, write_down, &set);
    CHECK(set.count == 1 && set.messages[0].what == DGX_GE_ANIM_APPEAR);
    CHECK(set.messages[0].said[0] == 200 && set.messages[0].said[1] == 55 && set.messages[0].said[2] == 7 && set.messages[0].said[3] == 1);
    write_down(&a, DGX_GE_ANIM_APPEAR, 0, 0, &stale);
    CHECK(logs_differ(&set, &stale) == 0);
    for (int i = 0; i < 4; i++) CHECK(stale.messages[0].said[i] != set.messages[0].said[i]);

    set.count = stale.count = 0;
    write_down(&a, DGX_GE_ANIM_SIGNAL, 1, 0, &set);
    dgx_ge_actor_start(&a, &kind, 0, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, NULL, NULL); /* other numbers left before the second signal */
    write_down(&a, DGX_GE_ANIM_SIGNAL, 1, 0, &stale);
    CHECK(logs_differ(&set, &stale) == -1);
}

/* a game that has given nothing to ask: no function, dice, buttons, timers, music */
static void nothing_to_ask(void)
{
    const dgx_ge_timers_t *const seen  = dgx_ge_timers_seen;
    const dgx_ge_sound_t *const  sound = dgx_ge_expr_sound;
    static const char *const     asking[] = {"dice", "edges", "asks", "keys", "waits", "bag", "wanders", "senses"};

    dgx_ge_timers_seen = NULL, dgx_ge_expr_sound = NULL, dgx_ge_expr_input = NULL, dgx_ge_expr_ask = NULL;
    errors = 0;
    for (int i = 0; i < (int)(sizeof asking / sizeof asking[0]); i++) {
        dgx_ge_actor_t a, b;
        int            script = 0, differ = 0;
        while (strcmp(parity_scripts[script], asking[i])) script++;
        dgx_ge_actor_start(&a, &code, script, 0, 0, 0);
        dgx_ge_actor_start(&b, &tcl_kind, script, 0, 0, 0);
        dgx_ge_dice = NULL;
        for (uint32_t t = 0; t <= 100; t += EVERY_MS) {
            dgx_ge_actor_advance(&a, t, NULL, NULL);
            dgx_ge_actor_advance(&b, t, NULL, NULL);
            differ += actors_differ(asking[i], t, &a, &b, !differ);
        }
        CHECK(differ == 0);
    }
    CHECK(errors == 0);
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

/* an actor of a kind of Tcl in one of its scripts, with the pockets of its machine as they begin and one of the things there in its hand (4) */
static void start_laden(dgx_ge_actor_t *a, const dgx_ge_anim_t *kind, int script)
{
    stores_begin();
    dgx_ge_actor_start(a, kind, script, 0, 0, 0);
    a->pockets = &store_tcl.pockets;
    CHECK(dgx_ge_pockets_draw(a, 4, PARITY_KIND, 0));
}

/* one so started has done nothing with its masks, contacts, hands and pockets */
static bool untouched(const dgx_ge_actor_t *a)
{
    const dgx_ge_actor_t  *thing = &store_tcl.hands[0];
    const dgx_ge_pocket_t *p     = store_tcl.places;
    return a->masks == 0 && !a->contact && a->contacts[0].mask == 0xFF && a->contacts[1].mask == 0xFF && a->items[0] == thing && thing->holder == a &&
           a->carried[0] == -1 && a->carried_at[0] == 4 && !a->items[1] && a->carried[1] == -1 && a->released.image == -1 && a->shot.kind == 0 &&
           a->shot.vx == 0 && thing->image == 1 && thing->vx == 0 && !store_tcl.hands[1].anim && p[0].count == 2 && p[1].count == 2 && p[2].count == 2;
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
    static dgx_tcl_proc_t methods[WORDS];
    static log_t          log;
    dgx_ge_anim_t         kind;

    kind_of(&kind, tcl, unit, procs, "WRONG", methods, names, WORDS,
            (dgx_ge_kind_parts_t){.events = PARITY_EVENTS, .event_of = event_of, .event_names = event_names});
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
    static dgx_tcl_proc_t methods[STEPS];
    static log_t          log;
    dgx_ge_anim_t         kind;

    kind_of(&kind, tcl, unit, procs, "CHANGES", methods, names, STEPS,
            (dgx_ge_kind_parts_t){.initial     = parity_initial,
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

/* an appear that gives nothing: what the one it is said inside of gives is not taken for its own */
static void hear_plain(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    dgx_ge_actor_t child;
    (void)value, (void)at_ms, (void)actor;
    CHECK(what == DGX_GE_ANIM_APPEAR);
    dgx_ge_actor_start(&child, &code, 0, 0, 0, 0);
    CHECK(dgx_ge_anim_said_params(&child) == 0 && params_are(&child, 2, 0));
    dgx_ge_actor_start(&child, &tcl_kind, 0, 0, 0, 0);
    CHECK(dgx_ge_anim_said_params(&child) == 0 && params_are(&child, 2, 0));
    ++*(int *)ctx;
}

/* the message an actor says while others speak: its numbers and the params it gives, the same after each of them */
typedef struct {
    int32_t said[4], steps, hurts;
    int     heard;
} outer_t;

static void speak_inside(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    static uint8_t blob[APPEAR_BYTES];
    outer_t       *o = ctx;
    dgx_ge_anim_t  plain;
    dgx_ge_actor_t other, child;
    int            tints = 0, others = 0, plains = 0;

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
    /* of DGAN, which leaves its numbers behind, but not what it gives */
    appear_blob(blob, 1, 1, 7, 0);
    CHECK(dgx_ge_anim_open(&plain, blob, sizeof blob));
    dgx_ge_actor_start(&other, &plain, 0, 0, 0, at_ms);
    dgx_ge_actor_advance(&other, at_ms, hear_plain, &plains);
    CHECK(plains == 1);
    CHECK(make_child(&child, actor, at_ms) == 2 && params_are(&child, o->steps, o->hurts));
}

/*
 * The numbers of a message, and the params an appear gives, are those of the one being said again after another actor
 * has spoken inside its say: of Tcl, and the params of DGAN too. None are given past the say.
 */
static void said_restored(void)
{
    outer_t        o = {.said = {200, 55, PARITY_KIND, 0}, .steps = 5, .hurts = 6}, o_code = {.said = {10, 20, PARITY_KIND, 0}, .steps = 100000, .hurts = 9};
    dgx_ge_actor_t a, child;
    int            gifts = 0;

    errors = 0;
    spoil_numbers();
    dgx_ge_actor_start(&a, &says_kind, SAYS_BEARS, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, speak_inside, &o);
    CHECK(o.heard == 1);
    CHECK(numbers_are(-30001, -30002, 65533, 0xA5));
    dgx_ge_actor_start(&child, &tcl_kind, 0, 0, 0, 0);
    CHECK(dgx_ge_anim_said_params(&child) == 0 && params_are(&child, 2, 0));

    while (strcmp(parity_scripts[gifts], "gifts")) gifts++;
    dgx_ge_actor_start(&a, &code, gifts, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, speak_inside, &o_code);
    CHECK(o_code.heard == 1);
    CHECK(dgx_ge_anim_said_params(&child) == 0);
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

/* a name that is no param of the kind that appears is passed by, the others given, the log told once; a kind of DGAN has no names */
static void unknown_param(void)
{
    birth_t b = {.kind = &tcl_kind}, of_code = {.kind = &code};

    errors = 0;
    CHECK(log_lines_with(bear_strange, &b, "wings") == 1);
    CHECK(b.given == 2 && params_are(&b.child, 4, 6));
    CHECK(log_lines_with(bear_strange, &of_code, "appear -with") == 0);
    CHECK(of_code.given == 0 && params_are(&of_code.child, 2, 0));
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
    static dgx_tcl_proc_t   methods[PARITY_SCRIPTS];
    static uint8_t          event_of[256];
    const dgx_tcl_config_t  config = {.memory = &memory, .error = on_error};
    size_t                  size;

    if (argc < 4) {
        fprintf(stderr, "usage: %s tcl_parity.dgxt tcl_parity.procs test.pack\n", argv[0]);
        return EXIT_FAILURE;
    }
    uint8_t *module = read_file(argv[1], &size);
    CHECK(module != NULL);
    if (!module) return EXIT_FAILURE;
    CHECK(dgx_tcl_init(&tcl, &config) == DGX_TCL_OK);
    CHECK(dgx_tcl_add_commands(&tcl, &dgx_ge_tcl_commands, NULL) == DGX_TCL_OK);
    CHECK(dgx_tcl_add_commands(&tcl, &dgx_ge_tcl_music_commands, NULL) == DGX_TCL_OK);
    CHECK(dgx_tcl_add_commands(&tcl, &dgx_ge_tcl_timer_commands, NULL) == DGX_TCL_OK);
    dgx_ge_game_vars = &store_tcl.vars;
    CHECK(dgx_ge_game_vars_link(&tcl, &game_desc));
    CHECK(dgx_tcl_load(&tcl, module, size, &unit) == DGX_TCL_OK);

    const dgx_ge_sound_t sound = {.ctx = &music_playing, .music_now = music_now};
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

    CHECK(dgx_ge_anim_open(&code, parity_blob, sizeof parity_blob));
    const uint16_t event_names = events_of_file(argv[2], event_of);
    /* the rules of keys: of each script the method of its name with keys_ before it, when there is one */
    static dgx_tcl_proc_t keys[PARITY_SCRIPTS];
    int                   with_keys = 0;
    for (int i = 0; i < PARITY_SCRIPTS; i++) {
        char name[64];
        snprintf(name, sizeof name, "keys_%s", parity_scripts[i]);
        const int number = method_number(argv[2], "PARITY", name);
        if (number >= 0) keys[i] = dgx_tcl_proc_at(&tcl, &unit, (uint32_t)number), with_keys++;
    }
    CHECK(with_keys == 4);
    kind_of(&tcl_kind, &tcl, &unit, argv[2], "PARITY", methods, parity_scripts, PARITY_SCRIPTS,
            (dgx_ge_kind_parts_t){.initial     = parity_initial,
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
                                  .takes       = code.takes,
                                  .pockets     = PARITY_POCKETS,
                                  .stack       = PARITY_STACK});
    CHECK(code.pockets == PLACES && code.stack == 3);
    code.id = tcl_kind.id = PARITY_KIND; /* a thing of a pocket is made of the kind of its number */
    stranger = code, stranger_tcl = tcl_kind;
    stranger.id = stranger_tcl.id = PARITY_KIND + 1;
    /* numbered otherwise in the file, or a command that takes a number of the file for one of the pack passes unseen */
    CHECK(event_names == PARITY_EVENTS && event_of[0] != 0);
    logs_compared();
    stale_numbers();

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
    CHECK(store_tcl.places[0].count == 0 && store_tcl.places[1].count == 0 && store_tcl.places[2].count == 2);
    SAME_ON("draws", 300, {80, PARITY_EV_HIT});
    ANSWERED_ON("draws", DGX_GE_ANIM_RELEASE);
    SAME_ON("shoots", 500);
    CHECK(store_tcl.places[2].count == 0 && told_of(DGX_GE_ANIM_SHOOT) == 7); /* so many as the pockets have */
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
    CHECK(drawn == 0 && store.places[0].count == 3 && store_tcl.places[0].count == 3);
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
    CHECK(sensed == 2 * 5 * 10 && changes[0] > 40 && changes[1] > 40);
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
    static dgx_tcl_proc_t    says_methods[SAYS_SCRIPTS];
    kind_of(&says_kind, &tcl, &unit, argv[2], "SAYS", says_methods, says, SAYS_SCRIPTS,
            (dgx_ge_kind_parts_t){.initial     = parity_initial,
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

    /* every script was run by some tape */
    for (int i = 0; i < PARITY_SCRIPTS; i++) {
        if (!visited[i]) fprintf(stderr, "no tape runs the script %s\n", parity_scripts[i]);
        CHECK(visited[i]);
    }
    dgx_tcl_deinit(&tcl);
    dgx_ge_timers_free(&timers);
    dgx_ge_collisions_destroy(&store.bodies);
    dgx_ge_collisions_destroy(&store_tcl.bodies);
    dgx_ge_tileset_close(&tiles);
    free(pack_data);
    free(module);
    CHECK_DONE();
}
