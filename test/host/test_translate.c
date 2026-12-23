/*
 * Scripts of .anim beside their translation into Tcl (tools/dgx_ge_anim_tcl.py), as test_translate.py puts them into two
 * packs of the same names and numbers: was.pack has the kinds in .anim, now.pack the same kinds translated. Every script of
 * every kind is played for five seconds, alone and then with each event of the pack sent to it again and again (kinds.txt
 * says how many of them: a kind that has none of its own is played alone), by 5 ms at a time, a player pressing buttons all
 * the while: the two actors are the same in all a game sees of them at every moment, with the dice, the variables of the
 * game and the pockets of their machines, and they tell the game the same.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_tcl.h"
#include "dgx_ge_game.h"
#include "dgx_ge_input.h"
#include "dgx_ge_mask.h"
#include "dgx_ge_pack.h"
#include "dgx_ge_pockets.h"
#include "dgx_ge_scripts.h"
#include "dgx_ge_timers.h"

enum { EVERY_MS = 5, UNTIL_MS = 5000, PRESS_MS = 35, PLACES = 2, MESSAGES = 4096 };

typedef struct {
    int     what, value;
    int32_t said[4];
    int     given; /* the params an actor that appears was given, and all it has then */
    int32_t params[DGX_GE_ANIM_PARAMS];
} message_t;

/* a machine: its pack, its kinds, and what its scripts change of the game */
typedef struct {
    uint8_t          *data;
    dgx_ge_pack_t     pack;
    dgx_ge_vars_t     vars;
    dgx_ge_kinds_t    kinds;
    dgx_ge_scripts_t  scripts;
    dgx_ge_pockets_t *pockets;
    dgx_ge_timers_t   timers;
    dgx_ge_input_t    input;
    uint32_t          dice;
    dgx_ge_actor_t    actor, other; /* the one played, and the one it may sense */
    message_t         told[MESSAGES]; /* of one moment */
    int               count;
} machine_t;

static machine_t was, now;
static int       scripts_blob, vars_blob, timer_names;
static int       steps, waits; /* the pictures shown in all runs, and the moments an actor held */

static void play_in(machine_t *m)
{
    dgx_ge_dice        = &m->dice;
    dgx_ge_game_vars   = &m->vars;
    dgx_ge_timers_seen = &m->timers;
    dgx_ge_expr_input  = &m->input;
}

/* a floor from y 130 down, a wall from x 300 on */
static uint8_t sides(const dgx_ge_actor_t *actor, int32_t x, int32_t y, int mask, int reach, void *ctx)
{
    const int32_t r = reach * 256;
    if (y >= 130 * 256 || x >= 300 * 256) return DGX_GE_TOUCH_INSIDE;
    return (uint8_t)((y + r >= 130 * 256 ? DGX_GE_TOUCH_BELOW : 0) | (x + r >= 300 * 256 ? DGX_GE_TOUCH_RIGHT : 0));
}

static bool touches(const dgx_ge_actor_t *actor, int32_t x, int32_t y, dgx_ge_contact_t *contact, void *ctx)
{
    contact->x = x, contact->y = y;
    return y >= 130 * 256 || x >= 300 * 256;
}

/* one cell and one body, 20 points on and 10 up from the one that looks */
static bool sense(const dgx_ge_actor_t *actor, const dgx_ge_sense_t *query, dgx_ge_sensed_t *found, void *ctx)
{
    dgx_ge_actor_t *other = actor->anim->is_tcl ? &now.other : &was.other;
    *found = (dgx_ge_sensed_t){.dx = 20, .dy = -10, .actor = query->cells ? NULL : other, .col = 3, .row = 4, .tile = 5, .mod = 6, .cell = 77};
    if (query->radius < 22 || (!query->cells && query->kind != 0xFFFF && query->kind != other->anim->id)) return false;
    return dgx_ge_actor_sees(actor, query->where, found, query->cells);
}

