/*
 * The scripts of the pack of a test, opened as a game opens them: its variables, its module, in an interpreter of their
 * own; and a kind of it by the number of its blob, for the tests that keep one without dgx_ge_kinds_t.
 */
#pragma once

#include "check.h"
#include "dgx_ge_dialog.h"
#include "dgx_ge_game.h"
#include "dgx_ge_pack.h"
#include "dgx_ge_scripts.h"

static dgx_ge_scripts_t pack_scripts;
static dgx_ge_vars_t    pack_vars;

/* variables: the number of the blob VARIABLES, -1 the pack has none */
static void open_pack_scripts(const dgx_ge_pack_t *pack, int scripts, int variables)
{
    size_t         size;
    const uint8_t *blob = variables < 0 ? NULL : dgx_ge_pack_blob(pack, variables, &size);
    CHECK(variables < 0 || (blob && dgx_ge_vars_open(&pack_vars, blob, size)));
    CHECK(dgx_ge_scripts_open(&pack_scripts, pack, scripts, 0, variables < 0 ? NULL : &pack_vars));
    dgx_ge_game_vars = variables < 0 ? NULL : &pack_vars;
}

static void close_pack_scripts(void)
{
    dgx_ge_scripts_close(&pack_scripts);
    dgx_ge_vars_free(&pack_vars);
}

/* a blob of a kind, of the pack or a copy of one */
__attribute__((unused)) static bool open_kind(dgx_ge_anim_t *kind, const void *blob, size_t size)
{
    return dgx_ge_anim_open_tcl(kind, pack_scripts.tcl, &pack_scripts.unit, blob, size);
}

/* a blob of a dialog, of the pack or a copy of one */
__attribute__((unused)) static bool open_dialog(dgx_ge_dialog_t *dialog, const void *blob, size_t size)
{
    const bool good = dgx_ge_dialog_open(dialog, blob, size);
    dialog->scripts = &pack_scripts;
    return good;
}
