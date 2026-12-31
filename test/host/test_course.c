/*
 * The course of a game (dgx_ge_course.h), with build/course/course.pack: from its titles, cut short by a button or not, through
 * a tale to a map; doors, a map begun again and another one, a game begun again though a show be on the way; the rules of the
 * game, of a map and those named, what they say, whose timers are whose; the pockets as a map began; the save.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "pack_scripts.h"
#include "dgx_ge_course.h"
#include "dgx_vscreen.h"
#include "course_pack.h"

enum { COLS = 4, ROWS = 3, ROOM = COLS * ROWS, LAMP = CR_TILES_TILE_LAMP };
enum { GAMER, FATE, SHADE, RULES };
#define LAMP_PRESSED 4
#define LAMP_TOLD    9

static const dgx_ge_course_rules_t rules[RULES] = {
    {CR_WHO_GAME_RULES, CR_BLOB_GAMER, 0, DGX_GE_OWNER_GAME, DGX_GE_OWNER_GAME},
    {CR_WHO_FATE, CR_BLOB_FATE, 0, DGX_GE_OWNER_MAP, DGX_GE_OWNER_GAME},
    {CR_WHO_SHADE, CR_BLOB_SHADE, 0, DGX_GE_OWNER_MAP, DGX_GE_OWNER_MAP},
};

static dgx_ge_pack_t       pack;
static dgx_ge_kinds_t      kinds;
static dgx_ge_graph_t      graph;
static dgx_ge_tileset_t    tiles;
static dgx_ge_frame_t     *frame;
static dgx_ge_scene_t     *scene;
static dgx_ge_course_t     course;
static dgx_ge_rooms_t      rooms;
static dgx_ge_roamers_t    roamers;
static dgx_ge_things_t     things;
static dgx_ge_timers_t     timers;
static dgx_ge_who_t        who[CR_WHO_COUNT];
static dgx_ge_pockets_t   *pockets;
static const uint8_t      *maps[CR_SET_COUNT];
static int                 titles, hall, cellar, yard, tale;
static int                 sounds;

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

/* what the game was asked for, in its order */
static char   heard[512];
static size_t heard_at;
static void   hear(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    if (heard_at < sizeof heard) heard_at += (size_t)vsnprintf(heard + heard_at, sizeof heard - heard_at, format, args);
    va_end(args);
}

static bool was(const char *expected)
{
    const bool same = !strcmp(heard, expected);
    if (!same) fprintf(stderr, "heard \"%s\", not \"%s\"\n", heard, expected);
    heard_at = 0, heard[0] = 0;
    return same;
}

static int32_t param(const dgx_ge_actor_t *a, int i) { return a->anim ? a->params[i] : -100; }
static int32_t level(int i) { return param(&course.map_rules, i); }

static dgx_ge_pocket_t coin(int n) { return (dgx_ge_pocket_t){.kind = CR_BLOB_COIN, .count = 1, .params = {n}}; }
static int             coins(void) { return dgx_ge_pockets_count(pockets, CR_BLOB_COIN); }

/* ---- the game ---- */

static int  refused = -1; /* a map that is not to be had */
static bool loads(dgx_ge_course_t *c, int map, uint32_t now_ms, void *ctx)
{
    (void)now_ms;
    CHECK(ctx == &sounds && c == &course);
    hear("load %d<%d%s ", map, c->map, c->fresh ? " fresh" : "");
    if (map == CR_WORLD_MAP_SHUT || map == refused) return false;
    uint8_t cells[2 * ROOM] = {0};
    if (map == CR_WORLD_MAP_HOUSE) cells[LAMP_PRESSED] = cells[LAMP_TOLD] = LAMP;
    rooms.first = 1;
    return dgx_ge_rooms_map(&rooms, map, cells, NULL);
}

static void places(dgx_ge_course_t *c, int to, const dgx_ge_entry_t *entry, uint32_t now_ms, void *ctx)
{
    (void)now_ms, (void)ctx;
    CHECK(c->scene == to && c->map >= 0);
    ++pack_vars.values[CR_GAME_VAR_PLACED];
    if (entry) hear("place %d@%d,%d%s%s ", to, entry->x, entry->y, entry->left ? "<" : "", c->going.go.transition == DGX_GE_GO_SEAMLESS ? " as he is" : "");
    else hear("place %d@? ", to);
}

static void shown(dgx_ge_course_t *c, int which, uint32_t now_ms, void *ctx)
{
    (void)c, (void)now_ms, (void)ctx;
    CHECK(rooms.scene == which);
    hear("shown %d ", which);
}

static uint8_t  saved[2048];
static size_t   saved_size;
static bool     saves;
static uint32_t save_ms;

static dgx_ge_state_t state(void)
{
    return (dgx_ge_state_t){.timers = &timers, .vars = &pack_vars, .pockets = {{pockets, "HERO"}}};
}

static void keeps(dgx_ge_course_t *c, uint32_t now_ms, void *ctx)
{
    (void)ctx;
    hear("keep");
    if (!saves) return;
    dgx_ge_save_t        s;
    const dgx_ge_state_t st = state();
    dgx_ge_save_begin(&s, saved, sizeof saved, dgx_ge_pack_id(&pack), now_ms);
    dgx_ge_course_save(c, &s);
    dgx_ge_state_save(&st, &s);
    saved_size = dgx_ge_save_end(&s);
    save_ms    = now_ms;
}

static bool takes_appear;
static bool says(dgx_ge_course_t *c, dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    (void)at_ms, (void)ctx, (void)c;
    if (what == DGX_GE_ANIM_SIGNAL && a->anim == dgx_ge_kind(&kinds, CR_BLOB_SINGER)) hear("signal %d ", value);
    if (what == DGX_GE_ANIM_SIGNAL && a->anim == dgx_ge_kind(&kinds, CR_BLOB_PLATE)) hear("plate %d ", value);
    return what == DGX_GE_ANIM_APPEAR && takes_appear;
}

static bool is_thing(const dgx_ge_object_t *o, void *ctx) { return (void)ctx, o->kind != CR_BLOB_HERO; }

static bool fired_mine;
static bool fires(dgx_ge_course_t *c, const dgx_ge_timer_t *timer, uint32_t at_ms, void *ctx)
{
    (void)c, (void)at_ms, (void)ctx;
    if (timer->owner_kind == DGX_GE_OWNER_THING) fired_mine = true;
    return timer->owner_kind == DGX_GE_OWNER_THING;
}