static const dgx_ge_terrain_t ground = {.touches = touches, .sides = sides, .sense = sense};

static float answer_to(int what, const dgx_ge_actor_t *who, void *ctx)
{
    return what ? (float)(who->image + 10 * what) : 0.25f;
}

static int music_now(void *ctx)
{
    return *(int *)ctx;
}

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

/* what an actor tells the game, but for the changes of numbers: Tcl tells of those at another moment of the step (dgx_ge_scripts.h) */
static void hear(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    machine_t *m = ctx;
    if (what == DGX_GE_ANIM_PARAM || what == DGX_GE_ANIM_VAR || m->count == MESSAGES) return;
    message_t *told = &m->told[m->count++];
    *told           = (message_t){.what = what, .value = value};
    for (int i = 0; i < numbers_of(what); i++) told->said[i] = dgx_ge_anim_said(i);
    if (what == DGX_GE_ANIM_RELEASE) told->said[0] = actor->released.image, told->said[1] = actor->released.vx, told->said[2] = actor->released.vy;
    if (what == DGX_GE_ANIM_SHOOT) told->said[0] = actor->shot.kind, told->said[1] = actor->shot.vx, told->said[2] = actor->shot.vy;
    const dgx_ge_anim_t *kind = what == DGX_GE_ANIM_APPEAR ? dgx_ge_kind(&m->kinds, dgx_ge_anim_said(2)) : NULL;
    if (kind) {
        dgx_ge_actor_t child;
        dgx_ge_actor_start(&child, kind, 0, 0, 0, at_ms);
        told->given = dgx_ge_anim_said_params(&child);
        memcpy(told->params, child.params, sizeof told->params);
    }
}

static int field_differs(const char *run, uint32_t t, const char *field, long a, long b)
{
    if (a == b) return 0;
    fprintf(stderr, "%s at %u: %s %ld in .anim, %ld in Tcl\n", run, (unsigned)t, field, a, b);
    return 1;
}

/* how many of the fields a game sees differ */
static int differ(const char *run, uint32_t t)
{
    const dgx_ge_actor_t *a = &was.actor, *b = &now.actor;
    int                   n = 0;
#define SAME(field) (n += field_differs(run, t, #field, (long)a->field, (long)b->field))
    SAME(script), SAME(image), SAME(image_dx), SAME(image_dy), SAME(due_ms), SAME(entered_ms), SAME(holding), SAME(keep);
    SAME(x), SAME(y), SAME(vx), SAME(vy), SAME(ax), SAME(ay), SAME(flip), SAME(turn), SAME(masks), SAME(amount);
    SAME(contact), SAME(contact_event), SAME(touching), SAME(released.image), SAME(shot.kind);
    for (int i = 0; i < a->anim->params; i++) SAME(params[i]);
    for (int i = 0; i < DGX_GE_ANIM_CONTACTS; i++) SAME(contacts[i].mask), SAME(contacts[i].from), SAME(contacts[i].on), SAME(contacts[i].off), SAME(contacts[i].was);
    for (int i = 0; i < DGX_GE_ANIM_CARRIED; i++) SAME(carried[i]), SAME(carried_at[i]);
#undef SAME
    n += field_differs(run, t, "a path goes", a->path != 0, b->path != 0);
    for (int mask = 0; mask < 16; mask++)
        for (int on = 0; on < 16; on++) {
            dgx_ge_hit_t x = {0}, y = {0};
            n += field_differs(run, t, "a mask does something", dgx_ge_actor_hit(a, mask, on, &x), dgx_ge_actor_hit(b, mask, on, &y));
            n += field_differs(run, t, "what a mask does", x.damage * 65536L + x.event * 256 + x.recoil, y.damage * 65536L + y.event * 256 + y.recoil);
        }
    n += field_differs(run, t, "the dice", was.dice, now.dice);
    for (int i = 0; i < was.vars.count; i++) n += field_differs(run, t, "a variable of the game", dgx_ge_var(&was.vars, i), dgx_ge_var(&now.vars, i));
    for (int i = 0; i < PLACES; i++) n += field_differs(run, t, "the count of a pocket", was.pockets->places[i].count, now.pockets->places[i].count);
    n += field_differs(run, t, "the buttons used", was.input.used, now.input.used);
    n += field_differs(run, t, "how much it told", was.count, now.count);
    for (int i = 0; i < was.count && i < now.count; i++)
        if (memcmp(&was.told[i], &now.told[i], sizeof was.told[i])) {
            n++;
            fprintf(stderr, "%s at %u: it told %d %d (%d %d) in .anim, %d %d (%d %d) in Tcl\n", run, (unsigned)t, was.told[i].what, was.told[i].value,
                    (int)was.told[i].said[0], (int)was.told[i].said[1], now.told[i].what, now.told[i].value, (int)now.told[i].said[0], (int)now.told[i].said[1]);
        }
    return n;
}

