/*
 * The two machines of actors side by side: the scripts of parity.anim, assembled into a blob of DGAN, and the class
 * PARITY of tcl_parity.tcl, whose methods are the same scripts, on the same tapes of events. Every 5 ms the two actors
 * must be the same in all a game sees of them, and what they have told the game must be the same.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_tcl.h"
#include "dgx_ge_actor_cmds.h"
#include "dgx_ge_music_cmds.h"
#include "dgx_ge_timer_cmds.h"
#include "parity_anim.h"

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
    int32_t  said[4];
} message_t;

typedef struct {
    message_t messages[MESSAGES];
    int       count;
} log_t;

static dgx_ge_anim_t code, tcl_kind; /* the kind of DGAN and the same of Tcl */
static bool          visited[PARITY_SCRIPTS];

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

/* a message written into the log, with the numbers it has; none of them left for the next one, of either machine */
static void write_down(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    log_t *log = ctx;
    (void)actor;
    CHECK(log->count < MESSAGES);
    if (log->count >= MESSAGES) return;
    message_t *m = &log->messages[log->count++];
    *m           = (message_t){.what = what, .value = value, .at_ms = at_ms};
    for (int i = 0; i < numbers_of(what); i++) m->said[i] = dgx_ge_anim_said(i);
    spoil_numbers();
}

static int message_order(const void *x, const void *y)
{
    const message_t *a = x, *b = y;
    if (a->at_ms != b->at_ms) return a->at_ms < b->at_ms ? -1 : 1;
    return a->value - b->value;
}

/*
 * The log as the two machines must agree on it. DGAN tells of a param at once, at every write; Tcl at the next command
 * that speaks or as the step stops, by the numbers of the params, each once however often it was written. So where
 * params are told one after another, with no other message between them, those of one moment may come in any order
 * and any number of times: they are put in order, each kept once. Nothing else is allowed for: a param told on the
 * other side of another message, at another moment, or by one machine alone, and any other message out of its place,
 * is a difference.
 */
static void settle(log_t *log)
{
    int kept = 0;
    for (int i = 0, end; i < log->count; i = end) {
        for (end = i + 1; log->messages[i].what == DGX_GE_ANIM_PARAM && end < log->count && log->messages[end].what == DGX_GE_ANIM_PARAM;) ++end;
        qsort(log->messages + i, (size_t)(end - i), sizeof log->messages[0], message_order);
        for (int k = i; k < end; k++)
            if (k == i || message_order(&log->messages[k], &log->messages[kept - 1])) log->messages[kept++] = log->messages[k];
    }
    log->count = kept;
}

/* where two settled logs first differ, -1 nowhere */
static int logs_differ(const log_t *a, const log_t *b)
{
    for (int i = 0; i < a->count || i < b->count; i++) {
        const message_t *x = &a->messages[i], *y = &b->messages[i];
        if (i >= a->count || i >= b->count || x->what != y->what || x->value != y->value || x->at_ms != y->at_ms || memcmp(x->said, y->said, sizeof x->said)) return i;
    }
    return -1;
}

static void print_message(const char *whose, const log_t *log, int i)
{
    if (i >= log->count) fprintf(stderr, "    %s: nothing\n", whose);
    else {
        const message_t *m = &log->messages[i];
        fprintf(stderr, "    %s: what %d value %d at %u, said %d %d %d %d\n", whose, m->what, m->value, m->at_ms, (int)m->said[0], (int)m->said[1], (int)m->said[2], (int)m->said[3]);
    }
}

/* 1 when a field of the two actors differs, printed then when it is to be */
static int field_differs(const char *script, uint32_t t, const char *field, long a, long b, bool print)
{
    if (a == b) return 0;
    if (print) fprintf(stderr, "%s at %u: %s %ld of DGAN, %ld of Tcl\n", script, t, field, a, b);
    return 1;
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
    SAME(contact), SAME(contact_event);
    for (int i = 0; i < DGX_GE_ANIM_CONTACTS; i++) {
        SAME(contacts[i].mask), SAME(contacts[i].from), SAME(contacts[i].reach), SAME(contacts[i].on), SAME(contacts[i].off);
        SAME(contacts[i].was), SAME(contacts[i].first);
    }
    for (int i = 0; i < DGX_GE_ANIM_CARRIED; i++) SAME(carried[i]), SAME(carried_at[i]);
    SAME(released.image), SAME(released.vx), SAME(released.vy);
    SAME(shot.kind), SAME(shot.vx), SAME(shot.vy);
#undef SAME
    return n;
}

