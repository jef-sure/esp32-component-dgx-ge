/*
 * Dialogs in Tcl (dgx_ge_dialog.h): those written by hand and those translated from .dlg, each pressed by dice while the
 * time goes, as traces/talks.txt has it (trace.h); what a dialog in Tcl does besides lines; what ends one, with its cause told once;
 * pages of settings, whose method is run again as a setting changes. The pack is of make_talks_pack.py.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_tcl.h"
#include "trace.h"
#include "dgx_ge_dialog.h"
#include "dgx_ge_game.h"
#include "dgx_ge_pack.h"
#include "dgx_ge_pockets.h"
#include "dgx_ge_scripts.h"
#include "talks_made.h"
#include "talks_pack.h"

static uint8_t         *file;
static dgx_ge_pack_t    pack;
static dgx_ge_strings_t strings;
static dgx_ge_vars_t    vars; /* the store the scripts are linked to */
static dgx_ge_kinds_t   kinds;
static dgx_ge_scripts_t scripts;
static dgx_tcl_t        tcl;
static dgx_tcl_memory_t memory = DGX_TCL_MEMORY_HEAP(0);

/* what is told the game: the last messages as text */
typedef struct {
    char told[512];
} heard_t;

static dgx_ge_actor_t guard, kid;

static void hear(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    heard_t     *h  = ctx;
    const size_t at = strlen(h->told);
    if (at < sizeof h->told - 32)
        snprintf(h->told + at, sizeof h->told - at, "%d %d %s %u;", (int)what, value, a == &guard ? "guard" : a == &kid ? "kid" : "talk", (unsigned)at_ms);
}

static const dgx_ge_anim_t *kind_of_pack(int blob)
{
    const dgx_ge_anim_t *kind = dgx_ge_kind(&kinds, blob);
    CHECK(kind != NULL);
    if (!kind) exit(EXIT_FAILURE);
    return kind;
}

/* a talk with all it changes: the ones who play it, their pockets, the variables of the game, a field */
typedef struct {
    dgx_ge_dialog_t  dialog;
    dgx_ge_talk_t    talk;
    dgx_ge_actor_t   guard, kid;
    dgx_ge_pockets_t *pockets[2];
    int32_t          values[TALKS_GAME_VAR_COUNT];
    char             name[TALKS_FIELD_NAME_SIZE];
    dgx_ge_field_t   field;
    heard_t          heard;
} world_t;

/* the world of a talk put in the place of the one there is, and taken back after what is done to it */
static void enter_world(const world_t *w)
{
    guard = w->guard, kid = w->kid;
    memcpy(vars.values, w->values, sizeof w->values);
}

static void leave_world(world_t *w)
{
    w->guard = guard, w->kid = kid;
    memcpy(w->values, vars.values, sizeof w->values);
}

static bool opened(dgx_ge_dialog_t *dialog, int blob)
{
    size_t         size;
    const uint8_t *data = dgx_ge_pack_blob(&pack, blob, &size);
    const bool     good = dgx_ge_dialog_open(dialog, data, size);
    dialog->scripts     = &scripts;
    return good;
}

static void begin_talk(world_t *w, uint32_t now, uint32_t world)
{
    dgx_ge_actor_t *const roles[] = {&guard, &kid};
    const dgx_ge_cast_t   cast    = {.roles = roles, .game = &kid, .kinds = &kinds, .fields = &w->field, .field_count = 1};
    dgx_ge_talk_start(&w->talk, &w->dialog, &cast, 9, now, world, hear, &w->heard);
}

static void begin_world(world_t *w, int blob, int wine)
{
    memset(w, 0, sizeof *w);
    CHECK(opened(&w->dialog, blob));
    dgx_ge_actor_start(&guard, kind_of_pack(TALKS_BLOB_GUARD), 0, 0, 0, 0);
    dgx_ge_actor_start(&kid, kind_of_pack(TALKS_BLOB_KID), 0, 0, 0, 0);
    dgx_ge_actor_advance(&guard, 0, NULL, NULL);
    dgx_ge_actor_advance(&kid, 0, NULL, NULL);
    for (int i = 0; i < 2; i++) CHECK((w->pockets[i] = dgx_ge_pockets_create(&kinds, 4, 0)) != NULL);
    guard.pockets = w->pockets[0], kid.pockets = w->pockets[1];
    if (wine) dgx_ge_pockets_put(kid.pockets, &(dgx_ge_pocket_t){.kind = TALKS_BLOB_WINE}, wine);
    memset(vars.values, 0, sizeof w->values);
    w->field = (dgx_ge_field_t){w->name, sizeof w->name};
}

