#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"

#include "dgx_ge_anim.h"
#include "dgx_ge_expr.h"
#include "dgx_ge_mask.h"
#include "dgx_ge_pockets.h"
#include "dgx_ge_step.h"
#if DGX_GE_TCL
#include "dgx_ge_script.h"
/* Is it a kind of Tcl? In a build without the machine of .anim there is no other, and what follows for one of code goes out of the program. */
#if DGX_GE_ANIM
#define IS_TCL(kind) ((kind)->is_tcl)
#else
#define IS_TCL(kind) true
#endif
#endif

#if DGX_GE_ANIM
/*
 * The steps of the code, a byte and what follows it, numbers little-endian:
 *
 *   FRAME     image u16, ms u16                 show a picture for a time
 *   FRAME_AT  image u16, ms u16, dx s8, dy s8   the same, the picture moved from the actor
 *   DX        s8                                move forward (back when negative)
 *   DY        s8                                move down (of its axes: everything said in them turns as the actor faces)
 *   FLIP                                        turn round
 *   ROTATE    u8                                turned by quarter turns clockwise (bits 0-1), to so many (bit 2) or by so many
 *   ROTATE_X  u8, expr                          as ROTATE (bit 2), the degrees worked out now, to the nearest multiple of 90
 *   TINT      layer u8, rgb expr, amount expr    a tint of the frame, for the game (DGX_GE_ANIM_TINT)
 *   SET       param u8, value s16               a param given a value
 *   VELOCITY  vx s16, vy s16                    pixels a second, x forward
 *   ACCEL     ax s16, ay s16                    pixels a second a second, x forward
 *   GOTO      offset u16                        go on there, in the same script
 *   SCRIPT    u8                                go on with that script from its start
 *   BRANCH                                      a transition waiting for it may be taken here
 *   HOLD                                        stay on the last frame
 *   SIGNAL    u8                                tell the game
 *   SOUND     u8                                a sound
 *   MASKS     u16                               the masks of collisions that are active now
 *   ADD       param u8, delta s16               a param changed, stopping at the ends of 16 bits
 *   PATH      x expr, y expr                    the place by a formula of t, seconds from now: x forward, y down
 *   VELOCITY_X, ACCEL_X  x expr, y expr         as VELOCITY, ACCEL, worked out now
 *   SET_X, ADD_X  param u8, expr                as SET, ADD, worked out now
 *   SET_VAR, ADD_VAR  variable u8, expr         a variable of the game (dgx_ge_game_vars) given the value, changed by it
 *   CONTACT   on u8, event u8 (0xFF none)        look for contacts with the terrain (1) or not (0); the event is sent at one
 *   CARRY     point u8, picture u16 (0xFFFF none)  what is held at a point from now
 *   RELEASE   point u8, vx expr, vy expr        let go what is held there, at that velocity (x forward)
 *   TELL      whom u8 (0 the holder), event u8  an event for another, through the game (a pot drunk tells the one drinking)
 *   SHOOT     point u8, kind u16, vx expr, vy expr  a shot of a kind from a point, at that velocity (x forward)
 *   STOW      point u8                          what is held there put into the pockets
 *   DRAW      point u8, kind u16                one of a kind out of the pockets into the hand there
 *   GOTO_IF   script u8 (0 a label), offset u16, expr  go there when the expression is not 0 (a script: its number in the offset)
 *   KEEP                                        the world keeps the actor as it is in this script (until it enters another)
 *   FRAME_X   ms u16, image expr                as FRAME, the picture worked out now (so many lying: amount)
 *   CONTACT_MASK  mask u8, from u8 (DGX_GE_TOUCH_* bits, 32 front, 64 back; 0: watched no more), reach u8, on u8, off u8 (0xFF none)
 *                                               a mask watched for touching anything solid on those sides: the events at the moments
 *   CONTACT_FIRST as CONTACT_MASK, then first u8: begun with nothing within so many points on those sides, the off event at once
 *   FRAME_MS  dx s8, dy s8, image expr, ms expr  as FRAME_AT, the picture and then its time worked out as the frame begins
 *                                               (a time from a param: a step of a speed); the time below 1: 1, above 65535: 65535
 *   HITS      count u8, then each: mask u8, on u16, damage s16, event u8, recoil u8 (0xFF none)
 *                                               what masks do when they meet others, until the next MASKS or HITS
 *
 * The keys rules of a script (keys of the language, dgx_ge_actor_control), in the code after the scripts: lines, each
 *
 *   K_LINE    skip u16, expr (length 0: always)  a line: its condition, then so many bytes of what it does
 *   K_EVENT   event u8                           an event to the actor, at now
 *   K_USE     keys u32                           these buttons used (DGX_GE_KEY_*; bit 30 the arrow forward, 31 back)
 *   K_SIGNAL  u8                                 tell the game, at now
 *   K_STOP                                       no line after this one
 *
 * and K_END after the last line.
 *
 * An expression: its length u8, then steps for a stack of floats: NUM f32,
 * PARAM u8 (a param of the actor), T (the time of the path), VX VY (its
 * velocity now, points a second), the operators
 * + - * / and NEG, and MIN MAX ABS SIN COS SQRT EXP.
 */
enum {
    OP_FRAME = 1,
    OP_FRAME_AT,
    OP_DX,
    OP_DY,
    OP_FLIP,
    OP_SET,
    OP_VELOCITY,
    OP_ACCEL,
    OP_GOTO,
    OP_SCRIPT,
    OP_BRANCH,
    OP_HOLD,
    OP_SIGNAL,
    OP_SOUND,
    OP_MASKS,
    OP_ADD,
    OP_PATH,
    OP_VELOCITY_X,
    OP_ACCEL_X,
    OP_SET_X,
    OP_ADD_X,
    OP_CONTACT,
    OP_HITS,
    OP_CARRY,
    OP_RELEASE,
    OP_TELL,
    OP_SHOOT,
    OP_STOW,
    OP_DRAW,
    OP_GOTO_IF,
    OP_KEEP,
    OP_FRAME_X,
    OP_TIMER,
    OP_CELL,  /* event u8, cell expr, value expr: a cell of the map told an event */
    OP_PRESS, /* cell expr: a button of the map pressed */
    OP_CLEAR, /* cell expr: what lies in a cell of the map gone */
    OP_APPEAR, /* kind u16, event u8, left u8, x expr, y expr: an actor of a kind comes where the player is */
    OP_VANISH, /* the actor is gone from the game */
    OP_CONTACT_MASK,
    OP_SENSE, /* flags u8 (1: cells, 2: seen, 4: the radius an expr after where), kind u16, radius u16, where expr (length 0: none), params of d, dx, dy u8 (0xFF none), copies u8, then each
                 param u8, expr: the nearest one a query asks for */
    OP_STEER, /* way u8 (STEER_*), the param of the angle u8 (wander; 0xFF none), count u8, then so many exprs: the velocity steered */
    OP_APPEAR_WITH, /* as OP_APPEAR, then count u8 and so many param u8 (of the kind appearing), expr: given to it */
    OP_CONTACT_FIRST, /* as OP_CONTACT_MASK, then first u8 */
    OP_FRAME_MS,
    OP_MUSIC,         /* music u8 (255 stop), fade u16 ms: a music of the pack for the game to play */
    OP_MUSIC_LEVEL,   /* percent u8, u16 ms: the music's level by design */
    OP_SET_VAR,       /* variable u8, expr: a variable of the game given a value */
    OP_ADD_VAR,       /* variable u8, expr: changed by so much */
    OP_ROTATE,
    OP_ROTATE_X,
    OP_TINT,
};

/* The keys rules (dgx_ge_actor_control). */
enum { K_END, K_LINE, K_EVENT, K_USE, K_SIGNAL, K_STOP };
#endif
/* The arrow forward and back among the buttons used, of either machine. */
#define USE_FWD  (1u << 30)
#define USE_BACK (1u << 31)

/* The numbers of the step being said (tell cell, press, clear, appear): read by the game in its say, through dgx_ge_anim_said. */
static int32_t said_args[4];

/*
 * The params the appear being said gives, for dgx_ge_anim_said_params: of a step of the code, where they are in it, how
 * many, who works them out; of a command of Tcl, its call and its words, a name and a value each. All 0 for one that
 * gives none, and outside a say of an appear. A step of another actor made inside that say may say an appear of its
 * own, so each appear puts back what it found (appear_with).
 */
typedef struct {
#if DGX_GE_ANIM
    const uint8_t        *code;
    int                   count;
    const dgx_ge_actor_t *by;
#endif
#if DGX_GE_TCL
    dgx_tcl_call_t       *call;
    dgx_tcl_list_t        words;
#endif
} with_t;
static with_t said_with;

/* These are the params given from now; those given till now, to be put back after the say. */
static with_t appear_with(with_t with)
{
    const with_t was = said_with;
    said_with        = with;
    return was;
}

static float eval(const dgx_ge_actor_t *a, const uint8_t *p, float t);

/* The value of an expression as a param: rounded, within 32 bits (beyond, the nearest limit; not a number: 0). */
static int32_t param_of(float v)
{
    return v != v ? 0 : v >= 2147483648.0f ? INT32_MAX : v <= -2147483648.0f ? INT32_MIN : (int32_t)lroundf(v);
}

/* Degrees clockwise as quarter turns 0..3: to the nearest multiple of 90, a half away from zero, then round the circle (not a number: 0). */
static unsigned quarters_of(float degrees)
{
    const float q = fmodf(roundf(degrees / 90.0f), 4.0f); /* -3..3; of one not a number, or endless: not a number */
    return q != q ? 0u : (unsigned)((int)q + 4) & 3u;
}

void dgx_ge_actor_set_rotation(dgx_ge_actor_t *a, int degrees)
{
    /* as quarters_of, in whole numbers: exact however large */
    const long long d = degrees, q = d >= 0 ? (d + 45) / 90 : -((-d + 45) / 90);
    a->turn           = (uint8_t)((q % 4 + 4) % 4);
}

/* The numbers of a tint as it is said: a color within 0..0xFFFFFF and how much of it within 0..255, the nearest limit beyond them (not a number: 0). */
static void tint_numbers(int32_t said[4], float rgb, float amount)
{
    said[0] = rgb != rgb || rgb < 0 ? 0 : rgb > 16777215.0f ? 0xFFFFFF : (int32_t)lroundf(rgb);
    said[1] = amount != amount || amount < 0 ? 0 : amount > 255.0f ? 255 : (int32_t)lroundf(amount);
}

/* The numbers of an appear as it is said: the place in whole points, the kind, whether it faces left. */
static void appear_numbers(int32_t said[4], float x, float y, uint16_t kind, uint8_t left)
{
    said[0] = (int32_t)lroundf(x), said[1] = (int32_t)lroundf(y);
    said[2] = kind, said[3] = left;
}

/* A param given to the one appearing: its own and that it entered its script with. */
static void give_param(dgx_ge_actor_t *child, int i, int32_t v)
{
    child->params[i] = child->entered_params[i] = v;
}

#if DGX_GE_TCL
int dgx_ge_anim_param_named(const dgx_ge_anim_t *kind, dgx_tcl_str_t name)
{
    const char *of = kind->param_names;
    for (int i = 0; of && i < kind->params; ++i, of += strlen(of) + 1)
        if (strlen(of) == name.len && !memcmp(of, name.text, name.len)) return i;
    return -1;
}

/* The params an appear -with of Tcl gives, by the names of the kind appearing; one it has not is passed by, the log told once. */
static int give_words(dgx_ge_actor_t *child)
{
    int n = 0;
    for (size_t k = 0; k + 1 < dgx_tcl_list_count(said_with.words); k += 2) {
        dgx_tcl_str_t name;
        int32_t       v;
        if (dgx_tcl_value_str(said_with.call, dgx_tcl_list_item(said_with.words, k), &name) != DGX_TCL_OK ||
            dgx_tcl_list_int(said_with.call, said_with.words, k + 1, &v) != DGX_TCL_OK)
            continue; /* the command has read them all before its say */
        const int i = dgx_ge_anim_param_named(child->anim, name);
        if (i < 0) {
            static bool told;
            if (!told) ESP_LOGE("dgx-ge", "appear -with: %s is no param of kind %d; it is not given", name.text, child->anim->id);
            told = true;
            continue;
        }
        give_param(child, i, v);
        ++n;
    }
    return n;
}
#endif

int dgx_ge_anim_said_params(dgx_ge_actor_t *child)
{
    if (!child || !child->anim) return 0;
#if DGX_GE_TCL
    if (said_with.call) return give_words(child);
#endif
    int n = 0;
#if DGX_GE_ANIM
    const uint8_t *p = said_with.code;
    for (int k = 0; k < said_with.count; ++k, p += 2 + p[1]) {
        if (p[0] >= child->anim->params) continue;
        give_param(child, p[0], param_of(eval(said_with.by, p + 1, 0)));
        ++n;
    }
#endif
    return n;
}

int32_t dgx_ge_anim_said(int i)
{
    return i >= 0 && i < 4 ? said_args[i] : 0;
}

bool dgx_ge_anim_said_sound(const fm_synth_output_t *out, dgx_ge_anim_say_t what, uint8_t value)
{
    if (what == DGX_GE_ANIM_SOUND) fm_synth_output_play(out, value);
    else if (what == DGX_GE_ANIM_MUSIC) fm_synth_output_music(out, value, (uint32_t)said_args[0]);
    else if (what == DGX_GE_ANIM_MUSIC_LEVEL) fm_synth_output_music_level(out, value, (uint32_t)said_args[0]);
    else return false;
    return true;
}

#if DGX_GE_ANIM
#define HIT_BYTES 7u
#endif
#define HEADER_BYTES 20u
#if DGX_GE_TCL
#define TCL_HEADER_BYTES 28u
#endif
/* steps made without a frame before a script is taken for one that never shows one */
#define MAX_STEPS_WITHOUT_FRAME 256
#if DGX_GE_TCL
/* the steps of Tcl a light context of an actor runs before a frame: past them it is taken for one that never shows one */
#ifndef DGX_GE_TCL_STEPS
#define DGX_GE_TCL_STEPS 4096
#endif
/* the steps of Tcl of one method the engine calls (a formula of a path, the rules of keys of a tick): past them it ends as by an error */
#ifndef DGX_GE_TCL_CALL_STEPS
#define DGX_GE_TCL_CALL_STEPS 1024
#endif
#endif

