/*
 * The commands in C of a dialog of Tcl (src/tcl/dgx_ge_actor.tcmd, from "dialogs" on): the functions dgx_tclc -H declares
 * for them.
 * Copyright (c) 2026 Anton Petrusevich
 *     Author: Anton Petrusevich
 */
#if DGX_GE_TCL

#include "dgx_ge_actor_tcl.h"
#include "dgx_ge_script.h"

static dgx_tcl_status_t no_dialog(dgx_tcl_call_t *call, const char *name)
{
    return dgx_tcl_errorf(call, "%s: only in a dialog", name);
}

dgx_tcl_status_t dgx_ge_tcl_say(dgx_tcl_call_t *call, int32_t r, int32_t text, int32_t more, int32_t ms, bool important)
{
    return no_dialog(call, "say");
}

dgx_tcl_status_t dgx_ge_tcl_style(dgx_tcl_call_t *call, int32_t s)
{
    return no_dialog(call, "style");
}

dgx_tcl_status_t dgx_ge_tcl_answer(dgx_tcl_call_t *call, int32_t text, dgx_tcl_proc_t to)
{
    return no_dialog(call, "answer");
}

dgx_tcl_status_t dgx_ge_tcl_setting(dgx_tcl_call_t *call, int32_t text, int32_t k, int32_t v)
{
    return no_dialog(call, "setting");
}

dgx_tcl_status_t dgx_ge_tcl_field(dgx_tcl_call_t *call, int32_t text, int32_t f)
{
    return no_dialog(call, "field");
}

dgx_tcl_status_t dgx_ge_tcl_silence(dgx_tcl_call_t *call, int32_t ms, dgx_tcl_proc_t to)
{
    return no_dialog(call, "silence");
}

dgx_tcl_status_t dgx_ge_tcl_choose(dgx_tcl_call_t *call, int32_t r)
{
    return no_dialog(call, "choose");
}

dgx_tcl_status_t dgx_ge_tcl_role(dgx_tcl_call_t *call, int32_t r, int32_t e)
{
    return no_dialog(call, "tell role");
}

dgx_tcl_status_t dgx_ge_tcl_give(dgx_tcl_call_t *call, int32_t from, int32_t k, int32_t n, int32_t to)
{
    return no_dialog(call, "role give");
}

dgx_tcl_status_t dgx_ge_tcl_has(dgx_tcl_call_t *call, int32_t r, int32_t k)
{
    return no_dialog(call, "role has");
}

dgx_tcl_status_t dgx_ge_tcl_param(dgx_tcl_call_t *call, int32_t r, dgx_tcl_str_t name)
{
    return no_dialog(call, "role param");
}

#endif