static void end_world(world_t *w)
{
    dgx_ge_pockets_destroy(&w->pockets[0]);
    dgx_ge_pockets_destroy(&w->pockets[1]);
}

/* the line a talk shows, or its answers, as text */
static const char *line_of(const dgx_ge_talk_t *t, char *out, size_t size)
{
    int32_t n[DGX_GE_TALK_NUMBERS] = {t->number};
    memcpy(n + 1, t->more, sizeof t->more);
    return dgx_ge_strings_numbers(&strings, t->string, t->forms, n, t->count, out, size);
}

/* all one can see of a talk and of what it does, as text */
static void picture_of(const world_t *w, char *out, size_t size)
{
    const dgx_ge_talk_t *t = &w->talk;
    char                 line[128];
    size_t               at = 0;
#define PUT(...) at += (size_t)snprintf(out + at, at < size ? size - at : 0, __VA_ARGS__)
    PUT("state %d pauses %d changes %d choices %d editing %d; ", t->state, dgx_ge_talk_pauses(t), t->changes, t->choices, t->editing);
    if (t->state == DGX_GE_TALK_SAYING)
        PUT("%d says '%s' forms %d count %d important %d style %d wait %d", t->role, line_of(t, line, sizeof line), t->forms, t->count, t->important, t->style, t->wait_ms);
    if (t->state == DGX_GE_TALK_CHOOSING) {
        PUT("%d chooses %d of %d style %d wait %d:", t->role, t->pick, t->shown, t->style, t->wait_ms);
        uint16_t string;
        for (int i = 0; dgx_ge_talk_answer(t, i, &string); i++) {
            int image = -1, value = 0, least = 0, most = 0, step = 0;
            PUT(" '%s'", dgx_ge_string(&strings, string));
            if (dgx_ge_talk_control(t, i, &image)) PUT(" picture %d", image);
            if (dgx_ge_talk_control_range(t, i, &value, &least, &most, &step)) PUT(" %d of %d..%d by %d", value, least, most, step);
            if (dgx_ge_talk_field(t, i)) PUT(" field %s", dgx_ge_talk_field(t, i)->text);
        }
        int image;
        PUT("%s", dgx_ge_talk_answer(t, t->shown, &string) || dgx_ge_talk_control(t, t->shown, &image) || dgx_ge_talk_field(t, -1) ? " and more" : "");
    }
    PUT("; guard %d hp %d kid %d hp %d wine %d %d; ", guard.script, guard.params[0], kid.script, kid.params[0], dgx_ge_pockets_count(guard.pockets, TALKS_BLOB_WINE),
        dgx_ge_pockets_count(kid.pockets, TALKS_BLOB_WINE));
    for (int i = 0; i < TALKS_GAME_VAR_COUNT; i++) PUT("%d ", (int)vars.values[i]);
    PUT("; %s", w->heard.told);
#undef PUT
    CHECK(at < size);
}

static uint32_t dice;

static int throw_dice(int n)
{
    dice = dice * 1103515245u + 12345u;
    return (int)((dice >> 16) % (unsigned)n);
}

/* the same done to a talk: an event of the interface, time, the end of an editing */
static void done_to(world_t *w, int what, uint32_t now, uint32_t world, bool flag)
{
    enter_world(w);
    w->heard.told[0] = 0;
    if (w->talk.state == DGX_GE_TALK_OVER) begin_talk(w, now, world);
    else if (w->talk.editing && what < 4) dgx_ge_talk_field_done(&w->talk, flag, now, world);
    else if (what < 9) dgx_ge_talk_event(&w->talk, (dgx_ge_ui_t)(what < 6 ? what : DGX_GE_UI_ACTIVATE), now, world);
    else dgx_ge_talk_play(&w->talk, now, world, flag);
}

