/*
 * The commands in C of a dialog of Tcl (src/tcl/dgx_ge_actor.tcmd, from "dialogs" on): the functions dgx_tclc -H declares
 * for them. The owner of each is the actor of the talk (dgx_ge_talk_t.self), whose light context dgx_ge_dialog.c runs:
 * say and choose pause it, and what they are to show is in the talk by then, shown once the pause is taken.
 * Copyright (c) 2026 Anton Petrusevich
 *     Author: Anton Petrusevich
 */

#include <stddef.h>

#include "dgx_ge_actor_tcl.h"
#include "dgx_ge_dialog.h"
#include "dgx_ge_game.h"
#include "dgx_ge_pockets.h"
#include "dgx_ge_script.h"

#define NO_KIND   0xFFFFu
#define NO_TEXT   0xFFFFu
#define NO_NUMBER 0xFFu

static inline uint16_t u16_at(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

/* the talk whose actor this is */
static dgx_ge_talk_t *of_owner(void *owner)
{
    return (dgx_ge_talk_t *)((char *)owner - offsetof(dgx_ge_talk_t, self));
}

/* the talk whose method calls the command `name`; NULL, the error of Tcl set, in any other script */
static dgx_ge_talk_t *talk_of(dgx_tcl_call_t *call, const char *name)
{
    if (call->owner && dgx_ge_actor_tcl_asked(call->owner) == ASK_TALK) return of_owner(call->owner);
    dgx_tcl_errorf(call, "%s: only in a dialog", name);
    return NULL;
}

bool dgx_ge_talk_tcl_acts(dgx_tcl_call_t *call, const char *name)
{
    dgx_ge_talk_t *t = of_owner(call->owner);
    if (t->again) {
        dgx_tcl_errorf(call, "%s: not while the method of a choice with settings is run again: only questions and answers may stand there", name);
        return false;
    }
    t->acted = name;
    return true;
}

bool dgx_ge_talk_tcl_writes(void *owner, const char *what)
{
    dgx_ge_talk_t *t = of_owner(owner);
    if (!t->again) t->acted = what;
    return !t->again;
}

/* on in another method: what this one did is behind it, but a page of settings run again would not have its answers */
void dgx_ge_talk_tcl_left(void *owner)
{
    dgx_ge_talk_t *t = of_owner(owner);
    t->acted         = t->gathered || t->silence_ms ? "an answer or a silence before the goto" : NULL;
}

/* the same as talk_of for a command that does something, what was written before it told first */
static dgx_ge_talk_t *acting(dgx_tcl_call_t *call, const char *name)
{
    dgx_ge_talk_t *t = talk_of(call, name);
    if (!t || !dgx_ge_talk_tcl_acts(call, name)) return NULL;
    dgx_ge_actor_tcl_tell_changes(&t->self);
    return t;
}

/* the record of a text of the dialog; NULL, the error of Tcl set, for none */
static const uint8_t *text_of(dgx_tcl_call_t *call, const char *name, const dgx_ge_talk_t *t, int32_t text, int32_t more)
{
    const uint8_t *p = t->dialog->texts;
    if (text < 0) {
        dgx_tcl_errorf(call, "%s: no text", name);
        return NULL;
    }
    for (int i = 0; i < t->dialog->text_count; ++i, p += 8 + p[7])
        if (u16_at(p) == text && u16_at(p + 2) == (more < 0 ? NO_TEXT : (uint32_t)more)) return p;
    dgx_tcl_errorf(call, "%s: the dialog has not this text: the pack is of other scripts", name);
    return NULL;
}

/* does a word name a role: true; false, the error of Tcl set */
static bool a_role(dgx_tcl_call_t *call, const char *name, const dgx_ge_talk_t *t, int32_t r)
{
    if (r >= 0 && r <= t->dialog->roles) return true;
    dgx_tcl_errorf(call, "%s: no role %d", name, (int)r);
    return false;
}

/* the same for a role that is an actor, not the game */
static bool an_actor(dgx_tcl_call_t *call, const char *name, const dgx_ge_talk_t *t, int32_t r)
{
    if (!a_role(call, name, t, r)) return false;
    if (r) return true;
    dgx_tcl_errorf(call, "%s: the game is no actor", name);
    return false;
}

/* who plays a role, game the actor the game gave for itself; NULL nobody */
static dgx_ge_actor_t *player(const dgx_ge_talk_t *t, int32_t r)
{
    return r ? t->actors[r - 1] : t->game;
}

/* a time of a command: 0 where it may be none */
static bool a_time(dgx_tcl_call_t *call, const char *name, int32_t ms, int32_t least)
{
    if (ms >= least && ms <= UINT16_MAX) return true;
    dgx_tcl_errorf(call, "%s %d: 1..65535 ms", name, (int)ms);
    return false;
}

dgx_tcl_status_t dgx_ge_tcl_say(dgx_tcl_call_t *call, int32_t r, int32_t text, int32_t more, int32_t ms, bool important)
{
    dgx_ge_talk_t *t = acting(call, "say");
    if (!t || !a_role(call, "say", t, r) || !a_time(call, "say: -ms", ms, 0)) return DGX_TCL_ERROR;
    const uint8_t *p = text_of(call, "say", t, text, more);
    if (!p) return DGX_TCL_ERROR;

    /* the numbers as they are now: a variable of the game, or a param of the one who says it, for the game a variable of the dialog */
    const bool            own = !r && !(t->dialog->flags & DGX_GE_DIALOG_GAME_KIND);
    const dgx_ge_actor_t *a   = own ? &t->self : player(t, r);
    int32_t               n[DGX_GE_TALK_NUMBERS] = {0};
    for (int i = 0; i < p[7]; ++i) {
        const uint8_t *row = t->dialog->numbers + p[8 + i] * (t->dialog->roles + 2);
        const uint8_t  of  = row[1 + r];
        if (row[0] != NO_NUMBER) n[i] = dgx_ge_var(dgx_ge_game_vars, row[0]);
        else if (of == NO_NUMBER) return dgx_tcl_errorf(call, "say: the one who says it has not a number of the line");
        else n[i] = a && a->anim && of < a->anim->params ? a->params[of] : 0;
    }
    t->role      = r ? (uint8_t)(r - 1) : DGX_GE_ROLE_GAME;
    t->important = important;
    t->wait_ms   = (uint16_t)ms;
    t->string    = u16_at(p + 4);
    t->forms     = p[7] ? p[6] : 0;
    t->count     = p[7];
    t->number    = n[0];
    for (int i = 1; i < DGX_GE_TALK_NUMBERS; ++i) t->more[i - 1] = n[i];
    return dgx_tcl_light_pause(call, TCL_PAUSE_SAY);
}

dgx_tcl_status_t dgx_ge_tcl_style(dgx_tcl_call_t *call, int32_t s)
{
    dgx_ge_talk_t *t = talk_of(call, "style");
    if (!t) return DGX_TCL_ERROR;
    if (s < 0 || s > UINT16_MAX) return dgx_tcl_errorf(call, "style: no style %d", (int)s);
    t->style = (uint16_t)s;
    return DGX_TCL_OK;
}

/* an answer more for the next choice */
static dgx_tcl_status_t answer(dgx_tcl_call_t *call, const char *name, int32_t text, uint16_t kind, uint8_t param, dgx_tcl_proc_t to)
{
    dgx_ge_talk_t *t = talk_of(call, name);
    const uint8_t *p = t ? text_of(call, name, t, text, -1) : NULL;
    if (!p) return DGX_TCL_ERROR;
    if (t->gathered == DGX_GE_TALK_ANSWERS) return dgx_tcl_errorf(call, "%s: more than %d for one choice (DGX_GE_TALK_ANSWERS)", name, DGX_GE_TALK_ANSWERS);
    t->answers[t->gathered].string = u16_at(p + 4);
    t->answers[t->gathered].kind   = kind;
    t->answers[t->gathered].param  = param;
    t->answers[t->gathered].to     = to;
    ++t->gathered;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_answer(dgx_tcl_call_t *call, int32_t text, dgx_tcl_proc_t to)
{
    return answer(call, "answer", text, NO_KIND, 0, to);
}

dgx_tcl_status_t dgx_ge_tcl_setting(dgx_tcl_call_t *call, int32_t text, int32_t k, int32_t v)
{
    if (k < 0 || k >= DGX_GE_DIALOG_FIELD) return dgx_tcl_errorf(call, "setting: no kind %d", (int)k);
    if (v < 0 || v > 255) return dgx_tcl_errorf(call, "setting: no variable %d", (int)v);
    return answer(call, "setting", text, (uint16_t)k, (uint8_t)v, (dgx_tcl_proc_t){0});
}

dgx_tcl_status_t dgx_ge_tcl_field(dgx_tcl_call_t *call, int32_t text, int32_t f)
{
    if (f < 0 || f > 255) return dgx_tcl_errorf(call, "field: no field %d", (int)f);
    return answer(call, "field", text, DGX_GE_DIALOG_FIELD, (uint8_t)f, (dgx_tcl_proc_t){0});
}

dgx_tcl_status_t dgx_ge_tcl_silence(dgx_tcl_call_t *call, int32_t ms, dgx_tcl_proc_t to)
{
    dgx_ge_talk_t *t = talk_of(call, "silence");
    if (!t || !a_time(call, "silence", ms, 1)) return DGX_TCL_ERROR;
    t->silence_ms = (uint16_t)ms, t->silent = to;
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_choose(dgx_tcl_call_t *call, int32_t r)
{
    dgx_ge_talk_t *t = talk_of(call, "choose");
    if (!t || !a_role(call, "choose", t, r)) return DGX_TCL_ERROR;
    if (!t->gathered) { /* nothing to choose from: on past it, no page of settings from here */
        t->silence_ms = 0, t->again = false;
        return DGX_TCL_OK;
    }
    for (int i = 0; t->acted && i < t->gathered; ++i)
        if (!t->answers[i].to.id)
            return dgx_tcl_errorf(call, "choose: %s before it: the method of a choice with settings is run again as one changes, so before it there are only questions and answers, all in that method", t->acted);
    t->role = r ? (uint8_t)(r - 1) : DGX_GE_ROLE_GAME;
    return dgx_tcl_light_pause(call, TCL_PAUSE_CHOOSE);
}

dgx_tcl_status_t dgx_ge_tcl_role_tell(dgx_tcl_call_t *call, int32_t r, int32_t e)
{
    int32_t        event;
    dgx_ge_talk_t *t = acting(call, "role tell");
    if (!t || !an_actor(call, "role tell", t, r) || !dgx_ge_command_event(call, "role tell", e, &event)) return DGX_TCL_ERROR;
    if (event < 0) return dgx_tcl_errorf(call, "role tell: no event %d", (int)e);
    if (player(t, r)) dgx_ge_actor_event(player(t, r), event, t->world_ms, t->say, t->ctx);
    return DGX_TCL_OK;
}

/* a kind of the pack a role is asked of or gives */
static bool a_kind(dgx_tcl_call_t *call, const char *name, int32_t k)
{
    if (k >= 0 && k < (int32_t)NO_KIND) return true;
    dgx_tcl_errorf(call, "%s: no kind %d", name, (int)k);
    return false;
}

dgx_tcl_status_t dgx_ge_tcl_role_give(dgx_tcl_call_t *call, int32_t from, int32_t k, int32_t n, int32_t to)
{
    dgx_ge_talk_t *t = acting(call, "role give");
    if (!t || !an_actor(call, "role give", t, from) || !an_actor(call, "role give", t, to) || !a_kind(call, "role give", k)) return DGX_TCL_ERROR;
    if (n < 1 || n > 255) return dgx_tcl_errorf(call, "role give: %d, not within 1..255", (int)n);
    dgx_ge_pockets_t *const out = player(t, from) ? player(t, from)->pockets : NULL, *const in = player(t, to) ? player(t, to)->pockets : NULL;
    /* as many as there are and go in, place after place */
    while (n > 0 && out && in) {
        const int place = dgx_ge_pockets_find(out, k);
        const int moved = place >= 0 ? dgx_ge_pockets_move(out, place, n, in, -1, t->world_ms) : 0;
        if (moved <= 0) break;
        n -= moved;
    }
    return DGX_TCL_OK;
}

dgx_tcl_status_t dgx_ge_tcl_role_count(dgx_tcl_call_t *call, int32_t r, int32_t k)
{
    dgx_ge_talk_t *t = talk_of(call, "role count");
    if (!t || !a_role(call, "role count", t, r) || !a_kind(call, "role count", k)) return DGX_TCL_ERROR;
    return dgx_tcl_return_int(call, player(t, r) ? dgx_ge_actor_tcl_count(player(t, r), (uint16_t)k) : 0);
}

dgx_tcl_status_t dgx_ge_tcl_role_param(dgx_tcl_call_t *call, int32_t r, dgx_tcl_str_t name)
{
    dgx_ge_talk_t *t = talk_of(call, "role param");
    if (!t || !a_role(call, "role param", t, r)) return DGX_TCL_ERROR;
    const dgx_ge_actor_t *a = player(t, r);
    if (!a || !a->anim) return dgx_tcl_return_int(call, 0);
    const int i = dgx_ge_anim_param_named(a->anim, name);
    if (i < 0) return dgx_tcl_errorf(call, "role param: the one who plays it has no %.*s", (int)name.len, name.text);
    return dgx_tcl_return_int(call, a->params[i]);
}

