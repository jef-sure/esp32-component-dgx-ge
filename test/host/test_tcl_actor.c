/*
 * The Tcl of DGX in the host tests, and the command set of an actor (the .tcmd files of src/tcl): the interpreter takes the sets of
 * the actor, its music and its timers, loads a module whose class HOP has a method that pauses on a frame, and finds
 * the class. The module is build/tcl_hop.dgxt, which the Makefile compiles from tcl_hop.tcl.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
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

/* the interpreter takes the three sets, loads the module and finds the class HOP */
static void link_and_load(const char *path)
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
    CHECK(errors == 0);
    dgx_tcl_deinit(&tcl);
    free(module);
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: %s tcl_hop.dgxt\n", argv[0]);
        return EXIT_FAILURE;
    }
    link_and_load(argv[1]);
    CHECK_DONE();
    return 0;
}