/* a dialog, whatever is done to it */
static void played(const char *name, int blob, int wine, int board)
{
    static world_t w;
    static char    seen[2048];
    uint32_t       now = 1000, world = 500;
    int            states[3] = {0}, edits = 0;

    errors = 0;
    trace_begin(name);
    begin_world(&w, blob, wine);
    TRACE(w.dialog.roles, w.dialog.flags & DGX_GE_DIALOG_PAUSE);
    for (int r = -1; r <= w.dialog.roles; r++) {
        TRACE(dgx_ge_dialog_role_face(&w.dialog, r));
        trace_text(dgx_ge_string(&strings, dgx_ge_dialog_role_name(&w.dialog, r)));
    }
    vars.values[TALKS_GAME_VAR_BOARD] = board;
    leave_world(&w);
    w.talk.state = DGX_GE_TALK_OVER; /* the first thing done begins it */
    dice         = 7;
    for (int n = 0; n < 4000; n++) {
        const int  what = throw_dice(14);
        const bool flag = throw_dice(3) != 0;
        now += (uint32_t)throw_dice(700);
        if (throw_dice(4)) world += (uint32_t)throw_dice(300); /* the world stands at times */
        done_to(&w, what, now, world, flag);
        picture_of(&w, seen, sizeof seen);
        leave_world(&w);
        trace_text(seen);
        if (n % 200 == 199) trace_mark((uint32_t)n);
        states[w.talk.state]++;
        edits += w.talk.editing;
    }
    CHECK(trace_end());
    CHECK(states[DGX_GE_TALK_SAYING] > 100 && states[DGX_GE_TALK_CHOOSING] > 100 && states[DGX_GE_TALK_OVER] > 10 && errors == 0);
    CHECK((edits > 10) == (strstr(name, "settings") || strstr(name, "loud")));
    end_world(&w);
}

static world_t one; /* the talk of the tests below */

static void begin_one(int blob)
{
    begin_world(&one, blob, 0);
    begin_talk(&one, 1000, 500);
}

static void begins(void *blob)
{
    begin_one((int)(intptr_t)blob);
}

static bool says(const char *line)
{
    char room[128];
    return one.talk.state == DGX_GE_TALK_SAYING && !strcmp(line_of(&one.talk, room, sizeof room), line);
}

static void press(void *event)
{
    dgx_ge_talk_event(&one.talk, (dgx_ge_ui_t)(intptr_t)event, 1100, 600);
}

/* over, for one cause the interpreter tells once; nothing more happens to it */
static bool broke(const char *why)
{
    const int told = errors;
    errors         = 0;
    if (one.talk.state != DGX_GE_TALK_OVER || told != 1 || !strstr(last_error, why)) {
        fprintf(stderr, "state %d, %d errors, the last: %s\n", one.talk.state, told, last_error);
        return false;
    }
    dgx_ge_talk_event(&one.talk, DGX_GE_UI_ACTIVATE, 5000, 5000);
    dgx_ge_talk_play(&one.talk, 90000, 90000, true);
    uint16_t string;
    return one.talk.state == DGX_GE_TALK_OVER && errors == 0 && !dgx_ge_talk_answer(&one.talk, 0, &string) && !dgx_ge_talk_pauses(&one.talk);
}

/* a dialog as engines older than 0.9 have it is not opened, and the log says what to do */
static size_t found_size;

static void open_older(void *copy)
{
    dgx_ge_dialog_t dialog;
    CHECK(!dgx_ge_dialog_open(&dialog, copy, found_size));
}

static void older(void)
{
    dgx_ge_dialog_t dialog;
    uint8_t *const  data = (uint8_t *)dgx_ge_pack_blob(&pack, TALKS_BLOB_FOUND, &found_size);

    CHECK(data && dgx_ge_dialog_open(&dialog, data, found_size));
    if (!data) return;
    data[4] = DGX_GE_DIALOG_VERSION - 1;
    CHECK(log_lines_with(open_older, data, "made by an engine older than 0.9: pack it again") == 1);
    data[4] = DGX_GE_DIALOG_VERSION;
}

