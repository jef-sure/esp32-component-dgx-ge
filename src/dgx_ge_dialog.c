#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dgx_ge_dialog.h"
#include "dgx_ge_pockets.h"
#include "dgx_ge_step.h"
#include "esp_log.h"

#include "dgx_ge_script.h"
#include "dgx_ge_scripts.h"

#define HEADER_BYTES 24u
#define NO_KIND      0xFFFFu

_Static_assert(DGX_GE_TALK_ANSWERS >= 1 && DGX_GE_TALK_ANSWERS <= 255, "DGX_GE_TALK_ANSWERS: 1..255");

static inline uint16_t u16_at(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

static inline uint32_t u32_at(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* every part of the blob within it, the texts in order, their rows of numbers there */
static bool parts_ok(dgx_ge_dialog_t *d, const uint8_t *p, size_t size)
{
    const uint32_t roles = p[6], texts = u16_at(p + 8), rows = u16_at(p + 10), kind = u32_at(p + 16), kind_size = u32_at(p + 20);
    if (roles > DGX_GE_DIALOG_ROLES || kind > size || kind_size > size - kind || HEADER_BYTES + 6 * roles > kind) return false;
    uint32_t at = HEADER_BYTES + 6 * roles, last = 0;
    for (uint32_t i = 0; i < texts; ++i) {
        if (kind - at < 8 || p[at + 7] > DGX_GE_TALK_NUMBERS || kind - at < 8u + p[at + 7]) return false;
        const uint32_t phrase = (uint32_t)u16_at(p + at) << 16 | u16_at(p + at + 2);
        if (i && phrase <= last) return false;
        for (unsigned k = 0; k < p[at + 7]; ++k)
            if (p[at + 8 + k] >= rows) return false;
        last = phrase, at += 8u + p[at + 7];
    }
    if (kind - at < rows * (roles + 2)) return false;
    d->roles      = (uint8_t)roles;
    d->flags      = p[7];
    d->ui         = p + 12;
    d->start      = p[15];
    d->kinds      = p + HEADER_BYTES;
    d->names      = d->kinds + 2 * roles;
    d->faces      = d->names + 2 * roles;
    d->texts      = d->faces + 2 * roles;
    d->text_count = (uint16_t)texts;
    d->numbers    = p + at;
    d->kind       = p + kind;
    d->kind_size  = kind_size;
    return true;
}

bool dgx_ge_dialog_open(dgx_ge_dialog_t *d, const void *data, size_t size)
{
    memset(d, 0, sizeof(*d));
    const uint8_t *p = data;
    if (!p || size < 6 || u32_at(p) != DGX_GE_DIALOG_MAGIC) return false;
    if (u16_at(p + 4) < DGX_GE_DIALOG_VERSION) {
        ESP_LOGE("dgx-ge", "a dialog: made by an engine older than 0.9: pack it again");
        return false;
    }
    return u16_at(p + 4) == DGX_GE_DIALOG_VERSION && size >= HEADER_BYTES && parts_ok(d, p, size);
}

int dgx_ge_dialog_role_name(const dgx_ge_dialog_t *d, int role)
{
    if (role < 0 || role >= d->roles) return -1;
    const uint16_t n = u16_at(d->names + 2 * role);
    return n == 0xFFFF ? -1 : n;
}

int dgx_ge_dialog_role_face(const dgx_ge_dialog_t *d, int role)
{
    if (role < 0 || role >= d->roles) return -1;
    const uint16_t f = u16_at(d->faces + 2 * role);
    return f == 0xFFFF ? -1 : f;
}

#define FORMS_BYTES 201u /* the rule of forms: of the numbers 0..199, and of those below 0 */

bool dgx_ge_strings_open(dgx_ge_strings_t *s, const void *data, size_t size)
{
    memset(s, 0, sizeof(*s));
    const uint8_t *p = data;
    if (!p || size < 12 || u32_at(p) != DGX_GE_STRINGS_MAGIC || u16_at(p + 4) != 3 || 12u + 4u * u16_at(p + 6) > size) return false;
    const uint32_t rule = u32_at(p + 8);
    if (rule && (rule >= size || size - rule < FORMS_BYTES)) return false;
    s->base  = p;
    s->count = u16_at(p + 6);
    s->size  = size;
    s->rule  = rule ? p + rule : NULL;
    return true;
}

const char *dgx_ge_string(const dgx_ge_strings_t *s, int id)
{
    if (!s || id < 0 || id >= s->count) return "";
    const uint32_t at = u32_at(s->base + 12 + 4 * id);
    return at < s->size ? (const char *)s->base + at : "";
}

int dgx_ge_strings_form(const dgx_ge_strings_t *s, int n, int forms)
{
    const int form = s && s->rule ? s->rule[n < 0 ? 200 : n < 200 ? n : 100 + n % 100] : n != 1;
    return form >= forms ? forms - 1 : form;
}

const char *dgx_ge_strings_number(const dgx_ge_strings_t *s, int first, int forms, int n, char *out, size_t size)
{
    const int32_t one = n;
    return dgx_ge_strings_numbers(s, first, forms, &one, 1, out, size);
}

const char *dgx_ge_strings_numbers(const dgx_ge_strings_t *s, int first, int forms, const int32_t *n, int count, char *out, size_t size)
{
    if (!size) return out;
    const char *text = dgx_ge_string(s, first + (forms > 1 && count > 0 ? dgx_ge_strings_form(s, n[0], forms) : 0));
    size_t      o    = 0;
    int         k    = 0;
    for (const char *p = text; *p && o + 1 < size;) {
        const char *close = *p == '{' ? strchr(p, '}') : NULL;
        if (close) {
            /* {name}: the next number; {i} (the packer's, a translation in another order): the number of that place */
            const int at = p[1] >= '0' && p[1] <= '9' ? atoi(p + 1) : k++;
            char      digits[12]; /* -2147483648 */
            const int nd = count > 0 ? snprintf(digits, sizeof digits, "%" PRId32, n[at < count ? at : count - 1]) : 0;
            for (int i = 0; i < nd && o + 1 < size; ++i) out[o++] = digits[i];
            p = close + 1;
        } else {
            out[o++] = *p++;
        }
    }
    /* cut between letters, never inside one (UTF-8: a letter of several bytes whole or not at all) */
    size_t lead = o;
    while (lead > 0 && ((uint8_t)out[lead - 1] & 0xC0) == 0x80) --lead;
    if (lead > 0) {
        const uint8_t b    = (uint8_t)out[lead - 1];
        const size_t  need = b >= 0xF0 ? 4 : b >= 0xE0 ? 3 : b >= 0xC0 ? 2 : 1;
        if (o - (lead - 1) < need) o = lead - 1;
    }
    out[o] = 0;
    return out;
}

/* An answer shown: its string; its control (a kind, a field, NO_KIND none) and what that edits; the method it leads to. */
typedef struct {
    uint16_t       string, kind;
    uint8_t        param; /* the variable of the game, or the field */
    dgx_tcl_proc_t to;    /* none: its control changed, the choice stays */
} answer_t;

/* The answer at a place among those shown; false when there is none. */
static bool answer_shown(const dgx_ge_talk_t *t, int shown, answer_t *a)
{
    if (t->state != DGX_GE_TALK_CHOOSING || shown < 0 || shown >= t->shown) return false;
    *a = (answer_t){.string = t->answers[shown].string, .kind = t->answers[shown].kind, .param = t->answers[shown].param, .to = t->answers[shown].to};
    return true;
}

/* The talks whose scripts run now, the innermost first: one may begin, or tell on, another from its say. */
typedef struct running {
    const dgx_ge_talk_t  *talk;
    const struct running *outer;
} running_t;

static const running_t *running;

/* Is its script running, further down the calls that led here (from the say of the talk)? Then it is not to be moved on. */
static bool busy(const dgx_ge_talk_t *t)
{
    const running_t *r = running;
    while (r && r->talk != t) r = r->outer;
    return r != NULL;
}

/* The script of a dialog on, to its next line or choice, or its end: over too after an error, which the interpreter has told. */
static void run(dgx_ge_talk_t *t)
{
    int32_t paused = 0;
    t->self.anim   = &t->kind; /* the talk may lie elsewhere than it did */
    t->self.due_ms = t->world_ms;
    const running_t me = {.talk = t, .outer = running};
    running            = &me;
    const dgx_tcl_light_status_t done = dgx_ge_actor_tcl_talk(&t->self, t->say, t->ctx, &paused);
    running                           = me.outer;
    if (done != DGX_TCL_LIGHT_PAUSED) {
        t->state = DGX_GE_TALK_OVER;
        return;
    }
    if (paused == TCL_PAUSE_SAY) {
        ++t->at, t->state = DGX_GE_TALK_SAYING, t->seen = false, t->since_ms = t->now_ms;
        return;
    }
    t->state = DGX_GE_TALK_CHOOSING, t->shown = t->gathered, t->gathered = 0;
    t->wait_ms = t->silence_ms, t->silence_ms = 0;
    t->page    = dgx_tcl_light_proc(&t->self.steps.light);
    if (!t->again) ++t->at, t->pick = 0, ++t->choices, t->since_ms = t->now_ms; /* asked again, it is the step it was */
}

/* On in a method of the dialog, from its start. */
static void enter(dgx_ge_talk_t *t, dgx_tcl_proc_t method)
{
    t->acted = NULL;
    if (dgx_tcl_light_init(&t->self.steps.light, DGX_GE_ACTOR_CELLS) == DGX_TCL_OK &&
        dgx_tcl_light_enter(t->kind.tcl, &t->self.steps.light, t->kind.cls, method) == DGX_TCL_OK)
        run(t);
    else t->state = DGX_GE_TALK_OVER;
}

/* The method of the page of settings run again after a change: its answers as they are now, the one picked still picked while it is there. */
static void again(dgx_ge_talk_t *t)
{
    answer_t   was, now;
    const bool picked = answer_shown(t, t->pick, &was);
    t->again = true, t->gathered = 0, t->silence_ms = 0;
    enter(t, t->page);
    if (t->again && t->state == DGX_GE_TALK_CHOOSING) {
        int i = 0;
        while (picked && answer_shown(t, i, &now) && (now.string != was.string || now.kind != was.kind || now.param != was.param || now.to.id != was.to.id)) ++i;
        if (i < t->shown) t->pick = (uint8_t)i;
        else if (t->pick >= t->shown) t->pick = (uint8_t)(t->shown - 1);
    }
    t->again = false;
}

/* A talk begins: the kind of the dialog in its scripts, an actor of it, its method start. */
static void start(dgx_ge_talk_t *t)
{
    const dgx_ge_dialog_t  *d = t->dialog;
    const dgx_ge_scripts_t *s = d->scripts;
    t->state                  = DGX_GE_TALK_OVER;
    if (!s || !s->tcl) {
        ESP_LOGE("dgx-ge", "a dialog without its scripts: set dialog.scripts, open, before a talk begins");
        return;
    }
    if (!dgx_ge_anim_open_tcl(&t->kind, s->tcl, &s->unit, d->kind, d->kind_size)) return; /* the log told why */
    if (d->start >= t->kind.scripts) {
        ESP_LOGE("dgx-ge", "a dialog begins with script %d, it has %d", d->start, t->kind.scripts);
        return;
    }
    dgx_ge_actor_start(&t->self, &t->kind, d->start, 0, 0, t->world_ms);
    enter(t, dgx_ge_anim_method(&t->kind, d->start));
}

void dgx_ge_talk_start(dgx_ge_talk_t *t, const dgx_ge_dialog_t *dialog, const dgx_ge_cast_t *cast, uint16_t style, uint32_t now_ms,
                       uint32_t world_ms, dgx_ge_anim_say_fn say, void *ctx)
{
    if (busy(t)) {
        ESP_LOGE("dgx-ge", "a talk begun anew from inside its own say: it goes on as it was; begin it once the call that moved it on is back, or take another dgx_ge_talk_t");
        return;
    }
    memset(t, 0, sizeof(*t));
    t->dialog = dialog;
    for (int i = 0; i < dialog->roles && i < DGX_GE_DIALOG_ROLES; ++i) t->actors[i] = cast && cast->roles ? cast->roles[i] : NULL;
    if (cast) t->game = cast->game, t->kinds = cast->kinds, t->fields = cast->fields, t->field_count = cast->fields ? cast->field_count : 0;
    t->style    = style;
    t->now_ms   = now_ms;
    t->world_ms = world_ms; /* before the first steps: a tell before the first line lands in the world too */
    t->say      = say;
    t->ctx      = ctx;
    start(t);
}

/* The value a control of an answer edits: a variable of the game; NULL none such. */
static int32_t *control_value(const answer_t *a)
{
    return dgx_ge_game_vars && a->param < dgx_ge_game_vars->count ? &dgx_ge_game_vars->values[a->param] : NULL;
}

/* The kind of the control of an answer; NULL none (or a field). */
static const dgx_ge_anim_t *control_kind(const dgx_ge_talk_t *t, const answer_t *a)
{
    return a->kind != NO_KIND && a->kind != DGX_GE_DIALOG_FIELD && t->kinds ? dgx_ge_kind(t->kinds, a->kind) : NULL;
}

/* The actor of a control for the moment: script 0, the value it shows, now; false when it has none. */
static bool control_actor(const dgx_ge_talk_t *t, const answer_t *a, dgx_ge_actor_t *c)
{
    const dgx_ge_anim_t *anim  = control_kind(t, a);
    const int32_t       *value = control_value(a);
    if (!anim || !value) return false;
    dgx_ge_actor_start(c, anim, 0, 0, 0, t->now_ms);
    c->params[0] = *value;
    dgx_ge_actor_rehearse(c, t->now_ms);
    return true;
}

/* An event of the interface told the control of an answer (the event of the pack: activate, more, less); its value given back. */
static void tell_control(dgx_ge_talk_t *t, const answer_t *a, int which)
{
    dgx_ge_actor_t c;
    const uint8_t  event = t->dialog->ui[which];
    if (event == 0xFF || !control_actor(t, a, &c)) return;
    dgx_ge_actor_rehearse_event(&c, event, t->now_ms);
    dgx_ge_actor_rehearse(&c, t->now_ms);
    int32_t *value = control_value(a);
    if (*value == c.params[0]) return;
    *value = c.params[0], ++t->changes;
    again(t);
}

void dgx_ge_talk_event(dgx_ge_talk_t *t, dgx_ge_ui_t event, uint32_t now_ms, uint32_t world_ms)
{
    if (busy(t)) return;
    t->now_ms = now_ms, t->world_ms = world_ms;
    if (t->editing) return; /* a field edited: the one showing it says when it is done */
    if (t->state == DGX_GE_TALK_SAYING) {
        if (event == DGX_GE_UI_ACTIVATE || event == DGX_GE_UI_NEXT) run(t);
    } else if (t->state == DGX_GE_TALK_CHOOSING) {
        answer_t a;
        if (!answer_shown(t, t->pick, &a)) return;
        const bool field = a.kind == DGX_GE_DIALOG_FIELD, control = a.kind != NO_KIND && !field;
        /* a field: activate edits it (a field the game did not give stays as it is) */
        if (field) {
            if (event == DGX_GE_UI_ACTIVATE && dgx_ge_talk_field(t, t->pick)) {
                t->editing = true;
                return;
            }
            if (event == DGX_GE_UI_ACTIVATE) return;
        }
        /* more, less: the control's; without one they move the choice */
        if (control && (event == DGX_GE_UI_MORE || event == DGX_GE_UI_LESS)) {
            tell_control(t, &a, event == DGX_GE_UI_MORE ? 1 : 2);
            return;
        }
        if ((event == DGX_GE_UI_NEXT || event == DGX_GE_UI_MORE) && t->pick + 1 < t->shown) ++t->pick;
        if ((event == DGX_GE_UI_PREV || event == DGX_GE_UI_LESS) && t->pick > 0) --t->pick;
        if (event == DGX_GE_UI_ACTIVATE) {
            if (control) tell_control(t, &a, 0);
            else enter(t, a.to);
        }
    }
}

const dgx_ge_field_t *dgx_ge_talk_field(const dgx_ge_talk_t *t, int shown)
{
    answer_t a;
    if (!answer_shown(t, shown, &a) || a.kind != DGX_GE_DIALOG_FIELD || !t->fields || a.param >= t->field_count) return NULL;
    const dgx_ge_field_t *f = &t->fields[a.param];
    return f->text && f->size ? f : NULL;
}

void dgx_ge_talk_field_done(dgx_ge_talk_t *t, bool changed, uint32_t now_ms, uint32_t world_ms)
{
    if (!t->editing || busy(t)) return;
    t->now_ms = now_ms, t->world_ms = world_ms;
    t->editing = false, t->since_ms = t->now_ms; /* a choice with a time: its time from now, not from before the editing */
    if (changed) ++t->changes;
    if (changed) again(t); /* a question of the game may be about it */
}

bool dgx_ge_talk_pauses(const dgx_ge_talk_t *t)
{
    return t->state != DGX_GE_TALK_OVER && t->dialog && (t->dialog->flags & DGX_GE_DIALOG_PAUSE);
}

void dgx_ge_talk_play(dgx_ge_talk_t *t, uint32_t now_ms, uint32_t world_ms, bool seen)
{
    if (busy(t)) return;
    t->now_ms = now_ms, t->world_ms = world_ms;
    if (!t->wait_ms || t->editing) return; /* a field edited: a choice with a time waits for it */
    if (t->state == DGX_GE_TALK_SAYING) {
        if (seen && !t->seen) t->seen = true, t->seen_ms = now_ms;
        if (t->seen && (int32_t)(now_ms - t->seen_ms) >= t->wait_ms) run(t);
    } else if (t->state == DGX_GE_TALK_CHOOSING && (int32_t)(now_ms - t->since_ms) >= t->wait_ms) {
        enter(t, t->silent); /* unanswered: where silence leads */
    }
}

bool dgx_ge_talk_answer(const dgx_ge_talk_t *t, int shown, uint16_t *string)
{
    answer_t a;
    if (!answer_shown(t, shown, &a)) return false;
    *string = a.string;
    return true;
}

bool dgx_ge_talk_control(const dgx_ge_talk_t *t, int shown, int *image)
{
    dgx_ge_actor_t c;
    answer_t       a;
    if (!answer_shown(t, shown, &a) || !control_actor(t, &a, &c)) return false;
    *image = c.image;
    return true;
}

bool dgx_ge_talk_control_range(const dgx_ge_talk_t *t, int shown, int *value, int *least, int *most, int *step)
{
    answer_t             a;
    const dgx_ge_anim_t *anim = answer_shown(t, shown, &a) ? control_kind(t, &a) : NULL;
    const int32_t       *now  = anim ? control_value(&a) : NULL;
    if (!now || anim->params < 4) return false;
    *value = *now;
    *least = dgx_ge_anim_initial(anim, 1), *most = dgx_ge_anim_initial(anim, 2), *step = dgx_ge_anim_initial(anim, 3);
    return *most > *least && *step > 0;
}
