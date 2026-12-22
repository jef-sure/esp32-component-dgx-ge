/*
 * What the tests of actors of Tcl share: a module read from its file, the errors of Tcl counted, the last
 * one kept, the lines of the log counted, and a kind put together from a class of the module by the names of its
 * methods.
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

/* a kind of the class cls, of no pack, whose scripts are the methods names[0..n), by the numbers of the -p file; the rest of its parts as given */
static void kind_of(dgx_ge_anim_t *kind, dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs, const char *cls,
                    dgx_tcl_proc_t *methods, const char *const *names, int n, dgx_ge_kind_parts_t parts)
{
    for (int i = 0; i < n; i++) {
        const int number = method_number(procs, cls, names[i]);
        CHECK(number >= 0);
        methods[i] = dgx_tcl_proc_at(tcl, unit, (uint32_t)number);
    }
    parts.methods = methods;
    parts.scripts = (uint16_t)n;
    parts.id      = 0xFFFF;
    CHECK(dgx_ge_kind_tcl(kind, tcl, dgx_tcl_class_find(tcl, unit, cls, strlen(cls)), &parts));
}
