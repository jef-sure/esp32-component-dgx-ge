#include <stdlib.h>
#include <string.h>

#include "esp_log.h"

#include "dgx_ge_course.h"

static const char *TAG = "dgx-ge";

enum { OF_THE_MAP = -1, NONE = -2 }; /* the rules of the map by the graph, and none: beside the numbers of the others */

/* What the course needs of the rooms and of the shows is reached through these alone: a game that gives none has not their code. */
struct dgx_ge_course_rooms_part {
    void (*begins)(dgx_ge_course_t *c); /* a map: nobody of the one before is left */
    void (*shown)(dgx_ge_course_t *c);
    bool (*said)(dgx_ge_course_t *c, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms);
    bool (*timer)(dgx_ge_course_t *c, const dgx_ge_timer_t *timer, uint32_t at_ms);
};

struct dgx_ge_course_shows_part {
    bool (*begins)(dgx_ge_course_t *c, int map, uint32_t now_ms);
    void (*ends)(dgx_ge_course_t *c, uint32_t now_ms);
};

/* ---- what it is made of ---- */

bool dgx_ge_course_create(dgx_ge_course_t *c, const dgx_ge_graph_t *graph, dgx_ge_kinds_t *kinds, const dgx_ge_course_rules_t *rules, int count)
{
    memset(c, 0, sizeof(*c));
    c->map = c->scene = -1;
    c->map_who = c->map_event = c->show_event = c->press_event = -1;
    c->shows.next = c->shows.skip = c->shows.timer = -1;
    c->graph = graph, c->kinds = kinds, c->rules = rules;
    c->actors = count > 0 ? calloc((size_t)count, sizeof(dgx_ge_actor_t)) : NULL;
    if (count > 0 && !c->actors) return false;
    c->rule_count = count > 0 ? count : 0;
    return true;
}

void dgx_ge_course_destroy(dgx_ge_course_t *c)
{
    if (c->showing) c->shows_part->ends(c, 0);
    free(c->actors);
    free(c->begun);
    memset(c, 0, sizeof(*c));
    c->map = c->scene = -1;
}

bool dgx_ge_course_pockets(dgx_ge_course_t *c, dgx_ge_pockets_t *pockets)
{
    dgx_ge_pocket_t *begun = calloc((size_t)pockets->capacity, sizeof(dgx_ge_pocket_t));
    if (!begun) return false;
    free(c->begun);
    c->begun   = begun;
    c->pockets = pockets;
    return true;
}

static void pockets_copy(dgx_ge_course_t *c, bool back)
{
    if (!c->pockets) return;
    const size_t size = (size_t)c->pockets->capacity * sizeof(dgx_ge_pocket_t);
    if (back) memcpy(c->pockets->places, c->begun, size);
    else memcpy(c->begun, c->pockets->places, size);
}

/* ---- the rules ---- */

/* By its place among the rules; NULL: none such, or not begun. */
static dgx_ge_actor_t *rules_at(dgx_ge_course_t *c, int which)
{
    dgx_ge_actor_t *a = which == OF_THE_MAP ? &c->map_rules : which >= 0 && which < c->rule_count ? &c->actors[which] : NULL;
    return a && a->anim ? a : NULL;
}

static int place_of(const dgx_ge_course_t *c, const dgx_ge_actor_t *a)
{
    if (a == &c->map_rules) return OF_THE_MAP;
    for (int i = 0; i < c->rule_count; ++i)
        if (a == &c->actors[i]) return i;
    return NONE;
}

static void named(dgx_ge_course_t *c, int who, dgx_ge_actor_t *a)
{
    if (c->who && who >= 0 && who < c->who_count) c->who[who] = (dgx_ge_who_t){a, dgx_ge_course_say, c};
}

