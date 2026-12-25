/*
 * The Tcl of DGX in the host tests, and the command set of an actor (the .tcmd files of src/tcl): the interpreter takes the sets of
 * the actor, its music and its timers, loads a module whose class HOP has a method that pauses on a frame, and finds
 * the class. The module is build/tcl_hop.dgxt, which the Makefile compiles from tcl_hop.tcl. Then actors of the class
 * STEP step by their light contexts: a frame pauses one for its time, the end of a method is the end of its script.
 * The variables of a game are linked to the scripts as ::game (tcl_game.tcmd names the first of them). The lives of
 * cells (tcl_lives.tcl) are played beside the same lives of DGAN (tcl_spike.anim, tcl_gate.anim). The example in the
 * description of the actor's commands is compiled with the rest and played.
 * Built twice: with both machines of actors, and without that of .anim (DGX_GE_ANIM 0), where nothing is left to compare
 * the actors of Tcl with, and a kind of .anim is refused.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_tcl.h"
#include "dgx_ge_cells.h"
#include "dgx_ge_expr.h"
#include "dgx_ge_input.h"
#include "dgx_ge_mask.h"
#include "dgx_ge_pack.h"
#include "dgx_ge_pockets.h"
#include "dgx_ge_save.h"
#include "dgx_ge_script.h"
#include "dgx_ge_scripts.h"
#include "dgx_ge_shots.h"
#include "dgx_ge_world.h"
#include "dgx_ge_actor_tcl.h"
#include "dgx_ge_music_tcl.h"
#include "dgx_ge_timer_tcl.h"
#include "dgx_ge_game.h"
#include "tcl_game_desc.h"
#include "hello_bot.h"
#include "hello_pack.h"
#include "lives.h"
/* the numbers of a pack with kinds of .anim, for its pictures, and its kinds to be refused: its header would stop a build that has no machine for them */
#pragma push_macro("DGX_GE_ANIM")
#undef DGX_GE_ANIM
#include "test_pack.h"
#pragma pop_macro("DGX_GE_ANIM")

typedef struct {
    dgx_ge_actor_t *actor;
    uint32_t        until;
} advancing_t;

/* the actor moved on by 50 ms at a time, up to until */
static void advance_by_50(void *arg)
{
    advancing_t *a = arg;
    for (uint32_t t = 50; t <= a->until; t += 50) dgx_ge_actor_advance(a->actor, t, NULL, NULL);
}

/* two frames of 100 ms and a move after each: the method ends, and the script is entered again at that moment */
static void repeats_by_end(dgx_ge_anim_t *kind)
{
    dgx_ge_actor_t a;
    int            frames = 0, last = -1, seen[16];

    dgx_ge_actor_start(&a, kind, 0, 0, 0, 0);
    for (uint32_t t = 0; t < 1000; t += 50) {
        dgx_ge_actor_advance(&a, t, NULL, NULL);
        if ((int)a.due_ms != last) {
            last = (int)a.due_ms;
            if (frames < 16) seen[frames] = a.image;
            frames++;
        }
    }
    CHECK(frames == 10);
    for (int i = 0; i < frames && i < 16; i++) CHECK(seen[i] == (i % 2 ? 2 : 1));
    dgx_ge_actor_advance(&a, 1000, NULL, NULL);
    CHECK(dgx_ge_actor_x(&a) == 20);
    CHECK(a.image == 1);
    CHECK(!a.holding);
    CHECK(a.script == 0);
}

/* a method with no frame that ends: the actor holds after one turn, the log told once */
static void holds_without_frame(dgx_ge_anim_t *kind)
{
    dgx_ge_actor_t a, b;
    advancing_t    first = {&a, 1000}, second = {&b, 1000};

    dgx_ge_actor_start(&a, kind, 1, 0, 0, 0);
    CHECK(log_lines_with(advance_by_50, &first, "ended with no frame") == 1);
    CHECK(a.holding);
    CHECK(a.flip);
    CHECK(a.image == -1);
    dgx_ge_actor_start(&b, kind, 1, 0, 0, 0);
    CHECK(log_lines_with(advance_by_50, &second, "ended with no frame") == 0);
    CHECK(b.holding && b.flip);
}

/* a Tcl error after a frame: the actor holds on that frame, the error function told */
static void error_holds(dgx_ge_anim_t *kind)
{
    dgx_ge_actor_t a;

    errors = 0;
    dgx_ge_actor_start(&a, kind, 2, 0, 0, 0);
    for (uint32_t t = 0; t <= 200; t += 50) dgx_ge_actor_advance(&a, t, NULL, NULL);
    CHECK(a.holding);
    CHECK(a.image == 1);
    CHECK(dgx_ge_actor_x(&a) == 0);
    CHECK(errors == 1);
    errors = 0;
}

/* the actors of the class STEP */
static void steps(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[] = {"walk", "turn", "bad"};
    dgx_ge_anim_t            kind;

    kind_of(&kind, tcl, unit, procs, "STEP", names, 3, (test_kind_t){0});
    repeats_by_end(&kind);
    holds_without_frame(&kind);
    error_holds(&kind);
}

/* the scripts of the class GO by their numbers, and its events */
enum { GO_WALK, GO_STAND, GO_STRIDE, GO_HOP, GO_FALL, GO_SHOUT, GO_REST, GO_STAY, GO_LOOP, GO_SCRIPTS };
enum { EV_STOP, EV_HIT, EV_POKE, EV_COUNT };

/* the actor advanced to each of the moments from..until, step ms apart */
static void advance_to(dgx_ge_actor_t *a, uint32_t from, uint32_t until, uint32_t step, dgx_ge_anim_say_fn say, void *ctx)
{
    for (uint32_t t = from; t <= until; t += step) dgx_ge_actor_advance(a, t, say, ctx);
}

/* an event for the end of the script, sent in the middle of a method: taken where the method ends */
static void end_at_method_end(const dgx_ge_anim_t *kind)
{
    dgx_ge_actor_t a;

    dgx_ge_actor_start(&a, kind, GO_WALK, 0, 0, 0);
    advance_to(&a, 0, 150, 50, NULL, NULL);
    CHECK(dgx_ge_actor_event(&a, EV_STOP, 150, NULL, NULL));
    CHECK(a.script == GO_WALK);
    dgx_ge_actor_advance(&a, 199, NULL, NULL);
    CHECK(a.script == GO_WALK && a.image == 2);
    dgx_ge_actor_advance(&a, 200, NULL, NULL);
    CHECK(a.script == GO_STAND);
    CHECK(a.image == 9);
    CHECK(a.entered_ms == 200);
    CHECK(dgx_ge_actor_x(&a) == 4);
    CHECK(a.pending == 0);
}

/* an event for a branch point: taken at the branch of the method, the rest of it not made */
static void branch_point(const dgx_ge_anim_t *kind)
{
    dgx_ge_actor_t a;

    dgx_ge_actor_start(&a, kind, GO_STRIDE, 0, 0, 0);
    advance_to(&a, 0, 100, 20, NULL, NULL);
    CHECK(dgx_ge_actor_event(&a, EV_STOP, 100, NULL, NULL));
    dgx_ge_actor_advance(&a, 159, NULL, NULL);
    CHECK(a.script == GO_STRIDE && a.image == 2);
    dgx_ge_actor_advance(&a, 160, NULL, NULL);
    CHECK(a.script == GO_STAND);
    CHECK(a.image == 9);
    CHECK(a.entered_ms == 160);
    CHECK(dgx_ge_actor_x(&a) == 4);
}

typedef struct {
    dgx_ge_actor_t *other; /* the one signal 2 sends hit to */
    int             said, meant; /* the signals heard, and the hits the other took */
} saying_t;

/* signal 1: hit to the actor itself, at once; signal 2: hit to the other one */
static void say_hit(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    saying_t *s = ctx;
    if (what != DGX_GE_ANIM_SIGNAL) return;
    s->said++;
    if (value == 1) dgx_ge_actor_event(actor, EV_HIT, at_ms, say_hit, ctx);
    if (value == 2 && s->other && dgx_ge_actor_event(s->other, EV_HIT, at_ms, say_hit, ctx)) s->meant++;
}

/* an event at once that the actor's own signal makes the game send: the new script from the moment of the step, the
   rest of the step not made */
static void now_from_own_step(const dgx_ge_anim_t *kind)
{
    dgx_ge_actor_t a;
    saying_t       s = {NULL, 0, 0};

    dgx_ge_actor_start(&a, kind, GO_HOP, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, say_hit, &s);
    CHECK(s.said == 1);
    CHECK(a.script == GO_FALL);
    CHECK(a.entered_ms == 0);
    CHECK(dgx_ge_actor_x(&a) == 0);
    CHECK(a.image == 3);
    CHECK(a.due_ms == 100);
    CHECK(a.now[0] == 0);
}

/* the signal of one actor makes the game send an event at once to another of Tcl: the other steps inside the step of
   the first, into its new script at that moment */
static void now_to_another(const dgx_ge_anim_t *kind)
{
    dgx_ge_actor_t a, b;
    saying_t       s = {&b, 0, 0};

    errors = 0;
    dgx_ge_actor_start(&b, kind, GO_REST, 0, 0, 0);
    advance_to(&b, 0, 40, 20, NULL, NULL);
    dgx_ge_actor_start(&a, kind, GO_SHOUT, 0, 0, 40);
    dgx_ge_actor_advance(&a, 40, say_hit, &s);
    CHECK(s.said == 1 && s.meant == 1);
    CHECK(a.script == GO_SHOUT && a.image == 1 && a.due_ms == 140);
    CHECK(b.script == GO_FALL);
    CHECK(b.image == 3);
    CHECK(b.entered_ms == 40);
    CHECK(b.due_ms == 140);
    CHECK(!b.holding);
    CHECK(errors == 0);
    dgx_ge_actor_advance(&a, 240, say_hit, &s);
    dgx_ge_actor_advance(&b, 240, NULL, NULL);
    /* shouted again at 140 and 240: the other, falling, has no rule for a hit there */
    CHECK(s.said == 3 && s.meant == 1);
    CHECK(a.image == 1 && a.due_ms == 340 && !a.holding);
    CHECK(b.image == 3 && b.due_ms == 340 && !b.holding);
}

/* a hold stays on its frame until an event its rules name comes; one waiting for the end is taken at the hold */
static void holds(const dgx_ge_anim_t *kind)
{
    dgx_ge_actor_t a;

    dgx_ge_actor_start(&a, kind, GO_STAY, 0, 0, 0);
    advance_to(&a, 0, 500, 50, NULL, NULL);
    CHECK(a.holding);
    CHECK(a.image == 4);
    CHECK(a.due_ms == 100);
    CHECK(a.script == GO_STAY);
    CHECK(dgx_ge_actor_event(&a, EV_POKE, 600, NULL, NULL));
    CHECK(!a.holding);
    CHECK(a.script == GO_REST && a.image == 5 && a.entered_ms == 600 && a.due_ms == 700);

    dgx_ge_actor_start(&a, kind, GO_STAY, 0, 0, 0);
    dgx_ge_actor_advance(&a, 50, NULL, NULL);
    CHECK(dgx_ge_actor_event(&a, EV_POKE, 50, NULL, NULL));
    CHECK(a.script == GO_STAY);
    dgx_ge_actor_advance(&a, 100, NULL, NULL);
    CHECK(!a.holding);
    CHECK(a.script == GO_REST && a.image == 5 && a.entered_ms == 100);
}

/* a goto to a method the class does not export, a label: the same script goes on there; a transition waiting for the
   end is taken at the goto */
static void goto_label(const dgx_ge_anim_t *kind)
{
    dgx_ge_actor_t a;

    dgx_ge_actor_start(&a, kind, GO_LOOP, 0, 0, 0);
    advance_to(&a, 0, 450, 50, NULL, NULL);
    CHECK(a.script == GO_LOOP);
    CHECK(a.image == 2);
    CHECK(dgx_ge_actor_x(&a) == 4);
    CHECK(a.entered_ms == 0);
    CHECK(dgx_ge_actor_event(&a, EV_STOP, 450, NULL, NULL));
    dgx_ge_actor_advance(&a, 499, NULL, NULL);
    CHECK(a.script == GO_LOOP);
    dgx_ge_actor_advance(&a, 500, NULL, NULL);
    CHECK(a.script == GO_STAND && a.image == 9 && a.entered_ms == 500);
    CHECK(dgx_ge_actor_x(&a) == 4);
}

/* the actors of the class GO */
static void transitions(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[] = {"walk", "stand", "stride", "hop", "fall", "shout", "rest", "stay", "loop"};
    /* event, script, the script it leads to + 1, when; sorted by event */
    static const uint8_t rules[] = {
        EV_STOP, GO_WALK,   GO_STAND + 1, DGX_GE_WHEN_END,
        EV_STOP, GO_STRIDE, GO_STAND + 1, DGX_GE_WHEN_BRANCH,
        EV_STOP, GO_LOOP,   GO_STAND + 1, DGX_GE_WHEN_END,
        EV_HIT,  GO_HOP,    GO_FALL + 1,  DGX_GE_WHEN_NOW,
        EV_HIT,  GO_REST,   GO_FALL + 1,  DGX_GE_WHEN_NOW,
        EV_POKE, GO_STAY,   GO_REST + 1,  DGX_GE_WHEN_END,
    };
    static dgx_ge_anim_t  kind;

    kind_of(&kind, tcl, unit, procs, "GO", names, GO_SCRIPTS,
            (test_kind_t){.rules = rules, .rule_count = sizeof rules / 4, .events = EV_COUNT});
    end_at_method_end(&kind);
    branch_point(&kind);
    now_from_own_step(&kind);
    now_to_another(&kind);
    holds(&kind);
    goto_label(&kind);
}

/* frames out of range: a time within 1..65535 ms, a picture within -1..32767; a move out of -128..127 an error */
static void clamps(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[] = {"quick", "far", "deep"};
    static dgx_ge_anim_t     kind;
    dgx_ge_actor_t           a;

    kind_of(&kind, tcl, unit, procs, "CLAMP", names, 3, (test_kind_t){0});
    dgx_ge_actor_start(&a, &kind, 0, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, NULL, NULL);
    CHECK(a.image == INT16_MAX && a.due_ms == 1);
    dgx_ge_actor_advance(&a, 1, NULL, NULL);
    CHECK(a.image == -1 && a.due_ms == 1 + 65535);
    for (int i = 1; i <= 2; i++) {
        errors = 0;
        dgx_ge_actor_start(&a, &kind, i, 0, 0, 0);
        advance_to(&a, 0, 200, 50, NULL, NULL);
        CHECK(a.holding);
        CHECK(dgx_ge_actor_x(&a) == 0 && dgx_ge_actor_y(&a) == 0);
        CHECK(errors == 1);
    }
    errors = 0;
}

/* a series of pictures: the one of it -n names, kept within it; the first without -n and in a hand; -n of one picture an error */
static void series(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[] = {"shows"};
    static const int         shown[] = {5, 6, 7, 5, 7, 32767, 5}, carried[] = {-1, -1, -1, -1, -1, 5, 32767};
    enum { SHOWN = sizeof shown / sizeof shown[0] };
    dgx_ge_anim_t            kind;
    dgx_ge_actor_t           a;

    kind_of(&kind, tcl, unit, procs, "SERIES", names, 1, (test_kind_t){0});
    errors = 0;
    dgx_ge_actor_start(&a, &kind, 0, 0, 0, 0);
    for (int i = 0; i < SHOWN; i++) {
        dgx_ge_actor_advance(&a, (uint32_t)i * 100, NULL, NULL);
        CHECK(a.image == shown[i] && dgx_ge_actor_carried(&a, 3) == carried[i] && !a.holding);
        CHECK(a.image_dx == (i == 4 ? 3 : 0) && a.image_dy == (i == 4 ? 4 : 0));
    }
    CHECK(errors == 0);
    dgx_ge_actor_advance(&a, SHOWN * 100, NULL, NULL);
    CHECK(errors == 1 && !strncmp(last_error, "frame:", 6) && a.holding && a.image == 5);
    CHECK(dgx_ge_actor_carried(&a, 3) == -1);
    errors = 0;
}

/* the things of the class THING, and the one who takes them, by their numbers among the kinds of the test; its events */
enum { KIND_COIN, KIND_SABRE, KIND_FLASK, KIND_CRATE, KIND_VENOM, KIND_TAKER, KINDS };
enum { TAKE_PICKED, TAKE_GOT, TAKE_DRINK, TAKE_EVENTS };
enum { THING_HELD, THING_LYING };
enum { TAKER_IDLE, TAKER_GETS, TAKER_DRINKING };

/* a thing of the kind, lying, so many in one */
static dgx_ge_actor_t lying(const dgx_ge_anim_t *kind, int amount, uint32_t now_ms)
{
    dgx_ge_actor_t a;
    dgx_ge_actor_start(&a, kind, THING_LYING, 10, 0, now_ms);
    a.amount = (uint8_t)amount;
    dgx_ge_actor_advance(&a, now_ms, NULL, NULL);
    return a;
}

/*
 * Things of kinds of Tcl taken as their rules say, by one of a kind of Tcl: into pockets by the stack of the kind, with
 * one drawn into the hand; into the hand itself; searched; of no rule, not at all.
 */
static void taken_by_rules(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const things[] = {"held", "lying"}, *const takers[] = {"idle", "gets", "drinking"};
    static const uint8_t     picked[] = {TAKE_PICKED, THING_LYING, THING_HELD + 1, DGX_GE_WHEN_NOW};
    static const uint8_t     told[]   = {TAKE_GOT, TAKER_IDLE, TAKER_GETS + 1, DGX_GE_WHEN_NOW, TAKE_DRINK, TAKER_IDLE, TAKER_DRINKING + 1, DGX_GE_WHEN_NOW};
    static const uint8_t     of_coin[]  = {1, TAKE_PICKED, DGX_GE_TAKE_POCKETS, 0xFF, TAKE_GOT, 0x05, 0x01};
    static const uint8_t     of_sabre[] = {1, TAKE_PICKED, DGX_GE_TAKE_POCKETS, 4, TAKE_GOT, 0xFF, 0xFF};
    static const uint8_t     of_flask[] = {1, TAKE_PICKED, DGX_GE_TAKE_HAND, 4, TAKE_DRINK, 0xFF, 0xFF};
    static const uint8_t     of_crate[] = {1, TAKE_PICKED, DGX_GE_TAKE_SEARCH, 0xFF, 0xFF, 0xFF, 0xFF};
    static const uint8_t *const takes[] = {of_coin, of_sabre, of_flask, of_crate, NULL};
    dgx_ge_anim_t        kind[KINDS];
    dgx_ge_kinds_t       kinds = {.anims = kind, .capacity = KINDS};
    dgx_ge_actor_t       taker, thing;
    dgx_ge_taken_t       taken;

    for (int i = 0; i < KIND_TAKER; i++) {
        kind_of(&kind[i], tcl, unit, procs, "THING", things, 2,
                (test_kind_t){.rules = picked, .rule_count = 1, .events = TAKE_EVENTS, .takes = takes[i], .stack = i == KIND_COIN ? 5 : 0});
        kind[i].id = (uint16_t)i;
    }
    kind_of(&kind[KIND_TAKER], tcl, unit, procs, "TAKER", takers, 3,
            (test_kind_t){.params = 1, .rules = told, .rule_count = 2, .events = TAKE_EVENTS, .pockets = 3});
    kind[KIND_TAKER].id = KIND_TAKER;
    dgx_ge_pockets_t *p = dgx_ge_pockets_create(&kinds, kind[KIND_TAKER].pockets, DGX_GE_ANIM_CARRIED);
    CHECK(p && p->capacity == 3);
    errors = 0;
    dgx_ge_actor_start(&taker, &kind[KIND_TAKER], TAKER_IDLE, 0, 0, 0);
    dgx_ge_actor_advance(&taker, 0, NULL, NULL);
    taker.pockets = p;

    /* coins, five to a place: seven, then eight of ten, the pockets full; none more */
    thing = lying(&kind[KIND_COIN], 7, 100);
    CHECK(dgx_ge_take(&taker, &thing, TAKE_PICKED, 100, NULL, NULL, &taken));
    CHECK(taken.count == 7 && taken.gone && taken.rule.talk == 0x0105 && taker.params[0] == 1 && taker.script == TAKER_IDLE && taker.image == 1);
    CHECK(p->places[0].count == 5 && p->places[1].count == 2 && p->places[0].kind == KIND_COIN && p->places[0].script == THING_LYING);
    thing = lying(&kind[KIND_COIN], 10, 200);
    CHECK(dgx_ge_take(&taker, &thing, TAKE_PICKED, 200, NULL, NULL, &taken) && taken.count == 8 && !taken.gone && thing.amount == 2);
    CHECK(!dgx_ge_take(&taker, &thing, TAKE_PICKED, 300, NULL, NULL, &taken) && thing.amount == 2 && taker.params[0] == 2);

    /* a sabre picked up: held in its pocket and drawn at once, its first steps made in the hand; put away and drawn again */
    dgx_ge_pockets_clear(p);
    thing = lying(&kind[KIND_SABRE], 1, 400);
    CHECK(thing.keep && thing.masks == 1u << 1 && dgx_ge_actor_event(&thing, TAKE_PICKED, 400, NULL, NULL) && thing.script == THING_HELD);
    CHECK(dgx_ge_take(&taker, &thing, TAKE_PICKED, 400, NULL, NULL, &taken) && taken.count == 1 && taken.gone && taker.params[0] == 3);
    const dgx_ge_actor_t *in_hand = dgx_ge_actor_held(&taker, 4);
    CHECK(in_hand && in_hand != &thing && in_hand->anim == &kind[KIND_SABRE] && in_hand->script == THING_HELD);
    CHECK(in_hand && in_hand->image == 6 && in_hand->masks == 1u << 2 && in_hand->due_ms == 1400 && !in_hand->keep);
    CHECK(dgx_ge_pockets_count(p, KIND_SABRE) == 0);
    CHECK(dgx_ge_pockets_stow(&taker, 4) && dgx_ge_pockets_count(p, KIND_SABRE) == 1 && !dgx_ge_actor_held(&taker, 4));
    CHECK(dgx_ge_pockets_draw(&taker, 4, KIND_SABRE, 450) && dgx_ge_pockets_stow(&taker, 4));

    /* a flask: the thing itself in the hand, the taker drinking */
    dgx_ge_actor_t flask = lying(&kind[KIND_FLASK], 1, 500);
    CHECK(dgx_ge_take(&taker, &flask, TAKE_PICKED, 500, NULL, NULL, &taken) && taken.count == 1 && taken.gone);
    CHECK(dgx_ge_actor_held(&taker, 4) == &flask && flask.holder == &taker && taker.script == TAKER_DRINKING && taker.image == 2);
    dgx_ge_actor_drop(&flask);

    /* a crate searched, nothing moved; venom, of no rule; an event of no rule; a coin with no pockets */
    thing = lying(&kind[KIND_CRATE], 1, 600);
    CHECK(dgx_ge_take(&taker, &thing, TAKE_PICKED, 600, NULL, NULL, &taken) && taken.rule.how == DGX_GE_TAKE_SEARCH && taken.count == 0 && !taken.gone);
    thing = lying(&kind[KIND_VENOM], 1, 600);
    CHECK(!dgx_ge_take(&taker, &thing, TAKE_PICKED, 600, NULL, NULL, &taken));
    thing = lying(&kind[KIND_COIN], 1, 600);
    CHECK(!dgx_ge_take(&taker, &thing, TAKE_GOT, 600, NULL, NULL, &taken));
    taker.pockets = NULL;
    CHECK(!dgx_ge_take(&taker, &thing, TAKE_PICKED, 600, NULL, NULL, &taken) && taker.params[0] == 3);
    CHECK(errors == 0);
    dgx_ge_pockets_destroy(&p);
}

