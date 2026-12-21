/*
 * The Tcl of DGX in the host tests, and the command set of an actor (the .tcmd files of src/tcl): the interpreter takes the sets of
 * the actor, its music and its timers, loads a module whose class HOP has a method that pauses on a frame, and finds
 * the class. The module is build/tcl_hop.dgxt, which the Makefile compiles from tcl_hop.tcl.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "dgx_ge_anim.h"
#include "dgx_ge_actor_cmds.h"
#include "dgx_ge_music_cmds.h"
#include "dgx_ge_timer_cmds.h"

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

static int errors;

static void on_error(void *arg, const char *message, const char *file, int line, const char *info)
{
    (void)arg;
    fprintf(stderr, "tcl error: %s:%d: %s\n", file, line, message);
    errors++;
}

/* the number the -p file (build/tcl_hop.procs) gives the method of a class, -1 when it has no such line */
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

/* a kind of the class cls whose scripts are the methods names[0..n), by the numbers of the -p file */
static void kind_of(dgx_ge_anim_t *kind, dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const char *procs, const char *cls,
                    dgx_tcl_proc_t *methods, const char *const *names, int n, const uint8_t *rules, uint16_t nrules, uint16_t events)
{
    for (int i = 0; i < n; i++) {
        const int number = method_number(procs, cls, names[i]);
        CHECK(number >= 0);
        methods[i] = dgx_tcl_proc_at(tcl, unit, (uint32_t)number);
    }
    dgx_ge_kind_tcl(kind, tcl, dgx_tcl_class_find(tcl, unit, cls, strlen(cls)), methods, (uint16_t)n, NULL, 0, rules, nrules, NULL, 0, events);
}

/* the interpreter takes the three sets, loads the module and finds the class HOP */
static void link_and_load(const char *path, const char *procs)
{
    static dgx_tcl_t        tcl;
    static dgx_tcl_unit_t   unit;
    static dgx_tcl_memory_t memory = DGX_TCL_MEMORY_HEAP(64 * 1024);
    const dgx_tcl_config_t  config = {.memory = &memory, .error = on_error};
    size_t                  size;
    uint8_t                *module = read_file(path, &size);

    CHECK(module != NULL);
    if (!module) return;
    CHECK(dgx_tcl_init(&tcl, &config) == DGX_TCL_OK);
    CHECK(dgx_tcl_add_commands(&tcl, &dgx_ge_tcl_commands, NULL) == DGX_TCL_OK);
    CHECK(dgx_tcl_add_commands(&tcl, &dgx_ge_tcl_music_commands, NULL) == DGX_TCL_OK);
    CHECK(dgx_tcl_add_commands(&tcl, &dgx_ge_tcl_timer_commands, NULL) == DGX_TCL_OK);
    CHECK(dgx_tcl_load(&tcl, module, size, &unit) == DGX_TCL_OK);
    CHECK(dgx_tcl_class_find(&tcl, &unit, "HOP", 3).id != 0);
    CHECK(dgx_tcl_class_find(&tcl, &unit, "NONE", 4).id == 0);
    {
        static const uint8_t        rules[] = {0, 0, 2, 0};
        static const char *const    names[] = {"stand", "leap"};
        dgx_tcl_proc_t              methods[2];
        dgx_ge_anim_t               kind;

        kind_of(&kind, &tcl, &unit, procs, "HOP", methods, names, 2, rules, 1, 1);
        CHECK(kind.scripts == 2);
        CHECK(kind.is_tcl);
        CHECK(kind.version == 13 && kind.sparse && kind.code == NULL);
        CHECK(kind.group_bytes == 1);
        CHECK(kind.cls.id != 0);
        CHECK(kind.methods[0].id != 0);
        CHECK(kind.methods[1].id != 0);
        CHECK(kind.methods[0].id != kind.methods[1].id);
        CHECK(kind.rules == 1 && kind.matrix == rules);
    }
    CHECK(errors == 0);
    dgx_tcl_deinit(&tcl);
    free(module);
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: %s tcl_hop.dgxt tcl_hop.procs\n", argv[0]);
        return EXIT_FAILURE;
    }
    link_and_load(argv[1], argv[2]);
    CHECK_DONE();
    return 0;
}