static void show_begins(dgx_ge_course_t *c, int which, uint32_t now_ms, void *ctx)
{
    (void)now_ms;
    CHECK(ctx == &fired_mine && c->showing);
    hear("show %d ", which);
}

static void plays(void *ctx, int sound) { (void)ctx, (void)sound, ++sounds; }
static const fm_synth_output_t output = {.play = plays};

/* a tick as a game has it */
static bool tick(uint32_t now_ms, bool pressed)
{
    if (dgx_ge_course_show(&course, now_ms, pressed, true)) return true;
    dgx_ge_roamers_play(&roamers, now_ms, dgx_ge_course_say, &course);
    dgx_ge_timers_play(&timers, now_ms);
    dgx_ge_rooms_play(&rooms, now_ms);
    dgx_ge_course_play(&course, now_ms);
    if (dgx_ge_course_going(&course, now_ms, true)) return true;
    dgx_ge_scene_actors_begin(scene);
    dgx_ge_rooms_draw(&rooms, scene, now_ms);
    return false;
}

static void tick_to(uint32_t from_ms, uint32_t to_ms)
{
    for (uint32_t ms = from_ms; ms <= to_ms; ms += 50) tick(ms, false);
}

static void create(void)
{
    static bool made;
    if (made) dgx_ge_course_destroy(&course);
    made = true;
    memset(&course, 0xA5, sizeof course);
    CHECK(dgx_ge_course_create(&course, &graph, &kinds, rules, RULES));
    CHECK(course.map == -1 && course.scene == -1 && !course.showing && course.map_event == -1 && course.map_who == -1 && !course.load);
    course.frame = frame, course.timers = &timers, course.sound = &output;
    memset(who, 0, sizeof who);
    course.who = who, course.who_count = CR_WHO_COUNT, course.map_who = CR_WHO_LEVEL;
    course.map_event = CR_EVENT_BEGINS, course.show_event = CR_EVENT_SHOW_OVER, course.press_event = CR_EVENT_PRESSED;
    course.load = loads, course.place = places, course.shown = shown, course.keep = keeps, course.said = says, course.fired = fires;
    course.ctx = &sounds;
    dgx_ge_course_rooms(&course, &rooms, &roamers, &things, scene);
    const dgx_ge_course_shows_t shows = {.scene = scene, .maps = maps, .next = CR_WORLD_EXIT_NEXT, .skip = CR_WORLD_EXIT_SKIP, .timer = CR_TIMER_CLOCK,
                                         .begins = show_begins, .ctx = &fired_mine};
    dgx_ge_course_shows(&course, &shows);
    CHECK(dgx_ge_course_pockets(&course, pockets));
    dgx_ge_timers_free(&timers);
    size_t      size;
    const void *blob = dgx_ge_pack_blob(&pack, CR_BLOB_TIMERS, &size);
    CHECK(dgx_ge_timers_init(&timers, 8, dgx_ge_course_timer, &course) && dgx_ge_timers_define(&timers, blob, size));
    dgx_ge_pockets_clear(pockets);
    saves = false, takes_appear = false, sounds = 0;
    pack_vars.values[CR_GAME_VAR_LIVES] = 9, pack_vars.values[CR_GAME_VAR_PLACED] = 0;
    heard_at = 0, heard[0] = 0;
}

/* the game from the titles into the hall of the house, at 0: the map begins at 0 */
static void in_the_hall(void)
{
    create();
    CHECK(dgx_ge_course_to(&course, hall, CR_WORLD_ENTRY_IN, false, 0));
    CHECK(was("load 1<-1 place 1@3,5< shown 1 keep") && course.map == CR_WORLD_MAP_HOUSE && course.scene == hall);
}

/* ---- the tests ---- */

static void from_the_titles(void)
{
    create();
    dgx_ge_course_begin(&course, 1000);
    CHECK(was("show 0 ") && course.showing && course.scene == titles && course.map == -1 && !course.actors[GAMER].anim);
    CHECK(scene->set_count == 1);
    CHECK(dgx_ge_course_show(&course, 1000, false, false) && scene->actor_count == 1 && !scene->shown_count && !scene->window_shown); /* not seen: not drawn */
    CHECK(tick(1000, false) && scene->actor_count == 1 && scene->shown_count == 1 && sounds == 0);
    CHECK(tick(1200, false) && sounds == 1 && was("signal 3 "));
    /* over: on by its exit, wiped; there at once, a tale */
    CHECK(tick(2000, false) && course.showing && course.scene == tale && was("show 4 ") && course.going.going && frame->wiping);
    CHECK(tick(2200, false) && !course.going.going && !frame->wiping);
    /* the end of the tale: the yard, and with it the game begins */
    CHECK(tick(2500, false) && !course.showing && !scene->window_shown); /* the room is the game's to draw */
    CHECK(was("load 2<-1 fresh place 3@1,2 shown 3 keep") && course.map == CR_WORLD_MAP_YARD && course.scene == yard && !course.fresh);
    CHECK(course.actors[GAMER].anim && pack_vars.values[CR_GAME_VAR_LIVES] == 3 && param(&course.actors[GAMER], CR_GAMER_PARAM_SHOWS) == 1);
    CHECK(level(CR_LEVEL_PARAM_MAPS) == 1 && level(CR_LEVEL_PARAM_CAME) == 1 && level(CR_LEVEL_PARAM_ROLL) >= 0);
    /* the first step of the rules of the map is made when the hero is there */
    CHECK(param(&course.actors[FATE], CR_FATE_PARAM_BEGUN) == 1 && param(&course.actors[FATE], CR_FATE_PARAM_PLACED) == 1);
    CHECK(who[CR_WHO_GAME_RULES].actor == &course.actors[GAMER] && who[CR_WHO_LEVEL].actor == &course.map_rules);
    /* now the ticks are the game's; its clock goes to its rules */
    CHECK(!tick(2500, false) && !tick(3500, false) && param(&course.actors[GAMER], CR_GAMER_PARAM_SECONDS) == 1);
    CHECK(level(CR_LEVEL_PARAM_BOMBS) == 0 && was(""));
}