#if DGX_GE_ANIM
/* what an actor tells the game, in order */
typedef struct {
    struct {
        dgx_ge_anim_say_t what;
        uint8_t           value;
        uint32_t          at;
    } said[256];
    int count;
} told_t;

static void tell(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    told_t *told = ctx;
    (void)a;
    if (told->count < (int)(sizeof told->said / sizeof told->said[0])) {
        told->said[told->count].what  = what;
        told->said[told->count].value = value;
        told->said[told->count].at    = at_ms;
    }
    told->count++;
}

/*
 * The robot of the example hello beside its twin. The robot lives by the example's own scripts in Tcl (its pack is made of
 * examples/hello/game_data), the twin by the same scripts written in .anim (hello_bot.anim); the same buttons play both.
 * Every 5 ms both show the same picture at the same place, the same way round, by way of both sides of the screen, and
 * both tell the game the same: a sound and a signal a hop.
 */
static void hello_trace_equal(const char *path)
{
    enum { L = DGX_GE_KEY_LEFT, R = DGX_GE_KEY_RIGHT, A = DGX_GE_KEY_A, B = DGX_GE_KEY_B };
    /*
     * from this moment on, the buttons held and a finger on the display: hops, strides, hops on the way, turns, and on to
     * each side; the arrow let go in the first and in the second picture of a stride
     */
    static const struct {
        uint32_t ms, held;
        bool     touched;
    } tape[] = {
        {0, 0, false},     {200, A, false},     {260, 0, false},    {900, R, false},   {1350, R | A, false}, {1400, R, false}, {2000, 0, true},
        {2600, L, false},  {3100, L, true},     {3150, L, false},   {3700, L | R, false}, {4100, B, false}, {4300, B | A, false}, {4800, R, false},
        {13000, R | B, false}, {13050, R, false}, {13500, L, false}, {15000, L | A, false}, {15100, L, false}, {33000, L | B, false}, {33100, L, false},
        {34000, R, false}, {35050, 0, false}, {35400, R, false}, {35550, 0, false},
    };
    static dgx_ge_anim_t    anim, kind;
    static dgx_ge_pack_t    pack;
    static dgx_ge_scripts_t scripts;
    static dgx_tcl_t        tcl;
    static told_t           told, told_tcl;
    dgx_tcl_memory_t        memory = DGX_TCL_MEMORY_HEAP(0);
    dgx_ge_actor_t          old, tcl_bot;
    dgx_ge_input_t          in = {0}, in_tcl = {0};
    int                     differ = 0, frames = 0, last = -1, leftmost = 160, rightmost = 160, waited = 0, entered[HELLO_BOT_SCRIPTS] = {0};
    size_t                  next = 0, size = 0;
    uint8_t                *data = read_file(path, &size);

    CHECK(dgx_ge_anim_open(&anim, hello_bot, sizeof hello_bot));
    CHECK(anim.version == 13);
    CHECK(data && dgx_ge_pack_open(&pack, data, size));
    CHECK(dgx_tcl_init(&tcl, &(dgx_tcl_config_t){.memory = &memory, .error = on_error}) == DGX_TCL_OK);
    CHECK(dgx_ge_scripts_load(&scripts, &tcl, &pack, HELLO_BLOB_SCRIPTS, NULL));
    CHECK(dgx_ge_scripts_kind(&scripts, &kind, HELLO_BLOB_BOT) && kind.is_tcl);
    /* the scripts of both by the same numbers, those the game names */
    static const char *const names[] = {
        [HELLO_BOT_SCRIPT_STAND] = "stand", [HELLO_BOT_SCRIPT_TURN] = "turn", [HELLO_BOT_SCRIPT_WALK] = "walk",
        [HELLO_BOT_SCRIPT_HOP] = "hop",     [HELLO_BOT_SCRIPT_LEAP] = "leap",
    };
    CHECK(kind.scripts == HELLO_BOT_SCRIPTS && sizeof names / sizeof names[0] == HELLO_BOT_SCRIPTS);
    for (int i = 0; i < HELLO_BOT_SCRIPTS; i++) CHECK(!strcmp(names[i], hello_bot_scripts[i]));
    errors = 0;
    dgx_ge_actor_start(&old, &anim, 0, 160, 100, 0);
    dgx_ge_actor_start(&tcl_bot, &kind, 0, 160, 100, 0);
    for (uint32_t t = 0; t <= 36000; t += 5) {
        while (next + 1 < sizeof tape / sizeof tape[0] && tape[next + 1].ms <= t) next++;
        dgx_ge_input_pointer(&in, 9, 9, tape[next].touched);
        dgx_ge_input_update(&in, tape[next].held);
        in_tcl       = in;
        const bool a = dgx_ge_actor_control(&old, &in, t, tell, &told);
        const bool b = dgx_ge_actor_control(&tcl_bot, &in_tcl, t, tell, &told_tcl);
        CHECK(a == b);
        dgx_ge_actor_advance(&old, t, tell, &told);
        dgx_ge_actor_advance(&tcl_bot, t, tell, &told_tcl);
        if (old.image != tcl_bot.image || dgx_ge_actor_x(&old) != dgx_ge_actor_x(&tcl_bot) || dgx_ge_actor_y(&old) != dgx_ge_actor_y(&tcl_bot) ||
            old.flip != tcl_bot.flip || old.script != tcl_bot.script || old.due_ms != tcl_bot.due_ms || old.holding != tcl_bot.holding) {
            if (differ++ < 5)
                fprintf(stderr, "hello at %u: image %d %d, x %d %d, y %d %d, flip %d %d, script %d %d, due %u %u\n", t, old.image, tcl_bot.image,
                        dgx_ge_actor_x(&old), dgx_ge_actor_x(&tcl_bot), dgx_ge_actor_y(&old), dgx_ge_actor_y(&tcl_bot), old.flip, tcl_bot.flip,
                        old.script, tcl_bot.script, old.due_ms, tcl_bot.due_ms);
        }
        if ((int)old.due_ms != last) last = (int)old.due_ms, frames++;
        if (dgx_ge_actor_x(&old) < leftmost) leftmost = dgx_ge_actor_x(&old);
        if (dgx_ge_actor_x(&old) > rightmost) rightmost = dgx_ge_actor_x(&old);
        entered[old.script]++;
        if (!tape[next].held && !strcmp(hello_bot_scripts[tcl_bot.script], "walk") && tcl_bot.pending) waited++;
    }
    CHECK(differ == 0);
    /* all it can do: strides, hops standing and on the way (it turns and stands at once), stopped by both sides of the screen */
    CHECK(frames > 300);
    for (int i = 0; i < HELLO_BOT_SCRIPTS; i++) CHECK(entered[i] > 0 || !strcmp(hello_bot_scripts[i], "turn"));
    /* a stop waits for the end of its stride: the last 150 ms of one, the last 50 of another */
    CHECK(waited == (150 + 50) / 5 && !strcmp(hello_bot_scripts[tcl_bot.script], "stand"));
    CHECK(leftmost > 9 && leftmost <= 22 && rightmost < 311 && rightmost >= 298);
    CHECK(told.count > 10 && told.count < (int)(sizeof told.said / sizeof told.said[0]) && told_tcl.count == told.count);
    for (int i = 0; i < told.count; i++)
        CHECK(told.said[i].what == told_tcl.said[i].what && told.said[i].value == told_tcl.said[i].value && told.said[i].at == told_tcl.said[i].at);
    CHECK(errors == 0);
    dgx_ge_scripts_close(&scripts);
    dgx_tcl_deinit(&tcl);
    free(data);
}
#endif

typedef struct {
    int params[8], count;
} heard_t;

/* the params the game was told of */
static void hear_param(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    heard_t *h = ctx;
    (void)actor, (void)at_ms;
    if (what == DGX_GE_ANIM_PARAM && h->count < 8) h->params[h->count++] = value;
}

/* a param written by a script is told to the game with its number; a rehearsal writes it and tells nobody */
static void param_said(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[] = {"hurt"};
    static const int32_t     initial[] = {3};
    dgx_ge_anim_t            kind;
    dgx_ge_actor_t           a;
    heard_t                  h = {{0}, 0};

    kind_of(&kind, tcl, unit, procs, "PARAM", names, 1, (test_kind_t){.initial = initial, .params = 1});
    dgx_ge_actor_start(&a, &kind, 0, 0, 0, 0);
    CHECK(a.params[0] == 3);
    dgx_ge_actor_advance(&a, 0, hear_param, &h);
    CHECK(a.params[0] == 2);
    CHECK(h.count == 1 && h.params[0] == 0);
    dgx_ge_actor_advance(&a, 100, hear_param, &h);
    CHECK(a.params[0] == 1);
    CHECK(h.count == 2);

    h = (heard_t){{0}, 0};
    dgx_ge_actor_start(&a, &kind, 0, 0, 0, 0);
    dgx_ge_actor_rehearse(&a, 250);
    CHECK(a.params[0] == 0);
    CHECK(h.count == 0);
}

/* the fields a script reads: the place, the moment, the picture, the turn, the velocity along its own axes */
static void fields_read(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[] = {"go", "probe", "look", "place"};
    dgx_ge_anim_t            kind;
    dgx_ge_actor_t           a;

    kind_of(&kind, tcl, unit, procs, "FIELDS", names, 4, (test_kind_t){0});
    errors = 0;
    dgx_ge_actor_start(&a, &kind, 0, 50, 0, 0);
    dgx_ge_actor_advance(&a, 0, NULL, NULL);
    CHECK(a.vx == 40 * 256 && a.vy == 0);
    dgx_ge_actor_start(&a, &kind, 0, 150, 0, 0);
    dgx_ge_actor_advance(&a, 0, NULL, NULL);
    CHECK(a.vx == 0);

    /* params a..e: x, now in ms, image, rotation, amount (the fields of the moment the script reads them) */
    kind.params = 5;
    dgx_ge_actor_start(&a, &kind, 1, 7, 9, 1500);
    a.image  = 4;
    a.turn   = 3;
    a.amount = 6;
    dgx_ge_actor_advance(&a, 1500, NULL, NULL);
    CHECK(a.params[0] == 7);
    CHECK(a.params[1] == 1500);
    CHECK(a.params[2] == 4); /* the picture before the frame of this script */
    CHECK(a.params[3] == 270);
    CHECK(a.params[4] == 6);

    dgx_ge_actor_start(&a, &kind, 2, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, NULL, NULL);
    CHECK(a.turn == 1);
    CHECK(a.vx == 0 && a.vy == 10 * 256);
    dgx_ge_actor_advance(&a, 10, NULL, NULL);
    CHECK(a.params[0] == 10 && a.params[1] == 0 && a.params[2] == 90);

    /* the place between two points: the whole one to the left and above, as dgx_ge_actor_x and dgx_ge_actor_y, of the left of zero too */
    static const struct {
        int32_t x, y;
        int     at_x, at_y;
    } places[] = {{7 * 256 + 255, 9 * 256 + 1, 7, 9}, {-1, 255, -1, 0}, {-2 * 256 - 128, -3 * 256, -3, -3}, {-2 * 256, -3 * 256 - 1, -2, -4}, {0, -256 * 40000, 0, -40000}};
    for (int i = 0; i < (int)(sizeof places / sizeof places[0]); i++) {
        dgx_ge_actor_start(&a, &kind, 3, 0, 0, 0);
        a.x = places[i].x, a.y = places[i].y;
        dgx_ge_actor_advance(&a, 0, NULL, NULL);
        CHECK(a.params[0] == places[i].at_x && a.params[1] == places[i].at_y && a.params[2] == (places[i].at_x <= -3));
        CHECK(a.params[0] == dgx_ge_actor_x(&a) && a.params[1] == dgx_ge_actor_y(&a));
        CHECK(a.params[3] == (places[i].at_y - (places[i].at_y & 1)) / 2); /* whole numbers divided, down */
    }
    CHECK(errors == 0);
}

/* rotate to a turn, by one, a quarter rounded half away from zero; accel and velocity along the facing */
static void rotate_to(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[] = {"quarter", "back", "mix", "half", "push"};
    dgx_ge_anim_t            kind;
    dgx_ge_actor_t           a;

    kind_of(&kind, tcl, unit, procs, "TURN", names, 5, (test_kind_t){0});
    errors = 0;
    dgx_ge_actor_start(&a, &kind, 0, 0, 0, 0);
    a.turn = 2;
    dgx_ge_actor_advance(&a, 0, NULL, NULL);
    CHECK(a.turn == 1 && dgx_ge_actor_rotation(&a) == 90);
    dgx_ge_actor_start(&a, &kind, 1, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, NULL, NULL);
    CHECK(dgx_ge_actor_rotation(&a) == 270);
    dgx_ge_actor_start(&a, &kind, 2, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, NULL, NULL);
    CHECK(dgx_ge_actor_rotation(&a) == 180); /* 90+90, then 44 adds nothing; to 180; 44 adds nothing */
    dgx_ge_actor_start(&a, &kind, 3, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, NULL, NULL);
    CHECK(dgx_ge_actor_rotation(&a) == 90);
    dgx_ge_actor_start(&a, &kind, 4, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, NULL, NULL);
    CHECK(a.turn == 2);
    CHECK(a.ax == -5 * 256 && a.ay == 0);
    CHECK(a.vx == -2 * 256 && a.vy == -3 * 256);
    CHECK(errors == 0);
}

/* no kind: what a blob that is refused leaves */
static bool is_empty(const dgx_ge_anim_t *kind)
{
    static const dgx_ge_anim_t none;
    return !memcmp(kind, &none, sizeof none);
}

/* the blob opened where nothing lies beyond it, shift bytes past an address divisible by 8; it is kept in *memory while the kind is used */
static bool opens_alone(dgx_ge_anim_t *kind, dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const uint8_t *blob, size_t size, size_t shift, uint8_t **memory)
{
    *memory = malloc(shift + size);
    CHECK(*memory != NULL);
    if (!*memory) return false;
    memcpy(*memory + shift, blob, size);
    return dgx_ge_anim_open_tcl(kind, tcl, unit, *memory + shift, size);
}

/* a blob opened alone, and what came of it: opened, or refused and the kind left empty */
typedef struct {
    dgx_tcl_t            *tcl;
    const dgx_tcl_unit_t *unit;
    const uint8_t        *blob;
    size_t                size;
    bool                  opened, empty;
} alone_t;

static void open_alone(void *arg)
{
    alone_t      *o = arg;
    dgx_ge_anim_t kind;
    uint8_t      *memory;

    memset(&kind, 0xA5, sizeof kind);
    o->opened = opens_alone(&kind, o->tcl, o->unit, o->blob, o->size, 0, &memory);
    o->empty  = is_empty(&kind);
    free(memory);
}

/* is the blob refused, the kind left empty, with one line in the log, which tells this cause, each time it is opened? cause NULL: is it opened, with no line? */
static bool tells(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const uint8_t *blob, size_t size, const char *cause)
{
    alone_t   o    = {.tcl = tcl, .unit = unit, .blob = blob, .size = size};
    char      line[128];
    const int all  = log_lines_with(open_alone, &o, "");
    bool      same = cause ? !o.opened && o.empty && all == 1 : o.opened && all == 0;
    if (cause) {
        snprintf(line, sizeof line, "E dgx-ge: a kind of Tcl: %s", cause);
        same &= log_lines_with(open_alone, &o, line) == 1 && !o.opened && o.empty;
    }
    if (!same) fprintf(stderr, "%d lines, opened %d, wanted: %s\n", all, o.opened, cause ? cause : "opened");
    return same;
}

/* the same of the blob of these parts */
static bool parts_tell(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const test_kind_t *parts, const char *cause)
{
    uint8_t      blob[2048];
    const size_t size = kind_blob(blob, sizeof blob, parts);
    CHECK(size != 0);
    return tells(tcl, unit, blob, size, cause);
}

/* a kind with more params than an actor holds is refused and left empty; the owner of the commands holds as many as the array */
static void kind_too_wide(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    const uint16_t methods[] = {(uint16_t)method_number(procs, "PARAM", "hurt")};
    test_kind_t    parts     = {.cls = (uint16_t)class_number(procs, "PARAM"), .methods = methods, .scripts = 1, .params = DGX_GE_ANIM_PARAMS};
    char           cause[64];

    CHECK(dgx_ge_tcl_commands.owner->nparams == DGX_GE_ANIM_PARAMS);
    CHECK(dgx_ge_tcl_owner_fits());
    CHECK(parts_tell(tcl, unit, &parts, NULL));
    parts.params = DGX_GE_ANIM_PARAMS + 1;
    snprintf(cause, sizeof cause, "%d params, an actor holds %d", DGX_GE_ANIM_PARAMS + 1, DGX_GE_ANIM_PARAMS);
    CHECK(parts_tell(tcl, unit, &parts, cause));
}

/* a kind of the given parts with other rules: is it taken, or refused with this cause? */
static bool rules_tell(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, test_kind_t parts, const uint8_t *rules, uint16_t count, const char *cause)
{
    parts.rules      = rules;
    parts.rule_count = count;
    return parts_tell(tcl, unit, &parts, cause);
}

/* rules a kind cannot hold are refused and the kind left empty: a target past the scripts, a group or an event there is not, rules out of order */
static void kind_bad_rules(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const uint8_t ok[]       = {0, 0, 2, 0};                   /* event 0, script 0, to script 2, at once */
    static const uint8_t to_past[]  = {0, 0, 3, 0};                   /* to script 3 of 2 */
    static const uint8_t group_in[] = {0, 0, 2, DGX_GE_ANIM_RULE_GROUP}; /* group 0 */
    static const uint8_t group_out[] = {0, 1, 2, DGX_GE_ANIM_RULE_GROUP}; /* group 1 of 1 */
    static const uint8_t event_out[] = {1, 0, 2, 0};                  /* event 1 of 1 */
    static const uint8_t unsorted[]  = {0, 1, 2, 0, 0, 0, 2, 0};
    static const uint8_t bits[]      = {0x01};                        /* the groups: group 0 holds script 0 */
    const uint16_t       hurt        = (uint16_t)method_number(procs, "PARAM", "hurt"), methods[] = {hurt, hurt};
    const test_kind_t    parts       = {.cls = (uint16_t)class_number(procs, "PARAM"), .methods = methods, .scripts = 2, .events = 1};
    test_kind_t          grouped     = parts;
    const char *const    cause       = "a rule names a script, an event, a group or a time there is not, or is out of order";

    grouped.groups      = bits;
    grouped.group_count = 1;
    CHECK(rules_tell(tcl, unit, parts, ok, 1, NULL));
    CHECK(rules_tell(tcl, unit, grouped, group_in, 1, NULL));
    CHECK(rules_tell(tcl, unit, parts, to_past, 1, cause));
    CHECK(rules_tell(tcl, unit, grouped, group_out, 1, cause));
    CHECK(rules_tell(tcl, unit, parts, event_out, 1, cause));
    CHECK(rules_tell(tcl, unit, parts, unsorted, 2, cause));
}

/* the parts of a kind that has every one of them, of the class HOP */
static test_kind_t whole_parts(const char *procs)
{
    static const int32_t     initial[] = {100000, -7};
    static const char *const params[]  = {"hp", "speed"};
    static const uint8_t     rules[]   = {0, 0, 2, DGX_GE_ANIM_RULE_GROUP, 2, 1, 1, DGX_GE_WHEN_END};
    static const uint8_t     groups[]  = {0x01};
    static const uint8_t     event_of[] = {2, 0};
    /* taken by event 1 into the pockets, one drawn at point 4, the taker told event 2; by event 2 searched, talk 0x0105 */
    static const uint8_t     takes[] = {2, 1, DGX_GE_TAKE_POCKETS, 4, 2, 0xFF, 0xFF, 2, DGX_GE_TAKE_SEARCH, 0xFF, 0xFF, 0x05, 0x01};
    static uint16_t          methods[2], keys[2];

    methods[0] = (uint16_t)method_number(procs, "HOP", "stand"), methods[1] = (uint16_t)method_number(procs, "HOP", "leap");
    keys[1]    = (uint16_t)(methods[0] + 1);
    return (test_kind_t){.cls = (uint16_t)class_number(procs, "HOP"), .methods = methods, .scripts = 2, .initial = initial, .param_names = params, .params = 2,
                         .rules = rules, .rule_count = 2, .groups = groups, .group_count = 1, .events = 3, .event_of = event_of, .event_names = 2,
                         .keys = keys, .takes = takes, .pockets = 6, .stack = 10};
}

/* is the kind that of whole_parts, every part of it read? */
static bool is_whole(const dgx_ge_anim_t *kind, dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    const test_kind_t parts = whole_parts(procs);
    dgx_ge_actor_t    a;
    dgx_ge_take_t     take;

    bool same = kind->is_tcl && kind->tcl == tcl && kind->unit == unit && kind->code == NULL && kind->keys == NULL;
    if (!same) return false;
    same &= kind->cls.id == dgx_tcl_class_find(tcl, unit, "HOP", 3).id && kind->version == DGX_GE_ANIM_TCL_VERSION && kind->sparse && kind->id == 0xFFFF;
    same &= kind->scripts == 2 && kind->params == 2 && kind->events == 3 && kind->pockets == 6 && kind->stack == 10;
    for (int i = 0; i < 2; i++) same &= dgx_ge_anim_method(kind, i).id == dgx_tcl_proc_at(tcl, unit, parts.methods[i]).id;
    same &= kind->rules == 2 && !memcmp(kind->matrix, parts.rules, 8) && kind->group_count == 1 && kind->group_bytes == 1 && kind->groups[0] == 0x01;
    same &= kind->event_names == 2 && kind->event_of[0] == 2 && kind->event_of[1] == 0;
    same &= !strcmp(kind->param_names, "hp") && !strcmp(kind->param_names + 3, "speed");
    same &= kind->key_methods[0] == 0 && kind->key_methods[1] == 0 && (kind->key_methods[2] | kind->key_methods[3] << 8) == parts.keys[1];
    dgx_ge_actor_start(&a, kind, 0, 0, 0, 0);
    same &= a.params[0] == 100000 && a.params[1] == -7;
    same &= dgx_ge_take_rule(kind, 1, &take) && take.how == DGX_GE_TAKE_POCKETS && take.point == 4 && take.event == 2 && take.talk == -1;
    same &= dgx_ge_take_rule(kind, 2, &take) && take.how == DGX_GE_TAKE_SEARCH && take.point == -1 && take.event == -1 && take.talk == 0x0105;
    return same && !dgx_ge_take_rule(kind, 0, &take);
}

