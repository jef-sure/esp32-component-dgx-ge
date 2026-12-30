/*
 * The scripts of a pack, opened by one call (dgx_ge_scripts.h): their kinds from dgx_ge_kind, in an interpreter of the
 * engine's or in one of the game; the variables of the game as ::game; the names of the params of another kind; the rules
 * of maps; what is refused, with its cause in the log and nothing left behind; a save that knows the scripts it was made
 * with. The packs are of make_scripts_pack.py, of the kinds in kinds/.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_tcl.h"
#include "dgx_ge_command.h"
#include "dgx_ge_dialog.h"
#include "dgx_ge_game.h"
#include "dgx_ge_graph.h"
#include "dgx_ge_pack.h"
#include "dgx_ge_pockets.h"
#include "dgx_ge_save.h"
#include "dgx_ge_scripts.h"
#include "lamp_tcl.h"
#include "scripts_pack.h"
#include "own_pack.h"
#include "fails_pack.h"
#include "ruled_pack.h"

enum { MEMORY = 48 * 1024 };

static const char *folder; /* where the packs are */

/* a pack in memory, `off` bytes past an address divisible by 4 */
typedef struct {
    uint8_t      *room, *data;
    size_t        size;
    dgx_ge_pack_t pack;
} loaded_t;

static void read_pack(loaded_t *l, const char *name, unsigned off)
{
    char path[256];
    snprintf(path, sizeof path, "%s/%s.pack", folder, name);
    *l            = (loaded_t){0};
    uint8_t *file = read_file(path, &l->size);
    CHECK(file != NULL);
    if (!file) exit(EXIT_FAILURE);
    l->room = malloc(l->size + off);
    l->data = l->room + off;
    memcpy(l->data, file, l->size);
    free(file);
    CHECK(dgx_ge_pack_open(&l->pack, l->data, l->size));
}

static void drop_pack(loaded_t *l)
{
    free(l->room);
    *l = (loaded_t){0};
}

/* the bytes of a blob of a pack in memory, for the test to spoil */
static uint8_t *blob_of(loaded_t *l, int blob, size_t *size)
{
    return l->data + (dgx_ge_pack_blob(&l->pack, blob, size) - l->data);
}

static bool vars_of(dgx_ge_vars_t *vars, const loaded_t *l)
{
    size_t         size;
    const uint8_t *blob = dgx_ge_pack_blob(&l->pack, SCRIPTS_BLOB_VARIABLES, &size);
    return dgx_ge_vars_open(vars, blob, size);
}

/* what the actors tell the game */
typedef struct {
    int             vars, last_var, appeared, appeared_event;
    int             sent; /* for the one held */
    int             given; /* the params given to those that appeared, and the last of them */
    dgx_ge_kinds_t *kinds;
    dgx_ge_actor_t  child;
} heard_t;

static void hear(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    heard_t *h = ctx;
    (void)a;
    if (what == DGX_GE_ANIM_VAR) h->vars++, h->last_var = value;
    if (what != DGX_GE_ANIM_APPEAR) return;
    h->appeared++;
    h->appeared_event = value;
    const dgx_ge_anim_t *kind = dgx_ge_kind(h->kinds, dgx_ge_anim_said(2));
    CHECK(kind != NULL);
    if (!kind) return;
    dgx_ge_actor_start(&h->child, kind, 0, dgx_ge_anim_said(0), dgx_ge_anim_said(1), at_ms);
    h->given += dgx_ge_anim_said_params(&h->child);
}

/* a game's part of the test: a pack, its variables, its kinds, its scripts */
typedef struct {
    loaded_t         pack;
    dgx_ge_vars_t    vars;
    dgx_ge_kinds_t   kinds;
    dgx_ge_scripts_t scripts;
    heard_t          heard;
} game_t;

static void game_begins(game_t *g)
{
    memset(g, 0, sizeof *g);
    read_pack(&g->pack, "scripts", 0);
    CHECK(vars_of(&g->vars, &g->pack));
    dgx_ge_game_vars = &g->vars;
    CHECK(dgx_ge_scripts_open(&g->scripts, &g->pack.pack, SCRIPTS_BLOB_SCRIPTS, MEMORY, &g->vars));
    CHECK(dgx_ge_kinds_init(&g->kinds, &g->pack.pack, 8));
    g->kinds.scripts = &g->scripts;
    g->heard.kinds   = &g->kinds;
}

static void game_ends(game_t *g)
{
    dgx_ge_kinds_free(&g->kinds);
    dgx_ge_scripts_close(&g->scripts);
    dgx_ge_vars_free(&g->vars);
    drop_pack(&g->pack);
}