/* what ends a dialog at its first steps */
static void refused(void)
{
    static const struct {
        int         blob;
        const char *why;
    } wrong[] = {
        {TALKS_BLOB_MANY, "answer: more than 16"},
        {TALKS_BLOB_AROUND, "ran out of its 4096 steps"},
        {TALKS_BLOB_DEEP, "cannot pause"},
        {TALKS_BLOB_EMPTY, "say: no text"},
        {TALKS_BLOB_MOVES, "frame: not in a dialog"},
        {TALKS_BLOB_SENDS, "send: not in a dialog"},
        {TALKS_BLOB_ASKS_TALK, "talk: not in a dialog"},
        {TALKS_BLOB_ASKS_PLACE, "scene here: not in a dialog"},
        {TALKS_BLOB_ENTERS, "scene enter: not in a dialog"},
        {TALKS_BLOB_COUNTS, "pocket count: not in a dialog"},
        {TALKS_BLOB_TELLS_GAME, "role tell: the game"},
        {TALKS_BLOB_GIVES_NONE, "role give: 0"},
        {TALKS_BLOB_ASKS_NONE, "role param: the one who plays it has no nothing"},
        {TALKS_BLOB_STRANGER, "say: the one who says it has not a number"},
        {TALKS_BLOB_TOO_LONG, "say: -ms 70000"},
        {TALKS_BLOB_PAGE_TELLS, "choose: role tell before it"},
        {TALKS_BLOB_PAGE_WRITES, "choose: a variable of the game before it"},
        {TALKS_BLOB_PAGE_COUNTS, "choose: a param before it"},
        {TALKS_BLOB_PAGE_BEFORE, "choose: an answer or a silence before the goto"},
        {TALKS_BLOB_PAGE_HUSHED, "choose: an answer or a silence before the goto"},
    };
    for (size_t i = 0; i < sizeof wrong / sizeof wrong[0]; i++) {
        errors = 0;
        begin_one(wrong[i].blob);
        CHECK(broke(wrong[i].why));
        end_world(&one);
    }
    /* an error after the first line: the line is said */
    begin_one(TALKS_BLOB_BREAKS);
    CHECK(says("One.") && errors == 0);
    press((void *)DGX_GE_UI_ACTIVATE);
    CHECK(broke("oops"));
    end_world(&one);
    begin_one(TALKS_BLOB_PAGE_SAYS);
    CHECK(says("x") && errors == 0);
    press((void *)DGX_GE_UI_ACTIVATE);
    CHECK(broke("choose: say before it"));
    end_world(&one);
    /* 16 answers are as many as there may be */
    begin_one(TALKS_BLOB_MOST);
    CHECK(one.talk.state == DGX_GE_TALK_CHOOSING && one.talk.shown == DGX_GE_TALK_ANSWERS && errors == 0);
    press((void *)DGX_GE_UI_ACTIVATE);
    CHECK(says("Far."));
    end_world(&one);
    /* the scripts not given, or closed: the log says so, once a talk */
    begin_world(&one, TALKS_BLOB_FOUND, 0);
    one.dialog.scripts = NULL;
    begin_talk(&one, 0, 0);
    CHECK(one.talk.state == DGX_GE_TALK_OVER);
    end_world(&one);
}

static void begin_without(void *arg)
{
    (void)arg;
    one.dialog.scripts = NULL;
    begin_talk(&one, 0, 0);
}

/* a pause refused inside a method that is called: caught, the dialog goes on as if nothing were said, an answer given stays */
static void caught(void)
{
    uint16_t string;
    errors = 0;
    begin_one(TALKS_BLOB_CAUGHT);
    CHECK(says("After.") && errors == 0);
    press((void *)DGX_GE_UI_ACTIVATE);
    CHECK(one.talk.state == DGX_GE_TALK_CHOOSING && one.talk.shown == 1 && dgx_ge_talk_answer(&one.talk, 0, &string) && !strcmp(dgx_ge_string(&strings, string), "Yes."));
    end_world(&one);
}