/* every part given is in the kind; a stack of 0 is 1, and a part not given is none; what is done with one taken is refused when it is wrong */
static void kind_from_parts(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    test_kind_t   parts = whole_parts(procs);
    dgx_ge_anim_t kind;

    CHECK(opens(&kind, tcl, unit, &parts) && is_whole(&kind, tcl, unit, procs));
    parts.stack = 0, parts.rule_count = parts.group_count = parts.event_names = parts.params = 0, parts.keys = NULL, parts.takes = NULL;
    CHECK(opens(&kind, tcl, unit, &parts) && kind.stack == 1 && kind.rules == 0 && !kind.groups && !kind.event_of && !kind.param_names && !kind.key_methods &&
          !kind.takes);
    /* the second of them wrong: an event past those of the pack, no way of taking, a way there is not */
    static const uint8_t past[] = {2, 1, 1, 4, 2, 0xFF, 0xFF, 3, 1, 0xFF, 0xFF, 0xFF, 0xFF};
    static const uint8_t no_way[] = {2, 1, 1, 4, 2, 0xFF, 0xFF, 2, 0, 0xFF, 0xFF, 0xFF, 0xFF};
    static const uint8_t bad_way[] = {2, 1, 1, 4, 2, 0xFF, 0xFF, 2, 4, 0xFF, 0xFF, 0xFF, 0xFF};
    static const uint8_t *const wrong[] = {past, no_way, bad_way};
    for (int i = 0; i < 3; i++) {
        parts.takes = wrong[i];
        CHECK(parts_tell(tcl, unit, &parts, "take rule 1 names an event or a way of taking there is not"));
    }
}

/* the events of a file numbered otherwise than those of the pack: the table between them kept, refused when it names one the pack has not */
static void event_numbers(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const uint8_t event_of[] = {2, 0, 1}, past[] = {2, 0, 3};
    const uint16_t       methods[]  = {(uint16_t)method_number(procs, "EVENTS", "wait")};
    test_kind_t          parts      = {.cls = (uint16_t)class_number(procs, "EVENTS"), .methods = methods, .scripts = 1, .events = 3, .event_of = event_of, .event_names = 3};
    dgx_ge_anim_t        kind;

    CHECK(opens(&kind, tcl, unit, &parts) && kind.event_names == 3 && !memcmp(kind.event_of, event_of, 3));
    parts.event_of = past;
    CHECK(parts_tell(tcl, unit, &parts, "its event 2 is 3 of the pack, which has 3"));
}

/* the same of the blob with a number of 16 bits in it changed */
static bool changed_tells(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const uint8_t *blob, size_t size, size_t at, unsigned v, const char *cause)
{
    uint8_t changed[256];

    CHECK(size <= sizeof changed && at + 2 <= size);
    memcpy(changed, blob, size);
    changed[at] = (uint8_t)v, changed[at + 1] = (uint8_t)(v >> 8);
    return tells(tcl, unit, changed, size, cause);
}

typedef struct {
    const uint8_t *blob;
    size_t         size;
    int            opened, empty;
} opening_t;

/* the blob given to the call that opens kinds of code, twice */
static void open_as_code(void *arg)
{
    opening_t *o = arg;
    for (int i = 0; i < 2; i++) {
        dgx_ge_anim_t kind;
        memset(&kind, 0xA5, sizeof kind);
        o->opened += dgx_ge_anim_open(&kind, o->blob, o->size);
        o->empty += is_empty(&kind);
    }
}

/*
 * The blob of a kind is read at any address, and refused, the kind left empty, when it is cut anywhere, or names what the
 * module or an actor has not: a method, a class, more params, no scripts or more than a byte numbers, a name with no end.
 * The log tells the cause, each time.
 */
static void kind_blob_refused(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    enum { HEAD = 28, AT_VERSION = 4, AT_CLASS = 18, AT_KEYS = 24, METHODS = HEAD, KEYS = METHODS + 2 * 2 };
    static const dgx_tcl_unit_t not_loaded;
    const test_kind_t           parts = whole_parts(procs);
    uint8_t                     blob[256], *memory;
    const size_t                size = kind_blob(blob, sizeof blob, &parts);
    dgx_ge_anim_t               kind;

    /* the header, methods, keys, initial, rules, groups, event_of, takes, names */
    CHECK(size == HEAD + 4 + 4 + 8 + 8 + 1 + 2 + 12 + 9);
    for (size_t shift = 0; shift < 4; shift++) {
        CHECK(opens_alone(&kind, tcl, unit, blob, size, shift, &memory) && is_whole(&kind, tcl, unit, procs));
        free(memory);
    }
    CHECK(tells(tcl, unit, blob, size, NULL));
    for (size_t cut = 1; cut <= size; cut++) CHECK(tells(tcl, unit, blob, size - cut, "it is cut"));

    /* as many methods and classes as the module has, and one more */
    unsigned procedures = 0, classes = 0;
    char     cause[80];
    while (dgx_tcl_proc_at(tcl, unit, procedures).id) procedures++;
    while (dgx_tcl_class_at(tcl, unit, classes).id) classes++;
    CHECK(procedures > 1 && classes > 1);
    CHECK(changed_tells(tcl, unit, blob, size, METHODS + 2, procedures - 1, NULL));
    snprintf(cause, sizeof cause, "script 1: method %u is not in the module", procedures);
    CHECK(changed_tells(tcl, unit, blob, size, METHODS + 2, procedures, cause));
    CHECK(changed_tells(tcl, unit, blob, size, KEYS, procedures, NULL));
    snprintf(cause, sizeof cause, "script 0: method %u of its rules of keys is not in the module", procedures);
    CHECK(changed_tells(tcl, unit, blob, size, KEYS, procedures + 1, cause));
    CHECK(changed_tells(tcl, unit, blob, size, AT_CLASS, classes - 1, NULL));
    snprintf(cause, sizeof cause, "class %u is not in the module", classes);
    CHECK(changed_tells(tcl, unit, blob, size, AT_CLASS, classes, cause));
    CHECK(changed_tells(tcl, unit, blob, size, size - 2, 'd' | '!' << 8, "it is cut")); /* the last name, its end written over */
    CHECK(changed_tells(tcl, unit, blob, size, AT_KEYS, 2, "its header is wrong"));
    CHECK(changed_tells(tcl, unit, blob, size, 0, 0, "this is no blob of a kind"));
    CHECK(changed_tells(tcl, unit, blob, size, AT_VERSION, 15, "a blob of version 15, not 14"));
    CHECK(tells(tcl, unit, hello_bot, sizeof hello_bot, "a blob of version 13, not 14")); /* a kind of code */
    CHECK(tells(tcl, &not_loaded, blob, size, "the module of its methods is not loaded"));
    CHECK(tells(tcl, NULL, blob, size, "the module of its methods is not loaded"));

    /* scripts: 255 of them and no more, and one at least */
    static uint16_t many[256];
    test_kind_t     count = {.cls = parts.cls, .methods = many, .scripts = 255};
    for (int i = 0; i < 256; i++) many[i] = parts.methods[0];
    CHECK(parts_tell(tcl, unit, &count, NULL));
    count.scripts = 256;
    CHECK(parts_tell(tcl, unit, &count, "256 scripts, not within 1..255"));
    count.scripts = 0;
    CHECK(parts_tell(tcl, unit, &count, "0 scripts, not within 1..255"));

    /* the call for kinds of code says why it does not open it, once */
    opening_t o = {.blob = blob, .size = size};
    CHECK(log_lines_with(open_as_code, &o, "a kind of Tcl: open it with its scripts") == 1);
    CHECK(o.opened == 0 && o.empty == 2);
    CHECK(errors == 0);
}

/* the buttons of the scripts are the bits of the input, and the numbers past them those of the code of the keys rules */
static void button_numbers(void)
{
    static const struct {
        int      number;
        uint32_t key;
    } buttons[] = {
        {DGX_GE_TCL_BUTTON_LEFT, DGX_GE_KEY_LEFT},     {DGX_GE_TCL_BUTTON_RIGHT, DGX_GE_KEY_RIGHT},   {DGX_GE_TCL_BUTTON_UP, DGX_GE_KEY_UP},
        {DGX_GE_TCL_BUTTON_DOWN, DGX_GE_KEY_DOWN},     {DGX_GE_TCL_BUTTON_ACTION, DGX_GE_KEY_ACTION}, {DGX_GE_TCL_BUTTON_A, DGX_GE_KEY_A},
        {DGX_GE_TCL_BUTTON_START, DGX_GE_KEY_START},   {DGX_GE_TCL_BUTTON_SELECT, DGX_GE_KEY_SELECT}, {DGX_GE_TCL_BUTTON_B, DGX_GE_KEY_B},
        {DGX_GE_TCL_BUTTON_X, DGX_GE_KEY_X},           {DGX_GE_TCL_BUTTON_Y, DGX_GE_KEY_Y},           {DGX_GE_TCL_BUTTON_HOME, DGX_GE_KEY_HOME},
        {DGX_GE_TCL_BUTTON_LB, DGX_GE_KEY_LB},         {DGX_GE_TCL_BUTTON_RB, DGX_GE_KEY_RB},         {DGX_GE_TCL_BUTTON_LT, DGX_GE_KEY_LT},
        {DGX_GE_TCL_BUTTON_RT, DGX_GE_KEY_RT},         {DGX_GE_TCL_BUTTON_L3, DGX_GE_KEY_L3},         {DGX_GE_TCL_BUTTON_R3, DGX_GE_KEY_R3},
    };
    for (size_t i = 0; i < sizeof buttons / sizeof buttons[0]; i++) CHECK(1u << buttons[i].number == buttons[i].key);
    CHECK(DGX_GE_TCL_BUTTON_TAP == 29 && DGX_GE_TCL_BUTTON_FWD == 30 && DGX_GE_TCL_BUTTON_BACK == 31 && DGX_GE_TCL_BUTTON_ARROWS == 32);
}

#if DGX_GE_ANIM
/*
 * DRIFT of the code of DGAN, version 13: script 0 sets a velocity of 40 and shows frames 1 and 2 for 100 ms, script 1
 * a velocity of -20 and frame 9 for 1000 ms, each going round; event 0 leads from 0 to 1 at once.
 */
static const uint8_t drift_anim[] = {
    'D', 'G', 'A', 'N', 13, 0, /* magic, version */
    2, 0, 1, 0, 0, 0,          /* scripts, events, params */
    31, 0, 1, 0, 0, 0, 0, 0,   /* the code's size, rules, pockets, stack, keys */
    0, 0, 18, 0,               /* where the scripts start */
    0, 0, 2, DGX_GE_WHEN_NOW,  /* event 0, script 0, to script 1 + 1, at once */
    /* script 0: velocity 40 0, frame 1 100, frame 2 100, goto 0 */
    7, 40, 0, 0, 0, 1, 1, 0, 100, 0, 1, 2, 0, 100, 0, 9, 0, 0,
    /* script 1: velocity -20 0, frame 9 1000, goto 18 */
    7, 0xEC, 0xFF, 0, 0, 1, 9, 0, 0xE8, 0x03, 9, 18, 0,
};
#endif

/* two actors the same to the eye: picture, place, velocity, script, the next step, a hold */
static bool same_to_see(const dgx_ge_actor_t *a, const dgx_ge_actor_t *b)
{
    return a->image == b->image && a->x == b->x && a->y == b->y && a->vx == b->vx && a->vy == b->vy && a->script == b->script &&
           a->due_ms == b->due_ms && a->holding == b->holding && a->flip == b->flip;
}

/*
 * An event 50 ms older than the moment the actor has come to: the motion taken back to it, the new script from there,
 * as an actor of DGAN on the same tape of events goes.
 */
static void past_event(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const    names[] = {"drift", "back"};
    static const uint8_t        rules[] = {0, 0, 2, DGX_GE_WHEN_NOW};
    dgx_ge_anim_t               kind;
    dgx_ge_actor_t              a;

    kind_of(&kind, tcl, unit, procs, "DRIFT", names, 2,
            (test_kind_t){.rules = rules, .rule_count = 1, .events = 1});
    errors = 0;
    dgx_ge_actor_start(&a, &kind, 0, 0, 0, 0);
    advance_to(&a, 0, 350, 50, NULL, NULL);
    CHECK(dgx_ge_actor_x(&a) == 14 && a.image == 2 && a.due_ms == 400);
    CHECK(dgx_ge_actor_event(&a, 0, 300, NULL, NULL));
    CHECK(a.script == 1 && a.entered_ms == 300 && a.entered_x == 12 * 256);
    CHECK(a.image == 9 && a.due_ms == 1300 && a.vx == -20 * 256);
#if DGX_GE_ANIM
    dgx_ge_anim_t  anim;
    dgx_ge_actor_t old;
    int            differ = 0;
    CHECK(dgx_ge_anim_open(&anim, drift_anim, sizeof drift_anim));
    dgx_ge_actor_start(&old, &anim, 0, 0, 0, 0);
    advance_to(&old, 0, 350, 50, NULL, NULL);
    CHECK(dgx_ge_actor_event(&old, 0, 300, NULL, NULL));
    CHECK(same_to_see(&old, &a));
#endif
    for (uint32_t t = 350; t <= 3000; t += 50) {
        dgx_ge_actor_advance(&a, t, NULL, NULL);
#if DGX_GE_ANIM
        dgx_ge_actor_advance(&old, t, NULL, NULL);
        if (!same_to_see(&old, &a) && differ++ < 5)
            fprintf(stderr, "drift at %u: image %d %d, x %d %d, script %d %d\n", t, old.image, a.image, (int)old.x, (int)a.x, old.script, a.script);
#endif
    }
#if DGX_GE_ANIM
    CHECK(differ == 0);
#endif
    CHECK(dgx_ge_actor_x(&a) == 12 - 54);
    CHECK(errors == 0);
}

typedef struct {
    int     answers;  /* how many contacts the game answers, by putting the actor back */
    int     contacts; /* how many the game was told of */
    uint8_t image[2]; /* the picture at the first two */
} wall_t;

/* a wall from 6 points on */
static bool wall_touches(const dgx_ge_actor_t *actor, int32_t x, int32_t y, dgx_ge_contact_t *contact, void *ctx)
{
    (void)actor, (void)y, (void)ctx;
    contact->x = x;
    return x >= 6 * 256;
}

/* the game puts the actor back to where it was last out and starts its script again there, at so many contacts; the next ones it lets be */
static void wall_contact(dgx_ge_actor_t *a, const dgx_ge_contact_t *c, void *ctx)
{
    wall_t *w = ctx;
    if (w->contacts < 2) w->image[w->contacts] = (uint8_t)a->image;
    if (w->contacts++ >= w->answers) return;
    int32_t x, y, vx, vy;
    dgx_ge_actor_state_at(a, c->from_ms, &x, &y, &vx, &vy);
    dgx_ge_actor_restart(a, c->from_ms, x, y, vx, vy);
    dgx_ge_actor_event(a, 0, c->from_ms, NULL, NULL);
}

/* an actor of the kind, moving at 40 points a second, 150 ms on: to the wall */
static void to_the_wall(dgx_ge_actor_t *a, const dgx_ge_anim_t *kind, wall_t *w)
{
    const dgx_ge_terrain_t terrain = {.touches = wall_touches, .contact = wall_contact, .ctx = w};

    dgx_ge_actor_start(a, kind, 0, 0, 0, 0);
    a->terrain = &terrain;
    a->contact = true;
    advance_to(a, 0, 150, 50, NULL, NULL);
    a->terrain = NULL;
}

/*
 * Touching at one moment and one place twice, in another frame of the same script the second time: two contacts, not
 * one found again, and the actor goes on at its velocity. In the same frame each time, as when the game answers every
 * contact by starting the script again: the same contact found again, and the actor rests at the wall. Of Tcl as of
 * DGAN.
 */
static void steps_apart(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[] = {"drift", "back"};
    static const uint8_t     rules[] = {0, 0, 1, DGX_GE_WHEN_NOW}; /* event 0 starts script 0 again */
    enum { ENDLESS = 50 }; /* the answers of a game that would never stop: come to, the contact was never known again */
    dgx_ge_anim_t            kind;

    kind_of(&kind, tcl, unit, procs, "DRIFT", names, 2,
            (test_kind_t){.rules = rules, .rule_count = 1, .events = 1});
    errors = 0;
#if DGX_GE_ANIM
    static uint8_t again[sizeof drift_anim];
    dgx_ge_anim_t  anim;
    memcpy(again, drift_anim, sizeof again);
    memcpy(again + 24, rules, sizeof rules); /* the one rule, after the header and the starts of two scripts */
    CHECK(dgx_ge_anim_open(&anim, again, sizeof again));
    const dgx_ge_anim_t *const kinds[] = {&kind, &anim};
#else
    const dgx_ge_anim_t *const kinds[] = {&kind};
#endif
    enum { COUNT = sizeof kinds / sizeof kinds[0] };
    int contacts[COUNT];
    for (int i = 0; i < COUNT; i++) {
        wall_t         once = {.answers = 1}, always = {.answers = ENDLESS};
        dgx_ge_actor_t a;

        to_the_wall(&a, kinds[i], &once);
        CHECK(once.contacts == 2);
        CHECK(once.image[0] == 2 && once.image[1] == 1);
        CHECK(a.script == 0 && a.entered_ms == 100 && a.image == 1 && a.due_ms == 200);
        CHECK(a.x == 6 * 256 && a.vx == 40 * 256);

        to_the_wall(&a, kinds[i], &always);
        contacts[i] = always.contacts;
        CHECK(always.contacts < ENDLESS);
        CHECK(a.vx == 0 && a.vy == 0 && a.x < 6 * 256);
        CHECK(a.script == 0 && a.entered_ms == 100 && a.image == 1 && a.due_ms == 200);
    }
    CHECK(contacts[COUNT - 1] == contacts[0]);
    CHECK(errors == 0);
}

/* what a mask does to another now is this damage; 0: nothing */
static bool does(const dgx_ge_actor_t *a, int mask, int on, int damage)
{
    dgx_ge_hit_t hit = {0};
    return dgx_ge_actor_hit(a, mask, on, &hit) == (damage != 0) && hit.damage == damage;
}

/* signal 1 answered with event 0, at once */
static void answer(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    if (what == DGX_GE_ANIM_SIGNAL && value == 1) dgx_ge_actor_event(actor, 0, at_ms, answer, ctx);
}

/*
 * A method the script calls says a signal, and the game answers with an event at once: the new script takes the place
 * of that method only, not of the script's, so its frame may not pause there. That is an error of Tcl told aloud, the
 * actor held; another actor, and the same one sent on, step as ever.
 */
static void jump_from_helper(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[] = {"outer", "other"};
    static const uint8_t     rules[] = {0, 0, 2, DGX_GE_WHEN_NOW, 1, 1, 2, DGX_GE_WHEN_NOW};
    dgx_ge_anim_t            kind;
    dgx_ge_actor_t           a, b;

    kind_of(&kind, tcl, unit, procs, "HELPER", names, 2,
            (test_kind_t){.rules = rules, .rule_count = 2, .events = 2});
    errors = 0;
    dgx_ge_actor_start(&a, &kind, 0, 0, 0, 0);
    advance_to(&a, 0, 200, 50, answer, NULL);
    CHECK(errors == 1);
    CHECK(a.holding && a.script == 1 && a.now[0] == 0);
    errors = 0;
    /* nobody answers: the helper returns to its script, which shows its frame */
    dgx_ge_actor_start(&b, &kind, 0, 0, 0, 0);
    advance_to(&b, 0, 150, 50, NULL, NULL);
    CHECK(!b.holding && b.script == 0 && b.image == 1 && b.due_ms == 200);
    CHECK(dgx_ge_actor_event(&a, 1, 300, answer, NULL));
    CHECK(!a.holding && a.script == 1 && a.image == 2 && a.due_ms == 400);
    CHECK(errors == 0);
}

/*
 * The same signal said by a method shared by scripts, called last by tailcall: it stands in the place of the script's own
 * method, so the event in answer leads into the other script, which shows its frames, and the old one does not go on.
 */
static void jump_from_helper_last(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[] = {"outer", "other"};
    static const uint8_t     rules[] = {0, 0, 2, DGX_GE_WHEN_NOW};
    dgx_ge_anim_t            kind;
    dgx_ge_actor_t           a, b;

    kind_of(&kind, tcl, unit, procs, "HELPER_LAST", names, 2,
            (test_kind_t){.rules = rules, .rule_count = 1, .events = 1});
    errors = 0;
    dgx_ge_actor_start(&a, &kind, 0, 0, 0, 0);
    advance_to(&a, 0, 50, 50, answer, NULL);
    CHECK(a.script == 0 && a.image == 1);
    advance_to(&a, 100, 100, 50, answer, NULL);
    CHECK(!a.holding && a.script == 1 && a.entered_ms == 100 && a.image == 2 && a.due_ms == 200);
    advance_to(&a, 150, 350, 50, answer, NULL);
    CHECK(!a.holding && a.script == 1 && a.image == 2 && a.due_ms == 400);
    CHECK(dgx_ge_actor_x(&a) == 0);
    /* nobody answers: the method goes on to its end, which is the end of the script, and the script begins again */
    dgx_ge_actor_start(&b, &kind, 0, 0, 0, 0);
    advance_to(&b, 0, 350, 50, NULL, NULL);
    CHECK(!b.holding && b.script == 0 && b.image == 1 && b.due_ms == 400);
    CHECK(dgx_ge_actor_x(&b) == 15);
    CHECK(errors == 0);
}

/*
 * A frame and a hold in a method the script calls are refused, for only the script's own method pauses. The script that
 * catches the error goes on as if it had not tried: no hold, no picture, the same step of it, and no frame shown.
 */
static void pause_refused(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[] = {"held", "shown", "none"};
    dgx_ge_anim_t            kind;
    dgx_ge_actor_t           a;

    kind_of(&kind, tcl, unit, procs, "REFUSED", names, 3, (test_kind_t){.params = 1});
    errors = 0;
    dgx_ge_actor_start(&a, &kind, 0, 0, 0, 0);
    for (uint32_t t = 0; t < 1000; t += 100) {
        dgx_ge_actor_advance(&a, t, NULL, NULL);
        CHECK(!a.holding && a.image == (t % 200 ? 6 : 5) && a.due_ms == t + 100);
    }
    dgx_ge_actor_start(&a, &kind, 1, 0, 0, 0);
    dgx_ge_actor_advance(&a, 100, NULL, NULL);
    CHECK(a.params[0] == 1 && a.image == 2 && a.image_dx == 0 && a.image_dy == 0 && a.due_ms == 200 && !a.holding);
    CHECK(does(&a, 1, 2, 1) && does(&a, 3, 2, 2));
    dgx_ge_actor_start(&a, &kind, 2, 0, 0, 0);
    advance_to(&a, 0, 200, 50, NULL, NULL);
    CHECK(a.holding && a.image == -1 && a.image_dx == 0 && a.params[0] == 1);
    CHECK(errors == 0);
}

/*
 * What a script keeps over a frame and where a frame may stand (class KEEPS), as the description of the commands says: the
 * right ones come to picture 9, each of the wrong ones holds before it, with one error that says why.
 */