static void rules_begin(dgx_ge_course_t *c, dgx_ge_actor_t *a, int who, int kind, int script, uint32_t now_ms)
{
    const dgx_ge_anim_t *anim = kind < 0 ? NULL : dgx_ge_kind(c->kinds, kind);
    if (anim) dgx_ge_actor_start(a, anim, script, 0, 0, now_ms);
    else memset(a, 0, sizeof(*a));
    named(c, who, anim ? a : NULL);
}

/* The scene one is in now is theirs too: what they let appear appears there. */
static void rules_go(dgx_ge_course_t *c, int scene)
{
    c->scene = scene;
    for (int i = 0; i < c->rule_count; ++i) c->actors[i].scene = (int16_t)scene;
    c->map_rules.scene = (int16_t)scene;
}

/* Those that begin with the game, or with a map. */
static void all_begin(dgx_ge_course_t *c, int with, uint32_t now_ms)
{
    for (int i = 0; i < c->rule_count; ++i)
        if (c->rules[i].begins == with) rules_begin(c, &c->actors[i], c->rules[i].who, c->rules[i].kind, c->rules[i].script, now_ms);
}

/* An event to them (-1: none, their first step alone). */
static void all_told(dgx_ge_course_t *c, int with, int event, uint32_t now_ms)
{
    for (int i = 0; i < c->rule_count; ++i)
        if (c->rules[i].begins == with) dgx_ge_course_event(c, i, event, now_ms);
}

void dgx_ge_course_event(dgx_ge_course_t *c, int which, int event, uint32_t now_ms)
{
    dgx_ge_actor_t *a = rules_at(c, which);
    if (!a) return;
    if (event >= 0) dgx_ge_actor_event(a, event, now_ms, dgx_ge_course_say, c);
    dgx_ge_actor_advance(a, now_ms, dgx_ge_course_say, c);
}

void dgx_ge_course_play(dgx_ge_course_t *c, uint32_t now_ms)
{
    for (int i = 0; i < c->rule_count; ++i) dgx_ge_course_event(c, i, -1, now_ms);
    dgx_ge_course_event(c, OF_THE_MAP, -1, now_ms);
}

/* ---- what is said ---- */

void dgx_ge_course_say(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *course)
{
    dgx_ge_course_said(course, a, what, value, at_ms);
}

bool dgx_ge_course_said(dgx_ge_course_t *c, dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms)
{
    if (c->said && c->said(c, a, what, value, at_ms, c->ctx)) return true;
    if (dgx_ge_anim_said_sound(c->sound, what, value) || dgx_ge_anim_said_send(c->who, c->who ? c->who_count : 0, what, value, at_ms)) return true;
    const int which = place_of(c, a);
    if (which != NONE && what == DGX_GE_ANIM_SIGNAL) {
        dgx_ge_course_go(c, value, at_ms);
        return true;
    }
    if (which != NONE && what >= DGX_GE_ANIM_TIMER_START && what <= DGX_GE_ANIM_TIMER_GO) {
        const int owner = which == OF_THE_MAP ? DGX_GE_OWNER_MAP : c->rules[which].timers;
        dgx_ge_timers_said(c->timers, what, value, owner, owner == DGX_GE_OWNER_MAP ? c->map : 0, c->map, c->scene, at_ms);
        return c->timers != NULL;
    }
    return c->rooms_part && c->rooms_part->said(c, what, value, at_ms);
}

void dgx_ge_course_timer(const dgx_ge_timer_t *timer, uint32_t at_ms, void *course)
{
    dgx_ge_course_t *c = course;
    if (c->fired && c->fired(c, timer, at_ms, c->ctx)) return;
    if (c->rooms_part && c->rooms_part->timer(c, timer, at_ms)) return;
    if (timer->event == 0xFF) return;
    const bool of_map = timer->owner_kind == DGX_GE_OWNER_MAP;
    if (of_map && timer->owner != c->map) return;
    if (of_map) dgx_ge_course_event(c, OF_THE_MAP, timer->event, at_ms);
    for (int i = 0; i < c->rule_count; ++i)
        if (c->rules[i].timers == timer->owner_kind) dgx_ge_course_event(c, i, timer->event, at_ms);
}