/* pages of settings */
static void pages(void)
{
    /* one that does something only once a setting has changed: shown, and then an error */
    static const struct {
        int         blob;
        const char *why;
    } later[] = {{TALKS_BLOB_PAGE_LATER, "say: not while"}, {TALKS_BLOB_PAGE_GOES, "goto: not while"}};
    for (int i = 0; i < 2; i++) {
        errors = 0;
        begin_one(later[i].blob);
        CHECK(one.talk.state == DGX_GE_TALK_CHOOSING && one.talk.shown == 1 && errors == 0);
        press((void *)DGX_GE_UI_ACTIVATE);
        CHECK(vars.values[TALKS_GAME_VAR_SOUND] == 1 && one.talk.changes == 1 && broke(later[i].why));
        end_world(&one);
    }
    /* reached by a line and a goto: its own method is run again, the line not said again */
    errors = 0;
    begin_one(TALKS_BLOB_PAGE_AFTER);
    CHECK(says("First."));
    press((void *)DGX_GE_UI_ACTIVATE);
    CHECK(one.talk.state == DGX_GE_TALK_CHOOSING && one.talk.shown == 2 && one.talk.choices == 1);
    const uint32_t since = one.talk.since_ms;
    dgx_ge_talk_event(&one.talk, DGX_GE_UI_ACTIVATE, 1900, 900);
    CHECK(one.talk.state == DGX_GE_TALK_CHOOSING && one.talk.pick == 0 && one.talk.choices == 1 && one.talk.changes == 1 && one.talk.since_ms == since);
    press((void *)DGX_GE_UI_NEXT);
    press((void *)DGX_GE_UI_ACTIVATE);
    CHECK(says("First.") && errors == 0);
    end_world(&one);
    /* answers of two methods, no setting among them */
    begin_one(TALKS_BLOB_GATHERED);
    CHECK(one.talk.state == DGX_GE_TALK_CHOOSING && one.talk.shown == 2 && errors == 0);
    end_world(&one);
    /* no answer left: the method goes on past its choice, and may say what it likes */
    begin_one(TALKS_BLOB_PAGE_ENDS);
    CHECK(one.talk.state == DGX_GE_TALK_CHOOSING && one.talk.shown == 1);
    press((void *)DGX_GE_UI_ACTIVATE);
    CHECK(says("Loud.") && errors == 0);
    press((void *)DGX_GE_UI_ACTIVATE);
    CHECK(one.talk.state == DGX_GE_TALK_OVER && errors == 0);
    end_world(&one);
}

/* what a dialog does besides lines */
static void does(void)
{
    char told[128];
    errors = 0;
    begin_one(TALKS_BLOB_DOES);
    /* its own variables tell nobody; a variable of the game is told before what comes after it, all at the world's moment */
    snprintf(told, sizeof told, "%d %d talk 500;%d 3 talk 500;%d 2 talk 500;", DGX_GE_ANIM_VAR, TALKS_GAME_VAR_CLEAR, DGX_GE_ANIM_SIGNAL, DGX_GE_ANIM_SOUND);
    CHECK(says("4 tries") && !strcmp(one.heard.told, told) && vars.values[TALKS_GAME_VAR_CLEAR] == 1);
    press((void *)DGX_GE_UI_ACTIVATE);
    CHECK(says("21 gold") && vars.values[TALKS_GAME_VAR_CLEAR] == 21);
    end_world(&one);
    /* what the game says with an actor of its own */
    begin_one(TALKS_BLOB_OWN_KIND);
    CHECK(says("21 gold") && one.talk.role == DGX_GE_ROLE_GAME);
    end_world(&one);
    /* roles nobody plays */
    begin_world(&one, TALKS_BLOB_NOBODY, 0);
    dgx_ge_talk_start(&one.talk, &one.dialog, NULL, 0, 0, 0, NULL, NULL);
    CHECK(says("0 left"));
    press((void *)DGX_GE_UI_ACTIVATE);
    CHECK(says("None.") && errors == 0);
    end_world(&one);
}

/* a dialog begun as an actor makes its step, in what it tells the game, by its script */
static void find(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    (void)a, (void)value, (void)ctx;
    if (what == DGX_GE_ANIM_SIGNAL) begin_talk(&one, at_ms, at_ms);
}