/* the door goes: shut, where it calls a procedure of the scripts its kinds share, pushed open, its series, shut again */
static void door_goes(game_t *g)
{
    const int32_t        score = dgx_ge_var(&g->vars, SCRIPTS_GAME_VAR_SCORE);
    const dgx_ge_anim_t *kind  = dgx_ge_kind(&g->kinds, SCRIPTS_BLOB_DOOR);
    dgx_ge_actor_t       door;

    CHECK(kind && kind->id == SCRIPTS_BLOB_DOOR && kind == dgx_ge_kind(&g->kinds, SCRIPTS_BLOB_DOOR));
    if (!kind) return;
    g->heard = (heard_t){.kinds = &g->kinds};
    dgx_ge_actor_start(&door, kind, SCRIPTS_DOOR_SCRIPT_SHUT, 10, 20, 0);
    CHECK(door.params[SCRIPTS_DOOR_PARAM_HP] == 6 && door.params[SCRIPTS_DOOR_PARAM_SPEED] == -4);
    dgx_ge_actor_advance(&door, 0, hear, &g->heard);
    CHECK(door.image == SCRIPTS_IMG_DOOR_SHUT && door.due_ms == 100 && door.params[SCRIPTS_DOOR_PARAM_HP] == 5);
    dgx_ge_actor_advance(&door, 150, hear, &g->heard);
    CHECK(door.holding && g->heard.vars == 0);
    CHECK(dgx_ge_actor_event(&door, SCRIPTS_EVENT_PUSH, 200, hear, &g->heard));
    dgx_ge_actor_advance(&door, 200, hear, &g->heard);
    CHECK(door.image == SCRIPTS_IMG_DOOR_OPEN_1 && dgx_ge_var(&g->vars, SCRIPTS_GAME_VAR_SCORE) == score + 1);
    CHECK(g->heard.vars == 1 && g->heard.last_var == SCRIPTS_GAME_VAR_SCORE);
    dgx_ge_actor_advance(&door, 450, hear, &g->heard);
    CHECK(door.image == SCRIPTS_IMG_DOOR_OPEN_3 && g->heard.appeared == 0);
    dgx_ge_actor_advance(&door, 550, hear, &g->heard);
    CHECK(door.holding && door.script == SCRIPTS_DOOR_SCRIPT_OPENS && g->heard.appeared == 1);
    CHECK(g->heard.appeared_event == SCRIPTS_EVENT_HIT && g->heard.child.anim == dgx_ge_kind(&g->kinds, SCRIPTS_BLOB_CAT));
}

static void opens_the_scripts(void)
{
    game_t        g;
    dgx_ge_anim_t alone;

    game_begins(&g);
    CHECK(g.scripts.tcl != NULL && g.scripts.pack == &g.pack.pack);
    door_goes(&g);
    /* a kind with no dgx_ge_kinds_t; numbers of no kind, of no blob */
    CHECK(dgx_ge_scripts_kind(&g.scripts, &alone, SCRIPTS_BLOB_DOOR) && alone.id == SCRIPTS_BLOB_DOOR);
    CHECK(!dgx_ge_scripts_kind(&g.scripts, &alone, SCRIPTS_BLOB_STRINGS));
    CHECK(!dgx_ge_scripts_kind(&g.scripts, &alone, SCRIPTS_BLOB_COUNT) && !dgx_ge_scripts_kind(&g.scripts, &alone, -1));
    game_ends(&g);
    CHECK(!g.scripts.tcl);
    dgx_ge_scripts_close(&g.scripts); /* closed already: nothing */
}

/* the same variable for the scripts, for the game's C and for expressions */
static void variables(void)
{
    game_t g;

    game_begins(&g);
    CHECK(g.vars.count == 2 && dgx_ge_var(&g.vars, SCRIPTS_GAME_VAR_SCORE) == 5 && dgx_ge_var(&g.vars, SCRIPTS_GAME_VAR_LIVES) == 3);
    dgx_ge_var_set(&g.vars, SCRIPTS_GAME_VAR_SCORE, 40);
    door_goes(&g);
    CHECK(dgx_ge_var(&g.vars, SCRIPTS_GAME_VAR_SCORE) == 41 && dgx_ge_var(&g.vars, SCRIPTS_GAME_VAR_LIVES) == 3);
    game_ends(&g);
}

/* closed and opened again, on the same variables too */
static void again(void)
{
    game_t g;

    for (int i = 0; i < 2; i++) {
        game_begins(&g);
        door_goes(&g);
        dgx_ge_scripts_close(&g.scripts);
        dgx_ge_kinds_free(&g.kinds);
        CHECK(dgx_ge_scripts_open(&g.scripts, &g.pack.pack, SCRIPTS_BLOB_SCRIPTS, MEMORY, &g.vars));
        CHECK(dgx_ge_kinds_init(&g.kinds, &g.pack.pack, 8));
        g.kinds.scripts = &g.scripts;
        door_goes(&g);
        game_ends(&g);
    }
}

/* the nearest actor of the kind asked, of those the game shows */
static dgx_ge_actor_t *others[2];

static bool sense(const dgx_ge_actor_t *actor, const dgx_ge_sense_t *query, dgx_ge_sensed_t *found, void *ctx)
{
    (void)ctx;
    for (int i = 0; i < 2; i++) {
        dgx_ge_actor_t *const o = others[i];
        if (!o || o == actor || o->anim->id != query->kind) continue;
        *found = (dgx_ge_sensed_t){.dx = o->x / 256 - query->x, .dy = o->y / 256 - query->y, .actor = o};
        if (dgx_ge_actor_sees(actor, query->where, found, false)) return true;
    }
    return false;
}