static inline uint16_t u16_at(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

static inline uint32_t u32_at(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/*
 * The rules of a machine: of 12 by script, then event; of 13 and 14 by event, then source (a script, then the groups); each
 * once (looked for by halves), to a script there is, from a script or a group there is, to be taken at a moment there is
 */
static bool rules_ok(const uint8_t *matrix, uint32_t rules, unsigned version, uint32_t scripts, uint32_t events, uint32_t groups)
{
    if (!scripts || scripts > 255) return false;
    for (uint32_t i = 0; i < rules; ++i) {
        const uint8_t *r = matrix + 4 * i;
        if (version >= 13) {
            const bool     group  = r[3] & DGX_GE_ANIM_RULE_GROUP;
            const unsigned key    = (unsigned)r[0] << 9 | (unsigned)(r[3] >> 7) << 8 | r[1], when = r[3] & (uint8_t)~DGX_GE_ANIM_RULE_GROUP;
            const unsigned before = i ? (unsigned)r[-4] << 9 | (unsigned)(r[-1] >> 7) << 8 | r[-3] : 0;
            if (r[0] >= events || (!group && r[1] >= scripts) || (group && r[1] >= groups) || r[2] == 0 || r[2] > scripts ||
                when > DGX_GE_WHEN_END || (i && before >= key))
                return false;
        } else if (r[0] >= scripts || r[2] == 0 || r[2] > scripts || r[3] > DGX_GE_WHEN_END ||
                   (i && (r[-4] > r[0] || (r[-4] == r[0] && r[-3] >= r[1]))))
            return false;
    }
    return true;
}

bool dgx_ge_anim_open(dgx_ge_anim_t *anim, const void *data, size_t size)
{
    memset(anim, 0, sizeof(*anim));
    const uint8_t *p = data;
    const unsigned version = p && size >= HEADER_BYTES ? u16_at(p + 4) : 0;
    if (version == DGX_GE_ANIM_TCL_VERSION && u32_at(p) == DGX_GE_ANIM_MAGIC) {
        static bool told;
        if (!told) ESP_LOGE("dgx-ge", "a kind of Tcl: open it with its scripts");
        told = true;
        return false;
    }
    if (!p || size < HEADER_BYTES || u32_at(p) != DGX_GE_ANIM_MAGIC || version < 11 || version > DGX_GE_ANIM_VERSION) return false;
#if !DGX_GE_ANIM
    static bool told;
    if (!told) ESP_LOGE("dgx-ge", "a kind of .anim: this build has no machine for it (CONFIG_DGX_GE_ANIM)");
    told = true;
    return false;
#else
    /*
     * version 13: the code's size u16 and the rules u16, as written, then the groups they name; 12: the same header,
     * the rules a cell each; 11: the code's size u32, a matrix of every cell
     */
    const bool     sparse  = version >= 12;
    const uint32_t scripts = u16_at(p + 6), events = u16_at(p + 8), params = u16_at(p + 10);
    const uint32_t code_size = sparse ? u16_at(p + 12) : u32_at(p + 12), rules = sparse ? u16_at(p + 14) : 0;
    const uint32_t head = HEADER_BYTES + 2 * scripts + 2 * params, group_bytes = (scripts + 7) / 8;
    if (!scripts || scripts > 255 || params > DGX_GE_ANIM_PARAMS || (uint64_t)head + (sparse ? 4ull * rules : 0) > size) return false;
    /* the groups of version 13 lie after its rules: as many as one more than the highest a rule names */
    uint32_t groups = 0;
    for (uint32_t i = 0; version >= 13 && i < rules; ++i) {
        const uint8_t *r = p + head + 4 * i;
        if ((r[3] & DGX_GE_ANIM_RULE_GROUP) && r[1] + 1u > groups) groups = r[1] + 1u;
    }
    const uint64_t matrix = sparse ? 4ull * rules + (uint64_t)groups * group_bytes : 2ull * scripts * events;
    const uint64_t need   = head + matrix + code_size;
    if (need > size) return false;
    anim->base      = p;
    anim->scripts   = (uint16_t)scripts;
    anim->events    = (uint16_t)events;
    anim->params    = (uint16_t)params;
    anim->id        = 0xFFFF;
    anim->pockets   = p[16];
    anim->stack     = p[17] ? p[17] : 1;
    anim->code_size = code_size;
    anim->table     = p + HEADER_BYTES;
    anim->initial   = anim->table + 2 * scripts;
    anim->matrix    = anim->initial + 2 * params;
    anim->rules     = (uint16_t)rules;
    anim->sparse    = sparse;
    anim->version   = (uint8_t)version;
    anim->code      = anim->matrix + matrix;
    if (version >= 13) {
        anim->groups      = groups ? anim->matrix + 4 * rules : NULL;
        anim->group_count = (uint16_t)groups;
        anim->group_bytes = (uint8_t)group_bytes;
    }
    if (!rules_ok(anim->matrix, rules, version, scripts, events, groups)) return memset(anim, 0, sizeof(*anim)), false;
    if (size > need) anim->tables = anim->code + code_size, anim->tables_size = (uint32_t)(size - need);
    for (uint32_t i = 0; i < scripts; ++i)
        if (u16_at(anim->table + 2 * i) >= code_size) return memset(anim, 0, sizeof(*anim)), false;
    const uint32_t keys = u16_at(p + 18);
    if (keys) {
        /* the table of the keys rules, a u16 a script, inside the code, and every block it names */
        if (keys - 1 + 2ull * scripts > code_size) return memset(anim, 0, sizeof(*anim)), false;
        anim->keys = anim->code + keys - 1;
        for (uint32_t i = 0; i < scripts; ++i)
            if (u16_at(anim->keys + 2 * i) > code_size) return memset(anim, 0, sizeof(*anim)), false;
        /* the code going on past the table: where the take rules lie, each of them inside the code */
        const uint32_t past = keys - 1 + 2 * scripts;
        const uint32_t takes = past + 2 <= code_size ? u16_at(anim->code + past) : 0;
        if (takes) {
            if (takes > code_size || takes - 1 + 1u + 6u * anim->code[takes - 1] > code_size) return memset(anim, 0, sizeof(*anim)), false;
            anim->takes = anim->code + takes - 1;
        }
    }
    return true;
#endif
}

#if DGX_GE_TCL
/* The blob of a kind of Tcl refused, the log told why. */
#define REFUSE(...)                                       \
    do {                                                  \
        ESP_LOGE("dgx-ge", "a kind of Tcl: " __VA_ARGS__); \
        return false;                                     \
    } while (0)

/* The take rules of a kind of Tcl: each by an event of the pack, in a way there is; the log told of one that is not. */
static bool takes_ok(const uint8_t *takes, uint32_t count, uint32_t events)
{
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *t = takes + 6 * i;
        if (t[0] >= events || t[1] == DGX_GE_TAKE_NONE || t[1] > DGX_GE_TAKE_SEARCH) REFUSE("take rule %u names an event or a way of taking there is not", (unsigned)i);
    }
    return true;
}

/*
 * A table of a kind of Tcl, a number a script: each is that of a procedure of its module, or with plus 1, in the table of
 * the rules of keys, that + 1, and 0 none; the log told of one that is not.
 */
static bool methods_ok(const dgx_ge_anim_t *kind, const uint8_t *numbers, unsigned plus)
{
    for (int i = 0; i < kind->scripts; ++i) {
        const unsigned n = u16_at(numbers + 2 * i);
        if (n >= plus && !dgx_tcl_proc_at(kind->tcl, kind->unit, n - plus).id)
            REFUSE("script %d: method %u%s is not in the module", i, n - plus, plus ? " of its rules of keys" : "");
    }
    return true;
}

bool dgx_ge_anim_open_tcl(dgx_ge_anim_t *kind, struct dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const void *data, size_t size)
{
    memset(kind, 0, sizeof *kind);
    const uint8_t *p = data;
    if (!p) REFUSE("there is no blob");
    if (size < TCL_HEADER_BYTES) REFUSE("it is cut: %u bytes, its header is %u", (unsigned)size, TCL_HEADER_BYTES);
    if (u32_at(p) != DGX_GE_ANIM_MAGIC) REFUSE("this is no blob of a kind");
    if (u16_at(p + 4) != DGX_GE_ANIM_TCL_VERSION) REFUSE("a blob of version %u, not %u", u16_at(p + 4), DGX_GE_ANIM_TCL_VERSION);
    /* every method is a procedure: a module that gives not even the first is none this interpreter has loaded, or one of no methods */
    if (!tcl || !unit || !dgx_tcl_proc_at(tcl, unit, 0).id) REFUSE("the module of its methods is not loaded, or has no methods");
    const uint32_t scripts = u16_at(p + 6), events = u16_at(p + 8), params = u16_at(p + 10), rules = u16_at(p + 12), groups = u16_at(p + 14);
    const uint32_t event_names = u16_at(p + 20), takes = u16_at(p + 22), keys = p[24], group_bytes = (scripts + 7) / 8;
    if (!scripts || scripts > 255) REFUSE("%u scripts, not within 1..255", (unsigned)scripts);
    if (params > DGX_GE_ANIM_PARAMS) REFUSE("%u params, an actor holds %d (DGX_GE_ANIM_PARAMS)", (unsigned)params, DGX_GE_ANIM_PARAMS);
    if (keys > 1) REFUSE("its header is wrong: %u for whether it has rules of keys", (unsigned)keys);

    /* where each part begins, after the one before */
    const uint32_t at_keys = TCL_HEADER_BYTES + 2 * scripts, at_initial = at_keys + 2 * scripts * keys, at_rules = at_initial + 4 * params;
    const uint32_t at_groups = at_rules + 4 * rules, at_events = at_groups + groups * group_bytes, at_takes = at_events + event_names;
    const uint32_t at_names = at_takes + 6 * takes;
    if (at_names > size) REFUSE("it is cut: %u bytes, its parts take %u and the names of its params", (unsigned)size, (unsigned)at_names);
    const uint8_t *name = p + at_names;
    for (uint32_t i = 0; i < params; ++i) {
        const uint8_t *end = memchr(name, 0, size - (size_t)(name - p));
        if (!end) REFUSE("it is cut: the name of param %u has no end", (unsigned)i);
        name = end + 1;
    }

    const dgx_ge_anim_t open = {.base        = p,
                                .scripts     = (uint16_t)scripts,
                                .events      = (uint16_t)events,
                                .params      = (uint16_t)params,
                                .rules       = (uint16_t)rules,
                                .sparse      = true,
                                .version     = DGX_GE_ANIM_TCL_VERSION,
                                .group_bytes = (uint8_t)group_bytes,
                                .group_count = (uint16_t)groups,
                                .groups      = groups ? p + at_groups : NULL,
                                .id          = 0xFFFF,
                                .pockets     = p[16],
                                .stack       = p[17] ? p[17] : 1,
                                .matrix      = p + at_rules,
                                .takes       = takes ? p + at_takes : NULL,
                                .is_tcl      = true,
                                .tcl         = tcl,
                                .unit        = unit,
                                .cls         = dgx_tcl_class_at(tcl, unit, u16_at(p + 18)),
                                .methods     = p + TCL_HEADER_BYTES,
                                .key_methods = keys ? p + at_keys : NULL,
                                .initial32   = p + at_initial,
                                .param_names = params ? (const char *)p + at_names : NULL,
                                .event_of    = event_names ? p + at_events : NULL,
                                .event_names = (uint16_t)event_names,
                                .take_count  = (uint16_t)takes};
    if (!open.cls.id) REFUSE("class %u is not in the module", u16_at(p + 18));
    if (!methods_ok(&open, open.methods, 0) || (keys && !methods_ok(&open, open.key_methods, 1))) return false;
    if (!rules_ok(open.matrix, rules, DGX_GE_ANIM_TCL_VERSION, scripts, events, groups))
        REFUSE("a rule names a script, an event, a group or a time there is not, or is out of order");
    if (!takes_ok(p + at_takes, takes, events)) return false;
    for (uint32_t i = 0; i < event_names; ++i)
        if (p[at_events + i] >= events) REFUSE("its event %u is %u of the pack, which has %u", (unsigned)i, p[at_events + i], (unsigned)events);
    *kind = open;
    return true;
}
#undef REFUSE

DGX_GE_STEP dgx_tcl_proc_t dgx_ge_anim_method(const dgx_ge_anim_t *kind, int script)
{
    return dgx_tcl_proc_at(kind->tcl, kind->unit, u16_at(kind->methods + 2 * script));
}
#endif

static int count_of(const dgx_ge_actor_t *a, unsigned kind)
{
    if (kind == 0xFFFF) return a->amount;
    return a->pockets ? dgx_ge_pockets_count(a->pockets, (int)kind) : 0;
}

/* What an expression of an actor reads: its params, its velocity now (of its axes, x forward, as it is written), the time of its path, its pockets. */
static dgx_ge_expr_ctx_t ctx_of(const dgx_ge_actor_t *a, float t)
{
    float vx = (float)a->vx / 256.0f, vy = (float)a->vy / 256.0f;
    dgx_ge_orient_apply_f(dgx_ge_orient_inverse(dgx_ge_actor_orient(a)), &vx, &vy);
    return (dgx_ge_expr_ctx_t){.params      = a->params,
                               .param_count = a->anim->params,
                               .tables      = a->anim->tables,
                               .tables_size = a->anim->tables_size,
                               .t           = t,
                               .vx          = vx,
                               .vy          = vy,
                               .x           = (float)dgx_ge_actor_x(a),
                               .y           = (float)dgx_ge_actor_y(a),
                               .now_ms      = a->due_ms,
                               .count       = count_of,
                               .who         = a};
}

/* The value of an expression of an actor at the time t of its path. */
static float eval(const dgx_ge_actor_t *a, const uint8_t *p, float t)
{
    const dgx_ge_expr_ctx_t c = ctx_of(a, t);
    return dgx_ge_expr_eval(p, &c);
}

float dgx_ge_actor_eval(const dgx_ge_actor_t *actor, const uint8_t *expr)
{
    return eval(actor, expr, 0);
}

#if DGX_GE_TCL
/*
 * What a method of a kind of Tcl is being called for now, whose, the field of the actor its formula has read (NULL
 * none), and what it was refused to write (NULL nothing): one state, put back after each call and set aside while a step
 * is made, so one may be inside another.
 */
typedef struct {
    ask_t                 what;
    const dgx_ge_actor_t *of;
    const char           *field;
    const char           *wrote;
} asked_t;
static asked_t asked;

DGX_GE_STEP ask_t dgx_ge_actor_tcl_asked(const void *owner)
{
    return asked.of == owner ? asked.what : ASK_NOTHING;
}

void dgx_ge_actor_tcl_field_read(const char *name)
{
    asked.field = name;
}

void dgx_ge_actor_tcl_write_refused(const char *what)
{
    asked.wrote = what;
}

/*
 * A method of the kind called for what the engine asks of it, with these words: true when it ran to its end, *number
 * whether that was with a number, and which. False after an error or the end of its steps, which the interpreter tells (a
 * write refused is told by the log besides, for the interpreter does not say why); and when a formula of a path read a
 * field of the actor, which the interpreter has no way to refuse.
 */
DGX_GE_STEP static bool tcl_called(const dgx_ge_actor_t *a, dgx_tcl_proc_t method, const dgx_tcl_number_t *words, uint32_t n, ask_t what, bool *number, dgx_tcl_number_t *got)
{
    const asked_t was    = asked;
    const int     script = a->script; /* rules of keys may lead it into another */

    asked = (asked_t){.what = what, .of = a};
    /* the owner is not const to the interpreter; what is asked of a method decides what it may write */
    const dgx_tcl_called_t done = dgx_tcl_method_call(a->anim->tcl, a->anim->cls, method, (void *)(uintptr_t)a, words, n, DGX_GE_TCL_CALL_STEPS, got);
    const asked_t          met  = asked;
    asked                       = was;
    *number                     = done == DGX_TCL_CALLED_NUMBER;
    if (met.field) {
        ESP_LOGE("dgx-ge", "path: a formula of script %d of kind %d reads %s: the place depends on t and the params alone", script, a->anim->id, met.field);
        return false;
    }
    if (done != DGX_TCL_CALLED_FAILED && done != DGX_TCL_CALLED_SPENT) return true;
    if (met.wrote) ESP_LOGE("dgx-ge", "a method the engine calls in script %d of kind %d writes %s: only a step may, and the method that takes what a sense has found", script, a->anim->id, met.wrote);
    return false;
}

/* The same for a number it must give: true and the number. False too when it gave no finite one, which the log tells. */
DGX_GE_STEP static bool tcl_number(const dgx_ge_actor_t *a, dgx_tcl_proc_t method, const dgx_tcl_number_t *words, uint32_t n, ask_t what, float *v)
{
    dgx_tcl_number_t got;
    bool             number;

    if (!tcl_called(a, method, words, n, what, &number, &got)) return false;
    *v = got.is_float ? got.f : (float)got.i;
    if (number && isfinite(*v)) return true;
    ESP_LOGE("dgx-ge", "a method the engine calls in script %d of kind %d gave no finite number", a->script, a->anim->id);
    return false;
}

/*
 * 2^30 of 1/256 of a point: as far as a place or a speed that Tcl gives goes. It may be turned round, and dx, dy or a shift of
 * the scene added to it, with as much again to spare. The way of a velocity is not kept so: a place at 2^30 with a speed of
 * 2^30 is past 32 bits after a second.
 */
#define FIXED_MOST 1073741824

DGX_GE_STEP static int32_t fixed_within(int64_t v)
{
    return v > FIXED_MOST ? FIXED_MOST : v < -FIXED_MOST ? -FIXED_MOST : (int32_t)v;
}

/* points, of a place or a speed, as 1/256 of a point, not a number as none, and kept within FIXED_MOST */
DGX_GE_STEP static int32_t fixed_of(float v)
{
    const float f = v * 256.0f;
    return f != f ? 0 : f >= (float)FIXED_MOST ? FIXED_MOST : f <= -(float)FIXED_MOST ? -FIXED_MOST : (int32_t)lroundf(f);
}

/* The two formulas of a path of Tcl at the time t; false when one of them gives no number, the second not asked after the first. */
DGX_GE_STEP static bool tcl_path(const dgx_ge_actor_t *a, float t, float *x, float *y)
{
    const dgx_tcl_number_t word = dgx_tcl_number_float(t);
    return tcl_number(a, a->path_by[0], &word, 1, ASK_FORMULA, x) && tcl_number(a, a->path_by[1], &word, 1, ASK_FORMULA, y);
}
#endif

/* Points a formula or a steer gave as 1/256 of a point: of code as they come, of Tcl kept within limits (fixed_of). */
DGX_GE_STEP static int32_t units_of(const dgx_ge_actor_t *a, float v)
{
#if DGX_GE_TCL
    if (IS_TCL(a->anim)) return fixed_of(v);
#endif
    return (int32_t)lroundf(v * 256.0f);
}

/* So far from where the path began, of Tcl within the same limits. */
DGX_GE_STEP static int32_t place_of(const dgx_ge_actor_t *a, int32_t from, int32_t way)
{
#if DGX_GE_TCL
    if (IS_TCL(a->anim)) return fixed_within((int64_t)from + way);
#endif
    return from + way;
}

/*
 * Where a path puts the actor at a moment, and how fast it goes there: 1/256 of a point, and of a point a second. False
 * when a formula of Tcl gives no number: where the actor is, at rest.
 */
DGX_GE_STEP static bool path_at(const dgx_ge_actor_t *a, uint32_t ms, int32_t *x, int32_t *y, int32_t *vx, int32_t *vy)
{
    const float t = (float)(int32_t)(ms - a->path_ms) / 1000.0f, h = 0.001f;
    float       fx, fy, gx, gy;
#if DGX_GE_TCL
    if (IS_TCL(a->anim)) {
        if (!tcl_path(a, t, &fx, &fy) || !tcl_path(a, t + h, &gx, &gy)) {
            *x = a->x, *y = a->y, *vx = *vy = 0;
            return false;
        }
    } else
#endif
    {
        const uint8_t *px = a->anim->code + a->path, *py = px + 1 + px[0];
        /* the four of one actor at one moment: what they read made once, the time changed */
        dgx_ge_expr_ctx_t c = ctx_of(a, t);
        fx = dgx_ge_expr_eval(px, &c), fy = dgx_ge_expr_eval(py, &c);
        c.t = t + h;
        gx = dgx_ge_expr_eval(px, &c), gy = dgx_ge_expr_eval(py, &c);
    }
    /* of the axes it faced when it began */
    int32_t dx = units_of(a, fx), dy = units_of(a, fy);
    int32_t wx = units_of(a, (gx - fx) / h), wy = units_of(a, (gy - fy) / h);
    dgx_ge_orient_apply(a->path_orient, &dx, &dy);
    dgx_ge_orient_apply(a->path_orient, &wx, &wy);
    *x = place_of(a, a->path_x, dx), *y = place_of(a, a->path_y, dy), *vx = wx, *vy = wy;
    return true;
}

/* A path begun at the moment of the step, from where the actor is, along its axes as it faces now; path: which (the field). */
static void begin_path(dgx_ge_actor_t *a, uint16_t path)
{
    a->path        = path;
    a->path_orient = (uint8_t)dgx_ge_actor_orient(a);
    a->path_ms     = a->due_ms;
    a->path_x      = a->x;
    a->path_y      = a->y;
    a->ax = a->ay = 0;
}

/*
 * n / d to the nearest, a half up (d > 0, even): the same wherever the units
 * are counted from, so that a way counted back from a place is the way
 * counted forward to it.
 */
DGX_GE_STEP static int64_t nearest(int64_t n, int64_t d)
{
    const int64_t m = n + d / 2;
    return m / d - (m % d < 0);
}

/*
 * One axis of a uniform acceleration over dt ms (back when negative),
 * exactly: the place p and what it has beyond its units (rp, 1/2000000 of a
 * unit), the velocity v and its rest (rv, 1/1000). Cut into calls of any
 * length the way adds up to the same, to the last unit: the rests carry what
 * a call cannot show. A velocity that does not change is what it was set to,
 * and a place at rest where it was put (the game may set them).
 */
DGX_GE_STEP static void axis_on(int32_t *p, int32_t *rp, int32_t *v, int32_t *rv, int32_t acc, int32_t dt)
{
    if (!acc) *rv = 0;
    if (!acc && !*v) {
        *rp = 0;
        return;
    }
    const int64_t speed = (int64_t)*v * 1000 + *rv; /* 1/1000 of a unit a second */
    const int64_t way   = *rp + speed * dt * 2 + (int64_t)acc * dt * dt, q = nearest(way, 2000000);
    *p += (int32_t)q;
    *rp = (int32_t)(way - q * 2000000);
    if (!acc) return;
    const int64_t gain = *rv + (int64_t)acc * dt, w = nearest(gain, 1000);
    *v += (int32_t)w;
    *rv = (int32_t)(gain - w * 1000);
}

/* The motion brought to a moment, forward or back (where the motion alone takes it: steps between are not undone). */
DGX_GE_STEP static void move_by(dgx_ge_actor_t *a, uint32_t ms)
{
    if (a->path) {
        /* a formula that gives no number is the end of its path, the actor left where it was, at rest: it is not worked out again */
        if (!path_at(a, ms, &a->x, &a->y, &a->vx, &a->vy)) a->path = 0;
        a->rest_x = a->rest_y = a->rest_vx = a->rest_vy = 0; /* the formula gives it whole */
        a->moved_ms = ms;
        return;
    }
    const int32_t dt = (int32_t)(ms - a->moved_ms);
    int32_t       rx = a->rest_x, ry = a->rest_y, rvx = a->rest_vx, rvy = a->rest_vy;
    axis_on(&a->x, &rx, &a->vx, &rvx, a->ax, dt);
    axis_on(&a->y, &ry, &a->vy, &rvy, a->ay, dt);
    a->rest_x = rx, a->rest_y = ry, a->rest_vx = rvx, a->rest_vy = rvy;
    a->moved_ms = ms;
}

/* Bring the motion up to a moment. */
DGX_GE_STEP static void move_to(dgx_ge_actor_t *a, uint32_t ms)
{
    if ((int32_t)(ms - a->moved_ms) > 0) move_by(a, ms);
}

/* The slot of what is held at a point (a frame or a thing), -1 none. */
static int slot_of(const dgx_ge_actor_t *a, int point)
{
    for (int i = 0; i < DGX_GE_ANIM_CARRIED; ++i)
        if ((a->carried[i] >= 0 || a->items[i]) && a->carried_at[i] == point) return i;
    return -1;
}

/* What the masks do when they meet others: nothing, until the script says it. */
static void no_hits(dgx_ge_actor_t *a)
{
    a->hits = 0;
#if DGX_GE_TCL
    a->hit_count = 0;
#endif
}

/* The masks active from now, a bit each; what those before did goes with them. */
static void set_masks(dgx_ge_actor_t *a, uint16_t masks)
{
    a->masks = masks;
    no_hits(a);
}

/* Into a script at the moment due_ms, where it is now. */
DGX_GE_STEP static void enter(dgx_ge_actor_t *a, int script)
{
    a->entered_ms   = a->due_ms;
    a->entered_x    = a->x;
    a->entered_y    = a->y;
    a->entered_flip = a->flip;
    a->entered_turn = a->turn;
    memcpy(a->entered_params, a->params, sizeof(a->params));
    a->script  = (uint8_t)script;
#if DGX_GE_TCL
    if (IS_TCL(a->anim)) {
        /* its method from the start, once its light context runs again: it may run now, at a frame */
        a->framed   = false;
        a->entering = true;
        a->made     = 0;
    } else
#endif
        a->pc = u16_at(a->anim->table + 2 * script);
    a->pending = 0;
    a->holding = false;
    a->keep    = false; /* kept is a state: a pot lying is, its shards are not */
    no_hits(a);        /* a hit is of the move it was written in */
}

/* Has a transition waited for this place? Then the actor is in its script now. */
DGX_GE_STEP static bool take_pending(dgx_ge_actor_t *a, bool at_end)
{
    if (!a->pending || (!at_end && a->pending_when != DGX_GE_WHEN_BRANCH)) return false;
    enter(a, a->pending - 1);
    return true;
}

/* A cell of the matrix: the script to go to + 1 (0: the event means nothing there), and when. */
typedef struct {
    uint8_t to, when;
} cell_t;

/*
 * The cell of the matrix for an event in the script the actor is in. Version 13, 14: the first of the event's rules
 * (found by halves among those sorted by event) that names the script, by itself or in its group; they all agree.
 * Version 12: its rule, found by halves among those sorted by script and event. 11: the cell of the full matrix.
 */
DGX_GE_STEP static cell_t cell_of(const dgx_ge_actor_t *a, int event)
{
    const dgx_ge_anim_t *anim = a->anim;
    if (event < 0 || event >= anim->events) return (cell_t){0, 0};
    if (anim->version >= 13) {
        int lo = 0, hi = anim->rules;
        while (lo < hi) {
            const int mid = (lo + hi) / 2;
            if (anim->matrix[4 * mid] < event) lo = mid + 1;
            else hi = mid;
        }
        for (const uint8_t *r = anim->matrix + 4 * lo; r < anim->matrix + 4 * anim->rules && r[0] == event; r += 4) {
            const bool named = (r[3] & DGX_GE_ANIM_RULE_GROUP) ? anim->groups[r[1] * anim->group_bytes + (a->script >> 3)] >> (a->script & 7) & 1
                                                                : r[1] == a->script;
            if (named) return (cell_t){r[2], (uint8_t)(r[3] & (uint8_t)~DGX_GE_ANIM_RULE_GROUP)};
        }
        return (cell_t){0, 0};
    }
#if !DGX_GE_ANIM
    return (cell_t){0, 0}; /* the versions before are of kinds of code alone */
#else
    if (anim->sparse) {
        const unsigned key = (unsigned)a->script << 8 | (unsigned)event;
        int            lo = 0, hi = anim->rules - 1;
        while (lo <= hi) {
            const int      mid = (lo + hi) / 2;
            const uint8_t *r   = anim->matrix + 4 * mid;
            const unsigned k   = (unsigned)r[0] << 8 | r[1];
            if (k == key) return (cell_t){r[2], r[3]};
            if (k < key) lo = mid + 1;
            else hi = mid - 1;
        }
        return (cell_t){0, 0};
    }
    const uint8_t *cell = anim->matrix + 2 * ((uint32_t)a->script * anim->events + (uint32_t)event);
    return cell[0] && cell[0] <= anim->scripts ? (cell_t){cell[0], cell[1]} : (cell_t){0, 0};
#endif
}

/* How many events at once its own say gave wait in turn. */
DGX_GE_STEP static int now_waiting(const dgx_ge_actor_t *a)
{
    int n = 0;
    while (n < DGX_GE_ANIM_NOW_EVENTS && a->now[n]) ++n;
    return n;
}

/*
 * The events at once waiting, taken in turn, each in the script the one before
 * led to, as the game's own after the step would be: one that means nothing
 * here is passed by, one at a branch point or at the end waits as such (a
 * later takes its place); the first at once leads into its script, and the
 * rest wait on. An actor at its hold takes any it means (as dgx_ge_actor_event
 * for one that holds). True when it is in a new script.
 */
DGX_GE_STEP static bool take_now(dgx_ge_actor_t *a, bool holding)
{
    while (a->now[0]) {
        const int event = a->now[0] - 1;
        memmove(a->now, a->now + 1, sizeof(a->now) - sizeof(a->now[0]));
        a->now[DGX_GE_ANIM_NOW_EVENTS - 1] = 0;
        const cell_t cell = cell_of(a, event);
        if (!cell.to) continue;
        if (cell.when == DGX_GE_WHEN_NOW || holding) {
            enter(a, cell.to - 1);
            return true;
        }
        a->pending      = cell.to;
        a->pending_when = cell.when;
    }
    return false;
}

/* An event at once from the actor's own say, behind those waiting; false when they fill the queue, the log told once. */
DGX_GE_STEP static bool wait_now(dgx_ge_actor_t *a, int event)
{
    const int n = now_waiting(a);
    if (n == DGX_GE_ANIM_NOW_EVENTS) {
        static bool told;
        if (!told) ESP_LOGE("dgx-ge", "event: more than %d at once from an actor's own step (DGX_GE_ANIM_NOW_EVENTS); the rest refused", DGX_GE_ANIM_NOW_EVENTS);
        told = true;
        return false;
    }
    a->now[n] = (uint16_t)(event + 1);
    return true;
}

#if DGX_GE_TCL
DGX_GE_STEP bool dgx_ge_actor_tcl_take_now(dgx_ge_actor_t *a)
{
    return a->now[0] && take_now(a, false);
}
#endif

/* A param given a value at the moment of the step, kept within 32 bits; the game is told when it has changed. */
DGX_GE_STEP static void set_param(dgx_ge_actor_t *a, int i, int64_t v, dgx_ge_anim_say_fn say, void *ctx)
{
    const int32_t was = a->params[i];
    a->params[i]      = dgx_ge_param(v);
    if (say && a->params[i] != was) say(a, DGX_GE_ANIM_PARAM, (uint8_t)i, a->due_ms, ctx);
}

/* The one a sense found, as its. reads it: its velocity in the axes of the one looking (x its forward). */
DGX_GE_STEP static dgx_ge_its_t its_of(const dgx_ge_actor_t *looking, const dgx_ge_sensed_t *f, bool cells)
{
    dgx_ge_its_t w = {0};
    if (cells) {
        w.tile = f->tile, w.mod = f->mod, w.cell = f->cell;
    } else if (f->actor) {
        const dgx_ge_actor_t *o = f->actor;
        w.params = o->params, w.count = o->anim ? o->anim->params : 0;
        w.vx = (float)o->vx / 256.0f, w.vy = (float)o->vy / 256.0f;
        dgx_ge_orient_apply_f(dgx_ge_orient_inverse(dgx_ge_actor_orient(looking)), &w.vx, &w.vy);
        w.image = o->image, w.script = o->script, w.flip = o->flip, w.rotation = dgx_ge_actor_rotation(o);
    }
#if DGX_GE_TCL
    w.actor = f->actor, w.is_cell = cells;
#endif
    return w;
}

#if DGX_GE_TCL
/* A method of a kind of Tcl called as tcl_called calls it, its the one found for as long as it runs, NULL nobody. */
DGX_GE_STEP static bool tcl_called_with(const dgx_ge_actor_t *a, const dgx_ge_its_t *its, dgx_tcl_proc_t method, const dgx_tcl_number_t *words, uint32_t n, ask_t what)
{
    const dgx_ge_its_t *was = dgx_ge_expr_its;
    dgx_tcl_number_t    got;
    bool                number;
    dgx_ge_expr_its = its;
    const bool done = tcl_called(a, method, words, n, what, &number, &got);
    dgx_ge_expr_its = was;
    return done;
}

/*
 * What where of a query is, for one looking of a kind of Tcl: the method of the condition; whether the sense is of any kind;
 * set when the condition broke in this sense.
 */
typedef struct {
    dgx_tcl_proc_t method;
    bool           of_any;
    bool          *broke;
} condition_t;

DGX_GE_STEP bool dgx_ge_actor_tcl_its(dgx_tcl_str_t name, dgx_tcl_number_t *v)
{
    const dgx_ge_its_t *w = dgx_ge_expr_its;
    const struct {
        const char      *name;
        bool             of_cell;
        dgx_tcl_number_t v;
    } all[] = {{"vx", false, dgx_tcl_number_float(w->vx)},       {"vy", false, dgx_tcl_number_float(w->vy)},
               {"image", false, dgx_tcl_number_int(w->image)},   {"script", false, dgx_tcl_number_int(w->script)},
               {"flip", false, dgx_tcl_number_int(w->flip)},     {"rotation", false, dgx_tcl_number_int(w->rotation)},
               {"tile", true, dgx_tcl_number_int(w->tile)},      {"mod", true, dgx_tcl_number_int(w->mod)},
               {"cell", true, dgx_tcl_number_int(w->cell)}};

    if (!w->is_cell && !w->actor) return false; /* something the game found that is neither */
    const int param = !w->is_cell && w->actor->anim ? dgx_ge_anim_param_named(w->actor->anim, name) : -1;
    /* a name that is both: of a kind the sense names its param is meant, of any kind what every actor has */
    if (param >= 0 && !w->of_any) return *v = dgx_tcl_number_int(w->params[param]), true;
    for (unsigned i = 0; i < sizeof all / sizeof all[0]; ++i)
        if (all[i].of_cell == w->is_cell && strlen(all[i].name) == name.len && !memcmp(all[i].name, name.text, name.len)) return *v = all[i].v, true;
    if (param < 0) return false;
    return *v = dgx_tcl_number_int(w->params[param]), true;
}
#endif

/* Does the one looking take it: where of its own, its. the one found (NULL where: yes)? */
DGX_GE_STEP static bool sees(const dgx_ge_actor_t *looking, const uint8_t *where, const dgx_ge_sensed_t *f, bool cells)
{
    if (!where) return true;
    dgx_ge_its_t        w   = its_of(looking, f, cells);
    const dgx_ge_its_t *was = dgx_ge_expr_its;
    bool                yes;
#if DGX_GE_TCL
    if (IS_TCL(looking->anim)) {
        const condition_t *c = (const void *)where;
        float              v = 0;
        if (*c->broke) return false; /* told once: nobody more is asked of */
        w.of_any        = c->of_any;
        dgx_ge_expr_its = &w;
        *c->broke       = !tcl_number(looking, c->method, NULL, 0, ASK_CONDITION, &v);
        yes             = !*c->broke && v != 0;
    } else
#endif
    {
        dgx_ge_expr_its = &w;
        yes             = dgx_ge_actor_eval(looking, where) != 0;
    }
    dgx_ge_expr_its = was;
    return yes;
}

bool dgx_ge_actor_sees(const dgx_ge_actor_t *looking, const uint8_t *where, const dgx_ge_sensed_t *found, bool cells)
{
    return sees(looking, where, found, cells);
}

typedef struct {
    const dgx_ge_collisions_t *c;
    const dgx_ge_actor_t      *looking;
    const dgx_ge_sense_t      *q;
} body_query_t;

DGX_GE_STEP static bool body_counts(int handle, const struct dgx_ge_actor *actor, void *ctx)
{
    const body_query_t *b = ctx;
    if (!actor || actor == b->looking || !actor->anim) return false;
    if (b->q->kind != 0xFFFF && actor->anim->id != b->q->kind) return false;
    /* seen: the look to it within the radius, as the terrain veils it */
    const dgx_ge_terrain_t *t = b->looking->terrain;
    if (b->q->seen && t && t->sight && t->sight(b->q->x, b->q->y, dgx_ge_actor_x(actor), dgx_ge_actor_y(actor), b->q->radius, t->ctx) < 0) return false;
    const dgx_ge_sensed_t f = {.actor = actor};
    return sees(b->looking, b->q->where, &f, false);
}

DGX_GE_STEP bool dgx_ge_sense_bodies(const struct dgx_ge_collisions *c, uint16_t owner, const dgx_ge_actor_t *actor, const dgx_ge_sense_t *query,
                         dgx_ge_sensed_t *found)
{
    body_query_t b = {c, actor, query};
    int          dx = 0, dy = 0;
    const int    h  = dgx_ge_collisions_nearest(c, query->x, query->y, query->radius, owner, body_counts, &b, &dx, &dy);
    if (h < 0) return false;
    memset(found, 0, sizeof(*found));
    found->dx = dx, found->dy = dy, found->actor = dgx_ge_collisions_actor_of(c, h);
    return true;
}

/*
 * What an actor looks for from where it is: actors of a kind (0xFFFF any), or cells; the radius rounded and kept within
 * 0..65535; where: as dgx_ge_sense_t has it.
 */
DGX_GE_STEP static dgx_ge_sense_t query_of(const dgx_ge_actor_t *a, uint16_t kind, bool cells, float radius, const uint8_t *where, bool seen)
{
    const int32_t r = param_of(radius);
    return (dgx_ge_sense_t){.kind = kind, .cells = cells, .x = dgx_ge_actor_x(a), .y = dgx_ge_actor_y(a), .radius = r < 0 ? 0 : r > 65535 ? 65535 : r,
                            .where = where, .seen = seen};
}

/* A sense answered by the terrain of the actor: got, the distance (-1 nobody) and the offset along its axes, x forward; false: nobody. */
DGX_GE_STEP static bool sense(const dgx_ge_actor_t *a, const dgx_ge_sense_t *q, dgx_ge_sensed_t *f, int32_t got[3])
{
    memset(f, 0, sizeof(*f));
    const bool found = a->terrain && a->terrain->sense && a->terrain->sense(a, q, f, a->terrain->ctx);
    int32_t    dx = found ? f->dx : 0, dy = found ? f->dy : 0;
    dgx_ge_orient_apply(dgx_ge_orient_inverse(dgx_ge_actor_orient(a)), &dx, &dy);
    got[0] = found ? (int32_t)lroundf(sqrtf((float)dx * dx + (float)dy * dy)) : -1, got[1] = dx, got[2] = dy;
    return found;
}

/* A vector no longer than most. */
static void no_longer(float *x, float *y, float most)
{
    const float l = sqrtf(*x * *x + *y * *y);
    if (l > most) *x = l > 0 ? *x * most / l : 0, *y = l > 0 ? *y * most / l : 0;
}

/* The angle of steer wander, moved by a cast of the dice within the spread, both ways: degrees, -180..179. */
static int wander(int32_t angle, float within)
{
    int       deg    = angle % 360;
    const int spread = within > 0 ? (int)lroundf(within) : 0;
    if (spread && dgx_ge_dice) {
        *dgx_ge_dice = *dgx_ge_dice * 214013u + 2531011u;
        deg += (int)((*dgx_ge_dice >> 16) % (uint32_t)(2 * spread + 1)) - spread;
    }
    return ((deg + 180) % 360 + 360) % 360 - 180;
}

/*
 * Steering (Reynolds): the velocity wanted by the way, the change to it no larger than the force, the velocity no faster than the speed;
 * of the actor's axes, x forward, points a second. The numbers v are those of the way (STEER_*); deg: the angle of wander.
 */
static void steered(const dgx_ge_actor_t *a, unsigned way, const float *v, int deg, float *to_x, float *to_y)
{
    const float speed = v[0] > 0 ? v[0] : 0, force = v[1] > 0 ? v[1] : 0;
    float       vx = (float)a->vx / 256.0f, vy = (float)a->vy / 256.0f, wx = 0, wy = 0;
    dgx_ge_orient_apply_f(dgx_ge_orient_inverse(dgx_ge_actor_orient(a)), &vx, &vy);
    if (way == STEER_WANDER) {
        const float rad = (float)deg * 0.017453293f; /* pi / 180 */
        wx = cosf(rad) * speed, wy = sinf(rad) * speed;
    } else {
        const bool arrive = way == STEER_ARRIVE, ahead = way == STEER_PURSUE || way == STEER_EVADE;
        float      tx = v[arrive ? 3 : 2], ty = v[arrive ? 4 : 3];
        if (ahead) {
            /* where it will be by the time it is reached: as far ahead as the way is long */
            const float t = speed > 0 ? sqrtf(tx * tx + ty * ty) / speed : 0;
            tx += v[4] * t, ty += v[5] * t;
        }
        const float d = sqrtf(tx * tx + ty * ty);
        if (d > 0) {
            const float s = arrive && d < v[2] ? speed * d / v[2] : speed;
            const float k = (way == STEER_FLEE || way == STEER_EVADE ? -s : s) / d;
            wx = tx * k, wy = ty * k;
        }
    }
    float sx = wx - vx, sy = wy - vy;
    no_longer(&sx, &sy, force);
    vx += sx, vy += sy;
    no_longer(&vx, &vy, speed);
    *to_x = vx, *to_y = vy;
}

/* The velocity steered to, points a second along the axes of orient o, holds till the next step: the acceleration 0, a path left. */
static void go_steered(dgx_ge_actor_t *a, unsigned o, float vx, float vy)
{
    int32_t x = units_of(a, vx), y = units_of(a, vy);
    dgx_ge_orient_apply(o, &x, &y);
    a->vx = x, a->vy = y;
    a->ax = a->ay = 0;
    a->path = 0;
}

/* The sides a watched mask (contacts[i]) touches anything on, the actor put at x, y: as its terrain says, of those watched (front and back by the way it faces, turned too). */
/*
 * The sides watched that the mask touches here. A mask wholly inside a solid
 * (inside, and no side found within its reach) touches it on every side: a
 * step that took it in past the side watched (fast, or a thin one) is a
 * touch all the same, found at its first ms. One partly in touches it on the
 * sides its points outside find it on (the edge it crossed), and inside.
 */
/* The side (DGX_GE_TOUCH_*) of the scene where what lies ahead (1) or behind (-1) of the actor is, as it faces. */
DGX_GE_STEP static unsigned side_toward(const dgx_ge_actor_t *a, int32_t ahead)
{
    int32_t x = ahead, y = 0;
    dgx_ge_orient_apply(dgx_ge_actor_orient(a), &x, &y);
    return x > 0 ? DGX_GE_TOUCH_RIGHT : x < 0 ? DGX_GE_TOUCH_LEFT : y > 0 ? DGX_GE_TOUCH_BELOW : DGX_GE_TOUCH_ABOVE;
}

DGX_GE_STEP static uint8_t sides_now(const dgx_ge_actor_t *a, int32_t x, int32_t y, int i)
{
    const dgx_ge_terrain_t *w = a->terrain;
    if (!w || !w->sides) return 0;
    const uint8_t from   = a->contacts[i].from;
    unsigned      wanted = from & 31u;
    if (from & 32u) wanted |= side_toward(a, 1);  /* in front of it */
    if (from & 64u) wanted |= side_toward(a, -1); /* behind it */
    const unsigned sides = w->sides(a, x, y, a->contacts[i].mask, a->contacts[i].reach, w->ctx);
    if (sides == DGX_GE_TOUCH_INSIDE && wanted) return DGX_GE_TOUCH_INSIDE;
    return (uint8_t)(sides & wanted);
}

/*
 * Is nothing within the first reach of a watched mask (contact ... first within m)? Then it was begun over nothing: as
 * if it had touched, so the look after tells it lost at once.
 */
DGX_GE_STEP static bool nothing_near(dgx_ge_actor_t *a, int i)
{
    const uint8_t reach = a->contacts[i].reach;
    a->contacts[i].reach = a->contacts[i].first;
    const uint8_t near  = sides_now(a, a->x, a->y, i);
    a->contacts[i].reach = reach;
    return !near;
}

/*
 * A mask watched for touching anything solid on these sides (from: DGX_GE_TOUCH_* bits, 32 front, 64 back; 0: watched
 * no more) within reach points, the events as it touches and as it lets go (0xFF none); first: begun with nothing within
 * so many points, it is lost at once (0: no matter). One more mask than an actor watches is passed by, the log told once.
 */
DGX_GE_STEP static void watch_mask(dgx_ge_actor_t *a, uint8_t mask, uint8_t from, uint8_t reach, uint8_t on, uint8_t off, uint8_t first)
{
    int slot = -1, spare = -1;
    for (int i = 0; i < DGX_GE_ANIM_CONTACTS; ++i) {
        if (a->contacts[i].mask == mask) slot = i;
        else if (a->contacts[i].mask == 0xFF && spare < 0) spare = i;
    }
    if (!from) {
        if (slot >= 0) a->contacts[slot].mask = 0xFF;
        return;
    }
    /* the same mask watched on the same sides as before (its events changed, a frame on): what it touched at the last look stands */
    const bool same = slot >= 0 && a->contacts[slot].from == from && a->contacts[slot].reach == reach;
    if (slot < 0) slot = spare;
    if (slot < 0) {
        static bool told;
        if (!told) ESP_LOGE("dgx-ge", "contact: a script watches more than %d masks at once", DGX_GE_ANIM_CONTACTS);
        told = true;
        return;
    }
    a->contacts[slot].mask = mask, a->contacts[slot].from = from, a->contacts[slot].reach = reach;
    a->contacts[slot].on = on, a->contacts[slot].off = off, a->contacts[slot].first = first;
    /* begun before the terrain was given (the game gives it after the start): the first look with one is its start, no event */
    if (!same) a->contacts[slot].was = a->terrain && a->terrain->sides ? sides_now(a, a->x, a->y, slot) : 0xFF;
    if (!same && first && a->contacts[slot].was == 0 && nothing_near(a, slot)) a->contacts[slot].was = 0x80;
}

/* Contacts with the terrain looked for from now, or not; the event (0xFF none) sent to the actor at one going in. */
DGX_GE_STEP static void look_for_contacts(dgx_ge_actor_t *a, bool on, uint8_t event)
{
    a->contact       = on;
    a->contact_event = event;
    a->touching  = a->contact && a->terrain && a->terrain->touches && a->terrain->touches(a, a->x, a->y, &(dgx_ge_contact_t){0}, a->terrain->ctx);
    a->looked_ms = a->due_ms;
}

/*
 * What is held at a point let go, at that velocity, points a second along the axes of the actor: a thing of its own is
 * free, where it is, thrown at the moment of the step. False when nothing is held there.
 */
static bool let_go(dgx_ge_actor_t *a, int point, int32_t vx, int32_t vy)
{
    const int slot = slot_of(a, point);
    if (slot < 0) return false;
    dgx_ge_actor_t *thing = a->items[slot];
    dgx_ge_orient_apply(dgx_ge_actor_orient(a), &vx, &vy);
    a->released.image = thing ? (int16_t)dgx_ge_held_image(thing) : a->carried[slot];
    a->released.vx    = (int16_t)vx;
    a->released.vy    = (int16_t)vy;
    a->carried[slot]  = -1;
    if (thing) {
        a->items[slot] = NULL;
        thing->holder  = NULL;
        dgx_ge_actor_restart(thing, a->due_ms, thing->x, thing->y, a->released.vx * 256, a->released.vy * 256);
    }
    return true;
}

/*
 * A shot of a kind at that velocity, as let_go has it. One with pockets shoots what it has: one of the kind out of
 * them; false, none there, none shot.
 */
static bool shoot(dgx_ge_actor_t *a, uint16_t kind, int32_t vx, int32_t vy)
{
    dgx_ge_orient_apply(dgx_ge_actor_orient(a), &vx, &vy);
    a->shot.kind = kind;
    a->shot.vx   = (int16_t)vx;
    a->shot.vy   = (int16_t)vy;
    if (!a->pockets) return true;
    const int place = dgx_ge_pockets_find(a->pockets, kind);
    return place >= 0 && dgx_ge_pockets_take(a->pockets, place, 1, NULL) > 0;
}

/*
 * The actors whose steps are being made, the latest first: what one says may
 * make another step (an event at once), and that one's say may come back to
 * the first. An event at once for one of them waits in its queue: the first
 * for the next command of its step, the next ones each for where the script
 * the one before led to would end the step (dgx_ge_actor_event, take_now).
 */
typedef struct in_step {
    const dgx_ge_actor_t *actor;
    struct in_step       *up;
    bool                  rehearsal; /* a step made to learn where the script comes to, not one of the game (dgx_ge_actor_rehearse) */
    dgx_ge_anim_say_fn    say;       /* who hears what the step says, for the commands of a kind of Tcl */
    void                 *ctx;
#if DGX_GE_TCL
    /* its script has changed something the game is still to be told of: params (untold of the actor), or variables of the
       game, a bit for each a message can name */
    bool                  changed;
    uint32_t              vars[256 / 32];
    /* the picture of the frame its script asks for, shown once the light context has paused at it (tcl_paused) */
    int16_t               image;
    int8_t                image_dx, image_dy;
#endif
} in_step_t;
static in_step_t *stepping;

DGX_GE_STEP bool dgx_ge_actor_stepping(const dgx_ge_actor_t *a)
{
    for (const in_step_t *s = stepping; s; s = s->up)
        if (s->actor == a) return true;
    return false;
}

#if DGX_GE_TCL
DGX_GE_STEP bool dgx_ge_actor_tcl_tell_changes(dgx_ge_actor_t *a)
{
    in_step_t *s = stepping;
    if (!s || s->actor != a || !s->changed) return false; /* only changes of a step the game hears are marked */
    s->changed       = false;
    const int waited = now_waiting(a);
    for (int i = 0; i < DGX_GE_ANIM_PARAMS; ++i) {
        if (!(a->untold[i >> 3] >> (i & 7) & 1)) continue;
        a->untold[i >> 3] &= (uint8_t)~(1u << (i & 7));
        s->say(a, DGX_GE_ANIM_PARAM, (uint8_t)i, a->due_ms, s->ctx);
    }
    for (int i = 0; i < 256 / 32; ++i)
        while (s->vars[i]) {
            const int bit = __builtin_ctz(s->vars[i]);
            s->vars[i] &= s->vars[i] - 1;
            s->say(a, DGX_GE_ANIM_VAR, (uint8_t)(32 * i + bit), a->due_ms, s->ctx);
        }
    return now_waiting(a) > waited && take_now(a, false);
}

DGX_GE_STEP bool dgx_ge_actor_tcl_take_pending(dgx_ge_actor_t *a, bool at_end)
{
    return take_pending(a, at_end);
}

DGX_GE_STEP void dgx_ge_actor_tcl_enter(dgx_ge_actor_t *a, int script)
{
    enter(a, script);
}

DGX_GE_STEP bool dgx_ge_actor_tcl_hold(dgx_ge_actor_t *a)
{
    return take_pending(a, true) || (a->now[0] && take_now(a, true));
}

DGX_GE_STEP void dgx_ge_actor_tcl_frame(const dgx_ge_actor_t *a, int16_t image, int8_t dx, int8_t dy)
{
    if (!stepping || stepping->actor != a) return; /* a method the game itself calls: its pause is refused */
    stepping->image = image, stepping->image_dx = dx, stepping->image_dy = dy;
}

DGX_GE_STEP void dgx_ge_actor_tcl_param_set(dgx_ge_actor_t *a, int param, int32_t value)
{
    /*
     * told to the game as a step of the code tells it, but not by a rehearsal (which has no one to hear) nor outside a
     * step; and not from here, where the interpreter writes the variable: before the next step of the script is made, or
     * as the light context stops (dgx_ge_actor_tcl_tell_changes)
     */
    const bool    heard = stepping && stepping->actor == a && !stepping->rehearsal && stepping->say && asked.what != ASK_TALK;
    const int32_t was   = a->params[param];
    set_param(a, param, value, NULL, NULL);
    if (!heard || a->params[param] == was) return;
    a->untold[param >> 3] |= (uint8_t)(1u << (param & 7));
    stepping->changed = true;
}

DGX_GE_STEP bool dgx_ge_actor_tcl_var_set(const void *owner, int var, bool changes)
{
    /* the owner may be an object of the game's own: it is an actor when it is one of those that step */
    in_step_t *s = stepping;
    while (s && s->actor != owner) s = s->up;
    if (!s) return true;
    if (s->rehearsal) return false;
    if (s->say && changes) s->vars[var >> 5] |= 1u << (var & 31), s->changed = true;
    return true;
}

int dgx_ge_actor_tcl_count(const dgx_ge_actor_t *a, uint16_t kind)
{
    return count_of(a, kind);
}

void dgx_ge_actor_tcl_rotate(dgx_ge_actor_t *a, float degrees, bool to)
{
    a->turn = (uint8_t)(((to ? 0u : a->turn) + quarters_of(degrees)) & 3u);
}

DGX_GE_STEP void dgx_ge_actor_tcl_move_by(dgx_ge_actor_t *a, float x, float y, bool accel)
{
    int32_t fx = fixed_of(x), fy = fixed_of(y);
    dgx_ge_orient_apply(dgx_ge_actor_orient(a), &fx, &fy);
    if (a->path) a->ax = a->ay = 0; /* out of a path: on as it went */
    a->path = 0;
    if (accel) a->ax = fx, a->ay = fy;
    else a->vx = fx, a->vy = fy;
}

void dgx_ge_actor_tcl_path(dgx_ge_actor_t *a, dgx_tcl_proc_t x, dgx_tcl_proc_t y)
{
    begin_path(a, 1);
    a->path_by[0] = x, a->path_by[1] = y;
}

int dgx_ge_actor_tcl_steer(dgx_ge_actor_t *a, unsigned way, const float v[STEER_EXPRS], float angle)
{
    /* a spread past any circle is one of many circles: kept where the numbers of the dice hold it */
    const int deg = way == STEER_WANDER ? wander(param_of(angle), v[2] > 1e6f ? 1e6f : v[2]) : 0;
    float     vx, vy;
    steered(a, way, v, deg, &vx, &vy);
    go_steered(a, dgx_ge_actor_orient(a), vx, vy);
    return deg;
}

DGX_GE_STEP const char *dgx_ge_actor_tcl_sense(dgx_ge_actor_t *a, int32_t what, float radius, const dgx_tcl_proc_t *cond, dgx_tcl_proc_t into, bool seen)
{
    const bool           cells = what == SENSE_CELL, any = what == SENSE_ANY;
    bool                 broke = false;
    const condition_t    where = {.method = cond ? *cond : (dgx_tcl_proc_t){0}, .of_any = any, .broke = &broke};
    const dgx_ge_sense_t q     = query_of(a, any || cells ? 0xFFFF : (uint16_t)what, cells, radius, cond ? (const void *)&where : NULL, seen);
    dgx_ge_sensed_t      f;
    int32_t              got[3];
    const bool           found = sense(a, &q, &f, got);
    if (broke) return "condition";
    dgx_ge_its_t           w       = its_of(a, &f, cells);
    const dgx_tcl_number_t words[] = {dgx_tcl_number_int(got[0]), dgx_tcl_number_int(got[1]), dgx_tcl_number_int(got[2])};
    w.of_any                       = any;
    return tcl_called_with(a, found ? &w : NULL, into, words, 3, ASK_TAKING) ? NULL : "method that takes what is found";
}

DGX_GE_STEP void dgx_ge_actor_tcl_masks(dgx_ge_actor_t *a, uint16_t masks)
{
    set_masks(a, masks);
}

DGX_GE_STEP void dgx_ge_actor_tcl_contact(dgx_ge_actor_t *a, bool on, uint8_t event)
{
    look_for_contacts(a, on, event);
}

DGX_GE_STEP void dgx_ge_actor_tcl_watch(dgx_ge_actor_t *a, uint8_t mask, uint8_t from, uint8_t reach, uint8_t on, uint8_t off, uint8_t first)
{
    watch_mask(a, mask, from, reach, on, off, first);
}

DGX_GE_STEP bool dgx_ge_actor_tcl_hit(dgx_ge_actor_t *a, const dgx_ge_hit_t *hit)
{
    if (a->hit_step != a->made) a->hit_count = 0;
    a->hit_step = a->made;
    if (a->hit_count == DGX_GE_ANIM_HITS) return false;
    a->hit[a->hit_count++] = *hit;
    return true;
}

DGX_GE_STEP bool dgx_ge_actor_tcl_say(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value)
{
    const int waited = now_waiting(a);
    if (stepping && stepping->actor == a && stepping->say) stepping->say(a, what, value, a->due_ms, stepping->ctx);
    return now_waiting(a) > waited && take_now(a, false);
}

bool dgx_ge_actor_tcl_say_with(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, const int32_t said[4])
{
    int32_t was[4];
    memcpy(was, said_args, sizeof was);
    memcpy(said_args, said, sizeof said_args);
    const bool led = dgx_ge_actor_tcl_say(a, what, value);
    memcpy(said_args, was, sizeof said_args);
    return led;
}

bool dgx_ge_actor_tcl_tint(dgx_ge_actor_t *a, uint8_t layer, int32_t rgb, int32_t amount)
{
    int32_t said[4] = {0};
    tint_numbers(said, (float)rgb, (float)amount);
    return dgx_ge_actor_tcl_say_with(a, DGX_GE_ANIM_TINT, layer, said);
}

bool dgx_ge_actor_tcl_appear(dgx_ge_actor_t *a, uint16_t kind, uint8_t event, float x, float y, bool left, dgx_tcl_call_t *call, dgx_tcl_list_t with)
{
    int32_t said[4];
    appear_numbers(said, x, y, kind, left);
    const with_t was = appear_with((with_t){.call = call, .words = with});
    const bool   led = dgx_ge_actor_tcl_say_with(a, DGX_GE_ANIM_APPEAR, event, said);
    said_with        = was;
    return led;
}

bool dgx_ge_actor_tcl_release(dgx_ge_actor_t *a, uint8_t point, int32_t vx, int32_t vy)
{
    return let_go(a, point, vx, vy) && dgx_ge_actor_tcl_say(a, DGX_GE_ANIM_RELEASE, point);
}

bool dgx_ge_actor_tcl_shoot(dgx_ge_actor_t *a, uint8_t point, uint16_t kind, int32_t vx, int32_t vy)
{
    return shoot(a, kind, vx, vy) && dgx_ge_actor_tcl_say(a, DGX_GE_ANIM_SHOOT, point);
}

/*
 * The light context has paused, at a hold or at a frame: only now is the actor at its hold, or its picture shown. The
 * interpreter may refuse the pause a command asks for (one in a method the script calls, say), and a script that
 * catches that error goes on as if it had not tried.
 */
DGX_GE_STEP static void tcl_paused(dgx_ge_actor_t *a, int32_t ms)
{
    if (ms == TCL_PAUSE_HOLD) {
        a->holding = true;
        return;
    }
    a->image = stepping->image, a->image_dx = stepping->image_dx, a->image_dy = stepping->image_dy;
    a->framed = true;
    ++a->made;
}

/*
 * The steps of a kind of Tcl, made by the light context of the actor: a command frame pauses it for the time of its
 * picture; the end of the method is the end of the script, where a transition waiting for the end is taken, or the
 * script is entered again at the same moment. A method that ends with no frame since its script was entered would
 * do so for ever: the actor holds, the log told once. An error of Tcl, or the steps running out, end the light
 * context (the error function of the interpreter told): the actor holds as well. A command hold pauses it for good,
 * the actor at its hold. A command that leads into another script (goto, branch, an event at once) jumps to its method
 * inside the light context that runs; one that comes from outside, an event sent, enters the light context anew here.
 * What the method changed after its last step, params and variables of the game, is told as the light context stops.
 */
DGX_GE_STEP static bool tcl_steps(dgx_ge_actor_t *a)
{
    const dgx_ge_anim_t *anim = a->anim;
    for (int n = 0; n < MAX_STEPS_WITHOUT_FRAME; ++n) {
        if (a->entering) {
            a->entering = false;
            if (dgx_tcl_light_init(&a->steps.light, DGX_GE_ACTOR_CELLS) != DGX_TCL_OK ||
                dgx_tcl_light_enter(anim->tcl, &a->steps.light, anim->cls, dgx_ge_anim_method(anim, a->script)) != DGX_TCL_OK)
                break;
        }
        int32_t                      ms   = 0;
        const dgx_tcl_light_status_t done = dgx_tcl_light_resume(anim->tcl, &a->steps.light, a, DGX_GE_TCL_STEPS, &ms);
        if (done == DGX_TCL_LIGHT_PAUSED) tcl_paused(a, ms);
        /* what it changed after the last step, told as it stops (a command that pauses it told those before) */
        const bool led = dgx_ge_actor_tcl_tell_changes(a);
        switch (done) {
        case DGX_TCL_LIGHT_PAUSED:
            if (a->holding) return false; /* at its hold, until an event its rules name */
            a->due_ms += (uint32_t)(ms < 0 ? 0 : ms);
            return true;
        case DGX_TCL_LIGHT_ENDED:
            if (led || take_pending(a, true)) continue;
            if (!a->framed) {
                static bool told;
                if (!told) ESP_LOGE("dgx-ge", "script %d of kind %d ended with no frame: it holds", a->script, anim->id);
                told = true;
                goto hold;
            }
            enter(a, a->script);
            continue;
        default:
            if (led) continue; /* an event at once the changes told led on before the error */
            goto hold;
        }
    }
hold:
    /* the events at once waiting are passed by, as for a script of code that shows no frame */
    a->holding = true;
    memset(a->now, 0, sizeof(a->now));
    return false;
}
#endif

#if DGX_GE_ANIM
/* The steps of a kind of code. Not inlined: with the code of the steps in Tcl in IRAM (DGX_GE_STEP) it stays in flash. */
static __attribute__((noinline)) bool code_steps(dgx_ge_actor_t *a, dgx_ge_anim_say_fn say, void *ctx)
{
    const dgx_ge_anim_t *anim   = a->anim;
    int                  waited = 0; /* the events at once that waited at the command before: more now, its say gave one */
    for (int n = 0; n < MAX_STEPS_WITHOUT_FRAME; ++n) {
        if (a->now[0] || waited) {
            /*
             * the game answered what it was told with an event at once: the new script from here, the rest of this
             * step not made; more than one, the next where the script this one leads to would end the step (a frame,
             * its hold)
             */
            if (now_waiting(a) > waited) take_now(a, false);
            waited = now_waiting(a);
        }
        if (a->pc >= anim->code_size) break;
        const uint8_t *p    = anim->code + a->pc;
        const uint32_t left = anim->code_size - a->pc;
        const unsigned o    = dgx_ge_actor_orient(a); /* its axes as it faces now, after a flip or a turn in this very step too */
        switch (p[0]) {
        case OP_FRAME:
        case OP_FRAME_AT: {
            const bool at = p[0] == OP_FRAME_AT;
            if (left < (at ? 7u : 5u)) goto broken;
            if (a->now[0] && take_now(a, false)) break; /* the next event at once in turn, where this script ends the step */
            a->image    = (int16_t)u16_at(p + 1);
            a->image_dx = at ? (int8_t)p[5] : 0;
            a->image_dy = at ? (int8_t)p[6] : 0;
            a->due_ms += u16_at(p + 3);
            a->pc += at ? 7 : 5;
            return true;
        }
        case OP_DX:
        case OP_DY: {
            if (left < 2) goto broken;
            int32_t dx = p[0] == OP_DX ? (int8_t)p[1] * 256 : 0, dy = p[0] == OP_DY ? (int8_t)p[1] * 256 : 0;
            dgx_ge_orient_apply(o, &dx, &dy);
            a->x += dx, a->y += dy;
            a->path_x += dx, a->path_y += dy; /* a path goes on from the new place */
            a->pc += 2;
            break;
        }
        case OP_FLIP:
            a->flip = !a->flip;
            a->pc += 1;
            break;
        case OP_ROTATE:
            if (left < 2) goto broken;
            a->turn = (uint8_t)((((p[1] & 4u) ? 0u : a->turn) + p[1]) & 3u);
            a->pc += 2;
            break;
        case OP_ROTATE_X:
            if (left < 3 || 2u + 1 + p[2] > left) goto broken;
            a->turn = (uint8_t)((((p[1] & 4u) ? 0u : a->turn) + quarters_of(eval(a, p + 2, 0))) & 3u);
            a->pc += 2 + 1 + p[2];
            break;
        case OP_SET:
        case OP_ADD: {
            if (left < 4 || p[1] >= anim->params) goto broken;
            const int64_t v = (int16_t)u16_at(p + 2) + (p[0] == OP_ADD ? (int64_t)a->params[p[1]] : 0);
            a->pc += 4;
            set_param(a, p[1], v, say, ctx);
            break;
        }
        case OP_VELOCITY:
        case OP_ACCEL: {
            if (left < 5) goto broken;
            int32_t x = (int16_t)u16_at(p + 1) * 256, y = (int16_t)u16_at(p + 3) * 256;
            dgx_ge_orient_apply(o, &x, &y);
            if (a->path) a->ax = a->ay = 0; /* out of a path: on as it went */
            a->path = 0;
            if (p[0] == OP_VELOCITY) a->vx = x, a->vy = y;
            else a->ax = x, a->ay = y;
            a->pc += 5;
            break;
        }
        case OP_VELOCITY_X:
        case OP_ACCEL_X:
        case OP_PATH: {
            if (left < 2 || 1u + 1 + p[1] >= left || 1u + 1 + p[1] + 1 + p[2 + p[1]] > left) goto broken;
            const uint8_t *ex = p + 1, *ey = ex + 1 + ex[0];
            const uint32_t size = 1 + 1 + ex[0] + 1 + ey[0];
            if (p[0] == OP_PATH) {
                begin_path(a, (uint16_t)(a->pc + 1)); /* its x, right after the op */
            } else {
                int32_t x = (int32_t)lroundf(eval(a, ex, 0) * 256.0f), y = (int32_t)lroundf(eval(a, ey, 0) * 256.0f);
                dgx_ge_orient_apply(o, &x, &y);
                if (a->path) a->ax = a->ay = 0;
                a->path = 0;
                if (p[0] == OP_VELOCITY_X) a->vx = x, a->vy = y;
                else a->ax = x, a->ay = y;
            }
            a->pc += size;
            break;
        }
        case OP_SET_X:
        case OP_ADD_X: {
            if (left < 3 || p[1] >= anim->params || 2u + 1 + p[2] > left) goto broken;
            const int64_t v = (int64_t)param_of(eval(a, p + 2, 0)) + (p[0] == OP_ADD_X ? a->params[p[1]] : 0);
            a->pc += 2 + 1 + p[2];
            set_param(a, p[1], v, say, ctx);
            break;
        }
        case OP_SET_VAR:
        case OP_ADD_VAR: {
            if (left < 3 || 2u + 1 + p[2] > left) goto broken;
            const int32_t v = param_of(eval(a, p + 2, 0));
            a->pc += 2 + 1 + p[2];
            /* written by a step of the game, heard or not; a rehearsal (a thing made again from its record) writes none */
            dgx_ge_vars_t *vars = dgx_ge_game_vars;
            if (stepping->rehearsal || !vars || p[1] >= vars->count) break;
            const int32_t was = vars->values[p[1]];
            dgx_ge_var_set(vars, p[1], (int64_t)v + (p[0] == OP_ADD_VAR ? was : 0));
            if (say && vars->values[p[1]] != was) say(a, DGX_GE_ANIM_VAR, p[1], a->due_ms, ctx);
            break;
        }
        case OP_BRANCH:
            a->pc += 1;
            take_pending(a, false);
            break;
        case OP_GOTO:
            if (left < 3) goto broken;
            if (!take_pending(a, true)) a->pc = u16_at(p + 1);
            break;
        case OP_SCRIPT:
            if (left < 2 || p[1] >= anim->scripts) goto broken;
            if (!take_pending(a, true)) enter(a, p[1]);
            break;
        case OP_HOLD:
            if (take_pending(a, true) || (a->now[0] && take_now(a, true))) break;
            a->holding = true;
            return false;
        case OP_SIGNAL:
        case OP_SOUND:
            if (left < 2) goto broken;
            a->pc += 2;
            if (say) say(a, p[0] == OP_SIGNAL ? DGX_GE_ANIM_SIGNAL : DGX_GE_ANIM_SOUND, p[1], a->due_ms, ctx);
            break;
        case OP_MUSIC:
        case OP_MUSIC_LEVEL:
            if (left < 4) goto broken;
            a->pc += 4;
            said_args[0] = u16_at(p + 2); /* the time of the fade, of the change of level */
            if (say) say(a, p[0] == OP_MUSIC ? DGX_GE_ANIM_MUSIC : DGX_GE_ANIM_MUSIC_LEVEL, p[1], a->due_ms, ctx);
            break;
        case OP_CONTACT_MASK:
        case OP_CONTACT_FIRST: {
            const unsigned size = p[0] == OP_CONTACT_FIRST ? 7u : 6u;
            if (left < size) goto broken;
            const uint8_t mask = p[1], from = p[2], reach = p[3], on = p[4], off = p[5], first = p[0] == OP_CONTACT_FIRST ? p[6] : 0;
            a->pc += (uint16_t)size;
            watch_mask(a, mask, from, reach, on, off, first);
            break;
        }
        case OP_CONTACT:
            if (left < 3) goto broken;
            look_for_contacts(a, p[1] != 0, p[2]);
            a->pc += 3;
            break;
        case OP_MASKS:
            if (left < 3) goto broken;
            set_masks(a, u16_at(p + 1));
            a->pc += 3;
            break;
        case OP_CARRY:
            if (left < 4) goto broken;
            dgx_ge_actor_carry(a, p[1], u16_at(p + 2) == 0xFFFF ? -1 : (int16_t)u16_at(p + 2));
            a->pc += 4;
            break;
        case OP_RELEASE: {
            if (left < 3 || left < 4u + p[2] || left < 4u + p[2] + p[3 + p[2]]) goto broken;
            const uint8_t *ex = p + 2, *ey = ex + 1 + ex[0];
            a->pc += (uint16_t)(2 + 1 + ex[0] + 1 + ey[0]);
            if (slot_of(a, p[1]) < 0) break; /* nothing held there: nothing let go, its velocity not worked out (rnd) */
            const int32_t rx = (int32_t)lroundf(eval(a, ex, 0)), ry = (int32_t)lroundf(eval(a, ey, 0));
            if (let_go(a, p[1], rx, ry) && say) say(a, DGX_GE_ANIM_RELEASE, p[1], a->due_ms, ctx);
            break;
        }
        case OP_SHOOT: {
            if (left < 5 || left < 6u + p[4] || left < 6u + p[4] + p[5 + p[4]]) goto broken;
            const uint8_t *ex = p + 4, *ey = ex + 1 + ex[0];
            const int32_t  sx = (int32_t)lroundf(eval(a, ex, 0)), sy = (int32_t)lroundf(eval(a, ey, 0));
            a->pc += (uint16_t)(4 + 1 + ex[0] + 1 + ey[0]);
            if (shoot(a, u16_at(p + 2), sx, sy) && say) say(a, DGX_GE_ANIM_SHOOT, p[1], a->due_ms, ctx);
            break;
        }
        case OP_STOW:
            if (left < 2) goto broken;
            a->pc += 2;
            dgx_ge_pockets_stow(a, p[1]);
            break;
        case OP_DRAW:
            if (left < 4) goto broken;
            a->pc += 4;
            dgx_ge_pockets_draw(a, p[1], u16_at(p + 2), a->due_ms);
            break;
        case OP_FRAME_X: {
            if (left < 4 || left < 4u + p[3]) goto broken;
            if (a->now[0] && take_now(a, false)) break;
            const long image = lroundf(eval(a, p + 3, 0));
            a->image    = (int16_t)(image < 0 ? -1 : image > INT16_MAX ? INT16_MAX : image);
            a->image_dx = a->image_dy = 0;
            a->due_ms += u16_at(p + 1);
            a->pc += (uint16_t)(3 + 1 + p[3]);
            return true;
        }
        case OP_FRAME_MS: {
            if (left < 4 || left < 5u + p[3] || left < 5u + p[3] + p[4 + p[3]]) goto broken;
            if (a->now[0] && take_now(a, false)) break;
            const uint8_t *pic = p + 3, *ms = pic + 1 + pic[0];
            const long     image = lroundf(eval(a, pic, 0));
            const float    t     = eval(a, ms, 0); /* not a number: 1 */
            a->image    = (int16_t)(image < 0 ? -1 : image > INT16_MAX ? INT16_MAX : image);
            a->image_dx = (int8_t)p[1];
            a->image_dy = (int8_t)p[2];
            a->due_ms += t >= 65535.0f ? 65535u : t >= 1.0f ? (uint32_t)lroundf(t) : 1u;
            a->pc += (uint16_t)(3 + 1 + pic[0] + 1 + ms[0]);
            return true;
        }
        case OP_KEEP:
            a->keep = true;
            a->pc += 1;
            break;
        case OP_GOTO_IF: {
            if (left < 5 || left < 5u + p[4] || (p[1] && u16_at(p + 2) >= anim->scripts)) goto broken;
            if (eval(a, p + 4, 0) == 0) {
                a->pc += (uint16_t)(4 + 1 + p[4]);
                break;
            }
            /* as goto: a transition waiting for the end is taken here instead */
            if (take_pending(a, true)) break;
            if (p[1]) enter(a, u16_at(p + 2));
            else a->pc = u16_at(p + 2);
            break;
        }
        case OP_TIMER:
            if (left < 3 || p[1] > 3) goto broken;
            a->pc += 3;
            if (say) say(a, (dgx_ge_anim_say_t)(DGX_GE_ANIM_TIMER_START + p[1]), p[2], a->due_ms, ctx);
            break;
        case OP_TELL:
            if (left < 3) goto broken;
            a->pc += 3;
            if (say && p[2] != 0xFF) say(a, DGX_GE_ANIM_TELL, p[2], a->due_ms, ctx);
            break;
        case OP_TINT: {
            if (left < 3 || 2u + p[2] >= left || 2u + p[2] + 1 + p[3 + p[2]] > left) goto broken;
            const uint8_t *rgb = p + 2, *amount = rgb + 1 + rgb[0];
            const float    c = eval(a, rgb, 0), k = eval(a, amount, 0);
            tint_numbers(said_args, c, k);
            a->pc += (uint16_t)(2 + 1 + rgb[0] + 1 + amount[0]);
            if (say) say(a, DGX_GE_ANIM_TINT, p[1], a->due_ms, ctx);
            break;
        }
        case OP_CELL: {
            if (left < 3 || 3u + p[2] >= left || 3u + p[2] + 1 + p[3 + p[2]] > left) goto broken;
            const uint8_t *cell = p + 2, *value = cell + 1 + cell[0];
            said_args[0]         = (int32_t)lroundf(eval(a, cell, 0));
            said_args[1]         = param_of(eval(a, value, 0)); /* for an own param of the cell's life */
            a->pc += (uint16_t)(2 + 1 + cell[0] + 1 + value[0]);
            if (say && p[1] != 0xFF) say(a, DGX_GE_ANIM_CELL, p[1], a->due_ms, ctx);
            break;
        }
        case OP_APPEAR: {
            if (left < 6 || 6u + p[5] >= left || 6u + p[5] + 1 + p[6 + p[5]] > left) goto broken;
            const uint8_t *x = p + 5, *y = x + 1 + x[0];
            const float    at_x = eval(a, x, 0), at_y = eval(a, y, 0);
            appear_numbers(said_args, at_x, at_y, u16_at(p + 1), p[4]);
            a->pc += (uint16_t)(5 + 1 + x[0] + 1 + y[0]);
            const with_t was = appear_with((with_t){0});
            if (say) say(a, DGX_GE_ANIM_APPEAR, p[3], a->due_ms, ctx);
            said_with = was;
            break;
        }
        case OP_SENSE: {
            if (left < 7 || 7u + p[6] + 4 > left) goto broken;
            const uint8_t *where = p + 6, *rexpr = (p[1] & 4) ? where + 1 + where[0] : NULL;
            if (rexpr && (uint32_t)(rexpr - p) + 1 + rexpr[0] + 4 > left) goto broken;
            const uint8_t *outs = rexpr ? rexpr + 1 + rexpr[0] : where + 1 + where[0];
            uint32_t       end   = (uint32_t)(outs - p) + 4;
            for (unsigned k = 0; k < outs[3]; ++k) {
                if (end + 2 > left || end + 2 + p[end + 1] > left) goto broken;
                end += 2 + p[end + 1];
            }
            const bool cells = p[1] & 1;
            /* the radius: as written, or worked out now (hungry, it smells farther) */
            const float          r = rexpr ? eval(a, rexpr, 0) : (float)u16_at(p + 4);
            const dgx_ge_sense_t q = query_of(a, u16_at(p + 2), cells, r, where[0] ? where : NULL, (p[1] & 2) != 0);
            dgx_ge_sensed_t      f;
            int32_t              got[3];
            const bool           found = sense(a, &q, &f, got);
            for (int k = 0; k < 3; ++k)
                if (outs[k] < anim->params) set_param(a, outs[k], got[k], say, ctx);
            if (found) {
                /* the copies: expressions of its own with its. the one found */
                const dgx_ge_its_t  w   = its_of(a, &f, cells);
                const dgx_ge_its_t *was = dgx_ge_expr_its;
                for (uint32_t at = (uint32_t)(outs - p) + 4; at < end; at += 2 + p[at + 1]) {
                    dgx_ge_expr_its = &w;
                    const float v   = eval(a, p + at + 1, 0);
                    dgx_ge_expr_its = was;
                    if (p[at] < anim->params) set_param(a, p[at], param_of(v), say, ctx);
                }
            }
            a->pc += (uint16_t)end;
            break;
        }
        case OP_STEER: {
            if (left < 4 || p[1] > STEER_WANDER || p[3] > STEER_EXPRS) goto broken;
            float    v[STEER_EXPRS] = {0};
            uint32_t at = 4;
            for (unsigned k = 0; k < p[3]; ++k) {
                if (at >= left || at + 1 + p[at] > left) goto broken;
                v[k] = eval(a, p + at, 0);
                at += 1 + p[at];
            }
            a->pc += (uint16_t)at;
            const bool kept = p[1] == STEER_WANDER && p[2] < anim->params; /* the angle in a param */
            const int  deg  = p[1] == STEER_WANDER ? wander(kept ? a->params[p[2]] : 0, v[2]) : 0;
            float      vx, vy;
            steered(a, p[1], v, deg, &vx, &vy);
            if (kept) set_param(a, p[2], deg, say, ctx);
            go_steered(a, o, vx, vy);
            break;
        }
        case OP_APPEAR_WITH: {
            if (left < 6 || 6u + p[5] >= left || 6u + p[5] + 1 + p[6 + p[5]] >= left) goto broken;
            const uint8_t *x = p + 5, *y = x + 1 + x[0], *with = y + 1 + y[0];
            uint32_t       end = (uint32_t)(with - p) + 1;
            for (unsigned k = 0; k < with[0]; ++k) {
                if (end + 2 > left || end + 2 + p[end + 1] > left) goto broken;
                end += 2 + p[end + 1];
            }
            const float at_x = eval(a, x, 0), at_y = eval(a, y, 0);
            appear_numbers(said_args, at_x, at_y, u16_at(p + 1), p[4]);
            a->pc += (uint16_t)end;
            const with_t was = appear_with((with_t){.code = with + 1, .count = with[0], .by = a});
            if (say) say(a, DGX_GE_ANIM_APPEAR, p[3], a->due_ms, ctx);
            said_with = was;
            break;
        }
        case OP_VANISH:
            a->pc += 1;
            if (say) say(a, DGX_GE_ANIM_VANISH, 0, a->due_ms, ctx);
            break;
        case OP_PRESS:
        case OP_CLEAR: {
            if (left < 2 || 2u + p[1] > left) goto broken;
            said_args[0] = (int32_t)lroundf(eval(a, p + 1, 0)), said_args[1] = 0;
            a->pc += (uint16_t)(2 + p[1]);
            if (say) say(a, p[0] == OP_PRESS ? DGX_GE_ANIM_PRESS : DGX_GE_ANIM_CLEAR, 0, a->due_ms, ctx);
            break;
        }
        case OP_HITS:
            if (left < 2 || left < 2u + HIT_BYTES * p[1]) goto broken;
            a->hits = (uint16_t)(a->pc + 1);
            a->pc += (uint16_t)(2 + HIT_BYTES * p[1]);
            break;
        default: goto broken;
        }
    }
broken:
    /* a script that runs past its code or never shows a frame stops where it is; the events at once waiting are passed by */
    a->holding = true;
    memset(a->now, 0, sizeof(a->now));
    return false;
}
#endif

DGX_GE_STEP static bool make_steps(dgx_ge_actor_t *a, dgx_ge_anim_say_fn say, void *ctx)
{
#if DGX_GE_TCL
    if (IS_TCL(a->anim)) return tcl_steps(a);
#endif
#if DGX_GE_ANIM
    return code_steps(a, say, ctx);
#endif
}

/* Steps up to the next frame, made at the moment due_ms. False when the actor holds. */
DGX_GE_STEP static bool step(dgx_ge_actor_t *a, dgx_ge_anim_say_fn say, void *ctx, bool rehearsal)
{
    in_step_t me = {.actor = a, .up = stepping, .rehearsal = rehearsal, .say = say, .ctx = ctx};
    stepping     = &me;
#if DGX_GE_TCL
    const asked_t was = asked; /* a step made inside a call for an answer is a step all the same */
    asked             = (asked_t){0};
#endif
    const bool shows = make_steps(a, say, ctx);
#if DGX_GE_TCL
    asked = was;
#endif
    stepping     = me.up;
    return shows;
}

#if DGX_GE_TCL
dgx_tcl_light_status_t dgx_ge_actor_tcl_talk(dgx_ge_actor_t *self, dgx_ge_anim_say_fn say, void *ctx, int32_t *value)
{
    in_step_t     me  = {.actor = self, .up = stepping, .say = say, .ctx = ctx};
    const asked_t was = asked;
    stepping          = &me;
    asked             = (asked_t){.what = ASK_TALK, .of = self};

    const dgx_tcl_light_status_t done = dgx_tcl_light_resume(self->anim->tcl, &self->steps.light, self, DGX_GE_TCL_STEPS, value);
    if (done != DGX_TCL_LIGHT_PAUSED && done != DGX_TCL_LIGHT_ENDED && asked.wrote)
        ESP_LOGE("dgx-ge", "a dialog writes %s while the method of a choice with settings is run again: only questions and answers may stand there", asked.wrote);
    dgx_ge_actor_tcl_tell_changes(self);
    asked    = was;
    stepping = me.up;
    return done;
}
#endif

DGX_GE_STEP int32_t dgx_ge_anim_initial(const dgx_ge_anim_t *kind, int param)
{
#if DGX_GE_TCL
    if (IS_TCL(kind)) return (int32_t)u32_at(kind->initial32 + 4 * param); /* a kind of Tcl keeps them whole */
#endif
    return (int16_t)u16_at(kind->initial + 2 * param);
}

DGX_GE_STEP void dgx_ge_actor_start(dgx_ge_actor_t *actor, const dgx_ge_anim_t *anim, int script, int x, int y, uint32_t now_ms)
{
    memset(actor, 0, sizeof(*actor));
    actor->anim     = anim;
    actor->image    = -1;
    actor->x        = x * 256;
    actor->y        = y * 256;
    actor->due_ms   = now_ms;
    actor->moved_ms  = now_ms;
    actor->looked_ms = now_ms;
    for (int i = 0; i < anim->params; ++i) actor->params[i] = dgx_ge_anim_initial(anim, i);
    for (int i = 0; i < DGX_GE_ANIM_CARRIED; ++i) actor->carried[i] = -1;
    actor->amount         = 1;
    actor->released.image = -1;
    actor->contact_event  = 0xFF;
    for (int i = 0; i < DGX_GE_ANIM_CONTACTS; ++i) actor->contacts[i].mask = 0xFF;
    if (script < 0 || script >= anim->scripts) {
        actor->holding = true;
        return;
    }
    enter(actor, script);
}

/*
 * A contact as it was dealt with: the actor at that moment. Found again with
 * the actor exactly as it was (the game put it back at the moment it touched
 * and changed nothing), it would be found for ever: that is an error of the
 * game's handler, told in the log once, and the actor is left at rest where
 * it touched, not taken through. Nothing else stops a look: a ball that
 * bounces forty times on the way to now bounces forty times, each at its
 * moment.
 */
typedef struct {
    bool     any;
    uint32_t ms;
    int32_t  x, y, vx, vy;
    uint16_t pc;
#if DGX_GE_TCL
    uint16_t made; /* of a kind of Tcl, in place of pc: its place in the script, by the frames shown in it */
#endif
    uint8_t  script;
} seen_t;

DGX_GE_STEP static seen_t seen_of(const dgx_ge_actor_t *a)
{
    return (seen_t){.any = true, .ms = a->moved_ms, .x = a->x, .y = a->y, .vx = a->vx, .vy = a->vy, .pc = a->pc,
#if DGX_GE_TCL
                    .made = a->made,
#endif
                    .script = a->script};
}

DGX_GE_STEP static bool seen_again(const seen_t *s, const dgx_ge_actor_t *a)
{
#if DGX_GE_TCL
    if (a->anim->is_tcl && s->made != a->made) return false;
#endif
    return s->any && s->ms == a->moved_ms && s->x == a->x && s->y == a->y && s->vx == a->vx && s->vy == a->vy && s->pc == a->pc &&
           s->script == a->script;
}

/*
 * Look for a contact where the motion has come to. Going in: the terrain says
 * what follows; if the game put the actor back to the moment it touched, it
 * moves on from there to here and is looked at again. If the script names an
 * event for a contact, it is sent at the moment of the contact, the actor put
 * there: true, time has gone back to it.
 */
static bool send_event(dgx_ge_actor_t *actor, int event, uint32_t now_ms, dgx_ge_anim_say_fn say, void *ctx, bool rehearsal);

DGX_GE_STEP static bool look_point(dgx_ge_actor_t *a, seen_t *last, dgx_ge_anim_say_fn say, void *ctx, bool rehearsal)
{
    const dgx_ge_terrain_t *w = a->terrain;
    if (!a->contact || !w || !w->touches) {
        a->looked_ms = a->moved_ms;
        return false;
    }
    for (;;) {
        dgx_ge_contact_t c   = {0};
        const bool       in  = w->touches(a, a->x, a->y, &c, w->ctx);
        const uint32_t   now = a->moved_ms;
        if (!in || a->touching) {
            a->touching  = in;
            a->looked_ms = now;
            return false;
        }
        if (seen_again(last, a)) {
            /* the same contact once more, nothing changed by the game: at rest from the moment it touched, told once */
            static bool told;
            if (!told) ESP_LOGE("dgx-ge", "contact: the game put the actor back as it was; it rests at the surface");
            told = true;
            c.from_ms = a->looked_ms, c.to_ms = now;
            dgx_ge_contact_refine(a, &c);
            int32_t x, y, vx, vy;
            dgx_ge_actor_state_at(a, c.from_ms, &x, &y, &vx, &vy);
            dgx_ge_actor_restart(a, c.from_ms, x, y, 0, 0);
            a->ax = a->ay = 0;
            a->touching  = false;
            a->looked_ms = c.from_ms;
            move_to(a, now);
            return false;
        }
        *last       = seen_of(a);
        c.from_ms   = a->looked_ms;
        c.to_ms     = now;
        a->touching = true;
        if (w->contact) w->contact(a, &c, w->ctx);
        if (a->moved_ms == now && a->contact_event != 0xFF) {
            /* the script names an event for it: put where it touched, at that moment, and the matrix says what follows */
            dgx_ge_contact_refine(a, &c);
            int32_t x, y, vx, vy;
            dgx_ge_actor_state_at(a, c.to_ms, &x, &y, &vx, &vy);
            dgx_ge_actor_restart(a, c.to_ms, x, y, vx, vy);
            a->looked_ms = c.to_ms;
            send_event(a, a->contact_event, c.to_ms, say, ctx, rehearsal);
            return true;
        }
        if (a->moved_ms == now) {
            a->looked_ms = now;
            return false; /* left where it is */
        }
        /* put back to the moment it touched: on from there, and looked at again */
        a->touching  = false;
        a->looked_ms = a->moved_ms;
        move_to(a, now);
    }
}

/*
 * The masks watched (contact <mask> <side> on/off): one that touches now and
 * did not at the last look, or the other way round, changed somewhere
 * between; the first ms it is so is found by halving, the actor put there
 * and told the event at that moment: true, time has gone back. A change
 * with no event named is only noted.
 */
DGX_GE_STEP static bool look_masks(dgx_ge_actor_t *a, dgx_ge_anim_say_fn say, void *ctx, bool rehearsal)
{
    if (!a->terrain || !a->terrain->sides) return false;
    for (int i = 0; i < DGX_GE_ANIM_CONTACTS; ++i) {
        if (a->contacts[i].mask == 0xFF) continue;
        const uint8_t now = sides_now(a, a->x, a->y, i), was = a->contacts[i].was;
        a->contacts[i].was = now;
        if (was == 0xFF && !now && a->contacts[i].first && a->contacts[i].off != 0xFF && nothing_near(a, i)) {
            /* begun before the terrain was given, over nothing: lost now, at its first look with one */
            send_event(a, a->contacts[i].off, a->moved_ms, say, ctx, rehearsal);
            return true;
        }
        if (was == 0xFF || !now == !was) continue;
        const uint8_t sent = now ? a->contacts[i].on : a->contacts[i].off;
        if (sent == 0xFF) continue;
        uint32_t lo = a->looked_ms, hi = a->moved_ms;
        while ((int32_t)(hi - lo) > 1) {
            const uint32_t mid = lo + (hi - lo) / 2;
            int32_t        x, y, vx, vy;
            dgx_ge_actor_state_at(a, mid, &x, &y, &vx, &vy);
            if (!sides_now(a, x, y, i) == !now) hi = mid;
            else lo = mid;
        }
        if ((int32_t)(a->moved_ms - hi) > 0) {
            int32_t x, y, vx, vy;
            dgx_ge_actor_state_at(a, hi, &x, &y, &vx, &vy);
            dgx_ge_actor_restart(a, hi, x, y, vx, vy);
            a->looked_ms = hi;
        }
        send_event(a, sent, hi, say, ctx, rehearsal);
        return true;
    }
    return false;
}

/* A look, where the motion has come to: the masks watched first (they need the last look as it was), then the point. */
DGX_GE_STEP static bool look(dgx_ge_actor_t *a, seen_t *last, dgx_ge_anim_say_fn say, void *ctx, bool rehearsal)
{
    if (look_masks(a, say, ctx, rehearsal)) return true;
    return look_point(a, last, say, ctx, rehearsal);
}

DGX_GE_STEP void dgx_ge_actor_state_at(const dgx_ge_actor_t *a, uint32_t ms, int32_t *x, int32_t *y, int32_t *vx, int32_t *vy)
{
    if (a->path) {
        path_at(a, ms, x, y, vx, vy);
        return;
    }
    /*
     * From where the motion has come to, forward or back: exact both ways, so
     * a moment between the last look and now is where the actor was then to
     * the unit, and a point just out of a floor at the look is out of it (a
     * game putting the actor back there does not put it into the floor).
     */
    const int32_t dt = (int32_t)(ms - a->moved_ms);
    int32_t       rx = a->rest_x, ry = a->rest_y, rvx = a->rest_vx, rvy = a->rest_vy;
    *x = a->x, *y = a->y, *vx = a->vx, *vy = a->vy;
    axis_on(x, &rx, vx, &rvx, a->ax, dt);
    axis_on(y, &ry, vy, &rvy, a->ay, dt);
}

void dgx_ge_contact_refine(const dgx_ge_actor_t *a, dgx_ge_contact_t *c)
{
    const dgx_ge_terrain_t *w = a->terrain;
    if (!w || !w->touches) return;
    uint32_t lo = c->from_ms, hi = c->to_ms;
    while ((int32_t)(hi - lo) > 1) {
        const uint32_t   mid = lo + (hi - lo) / 2;
        int32_t          x, y, vx, vy;
        dgx_ge_contact_t probe = *c;
        dgx_ge_actor_state_at(a, mid, &x, &y, &vx, &vy);
        if (w->touches(a, x, y, &probe, w->ctx)) {
            hi = mid;
            probe.from_ms = c->from_ms, probe.to_ms = c->to_ms;
            *c = probe;
        } else {
            lo = mid;
        }
    }
    c->from_ms = lo;
    c->to_ms   = hi;
}

bool dgx_ge_terrain_ray(const dgx_ge_terrain_t *t, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int step, dgx_ge_contact_t *hit)
{
    if (!t) return false;
    if (t->ray) return t->ray(x0, y0, x1, y1, hit, t->ctx);
    if (!t->touches) return false;
    const float dx = (float)(x1 - x0), dy = (float)(y1 - y0), length = sqrtf(dx * dx + dy * dy) / 256.0f;
    const int   n  = step > 0 ? (int)ceilf(length / (float)step) : 1;
    float       clear = 0;
    for (int i = 0; i <= n; ++i) {
        const float f = n ? (float)i / (float)n : 0;
        if (!t->touches(NULL, x0 + (int32_t)lroundf(dx * f), y0 + (int32_t)lroundf(dy * f), hit, t->ctx)) {
            clear = f;
            continue;
        }
        /* between the last step clear and this one, to a point */
        float solid = f;
        while ((solid - clear) * length > 1.0f) {
            const float      mid = (clear + solid) / 2;
            dgx_ge_contact_t probe;
            if (t->touches(NULL, x0 + (int32_t)lroundf(dx * mid), y0 + (int32_t)lroundf(dy * mid), &probe, t->ctx)) {
                solid = mid;
                *hit  = probe;
            } else {
                clear = mid;
            }
        }
        return true;
    }
    return false;
}

void dgx_ge_actor_shift(dgx_ge_actor_t *a, int dx, int dy)
{
    a->x -= dx * 256, a->y -= dy * 256;
    a->path_x -= dx * 256, a->path_y -= dy * 256;
    a->entered_x -= dx * 256, a->entered_y -= dy * 256; /* where it entered its script is in the same scene */
}

void dgx_ge_actor_restart(dgx_ge_actor_t *a, uint32_t at_ms, int32_t x, int32_t y, int32_t vx, int32_t vy)
{
    a->x        = x;
    a->y        = y;
    a->vx       = vx;
    a->vy       = vy;
    a->rest_x = a->rest_y = a->rest_vx = a->rest_vy = 0;
    a->path     = 0;
    a->moved_ms = at_ms;
}

DGX_GE_STEP static void advance(dgx_ge_actor_t *actor, uint32_t now_ms, dgx_ge_anim_say_fn say, void *ctx, bool rehearsal)
{
    seen_t last = {0};
    /* a contact that sends an event goes back to its moment: from there on again */
    do {
        while (!actor->holding && (int32_t)(now_ms - actor->due_ms) >= 0) {
            move_to(actor, actor->due_ms);
            if (look(actor, &last, say, ctx, rehearsal)) continue;
            if (!step(actor, say, ctx, rehearsal)) break;
        }
        move_to(actor, now_ms);
    } while (look(actor, &last, say, ctx, rehearsal));
}

DGX_GE_STEP void dgx_ge_actor_advance(dgx_ge_actor_t *actor, uint32_t now_ms, dgx_ge_anim_say_fn say, void *ctx)
{
    advance(actor, now_ms, say, ctx, false);
}

void dgx_ge_actor_rehearse(dgx_ge_actor_t *actor, uint32_t now_ms)
{
    advance(actor, now_ms, NULL, NULL, true);
}

DGX_GE_STEP bool dgx_ge_actor_event(dgx_ge_actor_t *actor, int event, uint32_t now_ms, dgx_ge_anim_say_fn say, void *ctx)
{
    return send_event(actor, event, now_ms, say, ctx, false);
}

bool dgx_ge_take_rule(const dgx_ge_anim_t *kind, int event, dgx_ge_take_t *take)
{
    if (!kind || !kind->takes || event < 0 || event > 254) return false;
    const uint8_t *rules = kind->takes + 1;
    int            count = kind->takes[0];
#if DGX_GE_TCL
    if (IS_TCL(kind)) rules = kind->takes, count = kind->take_count;
#endif
    for (int i = 0; i < count; ++i) {
        const uint8_t *t = rules + 6 * i;
        if (t[0] != event || t[1] == DGX_GE_TAKE_NONE || t[1] > DGX_GE_TAKE_SEARCH) continue;
        const uint16_t talk = u16_at(t + 4);
        *take = (dgx_ge_take_t){.how = t[1], .point = t[2] == 0xFF ? -1 : t[2], .event = t[3] == 0xFF ? -1 : t[3], .talk = talk == 0xFFFF ? -1 : talk};
        return true;
    }
    return false;
}

/*
 * These buttons used (bits 30 and 31 the arrow forward and back), as dgx_ge_input_use: of those held. Forward and back by the
 * way it faces now: after an event, the way the script it went into turned it.
 */
DGX_GE_STEP static void use_keys(const dgx_ge_actor_t *actor, dgx_ge_input_t *input, uint32_t keys)
{
    const uint32_t named = (keys & ~(USE_FWD | USE_BACK)) | ((keys & USE_FWD) ? dgx_ge_expr_arrow(actor, false) : 0) |
                           ((keys & USE_BACK) ? dgx_ge_expr_arrow(actor, true) : 0);
    input->used |= named & input->held;
}

#if DGX_GE_TCL
/*
 * The rules of keys of a kind of Tcl being run: whose buttons, the moment of the tick, who hears its signals, whether an
 * event it sent was taken. One is run inside another when a step an event leads to makes the game look at the buttons of
 * another actor; while a method is asked for its rules (ASK_KEYS), it is the one of this.
 */
typedef struct {
    dgx_ge_input_t    *input;
    uint32_t           now_ms;
    dgx_ge_anim_say_fn say;
    void              *ctx;
    bool               sent;
} control_t;
static control_t *controlling;

DGX_GE_STEP uint32_t dgx_ge_actor_tcl_moment(const dgx_ge_actor_t *a)
{
    return dgx_ge_actor_tcl_asked(a) == ASK_KEYS ? controlling->now_ms : a->due_ms;
}

DGX_GE_STEP void dgx_ge_actor_tcl_send(dgx_ge_actor_t *a, int event)
{
    control_t *c = controlling;
    c->sent |= dgx_ge_actor_event(a, event, c->now_ms, c->say, c->ctx);
}

DGX_GE_STEP void dgx_ge_actor_tcl_use(dgx_ge_actor_t *a, uint32_t keys)
{
    use_keys(a, controlling->input, keys);
}

DGX_GE_STEP void dgx_ge_actor_tcl_signal(dgx_ge_actor_t *a, uint8_t number)
{
    const control_t *c = controlling;
    if (c->say) c->say(a, DGX_GE_ANIM_SIGNAL, number, c->now_ms, c->ctx);
}

/* The method of the rules of the script it is in, run to its end; an error in it (told by the interpreter) ends them, what they have done stays. */
DGX_GE_STEP static bool tcl_control(dgx_ge_actor_t *a, dgx_ge_input_t *input, uint32_t now_ms, dgx_ge_anim_say_fn say, void *ctx)
{
    const dgx_ge_anim_t *anim = a->anim;
    const unsigned       rules = anim->key_methods ? u16_at(anim->key_methods + 2 * a->script) : 0;
    if (!rules) return false;
    control_t                   me     = {.input = input, .now_ms = now_ms, .say = say, .ctx = ctx};
    control_t *const            up     = controlling;
    const dgx_ge_input_t *const before = dgx_ge_expr_input;
    dgx_tcl_number_t            got;
    bool                        number;

    controlling       = &me;
    dgx_ge_expr_input = input;
    tcl_called(a, dgx_tcl_proc_at(anim->tcl, anim->unit, rules - 1), NULL, 0, ASK_KEYS, &number, &got);
    dgx_ge_expr_input = before;
    controlling       = up;
    return me.sent;
}
#endif

DGX_GE_STEP bool dgx_ge_actor_control(dgx_ge_actor_t *actor, dgx_ge_input_t *input, uint32_t now_ms, dgx_ge_anim_say_fn say, void *ctx)
{
    const dgx_ge_anim_t *anim = actor->anim;
#if DGX_GE_TCL
    if (anim && IS_TCL(anim)) return input && actor->script < anim->scripts && tcl_control(actor, input, now_ms, say, ctx);
#endif
#if !DGX_GE_ANIM
    return false; /* an actor of no kind */
#else
    if (!anim || !anim->keys || !input || actor->script >= anim->scripts) return false;
    const uint32_t block = u16_at(anim->keys + 2 * actor->script);
    if (!block) return false;
    /* key() of the lines, and of the steps their events make, read this input */
    const dgx_ge_input_t *before = dgx_ge_expr_input;
    dgx_ge_expr_input            = input;
    const uint8_t *p = anim->code + block - 1, *const end = anim->code + anim->code_size;
    bool           sent = false, stop = false;
    while (!stop && p + 4 <= end && p[0] == K_LINE && p + 4 + p[3] <= end) {
        const uint8_t *line = p + 3 + 1 + p[3], *const next = line + u16_at(p + 1);
        if (next > end) break;
        /* its condition, of the actor as it is now: its params, its place, the moment of now */
        bool yes = true;
        if (p[3]) {
            dgx_ge_expr_ctx_t c = ctx_of(actor, 0);
            c.now_ms            = now_ms;
            yes                 = dgx_ge_expr_eval(p + 3, &c) != 0;
        }
        for (const uint8_t *q = line; yes && q < next;) {
            if (q[0] == K_EVENT && q + 2 <= next) {
                sent |= dgx_ge_actor_event(actor, q[1], now_ms, say, ctx);
                q += 2;
            } else if (q[0] == K_USE && q + 5 <= next) {
                use_keys(actor, input, u32_at(q + 1));
                q += 5;
            } else if (q[0] == K_SIGNAL && q + 2 <= next) {
                if (say) say(actor, DGX_GE_ANIM_SIGNAL, q[1], now_ms, ctx);
                q += 2;
            } else if (q[0] == K_STOP) {
                stop = true;
                ++q;
            } else {
                stop = true; /* broken: no more of it */
                break;
            }
        }
        p = next;
    }
    dgx_ge_expr_input = before;
    return sent;
#endif
}

bool dgx_ge_actor_rehearse_event(dgx_ge_actor_t *actor, int event, uint32_t now_ms)
{
    return send_event(actor, event, now_ms, NULL, NULL, true);
}

DGX_GE_STEP static bool send_event(dgx_ge_actor_t *actor, int event, uint32_t now_ms, dgx_ge_anim_say_fn say, void *ctx, bool rehearsal)
{
    const dgx_ge_anim_t *anim = actor->anim;
    if (!anim || event < 0 || event >= anim->events) return false;
    const bool own = dgx_ge_actor_stepping(actor);
    /* sent from what its own step says behind others at once: what it means is of the script those before lead to */
    if (own && actor->now[0]) return wait_now(actor, event);
    const cell_t cell = cell_of(actor, event);
    if (!cell.to) return false;
    /* sent from what its own step says: taken at that step's moment, at its next command (make_steps) */
    if (own && cell.when == DGX_GE_WHEN_NOW) return wait_now(actor, event);
    if (cell.when == DGX_GE_WHEN_NOW || actor->holding) {
        /*
         * from before the moment the motion has come to (a step of another actor, made late in a long call; a
         * game starting a script a tick back): the motion is taken back to it, so the new script begins there in
         * its frames and its place alike (steps made since are not undone)
         */
        if ((int32_t)(now_ms - actor->moved_ms) < 0) {
            move_by(actor, now_ms);
            if ((int32_t)(now_ms - actor->looked_ms) < 0) actor->looked_ms = now_ms;
        }
        /*
         * the steps that were due before now are made first, then the actor goes on in the new script from now: a
         * step due at this very moment comes after the event (as a game's tick looks at its buttons, then steps)
         */
        advance(actor, now_ms - 1, say, ctx, rehearsal);
        actor->due_ms = now_ms;
        enter(actor, cell.to - 1);
        advance(actor, now_ms, say, ctx, rehearsal);
        return true;
    }
    actor->pending      = cell.to;
    actor->pending_when = cell.when;
    return true;
}

bool dgx_ge_actor_hit(const dgx_ge_actor_t *a, int mask, int on_mask, dgx_ge_hit_t *hit)
{
    if (mask < 0 || mask > 15 || on_mask < 0 || on_mask > 15) return false;
#if DGX_GE_TCL
    for (int i = 0; i < a->hit_count; ++i) /* of a kind of Tcl; one of code has none here */
        if (a->hit[i].mask == mask && (a->hit[i].on & 1u << on_mask)) return *hit = a->hit[i], true;
#endif
#if DGX_GE_ANIM
    if (!a->hits) return false;
    const uint8_t *p = a->anim->code + a->hits - 1;
    for (unsigned i = 0; i < p[1]; ++i) {
        const uint8_t *h = p + 2 + i * HIT_BYTES;
        if (h[0] != mask || !(u16_at(h + 1) & 1u << on_mask)) continue;
        *hit = (dgx_ge_hit_t){.mask = h[0], .on = u16_at(h + 1), .damage = (int16_t)u16_at(h + 3), .event = h[5] == 0xFF ? -1 : h[5],
                              .recoil = h[6] == 0xFF ? -1 : h[6]};
        return true;
    }
#endif
    return false;
}

/* ---- the hits of the bodies of actors ---- */

void dgx_ge_collisions_set_actor(struct dgx_ge_collisions *c, int handle, const dgx_ge_pack_t *pack, dgx_ge_actor_t *a, uint16_t owner,
                                 uint16_t side)
{
    if (a->image < 0) {
        dgx_ge_collisions_remove(c, handle);
        return;
    }
    int x, y;
    dgx_ge_actor_picture_at(a, &x, &y);
    const dgx_ge_body_t body = {pack, a->image, x, y, (uint8_t)dgx_ge_actor_orient(a), a->masks};
    dgx_ge_collisions_set(c, handle, &body, owner, side);
    dgx_ge_collisions_actor(c, handle, a);
}

/* A pair of masks of two actors met: the bodies (a the lower), their masks, their actors as they were looked at. */
typedef struct {
    uint16_t        a, b;
    uint8_t         mask_a, mask_b;
    dgx_ge_actor_t *actor_a, *actor_b;
} meeting_t;

#define MEETINGS_AT_HAND 8 /* so many need no heap */

typedef struct {
    const struct dgx_ge_collisions *c;
    meeting_t                      *list;
    meeting_t                       at_hand[MEETINGS_AT_HAND];
    int                             count, room;
    bool                            lost;
} meetings_t;

static void meeting(int ha, int ia, int hb, int ib, const dgx_ge_area_t *areas, int count, void *ctx)
{
    (void)areas, (void)count;
    meetings_t     *m  = ctx;
    dgx_ge_actor_t *aa = dgx_ge_collisions_actor_of(m->c, ha), *ab = dgx_ge_collisions_actor_of(m->c, hb);
    if (!aa || !ab) return; /* a body that is no actor has nothing to send or take */
    if (m->count == m->room) {
        meeting_t *more = malloc((size_t)m->room * 2 * sizeof(meeting_t));
        if (!more) {
            m->lost = true;
            return;
        }
        memcpy(more, m->list, (size_t)m->count * sizeof(meeting_t));
        if (m->list != m->at_hand) free(m->list);
        m->list = more, m->room *= 2;
    }
    m->list[m->count++] = ha < hb ? (meeting_t){(uint16_t)ha, (uint16_t)hb, (uint8_t)ia, (uint8_t)ib, aa, ab}
                                  : (meeting_t){(uint16_t)hb, (uint16_t)ha, (uint8_t)ib, (uint8_t)ia, ab, aa};
}

static int meeting_order(const void *x, const void *y)
{
    const meeting_t *p = x, *q = y;
    if (p->a != q->a) return p->a < q->a ? -1 : 1;
    if (p->b != q->b) return p->b < q->b ? -1 : 1;
    if (p->mask_a != q->mask_a) return p->mask_a < q->mask_a ? -1 : 1;
    return p->mask_b < q->mask_b ? -1 : p->mask_b > q->mask_b;
}

typedef struct {
    struct dgx_ge_collisions *c;
    uint32_t                  now_ms;
    dgx_ge_hit_fn             fn;
    dgx_ge_anim_say_fn        say;
    void                     *ctx;
    int                       sent;
} sending_t;

/* Is the actor still the one of its body? */
static bool still(const struct dgx_ge_collisions *c, int handle, const dgx_ge_actor_t *a)
{
    return dgx_ge_collisions_actor_of(c, handle) == a;
}

/* What a mask of one does to a mask of the other as its script says now; false: the game stopped the hits. */
static bool strike(sending_t *s, int by, dgx_ge_actor_t *a, int mask, int on, dgx_ge_actor_t *b, int on_mask)
{
    dgx_ge_hit_t hit;
    if (!still(s->c, by, a) || !still(s->c, on, b) || !dgx_ge_actor_hit(a, mask, on_mask, &hit)) return true;
    if (s->fn) {
        const dgx_ge_hit_verdict_t v = s->fn(by, a, on, b, &hit, s->ctx);
        if (v == DGX_GE_HIT_STOP) return false;
        if (v != DGX_GE_HIT_SEND) return true;
    }
    if (still(s->c, on, b)) {
        const int p = dgx_ge_collisions_damage_of(s->c, on);
        if (hit.damage && p >= 0 && p < b->anim->params) b->params[p] = dgx_ge_param((int64_t)b->params[p] - hit.damage);
        if (hit.event >= 0) dgx_ge_actor_event(b, hit.event, s->now_ms, s->say, s->ctx);
    }
    if (hit.recoil >= 0 && still(s->c, by, a)) dgx_ge_actor_event(a, hit.recoil, s->now_ms, s->say, s->ctx);
    ++s->sent;
    return true;
}

int dgx_ge_collisions_hits(struct dgx_ge_collisions *c, uint32_t now_ms, dgx_ge_hit_fn fn, dgx_ge_anim_say_fn say, void *ctx)
{
    /* the meetings first, all of them: the events sent may change the bodies, and the order is by handles, not as the look finds them */
    meetings_t m = {.c = c, .room = MEETINGS_AT_HAND};
    m.list       = m.at_hand;
    dgx_ge_collisions_look(c, meeting, &m);
    if (m.lost) ESP_LOGE("dgx-ge", "hits: no memory for more than %d meetings, the rest not sent", m.count);
    qsort(m.list, (size_t)m.count, sizeof(meeting_t), meeting_order);
    sending_t s = {c, now_ms, fn, say, ctx, 0};
    for (int i = 0; i < m.count; ++i) {
        const meeting_t *e = &m.list[i];
        if (!strike(&s, e->a, e->actor_a, e->mask_a, e->b, e->actor_b, e->mask_b) || !strike(&s, e->b, e->actor_b, e->mask_b, e->a, e->actor_a, e->mask_a))
            break;
    }
    if (m.list != m.at_hand) free(m.list);
    return s.sent;
}

bool dgx_ge_actor_carry(dgx_ge_actor_t *a, int point, int picture)
{
    /* the slot of this point, else a free one; none free: it is not kept */
    int slot = slot_of(a, point);
    for (int i = 0; i < DGX_GE_ANIM_CARRIED && slot < 0 && picture >= 0; ++i)
        if (a->carried[i] < 0 && !a->items[i]) slot = i;
    if (slot < 0) return picture < 0;
    a->carried[slot]    = (int16_t)picture;
    a->carried_at[slot] = (uint8_t)point;
    return true;
}

bool dgx_ge_actor_hold(dgx_ge_actor_t *a, int point, dgx_ge_actor_t *thing)
{
    int slot = slot_of(a, point);
    for (int i = 0; i < DGX_GE_ANIM_CARRIED && slot < 0; ++i)
        if (a->carried[i] < 0 && !a->items[i]) slot = i;
    if (slot < 0) return false;
    if (a->items[slot] && a->items[slot] != thing) a->items[slot]->holder = NULL;
    if (thing->holder && thing->holder != a) dgx_ge_actor_drop(thing);
    a->carried_at[slot] = (uint8_t)point;
    a->items[slot]      = thing;
    thing->holder       = a;
    thing->held_at      = (uint8_t)point;
    return true;
}

dgx_ge_actor_t *dgx_ge_actor_held(const dgx_ge_actor_t *a, int point)
{
    const int slot = slot_of(a, point);
    return slot >= 0 ? a->items[slot] : NULL;
}

void dgx_ge_actor_drop(dgx_ge_actor_t *thing)
{
    dgx_ge_actor_t *h = thing->holder;
    if (!h) return;
    for (int i = 0; i < DGX_GE_ANIM_CARRIED; ++i)
        if (h->items[i] == thing) h->items[i] = NULL;
    thing->holder = NULL;
}

int dgx_ge_held_image(const dgx_ge_actor_t *thing)
{
    const int frame = thing->holder ? dgx_ge_actor_carried(thing->holder, thing->held_at) : -1;
    return frame >= 0 ? frame : thing->image;
}

uint16_t dgx_ge_held_masks(const dgx_ge_actor_t *thing)
{
    return thing->holder ? thing->masks & thing->holder->masks : thing->masks;
}

int dgx_ge_actor_carried(const dgx_ge_actor_t *a, int point)
{
    const int slot = slot_of(a, point);
    return slot >= 0 ? a->carried[slot] : -1;
}