static void inside_a_step(void)
{
    errors = 0;
    begin_world(&one, TALKS_BLOB_NUMBERS, 0);
    dgx_ge_actor_event(&guard, TALKS_EVENT_CALM, 100, find, NULL);
    CHECK(says("5 lives") && guard.params[0] == 6); /* the script tells the game before it adds one */
    CHECK(guard.script == TALKS_GUARD_SCRIPT_CALMED && errors == 0);
    /* on from there, to what the talk tells the one whose step it was: calmed four times more by 600 ms, then struck */
    for (int i = 0; i < 4; i++) press((void *)DGX_GE_UI_ACTIVATE);
    CHECK(says("9 lives") && guard.script == TALKS_GUARD_SCRIPT_STRUCK && errors == 0);
    end_world(&one);
}

/* a game that begins a talk from the say of that very talk: refused, the log told, the talk goes on as it was */
static void again_from_say(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    (void)a, (void)value, (void)ctx;
    if (what == DGX_GE_ANIM_SIGNAL) dgx_ge_talk_start(&one.talk, &one.dialog, NULL, 7, at_ms, at_ms, NULL, NULL);
}

static void anew(void)
{
    errors = 0;
    begin_world(&one, TALKS_BLOB_ANEW, 0);
    dgx_ge_talk_start(&one.talk, &one.dialog, NULL, 3, 1000, 500, again_from_say, NULL);
    CHECK(says("One."));
    CHECK(log_lines_with(press, (void *)DGX_GE_UI_ACTIVATE, "from inside its own say") == 1);
    CHECK(says("Two.") && one.talk.style == 3 && one.talk.at == 2 && errors == 0);
    press((void *)DGX_GE_UI_ACTIVATE);
    CHECK(one.talk.state == DGX_GE_TALK_OVER && errors == 0);
    /* from outside it begins as ever */
    dgx_ge_talk_start(&one.talk, &one.dialog, NULL, 0, 2000, 900, NULL, NULL);
    CHECK(says("One.") && errors == 0);
    end_world(&one);
}

int main(int argc, char **argv)
{
    size_t size;
    CHECK(argc == 3);
    if (argc != 3) return EXIT_FAILURE;
    trace_open(argv[2]);
    file = read_file(argv[1], &size);
    CHECK(file && dgx_ge_pack_open(&pack, file, size));
    const uint8_t *blob = dgx_ge_pack_blob(&pack, TALKS_BLOB_STRINGS, &size);
    CHECK(dgx_ge_strings_open(&strings, blob, size));
    blob = dgx_ge_pack_blob(&pack, TALKS_BLOB_VARIABLES, &size);
    CHECK(dgx_ge_vars_open(&vars, blob, size));
    dgx_ge_game_vars              = &vars;
    const dgx_tcl_config_t config = {.memory = &memory, .error = on_error};
    CHECK(dgx_tcl_init(&tcl, &config) == DGX_TCL_OK);
    CHECK(dgx_ge_scripts_load(&scripts, &tcl, &pack, TALKS_BLOB_SCRIPTS, &vars));
    CHECK(dgx_ge_kinds_init(&kinds, &pack, 8));
    kinds.scripts = &scripts;

    played("guard_post", TALKS_BLOB_GUARD_POST, 2, 0);
    played("settings", TALKS_BLOB_SETTINGS, 0, 2);
    played("settings of another board", TALKS_BLOB_SETTINGS, 0, 1);
    played("numbers", TALKS_BLOB_NUMBERS, 0, 0);
#define PLAYED(name, blob) played(name " translated", blob, 2, 2);
    TALKS_MADE(PLAYED)
    trace_close();
    older();
    refused();
    begin_world(&one, TALKS_BLOB_FOUND, 0);
    CHECK(log_lines_with(begin_without, NULL, "scripts") == 1);
    end_world(&one);
    begins((void *)(intptr_t)TALKS_BLOB_FOUND);
    CHECK(says("Found!"));
    end_world(&one);
    caught();
    pages();
    does();
    inside_a_step();
    anew();

    printf("a talk: %u bytes, a dialog: %u\n", (unsigned)sizeof(dgx_ge_talk_t), (unsigned)sizeof(dgx_ge_dialog_t));
    dgx_ge_kinds_free(&kinds);
    dgx_ge_scripts_close(&scripts);
    dgx_tcl_deinit(&tcl);
    dgx_ge_vars_free(&vars);
    free(file);
    CHECK_DONE();
}
