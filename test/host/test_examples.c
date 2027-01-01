/*
 * The kinds of the documents (docs/animation-en.md and others), as test_kinds.py takes them out and packs them: every
 * script of every kind is played for ten seconds, alone and with each event of the pack sent to it again and again, a player
 * pressing buttons all the while, with a floor and a wall to touch, another actor and a cell to sense and things in its
 * pockets. No script ends with an error, and none ends with no frame.
 * The dialogs are gone through by dice, many times. examples.txt, beside the packs, has a line of each run: the pack, its
 * blobs SCRIPTS and VARIABLES (-1 none), the kind, its blob, the script, its number, how many events; dialogs.txt of each
 * dialog: the pack, those two blobs, the dialog, its blob.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_tcl.h"
#include "dgx_ge_dialog.h"
#include "dgx_ge_game.h"
#include "dgx_ge_input.h"
#include "dgx_ge_mask.h"
#include "dgx_ge_pack.h"
#include "dgx_ge_pockets.h"
#include "dgx_ge_scripts.h"
#include "dgx_ge_timers.h"
#include "dgx_ge_ask.h"

enum { EVERY_MS = 10, UNTIL_MS = 10000, PRESS_MS = 70, PLACES = 4 };

static dgx_ge_kinds_t kinds;
static dgx_ge_actor_t other;     /* the one that is sensed, of the kind looked for */
static bool           somebody;  /* whether anybody is there to be sensed */
static bool           solid;     /* whether there is anything to touch */
static int            frames, given;

static uint8_t sides(const dgx_ge_actor_t *actor, int32_t x, int32_t y, int mask, int reach, void *ctx)
{
    (void)actor, (void)x, (void)y, (void)mask, (void)reach, (void)ctx;
    return solid ? DGX_GE_TOUCH_BELOW | DGX_GE_TOUCH_RIGHT : 0;
}

static bool touches(const dgx_ge_actor_t *actor, int32_t x, int32_t y, dgx_ge_contact_t *contact, void *ctx)
{
    (void)actor, (void)ctx;
    contact->x = x, contact->y = y;
    return solid;
}

static bool sense(const dgx_ge_actor_t *actor, const dgx_ge_sense_t *query, dgx_ge_sensed_t *found, void *ctx)
{
    (void)ctx;
    *found = (dgx_ge_sensed_t){.dx = 20, .dy = -10, .col = 3, .row = 4, .tile = 5, .mod = 2, .cell = 77};
    if (!somebody || query->radius < 22) return false;
    if (!query->cells) {
        const dgx_ge_anim_t *kind = query->kind == 0xFFFF ? actor->anim : dgx_ge_kind(&kinds, query->kind);
        if (!kind) return false;
        dgx_ge_actor_start(&other, kind, 0, 0, 0, 0);
        found->actor = &other;
    }
    return dgx_ge_actor_sees(actor, query->where, found, query->cells);
}

/* the rooms the scripts ask of: every other cell has a floor */
static int32_t asks(void *ctx, dgx_ge_ask_rooms_t what, int32_t a, int32_t b, int32_t c)
{
    (void)ctx, (void)c;
    if (what == DGX_GE_ASK_CELL_AT) return a * 100 + b;
    return what == DGX_GE_ASK_CELL_FLOOR ? a % 2 : 1;
}

/* what the masks touch: two things, or nothing, by turns; the nearest some way off */
static int touched;
static int looks(const dgx_ge_actor_t *a, int mask, unsigned sides, int reach, int32_t dx, int32_t dy)
{
    return touched = touched ? 0 : 2;
}
static int touches_of(const dgx_ge_actor_t *a) { return touched; }
static int32_t touch_of(int i, dgx_ge_ask_touched_t what) { return i + 1; }
static int32_t mask_edge(const dgx_ge_actor_t *a, int mask, dgx_ge_ask_edge_t edge) { return 10 + (int)edge; }
static int32_t gap(const dgx_ge_actor_t *a, int mask, unsigned sides, int reach, int32_t dx, int32_t dy, const dgx_ge_only_t *only)
{
    return reach > 8 ? 5 : -1;
}
static int32_t out(const dgx_ge_actor_t *a, int mask, int way, int most, const dgx_ge_only_t *only) { return -3; }
static unsigned some_sides(const dgx_ge_actor_t *a, int32_t x, int32_t y, int mask, int reach, uint8_t only, bool row) { return 31; }
static int keep(const dgx_ge_only_t *only) { return 1; }
static const dgx_ge_ask_touch_t touching = {
    .look = looks, .touches = touches_of, .get = touch_of, .mask_edge = mask_edge, .gap = gap, .out = out, .sides = some_sides, .keep = keep};

static const dgx_ge_terrain_t ground = {.touches = touches, .sides = sides, .sense = sense};