/* ---- the rooms ---- */

static void rooms_begin(dgx_ge_course_t *c)
{
    if (c->roamers) dgx_ge_roamers_clear(c->roamers);
}

static void room_shown(dgx_ge_course_t *c)
{
    dgx_ge_scene_reset(c->into, 0);
    dgx_ge_rooms_show(c->rooms, c->scene, c->into);
}

/* The things whose point is in a cell, taken out of the world. */
static void cell_cleared(dgx_ge_course_t *c, int cell)
{
    const dgx_ge_grid_t *g = &c->rooms->grid;
    int                  col, row;
    const int            scene = dgx_ge_rooms_scene(c->rooms, cell, &col, &row);
    if (scene < 0 || !c->things || !g->tileset) return;
    const int       x = g->x + col * g->tileset->cell_w, y = g->y + row * g->tileset->cell_h;
    dgx_ge_world_t *world = c->things->world;
    dgx_ge_object_t o;
    for (int32_t next, h = dgx_ge_world_next(world, scene, -1); h >= 0; h = next) {
        next = dgx_ge_world_next(world, scene, h);
        if (!dgx_ge_world_get(world, h, &o) || (c->things->thing && !c->things->thing(&o, c->things->ctx))) continue;
        const int ox = o.x >> 8, oy = o.y >> 8;
        if (ox >= x && ox < x + g->tileset->cell_w && oy >= y && oy < y + g->tileset->cell_h) dgx_ge_world_remove(world, h);
    }
}

static bool rooms_said(dgx_ge_course_t *c, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms)
{
    if (dgx_ge_rooms_said(c->rooms, what, value, at_ms)) return true;
    if (what == DGX_GE_ANIM_PRESS && c->press_event >= 0) {
        dgx_ge_rooms_tell(c->rooms, dgx_ge_anim_said(0), c->press_event, 0, at_ms);
        return true;
    }
    if (what == DGX_GE_ANIM_CLEAR && c->things) {
        cell_cleared(c, dgx_ge_anim_said(0));
        return true;
    }
    return c->roamers && dgx_ge_roamers_said(c->roamers, what, value, at_ms, dgx_ge_course_say, c);
}

static bool rooms_timer(dgx_ge_course_t *c, const dgx_ge_timer_t *timer, uint32_t at_ms)
{
    return dgx_ge_cells_timer(&c->rooms->lives, timer, at_ms, dgx_ge_rooms_life_of, c->rooms);
}

void dgx_ge_course_rooms(dgx_ge_course_t *c, dgx_ge_rooms_t *rooms, dgx_ge_roamers_t *roamers, dgx_ge_things_t *things, dgx_ge_scene_t *into)
{
    static const struct dgx_ge_course_rooms_part part = {rooms_begin, room_shown, rooms_said, rooms_timer};
    c->rooms = rooms, c->roamers = roamers, c->things = things, c->into = into;
    c->rooms_part = &part;
}

/* ---- the shows ---- */

static void clock_stands(dgx_ge_course_t *c, bool stands, uint32_t now_ms)
{
    if (c->timers && c->shows.timer >= 0) dgx_ge_timers_hold(c->timers, c->shows.timer, DGX_GE_OWNER_GAME, 0, stands, now_ms);
}

static bool show_begins(dgx_ge_course_t *c, int map, uint32_t now_ms)
{
    int data;
    if (!dgx_ge_graph_map(c->graph, map, &data, NULL) || data < 0) return false;
    size_t      size;
    const void *blob = dgx_ge_pack_blob(c->kinds->pack, data, &size);
    if (!blob || !dgx_ge_show_open(&c->show, blob, size) || !dgx_ge_show_start(&c->show, c->kinds, now_ms)) return false;
    c->showing = true;
    clock_stands(c, true, now_ms);
    if (c->shows.begins) c->shows.begins(c, c->scene, now_ms, c->shows.ctx);
    dgx_ge_scene_reset(c->shows.scene, 0);
    dgx_ge_show_backdrop(&c->show, c->kinds->pack, c->shows.maps, c->shows.scene);
    return true;
}