/* kinds of one pack: they sense one another, read the params of one another by name, make one appear with params by theirs */
static void one_another(void)
{
    const dgx_ge_terrain_t terrain = {.sense = sense};
    game_t                 g;
    dgx_ge_actor_t         cat, door, mouse;

    game_begins(&g);
    const dgx_ge_anim_t *cats = dgx_ge_kind(&g.kinds, SCRIPTS_BLOB_CAT), *doors = dgx_ge_kind(&g.kinds, SCRIPTS_BLOB_DOOR);
    const dgx_ge_anim_t *mice = dgx_ge_kind(&g.kinds, SCRIPTS_BLOB_MOUSE);
    CHECK(cats && doors && mice);
    dgx_ge_actor_start(&cat, cats, SCRIPTS_CAT_SCRIPT_SIT, 0, 0, 0);
    dgx_ge_actor_start(&door, doors, SCRIPTS_DOOR_SCRIPT_STAND, 30, 0, 0);
    dgx_ge_actor_start(&mouse, mice, SCRIPTS_MOUSE_SCRIPT_LOOKS, 0, 40, 0);
    cat.terrain = mouse.terrain = &terrain;
    others[0] = &cat, others[1] = &door;
    dgx_ge_actor_advance(&cat, 0, hear, &g.heard);
    dgx_ge_actor_event(&cat, SCRIPTS_EVENT_PURR, 50, hear, &g.heard);
    dgx_ge_actor_advance(&cat, 260, hear, &g.heard);
    CHECK(cat.params[SCRIPTS_CAT_PARAM_SPEED] == -4 && g.heard.appeared == 1 && g.heard.appeared_event == SCRIPTS_EVENT_PUSH);
    CHECK(g.heard.child.anim == doors && g.heard.given == 1 && g.heard.child.params[SCRIPTS_DOOR_PARAM_SPEED] == -3);
    CHECK(g.heard.child.params[SCRIPTS_DOOR_PARAM_HP] == 6);
    /* by the names of params, all 32 bits of them */
    cat.params[SCRIPTS_CAT_PARAM_NAPS] = 70001;
    dgx_ge_actor_advance(&mouse, 0, hear, &g.heard);
    CHECK(mouse.params[SCRIPTS_MOUSE_PARAM_FAR] == 40 && mouse.params[SCRIPTS_MOUSE_PARAM_NAPS] == 70001);
    dgx_ge_actor_event(&mouse, SCRIPTS_EVENT_PUSH, 10, hear, &g.heard);
    CHECK(g.heard.appeared == 2 && g.heard.child.anim == cats && g.heard.given == 2);
    CHECK(g.heard.child.params[SCRIPTS_CAT_PARAM_NAPS] == 3 && g.heard.child.params[SCRIPTS_CAT_PARAM_SPEED] == 0);
    others[0] = others[1] = NULL;
    game_ends(&g);
}

/* what the mouse says, in order, and the names the game keeps for send */
typedef struct {
    struct {
        dgx_ge_anim_say_t what;
        int32_t           value, said;
        uint32_t          at_ms;
    } said[8];
    int          count;
    dgx_ge_who_t who[SCRIPTS_WHO_COUNT];
} sent_t;

static void pass_on(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    sent_t *s = ctx;
    (void)a;
    if (s->count < 8) s->said[s->count].what = what, s->said[s->count].value = value, s->said[s->count].said = dgx_ge_anim_said(0), s->said[s->count].at_ms = at_ms;
    s->count++;
    CHECK(dgx_ge_anim_said_send(s->who, SCRIPTS_WHO_COUNT, what, value, at_ms) == (what == DGX_GE_ANIM_SEND));
}

static bool was_said(const sent_t *s, int i, dgx_ge_anim_say_t what, int32_t value, int32_t said, uint32_t at_ms)
{
    return i < s->count && s->said[i].what == what && s->said[i].value == value && s->said[i].said == said && s->said[i].at_ms == at_ms;
}

/* an event sent to another by the name the game gives it, from a step and from the rules of keys; a dialog asked for */
static void to_others(void)
{
    static sent_t  s;
    game_t         g;
    dgx_ge_actor_t cat, mouse;
    dgx_ge_input_t in = {0};

    game_begins(&g);
    const dgx_ge_anim_t *cats = dgx_ge_kind(&g.kinds, SCRIPTS_BLOB_CAT), *mice = dgx_ge_kind(&g.kinds, SCRIPTS_BLOB_MOUSE);
    CHECK(cats && mice);
    dgx_ge_actor_start(&cat, cats, SCRIPTS_CAT_SCRIPT_SIT, 0, 0, 0);
    dgx_ge_actor_start(&mouse, mice, SCRIPTS_MOUSE_SCRIPT_WAITS, 0, 40, 0);
    s.who[SCRIPTS_WHO_CAT] = (dgx_ge_who_t){&cat, hear, &g.heard};
    dgx_ge_actor_advance(&cat, 10, hear, &g.heard);
    dgx_ge_actor_advance(&mouse, 10, pass_on, &s);
    CHECK(s.count == 0 && cat.script == SCRIPTS_CAT_SCRIPT_SIT);

    /* from a step, at its moment: the cat takes it, nobody is the level now, the holder is the game's to tell */
    CHECK(dgx_ge_actor_event(&mouse, SCRIPTS_EVENT_PUSH, 50, pass_on, &s));
    CHECK(s.count == 4 && was_said(&s, 0, DGX_GE_ANIM_SEND, SCRIPTS_EVENT_PURR, SCRIPTS_WHO_CAT, 50));
    CHECK(was_said(&s, 1, DGX_GE_ANIM_SEND, SCRIPTS_EVENT_PUSH, SCRIPTS_WHO_LEVEL, 50));
    CHECK(was_said(&s, 2, DGX_GE_ANIM_TELL, SCRIPTS_EVENT_PUSH, 0, 50) && was_said(&s, 3, DGX_GE_ANIM_TALK, 0, SCRIPTS_BLOB_PAGE, 50));
    CHECK(cat.script != SCRIPTS_CAT_SCRIPT_SIT && cat.entered_ms == 50 && mouse.script == SCRIPTS_MOUSE_SCRIPT_WARNS && mouse.due_ms == 57);

    /* from the rules of keys, at the moment of the tick; without -to, to itself */
    s.count = 0;
    dgx_ge_actor_start(&cat, cats, SCRIPTS_CAT_SCRIPT_SIT, 0, 0, 100);
    dgx_ge_actor_start(&mouse, mice, SCRIPTS_MOUSE_SCRIPT_WAITS, 0, 40, 100);
    dgx_ge_input_update(&in, DGX_GE_KEY_A);
    CHECK(dgx_ge_actor_control(&mouse, &in, 130, pass_on, &s) && mouse.script == SCRIPTS_MOUSE_SCRIPT_WARNS);
    CHECK(s.count == 7 && was_said(&s, 0, DGX_GE_ANIM_SEND, SCRIPTS_EVENT_PURR, SCRIPTS_WHO_CAT, 130) && cat.entered_ms == 130);
    CHECK(was_said(&s, 1, DGX_GE_ANIM_TELL, SCRIPTS_EVENT_PUSH, 0, 130) && was_said(&s, 2, DGX_GE_ANIM_TALK, 0, SCRIPTS_BLOB_PAGE, 130));
    CHECK(dgx_ge_anim_said(0) == 0);

    /* a table shorter than the names of the pack, none at all */
    CHECK(dgx_ge_anim_said_send(NULL, 0, DGX_GE_ANIM_SEND, SCRIPTS_EVENT_PURR, 0));
    game_ends(&g);
}