/* one that appears is made as the game would make it: its params by their names */
static void hear(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    (void)actor, (void)value, (void)ctx;
    if (what != DGX_GE_ANIM_APPEAR) return;
    const dgx_ge_anim_t *kind = dgx_ge_kind(&kinds, dgx_ge_anim_said(2));
    dgx_ge_actor_t       child;
    CHECK(kind != NULL);
    if (!kind) return;
    dgx_ge_actor_start(&child, kind, 0, 0, 0, at_ms);
    given += dgx_ge_anim_said_params(&child);
}

static void play(const dgx_ge_anim_t *kind, int script, int event)
{
    dgx_ge_actor_t    a;
    dgx_ge_input_t    input   = {0};
    dgx_ge_timers_t   timers;
    dgx_ge_pockets_t *pockets = dgx_ge_pockets_create(&kinds, PLACES, DGX_GE_ANIM_CARRIED);

    CHECK(pockets && dgx_ge_timers_init(&timers, 8, NULL, NULL));
    if (!pockets) return;
    dgx_ge_timers_seen = &timers, dgx_ge_expr_input = &input;
    dgx_ge_actor_start(&a, kind, script, 160, 100, 0);
    for (int i = 0; i < PLACES; i++) pockets->places[i] = (dgx_ge_pocket_t){.kind = (uint16_t)(kind->id + i), .count = 3};
    a.pockets = pockets, a.terrain = &ground;
    for (uint32_t t = 0; t <= UNTIL_MS; t += EVERY_MS) {
        const uint32_t press = t / PRESS_MS, mix = press * 2654435761u;
        const int      image = a.image;
        solid = t / 900 % 2, somebody = t / 700 % 2;
        dgx_ge_input_pointer(&input, 1, 1, press % 7 == 3);
        dgx_ge_input_update(&input, press % 2 ? 1u << (mix >> 28) | 1u << (mix >> 24 & 15) : 0);
        for (int i = 0; i < DGX_GE_AXES; i++) input.axes[i] = (int16_t)(mix >> i);
        if (event >= 0 && t % 330 == 130) dgx_ge_actor_event(&a, event, t, hear, NULL);
        dgx_ge_actor_control(&a, &input, t, hear, NULL);
        dgx_ge_actor_advance(&a, t, hear, NULL);
        frames += a.image != image;
    }
    dgx_ge_timers_free(&timers);
    dgx_ge_pockets_destroy(&pockets);
}

typedef struct {
    int blob, script, events;
} run_t;

static void play_all(void *arg)
{
    const run_t         *r    = arg;
    const dgx_ge_anim_t *kind = dgx_ge_kind(&kinds, r->blob);
    CHECK(kind != NULL);
    for (int event = -1; kind && event < r->events; event++) play(kind, r->script, event);
}

/* a pack open: its scripts, its kinds, its variables */
static struct {
    uint8_t         *data;
    dgx_ge_pack_t    pack;
    dgx_ge_vars_t    vars;
    dgx_ge_scripts_t scripts;
    dgx_tcl_t        tcl;
    dgx_tcl_memory_t memory;
    bool             has_vars;
} on;

static bool pack_opens(const char *folder, const char *name, int scripts, int vars)
{
    char   path[512];
    size_t size;

    memset(&on, 0, sizeof on);
    snprintf(path, sizeof path, "%s/%s.pack", folder, name);
    on.data = read_file(path, &size);
    CHECK(on.data && dgx_ge_pack_open(&on.pack, on.data, size));
    if (!on.data) return false;
    if (vars >= 0) {
        const uint8_t *blob = dgx_ge_pack_blob(&on.pack, vars, &size);
        CHECK(blob && dgx_ge_vars_open(&on.vars, blob, size));
        on.has_vars = blob != NULL;
    }
    dgx_ge_game_vars = on.has_vars ? &on.vars : NULL;
    on.memory        = (dgx_tcl_memory_t)DGX_TCL_MEMORY_HEAP(256 * 1024);
    CHECK(dgx_tcl_init(&on.tcl, &(dgx_tcl_config_t){.memory = &on.memory, .error = on_error}) == DGX_TCL_OK);
    CHECK(dgx_ge_scripts_load(&on.scripts, &on.tcl, &on.pack, scripts, on.has_vars ? &on.vars : NULL));
    CHECK(dgx_ge_kinds_init(&kinds, &on.pack, 64));
    kinds.scripts = &on.scripts;
    errors        = 0;
    return true;
}

static void pack_closes(void)
{
    dgx_ge_kinds_free(&kinds);
    dgx_ge_scripts_close(&on.scripts);
    dgx_tcl_deinit(&on.tcl);
    if (on.has_vars) dgx_ge_vars_free(&on.vars);
    free(on.data);
}