/* the whole game from a scene that is not the start of the graph */
static void from_a_scene(void)
{
    in_the_hall();
    const dgx_ge_pocket_t c = coin(5);
    dgx_ge_pockets_put(pockets, &c, 1);
    /* no such scene: all goes on as it was */
    CHECK(!dgx_ge_course_begin_at(&course, 999, CR_WORLD_ENTRY_IN, 50) && !course.fresh && course.scene == hall && was(""));
    CHECK(dgx_ge_pockets_count(pockets, CR_BLOB_COIN) == 1);
    /* the room one is in: the game begins there, not at its titles, and its map with it */
    CHECK(dgx_ge_course_begin_at(&course, hall, CR_WORLD_ENTRY_IN, 100));
    CHECK(was("load 1<1 fresh place 1@3,5< shown 1 keep") && !course.showing && !course.fresh && course.scene == hall);
    CHECK(course.actors[GAMER].anim && dgx_ge_pockets_count(pockets, CR_BLOB_COIN) == 0);
    CHECK(level(CR_LEVEL_PARAM_MAPS) == 1);
    /* a show: the game begins as one comes from it to a room */
    CHECK(dgx_ge_course_begin_at(&course, tale, 0, 200) && course.showing && course.scene == tale && course.fresh);
    was("show 4 ");
    CHECK(tick(300, true) && !course.showing && !course.fresh && was("load 2<1 fresh place 3@1,2 shown 3 keep"));
}

static void cut_short(void)
{
    create();
    dgx_ge_course_begin(&course, 0);
    was("show 0 ");
    /* a button: their exit skip, which fades; pressed once more on the way, nothing begins anew */
    CHECK(tick(100, true) && course.going.going && was(""));
    CHECK(tick(150, true) && course.going.since_ms == 100 && was(""));
    CHECK(tick(200, false) && was("signal 3 load 1<-1 fresh place 1@3,5< shown 1 keep") && course.going.going && !course.showing);
    CHECK(course.actors[GAMER].anim && scene->set_count > 0);
    CHECK(!tick(300, false) && !course.going.going && was(""));
    /* a show with no such exit goes to its end */
    CHECK(dgx_ge_course_go(&course, CR_WORLD_EXIT_END, 1000));
    CHECK(tick(1100, false) && was("show 4 ") && course.showing);
    CHECK(!course.fresh && tick(1150, true) && tick(1200, false) && tick(1250, false) && course.showing); /* not while the transition is on */
    CHECK(tick(1300, true) && !course.showing && course.map == CR_WORLD_MAP_YARD && was("load 2<1 place 3@1,2 shown 3 keep"));
    CHECK(param(&course.actors[GAMER], CR_GAMER_PARAM_SHOWS) == 2);
    /* from a room to a room: no show was there to be over */
    CHECK(dgx_ge_course_go(&course, CR_WORLD_EXIT_BACK, 1400) && !tick(1400, false) && param(&course.actors[GAMER], CR_GAMER_PARAM_SHOWS) == 2);
    /* over while one is on the way out of it by a button: that way */
    create();
    dgx_ge_course_begin(&course, 0);
    CHECK(tick(950, true) && tick(1000, false) && course.going.since_ms == 950 && course.going.go.scene == hall);
    CHECK(tick(1050, false) && !course.showing && course.scene == hall);
}

/* the clock stands while a show is on */
static void clock_stands(void)
{
    create();
    dgx_ge_course_begin(&course, 0);
    tick(0, true);
    tick_to(50, 1100); /* the game from 100 on */
    CHECK(course.map == CR_WORLD_MAP_HOUSE && dgx_ge_timers_elapsed(&timers, CR_TIMER_CLOCK, 1100) == 1000);
    CHECK(dgx_ge_course_go(&course, CR_WORLD_EXIT_END, 1100));
    tick(1200, false);
    CHECK(course.showing && dgx_ge_timers_elapsed(&timers, CR_TIMER_CLOCK, 1500) == 1100);
    tick_to(1250, 1700);
    CHECK(!course.showing && dgx_ge_timers_elapsed(&timers, CR_TIMER_CLOCK, 1700) == 1100);
    CHECK(dgx_ge_timers_elapsed(&timers, CR_TIMER_CLOCK, 2000) == 1400); /* and goes on after it */
    CHECK(param(&course.actors[GAMER], CR_GAMER_PARAM_SECONDS) == 1);
}

static void doors(void)
{
    in_the_hall();
    dgx_ge_course_event(&course, SHADE, CR_EVENT_ARM, 0); /* a timer of the map */
    CHECK(timers.count == 1 && sounds == 1);
    dgx_ge_pockets_put(pockets, &(dgx_ge_pocket_t){.kind = CR_BLOB_COIN, .count = 1}, 1);
    /* a door into another room of the map: the map goes on as it is */
    dgx_ge_rooms_put(&rooms, 7, 1, 0);
    const dgx_ge_timer_t of_scene = {.name = 7, .kind = DGX_GE_TIMER_ONCE, .reset = DGX_GE_RESET_SCENE, .event = 0xFF, .owner_kind = DGX_GE_OWNER_SCENE,
                                     .map = CR_WORLD_MAP_HOUSE, .scene = (uint16_t)hall, .period_ms = 9000};
    CHECK(dgx_ge_timers_start(&timers, &of_scene, 0) && timers.count == 2);
    CHECK(dgx_ge_course_go(&course, CR_WORLD_EXIT_HATCH, 50) && !tick(50, false));
    CHECK(was("place 2@7,6 shown 2 ") && course.scene == cellar && rooms.scene == cellar && rooms.tiles[7] == 1 && timers.count == 1 && coins() == 1);
    CHECK(level(CR_LEVEL_PARAM_MAPS) == 1 && param(&course.actors[FATE], CR_FATE_PARAM_PLACED) == 1);
    /* there is no such door here */
    CHECK(!dgx_ge_course_go(&course, CR_WORLD_EXIT_HATCH, 50) && !dgx_ge_course_go(&course, -1, 50) && !dgx_ge_course_go(&course, 200, 50));
    /* a door into another map */
    CHECK(dgx_ge_course_to(&course, hall, CR_WORLD_ENTRY_IN, false, 60) && was("place 1@3,5< shown 1 "));
    dgx_ge_rooms_put(&rooms, 7, 0, 0);
    CHECK(dgx_ge_course_go(&course, CR_WORLD_EXIT_WINDOW, 70) && !tick(70, false));
    CHECK(was("load 2<1 place 3@1,2 shown 3 keep") && level(CR_LEVEL_PARAM_MAPS) == 1 && timers.count == 0);
    /* a show in the middle of it: the map begins anew, though both ways are of scenes */
    CHECK(dgx_ge_course_go(&course, CR_WORLD_EXIT_SHOW, 100) && tick(100, false) && course.showing && was("show 4 "));
    CHECK(tick(700, false) && !course.showing && was("load 2<2 place 3@1,2 shown 3 "));
    /* only once: a door after it leaves the map as it is */
    CHECK(dgx_ge_course_to(&course, yard, CR_WORLD_ENTRY_GATE, false, 750) && was("place 3@1,2 shown 3 "));
}