static void kept_over_frames(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[] = {"literal", "constant", "words", "picked", "four",   "bodies", "caught", "moves",    "made",  "text",
                                        "message", "read",     "over",  "five",   "twice",  "called", "held",   "mapped",   "handled", "nested",
                                        "answered", "leads",   "waits", "spins"};
    static const char *const wrong[] = {NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
                                        "variable \"l\" holds a list made", "variable \"s\" holds a value made", "variable \"m\" holds a value made",
                                        "variable \"l\" holds a list made", "variable \"l\" holds a list made", "has 5 local variables, more than the 4",
                                        "has 6 local variables, more than the 4", "in a procedure another one called", "in a procedure another one called",
                                        "in the body of lmap", "in try after its body", "after other words", "a tailcall waits",
                                        "in a procedure another one called", "cannot wait", "ran out of its 4096 steps"};
    enum { SCRIPTS = sizeof names / sizeof names[0] };
    _Static_assert(SCRIPTS == sizeof wrong / sizeof wrong[0], "what is wrong with every script");
    /* event 0 leads out of the one that is answered */
    static const uint8_t  rules[] = {0, 20, 0 + 1, DGX_GE_WHEN_NOW};
    static dgx_ge_anim_t  kind;

    CHECK(!strcmp(names[20], "answered"));
    kind_of(&kind, tcl, unit, procs, "KEEPS", names, SCRIPTS, (test_kind_t){.params = 1, .rules = rules, .rule_count = 1, .events = 1});
    for (int i = 0; i < SCRIPTS; i++) {
        dgx_ge_actor_t a;
        errors = 0, last_error[0] = 0;
        dgx_ge_actor_start(&a, &kind, i, 0, 0, 0);
        advance_to(&a, 0, 200, 10, answer, NULL);
        const bool right = wrong[i] ? errors == 1 && a.holding && a.image != 9 && strstr(last_error, wrong[i]) : errors == 0 && !a.holding && a.image == 9;
        if (!right) fprintf(stderr, "%s: picture %d, %d errors: %s\n", names[i], a.image, errors, last_error);
        CHECK(right);
    }
    errors = 0;
}

/*
 * The example in the description of the actor's commands (class WALKER), put together from its own lines on and keys as
 * the -p file gives them, and played by the buttons: it stands, walks, is stopped at its branch, jumps and stands again.
 */
static void example_plays(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    enum { STAND, WALK, JUMP, SCRIPTS };
    enum { R = DGX_GE_KEY_RIGHT, A = DGX_GE_KEY_A };
    static const char *const names[SCRIPTS] = {"stand", "walk", "jump"};
    static const struct {
        uint32_t ms, held;
    } tape[] = {{0, 0}, {100, R}, {350, 0}, {600, A}, {650, 0}};
    /* at that moment: its script, picture, place */
    static const struct {
        uint32_t ms;
        int      script, image, x, y;
    } seen[] = {{0, STAND, 1, 0, 0},   {100, WALK, 2, 0, 0},    {200, WALK, 3, 2, 0},   {300, WALK, 2, 4, 0},   {400, WALK, 3, 6, 0}, {490, WALK, 3, 6, 0},
                {500, STAND, 1, 8, 0}, {600, JUMP, 0, 8, 0}, {640, JUMP, 0, 8, -6}, {710, JUMP, 0, 8, -10}, {810, STAND, 1, 8, 0}};
    uint16_t       keys[SCRIPTS] = {0};
    uint8_t        rules[4 * 8];
    int32_t        first = -1;
    int            count = 0, numbers[SCRIPTS];
    dgx_ge_anim_t  kind;
    dgx_ge_actor_t a;
    dgx_ge_input_t in = {0};
    char           line[256];
    FILE          *f = fopen(procs, "r");

    for (int i = 0; i < SCRIPTS; i++) numbers[i] = method_number(procs, "WALKER", names[i]);
    while (f && fgets(line, sizeof line, f)) {
        int event, from, to, when, scripts[2];
        if (sscanf(line, "declare WALKER on %d %d %d %d", &event, &from, &to, &when) == 4 && count < 8) {
            uint8_t *r = rules + 4 * count++;
            r[0] = (uint8_t)event, r[3] = (uint8_t)when;
            for (int i = 0; i < SCRIPTS; i++) {
                if (numbers[i] == from) r[1] = (uint8_t)i;
                if (numbers[i] == to) r[2] = (uint8_t)(i + 1);
            }
        }
        if (sscanf(line, "declare WALKER keys %d %d %d", &event, &scripts[0], &scripts[1]) == 3)
            for (int i = 0; i < SCRIPTS; i++)
                if (numbers[i] == scripts[0] || numbers[i] == scripts[1]) keys[i] = (uint16_t)(event + 1);
        sscanf(line, "variable WALKER jumps 0 %d", &first);
    }
    if (f) fclose(f);
    CHECK(count == 3 && keys[STAND] && keys[WALK] && !keys[JUMP] && first == 0);
    kind_of(&kind, tcl, unit, procs, "WALKER", names, SCRIPTS,
            (test_kind_t){.initial = &first, .params = 1, .rules = rules, .rule_count = (uint16_t)count, .events = 3, .keys = keys});
    errors = 0;
    dgx_ge_actor_start(&a, &kind, STAND, 0, 0, 0);
    size_t held = 0, look = 0;
    for (uint32_t t = 0; t <= 900; t += 10) {
        while (held + 1 < sizeof tape / sizeof tape[0] && tape[held + 1].ms <= t) held++;
        dgx_ge_input_update(&in, tape[held].held);
        dgx_ge_actor_control(&a, &in, t, NULL, NULL);
        dgx_ge_actor_advance(&a, t, NULL, NULL);
        if (look == sizeof seen / sizeof seen[0] || seen[look].ms != t) continue;
        const bool right = a.script == seen[look].script && a.image == seen[look].image && dgx_ge_actor_x(&a) == seen[look].x && dgx_ge_actor_y(&a) == seen[look].y;
        if (!right) fprintf(stderr, "example at %u: script %d, picture %d, at %d %d\n", t, a.script, a.image, dgx_ge_actor_x(&a), dgx_ge_actor_y(&a));
        CHECK(right);
        look++;
    }
    CHECK(look == sizeof seen / sizeof seen[0] && a.params[0] == 1 && errors == 0);
}

/* signal 3 answered by moving the actor itself on to that very moment */
static void advance_in_say(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    if (what == DGX_GE_ANIM_SIGNAL && value == 3) dgx_ge_actor_advance(actor, at_ms, advance_in_say, ctx);
}

/* a game that advances an actor from inside its own say: an error, and the actor stops at its next frame */
static void advanced_in_say(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[] = {"count"};
    dgx_ge_anim_t            kind;
    dgx_ge_actor_t           a;

    kind_of(&kind, tcl, unit, procs, "TALLY", names, 1, (test_kind_t){.params = 1});
    errors = 0;
    dgx_ge_actor_start(&a, &kind, 0, 0, 0, 0);
    advance_to(&a, 0, 500, 50, advance_in_say, NULL);
    CHECK(errors == 1 && a.holding && a.params[0] == 1 && a.image == 1);
    errors = 0;
}

typedef struct {
    const dgx_ge_actor_t *quiet; /* one rehearsed inside the say: nothing of it may be heard */
    dgx_ge_actor_t       *rehearsed;
    uint32_t              until;
    int                   heard, heard_quiet;
} listening_t;

/* everything said counted; at the first, the other actor rehearsed up to until */
static void listen(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    listening_t *l = ctx;
    (void)what, (void)value, (void)at_ms;
    if (actor == l->quiet) l->heard_quiet++;
    else l->heard++;
    if (l->rehearsed) {
        dgx_ge_actor_t *r = l->rehearsed;
        l->rehearsed      = NULL;
        dgx_ge_actor_rehearse(r, l->until);
    }
}

/*
 * A rehearsal tells the game nothing, even one made inside what another actor says, and comes to the params, the
 * picture and the place the steps of the game come to.
 */
static void rehearse_silent(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[] = {"count"};
    static const int32_t     initial[] = {0};
    dgx_ge_anim_t            kind;
    dgx_ge_actor_t           played, quiet, other;
    listening_t              l = {&quiet, NULL, 0, 0, 0};

    kind_of(&kind, tcl, unit, procs, "TALLY", names, 1, (test_kind_t){.initial = initial, .params = 1});
    errors = 0;
    dgx_ge_actor_start(&played, &kind, 0, 0, 0, 0);
    advance_to(&played, 0, 1000, 50, listen, &l);
    CHECK(played.params[0] == 11);
    CHECK(l.heard == 33 && l.heard_quiet == 0);

    dgx_ge_actor_start(&quiet, &kind, 0, 0, 0, 0);
    dgx_ge_actor_start(&other, &kind, 0, 0, 0, 0);
    l = (listening_t){&quiet, &quiet, 1000, 0, 0};
    dgx_ge_actor_advance(&other, 0, listen, &l);
    CHECK(l.rehearsed == NULL && l.heard == 3);
    CHECK(l.heard_quiet == 0);
    CHECK(quiet.params[0] == played.params[0]);
    CHECK(same_to_see(&quiet, &played));
    CHECK(dgx_ge_actor_x(&quiet) == dgx_ge_actor_x(&played));
    CHECK(other.params[0] == 1);
    CHECK(errors == 0);
}

/*
 * A thing of a kind of Tcl kept in the world: its record taken in the middle of a method, the actor made again of it
 * (dgx_ge_object_actor) and of the same record saved and loaded, each comes to the state the one that went on comes to.
 */
static void world_replay(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[] = {"count"};
    static const int32_t     initial[] = {0};
    dgx_ge_anim_t            kind;
    dgx_ge_actor_t           went, again, loaded;
    dgx_ge_object_t          record = {.scene = 3}, got;
    static uint8_t           blob[4096];

    kind_of(&kind, tcl, unit, procs, "TALLY", names, 1, (test_kind_t){.initial = initial, .params = 1});
    errors = 0;
    dgx_ge_actor_start(&went, &kind, 0, 20, 30, 0);
    went.flip = true;
    advance_to(&went, 0, 1250, 50, NULL, NULL);
    dgx_ge_object_of(&record, &went);
    CHECK(record.script == 0 && record.since_ms == 1200 && record.params[0] == 12 && record.flip);

    dgx_ge_object_actor(&record, &kind, &again);
    advance_to(&again, 1250, 2000, 50, NULL, NULL);

    dgx_ge_world_t *w = dgx_ge_world_create(4), *w2 = dgx_ge_world_create(4);
    CHECK(w && w2);
    const int32_t handle = dgx_ge_world_add(w, &record);
    dgx_ge_save_t s;
    dgx_ge_save_begin(&s, blob, sizeof blob, 0, 1250);
    dgx_ge_world_save(w, &s);
    const size_t  bytes = dgx_ge_save_end(&s);
    dgx_ge_load_t l;
    CHECK(bytes > 0 && dgx_ge_load_open(&l, blob, bytes, 0, NULL) && dgx_ge_world_load(w2, &l, 0));
    CHECK(dgx_ge_world_get(w2, handle, &got));
    dgx_ge_object_actor(&got, &kind, &loaded);
    advance_to(&loaded, 1250, 2000, 50, NULL, NULL);
    dgx_ge_world_destroy(&w);
    dgx_ge_world_destroy(&w2);

    advance_to(&went, 1300, 2000, 50, NULL, NULL);
    CHECK(went.params[0] == 21);
    CHECK(same_to_see(&again, &went) && again.params[0] == went.params[0] && again.entered_ms == went.entered_ms);
    CHECK(same_to_see(&loaded, &went) && loaded.params[0] == went.params[0] && loaded.entered_ms == went.entered_ms);
    CHECK(errors == 0);
}

/*
 * The lives of cells: the same two kinds, spikes and a gate, of code and of Tcl, each played over a ground of its own. The
 * kinds of Tcl have the numbers of those of code and LIFE_KINDS more; those of code are refused in a build without their
 * machine.
 */
enum { LIFE_SPIKE, LIFE_GATE, LIFE_KINDS };
enum { GROUND_CELLS = 4, GROUND_LIVES = 3, GROUND_SAID = 64 };
static dgx_ge_anim_t life_kinds[2 * LIFE_KINDS];

/* what the game does once it hears a signal of a life, before that life goes on */
typedef enum { HEAR_ONLY, HEAR_EVENT, HEAR_STOP, HEAR_BEGIN, HEAR_SAVE } hearing_t;

typedef struct {
    dgx_ge_kinds_t kinds;
    dgx_ge_cells_t cells;
    int            first; /* the number of its first kind */
    int            tiles[GROUND_CELLS], mods[GROUND_CELLS];
    int            count; /* what its lives have said: the cell, a signal or a sound (100 more) and the moment */
    struct {
        int      cell, what;
        uint32_t at_ms;
    } said[GROUND_SAID];
    hearing_t hears;
    int       signal, event; /* the signal it answers, with what event */
    bool      answering;
    uint8_t   blob[1024]; /* the save made in the answer */
    size_t    bytes;
} ground_t;

static void ground_get(uint16_t cell, int *tile, int *mod, void *ctx)
{
    const ground_t *g = ctx;
    *tile = g->tiles[cell], *mod = g->mods[cell];
}

static void ground_set(uint16_t cell, int tile, int mod, void *ctx)
{
    ground_t *g = ctx;
    g->tiles[cell] = tile, g->mods[cell] = mod;
}

static void ground_said(ground_t *g, int cell, int what, uint32_t at_ms)
{
    CHECK(g->count < GROUND_SAID);
    if (g->count == GROUND_SAID) return;
    g->said[g->count].cell = cell, g->said[g->count].what = what, g->said[g->count++].at_ms = at_ms;
}

/* the lives of a ground as a save, of nothing else */
static size_t ground_saved(const ground_t *g, uint8_t *blob, size_t room)
{
    dgx_ge_save_t s;
    dgx_ge_save_begin(&s, blob, room, 0, 0);
    dgx_ge_cells_save(&g->cells, &s);
    return dgx_ge_save_end(&s);
}

static void ground_signal(uint16_t cell, int value, uint32_t at_ms, void *ctx)
{
    ground_t *g = ctx;
    ground_said(g, cell, value, at_ms);
    if (value != g->signal || g->answering) return;
    g->answering = true;
    switch (g->hears) {
    case HEAR_ONLY: break;
    case HEAR_EVENT: dgx_ge_cells_event(&g->cells, cell, (uint16_t)(g->first + LIFE_GATE), g->event, -1, 0, at_ms); break;
    case HEAR_STOP: dgx_ge_cells_stop(&g->cells, cell); break;
    case HEAR_BEGIN: dgx_ge_cells_event(&g->cells, 3, (uint16_t)(g->first + LIFE_SPIKE), SPIKE_SENSE, -1, 0, at_ms); break;
    case HEAR_SAVE: g->bytes = ground_saved(g, g->blob, sizeof g->blob); break;
    }
    g->answering = false;
}

static void ground_sound(uint16_t cell, int sound, uint32_t at_ms, void *ctx)
{
    ground_said(ctx, cell, 100 + sound, at_ms);
}

static void ground_begins(ground_t *g, int first)
{
    static const dgx_ge_pack_t no_pack; /* there are no more kinds than these */
    *g = (ground_t){.kinds = {.pack = &no_pack, .anims = life_kinds, .capacity = 2 * LIFE_KINDS}, .first = first};
    CHECK(dgx_ge_cells_init(&g->cells, &g->kinds, GROUND_LIVES,
                            &(dgx_ge_cells_io_t){.get = ground_get, .set = ground_set, .signal = ground_signal, .sound = ground_sound, .cells = GROUND_CELLS, .ctx = g}));
}

/* the two grounds are the same: the cells, their lives in their order, all that a kind of either machine keeps, and what was said; later: b so much later */
static bool same_ground(const ground_t *a, const ground_t *b, uint32_t later)
{
    bool same = a->cells.count == b->cells.count && a->count == b->count && !memcmp(a->mods, b->mods, sizeof a->mods) && !memcmp(a->tiles, b->tiles, sizeof a->tiles);
    for (int i = 0; same && i < a->cells.count; i++) {
        const dgx_ge_life_t *p = &a->cells.lives[i], *q = &b->cells.lives[i];
        same = p->cell == q->cell && p->kind - a->first == q->kind - b->first && p->script == q->script && p->pending == q->pending &&
               p->pending_when == q->pending_when && p->due_ms + later == q->due_ms && !memcmp(p->own, q->own, sizeof p->own);
    }
    for (int i = 0; same && i < a->count; i++)
        same = a->said[i].cell == b->said[i].cell && a->said[i].what == b->said[i].what && a->said[i].at_ms + later == b->said[i].at_ms;
    return same;
}

/* an event of a tape: at that moment, for that cell, of that kind; an own param given with it, 0 none */
typedef struct {
    uint32_t ms;
    int      cell, kind, event, up;
} trodden_t;

/* the events of the tape of the moment t, then every life moved on to it */
static void ground_plays(ground_t *g, const trodden_t *tape, int n, uint32_t t, uint32_t later)
{
    for (int i = 0; i < n; i++)
        if (tape[i].ms == t)
            dgx_ge_cells_event(&g->cells, (uint16_t)tape[i].cell, (uint16_t)(g->first + tape[i].kind), tape[i].event, tape[i].up ? 0 : -1, tape[i].up, t + later);
    dgx_ge_cells_play(&g->cells, t + later);
}

/* the parts of a kind of Tcl with the rules of a kind of code, as its blob of version 13 has them */
static test_kind_t with_rules_of(const uint8_t *code, test_kind_t parts)
{
    const unsigned scripts = code[6], params = code[10];
    parts.events     = code[8];
    parts.rules      = code + 20 + 2 * scripts + 2 * params;
    parts.rule_count = (uint16_t)(code[14] | code[15] << 8);
    return parts;
}

/* the kinds of the lives, those of Tcl with the rules of those of code */
static void lives_kinds(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const int32_t  spike_initial[] = {0, 0}, gate_initial[] = {0, 0, 300, 0};

#if DGX_GE_ANIM
    CHECK(dgx_ge_anim_open(&life_kinds[LIFE_SPIKE], spike_anim, sizeof spike_anim) && dgx_ge_anim_open(&life_kinds[LIFE_GATE], gate_anim, sizeof gate_anim));
#endif
    kind_of(&life_kinds[LIFE_KINDS + LIFE_SPIKE], tcl, unit, procs, "SPIKE", spike_scripts, 4,
            with_rules_of(spike_anim, (test_kind_t){.initial = spike_initial, .params = 2}));
    kind_of(&life_kinds[LIFE_KINDS + LIFE_GATE], tcl, unit, procs, "GATE", gate_scripts, 4,
            with_rules_of(gate_anim, (test_kind_t){.initial = gate_initial, .params = 4}));
    for (int i = 0; i < 2 * LIFE_KINDS; i++) life_kinds[i].id = (uint16_t)i;
}

#if DGX_GE_ANIM
/* the two machines by one tape, all their lives compared every_ms: how many moments they were not the same at */
static int lives_apart(ground_t *code, ground_t *tcl, const trodden_t *tape, int n, uint32_t every_ms, uint32_t until)
{
    int apart = 0;
    for (uint32_t t = 0; t <= until; t += every_ms) {
        ground_plays(code, tape, n, t, 0);
        ground_plays(tcl, tape, n, t, 0);
        const bool same = same_ground(code, tcl, 0);
        if (!same && !apart++)
            for (int i = 0; i < code->cells.count && i < tcl->cells.count; i++) {
                const dgx_ge_life_t *p = &code->cells.lives[i], *q = &tcl->cells.lives[i];
                fprintf(stderr, "at %u: cell %d %d, script %d %d, waits %d %d, due %u %u, mod %d %d\n", t, p->cell, q->cell, p->script, q->script,
                        p->pending, q->pending, p->due_ms, q->due_ms, code->mods[p->cell], tcl->mods[q->cell]);
            }
        else apart += !same;
    }
    return apart;
}

/*
 * Spikes trodden on, whatever they were doing before, once and again at every moment of their way, played often and
 * seldom: the modifier of the cell and the end of the life are those of the code.
 */
static void spikes_live(void)
{
    static const int      begun[] = {0, 1, 3, 6, 8, 0x80, 0x81, 0x86, 0x8F, 255};
    static const uint32_t every[] = {5, 250};
    ground_t              code, tcl;

    for (int i = 0; i < (int)(sizeof begun / sizeof begun[0]); i++)
        for (uint32_t again = 0; again <= 2000; again += 250)
            for (int e = 0; e < 2; e++) {
                const trodden_t tape[] = {{0, 1, LIFE_SPIKE, SPIKE_SENSE, 0}, {again, 1, LIFE_SPIKE, SPIKE_SENSE, 0}, {500, 2, LIFE_SPIKE, SPIKE_SENSE, 0}};
                ground_begins(&code, 0), ground_begins(&tcl, LIFE_KINDS);
                code.mods[1] = tcl.mods[1] = begun[i];
                const int apart = lives_apart(&code, &tcl, tape, 3, every[e], 5000);
                if (apart) fprintf(stderr, "spikes from %d, again at %u: %d moments apart\n", begun[i], again, apart);
                CHECK(apart == 0 && tcl.cells.count == 0 && tcl.mods[2] == 0);
                dgx_ge_cells_free(&code.cells), dgx_ge_cells_free(&tcl.cells);
            }
}
#endif

/* spikes by the numbers: out in five ticks of 83 ms, 14 more there, and in again */
static void spikes_by_numbers(void)
{
    ground_t tcl;

    ground_begins(&tcl, LIFE_KINDS);
    CHECK(dgx_ge_cells_event(&tcl.cells, 1, LIFE_KINDS + LIFE_SPIKE, SPIKE_SENSE, -1, 0, 1000));
    CHECK(tcl.count == 1 && tcl.said[0].what == 149 && tcl.said[0].at_ms == 1000 && tcl.mods[1] == 0);
    dgx_ge_cells_play(&tcl.cells, 1082);
    CHECK(tcl.mods[1] == 0);
    dgx_ge_cells_play(&tcl.cells, 1083);
    CHECK(tcl.mods[1] == 1);
    dgx_ge_cells_play(&tcl.cells, 1000 + 5 * 83);
    CHECK(tcl.mods[1] == 0x8F);
    dgx_ge_cells_play(&tcl.cells, 1000 + 20 * 83);
    CHECK(tcl.mods[1] == 6 && dgx_ge_cells_living(&tcl.cells, 1));
    dgx_ge_cells_play(&tcl.cells, 1000 + 23 * 83);
    CHECK(tcl.mods[1] == 0 && tcl.cells.count == 0);
    dgx_ge_cells_free(&tcl.cells);
}