/* what the mouse says is for the one it holds, or is written down */
static void hand_on(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    game_t *g = ctx;
    if (what == DGX_GE_ANIM_HELD) CHECK(value == SCRIPTS_EVENT_PURR && dgx_ge_anim_said(0) == 3);
    g->heard.sent += what == DGX_GE_ANIM_HELD;
    CHECK(dgx_ge_anim_said_held(a, what, value, at_ms, hear, &g->heard) == (what == DGX_GE_ANIM_HELD));
}

/* an event sent to the one held at a point, from a step and from the rules of keys; with nobody there nothing is said */
static void to_held(void)
{
    game_t         g;
    dgx_ge_actor_t cat, mouse;
    dgx_ge_input_t in = {0};

    game_begins(&g);
    const dgx_ge_anim_t *cats = dgx_ge_kind(&g.kinds, SCRIPTS_BLOB_CAT), *mice = dgx_ge_kind(&g.kinds, SCRIPTS_BLOB_MOUSE);
    CHECK(cats && mice);
    dgx_ge_input_update(&in, DGX_GE_KEY_B);
    for (int way = 0; way < 6; ++way) {
        const bool     keys = way & 1;
        const int      at   = way < 2 ? 3 : 2; /* held where it is sent, elsewhere, not at all */
        const uint32_t t    = 100 * (uint32_t)way;
        dgx_ge_actor_start(&cat, cats, SCRIPTS_CAT_SCRIPT_SIT, 0, 0, t);
        dgx_ge_actor_start(&mouse, mice, SCRIPTS_MOUSE_SCRIPT_WAITS, 0, 40, t);
        dgx_ge_actor_advance(&cat, t, hear, &g.heard);
        dgx_ge_actor_advance(&mouse, t, hand_on, &g);
        if (way < 4) CHECK(dgx_ge_actor_hold(&mouse, at, &cat));
        g.heard.sent = 0;
        if (keys) dgx_ge_actor_control(&mouse, &in, t + 30, hand_on, &g);
        else CHECK(dgx_ge_actor_event(&mouse, SCRIPTS_EVENT_PURR, t + 30, hand_on, &g));
        CHECK(g.heard.sent == (at == 3) && (cat.script != SCRIPTS_CAT_SCRIPT_SIT) == (at == 3));
        if (at == 3) CHECK(cat.entered_ms == t + 30);
        CHECK(mouse.script == (keys ? SCRIPTS_MOUSE_SCRIPT_WAITS : SCRIPTS_MOUSE_SCRIPT_PETS));
    }
    game_ends(&g);
}

/* a page of settings whose control is a kind of actors: its range is that of the values its params begin with, all 32 bits of them */
static void control(void)
{
    game_t          g;
    dgx_ge_dialog_t page;
    dgx_ge_talk_t   talk;
    size_t          size;
    int             value = 0, least = 0, most = 0, step = 0, image = -1;

    game_begins(&g);
    const uint8_t *blob = dgx_ge_pack_blob(&g.pack.pack, SCRIPTS_BLOB_PAGE, &size);
    CHECK(dgx_ge_dialog_open(&page, blob, size));
    page.scripts = &g.scripts;
    dgx_ge_talk_start(&talk, &page, &(dgx_ge_cast_t){.kinds = &g.kinds}, 0, 0, 0, NULL, NULL);
    CHECK(talk.state == DGX_GE_TALK_CHOOSING && dgx_ge_talk_control(&talk, 0, &image) && image == SCRIPTS_IMG_CAT_SIT);
    CHECK(dgx_ge_talk_control_range(&talk, 0, &value, &least, &most, &step));
    CHECK(value == 3 && least == -2 && most == 100000 && step == 2);
    game_ends(&g);
}

/* the command of the game itself */
static int lamp_light;

dgx_tcl_status_t test_lamp(dgx_tcl_call_t *call, int32_t light)
{
    (void)call;
    lamp_light = light;
    return DGX_TCL_OK;
}

/* another, which sends its event to an actor at the moment of the script: whom, and what was seen as it was called */
static struct {
    dgx_ge_actor_t *whom;
    int32_t         event, line;
    uint32_t        at_ms;
    int             told; /* the params told to the game before it */
    int             count;
} rouse;
static int told_params;

static void hear_params(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    (void)a, (void)value, (void)at_ms, (void)ctx;
    told_params += what == DGX_GE_ANIM_PARAM;
}

dgx_tcl_status_t test_rouse(dgx_tcl_call_t *call, int32_t e, int32_t line)
{
    int32_t          event;
    dgx_tcl_status_t end;
    if (!dgx_ge_command_step(call, "rouse", &end)) return end;
    if (!dgx_ge_command_event(call, "rouse", e, &event)) return DGX_TCL_ERROR;
    rouse.event = event, rouse.line = line, rouse.at_ms = dgx_ge_command_moment(call), rouse.told = told_params, rouse.count++;
    dgx_ge_actor_event(rouse.whom ? rouse.whom : dgx_ge_command_actor(call), event, rouse.at_ms, hear_params, NULL);
    return DGX_TCL_OK;
}

/* what the scripts print, and whom the function of the game was called for */
static char  printed[64];
static void *printed_for;

static void on_output(void *arg, const char *text, size_t len)
{
    printed_for = arg;
    snprintf(printed, sizeof printed, "%.*s", (int)len, text);
}