/* walking from room to room: told as he leaves by a side, and as he comes */
static void walks(void)
{
    in_the_hall();
    CHECK(level(CR_LEVEL_PARAM_CAME) == 1);
    const int      laid     = scene->set_count;
    dgx_ge_timer_t of_scene = {.name = 7, .kind = DGX_GE_TIMER_ONCE, .reset = DGX_GE_RESET_SCENE, .event = 0xFF, .owner_kind = DGX_GE_OWNER_SCENE,
                               .map = CR_WORLD_MAP_HOUSE, .scene = (uint16_t)hall, .period_ms = 9000};
    CHECK(dgx_ge_timers_start(&timers, &of_scene, 0));
    dgx_ge_course_leave(&course, DGX_GE_SIDE_RIGHT, 100);
    CHECK(level(CR_LEVEL_PARAM_LEFT) == 1);
    dgx_ge_course_enter(&course, cellar, 100);
    CHECK(was("shown 2 ") && course.scene == cellar && rooms.scene == cellar && level(CR_LEVEL_PARAM_CAME) == 1 && timers.count == 0);
    CHECK(course.map_rules.scene == cellar && course.actors[FATE].scene == cellar && laid > 0 && scene->set_count == 0); /* a room with nothing in it: the other is gone */
    dgx_ge_course_leave(&course, DGX_GE_SIDE_LEFT, 150); /* no event of that side */
    dgx_ge_course_enter(&course, hall, 150);
    CHECK(was("shown 1 ") && level(CR_LEVEL_PARAM_CAME) == 2 && level(CR_LEVEL_PARAM_LEFT) == 1);
}

static void again(void)
{
    in_the_hall();
    dgx_ge_course_event(&course, SHADE, CR_EVENT_ARM, 0);
    dgx_ge_course_enter(&course, cellar, 0);
    was("shown 2 ");
    /* what he had as it began: nothing; he finds a coin, and dies */
    const dgx_ge_pocket_t c = coin(1);
    dgx_ge_pockets_put(pockets, &c, 1);
    dgx_ge_roamers_add(&roamers, CR_BLOB_PLATE, 0, hall, 0, 0, 0);
    CHECK(roamers.count == 1);
    /* out by the bottom: the rules of the map say where */
    dgx_ge_course_leave(&course, DGX_GE_SIDE_DOWN, 100);
    CHECK(level(CR_LEVEL_PARAM_DEATHS) == 1 && course.going.going && course.map == CR_WORLD_MAP_HOUSE && was("") && coins() == 1);
    /* told again on the way: on it goes; another exit takes its place */
    dgx_ge_course_event(&course, -1, CR_EVENT_DIED, 150);
    CHECK(course.going.since_ms == 100 && level(CR_LEVEL_PARAM_DEATHS) == 2);
    CHECK(!tick(200, false) && was("plate 7 load 1<1 place 1@3,5< shown 1 "));
    CHECK(coins() == 0 && timers.count == 0 && roamers.count == 0);
    /* its rules go on, what they know is kept; those named begin anew */
    CHECK(level(CR_LEVEL_PARAM_DEATHS) == 2 && level(CR_LEVEL_PARAM_MAPS) == 2 && level(CR_LEVEL_PARAM_CAME) == 2);
    CHECK(param(&course.actors[FATE], CR_FATE_PARAM_BEGUN) == 1 && param(&course.actors[FATE], CR_FATE_PARAM_PLACED) == 2);
    dgx_ge_course_event(&course, -1, CR_EVENT_DIED, 250); /* he is there already: once more */
    CHECK(course.going.since_ms == 250 && !tick(350, false) && was("load 1<1 place 1@3,5< shown 1 "));
    tick(450, false);
    CHECK(!course.going.going && frame->tints[DGX_GE_TINT_GOING - 1] == 0);
    /* another map: what he brings is his as it begins, and is given back there */
    dgx_ge_pockets_put(pockets, &c, 1);
    CHECK(dgx_ge_course_go(&course, CR_WORLD_EXIT_SMOOTH, 400) && !tick(400, false));
    CHECK(was("load 2<1 place 3@1,2 as he is shown 3 keep") && coins() == 1 && level(CR_LEVEL_PARAM_DEATHS) == 0);
    dgx_ge_pockets_clear(pockets);
    CHECK(dgx_ge_course_go(&course, CR_WORLD_EXIT_START, 500) && !tick(500, false) && was("load 2<2 place 3@1,2 shown 3 ") && coins() == 1);
    /* one more exit while a transition is on: that one */
    CHECK(dgx_ge_course_go(&course, CR_WORLD_EXIT_BACK, 600) && !tick(600, false));
    was("load 1<2 place 1@3,5< shown 1 keep");
    dgx_ge_course_event(&course, -1, CR_EVENT_DIED, 700);
    dgx_ge_course_event(&course, -1, CR_EVENT_END, 750);
    CHECK(course.going.since_ms == 750 && course.going.go.scene == tale);
    CHECK(!tick(800, false) && !course.showing && tick(850, false) && course.showing);
    /* one that is at once in place of one half dark, half wiped: nothing of it is left on the frame */
    in_the_hall();
    CHECK(dgx_ge_course_go(&course, CR_WORLD_EXIT_START, 0) && !tick(50, false) && frame->tints[DGX_GE_TINT_GOING - 1] > 0);
    CHECK(dgx_ge_course_go(&course, CR_WORLD_EXIT_WINDOW, 60) && !tick(60, false) && !course.going.going && frame->tints[DGX_GE_TINT_GOING - 1] == 0);
    CHECK(dgx_ge_course_go(&course, CR_WORLD_EXIT_BACK, 70) && !tick(70, false));
    CHECK(dgx_ge_course_go(&course, CR_WORLD_EXIT_START, 100) && !tick(150, false) && frame->tints[DGX_GE_TINT_GOING - 1] > 0);
    CHECK(dgx_ge_course_to(&course, hall, CR_WORLD_ENTRY_IN, false, 160) && frame->tints[DGX_GE_TINT_GOING - 1] == 0 && !course.going.going);
    create();
    dgx_ge_course_begin(&course, 0);
    CHECK(tick(1000, false) && tick(1100, false) && course.scene == tale && frame->wiping);
    CHECK(dgx_ge_course_to(&course, hall, CR_WORLD_ENTRY_IN, false, 1100) && !frame->wiping);
}