static bool opened(machine_t *m, const char *folder, const char *name, int timers)
{
    char   path[512];
    size_t size;
    snprintf(path, sizeof path, "%s/%s.pack", folder, name);
    m->data = read_file(path, &size);
    CHECK(m->data && dgx_ge_pack_open(&m->pack, m->data, size));
    if (!m->data) return false;
    if (vars_blob >= 0) {
        const uint8_t *vars = dgx_ge_pack_blob(&m->pack, vars_blob, &size);
        CHECK(dgx_ge_vars_open(&m->vars, vars, size));
    }
    CHECK(dgx_ge_kinds_init(&m->kinds, &m->pack, 255) && dgx_ge_timers_init(&m->timers, 16, NULL, NULL));
    m->pockets = dgx_ge_pockets_create(&m->kinds, PLACES, DGX_GE_ANIM_CARRIED);
    return true;
}

static void begins(machine_t *m, const dgx_ge_anim_t *kind, int script)
{
    size_t size;
    m->dice = 20261222, m->count = 0;
    memset(&m->input, 0, sizeof m->input);
    dgx_ge_timers_free(&m->timers);
    CHECK(dgx_ge_timers_init(&m->timers, 16, NULL, NULL));
    play_in(m);
    if (vars_blob >= 0) {
        const uint8_t *blob = dgx_ge_pack_blob(&m->pack, vars_blob, &size);
        dgx_ge_vars_t  first;
        CHECK(dgx_ge_vars_open(&first, blob, size));
        for (int i = 0; i < m->vars.count; i++) dgx_ge_var_set(&m->vars, i, dgx_ge_var(&first, i));
        dgx_ge_vars_free(&first);
    }
    dgx_ge_actor_start(&m->actor, kind, script, 160, 100, 0);
    dgx_ge_actor_start(&m->other, kind, 0, 180, 90, 0);
    m->other.image = 1, m->other.vx = 300;
    dgx_ge_pockets_clear(m->pockets);
    for (int i = 0; i < DGX_GE_ANIM_CARRIED; i++) m->pockets->hands[i] = (dgx_ge_actor_t){0};
    m->pockets->places[0] = (dgx_ge_pocket_t){.kind = kind->id, .count = 3};
    m->actor.amount = 2, m->actor.pockets = m->pockets, m->actor.terrain = &ground;
}

static void moves(machine_t *m, uint32_t t, int event)
{
    /* a button after another, with a pause between them, the pointer too */
    const uint32_t press = t / PRESS_MS, mix = press * 2654435761u;
    play_in(m);
    m->count = 0;
    if (t == 100 && timer_names) dgx_ge_timers_start(&m->timers, &(dgx_ge_timer_t){.kind = DGX_GE_TIMER_EVERY, .period_ms = 100000}, t);
    dgx_ge_input_pointer(&m->input, 1, 1, press % 7 == 3);
    dgx_ge_input_update(&m->input, press % 2 ? 1u << (mix >> 28) | 1u << (mix >> 24 & 15) : 0);
    for (int i = 0; i < DGX_GE_AXES; i++) m->input.axes[i] = (int16_t)(mix >> i);
    if (event >= 0 && t % 335 == 130) dgx_ge_actor_event(&m->actor, event, t, hear, m);
    dgx_ge_actor_control(&m->actor, &m->input, t, hear, m);
    dgx_ge_actor_advance(&m->actor, t, hear, m);
}