#if DGX_GE_ANIM
/* a gate up and down, its own params, a passing that waits, a light that blinks by the end of its method; and the game that answers what it says at once */
static void gates_live(void)
{
    static const trodden_t tape[] = {
        {0, 0, LIFE_GATE, GATE_OPEN, 0},      {0, 1, LIFE_GATE, GATE_FLICKER, 0}, {100, 2, LIFE_GATE, GATE_OPEN, 700}, {450, 1, LIFE_GATE, GATE_OPEN, 200},
        {700, 0, LIFE_GATE, GATE_SHUT, 0},    {800, 0, LIFE_GATE, GATE_OPEN, 100}, {1500, 2, LIFE_GATE, GATE_SHUT, 0}, {2600, 2, LIFE_GATE, GATE_OPEN, 0},
        {3000, 0, LIFE_GATE, GATE_FLICKER, 0},
    };
    static const struct {
        hearing_t hears;
        int       signal, event;
    } answers[] = {{HEAR_ONLY, 0, 0}, {HEAR_EVENT, 7, GATE_SHUT}, {HEAR_EVENT, 1, GATE_OPEN}, {HEAR_EVENT, 1, GATE_FLICKER}, {HEAR_EVENT, 7, GATE_OPEN},
                   {HEAR_STOP, 7, 0}, {HEAR_STOP, 1, 0}, {HEAR_BEGIN, 7, 0}};
    static const uint32_t every[] = {5, 50, 350};
    ground_t              code, tcl;

    for (int i = 0; i < (int)(sizeof answers / sizeof answers[0]); i++)
        for (int e = 0; e < 3; e++) {
            ground_begins(&code, 0), ground_begins(&tcl, LIFE_KINDS);
            code.hears = tcl.hears = answers[i].hears, code.signal = tcl.signal = answers[i].signal, code.event = tcl.event = answers[i].event;
            /* an event that means nothing to the rest: the life plays its script 0, which speaks */
            CHECK(dgx_ge_cells_event(&code.cells, 3, LIFE_GATE, GATE_SHUT, -1, 0, 0) && dgx_ge_cells_event(&tcl.cells, 3, LIFE_KINDS + LIFE_GATE, GATE_SHUT, -1, 0, 0));
            dgx_ge_cells_stop(&code.cells, 3), dgx_ge_cells_stop(&tcl.cells, 3);
            const int apart = lives_apart(&code, &tcl, tape, sizeof tape / sizeof tape[0], every[e], 4200);
            if (apart) fprintf(stderr, "gates, answer %d, every %u: %d moments apart\n", i, every[e], apart);
            CHECK(apart == 0 && tcl.count > 1);
            dgx_ge_cells_free(&code.cells), dgx_ge_cells_free(&tcl.cells);
        }
}
#endif

/* a cell with a life of a kind of Tcl, kept in the middle of its method between two calls, does what one of code does */
static void cell_lives(void)
{
    errors = 0;
#if DGX_GE_ANIM
    spikes_live();
    gates_live();
#endif
    spikes_by_numbers();
    CHECK(errors == 0);
}

/* the lives of a save taken into a ground of cells as those of another are, later by so much */
static bool ground_loads(ground_t *into, const ground_t *of, const uint8_t *blob, size_t bytes, uint32_t later)
{
    dgx_ge_load_t l;
    ground_begins(into, of->first);
    memcpy(into->tiles, of->tiles, sizeof into->tiles);
    memcpy(into->mods, of->mods, sizeof into->mods);
    return dgx_ge_load_open(&l, blob, bytes, 0, NULL) && dgx_ge_cells_load(&into->cells, &l, later);
}

/* saved at any moment and loaded, the clock a second and more later: the lives go on as those that were not */
static void saved_anywhere(int first)
{
    enum { LATER = 1234, UNTIL = 3000 };
    static const trodden_t tape[] = {{0, 0, LIFE_GATE, GATE_OPEN, 0},     {0, 1, LIFE_SPIKE, SPIKE_SENSE, 0}, {30, 2, LIFE_GATE, GATE_FLICKER, 0},
                                     {600, 2, LIFE_GATE, GATE_OPEN, 100}, {800, 1, LIFE_SPIKE, SPIKE_SENSE, 0}, {1000, 0, LIFE_GATE, GATE_OPEN, 200}};
    enum { TAPE = sizeof tape / sizeof tape[0] };
    static uint8_t blob[1024];
    ground_t       went, loaded;

    for (uint32_t at = 35; at < 1500; at += 35) {
        ground_begins(&went, first);
        for (uint32_t t = 0; t <= at; t += 5) ground_plays(&went, tape, TAPE, t, 0);
        const size_t bytes = ground_saved(&went, blob, sizeof blob);
        CHECK(went.cells.count == 3 && ground_loads(&loaded, &went, blob, bytes, LATER));
        went.count = 0;
        int apart  = !same_ground(&went, &loaded, LATER);
        for (uint32_t t = at + 5; t <= UNTIL; t += 5) {
            ground_plays(&went, tape, TAPE, t, 0);
            ground_plays(&loaded, tape, TAPE, t, LATER);
            apart += !same_ground(&went, &loaded, LATER);
        }
        if (apart) fprintf(stderr, "saved at %u: %d moments apart\n", at, apart);
        CHECK(apart == 0 && went.count > 0);
        dgx_ge_cells_free(&went.cells), dgx_ge_cells_free(&loaded.cells);
    }
}

/* saved by the game in what a life says in its first step: the life is as it was before the step, about to enter its script, and makes that step again */
static void saved_at_first_step(int first)
{
    ground_t went, loaded;

    ground_begins(&went, first);
    went.hears = HEAR_SAVE, went.signal = 1;
    CHECK(dgx_ge_cells_event(&went.cells, 0, (uint16_t)(first + LIFE_GATE), GATE_SHUT, -1, 0, 100) && went.count == 1 && went.bytes);
    CHECK(ground_loads(&loaded, &went, went.blob, went.bytes, 0) && loaded.cells.count == 1 && loaded.count == 0);
    dgx_ge_cells_play(&loaded.cells, 100);
    CHECK(same_ground(&went, &loaded, 0) && loaded.count == 1);
    dgx_ge_cells_play(&went.cells, 150), dgx_ge_cells_play(&loaded.cells, 150);
    CHECK(went.cells.count == 0 && loaded.cells.count == 0);
    dgx_ge_cells_free(&went.cells), dgx_ge_cells_free(&loaded.cells);
}

#if DGX_GE_ANIM
/* the lives of kinds of code are saved in the bytes they always were */
static void saved_as_before(void)
{
    static uint8_t blob[1024], wanted[1024];
    ground_t       g;
    dgx_ge_save_t  s;

    ground_begins(&g, 0);
    CHECK(dgx_ge_cells_event(&g.cells, 2, LIFE_GATE, GATE_OPEN, 0, 100, 0) && dgx_ge_cells_event(&g.cells, 1, LIFE_SPIKE, SPIKE_SENSE, -1, 0, 0));
    dgx_ge_cells_play(&g.cells, 110);
    dgx_ge_save_begin(&s, wanted, sizeof wanted, 0, 0);
    dgx_ge_save_chunk(&s, "CELL");
    dgx_ge_save_u16(&s, 2), dgx_ge_save_u8(&s, DGX_GE_CELL_OWN);
    for (int i = 0; i < 2; i++) {
        const dgx_ge_life_t *f = &g.cells.lives[i];
        CHECK(f->pc != 0);
        dgx_ge_save_u16(&s, f->cell), dgx_ge_save_u16(&s, f->kind), dgx_ge_save_u8(&s, f->script), dgx_ge_save_u8(&s, f->pending);
        dgx_ge_save_u8(&s, f->pending_when), dgx_ge_save_u16(&s, f->pc), dgx_ge_save_u32(&s, f->due_ms);
        for (int k = 0; k < DGX_GE_CELL_OWN; k++) dgx_ge_save_i32(&s, f->own[k]);
    }
    dgx_ge_save_chunk_end(&s);
    const size_t bytes = dgx_ge_save_end(&s);
    CHECK(bytes && ground_saved(&g, blob, sizeof blob) == bytes && !memcmp(blob, wanted, bytes));
    dgx_ge_cells_free(&g.cells);
}
#endif

/* a life in a save made by hand: what its light context is said to be, and so many bytes of it */
typedef struct {
    dgx_ge_life_t life;
    int           bytes; /* what the save says of the length of the record, all of it there */
    bool          cut;   /* the chunk ends in the record */
    bool          bare;  /* no record at all, as after a life of a kind of code */
    int           more;  /* so many bytes after the life */
} forged_t;

static bool forged_loads(ground_t *g, const forged_t *f)
{
    static const uint8_t none[8];
    static uint8_t       blob[1024];
    const dgx_ge_life_t *life = &f->life;
    dgx_ge_save_t        s;
    dgx_ge_load_t        l;
    const int            whole = (int)sizeof life->steps;

    dgx_ge_save_begin(&s, blob, sizeof blob, 0, 0);
    dgx_ge_save_chunk(&s, "CELL");
    dgx_ge_save_u16(&s, 1), dgx_ge_save_u8(&s, DGX_GE_CELL_OWN);
    dgx_ge_save_u16(&s, life->cell), dgx_ge_save_u16(&s, life->kind), dgx_ge_save_u8(&s, life->script), dgx_ge_save_u8(&s, life->pending);
    dgx_ge_save_u8(&s, life->pending_when), dgx_ge_save_u16(&s, life->pc ? life->pc : (uint16_t)(life->entering | life->framed << 1));
    dgx_ge_save_u32(&s, life->due_ms);
    for (int k = 0; k < DGX_GE_CELL_OWN; k++) dgx_ge_save_i32(&s, life->own[k]);
    if (!f->bare) {
        dgx_ge_save_u16(&s, (uint16_t)f->bytes);
        dgx_ge_save_bytes(&s, &life->steps, (size_t)(f->cut ? whole - 1 : f->bytes < whole ? f->bytes : whole));
        if (f->bytes > whole) dgx_ge_save_bytes(&s, none, (size_t)(f->bytes - whole));
    }
    dgx_ge_save_bytes(&s, none, (size_t)f->more);
    dgx_ge_save_chunk_end(&s);
    const size_t bytes = dgx_ge_save_end(&s);

    /* the check alone changes nothing, and says what the load does; refused, the lives are as they were */
    static dgx_ge_life_t before[GROUND_LIVES];
    CHECK(bytes && dgx_ge_load_open(&l, blob, bytes, 0, NULL));
    const dgx_ge_load_t was   = l;
    const int           count = g->cells.count;
    memcpy(before, g->cells.lives, sizeof before);
    const bool can = dgx_ge_cells_load_check(&g->cells, &l);
    CHECK(!memcmp(&was, &l, sizeof l) && g->cells.count == count && !memcmp(before, g->cells.lives, sizeof before));
    const bool taken = dgx_ge_cells_load(&g->cells, &l, 0);
    CHECK(taken == can && (taken || (g->cells.count == count && !memcmp(before, g->cells.lives, sizeof before))));
    return taken;
}

/* a record that no light context of the life's kind left is refused, and so is one of another length */
static void saved_spoiled(void)
{
    ground_t g, into;

    ground_begins(&g, LIFE_KINDS), ground_begins(&into, LIFE_KINDS);
    CHECK(dgx_ge_cells_event(&g.cells, 1, LIFE_KINDS + LIFE_SPIKE, SPIKE_SENSE, -1, 0, 0) &&
          dgx_ge_cells_event(&g.cells, 2, LIFE_KINDS + LIFE_GATE, GATE_OPEN, -1, 0, 0) &&
          dgx_ge_cells_event(&into.cells, 3, LIFE_KINDS + LIFE_GATE, GATE_FLICKER, -1, 0, 0));
    dgx_ge_cells_play(&g.cells, 210);
    const int      whole = (int)sizeof g.cells.lives[0].steps;
    const forged_t spike = {.life = g.cells.lives[0], .bytes = whole}, gate = {.life = g.cells.lives[1], .bytes = whole};
    forged_t       f;

    /* as they are, they load */
    CHECK(gate.life.framed && !gate.life.entering);
    CHECK(forged_loads(&into, &spike) && forged_loads(&into, &gate) && into.cells.lives[0].cell == 2);
    errors = 0;
    /* another length: of another number of cells, none, more than there is */
    static const int lengths[] = {0, -1, -5, 1, 5};
    for (int i = 0; i < 5; i++) {
        f       = gate;
        f.bytes = lengths[i] ? whole + lengths[i] : 0;
        CHECK(!forged_loads(&into, &f));
    }
    f = gate, f.cut = true;
    CHECK(!forged_loads(&into, &f));
    CHECK(errors == 0); /* not asked of the interpreter */
    /* bytes after the last life, whichever machine it is of */
    f = gate, f.more = 1;
    CHECK(!forged_loads(&into, &f));
    f = gate, f.life.kind = LIFE_GATE, f.life.entering = f.life.framed = false, f.bare = true;
    CHECK(forged_loads(&into, &f) == DGX_GE_ANIM); /* a life of a kind this build has no machine for */
    f.more = 1;
    CHECK(!forged_loads(&into, &f));
    CHECK(forged_loads(&into, &gate));
    /* the members of the record, each spoiled */
    f = gate, f.life.steps.light.module ^= 1;
    CHECK(!forged_loads(&into, &f));
    f = gate, f.life.steps.light.proc ^= 0x4000;
    CHECK(!forged_loads(&into, &f));
    f = gate, ++f.life.steps.light.pc;
    CHECK(!forged_loads(&into, &f));
    f = gate, f.life.steps.light.state = 77;
    CHECK(!forged_loads(&into, &f));
    f = gate, --f.life.steps.light.cells;
    CHECK(!forged_loads(&into, &f));
    f = gate, memset(f.life.steps.words + sizeof(dgx_tcl_light_t) / 4, 0xEE, sizeof f.life.steps - sizeof(dgx_tcl_light_t));
    CHECK(!forged_loads(&into, &f));
    CHECK(errors == 2 * 5); /* all but the state are found by the interpreter, asked by the check alone and by the load, which checks first */
    errors = 0;
    /* right ones, but of no class, of another kind, of its class with a method of another, ended; more said of it than there is to say */
    f = gate, f.life.steps.light.cls = 0;
    CHECK(!forged_loads(&into, &f));
    f = gate, f.life.steps = spike.life.steps;
    CHECK(!forged_loads(&into, &f));
    f = gate, f.life.steps.light.cls = spike.life.steps.light.cls;
    CHECK(!forged_loads(&into, &f));
    f = gate;
    CHECK(dgx_tcl_light_init(&f.life.steps.light, DGX_GE_ACTOR_CELLS) == DGX_TCL_OK && !forged_loads(&into, &f));
    f.life.steps.light.cls = gate.life.steps.light.cls;
    CHECK(!forged_loads(&into, &f));
    f = gate, f.life.pc = 4;
    CHECK(!forged_loads(&into, &f));
    /* about to be entered anew: the record is of no use, whatever it holds */
    f = gate, f.life.entering = true, f.life.framed = false, f.life.script = 0, memset(&f.life.steps, 0xEE, sizeof f.life.steps);
    CHECK(forged_loads(&into, &f) && into.cells.count == 1);
    errors = 0, into.count = 0;
    dgx_ge_cells_play(&into.cells, 1000);
    CHECK(into.count == 1 && into.said[0].what == 1 && into.cells.count == 0 && errors == 0);
    dgx_ge_cells_free(&g.cells), dgx_ge_cells_free(&into.cells);
}

/* any byte of a save spoiled: it is refused, or what loads plays on without harm */
static void saved_byte_spoiled(void)
{
    static uint8_t blob[1024];
    ground_t       g, into;
    int            refused = 0;

    ground_begins(&g, LIFE_KINDS);
    CHECK(dgx_ge_cells_event(&g.cells, 2, LIFE_KINDS + LIFE_GATE, GATE_OPEN, -1, 0, 0) && dgx_ge_cells_event(&g.cells, 1, LIFE_KINDS + LIFE_SPIKE, SPIKE_SENSE, -1, 0, 0));
    dgx_ge_cells_play(&g.cells, 210);
    const size_t bytes = ground_saved(&g, blob, sizeof blob);
    CHECK(bytes > 0);
    for (size_t i = 0; i < bytes; i++)
        for (int bit = 0; bit < 8; bit++) {
            blob[i] ^= (uint8_t)(1u << bit);
            if (!ground_loads(&into, &g, blob, bytes, 0)) refused++;
            else dgx_ge_cells_play(&into.cells, 400);
            dgx_ge_cells_free(&into.cells);
            blob[i] ^= (uint8_t)(1u << bit);
        }
    CHECK(refused > 200);
    /* and cut short anywhere: the length of the chunk says less than there was */
    uint8_t *const length = blob + bytes - 4 - 3 - 2 * (15 + 4 * DGX_GE_CELL_OWN - 2 + 2 + sizeof g.cells.lives[0].steps);
    const uint32_t left   = (uint32_t)(blob + bytes - length - 4);
    CHECK(length[0] == (left & 0xFF) && length[1] == left >> 8);
    for (uint32_t n = 0; n < left; n++) {
        length[0] = (uint8_t)n, length[1] = (uint8_t)(n >> 8);
        CHECK(!ground_loads(&into, &g, blob, bytes - left + n, 0));
        dgx_ge_cells_free(&into.cells);
    }
    dgx_ge_cells_free(&g.cells);
    errors = 0;
}

/* the lives of cells saved in the middle of a method and loaded */
static void cell_lives_saved(void)
{
    errors = 0;
#if DGX_GE_ANIM
    saved_anywhere(0);
    saved_at_first_step(0);
    saved_as_before();
#endif
    saved_anywhere(LIFE_KINDS);
    saved_at_first_step(LIFE_KINDS);
    CHECK(errors == 0);
    saved_spoiled();
    saved_byte_spoiled();
}

#if !DGX_GE_ANIM
/* kinds of a pack asked for over and over: how many of the answers were a kind */
typedef struct {
    dgx_ge_kinds_t kinds;
    int            given;
} asked_kinds_t;

/* one kind of them, twice */
static void ask_slider(void *arg)
{
    asked_kinds_t *a = arg;
    for (int i = 0; i < 2; i++) a->given += dgx_ge_kind(&a->kinds, TEST_BLOB_SLIDER) != NULL;
}

static void ask_kinds(void *arg)
{
    asked_kinds_t *a = arg;
    for (int i = 0; i < 3; i++) a->given += (dgx_ge_kind(&a->kinds, TEST_BLOB_SLIDER) != NULL) + (dgx_ge_kind(&a->kinds, TEST_BLOB_LATCH) != NULL);
}

/*
 * A kind of .anim in a build without its machine: its blob does not open, whichever its version, and the kinds of a pack
 * give none, keeping it as refused; the log tells the cause once, of each kind that is asked for. A life of such a kind,
 * begun or loaded from a save, there is not.
 */
static void code_refused(const char *path)
{
    static const char cause[] = "a kind of .anim: this build has no machine for it (CONFIG_DGX_GE_ANIM)";
    uint8_t           blob[sizeof hello_bot];
    size_t            size;
    uint8_t          *data = read_file(path, &size);
    dgx_ge_pack_t     pack;

    /* what is no kind at all is refused with no word, as ever */
    memcpy(blob, hello_bot, sizeof blob);
    opening_t o = {.blob = blob, .size = sizeof blob};
    blob[4] = 10;
    CHECK(log_lines_with(open_as_code, &o, "") == 0);
    blob[4] = 11;
    CHECK(log_lines_with(open_as_code, &o, cause) == 1);
    blob[4] = 12;
    CHECK(log_lines_with(open_as_code, &o, "") == 0);
    blob[4] = 13;
    CHECK(log_lines_with(open_as_code, &o, "") == 0);
    CHECK(o.opened == 0 && o.empty == 8);

    asked_kinds_t a = {0};
    CHECK(data && dgx_ge_pack_open(&pack, data, size) && dgx_ge_kinds_init(&a.kinds, &pack, 2));
    /* a version no machine ever had, or has not yet: no kind, as with the machine, and not said to be of .anim */
    uint8_t *version = (uint8_t *)dgx_ge_pack_blob(&pack, TEST_BLOB_SLIDER, &size) + 4;
    for (int i = 0; i < 2; i++) {
        *version = i ? 15 : 10;
        CHECK(log_lines_with(ask_slider, &a, "") == 0 && a.given == 0 && a.kinds.anims[0].id == 0xFFFF);
    }
    *version = 13, ((uint8_t *)dgx_ge_pack_blob(&pack, TEST_BLOB_LATCH, &size))[4] = 13; /* as kinds of .anim have it */
    CHECK(log_lines_with(ask_kinds, &a, "is of .anim, and this build has no machine for it (CONFIG_DGX_GE_ANIM)") == 2 && a.given == 0);
    CHECK(log_lines_with(ask_kinds, &a, "") == 0 && a.given == 0);

    ground_t       g = {0};
    dgx_ge_load_t  l;
    static uint8_t saved[256];
    CHECK(dgx_ge_cells_init(&g.cells, &a.kinds, GROUND_LIVES, &(dgx_ge_cells_io_t){.get = ground_get, .set = ground_set, .cells = GROUND_CELLS, .ctx = &g}));
    CHECK(!dgx_ge_cells_event(&g.cells, 1, TEST_BLOB_LATCH, 0, -1, 0, 0) && g.cells.count == 0);
    g.cells.lives[0] = (dgx_ge_life_t){.cell = 1, .kind = TEST_BLOB_LATCH, .pc = 5}, g.cells.count = 1; /* as a build with the machine leaves one */
    const size_t bytes = ground_saved(&g, saved, sizeof saved);
    dgx_ge_cells_clear(&g.cells);
    CHECK(bytes && dgx_ge_load_open(&l, saved, bytes, 0, NULL) && !dgx_ge_cells_load(&g.cells, &l, 0) && g.cells.count == 0);
    dgx_ge_cells_free(&g.cells);
    dgx_ge_kinds_free(&a.kinds);
    free(data);
}
#endif

/* the variables of a game, as many as a pack may have: score, lives, light, v3 to v254 */
enum { GAME_VARS = 255 };
static int32_t       game_values[GAME_VARS];
static dgx_ge_vars_t game_store = {.values = game_values, .count = GAME_VARS};

/* linked by a description of the int32_t variables of the store and no other, once */
static void game_linked(dgx_tcl_t *tcl)
{
    static char             names[GAME_VARS][8];
    static dgx_tcl_field_t  fields[GAME_VARS];
    static dgx_tcl_struct_t desc = {"game", fields, GAME_VARS};

    for (int i = 0; i < GAME_VARS; i++) {
        snprintf(names[i], sizeof names[i], "v%d", i);
        fields[i] = i < game_desc.count ? game_desc.fields[i] : (dgx_tcl_field_t){names[i], (uint32_t)i * 4, 4, DGX_TCL_FIELD_INT32};
    }
    errors = 0;
    CHECK(!dgx_ge_game_vars_link(tcl, NULL, &desc));
    dgx_ge_game_vars = &game_store;
    CHECK(!dgx_ge_game_vars_link(tcl, &game_store, NULL));
    CHECK(!dgx_ge_game_vars_link(tcl, &game_store, &game_desc)); /* of another count */
    fields[7].kind = DGX_TCL_FIELD_FLOAT;
    CHECK(!dgx_ge_game_vars_link(tcl, &game_store, &desc));
    fields[7].kind   = DGX_TCL_FIELD_INT32;
    fields[7].offset = 32;
    CHECK(!dgx_ge_game_vars_link(tcl, &game_store, &desc));
    fields[7].offset = 28;
    CHECK(errors == 0);
    CHECK(dgx_ge_game_vars_link(tcl, &game_store, &desc));
    CHECK(errors == 0);
    CHECK(!dgx_ge_game_vars_link(tcl, &game_store, &desc)); /* the name is taken: the interpreter says so */
    CHECK(errors == 1);
    errors = 0;
}

/* what the game was told, by whom, and what it does inside the first message of a kind */
typedef struct {
    struct {
        const dgx_ge_actor_t *who;
        int                   what, value;
    } said[2 * GAME_VARS];
    int             count;
    int             on; /* the kind of message answered once, -1 none */
    bool            hit;
    dgx_ge_actor_t *stepped, *rehearsed;
    dgx_tcl_t      *tcl;
    dgx_tcl_proc_t  called;
} game_log_t;