/* A dialog gone through as the dice of this seed say; the states it was in, a bit each. */
static unsigned talked(const dgx_ge_dialog_t *dialog, unsigned seed)
{
    static char      typed[16];
    dgx_ge_talk_t    talk;
    dgx_ge_actor_t   who[DGX_GE_DIALOG_ROLES], *roles[DGX_GE_DIALOG_ROLES] = {NULL};
    dgx_ge_field_t   field = {typed, sizeof typed};
    unsigned         states = 0;

    for (int i = 0; i < dialog->roles; i++) {
        const dgx_ge_anim_t *kind = dgx_ge_kind(&kinds, dialog->kinds[2 * i] | dialog->kinds[2 * i + 1] << 8);
        CHECK(kind != NULL);
        if (!kind) continue;
        roles[i] = &who[i];
        dgx_ge_actor_start(roles[i], kind, 0, 0, 0, 0);
        /* the things in the pockets: by the seeds, every kind of the first 64 in turn */
        roles[i]->pockets = dgx_ge_pockets_create(&kinds, PLACES, DGX_GE_ANIM_CARRIED);
        for (int k = 0; k < PLACES; k++) roles[i]->pockets->places[k] = (dgx_ge_pocket_t){.kind = (uint16_t)((seed * PLACES + k) % 64), .count = 1};
    }
    dgx_ge_talk_start(&talk, dialog, &(dgx_ge_cast_t){.roles = roles, .kinds = &kinds, .fields = &field, .field_count = 1}, 0, 0, 0, NULL, NULL);
    for (uint32_t t = 0; t < 60000 && talk.state != DGX_GE_TALK_OVER; t += 250) {
        states |= 1u << talk.state;
        seed = seed * 1103515245u + 12345u;
        const unsigned dice = seed >> 16;
        if (talk.editing) dgx_ge_talk_field_done(&talk, dice % 2, t, t);
        else if (dice % 3 == 0) dgx_ge_talk_event(&talk, (dgx_ge_ui_t)(dice / 3 % 6), t, t);
        dgx_ge_talk_play(&talk, t, t, true);
    }
    states |= 1u << talk.state;
    for (int i = 0; i < dialog->roles; i++)
        if (roles[i]) dgx_ge_pockets_destroy(&roles[i]->pockets);
    return states;
}

int main(int argc, char **argv)
{
    char  path[512], pack_name[64], kind[64], script[64];
    int   scripts_blob, vars_blob, blob, runs = 0, talks = 0;
    run_t r;

    dgx_ge_ask_rooms.asks = asks;
    dgx_ge_ask_touch      = &touching;
    if (argc < 2) return fprintf(stderr, "usage: %s <directory of the packs, examples.txt and dialogs.txt>\n", argv[0]), EXIT_FAILURE;
    snprintf(path, sizeof path, "%s/examples.txt", argv[1]);
    FILE *list = fopen(path, "r");
    CHECK(list != NULL);
    while (list && fscanf(list, "%63s %d %d %63s %d %63s %d %d", pack_name, &scripts_blob, &vars_blob, kind, &r.blob, script, &r.script, &r.events) == 8) {
        if (!pack_opens(argv[1], pack_name, scripts_blob, vars_blob)) break;
        const int still = log_lines_with(play_all, &r, "ended with no frame");
        if (errors || still) fprintf(stderr, "%s, the script %s of the pack %s: %d errors, %d ends with no frame\n", kind, script, pack_name, errors, still);
        CHECK(errors == 0 && still == 0);
        runs++;
        pack_closes();
    }
    if (list) fclose(list);
    snprintf(path, sizeof path, "%s/dialogs.txt", argv[1]);
    list = fopen(path, "r");
    CHECK(list != NULL);
    while (list && fscanf(list, "%63s %d %d %63s %d", pack_name, &scripts_blob, &vars_blob, kind, &blob) == 5) {
        if (!pack_opens(argv[1], pack_name, scripts_blob, vars_blob)) break;
        size_t          size;
        unsigned        states = 0;
        dgx_ge_dialog_t dialog;
        const uint8_t  *data = dgx_ge_pack_blob(&on.pack, blob, &size);
        CHECK(dgx_ge_dialog_open(&dialog, data, size));
        dialog.scripts = &on.scripts;
        for (unsigned seed = 1; seed <= 64; seed++) states |= talked(&dialog, seed);
        if (errors) fprintf(stderr, "the dialog %s of the pack %s: %d errors\n", kind, pack_name, errors);
        CHECK(errors == 0 && states & 1u << DGX_GE_TALK_OVER);
        talks++;
        pack_closes();
    }
    if (list) fclose(list);
    CHECK(runs > 0 && frames > 0 && given > 0 && talks > 0);
    printf("%d scripts of the documents played, %d changes of picture; %d dialogs\n", runs, frames, talks);
    CHECK_DONE();
}