/* an interpreter the game sets up, the errors and the output of its scripts the game's */
static void own_begins(dgx_tcl_t *tcl, dgx_tcl_memory_t *memory)
{
    *memory                       = (dgx_tcl_memory_t)DGX_TCL_MEMORY_HEAP(MEMORY);
    const dgx_tcl_config_t config = {.memory = memory, .output = on_output, .error = on_error, .arg = tcl};
    CHECK(dgx_tcl_init(tcl, &config) == DGX_TCL_OK);
}

/* in an interpreter of the game, beside a command of its own; the same scripts without the command are refused */
static void two_ways(void)
{
    dgx_tcl_t        tcl;
    dgx_tcl_memory_t memory;
    loaded_t         p;
    dgx_ge_scripts_t scripts;
    dgx_ge_anim_t    kind;
    dgx_ge_actor_t   a;

    read_pack(&p, "own", 0);
    CHECK(!dgx_ge_scripts_open(&scripts, &p.pack, OWN_BLOB_SCRIPTS, MEMORY, NULL) && !scripts.tcl);
    own_begins(&tcl, &memory);
    CHECK(dgx_tcl_add_commands(&tcl, &test_commands, NULL) == DGX_TCL_OK);
    errors = 0;
    CHECK(dgx_ge_scripts_load(&scripts, &tcl, &p.pack, OWN_BLOB_SCRIPTS, NULL) && scripts.tcl == &tcl && errors == 0);
    /* the top of the scripts prints to the game; a command of a step has no actor there */
    CHECK(!strncmp(printed, "lit:rouse: no actor runs this script", 36) && printed_for == &tcl);
    CHECK(tcl.config.error == on_error && tcl.config.output == on_output && tcl.config.arg == &tcl);
    CHECK(dgx_ge_scripts_kind(&scripts, &kind, OWN_BLOB_LAMP));
    dgx_ge_actor_start(&a, &kind, OWN_LAMP_SCRIPT_BURNS, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, NULL, NULL);
    CHECK(lamp_light == 40 && a.params[OWN_LAMP_PARAM_LIT] == 20 && a.image == OWN_IMG_CAT_SIT);

    /* an event as the script names it, by its number in the pack, at the moment of the step; what the script changed told before */
    dgx_ge_actor_t b;
    dgx_ge_input_t in = {0};
    CHECK(OWN_EVENT_GUST == 2 && OWN_LAMP_EVENT_GUST == 2);
    dgx_ge_actor_start(&b, &kind, OWN_LAMP_SCRIPT_WAITS, 0, 0, 0);
    dgx_ge_actor_advance(&b, 10, hear_params, NULL);
    dgx_ge_actor_start(&a, &kind, OWN_LAMP_SCRIPT_STIRS, 0, 0, 40);
    rouse.whom = &b, told_params = 0;
    dgx_ge_actor_advance(&a, 60, hear_params, NULL);
    CHECK(rouse.count == 1 && rouse.event == OWN_EVENT_GUST && rouse.line == 7 && rouse.at_ms == 40 && rouse.told == 1 && told_params == 2);
    CHECK(b.script == OWN_LAMP_SCRIPT_BLOWN && b.entered_ms == 40 && a.script == OWN_LAMP_SCRIPT_STIRS && a.due_ms == 140);
    /* to the actor itself: into the script it leads to before the next frame */
    rouse.whom = NULL;
    dgx_ge_actor_start(&a, &kind, OWN_LAMP_SCRIPT_SHAKES, 0, 0, 200);
    dgx_ge_actor_advance(&a, 200, hear_params, NULL);
    CHECK(rouse.count == 2 && a.script == OWN_LAMP_SCRIPT_BLOWN && a.due_ms == 230 && a.entered_ms == 200);
    /* a number that is no event of the kind; in the rules of keys */
    errors = 0, rouse.count = 0;
    dgx_ge_actor_start(&a, &kind, OWN_LAMP_SCRIPT_NUMBERS, 0, 0, 300);
    dgx_ge_actor_advance(&a, 300, hear_params, NULL);
    CHECK(rouse.count == 0 && errors == 1 && strstr(last_error, "rouse: no event 5") && a.holding);
    dgx_ge_actor_start(&a, &kind, OWN_LAMP_SCRIPT_WAITS, 0, 0, 400);
    dgx_ge_actor_control(&a, &in, 400, hear_params, NULL);
    CHECK(rouse.count == 0 && errors == 2 && strstr(last_error, "rouse: not in a method the engine calls"));
    dgx_ge_scripts_close(&scripts);
    CHECK(!scripts.tcl && tcl.modules != NULL && memory.used > 0); /* the interpreter stays the game's */
    dgx_tcl_deinit(&tcl);
    CHECK(memory.used == 0);
    drop_pack(&p);

    /* the variables of the game, through such an interpreter */
    dgx_ge_vars_t vars;
    read_pack(&p, "scripts", 0);
    CHECK(vars_of(&vars, &p));
    own_begins(&tcl, &memory);
    CHECK(dgx_ge_scripts_load(&scripts, &tcl, &p.pack, SCRIPTS_BLOB_SCRIPTS, &vars));
    CHECK(dgx_ge_scripts_kind(&scripts, &kind, SCRIPTS_BLOB_DOOR));
    dgx_ge_actor_start(&a, &kind, SCRIPTS_DOOR_SCRIPT_OPENS, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, NULL, NULL);
    CHECK(vars.values[SCRIPTS_GAME_VAR_SCORE] == 6);
    fprintf(stderr, "the scripts of scripts.pack take %u bytes of the interpreter's heap, %u at most\n", (unsigned)memory.used, (unsigned)memory.peak);
    dgx_ge_scripts_close(&scripts);
    dgx_tcl_deinit(&tcl);

    /* the top of the scripts ends with an error: the game's function has it, and the scripts are refused */
    loaded_t bad;
    read_pack(&bad, "fails", 0);
    own_begins(&tcl, &memory);
    errors = 0;
    CHECK(!dgx_ge_scripts_load(&scripts, &tcl, &bad.pack, FAILS_BLOB_SCRIPTS, NULL) && !scripts.tcl);
    CHECK(errors == 1 && !strcmp(last_error, "no oil") && tcl.config.error == on_error && tcl.config.output == on_output && tcl.config.arg == &tcl);
    dgx_tcl_deinit(&tcl);
    drop_pack(&bad);
    dgx_ge_vars_free(&vars);
    drop_pack(&p);
}