/*
 * Two actors, one of each machine, from the start of the script on: both sent the events of the tape at their moments
 * and moved on by 5 ms at a time to until_ms, the same at each of those moments and by what they have told the game.
 */
static void same(const char *script, const step_t *tape, int n, uint32_t until_ms)
{
    static log_t   heard, heard_tcl;
    dgx_ge_actor_t a, b;
    int            first = -1, differ = 0, sent = 0;

    for (int i = 0; i < PARITY_SCRIPTS; i++)
        if (!strcmp(parity_scripts[i], script)) first = i;
    CHECK(first >= 0);
    if (first < 0) return;
    errors = heard.count = heard_tcl.count = 0;
    spoil_numbers();
    dgx_ge_actor_start(&a, &code, first, 160, 100, 0);
    dgx_ge_actor_start(&b, &tcl_kind, first, 160, 100, 0);
    for (uint32_t t = 0; t <= until_ms; t += EVERY_MS) {
        for (; sent < n && tape[sent].ms == t; sent++) {
            const bool taken = dgx_ge_actor_event(&a, tape[sent].event, t, write_down, &heard);
            CHECK(dgx_ge_actor_event(&b, tape[sent].event, t, write_down, &heard_tcl) == taken);
        }
        dgx_ge_actor_advance(&a, t, write_down, &heard);
        dgx_ge_actor_advance(&b, t, write_down, &heard_tcl);
        if (actors_differ(script, t, &a, &b, differ < 3)) differ++;
        visited[a.script] = true;
    }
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
}
#define SAME_ON(script, until_ms, ...)                                      \
    do {                                                                    \
        static const step_t tape[] = {__VA_ARGS__};                         \
        same(script, tape, (int)(sizeof tape / sizeof tape[0]), until_ms); \
    } while (0)

static log_t log_of(int n, const message_t *messages)
{
    log_t log = {.count = n};
    memcpy(log.messages, messages, (size_t)n * sizeof messages[0]);
    settle(&log);
    return log;
}
#define LOG(...) log_of((int)(sizeof((message_t[]){__VA_ARGS__}) / sizeof(message_t)), (message_t[]){__VA_ARGS__})
#define PARAM(number, ms) {.what = DGX_GE_ANIM_PARAM, .value = number, .at_ms = ms}
#define SIGNAL(number, ms) {.what = DGX_GE_ANIM_SIGNAL, .value = number, .at_ms = ms}

/* what the comparison of the logs lets pass, and what it does not */
static void logs_compared(void)
{
    const log_t log = LOG(PARAM(1, 0), PARAM(0, 0), PARAM(1, 0), SIGNAL(4, 0), PARAM(0, 100), SIGNAL(4, 100), SIGNAL(5, 100));
    const log_t by_number = LOG(PARAM(0, 0), PARAM(1, 0), SIGNAL(4, 0), PARAM(0, 100), SIGNAL(4, 100), SIGNAL(5, 100));
    CHECK(logs_differ(&log, &by_number) == -1);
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

    if (argc < 3) {
        fprintf(stderr, "usage: %s tcl_parity.dgxt tcl_parity.procs\n", argv[0]);
        return EXIT_FAILURE;
    }
    uint8_t *module = read_file(argv[1], &size);
    CHECK(module != NULL);
    if (!module) return EXIT_FAILURE;
    CHECK(dgx_tcl_init(&tcl, &config) == DGX_TCL_OK);
    CHECK(dgx_tcl_add_commands(&tcl, &dgx_ge_tcl_commands, NULL) == DGX_TCL_OK);
    CHECK(dgx_tcl_add_commands(&tcl, &dgx_ge_tcl_music_commands, NULL) == DGX_TCL_OK);
    CHECK(dgx_tcl_add_commands(&tcl, &dgx_ge_tcl_timer_commands, NULL) == DGX_TCL_OK);
    CHECK(dgx_tcl_load(&tcl, module, size, &unit) == DGX_TCL_OK);

    CHECK(dgx_ge_anim_open(&code, parity_blob, sizeof parity_blob));
    const uint16_t event_names = events_of_file(argv[2], event_of);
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
                                  .takes       = code.takes,
                                  .pockets     = PARITY_POCKETS,
                                  .stack       = PARITY_STACK});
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

    /* every script was run by some tape */
    for (int i = 0; i < PARITY_SCRIPTS; i++) {
        if (!visited[i]) fprintf(stderr, "no tape runs the script %s\n", parity_scripts[i]);
        CHECK(visited[i]);
    }
    dgx_tcl_deinit(&tcl);
    free(module);
    CHECK_DONE();
}