static void hear_game(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    game_log_t *l = ctx;
    CHECK(l->count < 2 * GAME_VARS);
    if (l->count >= 2 * GAME_VARS) return;
    l->said[l->count].who     = actor;
    l->said[l->count].what    = what;
    l->said[l->count++].value = value;
    if (l->on != (int)what) return;
    l->on = -1;
    if (l->hit) CHECK(dgx_ge_actor_event(actor, 0, at_ms, hear_game, ctx));
    if (l->stepped) dgx_ge_actor_advance(l->stepped, at_ms, hear_game, ctx);
    if (l->rehearsed) dgx_ge_actor_rehearse(l->rehearsed, at_ms + 1000);
    if (l->tcl) CHECK(dgx_tcl_proc_call(l->tcl, l->called, NULL, NULL, 0, 100, NULL) == DGX_TCL_CALLED_NUMBER);
}

static bool said_is(const game_log_t *l, int i, const dgx_ge_actor_t *who, dgx_ge_anim_say_t what, int value)
{
    return i < l->count && l->said[i].who == who && l->said[i].what == (int)what && l->said[i].value == value;
}

/*
 * The variables of the game written by scripts: the game told of each that changed before the next step the script
 * makes or as it stops, once, the params first; a rehearsal writes none and is not heard, whoever speaks around it;
 * a script of no actor writes them and tells nobody.
 */
static void game_vars(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    enum { SCORES, ORDER, MANY, WHOLE, LAST, LED, SCRIPTS };
    static const char *const names[SCRIPTS] = {"scores", "order", "many", "whole", "last", "led"};
    static const uint8_t     rules[]        = {0, SCORES, LED + 1, DGX_GE_WHEN_NOW, 0, LAST, LED + 1, DGX_GE_WHEN_NOW};
    static game_log_t        l;
    const dgx_tcl_proc_t     bonus = dgx_tcl_proc_find(tcl, unit, "bonus", 5);
    dgx_ge_anim_t            kind;
    dgx_ge_actor_t           a, b;

    kind_of(&kind, tcl, unit, procs, "GAME", names, SCRIPTS,
            (test_kind_t){.params = 1, .rules = rules, .rule_count = 2, .events = 1});
    errors = 0;
#define BEGIN(...) (memset(game_values, 0, sizeof game_values), l = (game_log_t){__VA_ARGS__})
#define START(actor, script) dgx_ge_actor_start(&actor, &kind, script, 0, 0, 0)

    BEGIN(.on = -1);
    START(a, SCORES);
    dgx_ge_actor_advance(&a, 0, hear_game, &l);
    CHECK(game_values[0] == 6 && l.count == 3);
    CHECK(said_is(&l, 0, &a, DGX_GE_ANIM_VAR, 0) && said_is(&l, 1, &a, DGX_GE_ANIM_SIGNAL, 1) && said_is(&l, 2, &a, DGX_GE_ANIM_VAR, 0));
    /* the one written after the last command, told as the method ends; then the next round */
    dgx_ge_actor_advance(&a, 100, hear_game, &l);
    CHECK(game_values[0] == 6 && l.count == 7);
    CHECK(said_is(&l, 3, &a, DGX_GE_ANIM_VAR, 0) && said_is(&l, 4, &a, DGX_GE_ANIM_VAR, 0) && said_is(&l, 5, &a, DGX_GE_ANIM_SIGNAL, 1));
    /* unheard it writes, and nothing is left to tell the one who listens later */
    dgx_ge_actor_advance(&a, 200, NULL, NULL);
    CHECK(game_values[0] == 6 && l.count == 7);

    /* the param first, then the variables by their numbers, each once; one given what it has, not at all */
    BEGIN(.on = -1);
    START(a, ORDER);
    dgx_ge_actor_advance(&a, 0, hear_game, &l);
    CHECK(l.count == 4 && said_is(&l, 0, &a, DGX_GE_ANIM_PARAM, 0) && said_is(&l, 1, &a, DGX_GE_ANIM_VAR, 0));
    CHECK(said_is(&l, 2, &a, DGX_GE_ANIM_VAR, 2) && said_is(&l, 3, &a, DGX_GE_ANIM_SOUND, 3));
    CHECK(game_values[0] == 9 && game_values[1] == 0 && game_values[2] == 2);

    /* every variable a pack may have, at once */
    BEGIN(.on = -1);
    START(a, MANY);
    dgx_ge_actor_advance(&a, 0, hear_game, &l);
    CHECK(l.count == GAME_VARS + 1 && said_is(&l, GAME_VARS, &a, DGX_GE_ANIM_SIGNAL, 2));
    for (int i = 0; i < GAME_VARS; i++) CHECK(said_is(&l, i, &a, DGX_GE_ANIM_VAR, i));
    CHECK(game_values[0] == 1 && game_values[254] == 254);

    /* the structure written whole, one variable of it changed */
    BEGIN(.on = -1);
    START(a, WHOLE);
    dgx_ge_actor_advance(&a, 0, hear_game, &l);
    CHECK(l.count == 1 && said_is(&l, 0, &a, DGX_GE_ANIM_VAR, 2) && game_values[2] == 8);

    /* answered with an event at once: the new script instead of the rest of the step, or after its end */
    BEGIN(.on = DGX_GE_ANIM_VAR, .hit = true);
    START(a, SCORES);
    dgx_ge_actor_advance(&a, 0, hear_game, &l);
    CHECK(l.count == 1 && a.script == LED && a.image == 2 && a.due_ms == 100 && game_values[0] == 5);
    BEGIN(.on = DGX_GE_ANIM_VAR, .hit = true);
    START(a, LAST);
    advance_to(&a, 0, 100, 50, hear_game, &l);
    CHECK(l.count == 1 && a.script == LED && a.image == 2 && a.due_ms == 200 && game_values[2] == 1);

    /* another steps inside what the first tells: each tells its own changes, those of the first not lost */
    BEGIN(.on = DGX_GE_ANIM_VAR, .stepped = &b);
    START(a, ORDER);
    START(b, WHOLE);
    dgx_ge_actor_advance(&a, 0, hear_game, &l);
    CHECK(l.count == 5 && said_is(&l, 1, &a, DGX_GE_ANIM_VAR, 0) && said_is(&l, 2, &b, DGX_GE_ANIM_VAR, 2));
    CHECK(said_is(&l, 3, &a, DGX_GE_ANIM_VAR, 2) && said_is(&l, 4, &a, DGX_GE_ANIM_SOUND, 3));

    /* a rehearsal, by itself and inside what another says, whose own writes go on */
    BEGIN(.on = -1);
    START(b, SCORES);
    dgx_ge_actor_rehearse(&b, 1000);
    CHECK(game_values[0] == 0 && b.due_ms == 1100 && l.count == 0);
    START(b, MANY);
    dgx_ge_actor_rehearse(&b, 0);
    for (int i = 0; i < GAME_VARS; i++) CHECK(game_values[i] == 0);
    BEGIN(.on = DGX_GE_ANIM_SIGNAL, .rehearsed = &b);
    START(a, SCORES);
    START(b, WHOLE);
    dgx_ge_actor_advance(&a, 0, hear_game, &l);
    CHECK(game_values[0] == 6 && game_values[2] == 0 && b.due_ms == 1100);
    CHECK(l.count == 3 && said_is(&l, 2, &a, DGX_GE_ANIM_VAR, 0));

    /* a script of no actor, by itself and inside what an actor says */
    BEGIN(.on = DGX_GE_ANIM_SIGNAL, .tcl = tcl, .called = bonus);
    CHECK(dgx_tcl_proc_call(tcl, bonus, NULL, NULL, 0, 100, NULL) == DGX_TCL_CALLED_NUMBER);
    CHECK(game_values[0] == 10 && l.count == 0);
    START(a, MANY);
    dgx_ge_actor_advance(&a, 0, hear_game, &l);
    CHECK(game_values[0] == 21 && l.count == GAME_VARS + 1);
    CHECK(errors == 0);
#undef START
#undef BEGIN
}

/*
 * The hits said between two frames go together, whatever is said between them, and hold over the frames after; the
 * first of a later step takes the place of them all, as masks takes them off. One more than an actor holds is an error.
 */
static void hits_of_step(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[] = {"sets"};
    dgx_ge_anim_t            kind;
    dgx_ge_actor_t           a;

    kind_of(&kind, tcl, unit, procs, "HITS", names, 1, (test_kind_t){0});
    errors = 0;
    dgx_ge_actor_start(&a, &kind, 0, 0, 0, 0);
    CHECK(does(&a, 1, 2, 0));
    for (uint32_t t = 0; t < 200; t += 100) {
        dgx_ge_actor_advance(&a, t, NULL, NULL);
        CHECK(does(&a, 1, 2, 1) && does(&a, 3, 2, 2) && does(&a, 1, 3, 0) && does(&a, 2, 1, 0));
        CHECK(does(&a, -1, 2, 0) && does(&a, 16, 2, 0) && does(&a, 1, -1, 0) && does(&a, 1, 34, 0));
    }
    dgx_ge_actor_advance(&a, 200, NULL, NULL);
    CHECK(does(&a, 5, 2, 3) && does(&a, 1, 2, 0) && does(&a, 3, 2, 0));
    dgx_ge_actor_advance(&a, 300, NULL, NULL);
    CHECK(does(&a, 7, 2, 5) && does(&a, 6, 2, 0) && does(&a, 5, 2, 0) && a.masks == 1u << 6);
    CHECK(errors == 0);
    dgx_ge_actor_advance(&a, 400, NULL, NULL);
    CHECK(errors == 1 && !strncmp(last_error, "hit: more than 4 ", 17) && a.holding && a.image == 4);
    errors = 0;
}

/* the scripts of BITER and BITTEN: where an event of the pack leads is 1 past its number */
enum { BITE_STAND, BITE_STOPPED, BITE_STRUCK, BITE_POKED, BITE_SCRIPTS };

/*
 * One of BITER at 0, 0 facing right, one of BITTEN at 5, 0 facing left, the jaws (2) of each on the body (1) of the
 * other, of the picture that has them; the bodies of these handles, and their hits sent once.
 */
static void bite_once(const dgx_ge_pack_t *pack, const dgx_ge_anim_t *biter, const dgx_ge_anim_t *bitten, int a_handle, int b_handle,
                      dgx_ge_actor_t *a, dgx_ge_actor_t *b)
{
    dgx_ge_collisions_t *c = dgx_ge_collisions_create(4, 4);
    dgx_ge_meets_t       meets;

    CHECK(c && dgx_ge_pack_meets(pack, &meets));
    dgx_ge_collisions_meets(c, &meets);
    dgx_ge_actor_start(a, biter, BITE_STAND, 0, 0, 0);
    dgx_ge_actor_start(b, bitten, BITE_STAND, 5, 0, 0);
    b->flip = true;
    dgx_ge_actor_advance(a, 0, NULL, NULL);
    dgx_ge_actor_advance(b, 0, NULL, NULL);
    dgx_ge_collisions_set_actor(c, a_handle, pack, a, 1, 1);
    dgx_ge_collisions_set_actor(c, b_handle, pack, b, 2, 2);
    dgx_ge_collisions_damage(c, 0, 1);
    dgx_ge_collisions_damage(c, 1, 1);
    CHECK(dgx_ge_collisions_hits(c, 10, NULL, NULL, NULL) == 1); /* the one bitten first stands no more, so it does not bite */
    dgx_ge_collisions_destroy(&c);
}

/*
 * The events of a hit and of its recoil are numbered in the file of the one that hits, and the pack's numbers of them
 * go to the other and to itself: between two kinds of two files, both ways.
 */
static void hit_event_of_another(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs, const char *path)
{
    static const char *const names[] = {"stand", "stopped", "struck", "poked"};
    static const int32_t     initial[] = {TEST_IMG_WOLFP, 10};
    /* the events of the pack: stop, hit, poke; each leads from stand into its own script */
    static const uint8_t rules[] = {0, BITE_STAND, BITE_STOPPED + 1, DGX_GE_WHEN_NOW, 1, BITE_STAND, BITE_STRUCK + 1, DGX_GE_WHEN_NOW,
                                    2, BITE_STAND, BITE_POKED + 1,   DGX_GE_WHEN_NOW};
    static const uint8_t biter_events[] = {2, 0, 1}, bitten_events[] = {1, 2, 0}; /* of poke stop hit, of hit poke stop */
    test_kind_t  parts = {.initial = initial, .params = 2, .rules = rules, .rule_count = 3, .events = 3, .event_of = biter_events, .event_names = 3};
    dgx_ge_anim_t        biter, bitten;
    dgx_ge_actor_t       a, b;
    dgx_ge_pack_t        pack;
    dgx_ge_hit_t         hit;
    size_t               size;
    uint8_t             *data = read_file(path, &size);

    CHECK(data && dgx_ge_pack_open(&pack, data, size));
    kind_of(&biter, tcl, unit, procs, "BITER", names, BITE_SCRIPTS, parts);
    parts.event_of = bitten_events;
    kind_of(&bitten, tcl, unit, procs, "BITTEN", names, BITE_SCRIPTS, parts);
    errors = 0;

    /* the body of the lower handle is bitten first */
    bite_once(&pack, &biter, &bitten, 1, 0, &a, &b);
    CHECK(b.script == BITE_STRUCK && b.params[1] == 7 && b.entered_ms == 10);
    CHECK(a.script == BITE_STOPPED && a.params[1] == 10);
    CHECK(!dgx_ge_actor_hit(&a, 2, 1, &hit)); /* gone with its script */
    bite_once(&pack, &biter, &bitten, 0, 1, &a, &b);
    CHECK(a.script == BITE_POKED && a.params[1] == 8);
    CHECK(b.script == BITE_STRUCK && b.params[1] == 10);
    CHECK(errors == 0);
    free(data);
}

/* a kind of shots of Tcl: read of its first script as one of DGAN is, its hits kept with it and answered for a shot of it */
static void shot_of_tcl(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[]    = {"flies"};
    static const uint8_t     event_of[] = {2, 0, 1};
    const test_kind_t parts     = {.events = 3, .event_of = event_of, .event_names = 3};
    dgx_ge_anim_t            dart, feather;
    dgx_ge_shots_t          *s = dgx_ge_shots_create(2);
    dgx_ge_hit_t             hit;

    kind_of(&dart, tcl, unit, procs, "DART", names, 1, parts);
    kind_of(&feather, tcl, unit, procs, "FEATHER", names, 1, parts);
    errors = 0;
    CHECK(s && dgx_ge_shots_kind(s, 5, &dart) && dgx_ge_shots_kind(s, 6, &feather));
    const int i = dgx_ge_shots_fire(s, 5, 0, 0, 100, 0, 0, 1, 1), j = dgx_ge_shots_fire(s, 6, 0, 0, 100, 0, 0, 1, 1);
    const dgx_ge_shot_kind_t *k = dgx_ge_shots_kind_of(s, i);
    CHECK(k && k->image == 8 && k->ay == 100 && k->masks == 1u << 2);
    CHECK(dgx_ge_shots_hit(s, i, 1, &hit) && hit.mask == 2 && hit.on == 1u << 1 && hit.damage == 3 && hit.event == 1 && hit.recoil == -1);
    CHECK(dgx_ge_shots_hit(s, i, 4, &hit) && hit.damage == 7 && hit.event == -1 && hit.recoil == 2);
    CHECK(!dgx_ge_shots_hit(s, i, 2, &hit));
    CHECK(!dgx_ge_shots_hit(s, j, 1, &hit));
    CHECK(errors == 0);
    dgx_ge_shots_destroy(&s);
}

/* the scripts of the class PATHS by their numbers */
enum { PATH_GOES, PATH_DIVIDED, PATH_MOVED, PATH_FAR, PATH_SPEAKS, PATH_WILD, PATH_SCRIPTS };

static dgx_tcl_proc_t formula_of(const dgx_ge_anim_t *kind, const dgx_tcl_unit_t *unit, const char *procs, const char *name)
{
    const int number = method_number(procs, "PATHS", name);
    CHECK(number >= 0);
    return dgx_tcl_proc_at(kind->tcl, unit, (uint32_t)number);
}

/* the actor moved on by 50 ms at a time, from 150 to 500 */
static void advance_on(void *arg)
{
    advance_to(arg, 150, 500, 50, NULL, NULL);
}

/* its path has ended where it was, 3 points on, at rest, and its script goes on */
static bool ended_there(const dgx_ge_actor_t *a)
{
    return !a->path && a->x == 3 * 256 && a->y == 0 && a->vx == 0 && a->vy == 0 && !a->holding && a->image == 3 && a->due_ms == 1200 && a->params[0] == 20 &&
           game_values[0] == 7;
}

/*
 * A formula that gives no number, whichever of the two and for whatever reason: the path ends, the actor stays where it
 * was, at rest, and its script goes on. The reason is told once, by the interpreter or by the log; when the interpreter tells
 * of an error that a field read or a write refused has made, the log adds what it was, once too. A game that asks where the
 * actor is changes nothing.
 */
static void path_breaks(const dgx_ge_anim_t *kind, const dgx_tcl_unit_t *unit, const char *procs)
{
    /* the formula and what is told of it, by the interpreter or in the log of the engine */
    static const char *const broken[][2] = {
        {"divides", "divide by zero"}, {"moves", ": dx: not in a method the engine calls"}, {"shows", ": frame: not in a method the engine calls"},
        {"leads", ": goto: not in a method the engine calls"}, {"begins", ": path: not in a method the engine calls"},
        {"steers", ": steer wander: not in a method the engine calls"}, {"says", ": signal: not in a method the engine calls"},
        {"starts", ": timer start: not in a method the engine calls"}, {"plays", ": music play: not in a method the engine calls"},
        {"sets", "can't set \"n\""}, {"scores", "can't set \"::game(score)\""}, {"sets", "writes a param"}, {"scores", "writes a variable of the game"},
        {"asks", ": game: not in the formula of a path"}, {"casts", ": rnd: not in the formula of a path"},
        {"holds", ": key held: not in the formula of a path"}, {"freshens", ": key fresh: not in the formula of a path"},
        {"presses", ": key pressed: not in the formula of a path"}, {"leans", ": key axis: not in the formula of a path"},
        {"hears", ": music playing: not in the formula of a path"}, {"counts", ": timer ms: not in the formula of a path"},
        {"owns", ": pocket count: not in the formula of a path"},
        {"of_x", "reads x:"}, {"of_y", "reads y:"}, {"of_vx", "reads vx:"}, {"of_vy", "reads vy:"}, {"of_now", "reads now:"},
        {"of_image", "reads image:"}, {"of_amount", "reads amount:"}, {"of_rotation", "reads rotation:"}, {"hides_x", "reads x:"}, {"adds_x", "reads x:"},
        {"sends", ": send: only in the rules of keys"}, {"uses", ": key use: only in the rules of keys"},
        {"converses", ": say: only in a dialog"}, {"offers", ": answer: only in a dialog"}, {"trusts", ": role param: only in a dialog"},
        {"seeks", ": sense find: not in a method the engine calls"}, {"finds", ": its: not in the formula of a path"},
        {"turns", "ran out of its 1024 steps"}, {"texts", "no finite number"}, {"nothing", "no finite number"}, {"endless", "no finite number"},
        {"hidden", "refused"},
    };
    dgx_ge_actor_t a;
    int32_t        x, y, vx, vy;

    for (int i = 0; i < (int)(sizeof broken / sizeof broken[0]); i++)
        for (int axis = 0; axis < 2; axis++) {
            errors = 0;
            dgx_ge_actor_start(&a, kind, PATH_GOES, 0, 0, 0);
            advance_to(&a, 0, 100, 50, NULL, NULL);
            CHECK(a.path && a.x == 3 * 256);
            a.path_by[axis]   = formula_of(kind, unit, procs, broken[i][0]);
            const int  told   = log_lines_with(advance_on, &a, broken[i][1]);
            const bool logged = (strstr(broken[i][1], "reads ") && strcmp(broken[i][0], "adds_x")) || strstr(broken[i][1], "finite");
            const bool right  = told == 1 && errors == (logged ? 0 : 1) && ended_there(&a);
            if (!right) fprintf(stderr, "%s of axis %d: told %d times, %d errors, path %d, at %d %d\n", broken[i][0], axis, told, errors, a.path, (int)a.x, (int)a.y);
            CHECK(right);
        }

    /* as the scripts name them */
    for (int i = PATH_DIVIDED; i <= PATH_MOVED; i++) {
        errors = 0;
        dgx_ge_actor_start(&a, kind, i, 0, 0, 0);
        advance_to(&a, 0, 500, 50, NULL, NULL);
        CHECK(errors == 1 && !strncmp(last_error, i == PATH_DIVIDED ? "divide by zero" : "dx: not in", 10) && ended_there(&a));
    }

    /* one that breaks on the way: where it came to last; asked for, it is there, and the path ends as the actor is moved */
    errors = 0;
    dgx_ge_actor_start(&a, kind, PATH_GOES, 0, 0, 0);
    advance_to(&a, 0, 100, 50, NULL, NULL);
    a.path_by[0] = formula_of(kind, unit, procs, "late");
    advance_to(&a, 150, 250, 50, NULL, NULL);
    CHECK(errors == 0 && a.path && a.x == 18 * 256 && a.y == 3 * 256 && a.vx != 0);
    dgx_ge_actor_state_at(&a, 300, &x, &y, &vx, &vy);
    CHECK(errors == 1 && a.path && a.vx != 0 && x == a.x && y == a.y && vx == 0 && vy == 0);
    advance_to(&a, 300, 500, 50, NULL, NULL);
    CHECK(errors == 2 && !a.path && a.x == 18 * 256 && a.y == 3 * 256 && a.vx == 0 && a.vy == 0);

    /* what a formula tries and catches is not done, and the path goes on */
    uint32_t dice = 1;
    dgx_ge_dice   = &dice;
    errors        = 0;
    dgx_ge_actor_start(&a, kind, PATH_GOES, 0, 0, 0);
    advance_to(&a, 0, 100, 50, NULL, NULL);
    a.path_by[0] = formula_of(kind, unit, procs, "keeps");
    advance_on(&a);
    CHECK(errors == 0 && a.path && a.x == (3 + 40) * 256 && a.y == 8 * 256 && a.params[0] == 20 && game_values[0] == 7 && dice == 1);
    dgx_ge_dice = NULL;
}

/* numbers past any place are kept within what the moves bear, however often a path begins again from there */
static void path_far(const dgx_ge_anim_t *kind)
{
    dgx_ge_actor_t a;

    errors = 0;
    dgx_ge_actor_start(&a, kind, PATH_FAR, 0, 0, 0);
    for (uint32_t t = 0; t <= 1050; t += 50) {
        dgx_ge_actor_advance(&a, t, NULL, NULL);
        CHECK(a.path && a.x >= 0 && a.x <= 1 << 30 && a.y <= 0 && a.y >= -(1 << 30) && a.vx >= 0 && a.vx <= 1 << 30);
    }
    CHECK(a.x == 1 << 30 && a.y == -(1 << 30) && errors == 0);
}

/* steered by numbers past any speed, spread and angle: the velocity within the same limits, the angle within its own */
static void steer_far(const dgx_ge_anim_t *kind)
{
    dgx_ge_actor_t a;
    uint32_t       dice = 1;

    dgx_ge_dice = &dice;
    errors      = 0;
    dgx_ge_actor_start(&a, kind, PATH_WILD, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, NULL, NULL);
    CHECK(abs(a.vx) <= 1 << 30 && abs(a.vy) <= 1 << 30 && (a.vx || a.vy) && a.params[0] >= -180 && a.params[0] < 180 && dice != 1);
    a.vx = a.vy = 5 * 256; /* the place of so fast a move is of no use */
    dgx_ge_actor_advance(&a, 100, NULL, NULL);
    CHECK(a.vx == 0 && a.vy == 0 && a.image == 2 && !a.holding && errors == 0);
    dgx_ge_dice = NULL;
}