static void new_game(void)
{
    create();
    dgx_ge_course_begin(&course, 0);
    tick(0, true);
    tick_to(50, 1150);
    was("show 0 load 1<-1 fresh place 1@3,5< shown 1 keep");
    CHECK(param(&course.actors[GAMER], CR_GAMER_PARAM_SECONDS) == 1);
    const dgx_ge_pocket_t c = coin(1);
    dgx_ge_pockets_put(pockets, &c, 1);
    pack_vars.values[CR_GAME_VAR_LIVES] = 1;
    dgx_ge_course_event(&course, -1, CR_EVENT_DIED, 1150);
    tick_to(1200, 1400);
    CHECK(level(CR_LEVEL_PARAM_DEATHS) == 1 && coins() == 0);
    was("load 1<1 place 1@3,5< shown 1 ");
    dgx_ge_pockets_put(pockets, &c, 1);
    dgx_ge_course_event(&course, SHADE, CR_EVENT_ARM, 1400);
    const dgx_ge_timer_t never = {.name = 7, .kind = DGX_GE_TIMER_ONCE, .reset = DGX_GE_RESET_NEVER, .event = 0xFF, .owner_kind = DGX_GE_OWNER_GAME, .period_ms = 9000};
    CHECK(dgx_ge_timers_start(&timers, &never, 1400));
    /* to the titles by an exit that begins the game: not before he is in a room again, by whichever way */
    CHECK(dgx_ge_course_go(&course, CR_WORLD_EXIT_AGAIN, 1500));
    CHECK(tick(1500, false) && course.showing && course.fresh && coins() == 1 && pack_vars.values[CR_GAME_VAR_LIVES] == 1);
    CHECK(tick(1550, true) && tick(1650, false) && !course.showing);
    CHECK(was("show 0 load 1<1 fresh place 1@3,5< shown 1 keep") && !course.fresh);
    CHECK(coins() == 0 && pack_vars.values[CR_GAME_VAR_LIVES] == 3 && level(CR_LEVEL_PARAM_DEATHS) == 0 && level(CR_LEVEL_PARAM_MAPS) == 1);
    CHECK(param(&course.actors[GAMER], CR_GAMER_PARAM_SECONDS) == 0 && param(&course.actors[GAMER], CR_GAMER_PARAM_SHOWS) == 1);
    CHECK(timers.count == 1 && dgx_ge_timers_elapsed(&timers, CR_TIMER_CLOCK, 1650) == 0);
}

static void where_there_is_no_way(void)
{
    in_the_hall();
    /* a map the game cannot load: he stays, and may go on from there */
    CHECK(dgx_ge_course_go(&course, CR_WORLD_EXIT_LOST, 100) && !tick(100, false));
    CHECK(was("load 5<1 ") && course.scene == hall && course.map == -1 && !course.map_rules.anim && !who[CR_WHO_LEVEL].actor);
    CHECK(dgx_ge_course_go(&course, CR_WORLD_EXIT_NOWHERE, 200));
    /* a show with nothing to show: on by its exit */
    CHECK(!tick(200, false) && !course.showing);
    CHECK(!tick(250, false) && was("load 2<-1 place 3@1,2 shown 3 keep"));
    CHECK(!dgx_ge_course_to(&course, -1, 0, false, 300) && !dgx_ge_course_to(&course, 99, 0, false, 300) && was(""));
    CHECK(dgx_ge_course_to(&course, cellar, 77, false, 300) && was("load 1<2 place 2@? shown 2 keep"));
    /* begun again though one is in it */
    CHECK(dgx_ge_course_to(&course, hall, CR_WORLD_ENTRY_IN, true, 300) && was("load 1<1 place 1@3,5< shown 1 "));
}