/* an opening that is refused, for the lines of the log it writes */
typedef struct {
    const dgx_ge_pack_t *pack;
    int                  blob;
    size_t               memory;
    dgx_ge_vars_t       *vars;
} opening_t;

static void refuse(void *arg)
{
    const opening_t *o = arg;
    dgx_ge_scripts_t s;
    memset(&s, 0xA5, sizeof s);
    CHECK(!dgx_ge_scripts_open(&s, o->pack, o->blob, o->memory, o->vars));
    CHECK(!s.tcl && !s.pack);
    dgx_ge_scripts_close(&s);
}

/* refused for one cause, which one line of the log has */
static bool refused_with(const opening_t *o, const char *text)
{
    return log_lines_with(refuse, (void *)o, text) == 1;
}

static void refused(void)
{
    loaded_t      p, bad;
    dgx_ge_vars_t vars, unnamed;
    size_t        size;

    /* a pack at an address no module is read at */
    for (unsigned off = 1; off <= 3; off++) {
        read_pack(&bad, "scripts", off);
        CHECK(vars_of(&vars, &bad));
        CHECK(refused_with(&(opening_t){&bad.pack, SCRIPTS_BLOB_SCRIPTS, MEMORY, &vars},
                           "the pack must lie at an address divisible by 4: embed it with dgx_ge_embed_pack()"));
        dgx_ge_vars_free(&vars);
        drop_pack(&bad);
    }

    read_pack(&p, "scripts", 0);
    CHECK(vars_of(&vars, &p));
    /* no blob; a blob of something else */
    char none[40];
    snprintf(none, sizeof none, "the pack has no blob %d", SCRIPTS_BLOB_COUNT);
    CHECK(refused_with(&(opening_t){&p.pack, SCRIPTS_BLOB_COUNT, MEMORY, &vars}, none));
    CHECK(refused_with(&(opening_t){&p.pack, -1, MEMORY, &vars}, "the pack has no blob -1"));
    CHECK(refused_with(&(opening_t){&p.pack, SCRIPTS_BLOB_STRINGS, MEMORY, &vars}, "module refused: "));
    /* no memory, at whatever step it ends */
    CHECK(refused_with(&(opening_t){&p.pack, SCRIPTS_BLOB_SCRIPTS, 1024, &vars}, "memory"));
    for (size_t memory = 256; memory < MEMORY; memory += 128) {
        dgx_ge_scripts_t s;
        if (dgx_ge_scripts_open(&s, &p.pack, SCRIPTS_BLOB_SCRIPTS, memory, &vars)) {
            dgx_ge_scripts_close(&s);
            CHECK(memory > 1024);
            break;
        }
        CHECK(memory + 128 < MEMORY);
    }
    /* the variables the scripts name: not given, or without their names, as an older pack has them */
    CHECK(refused_with(&(opening_t){&p.pack, SCRIPTS_BLOB_SCRIPTS, MEMORY, NULL}, "the pack has 2 variables of the game, 0 are given"));
    static const uint8_t old[] = {'D', 'G', 'V', 'R', 1, 0, 2, 0, 5, 0, 0, 0, 3, 0, 0, 0};
    CHECK(dgx_ge_vars_open(&unnamed, old, sizeof old) && unnamed.count == 2 && unnamed.values[1] == 3);
    CHECK(refused_with(&(opening_t){&p.pack, SCRIPTS_BLOB_SCRIPTS, MEMORY, &unnamed}, "names of the variables"));
    dgx_ge_vars_free(&unnamed);

    /* every byte in 97 of the module spoiled, and one of them at a time: refused, or a module still, whose kinds open or do not */
    read_pack(&bad, "scripts", 0);
    uint8_t *module = blob_of(&bad, SCRIPTS_BLOB_SCRIPTS, &size);
    int      opened = 0, tried = 0;
    for (size_t i = 0; i < size; i += 97, tried++) {
        dgx_ge_scripts_t s;
        module[i] ^= 0xFF;
        if (dgx_ge_scripts_open(&s, &bad.pack, SCRIPTS_BLOB_SCRIPTS, MEMORY, &vars)) {
            dgx_ge_anim_t kind;
            opened++;
            dgx_ge_scripts_kind(&s, &kind, SCRIPTS_BLOB_DOOR);
        }
        dgx_ge_scripts_close(&s);
        module[i] ^= 0xFF;
    }
    CHECK(tried > 10 && opened < tried);
    for (size_t i = 0; i < size; i += 97) module[i] ^= 0xFF;
    CHECK(refused_with(&(opening_t){&bad.pack, SCRIPTS_BLOB_SCRIPTS, MEMORY, &vars}, "module refused: "));
    drop_pack(&bad);

    /* a command the firmware has not */
    read_pack(&bad, "own", 0);
    CHECK(refused_with(&(opening_t){&bad.pack, OWN_BLOB_SCRIPTS, MEMORY, NULL}, "\"rouse\""));
    drop_pack(&bad);

    /* the top of the scripts: an error, with its place, from the module or from the tables of lines beside it; a wait; no end */
    read_pack(&bad, "fails", 0);
    CHECK(refused_with(&(opening_t){&bad.pack, FAILS_BLOB_SCRIPTS, MEMORY, NULL}, "LAMP.tcl:7: no oil"));
    drop_pack(&bad);
    read_pack(&bad, "fails_short", 0);
    CHECK(refused_with(&(opening_t){&bad.pack, FAILS_BLOB_SCRIPTS, MEMORY, NULL}, "no oil"));
    CHECK(refused_with(&(opening_t){&bad.pack, FAILS_BLOB_SCRIPTS, MEMORY, NULL}, "LAMP.tcl"));
    drop_pack(&bad);
    read_pack(&bad, "waits", 0);
    CHECK(refused_with(&(opening_t){&bad.pack, FAILS_BLOB_SCRIPTS, MEMORY, NULL}, "the top of the scripts does not end"));
    drop_pack(&bad);
    read_pack(&bad, "endless", 0);
    CHECK(refused_with(&(opening_t){&bad.pack, FAILS_BLOB_SCRIPTS, MEMORY, NULL}, "the top of the scripts does not end"));
    drop_pack(&bad);
    dgx_ge_vars_free(&vars);
    drop_pack(&p);
}

