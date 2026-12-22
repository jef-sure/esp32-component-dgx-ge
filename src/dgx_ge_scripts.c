/*
 * The scripts of a pack in Tcl, opened by one call (dgx_ge_scripts.h): the interpreter, the commands of the engine, the
 * variables of the game, the module, its top run.
 */
#if DGX_GE_TCL
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"

#include "dgx_ge_scripts.h"
#include "dgx_ge_script.h"
#include "dgx_ge_actor_tcl.h"
#include "dgx_ge_music_tcl.h"
#include "dgx_ge_timer_tcl.h"

#define PARAM_NAMES_MAGIC   0x4E504744u /* "DGPN" (dgx_ge_pack.h) */
#define PARAM_NAMES_VERSION 1u

enum {
    STRUCT_FIELDS = 255,    /* the most a structure of Tcl has */
    TOP_STEPS     = 100000, /* the steps the top of the files may take, a command or a turn of a loop each: far more than it needs */
};

/* an interpreter of the scripts' own */
typedef struct dgx_ge_scripts_tcl {
    dgx_tcl_t        tcl;
    dgx_tcl_memory_t memory;
} own_t;

/* The scripts refused, the log told why. */
#define REFUSE(...)                                  \
    do {                                             \
        ESP_LOGE("dgx-ge", "scripts: " __VA_ARGS__); \
        return false;                                \
    } while (0)