static void what_rules_say(void)
{
    in_the_hall();
    course.fresh = true; /* the rules of the game too */
    CHECK(dgx_ge_course_to(&course, hall, CR_WORLD_ENTRY_IN, false, 0) && timers.count == 1);
    was("load 1<1 fresh place 1@3,5< shown 1 keep");
    /* the rules of the map tell the cells, and let one fall */
    dgx_ge_course_event(&course, -1, CR_EVENT_PRESS_LAMP, 0);
    CHECK(roamers.count == 1 && roamers.first->actor.scene == hall && was(""));
    tick(0, false);
    CHECK(was("plate 7 "));
    CHECK(rooms.mods[LAMP_PRESSED] == 1 && rooms.mods[LAMP_TOLD] == 7);
    /* the timer of a cell goes to its life */
    tick(400, false);
    tick(450, false);
    CHECK(rooms.mods[LAMP_TOLD] == 9 && rooms.mods[LAMP_PRESSED] == 1);
    /* the game takes an appear before the course does */
    takes_appear = true;
    dgx_ge_course_event(&course, -1, CR_EVENT_PRESS_LAMP, 450);
    CHECK(roamers.count == 1);
    /* what lies in a cell gone, and nothing beside it */
    dgx_ge_world_t *w = things.world;
    dgx_ge_world_clear(w);
    for (int x = 0; x < 3; ++x) dgx_ge_world_add(w, &(dgx_ge_object_t){.scene = (uint16_t)hall, .kind = CR_BLOB_COIN, .x = (8 * x + 1) * 256, .y = 15 * 256});
    dgx_ge_world_add(w, &(dgx_ge_object_t){.scene = (uint16_t)hall, .kind = CR_BLOB_COIN, .x = 15 * 256, .y = 8 * 256});
    dgx_ge_world_add(w, &(dgx_ge_object_t){.scene = (uint16_t)hall, .kind = CR_BLOB_COIN, .x = 9 * 256, .y = 16 * 256});
    dgx_ge_world_add(w, &(dgx_ge_object_t){.scene = (uint16_t)hall, .kind = CR_BLOB_COIN, .x = 16 * 256, .y = 15 * 256});
    dgx_ge_world_add(w, &(dgx_ge_object_t){.scene = (uint16_t)hall, .kind = CR_BLOB_HERO, .x = 9 * 256, .y = 15 * 256}); /* no thing */
    things.thing = is_thing;
    dgx_ge_world_add(w, &(dgx_ge_object_t){.scene = (uint16_t)cellar, .kind = CR_BLOB_COIN, .x = 9 * 256, .y = 15 * 256});
    dgx_ge_course_event(&course, -1, CR_EVENT_WIPES, 450);
    dgx_ge_object_t o;
    int             left = 0;
    for (int32_t h = dgx_ge_world_next(w, hall, -1); h >= 0; h = dgx_ge_world_next(w, hall, h)) CHECK(dgx_ge_world_get(w, h, &o) && (++left, o.kind == CR_BLOB_HERO || o.x != 9 * 256 || o.y != 15 * 256));
    CHECK(left == 5 && dgx_ge_world_next(w, cellar, -1) >= 0);
    dgx_ge_world_clear(w);

    /* whose timers: those of the shade are the map's, to its rules and to the shade; the game's rules hear of none of them */
    dgx_ge_course_event(&course, SHADE, CR_EVENT_ARM, 500);
    CHECK(timers.count == 2 && timers.timers[1].owner_kind == DGX_GE_OWNER_MAP && timers.timers[1].owner == CR_WORLD_MAP_HOUSE);
    CHECK(timers.timers[1].map == CR_WORLD_MAP_HOUSE && timers.timers[1].scene == hall);
    tick(800, false);
    CHECK(level(CR_LEVEL_PARAM_BOMBS) == 1 && param(&course.actors[SHADE], CR_SHADE_PARAM_BOMBS) == 1 && param(&course.actors[FATE], CR_FATE_PARAM_BOMBS) == 0);
    CHECK(param(&course.actors[GAMER], CR_GAMER_PARAM_BOMBS) == 0 && param(&course.actors[GAMER], CR_GAMER_PARAM_SECONDS) == 0);
    /* those of the fate are the game's: it holds the clock, and lets it go */
    dgx_ge_course_event(&course, FATE, CR_EVENT_STOP, 800);
    CHECK(timers.timers[0].held && dgx_ge_timers_elapsed(&timers, CR_TIMER_CLOCK, 5000) == 800);
    dgx_ge_course_event(&course, FATE, CR_EVENT_GO_ON, 900);
    CHECK(!timers.timers[0].held);
    /* one of another map, one of the game's own owners, a clock with no event */
    dgx_ge_course_timer(&(dgx_ge_timer_t){.owner_kind = DGX_GE_OWNER_MAP, .owner = CR_WORLD_MAP_YARD, .event = CR_EVENT_BOMB}, 900, &course);
    dgx_ge_course_timer(&(dgx_ge_timer_t){.owner_kind = DGX_GE_OWNER_MAP, .owner = CR_WORLD_MAP_HOUSE, .event = 0xFF}, 900, &course);
    CHECK(level(CR_LEVEL_PARAM_BOMBS) == 1 && !fired_mine);
    dgx_ge_course_timer(&(dgx_ge_timer_t){.owner_kind = DGX_GE_OWNER_THING, .event = CR_EVENT_BOMB}, 900, &course);
    CHECK(fired_mine);
    /* one of the game: to those whose timers are the game's, with whatever they begin */
    dgx_ge_course_timer(&(dgx_ge_timer_t){.owner_kind = DGX_GE_OWNER_GAME, .event = CR_EVENT_BOMB}, 900, &course);
    CHECK(param(&course.actors[GAMER], CR_GAMER_PARAM_BOMBS) == 1 && param(&course.actors[FATE], CR_FATE_PARAM_BOMBS) == 1);
    CHECK(level(CR_LEVEL_PARAM_BOMBS) == 1 && param(&course.actors[SHADE], CR_SHADE_PARAM_BOMBS) == 1);

    /* by their names, one to another; and the game to them */
    dgx_ge_course_event(&course, FATE, CR_EVENT_TELLS_LEVEL, 950);
    CHECK(level(CR_LEVEL_PARAM_DEATHS) == 1 && course.going.going);
    /* a go is of the rules: a signal of another is the game's, and so are its timers */
    dgx_ge_actor_t hero;
    dgx_ge_actor_start(&hero, dgx_ge_kind(&kinds, CR_BLOB_HERO), 0, 0, 0, 0);
    CHECK(!dgx_ge_course_said(&course, &hero, DGX_GE_ANIM_SIGNAL, CR_WORLD_EXIT_WINDOW, 960) && course.going.go.scene == hall);
    CHECK(!dgx_ge_course_said(&course, &hero, DGX_GE_ANIM_TIMER_START, CR_TIMER_BOMB, 960) && timers.count == 1);
    CHECK(dgx_ge_course_said(&course, &hero, DGX_GE_ANIM_SOUND, 0, 960) && sounds == 2);
    /* there is no such one of the rules */
    dgx_ge_course_event(&course, RULES, CR_EVENT_DIED, 960);
    dgx_ge_course_event(&course, -2, CR_EVENT_DIED, 960);
    CHECK(level(CR_LEVEL_PARAM_DEATHS) == 1);
}

static void rules_live(void)
{
    create();
    dgx_ge_course_begin(&course, 0);
    tick(0, true);
    tick(100, false);
    CHECK(param(&course.actors[GAMER], CR_GAMER_PARAM_STEPS) == 2); /* told of the show, it began its rest again */
    const int32_t beats = level(CR_LEVEL_PARAM_BEATS);
    dgx_ge_course_play(&course, 1100);
    CHECK(param(&course.actors[GAMER], CR_GAMER_PARAM_STEPS) == 3 && level(CR_LEVEL_PARAM_BEATS) == beats + 1);
}