/* a script of a kind played in both machines; false when they came to differ, told once */
static bool played(const char *kind, int blob, int script, int event)
{
    char                 run[128];
    const dgx_ge_anim_t *a = dgx_ge_kind(&was.kinds, blob), *b = dgx_ge_kind(&now.kinds, blob);
    int                  music = -1;
    const fm_synth_output_t sound = {.ctx = &music, .music_now = music_now};

    snprintf(run, sizeof run, "%s script %d event %d", kind, script, event);
    if (!a || !b || a->is_tcl || !b->is_tcl) return fprintf(stderr, "%s: not a kind of each machine\n", kind), false;
    dgx_ge_expr_sound = &sound;
    begins(&was, a, script);
    begins(&now, b, script);
    for (uint32_t t = 0; t <= UNTIL_MS; t += EVERY_MS) {
        const int image = now.actor.image;
        music = (int)(t / 700 % 3) - 1;
        errors = 0;
        moves(&was, t, event);
        moves(&now, t, event);
        if (differ(run, t) || errors) return false;
        steps += now.actor.image != image, waits += now.actor.holding;
    }
    return true;
}

int main(int argc, char **argv)
{
    static dgx_tcl_t        tcl;
    static dgx_tcl_memory_t memory = DGX_TCL_MEMORY_HEAP(1024 * 1024);
    const dgx_tcl_config_t  config = {.memory = &memory, .error = on_error};

    char  path[512], kind[64];
    int   events, blob, scripts, kinds = 0, runs = 0, wrong = 0;
    FILE *list;

    if (argc < 2) {
        fprintf(stderr, "usage: %s <directory of was.pack, now.pack and kinds.txt>\n", argv[0]);
        return EXIT_FAILURE;
    }
    snprintf(path, sizeof path, "%s/kinds.txt", argv[1]);
    list = fopen(path, "r");
    CHECK(list && fscanf(list, "%d %d %d", &scripts_blob, &vars_blob, &timer_names) == 3);
    if (!list || !opened(&was, argv[1], "was", timer_names) || !opened(&now, argv[1], "now", timer_names)) return EXIT_FAILURE;
    CHECK(dgx_tcl_init(&tcl, &config) == DGX_TCL_OK);
    CHECK(dgx_ge_scripts_load(&now.scripts, &tcl, &now.pack, scripts_blob, vars_blob >= 0 ? &now.vars : NULL));
    now.kinds.scripts = &now.scripts;
    dgx_ge_expr_ask   = answer_to;

    while (fscanf(list, "%63s %d %d %d", kind, &blob, &scripts, &events) == 4) {
        kinds++;
        for (int script = 0; script < scripts; script++)
            for (int event = -1; event < events; event++, runs++)
                if (!played(kind, blob, script, event)) wrong++;
    }
    CHECK(wrong == 0);
    CHECK(kinds > 0 && steps > 0 && waits > 0);
    printf("%d kinds translated, %d runs, %d of them other than in .anim\n", kinds, runs, wrong);
    fclose(list);
    for (machine_t *m = &was;; m = &now) {
        dgx_ge_pockets_destroy(&m->pockets);
        dgx_ge_kinds_free(&m->kinds);
        if (m == &now) dgx_ge_scripts_close(&m->scripts), dgx_tcl_deinit(&tcl);
        if (vars_blob >= 0) dgx_ge_vars_free(&m->vars);
        dgx_ge_timers_free(&m->timers);
        free(m->data);
        if (m == &now) break;
    }
    CHECK_DONE();
}