static uint16_t u16_at(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

static uint32_t u32_at(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* An error of the scripts, in the log. A module without its tables of lines names no line: the chain of calls has the places. */
static void log_error(void *arg, const char *message, const char *file, int line, const char *info)
{
    (void)arg;
    if (line > 0) ESP_LOGE("dgx-ge", "%s:%d: %s", file, line, message);
    else ESP_LOGE("dgx-ge", "%s", info ? info : message);
}

/* the first blob of the pack that begins with these four bytes and has at least 8, NULL none */
static const uint8_t *blob_named(const dgx_ge_pack_t *pack, uint32_t magic, size_t *size)
{
    for (int i = 0; i < pack->blobs; ++i) {
        const uint8_t *p = dgx_ge_pack_blob(pack, i, size);
        if (p && *size >= 8 && u32_at(p) == magic) return p;
    }
    return NULL;
}

#if DGX_GE_ANIM
/* The blob PARAM_NAMES (dgx_ge_pack.h): each of its kinds one of .anim of the pack, with a name for each of its params. */
static bool names_ok(const dgx_ge_pack_t *pack, const uint8_t *p, size_t size)
{
    const uint32_t kinds = u16_at(p + 6), table = 8 + 4 * kinds;
    if (u16_at(p + 4) != PARAM_NAMES_VERSION || table > size) return false;
    for (uint32_t i = 0; i < kinds; ++i) {
        const uint8_t *row = p + 8 + 4 * i;
        const uint32_t id  = u16_at(row);
        uint32_t       at  = u16_at(row + 2);
        size_t         kind_size;
        const uint8_t *kind = dgx_ge_pack_blob(pack, (int)id, &kind_size);
        if (i && id <= u16_at(row - 4)) return false;
        if (!kind || kind_size < 12 || u32_at(kind) != DGX_GE_ANIM_MAGIC || u16_at(kind + 4) >= DGX_GE_ANIM_TCL_VERSION || at < table) return false;
        for (uint32_t params = u16_at(kind + 10); params; --params) {
            const uint8_t *end = at < size ? memchr(p + at, 0, size - at) : NULL;
            if (!end) return false;
            at = (uint32_t)(end - p) + 1;
        }
    }
    return true;
}
#endif

/*
 * The variables of the store as the structure ::game. Its description is made of their names once and stays with the store,
 * so that the interpreter has it as long as the values: one of a game outlives these scripts.
 */
static bool link_variables(dgx_tcl_t *tcl, const dgx_ge_pack_t *pack, dgx_ge_vars_t *vars)
{
    /* the interpreter loads scripts that name ::game with none linked, and an incr then makes a variable nobody else sees */
    size_t         size;
    const uint8_t *blob = blob_named(pack, DGX_GE_VARS_MAGIC, &size);
    const int      has = blob ? u16_at(blob + 6) : 0, given = vars ? vars->count : 0;
    if (has && has != given) REFUSE("the pack has %d variables of the game, %d are given: open its blob VARIABLES with dgx_ge_vars_open()", has, given);
    if (!given) return true;
    if (vars->count > STRUCT_FIELDS) REFUSE("%d variables of the game, scripts of Tcl know %d at most", vars->count, STRUCT_FIELDS);
    if (!vars->names) REFUSE("the pack has not the names of the variables of the game, it was made before kinds of Tcl: make it anew");
    if (!vars->described) {
        struct {
            dgx_tcl_struct_t desc;
            dgx_tcl_field_t  fields[];
        } *made = malloc(sizeof *made + vars->count * sizeof made->fields[0]);
        if (!made) REFUSE("no memory for the variables of the game");
        const char *name = vars->names;
        for (int i = 0; i < vars->count; ++i, name += strlen(name) + 1)
            made->fields[i] = (dgx_tcl_field_t){name, (uint32_t)i * sizeof vars->values[0], sizeof vars->values[0], DGX_TCL_FIELD_INT32};
        made->desc      = (dgx_tcl_struct_t){"game", made->fields, vars->count};
        vars->described = &made->desc;
    }
    return dgx_ge_game_vars_link(tcl, vars, vars->described);
}

/* who hears the errors of an interpreter and what it prints, one arg for both, and how many errors there were as its scripts are opened */
typedef struct {
    dgx_tcl_error_func_t  tell;
    dgx_tcl_output_func_t print;
    void                 *arg;
    int                   errors;
} listener_t;

static void hear_error(void *arg, const char *message, const char *file, int line, const char *info)
{
    listener_t *l = arg;
    l->errors++;
    (l->tell ? l->tell : log_error)(l->arg, message, file, line, info);
}

static void hear_output(void *arg, const char *text, size_t len)
{
    const listener_t *l = arg;
    l->print(l->arg, text, len);
}

/* what goes into an interpreter that is set up: the engine's commands, the variables, the module, its top run to the end */
static bool load(dgx_ge_scripts_t *s, dgx_tcl_t *tcl, const dgx_ge_pack_t *pack, const uint8_t *module, size_t size, dgx_ge_vars_t *vars,
                 const listener_t *heard)
{
    const dgx_tcl_commands_t *const sets[] = {&dgx_ge_tcl_commands, &dgx_ge_tcl_music_commands, &dgx_ge_tcl_timer_commands};
    for (size_t i = 0; i < sizeof sets / sizeof sets[0]; ++i)
        if (dgx_tcl_add_commands(tcl, sets[i], NULL) != DGX_TCL_OK) return false;
    if (!link_variables(tcl, pack, vars) || dgx_tcl_load(tcl, module, size, &s->unit) != DGX_TCL_OK) return false;
    if (dgx_tcl_start(tcl, &s->unit, 0) != DGX_TCL_OK) REFUSE("no memory to run the top of the files");
    const int32_t left = dgx_tcl_step(tcl, 0, TOP_STEPS);
    if (heard->errors) return false;
    if (left >= 0) REFUSE("the top of the scripts does not end: it waits, or goes round for ever");
    return true;
}

bool dgx_ge_scripts_load(dgx_ge_scripts_t *s, struct dgx_tcl_t *tcl, const dgx_ge_pack_t *pack, int blob, dgx_ge_vars_t *vars)
{
    memset(s, 0, sizeof *s);
    size_t         size;
    const uint8_t *module = pack ? dgx_ge_pack_blob(pack, blob, &size) : NULL;
    if (!tcl) REFUSE("no interpreter");
    if (!module) REFUSE("the pack has no blob %d", blob);
    if ((uintptr_t)pack->base & 3) REFUSE("the pack must lie at an address divisible by 4: embed it with dgx_ge_embed_pack()");
#if DGX_GE_ANIM
    size_t         names_size;
    const uint8_t *names = blob_named(pack, PARAM_NAMES_MAGIC, &names_size);
    if (names && !names_ok(pack, names, names_size)) REFUSE("the names of the params of the kinds of .anim are damaged");
#endif

    /*
     * An error at the top of the files is told only to the error function of the interpreter, so it is heard in between.
     * Its output, which has the same arg, goes on to the function of the game. DGX has no call for it: this is the one
     * place that touches a member of its interpreter.
     */
    listener_t heard   = {.tell = tcl->config.error, .print = tcl->config.output, .arg = tcl->config.arg};
    tcl->config.error  = hear_error;
    tcl->config.output = heard.print ? hear_output : NULL;
    tcl->config.arg    = &heard;
    const bool good    = load(s, tcl, pack, module, size, vars, &heard);
    tcl->config.error  = heard.tell;
    tcl->config.output = heard.print;
    tcl->config.arg    = heard.arg;
    if (!good) return memset(s, 0, sizeof *s), false;
    s->tcl  = tcl;
    s->pack = pack;
#if DGX_GE_ANIM
    s->param_names = names;
#endif
    return true;
}

bool dgx_ge_scripts_open(dgx_ge_scripts_t *s, const dgx_ge_pack_t *pack, int blob, size_t memory, dgx_ge_vars_t *vars)
{
    memset(s, 0, sizeof *s);
    own_t *own = malloc(sizeof *own);
    if (!own) REFUSE("no memory for an interpreter, %u bytes", (unsigned)sizeof *own);
    own->memory                   = (dgx_tcl_memory_t)DGX_TCL_MEMORY_HEAP(memory);
    const dgx_tcl_config_t config = {.memory = &own->memory, .error = log_error};
    if (dgx_tcl_init(&own->tcl, &config) != DGX_TCL_OK) {
        free(own);
        REFUSE("no memory for an interpreter in %u bytes", (unsigned)memory);
    }
    if (!dgx_ge_scripts_load(s, &own->tcl, pack, blob, vars)) {
        dgx_tcl_deinit(&own->tcl);
        free(own);
        return false;
    }
    s->own = own;
    return true;
}

void dgx_ge_scripts_close(dgx_ge_scripts_t *s)
{
    if (s->own) dgx_tcl_deinit(&s->own->tcl);
    free(s->own);
    memset(s, 0, sizeof *s);
}

bool dgx_ge_scripts_kind(const dgx_ge_scripts_t *s, dgx_ge_anim_t *kind, int id)
{
    size_t         size = 0;
    const uint8_t *data = s->pack ? dgx_ge_pack_blob(s->pack, id, &size) : NULL;
    if (!dgx_ge_anim_open_tcl(kind, s->tcl, &s->unit, data, size)) return false;
    kind->id = (uint16_t)id;
    return true;
}
#endif /* DGX_GE_TCL */