static void show_ends(dgx_ge_course_t *c, uint32_t now_ms)
{
    dgx_ge_show_stop(&c->show);
    dgx_ge_scene_reset(c->shows.scene, 0); /* what is in it pointed into the pictures of the show */
    c->showing = false;
    clock_stands(c, false, now_ms);
}

static void show_drawn(dgx_ge_course_t *c, bool seen)
{
    dgx_ge_scene_actors_begin(c->shows.scene);
    dgx_ge_show_items(&c->show, c->kinds->pack, c->shows.maps, c->shows.scene, c->shows.place, c->shows.ctx);
    if (seen) dgx_ge_scene_draw(c->shows.scene);
}

void dgx_ge_course_shows(dgx_ge_course_t *c, const dgx_ge_course_shows_t *shows)
{
    static const struct dgx_ge_course_shows_part part = {show_begins, show_ends};
    c->shows      = *shows;
    c->shows_part = &part;
}

static bool going_on(dgx_ge_course_t *c, uint32_t now_ms);

bool dgx_ge_course_show(dgx_ge_course_t *c, uint32_t now_ms, bool pressed, bool seen)
{
    if (!c->showing) return false;
    if (pressed && !c->going.going && !dgx_ge_course_go(c, c->shows.skip, now_ms)) dgx_ge_show_skip(&c->show);
    if (dgx_ge_show_play(&c->show, now_ms, dgx_ge_course_say, c) && !c->going.going) dgx_ge_course_go(c, c->shows.next, now_ms);
    going_on(c, now_ms);
    if (c->showing) show_drawn(c, seen);
    return true;
}

/* ---- going ---- */

/* A scene is shown; told: the event of coming into it goes to the rules of the map. */
static void scene_shown(dgx_ge_course_t *c, bool told, uint32_t now_ms)
{
    if (c->rooms_part) c->rooms_part->shown(c);
    const int event = dgx_ge_graph_scene_event(c->graph, c->scene);
    if (told && event >= 0) dgx_ge_course_event(c, OF_THE_MAP, event, now_ms);
    if (c->shown) c->shown(c, c->scene, now_ms, c->ctx);
}

void dgx_ge_course_enter(dgx_ge_course_t *c, int scene, uint32_t now_ms)
{
    if (c->timers && scene != c->scene) dgx_ge_timers_leave(c->timers, -1, c->scene);
    rules_go(c, scene);
    scene_shown(c, true, now_ms);
}

void dgx_ge_course_leave(dgx_ge_course_t *c, int side, uint32_t now_ms)
{
    const int event = dgx_ge_graph_leave_event(c->graph, c->scene, side);
    if (event >= 0) dgx_ge_course_event(c, OF_THE_MAP, event, now_ms);
}

/* The game from its start: its timers alone, its rules, nothing in the pockets. */
static void game_begins(dgx_ge_course_t *c, uint32_t now_ms)
{
    if (c->pockets) dgx_ge_pockets_clear(c->pockets);
    if (c->timers) {
        c->timers->count = 0;
        dgx_ge_timers_start_game(c->timers, now_ms);
    }
    all_begin(c, DGX_GE_OWNER_GAME, now_ms);
    all_told(c, DGX_GE_OWNER_GAME, -1, now_ms);
}

/* A map as it begins, one not in it yet: false, it cannot be. */
static bool map_begins(dgx_ge_course_t *c, int map, uint32_t now_ms)
{
    const bool goes_on = map == c->map && !c->fresh; /* its rules: they know of the deaths in it */
    if (c->timers) dgx_ge_timers_leave(c->timers, c->map, c->scene);
    if (c->rooms_part) c->rooms_part->begins(c);
    if (c->load && !c->load(c, map, now_ms, c->ctx)) {
        ESP_LOGE(TAG, "map %d: it was not loaded", map);
        c->map = -1;
        rules_begin(c, &c->map_rules, c->map_who, -1, 0, now_ms);
        return false;
    }
    c->map = map;
    int rules = -1;
    dgx_ge_graph_map(c->graph, map, NULL, &rules);
    if (!goes_on) rules_begin(c, &c->map_rules, c->map_who, rules, 0, now_ms);
    all_begin(c, DGX_GE_OWNER_MAP, now_ms);
    return true;
}

