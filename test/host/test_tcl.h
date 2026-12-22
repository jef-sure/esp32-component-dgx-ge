/*
 * What the tests of actors of Tcl share: a module read from its file, the errors of Tcl counted, the last
 * one kept, the lines of the log counted, the blob of a kind written from its parts, and a kind opened from the blob of
 * a class of the module by the names of its methods.
 */
#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "check.h"
#include "dgx_ge_anim.h"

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

static int  errors;
static char last_error[128];

static void on_error(void *arg, const char *message, const char *file, int line, const char *info)
{
    (void)arg;
    fprintf(stderr, "tcl error: %s:%d: %s\n", file, line, message);
    snprintf(last_error, sizeof last_error, "%s", message);
    errors++;
}

/* the lines of the log a call writes (stderr), into a file of its own, and how many hold text */
__attribute__((unused)) /* not every test counts them */
static int log_lines_with(void (*fn)(void *), void *arg, const char *text)
{
    char  line[512];
    int   n    = 0;
    FILE *file = tmpfile();
    int   was  = dup(2);

    fflush(stderr);
    dup2(fileno(file), 2);
    fn(arg);
    fflush(stderr);
    dup2(was, 2);
    close(was);
    rewind(file);
    while (fgets(line, sizeof line, file)) {
        fputs(line, stderr);
        if (strstr(line, text)) n++;
    }
    fclose(file);
    return n;
}

/* the number the -p file of a module (dgx_tclc) gives the method of a class, -1 when it has no such line */
static int method_number(const char *procs, const char *cls, const char *name)
{
    char  line[256], c[64], m[64];
    int   number, exported;
    FILE *f = fopen(procs, "r");
    int   found = -1;

    if (!f) return -1;
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "method %63s %63s %d %d", c, m, &number, &exported) == 4 && !strcmp(c, cls) && !strcmp(m, name)) found = number;
    fclose(f);
    return found;
}

/* the number that file gives a class, -1 when it has no such line */
static int class_number(const char *procs, const char *cls)
{
    char  line[256], c[64];
    int   number;
    FILE *f     = fopen(procs, "r");
    int   found = -1;

    if (!f) return -1;
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "class %63s %d", c, &number) == 2 && !strcmp(c, cls)) found = number;
    fclose(f);
    return found;
}

/* the parts of a kind of Tcl, which kind_blob makes the blob of */
typedef struct {
    uint16_t             cls;     /* the number of the class in the module */
    const uint16_t      *methods; /* the number of the method of each script */
    uint16_t             scripts;
    const int32_t       *initial;     /* the values the params start with: NULL all 0 */
    const char *const   *param_names; /* NULL: each of no letters */
    uint16_t             params;
    const uint8_t       *rules; /* as a blob of version 13 has them */
    uint16_t             rule_count;
    const uint8_t       *groups;
    uint16_t             group_count;
    uint16_t             events;   /* of the pack */
    const uint8_t       *event_of; /* the pack's number of each event of the file: NULL the file names those of the pack, by the same numbers */
    uint16_t             event_names;
    const uint16_t      *keys;  /* the number of the method of the rules of keys of each script + 1, 0 none: NULL no table of them */
    const uint8_t       *takes; /* as a blob of version 13 has them, the count first: NULL none */
    uint8_t              pockets, stack;
} test_kind_t;

typedef struct {
    uint8_t *out;
    size_t   room, size;
} writing_t;

static void put8(writing_t *w, unsigned v)
{
    if (w->size < w->room) w->out[w->size] = (uint8_t)v;
    w->size++;
}

static void put16(writing_t *w, unsigned v)
{
    put8(w, v & 0xFF);
    put8(w, v >> 8 & 0xFF);
}

static void put_bytes(writing_t *w, const uint8_t *bytes, size_t n)
{
    for (size_t i = 0; i < n; i++) put8(w, bytes[i]);
}

/* the blob of a kind (DGAN 14) of these parts, right or wrong as they are: its size, 0 when there is no room for it */
static size_t kind_blob(uint8_t *out, size_t room, const test_kind_t *parts)
{
    writing_t      w     = {.out = out, .room = room};
    const unsigned names = parts->event_of ? parts->event_names : parts->events, takes = parts->takes ? parts->takes[0] : 0;

    put_bytes(&w, (const uint8_t *)"DGAN", 4);
    put16(&w, 14);
    put16(&w, parts->scripts);
    put16(&w, parts->events);
    put16(&w, parts->params);
    put16(&w, parts->rule_count);
    put16(&w, parts->group_count);
    put8(&w, parts->pockets);
    put8(&w, parts->stack);
    put16(&w, parts->cls);
    put16(&w, names);
    put16(&w, takes);
    put8(&w, parts->keys != NULL);
    for (int i = 0; i < 3; i++) put8(&w, 0);
    for (int i = 0; i < parts->scripts; i++) put16(&w, parts->methods[i]);
    for (int i = 0; parts->keys && i < parts->scripts; i++) put16(&w, parts->keys[i]);
    for (int i = 0; i < parts->params; i++) {
        const uint32_t v = parts->initial ? (uint32_t)parts->initial[i] : 0;
        put16(&w, v & 0xFFFF);
        put16(&w, v >> 16);
    }
    put_bytes(&w, parts->rules, 4u * parts->rule_count);
    put_bytes(&w, parts->groups, (parts->scripts + 7u) / 8u * parts->group_count);
    for (unsigned i = 0; i < names; i++) put8(&w, parts->event_of ? parts->event_of[i] : i);
    if (takes) put_bytes(&w, parts->takes + 1, 6u * takes);
    for (int i = 0; i < parts->params; i++) {
        const char *const name = parts->param_names ? parts->param_names[i] : "";
        put_bytes(&w, (const uint8_t *)name, strlen(name) + 1);
    }
    return w.size <= room ? w.size : 0;
}

/* where the blobs of the kinds of a test lie, one right after another at whatever address, as long as the test runs */
static uint8_t kinds_room[65536];
static size_t  kinds_end;

/* is the blob of these parts opened as a kind? */
static bool opens(dgx_ge_anim_t *kind, dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const test_kind_t *parts)
{
    uint8_t *const at   = kinds_room + kinds_end;
    const size_t   size = kind_blob(at, sizeof kinds_room - kinds_end, parts);
    CHECK(size != 0);
    kinds_end += size;
    return dgx_ge_anim_open_tcl(kind, tcl, unit, at, size);
}

/* a kind of the class cls, of no pack, whose scripts are the methods names[0..n), by the numbers of the -p file; the rest of its parts as given */
__attribute__((unused)) /* not every test makes one */
static void kind_of(dgx_ge_anim_t *kind, dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs, const char *cls,
                    const char *const *names, int n, test_kind_t parts)
{
    uint16_t  methods[256];
    const int of_class = class_number(procs, cls);

    CHECK(of_class >= 0);
    for (int i = 0; i < n; i++) {
        const int number = method_number(procs, cls, names[i]);
        CHECK(number >= 0);
        methods[i] = (uint16_t)number;
    }
    parts.cls     = (uint16_t)of_class;
    parts.methods = methods;
    parts.scripts = (uint16_t)n;
    CHECK(opens(kind, tcl, unit, &parts));
}