/* the names of the variables, cut and spoiled; more variables than the scripts can name */
static void variables_spoiled(void)
{
    loaded_t      p;
    dgx_ge_vars_t vars;
    size_t        size;

    read_pack(&p, "scripts", 0);
    uint8_t *const blob = blob_of(&p, SCRIPTS_BLOB_VARIABLES, &size);
    CHECK(size == 8 + 8 + 6 + 6 && blob[4] == 2);
    for (size_t cut = 0; cut < size; cut++) CHECK(!dgx_ge_vars_open(&vars, blob, cut) && !vars.values && !vars.count);
    blob[size - 1] = 'x';
    CHECK(!vars_of(&vars, &p));
    drop_pack(&p);

    read_pack(&p, "fails", 0); /* a pack that has none itself */
    uint8_t many[8 + 256 * 6] = {'D', 'G', 'V', 'R', 2, 0, 0, 1};
    for (int i = 0; i < 256; i++) many[8 + 256 * 4 + 2 * i] = 'v';
    CHECK(dgx_ge_vars_open(&vars, many, sizeof many) && vars.count == 256);
    CHECK(refused_with(&(opening_t){&p.pack, FAILS_BLOB_SCRIPTS, MEMORY, &vars}, "256 variables of the game"));
    dgx_ge_vars_free(&vars);
    drop_pack(&p);
}

/* the kinds a game asks for each frame */
static void frames(void *arg)
{
    dgx_ge_kinds_t *kinds = arg;
    for (int i = 0; i < 20; i++) {
        CHECK(!dgx_ge_kind(kinds, SCRIPTS_BLOB_DOOR) && !dgx_ge_kind(kinds, SCRIPTS_BLOB_MOUSE));
        CHECK((dgx_ge_kind(kinds, SCRIPTS_BLOB_CAT) != NULL) == (kinds->scripts != NULL)); /* a good one, where there are scripts */
    }
}

/* a kind that is refused is remembered: tried once, told of once; a new opening of the kinds knows nothing of it */
static void refused_once(void)
{
    loaded_t         p;
    dgx_ge_vars_t    vars;
    dgx_ge_kinds_t   kinds;
    dgx_ge_scripts_t scripts;
    size_t           size;

    read_pack(&p, "scripts", 0);
    CHECK(vars_of(&vars, &p));
    /* no scripts given */
    CHECK(dgx_ge_kinds_init(&kinds, &p.pack, 3) && !kinds.scripts);
    CHECK(log_lines_with(frames, &kinds, "blob 1") == 1);
    dgx_ge_kinds_free(&kinds);
    CHECK(dgx_ge_kinds_init(&kinds, &p.pack, 3));
    CHECK(log_lines_with(frames, &kinds, "") == 6); /* two lines of each of the three */
    dgx_ge_kinds_free(&kinds);

    /* blobs that are wrong: classes the module has not */
    blob_of(&p, SCRIPTS_BLOB_DOOR, &size)[19]  = 0x77;
    blob_of(&p, SCRIPTS_BLOB_MOUSE, &size)[19] = 0x77;
    CHECK(dgx_ge_scripts_open(&scripts, &p.pack, SCRIPTS_BLOB_SCRIPTS, MEMORY, &vars));
    static const struct {
        const char *text;
        int         lines;
    } told[] = {{"blob 1", 1}, {"blob 5", 1}, {"is not in the module", 2}, {"", 4}};
    for (int i = 0; i < 4; i++) {
        CHECK(dgx_ge_kinds_init(&kinds, &p.pack, 3));
        kinds.scripts = &scripts;
        CHECK(log_lines_with(frames, &kinds, told[i].text) == told[i].lines);
        dgx_ge_kinds_free(&kinds);
    }
    blob_of(&p, SCRIPTS_BLOB_DOOR, &size)[19] = 0;
    CHECK(dgx_ge_kinds_init(&kinds, &p.pack, 3));
    kinds.scripts = &scripts;
    CHECK(dgx_ge_kind(&kinds, SCRIPTS_BLOB_DOOR) != NULL);
    dgx_ge_kinds_free(&kinds);
    dgx_ge_scripts_close(&scripts);
    dgx_ge_vars_free(&vars);
    drop_pack(&p);
}

static int pressed; /* the cell the rules of a map press, -1 none */

static void rules_said(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    (void)a, (void)value, (void)at_ms, (void)ctx;
    if (what == DGX_GE_ANIM_PRESS) pressed = dgx_ge_anim_said(0);
}