/* where the one on a path is, asked for from inside its own step, and another on a path moved on there */
typedef struct {
    dgx_ge_actor_t *other;
    int32_t         x, y;
    int             asked;
} asking_t;

static void ask_state(const dgx_ge_actor_t *a, asking_t *s)
{
    int32_t vx, vy;
    dgx_ge_actor_state_at(a, 50, &s->x, &s->y, &vx, &vy);
    s->asked++;
}

static uint8_t sides_asked(const dgx_ge_actor_t *actor, int32_t x, int32_t y, int mask, int reach, void *ctx)
{
    (void)x, (void)y, (void)mask, (void)reach;
    ask_state(actor, ctx);
    return 0;
}

static void hear_on_path(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    asking_t *s = ctx;
    (void)value;
    if (what != DGX_GE_ANIM_SIGNAL) return;
    ask_state(actor, s);
    CHECK(s->x == 5 * 256 && s->y == 256);
    dgx_ge_actor_advance(s->other, at_ms, NULL, NULL);
}

/*
 * Formulas worked out inside a step, of the actor that makes it and of another: the step goes on as a step, its moves made
 * and its params written, and the formula reads the params as they are.
 */
static void path_in_step(const dgx_ge_anim_t *kind)
{
    asking_t               s       = {0};
    const dgx_ge_terrain_t terrain = {.sides = sides_asked, .ctx = &s};
    dgx_ge_actor_t         a, b;

    errors = 0;
    dgx_ge_actor_start(&b, kind, PATH_SPEAKS, 0, 0, 0);
    dgx_ge_actor_advance(&b, 0, NULL, NULL);
    dgx_ge_actor_start(&a, kind, PATH_SPEAKS, 0, 0, 0);
    a.terrain = &terrain;
    s.other   = &b;
    advance_to(&a, 0, 100, 100, hear_on_path, &s);
    CHECK(errors == 0 && s.asked >= 2 && a.image == 2 && !a.holding && a.path);
    CHECK(a.params[0] == 22 && a.x == (10 + 5) * 256 && a.y == (2 + 2) * 256);
    /* the last asked is of the last look, by the params as the step has left them; the place moved on */
    CHECK(s.x == (5 + 5) * 256 && s.y == (int32_t)lroundf(22 * 0.05f * 256) + 2 * 256);
    CHECK(b.image == 2 && !b.holding && b.params[0] == 22 && b.x == 15 * 256);
}

/* one kept in the world on its path: made again of its record it is where the one that went on is */
static void path_replayed(const dgx_ge_anim_t *kind)
{
    dgx_ge_object_t record = {.scene = 3};
    dgx_ge_actor_t  went, again;

    errors = 0;
    dgx_ge_actor_start(&went, kind, PATH_GOES, 20, 30, 0);
    went.flip = went.entered_flip = true;
    advance_to(&went, 0, 250, 50, NULL, NULL);
    dgx_ge_object_of(&record, &went);
    dgx_ge_object_actor(&record, kind, &again);
    advance_to(&again, 250, 800, 50, NULL, NULL);
    advance_to(&went, 300, 800, 50, NULL, NULL);
    CHECK(went.path && again.path && same_to_see(&went, &again) && went.x == (20 - 3 - 70) * 256 && errors == 0);
}

/* the actors of the class PATHS */
static void paths(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[PATH_SCRIPTS] = {"goes", "divided", "moved", "far", "speaks", "wild"};
    static const int32_t     initial[]           = {20};
    dgx_ge_anim_t            kind;

    kind_of(&kind, tcl, unit, procs, "PATHS", names, PATH_SCRIPTS, (test_kind_t){.initial = initial, .params = 1, .events = 1});
    game_values[0] = 7;
    path_breaks(&kind, unit, procs);
    path_far(&kind);
    steer_far(&kind);
    path_in_step(&kind);
    path_replayed(&kind);
    errors = 0;
}

/* the scripts of the class SENSES by their numbers; from SENSE_BY on, one for each condition that breaks */
enum { SENSE_FINDS, SENSE_FINDS_ANY, SENSE_FINDS_CELL, SENSE_NUMBERS, SENSE_NUMBERS_OF, SENSE_CHOOSES, SENSE_FACES, SENSE_NOBODY, SENSE_TELLS, SENSE_SLIPS, SENSE_GOES_ON,
       SENSE_AFTER, SENSE_LURKS, SENSE_ASKS, SENSE_FLIES, SENSE_TAKES_SENDS, SENSE_TAKES_USES, SENSE_BY, SENSE_SCRIPTS = SENSE_BY + 16 };
/* the params of the class */
enum { SENSE_HP, SENSE_D, SENSE_DX, SENSE_DY, SENSE_N, SENSE_PARAMS };

/*
 * Those a sense may find, looked at in their order, each though one was found before it, so the last that fits is found, as
 * a registry of bodies that comes to a nearer one later; what the senses asked for; and one whose place is asked for then.
 */
typedef struct {
    dgx_ge_sensed_t       them[2];
    int                   count;
    dgx_ge_sense_t        asked[8];
    int                   senses;
    const dgx_ge_actor_t *flying;
    int32_t               flown;
} eyes_t;

static bool eyes_sense(const dgx_ge_actor_t *actor, const dgx_ge_sense_t *query, dgx_ge_sensed_t *found, void *ctx)
{
    eyes_t *e   = ctx;
    bool    any = false;
    int32_t y, vx, vy;

    CHECK(e->senses < 8);
    if (e->senses < 8) e->asked[e->senses++] = *query;
    if (e->flying) dgx_ge_actor_state_at(e->flying, 50, &e->flown, &y, &vx, &vy);
    for (int i = 0; i < e->count; i++) {
        const dgx_ge_actor_t *a = e->them[i].actor;
        if (query->cells != !a || (a && query->kind != 0xFFFF && a->anim->id != query->kind)) continue;
        if (dgx_ge_actor_sees(actor, query->where, &e->them[i], query->cells)) *found = e->them[i], any = true;
    }
    return any;
}

/* two actors of a kind, of 5 lives at 30, 40 from the one looking and of 4 at 6, 8 */
static void two_seen(eyes_t *e, dgx_ge_actor_t them[2], const dgx_ge_anim_t *kind)
{
    static const int at[2][2] = {{30, 40}, {6, 8}};
    *e                        = (eyes_t){.count = 2};
    for (int i = 0; i < 2; i++) {
        dgx_ge_actor_start(&them[i], kind, 0, 0, 0, 0);
        them[i].params[SENSE_HP] = 5 - i;
        e->them[i]               = (dgx_ge_sensed_t){.dx = at[i][0], .dy = at[i][1], .actor = &them[i]};
    }
}

/* the actor's lives, distance, offset and n are these */
static bool sensed_are(const dgx_ge_actor_t *a, int32_t hp, int32_t d, int32_t dx, int32_t dy, int32_t n)
{
    const int32_t *p = a->params;
    const bool     are = p[SENSE_HP] == hp && p[SENSE_D] == d && p[SENSE_DX] == dx && p[SENSE_DY] == dy && p[SENSE_N] == n;
    if (!are) fprintf(stderr, "script %d: hp %d d %d dx %d dy %d n %d\n", a->script, (int)p[SENSE_HP], (int)p[SENSE_D], (int)p[SENSE_DX], (int)p[SENSE_DY], (int)p[SENSE_N]);
    return are;
}

/* an actor of the class at 0, 0 in a script, its params 20, 21 .. 24, that sees by these eyes; its steps of the moment 0 made */
static void look_by(dgx_ge_actor_t *a, const dgx_ge_anim_t *kind, int script, const dgx_ge_terrain_t *terrain)
{
    dgx_ge_actor_start(a, kind, script, 0, 0, 0);
    a->terrain = terrain;
    dgx_ge_actor_advance(a, 0, NULL, NULL);
}

typedef struct {
    dgx_ge_actor_t         *a;
    const dgx_ge_anim_t    *kind;
    int                     script;
    const dgx_ge_terrain_t *terrain;
} looking_t;

static void look_now(void *arg)
{
    const looking_t *l = arg;
    look_by(l->a, l->kind, l->script, l->terrain);
}

/* what is asked of the game, and what the taking is given of the one found and reads of it */
static void sensed_numbers(const dgx_ge_anim_t *kind, eyes_t *e, const dgx_ge_terrain_t *terrain)
{
    dgx_ge_anim_t  other = *kind, unnamed = *kind;
    dgx_ge_actor_t a, them[2];

    errors   = 0;
    other.id = 7;
    two_seen(e, them, kind);
    them[0].anim             = &other;
    them[0].params[SENSE_HP] = 100000001; /* more than a float holds */
    look_by(&a, kind, SENSE_FINDS, terrain);
    CHECK(sensed_are(&a, 100000001, 50, 30, 40, 24) && a.image == 1 && !a.holding);
    CHECK(e->senses == 1 && e->asked[0].kind == 7 && !e->asked[0].cells && e->asked[0].radius == 11 && e->asked[0].seen && !e->asked[0].where);

    /* the radius within its limits; of any kind the last there is */
    two_seen(e, them, kind);
    look_by(&a, kind, SENSE_FINDS_ANY, terrain);
    CHECK(sensed_are(&a, 4, 10, 6, 8, 24) && e->senses == 2 && e->asked[0].kind == 0xFFFF && e->asked[0].radius == 0 && e->asked[1].radius == 65535 && !e->asked[1].seen);

    /* whole numbers of an actor, whose kind may have no names; its speed as the one looking faces */
    them[1].script = 3, them[1].flip = true, them[1].image = -1, them[1].turn = 3, them[1].vx = 640, them[1].vy = -384;
    unnamed.param_names = NULL;
    them[1].anim        = &unnamed;
    look_by(&a, kind, SENSE_NUMBERS, terrain);
    CHECK(sensed_are(&a, 20, 3, 1, -1, 270));
    look_by(&a, kind, SENSE_FACES, terrain);
    CHECK(sensed_are(&a, 20, -150, -250, 8, -6));

    /*
     * a param named as what every actor has: of one looked for by its kind the param is read; of one of any kind what every
     * actor has, for its kind is not known
     */
    static const char names[] = "script\0vx";
    dgx_ge_anim_t     named   = *kind;
    named.param_names = names, named.params = 2, named.id = 7;
    them[1].anim      = &named;
    them[1].params[0] = 44, them[1].params[1] = 6;
    look_by(&a, kind, SENSE_NUMBERS, terrain);
    CHECK(sensed_are(&a, 20, 3, 1, -1, 270));
    look_by(&a, kind, SENSE_NUMBERS_OF, terrain);
    CHECK(sensed_are(&a, 20, 44, 1, -1, 270));
    e->senses = 0;
    look_by(&a, kind, SENSE_CHOOSES, terrain);
    CHECK(sensed_are(&a, -1, 3, 1, -1, 270)); /* in the script 3 by any, not by its kind, where its param is 44 */

    /* a cell */
    *e = (eyes_t){.them = {{.dx = 3, .dy = -4, .tile = 5, .mod = 200, .cell = 100000001}}, .count = 1};
    look_by(&a, kind, SENSE_FINDS_CELL, terrain);
    CHECK(sensed_are(&a, 20, 5, 5, 200, 100000001) && e->asked[0].cells);
    CHECK(errors == 0 && !dgx_ge_expr_its);
}

/* the taking is called with nobody found, -1 0 0, and copies nothing; its is an error in it */
static void nobody(const dgx_ge_anim_t *kind, eyes_t *e, const dgx_ge_terrain_t *terrain)
{
    const dgx_ge_terrain_t blind = {0}, *const lands[] = {terrain, &blind, NULL};
    dgx_ge_actor_t         a, them[2];

    two_seen(e, them, kind);
    for (int i = 0; i < 3; i++) {
        errors = 0;
        look_by(&a, kind, SENSE_NOBODY, lands[i]);
        CHECK(sensed_are(&a, 20, -1, 0, 0, -1) && a.holding && a.image == -1);
        CHECK(errors == 2 && !strncmp(last_error, "sense find: ", 12));
        looking_t again = {&a, kind, SENSE_NOBODY, lands[i]};
        CHECK(log_lines_with(look_now, &again, ": its: hp of nobody") == 1);
    }
}

/*
 * A condition that does what it may not, or breaks: nothing of it is done, it is told once and not asked of the next one,
 * the taking is not called, though one was found before, and the script ends with an error.
 */
static void condition_only_counts(const dgx_ge_anim_t *kind, eyes_t *e, const dgx_ge_terrain_t *terrain)
{
    /* what is told, and by Tcl or by the log of the engine alone; in the order of the scripts */
    static const struct {
        const char *text;
        bool        logged;
    } broken[] = {{": send: only in the rules of keys", false}, {": key use: only in the rules of keys", false},
                  {": dx: not in a method the engine calls", false}, {": frame: not in a method the engine calls", false},
                  {": sense find: not in a method the engine calls", false}, {"writes a param", false}, {"writes a variable of the game", false},
                  {"divide by zero", false}, {"no finite number", true}, {"no finite number", true}, {"ran out of its 1024 steps", false},
                  {": its: the one found has no wings", false}, {": its: the one found has no tile", false}, {"refused", false},
                  {"wrong # args", false}, {"divide by zero", false}};
    dgx_ge_actor_t a, them[2];

    _Static_assert(sizeof broken / sizeof broken[0] == SENSE_SCRIPTS - SENSE_BY, "a text for every condition");
    for (int i = 0; i < SENSE_SCRIPTS - SENSE_BY; i++) {
        two_seen(e, them, kind);
        if (i == SENSE_SCRIPTS - SENSE_BY - 1) them[0].params[SENSE_HP] = 6, them[1].params[SENSE_HP] = 5; /* the first fits, the second breaks it */
        errors          = 0;
        looking_t  l    = {&a, kind, SENSE_BY + i, terrain};
        const int  told = log_lines_with(look_now, &l, broken[i].text);
        const bool same = sensed_are(&a, 20, 21, 22, 23, 24) && a.x == 0 && a.image == -1 && a.holding && game_values[0] == 7;
        const bool right = same && told == 1 && errors == (broken[i].logged ? 1 : 2) && !strncmp(last_error, "sense where: ", 13) && !dgx_ge_expr_its;
        if (!right) fprintf(stderr, "condition %d: told %d times, %d errors, last: %s\n", i, told, errors, last_error);
        CHECK(right);
    }

    /* what it tries and catches is not done; a sense that failed and was caught leaves nothing to the next */
    two_seen(e, them, kind);
    errors = 0;
    look_by(&a, kind, SENSE_GOES_ON, terrain);
    CHECK(sensed_are(&a, 4, 10, 6, 8, 24) && a.x == 0 && a.image == 2 && !a.holding && game_values[0] == 8 && errors == 2);
    game_values[0] = 7;
}

/* what the taking writes is told before the next step, or as the script stops at its error; in a rehearsal nothing is told, nor a variable written */
static void taking_writes(const dgx_ge_anim_t *kind, eyes_t *e, const dgx_ge_terrain_t *terrain)
{
    static game_log_t l;
    dgx_ge_actor_t    a, them[2];

    two_seen(e, them, kind);
    errors = 0;
    l      = (game_log_t){.on = -1};
    dgx_ge_actor_start(&a, kind, SENSE_TELLS, 0, 0, 0);
    a.terrain = terrain;
    dgx_ge_actor_advance(&a, 0, hear_game, &l);
    CHECK(errors == 0 && sensed_are(&a, 8, 10, 22, 23, 24) && game_values[0] == 8);
    CHECK(l.count == 4 && said_is(&l, 0, &a, DGX_GE_ANIM_PARAM, SENSE_HP) && said_is(&l, 1, &a, DGX_GE_ANIM_PARAM, SENSE_D));
    CHECK(said_is(&l, 2, &a, DGX_GE_ANIM_VAR, 0) && said_is(&l, 3, &a, DGX_GE_ANIM_SIGNAL, 3));

    /* a step in it: what was written before stays, the script ends */
    l = (game_log_t){.on = -1};
    dgx_ge_actor_start(&a, kind, SENSE_SLIPS, 0, 0, 0);
    a.terrain = terrain;
    advance_to(&a, 0, 300, 50, hear_game, &l);
    CHECK(errors == 2 && !strncmp(last_error, "sense find: ", 12) && a.holding && a.image == 1 && a.x == 0);
    CHECK(sensed_are(&a, 20, 6, 22, 23, 24) && game_values[0] == 9);
    CHECK(l.count == 2 && said_is(&l, 0, &a, DGX_GE_ANIM_PARAM, SENSE_D) && said_is(&l, 1, &a, DGX_GE_ANIM_VAR, 0));

    /* nor may it do what the rules of keys do */
    for (int i = SENSE_TAKES_SENDS; i <= SENSE_TAKES_USES; i++) {
        looking_t late = {&a, kind, i, terrain};
        errors         = 0;
        CHECK(log_lines_with(look_now, &late, i == SENSE_TAKES_SENDS ? ": send: only in the rules of keys" : ": key use: only in the rules of keys") == 1);
        CHECK(errors == 2 && a.holding && a.image == -1 && sensed_are(&a, 20, 6, 22, 23, 24));
    }

    errors = 0;
    dgx_ge_actor_start(&a, kind, SENSE_TELLS, 0, 0, 0);
    a.terrain = terrain;
    dgx_ge_actor_rehearse(&a, 0);
    CHECK(errors == 0 && sensed_are(&a, 8, 10, 22, 23, 24) && game_values[0] == 9 && a.image == 1);
    game_values[0] = 7;
}

/* the game that is asked a question moves another actor on */
static float answer_by_steps(int what, const dgx_ge_actor_t *who, void *ctx)
{
    dgx_ge_actor_t *other = ctx;
    (void)what, (void)who;
    dgx_ge_actor_advance(other, other->due_ms, NULL, NULL);
    return 0;
}

/*
 * Another actor makes its steps inside a condition: they are steps, with a sense of their own, where what is found for the
 * first is not to be read; back in the condition its is of the one it was. A path is worked out inside that sense, at the
 * third level.
 */
static void sense_in_sense(const dgx_ge_anim_t *kind, eyes_t *e, const dgx_ge_terrain_t *terrain)
{
    static eyes_t          theirs;
    const dgx_ge_terrain_t beyond = {.sense = eyes_sense, .ctx = &theirs};
    dgx_ge_actor_t         a, b, flying, them[2], others[2];

    errors = 0;
    two_seen(e, them, kind);
    two_seen(&theirs, others, kind);
    others[1].params[SENSE_HP] = 77;
    look_by(&flying, kind, SENSE_FLIES, NULL);
    theirs.flying = &flying;
    dgx_ge_actor_start(&b, kind, SENSE_LURKS, 0, 0, 0);
    b.terrain           = &beyond;
    dgx_ge_expr_ask     = answer_by_steps;
    dgx_ge_expr_ask_ctx = &b;
    look_by(&a, kind, SENSE_ASKS, terrain);
    dgx_ge_expr_ask     = NULL;
    dgx_ge_expr_ask_ctx = NULL;
    CHECK(errors == 0 && a.image == 1 && !a.holding && sensed_are(&a, 4, 10, 6, 8, 24)); /* the one of 4 lives fits alone */
    CHECK(b.image == 1 && !b.holding && sensed_are(&b, 77, 10, 6, 8, 24) && b.x == 2 * 5 * 256 && theirs.senses == 2);
    CHECK(theirs.flown == 5 * 256 && flying.path && !dgx_ge_expr_its);

    /* over, there is nobody to read of */
    look_by(&a, kind, SENSE_AFTER, terrain);
    CHECK(errors == 1 && !strncmp(last_error, "its: hp ", 8) && a.holding && a.params[SENSE_D] == 10);
}

/* the actors of the class SENSES */
static void senses(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[SENSE_SCRIPTS] = {"finds", "finds_any", "finds_cell", "numbers", "numbers_of", "chooses", "faces", "nobody", "tells", "slips", "goes_on",
                                                     "after", "lurks", "asks", "flies", "takes_sends", "takes_uses", "by_sends", "by_uses", "by_moves", "by_shows", "by_seeks", "by_writes", "by_scores",
                                                     "by_divides", "by_texts", "by_nothing", "by_turns", "by_wings", "by_tile", "by_hidden", "by_words", "by_first"};
    static const char *const param_names[SENSE_PARAMS] = {"hp", "d", "dx", "dy", "n"};
    static const int32_t     initial[SENSE_PARAMS]     = {20, 21, 22, 23, 24};
    static eyes_t            eyes;
    const dgx_ge_terrain_t   terrain = {.sense = eyes_sense, .ctx = &eyes};
    dgx_ge_anim_t            kind;

    kind_of(&kind, tcl, unit, procs, "SENSES", names, SENSE_SCRIPTS,
            (test_kind_t){.initial = initial, .params = SENSE_PARAMS, .param_names = param_names, .events = 1});
    game_values[0] = 7;
    sensed_numbers(&kind, &eyes, &terrain);
    nobody(&kind, &eyes, &terrain);
    condition_only_counts(&kind, &eyes, &terrain);
    taking_writes(&kind, &eyes, &terrain);
    sense_in_sense(&kind, &eyes, &terrain);
    errors = 0;
}

/* the scripts of the class KEYS by their numbers, and its params */
enum { KEYS_WAITS, KEYS_STEPS, KEYS_TURNED, KEYS_SCRIPTS };
enum { KEYS_N, KEYS_M, KEYS_PARAMS };

/* the one played, by which rules and buttons; what it said and when, and what the game does when it hears the signal 4 */
typedef struct {
    dgx_ge_actor_t *a;
    dgx_ge_input_t *in;
    uint8_t        *rules; /* of the script waits: where the blob of its kind has the number of their method + 1 */
    bool            took;
    int             count, said[64];
    uint32_t        at[64];
    dgx_ge_actor_t *other;    /* another whose rules it looks at then, by the buttons of the other */
    dgx_ge_input_t *other_in;
} played_t;

static void hear_played(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    played_t *p = ctx;
    if (what != DGX_GE_ANIM_SIGNAL) return;
    CHECK(p->count < 64);
    if (p->count < 64) p->said[p->count] = value + (actor == p->a ? 0 : 100), p->at[p->count++] = at_ms;
    if (value != 4 || actor != p->a || !p->other) return;
    CHECK(dgx_ge_actor_control(p->other, p->other_in, at_ms, hear_played, ctx));
}

/* the signals heard are these, all at one moment (100 more than their number: of the other) */
static bool played_said(const played_t *p, uint32_t at_ms, int n, const int *said)
{
    bool same = p->count == n;
    for (int i = 0; same && i < n; i++) same = p->said[i] == said[i] && p->at[i] == at_ms;
    return same;
}
#define SAID(p, at_ms, ...) played_said(p, at_ms, (int)(sizeof((int[]){__VA_ARGS__}) / sizeof(int)), (int[]){__VA_ARGS__})