/* A room come to, by an exit or otherwise: what of the game and of its map begins anew by that, begins. */
static void room_comes(dgx_ge_course_t *c, int scene, int entry, int map, uint32_t now_ms)
{
    const bool fresh = c->fresh, from_show = c->showing;
    const int  before = c->scene;
    if (c->showing) c->shows_part->ends(c, now_ms);
    if (fresh) game_begins(c, now_ms);
    const bool another = fresh || map != c->map, anew = another || c->anew;
    if (anew) {
        /* it is laid by dice of its own: a saved game is laid as it was */
        if (!c->loading) c->laid = now_ms;
        uint32_t cast = c->laid, *dice = dgx_ge_dice;
        dgx_ge_dice   = &cast;
        const bool begun = map_begins(c, map, now_ms);
        rules_go(c, begun ? scene : before);
        if (begun && c->map_event >= 0) dgx_ge_course_event(c, OF_THE_MAP, c->map_event, now_ms);
        dgx_ge_dice = dice;
        if (!begun) return;
        if (!another) pockets_copy(c, true);
    } else if (c->timers && scene != before) {
        dgx_ge_timers_leave(c->timers, -1, before);
    }
    rules_go(c, scene);
    c->fresh = c->anew = false;
    dgx_ge_entry_t in;
    if (c->place) c->place(c, scene, dgx_ge_graph_entry(c->graph, scene, entry, &in) ? &in : NULL, now_ms, c->ctx);
    if (another) {
        c->begun_scene = (uint16_t)scene, c->begun_entry = (uint8_t)entry;
        pockets_copy(c, false);
    }
    scene_shown(c, true, now_ms);
    if (anew) all_told(c, DGX_GE_OWNER_MAP, -1, now_ms);
    if (from_show) all_told(c, DGX_GE_OWNER_GAME, c->show_event, now_ms);
    if (another && !c->loading && c->keep) c->keep(c, now_ms, c->ctx);
}

/* Where the transition leads; true: a show has begun there. */
static bool arrives(dgx_ge_course_t *c, uint32_t now_ms)
{
    const dgx_ge_go_t go = c->going.go;
    int               map, kind;
    if (!dgx_ge_graph_scene(c->graph, go.scene, &map, NULL, &kind)) return false;
    c->fresh |= go.new_game;
    c->anew |= go.of_map;
    if (kind != DGX_GE_SCENE_SHOW) {
        room_comes(c, go.scene, go.entry, map, now_ms);
        return false;
    }
    if (!c->shows_part) {
        ESP_LOGE(TAG, "scene %d: a show, and the game plays none", go.scene);
        return false;
    }
    if (c->showing) c->shows_part->ends(c, now_ms);
    c->anew  = true;
    c->scene = go.scene;
    if (c->shows_part->begins(c, map, now_ms)) return true;
    ESP_LOGE(TAG, "map %d: no show, or no memory for it", map);
    dgx_ge_course_go(c, c->shows.next, now_ms);
    return false;
}

/* The transition on to now; true: a show has begun. */
static bool going_on(dgx_ge_course_t *c, uint32_t now_ms)
{
    if (!c->going.going) return false;
    if (c->frame) return dgx_ge_going_play(&c->going, c->frame, now_ms) && arrives(c, now_ms);
    c->going.going = false;
    return arrives(c, now_ms);
}

bool dgx_ge_course_going(dgx_ge_course_t *c, uint32_t now_ms, bool seen)
{
    if (!going_on(c, now_ms)) return false;
    show_drawn(c, seen);
    return true;
}