/* a map is laid by dice of its own */
static void dice(void)
{
    uint32_t seed = 77;
    dgx_ge_dice   = &seed;
    in_the_hall();
    const int32_t roll = level(CR_LEVEL_PARAM_ROLL);
    CHECK(seed == 77 && dgx_ge_dice == &seed && course.laid == 0);
    CHECK(dgx_ge_course_to(&course, yard, CR_WORLD_ENTRY_GATE, false, 5000) && course.laid == 5000);
    CHECK(level(CR_LEVEL_PARAM_ROLL) != roll && seed == 77);
    dgx_ge_dice = NULL;
}

static void save(void)
{
    create();
    saves = true;
    dgx_ge_course_begin(&course, 0);
    tick(0, true);
    tick(100, false);
    tick_to(150, 1600);
    const dgx_ge_pocket_t c = coin(5);
    dgx_ge_pockets_put(pockets, &c, 1);
    pack_vars.values[CR_GAME_VAR_LIVES] = 2;
    CHECK(dgx_ge_course_go(&course, CR_WORLD_EXIT_WINDOW, 1600) && !tick(1600, false) && saved_size > 0 && save_ms == 1600);
    const int32_t roll = level(CR_LEVEL_PARAM_ROLL);
    saves              = false;

    /* the game is switched on again: its titles, and by a button on from there */
    create();
    dgx_ge_pockets_clear(pockets);
    dgx_ge_course_begin(&course, 10000);
    tick(10000, false);
    was("show 0 ");
    dgx_ge_load_t        l;
    uint32_t             saved_ms;
    const dgx_ge_state_t st = state();
    /* refused, whatever of it is wrong, and nothing changes */
    uint8_t *bad = malloc(saved_size);
    size_t   crse = 0;
    while (crse + 4 <= saved_size && memcmp(saved + crse, "CRSE", 4)) ++crse;
    CHECK(crse + 16 <= saved_size && saved[crse + 4] == 8); /* its tag, its length, then the map, the scene, the entry, the dice */
    for (int how = 0; how < 6; ++how) {
        memcpy(bad, saved, saved_size);
        if (how == 0) bad[crse] = 'X';                       /* no such chunk */
        if (how == 1) bad[crse + 8] = CR_WORLD_MAP_HOUSE;    /* the scene is not of that map */
        if (how == 2) bad[crse + 9] = 99;                    /* no such scene */
        if (how == 3) bad[crse + 11] = CR_WORLD_ENTRY_STAIRS; /* it has no such entry */
        if (how == 4) bad[crse + 8] = CR_WORLD_MAP_TITLES, bad[crse + 9] = (uint8_t)titles, bad[crse + 11] = CR_WORLD_ENTRY_IN; /* a show is no place to begin */
        if (how == 5) memcpy(memmem(bad, saved_size, "TIMR", 4), "XXXX", 4); /* of the state */
        CHECK(dgx_ge_load_open(&l, bad, saved_size, dgx_ge_pack_id(&pack), &saved_ms));
        CHECK(!dgx_ge_course_load(&course, &st, &l, saved_ms, 10050));
        CHECK(was("") && course.showing && course.map == -1 && !course.loading && !course.actors[GAMER].anim && pack_vars.values[CR_GAME_VAR_LIVES] == 9);
    }
    free(bad);
    CHECK(dgx_ge_load_open(&l, saved, saved_size, dgx_ge_pack_id(&pack), &saved_ms) && saved_ms == 1600);
    CHECK(dgx_ge_course_load(&course, &st, &l, saved_ms, 10100));
    CHECK(was("load 2<-1 fresh place 3@1,2 shown 3 shown 3 ") && !course.showing && !course.loading && course.map == CR_WORLD_MAP_YARD);
    CHECK(coins() == 1 && pockets->places[0].params[0] == 5 && pack_vars.values[CR_GAME_VAR_LIVES] == 2);
    CHECK(dgx_ge_timers_elapsed(&timers, CR_TIMER_CLOCK, 10100) == 1500);
    CHECK(level(CR_LEVEL_PARAM_ROLL) == roll && level(CR_LEVEL_PARAM_CAME) == 1 && level(CR_LEVEL_PARAM_MAPS) == 1);
    /* what he had then is what he has as the map begins again */
    dgx_ge_pockets_clear(pockets);
    CHECK(dgx_ge_course_go(&course, CR_WORLD_EXIT_START, 10200) && !tick(10200, false) && coins() == 1);
    was("load 2<2 place 3@1,2 shown 3 ");
    /* taken while one is in the same map: that game is over, another is there */
    dgx_ge_course_event(&course, -1, CR_EVENT_LEFT, 10250);
    dgx_ge_course_event(&course, GAMER, CR_EVENT_BOMB, 10250);
    CHECK(level(CR_LEVEL_PARAM_LEFT) == 1 && param(&course.actors[GAMER], CR_GAMER_PARAM_BOMBS) == 1);
    CHECK(dgx_ge_load_open(&l, saved, saved_size, dgx_ge_pack_id(&pack), &saved_ms) && dgx_ge_course_load(&course, &st, &l, saved_ms, 10300));
    CHECK(was("load 2<2 fresh place 3@1,2 shown 3 shown 3 ") && level(CR_LEVEL_PARAM_LEFT) == 0 && param(&course.actors[GAMER], CR_GAMER_PARAM_BOMBS) == 0);
    /* its map is not to be had: nothing is laid over what there is */
    pack_vars.values[CR_GAME_VAR_LIVES] = 7;
    refused                             = CR_WORLD_MAP_YARD;
    CHECK(dgx_ge_load_open(&l, saved, saved_size, dgx_ge_pack_id(&pack), &saved_ms) && !dgx_ge_course_load(&course, &st, &l, saved_ms, 10400));
    CHECK(was("load 2<2 fresh ") && course.map == -1 && !course.loading && !course.map_rules.anim && pack_vars.values[CR_GAME_VAR_LIVES] != 2);
    refused = -1;
}

/* a game with no rooms, no shows, no rules, no frame: only its graph */
static bool plain_load(dgx_ge_course_t *c, int map, uint32_t now_ms, void *ctx)
{
    (void)c, (void)now_ms, (void)ctx;
    hear("load %d ", map);
    return true;
}