/* the rules of maps: a kind that several maps name, each map with an actor of its own */
static void rules_of_maps(void)
{
    loaded_t         p;
    dgx_ge_scripts_t scripts;
    dgx_ge_kinds_t   kinds;
    dgx_ge_graph_t   g;
    dgx_ge_actor_t   attic, cellar, hall;
    size_t           size;
    int              data, level, same, own, none;

    read_pack(&p, "ruled", 0);
    CHECK(dgx_ge_scripts_open(&scripts, &p.pack, RULED_BLOB_SCRIPTS, MEMORY, NULL));
    CHECK(dgx_ge_kinds_init(&kinds, &p.pack, 4));
    kinds.scripts       = &scripts;
    const uint8_t *blob = dgx_ge_pack_blob(&p.pack, RULED_BLOB_WORLD, &size);
    CHECK(dgx_ge_graph_open(&g, blob, size));
    CHECK(dgx_ge_graph_map(&g, RULED_WORLD_MAP_ATTIC, &data, &level) && level == RULED_BLOB_LEVEL && data == -1);
    CHECK(dgx_ge_graph_map(&g, RULED_WORLD_MAP_CELLAR, &data, &same) && same == level);
    CHECK(dgx_ge_graph_map(&g, RULED_WORLD_MAP_HALL, &data, &own) && own == RULED_BLOB_HALL);
    CHECK(dgx_ge_graph_map(&g, RULED_WORLD_MAP_YARD, &data, &none) && none == -1);
    dgx_ge_actor_start(&attic, dgx_ge_kind(&kinds, level), 0, 0, 0, 0);
    dgx_ge_actor_start(&cellar, dgx_ge_kind(&kinds, same), 0, 0, 0, 0);
    dgx_ge_actor_start(&hall, dgx_ge_kind(&kinds, own), 0, 0, 0, 0);
    CHECK(dgx_ge_graph_rule(&attic, RULED_EVENT_DEATH, 100, NULL, NULL) == RULED_WORLD_EXIT_CHECKPOINT);
    CHECK(dgx_ge_graph_rule(&attic, RULED_EVENT_DEATH, 200, NULL, NULL) == RULED_WORLD_EXIT_CHECKPOINT);
    /* the other map counts its own */
    CHECK(dgx_ge_graph_rule(&cellar, RULED_EVENT_DEATH, 250, NULL, NULL) == RULED_WORLD_EXIT_CHECKPOINT);
    CHECK(dgx_ge_graph_rule(&attic, RULED_EVENT_DEATH, 300, NULL, NULL) == RULED_WORLD_EXIT_START && attic.params[RULED_LEVEL_PARAM_DEATHS] == 0);
    CHECK(dgx_ge_graph_rule(&attic, RULED_EVENT_DEATH, 400, NULL, NULL) == RULED_WORLD_EXIT_CHECKPOINT);
    CHECK(cellar.params[RULED_LEVEL_PARAM_DEATHS] == 1);
    pressed = -1;
    CHECK(dgx_ge_graph_rule(&attic, RULED_EVENT_END, 500, rules_said, NULL) == RULED_WORLD_EXIT_NEXT && pressed == -1);
    CHECK(dgx_ge_graph_rule(&hall, RULED_EVENT_END, 500, rules_said, NULL) == RULED_WORLD_EXIT_NEXT && pressed == 9);
    CHECK(dgx_ge_graph_rule(&hall, RULED_EVENT_DEATH, 600, NULL, NULL) == RULED_WORLD_EXIT_CHECKPOINT);
    CHECK(dgx_ge_graph_rule(&attic, -1, 650, rules_said, NULL) == -1);
    dgx_ge_kinds_free(&kinds);
    dgx_ge_scripts_close(&scripts);
    drop_pack(&p);
}

/* a save is known by the pack it was made with, the scripts of which are in it: another constant in one, another pack */
static void load_saves(void *arg)
{
    const loaded_t *packs = arg;
    uint8_t         buffer[256];
    dgx_ge_save_t   save;
    dgx_ge_load_t   load;
    dgx_ge_vars_t   vars;
    uint32_t        then = 0;

    CHECK(vars_of(&vars, &packs[0]));
    dgx_ge_save_begin(&save, buffer, sizeof buffer, dgx_ge_pack_id(&packs[0].pack), 1234);
    dgx_ge_vars_save(&vars, &save);
    const size_t size = dgx_ge_save_end(&save);
    CHECK(size != 0);
    CHECK(dgx_ge_load_open(&load, buffer, size, dgx_ge_pack_id(&packs[0].pack), &then) && then == 1234 && dgx_ge_vars_load(&vars, &load));
    CHECK(!dgx_ge_load_open(&load, buffer, size, dgx_ge_pack_id(&packs[1].pack), &then));
    dgx_ge_vars_free(&vars);
}

static void saved(void)
{
    loaded_t packs[2];
    size_t   size[2];

    read_pack(&packs[0], "scripts", 0);
    read_pack(&packs[1], "changed", 0);
    /* nothing but the module differs */
    const uint8_t *was = blob_of(&packs[0], SCRIPTS_BLOB_SCRIPTS, &size[0]), *now = blob_of(&packs[1], SCRIPTS_BLOB_SCRIPTS, &size[1]);
    CHECK(packs[0].size == packs[1].size && size[0] == size[1] && memcmp(was, now, size[0]) != 0);
    CHECK(dgx_ge_pack_id(&packs[0].pack) != 0 && dgx_ge_pack_id(&packs[0].pack) != dgx_ge_pack_id(&packs[1].pack));
    CHECK(log_lines_with(load_saves, packs, "") == 0);
    drop_pack(&packs[0]);
    drop_pack(&packs[1]);
}

int main(int argc, char **argv)
{
    if (argc < 2) return fprintf(stderr, "usage: %s <the directory of the packs>\n", argv[0]), 2;
    folder = argv[1];
    opens_the_scripts();
    variables();
    again();
    one_another();
    to_others();
    to_held();
    control();
    two_ways();
    rules_of_maps();
    refused();
    variables_spoiled();
    refused_once();
    saved();
    CHECK(dgx_ge_game_vars == NULL);
    CHECK_DONE();
}