/* A transition not gone to its end: another takes its place, and nothing of it is left on the frame. */
static void cut_off(dgx_ge_course_t *c)
{
    if (!c->going.going || !c->frame) return;
    dgx_ge_frame_wipe(c->frame, -1);
    dgx_ge_frame_tint_layer(c->frame, DGX_GE_TINT_GOING, 0, 0);
}

bool dgx_ge_course_go(dgx_ge_course_t *c, int exit, uint32_t now_ms)
{
    dgx_ge_go_t go;
    if (exit < 0 || !dgx_ge_graph_exit(c->graph, c->scene, exit, &go)) return false;
    /* the same said again on the way there (one who is dead says so every tick): it goes on */
    const dgx_ge_going_t *g = &c->going;
    if (g->going && !g->there && g->go.scene == go.scene && g->go.entry == go.entry) return true;
    cut_off(c);
    dgx_ge_going_start(&c->going, &go, now_ms);
    return true;
}

/* There at once, whatever transition was on. */
static void at_once(dgx_ge_course_t *c, int scene, int entry, uint32_t now_ms)
{
    cut_off(c);
    c->going = (dgx_ge_going_t){.go = {.scene = (uint16_t)scene, .entry = (uint8_t)entry, .transition = DGX_GE_GO_CUT}};
    arrives(c, now_ms);
}

bool dgx_ge_course_begin_at(dgx_ge_course_t *c, int scene, int entry, uint32_t now_ms)
{
    if (!dgx_ge_graph_scene(c->graph, scene, NULL, NULL, NULL)) return false;
    c->fresh = true;
    at_once(c, scene, entry, now_ms);
    return true;
}

void dgx_ge_course_begin(dgx_ge_course_t *c, uint32_t now_ms)
{
    dgx_ge_course_begin_at(c, c->graph->start_scene, c->graph->start_entry, now_ms);
}

bool dgx_ge_course_to(dgx_ge_course_t *c, int scene, int entry, bool anew, uint32_t now_ms)
{
    if (!dgx_ge_graph_scene(c->graph, scene, NULL, NULL, NULL)) return false;
    c->anew |= anew;
    at_once(c, scene, entry, now_ms);
    return true;
}

/* ---- the save ---- */

void dgx_ge_course_save(const dgx_ge_course_t *c, dgx_ge_save_t *s)
{
    dgx_ge_save_chunk(s, "CRSE");
    dgx_ge_save_u8(s, (uint8_t)c->map);
    dgx_ge_save_u16(s, c->begun_scene);
    dgx_ge_save_u8(s, c->begun_entry);
    dgx_ge_save_u32(s, c->laid);
    dgx_ge_save_chunk_end(s);
}

bool dgx_ge_course_load(dgx_ge_course_t *c, const dgx_ge_state_t *state, dgx_ge_load_t *l, uint32_t saved_ms, uint32_t now_ms)
{
    dgx_ge_load_t at = *l;
    if (!dgx_ge_load_chunk(&at, "CRSE")) return false;
    const int      map = dgx_ge_load_u8(&at), scene = dgx_ge_load_u16(&at), entry = dgx_ge_load_u8(&at);
    const uint32_t laid = dgx_ge_load_u32(&at);
    int            of, kind;
    dgx_ge_entry_t in;
    if (at.failed || !dgx_ge_graph_scene(c->graph, scene, &of, NULL, &kind) || of != map || kind != DGX_GE_SCENE_ROOM ||
        !dgx_ge_graph_entry(c->graph, scene, entry, &in) || !dgx_ge_state_load_check(state, l))
        return false;
    c->loading = c->fresh = true;
    c->laid               = laid;
    at_once(c, scene, entry, now_ms);
    c->loading = false;
    if (c->map != map) return false; /* the game would not load it: told in the log */
    dgx_ge_state_load(state, l, now_ms - saved_ms);
    pockets_copy(c, false);
    scene_shown(c, false, now_ms); /* what lies in it is that of the save */
    return true;
}