static void plain(void)
{
    dgx_ge_course_t c;
    heard_at = 0, heard[0] = 0;
    CHECK(dgx_ge_course_create(&c, &graph, &kinds, NULL, 0));
    c.load = plain_load;
    CHECK(dgx_ge_course_to(&c, hall, CR_WORLD_ENTRY_IN, false, 0) && c.map == CR_WORLD_MAP_HOUSE && was("load 1 "));
    CHECK(!dgx_ge_course_show(&c, 0, true, true));
    dgx_ge_course_play(&c, 0);
    /* with no frame a transition is at once */
    CHECK(dgx_ge_course_go(&c, CR_WORLD_EXIT_START, 100) && !dgx_ge_course_going(&c, 100, true) && was("load 1 ") && !c.going.going);
    /* a show it cannot play: he stays where he is */
    CHECK(dgx_ge_course_go(&c, CR_WORLD_EXIT_END, 200) && !dgx_ge_course_going(&c, 200, true) && c.scene == hall && !c.showing);
    CHECK(!dgx_ge_course_said(&c, &c.map_rules, DGX_GE_ANIM_TIMER_START, 0, 0));
    dgx_ge_course_destroy(&c);
    /* its shows alone: nothing of one is left in the scene, whose pictures are gone with it */
    CHECK(dgx_ge_course_create(&c, &graph, &kinds, NULL, 0));
    const dgx_ge_course_shows_t shows = {.scene = scene, .maps = maps, .next = -1, .skip = CR_WORLD_EXIT_SKIP, .timer = -1};
    dgx_ge_course_shows(&c, &shows);
    dgx_ge_course_begin(&c, 0);
    CHECK(c.showing && dgx_ge_course_show(&c, 0, false, true) && scene->set_count == 1);
    CHECK(dgx_ge_course_show(&c, 50, true, true) && !c.showing && c.scene == hall && scene->set_count == 0 && scene->actor_count == 0);
    dgx_ge_course_destroy(&c);
    /* and nothing at all given */
    CHECK(dgx_ge_course_create(&c, &graph, &kinds, NULL, 0) && dgx_ge_course_to(&c, hall, 0, false, 0) && c.scene == hall);
    dgx_ge_course_destroy(&c);
    dgx_ge_course_destroy(&c);
}

static void the_graph(void)
{
    dgx_ge_go_t go;
    CHECK(dgx_ge_graph_exit(&graph, titles, CR_WORLD_EXIT_SKIP, &go) && go.new_game && !go.of_map);
    CHECK(dgx_ge_graph_exit(&graph, titles, CR_WORLD_EXIT_NEXT, &go) && !go.new_game && !go.of_map);
    CHECK(dgx_ge_graph_exit(&graph, hall, CR_WORLD_EXIT_START, &go) && !go.new_game && go.of_map);
    CHECK(dgx_ge_graph_exit(&graph, hall, CR_WORLD_EXIT_AGAIN, &go) && go.new_game && go.of_map);
}

int main(int argc, char **argv)
{
    size_t   size;
    uint8_t *data = read_file(argc > 1 ? argv[1] : "build/course/course.pack", &size);
    CHECK(data && dgx_ge_pack_open(&pack, data, size));
    open_pack_scripts(&pack, CR_BLOB_SCRIPTS, CR_BLOB_VARIABLES);
    CHECK(dgx_ge_kinds_init(&kinds, &pack, 10));
    kinds.scripts    = &pack_scripts;
    const void *blob = dgx_ge_pack_blob(&pack, CR_BLOB_WORLD, &size);
    CHECK(dgx_ge_graph_open(&graph, blob, size));
    blob = dgx_ge_pack_blob(&pack, CR_BLOB_TILES, &size);
    CHECK(dgx_ge_tileset_open(&tiles, &pack, blob, size));
    titles = dgx_ge_graph_find(&graph, CR_WORLD_MAP_TITLES, 1), hall = dgx_ge_graph_find(&graph, CR_WORLD_MAP_HOUSE, 1);
    cellar = dgx_ge_graph_find(&graph, CR_WORLD_MAP_HOUSE, 2), yard = dgx_ge_graph_find(&graph, CR_WORLD_MAP_YARD, 1);
    tale = dgx_ge_graph_find(&graph, CR_WORLD_MAP_TALE, 1);

    dgx_screen_t *display = dgx_vscreen_init(64, 48, 16, DgxScreenRGB);
    frame                 = dgx_ge_frame_create(display, 0, 0, 64, 48);
    uint8_t map[16];
    const uint8_t (*rgb)[3];
    CHECK(dgx_ge_frame_add_colors(frame, rgb, dgx_ge_pack_set_colors(&pack, CR_SET_ART, &rgb), map));
    maps[CR_SET_ART] = map;
    scene            = dgx_ge_scene_create(frame, 2, 40, 8);
    CHECK(dgx_ge_rooms_create(&rooms, &graph, 2, COLS, ROWS, false) && dgx_ge_rooms_lives(&rooms, &kinds, 4));
    rooms.grid.tileset = &tiles, rooms.grid.maps = maps;
    rooms.lives.timers = &timers;
    dgx_ge_rooms_use(&rooms);
    CHECK(dgx_ge_roamers_create(&roamers, &rooms, &kinds, 4));
    CHECK(dgx_ge_things_create(&things, dgx_ge_world_create(16), &kinds, 2));
    pockets = dgx_ge_pockets_create(&kinds, 3, 0);

    the_graph();
    from_the_titles();
    from_a_scene();
    cut_short();
    clock_stands();
    doors();
    walks();
    again();
    new_game();
    where_there_is_no_way();
    what_rules_say();
    rules_live();
    dice();
    save();
    plain();

    dgx_ge_course_destroy(&course);
    dgx_ge_roamers_destroy(&roamers);
    dgx_ge_world_t *world = things.world;
    dgx_ge_things_destroy(&things);
    dgx_ge_world_destroy(&world);
    dgx_ge_pockets_destroy(&pockets);
    dgx_ge_timers_free(&timers);
    dgx_ge_rooms_destroy(&rooms);
    dgx_ge_scene_destroy(&scene);
    dgx_ge_kinds_free(&kinds);
    close_pack_scripts();
    free(data);
    CHECK_DONE();
}