/* a tick at 50 of the rules of this name, the actor waiting since 0 with the button a just pressed and right held */
static void play_now(void *arg)
{
    played_t *p = arg;
    p->count    = 0;
    dgx_ge_actor_start(p->a, p->a->anim, KEYS_WAITS, 0, 0, 0);
    dgx_ge_actor_advance(p->a, 0, hear_played, p);
    *p->in = (dgx_ge_input_t){0};
    dgx_ge_input_update(p->in, DGX_GE_KEY_RIGHT);
    dgx_ge_input_update(p->in, DGX_GE_KEY_RIGHT | DGX_GE_KEY_A);
    p->took = dgx_ge_actor_control(p->a, p->in, 50, hear_played, p);
}

/* the method of this name made the rules of the script waits */
static void rules_by(played_t *p, const char *procs, const char *name)
{
    const int number = method_number(procs, "KEYS", name);
    CHECK(number >= 0);
    p->rules[0] = (uint8_t)(number + 1), p->rules[1] = (uint8_t)((number + 1) >> 8);
}

static void play_by(played_t *p, const char *procs, const char *name)
{
    rules_by(p, procs, name);
    play_now(p);
}

/* it has not moved, nor has the rules' error stopped it: in the script it was in, on its picture */
static bool still_waits(const dgx_ge_actor_t *a)
{
    return a->script == KEYS_WAITS && a->image == 1 && a->x == 0 && a->vx == 0 && !a->flip && !a->masks && !a->path && !a->holding && a->due_ms == 100 &&
           a->params[KEYS_N] == 0 && !a->now[0] && !a->pending;
}

/*
 * What the rules of keys do: the event sent makes the steps of the new script at the moment of the tick, all a step may do,
 * inside the method, which goes on after them as a method of rules and reads the actor as it is then.
 */
static void keys_done(played_t *p, const char *procs)
{
    dgx_ge_actor_t *const a = p->a;

    errors = 0, game_values[0] = 7;
    play_by(p, procs, "keys_sends");
    CHECK(p->took && errors == 0 && a->script == KEYS_STEPS && a->image == 2 && a->x == 5 * 256 && a->due_ms == 150 && a->entered_ms == 50);
    CHECK(a->params[KEYS_N] == 1 && a->params[KEYS_M] == -1 && game_values[0] == 8 && SAID(p, 50, 4, 7));
    /* and its script goes on from there */
    dgx_ge_actor_advance(a, 150, hear_played, p);
    CHECK(a->holding && errors == 0);
    /* a second event means what it means in the script the first led to; forward by the way it faces then */
    play_by(p, procs, "keys_both");
    CHECK(p->took && a->script == KEYS_TURNED && a->flip && a->image == 3 && a->params[KEYS_N] == 1 && p->in->used == 0 && SAID(p, 50, 4, 8));
    /* from methods it calls */
    play_by(p, procs, "keys_through");
    CHECK(p->took && a->script == KEYS_STEPS && SAID(p, 50, 4, 9));
    /* an event of no rule is not taken; a button is used all the same, one not held is not */
    play_by(p, procs, "keys_unmeant");
    CHECK(!p->took && still_waits(a) && p->in->used == DGX_GE_KEY_A);
    play_by(p, procs, "keys_uses");
    CHECK(!p->took && still_waits(a) && p->in->used == (DGX_GE_KEY_RIGHT | DGX_GE_KEY_A));
    play_by(p, procs, "keys_back");
    CHECK(!p->took && p->in->used == 0);
    /* whatever it answers is nothing to the engine */
    play_by(p, procs, "keys_nothing");
    CHECK(!p->took && still_waits(a));
    play_by(p, procs, "keys_answers");
    CHECK(!p->took && still_waits(a));
    /* what it tries and catches is not done */
    play_by(p, procs, "keys_tries");
    CHECK(p->took && a->script == KEYS_STEPS && a->x == 5 * 256 && a->params[KEYS_N] == 1 && p->in->used == 0);
    CHECK(errors == 0);
}

/*
 * What they may not do is an error that ends them for this tick, and the actor goes on as it was; what was sent and said
 * before stays, and it counts as taken.
 */
static void keys_refused(played_t *p, const char *procs)
{
    /* the rules and what is told of them, by the interpreter or in the log of the engine */
    static const char *const wrong[][2] = {
        {"keys_leads", ": goto: not in"}, {"keys_shows", ": frame: not in"}, {"keys_moves", ": dx: not in"}, {"keys_flips", ": flip: not in"},
        {"keys_goes", ": velocity: not in"}, {"keys_steers", ": steer wander: not in"}, {"keys_branches", ": branch: not in"},
        {"keys_holds", ": hold: not in"}, {"keys_exits", ": go: not in"}, {"keys_sounds", ": sound: not in"}, {"keys_tells", ": tell holder: not in"},
        {"keys_starts", ": timer start: not in"}, {"keys_plays", ": music play: not in"}, {"keys_draws", ": pocket draw: not in"},
        {"keys_masks", ": masks: not in"}, {"keys_vanishes", ": vanish: not in"}, {"keys_paths", ": path: not in"}, {"keys_finds", ": sense find: not in"},
        {"keys_reads", ": its: n is read only in"}, {"keys_writes", "script 0 of kind 65535 writes a param"},
        {"keys_scores", "writes a variable of the game"}, {"keys_no_event", ": send: no event 3"}, {"keys_none", ": send: no event -1"},
        {"keys_taps", ": key use: 29"}, {"keys_past", ": key use: 33"}, {"keys_between", ": key use: 17"}, {"keys_below", ": key use: -1"}, {"keys_empty", ": key use: no button"},
        {"keys_far", ": signal: 256"}, {"keys_divides", "divide by zero"}, {"keys_endless", "ran out of its"}, {"Keys_hidden", "refused"},
    };
    dgx_ge_actor_t *const a = p->a;

    game_values[0] = 7;
    for (int i = 0; i < (int)(sizeof wrong / sizeof wrong[0]); i++) {
        rules_by(p, procs, wrong[i][0]);
        errors           = 0;
        const int  told  = log_lines_with(play_now, p, wrong[i][1]);
        const bool right = told == 1 && errors == 1 && !p->took && still_waits(a) && p->count == 0 && p->in->used == 0 && game_values[0] == 7 && !dgx_ge_expr_input;
        if (!right) fprintf(stderr, "%s: told %d times, %d errors: %s\n", wrong[i][0], told, errors, last_error);
        CHECK(right);
    }
    errors = 0;
    play_by(p, procs, "keys_slips");
    CHECK(p->took && errors == 1 && !strncmp(last_error, "dx: not in", 10) && a->script == KEYS_STEPS && a->x == 5 * 256 && a->due_ms == 150);
    CHECK(SAID(p, 50, 4, 1));
}

/* no rules for the script, for the kind, no input: nothing is done */
static void keys_bounds(played_t *p, const char *procs)
{
    dgx_ge_actor_t *const a      = p->a;
    dgx_ge_anim_t         silent = *a->anim;

    errors = 0;
    play_by(p, procs, "keys_sends");
    p->count = 0;
    CHECK(!dgx_ge_actor_control(a, p->in, 60, hear_played, p) && a->script == KEYS_STEPS && p->count == 0);
    dgx_ge_actor_start(a, a->anim, KEYS_WAITS, 0, 0, 0);
    dgx_ge_actor_advance(a, 0, hear_played, p);
    CHECK(!dgx_ge_actor_control(a, NULL, 50, hear_played, p) && still_waits(a));
    silent.key_methods = NULL;
    const dgx_ge_anim_t *const kind = a->anim;
    dgx_ge_actor_start(a, &silent, KEYS_WAITS, 0, 0, 0);
    dgx_ge_actor_advance(a, 0, hear_played, p);
    CHECK(!dgx_ge_actor_control(a, p->in, 50, hear_played, p) && still_waits(a) && p->count == 0);
    dgx_ge_actor_start(a, kind, KEYS_WAITS, 0, 0, 0);
    /* nobody to hear the signals */
    play_by(p, procs, "keys_signals");
    CHECK(SAID(p, 50, 1, 2) && !dgx_ge_actor_control(a, p->in, 60, NULL, NULL) && still_waits(a));
    CHECK(errors == 0);
}

/*
 * The game looks at the rules of another in what the first says in a step its own rules have led to: the buttons, the moment
 * and the one that hears are of each, and those of the first again when it goes on. Four levels one inside another.
 */
static void keys_in_keys(played_t *p, const char *procs)
{
    const dgx_ge_input_t player = {0};
    dgx_ge_actor_t       other;
    dgx_ge_input_t       in = {0};

    dgx_ge_actor_start(&other, p->a->anim, KEYS_WAITS, 0, 0, 0);
    dgx_ge_actor_advance(&other, 0, NULL, NULL);
    other.flip = true, other.params[KEYS_M] = 1; /* no method called in its step, which would be a level too many */
    dgx_ge_input_update(&in, DGX_GE_KEY_LEFT);
    p->other = &other, p->other_in = &in;
    dgx_ge_expr_input = &player;
    errors            = 0;
    play_by(p, procs, "keys_both");
    CHECK(errors == 0 && p->took && p->a->script == KEYS_TURNED && p->a->flip && other.script == KEYS_TURNED && !other.flip);
    CHECK(SAID(p, 50, 4, 104, 108, 8));
    CHECK(p->in->used == 0 && in.used == 0 && dgx_ge_expr_input == &player);
    dgx_ge_expr_input = NULL;
    p->other          = NULL;
}

/* the actors of the class KEYS, played by their rules of keys */
static void keys_rules(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[KEYS_SCRIPTS] = {"waits", "steps", "turned"};
    /* the events of the pack, by the numbers of the file poke, stop, hit; hit leads out of both, stop means nothing */
    static const uint8_t  event_of[] = {EV_POKE, EV_STOP, EV_HIT};
    static const uint8_t  rules[]    = {EV_HIT, KEYS_WAITS, KEYS_TURNED + 1, DGX_GE_WHEN_NOW, EV_HIT, KEYS_STEPS, KEYS_TURNED + 1, DGX_GE_WHEN_NOW,
                                        EV_POKE, KEYS_WAITS, KEYS_STEPS + 1, DGX_GE_WHEN_NOW};
    static const int32_t  initial[KEYS_PARAMS] = {0, 0};
    static const uint16_t keys[KEYS_SCRIPTS] = {0}; /* rules_by gives the first its rules, in the blob */
    dgx_ge_anim_t         kind;
    dgx_ge_actor_t        a;
    dgx_ge_input_t        in;
    played_t              p = {.a = &a, .in = &in};

    kind_of(&kind, tcl, unit, procs, "KEYS", names, KEYS_SCRIPTS,
            (test_kind_t){.initial = initial, .params = KEYS_PARAMS, .rules = rules, .rule_count = 3, .events = EV_COUNT, .event_of = event_of,
                          .event_names = 3, .keys = keys});
    p.rules = kinds_room + (kind.key_methods - kinds_room) + 2 * KEYS_WAITS;
    dgx_ge_actor_start(&a, &kind, KEYS_WAITS, 0, 0, 0);
    keys_done(&p, procs);
    keys_refused(&p, procs);
    keys_bounds(&p, procs);
    keys_in_keys(&p, procs);
    errors = 0;
}

/* the numbers the commands of the buttons take (class BUTTONS), of those from first on: every button there is and no other */
static bool buttons_taken(const played_t *p, int first, bool pointer, bool arrows)
{
    bool     only  = true;
    uint64_t taken = 0, wanted = 0x1FFFFu | 3ull << 30 | (uint64_t)pointer << 29 | (uint64_t)arrows << 32;
    for (int i = 0; i < p->count; i++) {
        const int b = p->said[i] - first;
        if (b < -2 || b >= 48) continue;
        only &= b >= 0;
        if (b >= 0) taken |= 1ull << b;
    }
    return only && taken == wanted;
}

/* a number between the buttons of a pad and the pointer, or past them all, is no button to any of the commands */
static void buttons_only(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    static const char *const names[] = {"asks"};
    const uint16_t           keys[]  = {(uint16_t)(method_number(procs, "BUTTONS", "keys_asks") + 1)};
    dgx_ge_anim_t            kind;
    dgx_ge_actor_t           a;
    dgx_ge_input_t           in = {0};
    played_t                 p  = {.a = &a, .in = &in};

    kind_of(&kind, tcl, unit, procs, "BUTTONS", names, 1, (test_kind_t){.keys = keys});
    errors = 0;
    dgx_ge_actor_start(&a, &kind, 0, 0, 0, 0);
    dgx_ge_actor_advance(&a, 0, hear_played, &p);
    CHECK(p.count == 60 && buttons_taken(&p, 0, true, false) && buttons_taken(&p, 50, true, false) && buttons_taken(&p, 100, true, false));
    p.count = 0;
    dgx_ge_actor_control(&a, &in, 0, hear_played, &p);
    CHECK(p.count == 20 && buttons_taken(&p, 150, false, true));
    CHECK(errors == 0);
}

/* a text run as a script of its own, which no actor runs; false when it does not compile */
static bool run_text(dgx_tcl_t *tcl, dgx_tcl_unit_t *unit, const char *text)
{
    if (dgx_tcl_compile(tcl, text, strlen(text), "text.tcl", unit) != DGX_TCL_OK || dgx_tcl_start(tcl, unit, 0) != DGX_TCL_OK) return false;
    dgx_tcl_step(tcl, 0, 100000);
    return true;
}

/*
 * The commands in a script that no actor runs: one that steps an actor, or asks of it, is an error that names the
 * command, and the next script runs; a question that needs no actor is answered. A goto, a path and a sense are written
 * only in a method of a kind of actors, so C calls one, for no actor.
 */
static void no_actor(dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs)
{
    /* the text and the command its error names; NULL: it is answered */
    static const char *const lines[][2] = {
        {"frame 1 100", "frame"}, {"frame 1 100 -at {1 2}", "frame"}, {"dx 1", "dx"}, {"dy 1", "dy"}, {"flip", "flip"},
        {"rotate 90", "rotate"}, {"velocity 1 2", "velocity"}, {"accel 1 2", "accel"}, {"signal 1", "signal"}, {"sound 1", "sound"},
        {"tint 1 2 3", "tint"}, {"world keep", "world keep"}, {"tell holder 0", "tell holder"}, {"cell tell 1 0", "cell tell"},
        {"cell press 1", "cell press"}, {"cell clear 1", "cell clear"}, {"appear 1 0 2 3 -with {n 1}", "appear"}, {"vanish", "vanish"},
        {"branch", "branch"}, {"hold", "hold"}, {"go 1", "go"},
        {"masks 1", "masks"}, {"hit 1 2 -damage 3 -event 0", "hit"}, {"contact on 1", "contact on"}, {"contact off", "contact off"},
        {"contact watch 1 below -on 1", "contact watch"}, {"contact unwatch 1", "contact unwatch"},
        {"carry 1 2", "carry"}, {"release 1 2 3", "release"}, {"shoot 1 2 3 4", "shoot"}, {"pocket draw 1 2", "pocket draw"},
        {"pocket stow 1", "pocket stow"}, {"frame 196613 100 -n 1", "frame"},
        {"music play 1", "music play"}, {"music stop", "music stop"}, {"music volume 50", "music volume"},
        {"timer start 1", "timer start"}, {"timer stop 1", "timer stop"}, {"timer hold 1", "timer hold"}, {"timer go 1", "timer go"},
        {"steer seek 1 2 3 4", "steer seek"}, {"steer flee 1 2 3 4", "steer flee"}, {"steer arrive 1 2 3 4 5", "steer arrive"},
        {"steer pursue 1 2 3 4 5 6", "steer pursue"}, {"steer evade 1 2 3 4 5 6", "steer evade"}, {"steer wander 1 2 3 4", "steer wander"},
        {"send 0", "send"}, {"key use 4", "key use"},
        {"timer ms 1", "timer ms"}, {"pocket count 1", "pocket count"}, {"its hp", "its"},
        {"key held 30", "key held"}, {"key fresh 31", "key fresh"}, {"key pressed 30", "key pressed"},
        {"set ::game(lives) [rnd 5]", NULL}, {"set ::game(lives) [game 1]", NULL}, {"set ::game(lives) [music playing]", NULL},
        {"set ::game(lives) [key held 0]", NULL}, {"set ::game(lives) [key pressed 29]", NULL}, {"set ::game(lives) [expr {int([key axis lx])}]", NULL},
    };
    enum { LINES = sizeof lines / sizeof lines[0] };
    static dgx_tcl_unit_t units[LINES], after[LINES];

    memset(game_values, 0, sizeof game_values);
    for (int i = 0; i < LINES; i++) {
        char      wanted[64];
        const int value = lines[i][1] ? 77 : strstr(lines[i][0], "music") ? -1 : 0;

        errors             = 0;
        last_error[0]      = 0;
        game_values[1]     = 77;
        const bool started = run_text(tcl, &units[i], lines[i][0]);
        snprintf(wanted, sizeof wanted, "%s: no actor runs this script", lines[i][1] ? lines[i][1] : "");
        const bool right = started && game_values[1] == value && (lines[i][1] ? errors == 1 && !strcmp(last_error, wanted) : errors == 0);
        if (!right) fprintf(stderr, "%s: %d errors: %s\n", lines[i][0], errors, last_error);
        CHECK(right);
        CHECK(run_text(tcl, &after[i], "incr ::game(score)") && game_values[0] == i + 1);
    }
    static const char *const methods[][2] = {{"away", "goto"}, {"led", "path"}, {"finds", "sense find"}, {"finds_where", "sense where"}};
    for (int i = 0; i < (int)(sizeof methods / sizeof methods[0]); i++) {
        const dgx_tcl_proc_t method = dgx_tcl_proc_at(tcl, unit, (uint32_t)method_number(procs, "AWAY", methods[i][0]));
        char                 wanted[64];
        errors = 0;
        snprintf(wanted, sizeof wanted, "%s: no actor runs this script", methods[i][1]);
        CHECK(dgx_tcl_method_call(tcl, dgx_tcl_class_find(tcl, unit, "AWAY", 4), method, NULL, NULL, 0, 100, NULL) == DGX_TCL_CALLED_FAILED);
        CHECK(errors == 1 && !strcmp(last_error, wanted));
    }
    errors = 0;
}

/* a class with more variables than an actor holds is refused when the module is loaded, so its code never runs */
static void too_many_variables(dgx_tcl_t *tcl, const char *path)
{
    static dgx_tcl_unit_t unit;
    size_t                size;
    uint8_t              *module = read_file(path, &size);

    CHECK(module != NULL);
    if (!module) return;
    errors = 0;
    CHECK(dgx_tcl_load(tcl, module, size, &unit) != DGX_TCL_OK);
    CHECK(errors >= 1);
    CHECK(dgx_tcl_class_find(tcl, &unit, "BIG", 3).id == 0);
    errors = 0;
    free(module);
}

/* the interpreter takes the three sets, loads the module and finds the class HOP */
static void link_and_load(const char *path, const char *procs, const char *big, const char *pack)
{
    static dgx_tcl_t        tcl;
    static dgx_tcl_unit_t   unit;
    static dgx_tcl_memory_t memory = DGX_TCL_MEMORY_HEAP(96 * 1024);
    const dgx_tcl_config_t  config = {.memory = &memory, .error = on_error};
    size_t                  size;
    uint8_t                *module = read_file(path, &size);

    CHECK(module != NULL);
    if (!module) return;
    CHECK(dgx_tcl_init(&tcl, &config) == DGX_TCL_OK);
    CHECK(dgx_tcl_add_commands(&tcl, &dgx_ge_tcl_commands, NULL) == DGX_TCL_OK);
    CHECK(dgx_tcl_add_commands(&tcl, &dgx_ge_tcl_music_commands, NULL) == DGX_TCL_OK);
    CHECK(dgx_tcl_add_commands(&tcl, &dgx_ge_tcl_timer_commands, NULL) == DGX_TCL_OK);
    game_linked(&tcl);
    CHECK(dgx_tcl_load(&tcl, module, size, &unit) == DGX_TCL_OK);
    CHECK(dgx_tcl_class_find(&tcl, &unit, "HOP", 3).id != 0);
    CHECK(dgx_tcl_class_find(&tcl, &unit, "NONE", 4).id == 0);
    {
        static const uint8_t        rules[] = {0, 0, 2, 0};
        static const char *const    names[] = {"stand", "leap"};
        dgx_ge_anim_t               kind;

        kind_of(&kind, &tcl, &unit, procs, "HOP", names, 2,
                (test_kind_t){.rules = rules, .rule_count = 1, .events = 1});
        CHECK(kind.scripts == 2);
        CHECK(kind.is_tcl);
        CHECK(kind.version == DGX_GE_ANIM_TCL_VERSION && kind.sparse && kind.code == NULL);
        CHECK(kind.group_bytes == 1);
        CHECK(kind.cls.id != 0);
        CHECK(dgx_ge_anim_method(&kind, 0).id != 0);
        CHECK(dgx_ge_anim_method(&kind, 1).id != 0);
        CHECK(dgx_ge_anim_method(&kind, 0).id != dgx_ge_anim_method(&kind, 1).id);
        CHECK(kind.rules == 1 && !memcmp(kind.matrix, rules, sizeof rules));
    }
    CHECK(errors == 0);
    steps(&tcl, &unit, procs);
    transitions(&tcl, &unit, procs);
    clamps(&tcl, &unit, procs);
    series(&tcl, &unit, procs);
    taken_by_rules(&tcl, &unit, procs);
    param_said(&tcl, &unit, procs);
    fields_read(&tcl, &unit, procs);
    rotate_to(&tcl, &unit, procs);
    kind_too_wide(&tcl, &unit, procs);
    kind_bad_rules(&tcl, &unit, procs);
    kind_from_parts(&tcl, &unit, procs);
    event_numbers(&tcl, &unit, procs);
    kind_blob_refused(&tcl, &unit, procs);
    button_numbers();
    past_event(&tcl, &unit, procs);
    steps_apart(&tcl, &unit, procs);
    jump_from_helper(&tcl, &unit, procs);
    jump_from_helper_last(&tcl, &unit, procs);
    pause_refused(&tcl, &unit, procs);
    advanced_in_say(&tcl, &unit, procs);
    kept_over_frames(&tcl, &unit, procs);
    example_plays(&tcl, &unit, procs);
    rehearse_silent(&tcl, &unit, procs);
    world_replay(&tcl, &unit, procs);
    lives_kinds(&tcl, &unit, procs);
    cell_lives();
    cell_lives_saved();
    hits_of_step(&tcl, &unit, procs);
    hit_event_of_another(&tcl, &unit, procs, pack);
    shot_of_tcl(&tcl, &unit, procs);
    game_vars(&tcl, &unit, procs);
    paths(&tcl, &unit, procs);
    senses(&tcl, &unit, procs);
    keys_rules(&tcl, &unit, procs);
    buttons_only(&tcl, &unit, procs);
    no_actor(&tcl, &unit, procs);
    too_many_variables(&tcl, big);
    dgx_tcl_deinit(&tcl);
    free(module);
}

int main(int argc, char **argv)
{
    if (argc < 6) {
        fprintf(stderr, "usage: %s tcl_hop.dgxt tcl_hop.procs tcl_big.dgxt test.pack hello.pack\n", argv[0]);
        return EXIT_FAILURE;
    }
    link_and_load(argv[1], argv[2], argv[3], argv[4]);
#if DGX_GE_ANIM
    hello_trace_equal(argv[5]);
#else
    code_refused(argv[4]);
#endif
    CHECK_DONE();
    return 0;
}
