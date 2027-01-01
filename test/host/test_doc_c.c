/*
 * The C of docs/overview-en.md that answers the scripts ("What the game does for its scripts"), asks the rules of a map and
 * begins a dialog, as the document shows it: the blocks marked <!-- c --> are taken out of its text into build/doc_c.h,
 * compiled here and played with the kinds, the graph and the dialogs of docs/animation-en.md: a question answered, actors
 * that appear with params and go, a floor touched, a guard who turns at its end and at a wall, a neighbour found, a hero led back, a knight who draws, a floor that
 * falls and the things that lay on it, an actor of the map that falls through its rooms, a game led from its start through
 * two deaths into another map.
 */
#include "test_tcl.h"

#include "dgx_ge_anim.h"
#include "dgx_ge_course.h"
#include "dgx_ge_dialog.h"
#include "dgx_ge_game.h"
#include "dgx_ge_graph.h"
#include "dgx_ge_mask.h"
#include "dgx_ge_pack.h"
#include "dgx_ge_pockets.h"
#include "dgx_ge_roamers.h"
#include "dgx_ge_rooms.h"
#include "dgx_ge_scripts.h"
#include "dgx_ge_things.h"
#include "dgx_ge_ticks.h"
#include "dgx_ge_tiles.h"
#include "dgx_vscreen.h"

/* The numbers of the pack, read from the header the packer wrote, by the names of a game MYGAME. */
static char *header;

static int number(const char *name)
{
    char        line[96];
    snprintf(line, sizeof line, "#define K_%s ", name);
    const char *at = strstr(header, line);
    CHECK(at != NULL);
    if (!at) fprintf(stderr, "no K_%s in the header\n", name);
    return at ? atoi(at + strlen(line)) : 0;
}

#define MYGAME_BLOB_COIN        number("BLOB_COIN")
#define MYGAME_COIN_GAME_DANGER number("COIN_GAME_DANGER")
#define MYGAME_BLOB_HERO        number("BLOB_HERO")
#define MYGAME_BLOB_BRIDGE      number("BLOB_BRIDGE")
#define MYGAME_STYLE_TALK       number("STYLE_TALK")
#define MYGAME_EVENT_THROWN     number("EVENT_THROWN")
#define MYGAME_EVENT_UNFLOORED  number("EVENT_UNFLOORED")
/* the places of an array: constants, and those of the header (talking, below) */
#define MYGAME_BRIDGE_ROLE_KNIGHT 0
#define MYGAME_BRIDGE_ROLE_HERO   1
#define MYGAME_WHO_KNIGHT         0
#define MYGAME_WHO_LEVEL          1
#define MYGAME_WHO_COUNT          2

#include "doc_c.h"

static dgx_ge_strings_t strings;

enum { COLS = 20, ROWS = 8, CELL = 8, FLOOR = 6 };

static dgx_ge_actor_t *put(int place, const char *kind, const char *script, int x, int y)
{
    char name[64];
    snprintf(name, sizeof name, "BLOB_%s", kind);
    const dgx_ge_anim_t *anim = dgx_ge_kind(&kinds, number(name));
    snprintf(name, sizeof name, "%s_SCRIPT_%s", kind, script);
    CHECK(anim != NULL);
    if (!anim) exit(EXIT_FAILURE);
    dgx_ge_actor_start(&actors[place], anim, number(name), x, y, 0);
    actors[place].terrain = &ground;
    return &actors[place];
}

static void clear(void)
{
    for (int i = 0; i < ACTORS; i++) actors[i].anim = NULL, gone[i] = false, dgx_ge_collisions_remove(bodies, i);
}

/* [game danger]: a coin gives 10, and 40 more when more than two guards are about */
static void question(dgx_ge_vars_t *vars)
{
    for (int g = 2; g <= 3; g++) {
        vars->values[0] = 0;
        guards          = g;
        put(0, "COIN", "GOES", 50, 20);
        play(0);
        CHECK(vars->values[0] == (g > 2 ? 50 : 10));
        clear();
    }
    /* another kind numbers its questions itself: the same number of one that is no coin is not answered as a coin's */
    dgx_ge_actor_t *stone = put(0, "STONE", "FLIES", 50, 20);
    CHECK(answer(MYGAME_COIN_GAME_DANGER, stone, dgx_ge_expr_ask_ctx) == 0);
    clear();
}

/* a bomb throws three sparks, each with its own rise, and goes */
static void appearing(void)
{
    put(0, "BOMB", "BURSTS", 70, 30);
    play(60);
    int sparks = 0, rises = 0;
    for (int i = 1; i < ACTORS; i++) {
        if (!actors[i].anim) continue;
        sparks++, rises += actors[i].params[number("SPARK_PARAM_RISE")];
        CHECK(actors[i].script == number("SPARK_SCRIPT_FLIGHT") && actors[i].terrain == &ground);
        CHECK(dgx_ge_actor_x(&actors[i]) == 70 && dgx_ge_actor_y(&actors[i]) == 26);
    }
    CHECK(sparks == 3 && rises == 0 + 20 + 40);
    CHECK(actors[0].anim != NULL);
    play(300);
    CHECK(actors[0].anim == NULL);
    play(700);
    for (int i = 0; i < ACTORS; i++) CHECK(actors[i].anim == NULL);
}

/* a stone lands on the floor of tiles; a walker feels it under its feet, and its end */
static void touching(void)
{
    dgx_ge_actor_t *stone = put(0, "STONE", "FLIES", 10, 30);
    for (uint32_t t = 0; t <= 1000; t += 10) play(t);
    CHECK(stone->script == number("STONE_SCRIPT_LIES"));
    CHECK(dgx_ge_actor_y(stone) >= FLOOR * CELL - 1 && dgx_ge_actor_y(stone) <= FLOOR * CELL);
    clear();
    dgx_ge_actor_t *walker = put(0, "WALKER", "WALKS", 10, FLOOR * CELL - 1);
    for (uint32_t t = 0; t <= 300; t += 10) play(t);
    CHECK(walker->script == number("WALKER_SCRIPT_WALKS"));
    dgx_ge_actor_t *high = put(1, "WALKER", "FALLS", 10, 10);
    for (uint32_t t = 0; t <= 600; t += 10) play(t);
    CHECK(high->script != number("WALKER_SCRIPT_FALLS"));
    clear();
}

/* a guard asks what is ahead of him: he turns before the floor ends, on its right, and before a wall, on its left */
static void guarding(void)
{
    enum { WALL_AT = 2, ENDS_AT = 18 };
    uint16_t *cells = (uint16_t *)grid.cells;
    cells[(FLOOR - 1) * COLS + WALL_AT] = 1;
    for (int row = FLOOR; row < ROWS; ++row)
        for (int col = ENDS_AT; col < COLS; ++col) cells[row * COLS + col] = 0;
    dgx_ge_actor_t *guard = put(0, "GUARD", "WALKS", 90, FLOOR * CELL - 1);
    int             low = 1000, high = 0, turns = 0;
    bool            left = false;
    for (uint32_t t = 0; t <= 12000; t += 10) {
        play(t);
        const int x = dgx_ge_actor_x(guard);
        if (x < low) low = x;
        if (x > high) high = x;
        if (guard->flip != left) ++turns, left = guard->flip;
        CHECK(dgx_ge_actor_y(guard) == FLOOR * CELL - 1);
    }
    /* 12 points ahead is over the gap, 11 points from his body is the wall: he is no nearer than a step past that */
    CHECK(turns >= 3 && high >= ENDS_AT * CELL - 12 && high < ENDS_AT * CELL - 12 + 3);
    CHECK(low - 1 - (WALL_AT + 1) * CELL <= 11 && low - 1 - (WALL_AT + 1) * CELL > 11 - 3);
    clear();
    cells[(FLOOR - 1) * COLS + WALL_AT] = 0;
    for (int i = FLOOR * COLS; i < ROWS * COLS; i++) cells[i] = 1;
}

/* a dagger out of the belt is thrown, flies, lies on the floor, and is there when its scene is shown again */
static void thrown(void)
{
    const int       dagger = number("BLOB_DAGGER");
    dgx_ge_object_t o;
    CHECK(things_begin());
    comes_to_scene(3, 0);
    dgx_ge_actor_t *thrower = put(0, "THROWER", "STAND", 10, 20);
    thrower->pockets        = dgx_ge_pockets_create(&kinds, 6, DGX_GE_ANIM_CARRIED);
    dgx_ge_pockets_put(thrower->pockets, &(dgx_ge_pocket_t){.kind = (uint16_t)dagger, .script = (uint8_t)number("DAGGER_SCRIPT_LIES")}, 2);
    dgx_ge_actor_event(thrower, number("EVENT_THROW"), 0, hands_say, NULL);
    dgx_screen_t   *display = dgx_vscreen_init(COLS * CELL, ROWS * CELL, 16, DgxScreenRGB);
    dgx_ge_frame_t *frame   = dgx_ge_frame_create(display, 0, 0, COLS * CELL, ROWS * CELL);
    dgx_ge_scene_t *scene   = dgx_ge_scene_create(frame, 2, 0, 8);
    int             flying  = 0;
    for (uint32_t t = 0; t <= 1000; t += 10) {
        dgx_ge_actor_advance(thrower, t, hands_say, NULL);
        things_drawn(scene, t);
        CHECK(scene->actor_count <= 1);
        flying += scene->actor_count == 1 && dgx_ge_world_next(world, 3, -1) < 0;
    }
    CHECK(flying > 10 && dgx_ge_pockets_count(thrower->pockets, dagger) == 1);
    const int32_t lies = dgx_ge_world_next(world, 3, -1);
    CHECK(dgx_ge_world_get(world, lies, &o) && o.kind == dagger && o.script == number("DAGGER_SCRIPT_LIES"));
    CHECK(o.y >> 8 >= FLOOR * CELL - 1 && o.y >> 8 <= FLOOR * CELL && o.x >> 8 > 60);
    comes_to_scene(4, 1000);
    things_drawn(scene, 1000);
    CHECK(scene->actor_count == 0);
    comes_to_scene(3, 1100);
    things_drawn(scene, 1100);
    CHECK(scene->actor_count == 1 && scene->actors[0].x == o.x >> 8);
    /* one drinks of what it holds: empty at the swallow, 200 ms after it has begun */
    dgx_ge_actor_t *drinker = put(1, "DRINKER", "STAND", 30, 20), *flask = put(2, "FLASK", "HELD", 30, 20);
    CHECK(dgx_ge_actor_hold(drinker, number("POINT_HAND"), flask));
    dgx_ge_actor_event(drinker, number("EVENT_DRINK"), 1200, hands_say, NULL);
    dgx_ge_actor_advance(drinker, 1390, hands_say, NULL);
    CHECK(flask->script == number("FLASK_SCRIPT_HELD"));
    dgx_ge_actor_advance(drinker, 1410, hands_say, NULL);
    CHECK(flask->script == number("FLASK_SCRIPT_EMPTY") && flask->entered_ms == 1400 && flask->holder == drinker);
    dgx_ge_actor_drop(flask);
    dgx_ge_scene_destroy(&scene);
    dgx_ge_frame_destroy(&frame);
    dgx_screen_destroy(&display);
    dgx_ge_things_destroy(&things);
    dgx_ge_world_destroy(&world);
    dgx_ge_pockets_destroy(&thrower->pockets);
    clear();
}

/* a wolf sees a weak sheep, not itself, not a strong one, not one too far */
static void sensing(void)
{
    const int far = number("WOLF_PARAM_FAR"), hp = number("SHEEP_PARAM_HP");
    for (int k = 0; k < 3; k++) {
        dgx_ge_actor_t *wolf  = put(0, "WOLF", "PROWLS", 10, 20);
        dgx_ge_actor_t *sheep = put(1, "SHEEP", "GRAZE", k == 2 ? 140 : 60, 20);
        sheep->params[hp]     = k == 1 ? 3 : 1;
        for (uint32_t t = 0; t <= 400; t += 10) play(t);
        CHECK((wolf->script == number("WOLF_SCRIPT_CHASES")) == (k == 0));
        CHECK((wolf->params[far] >= 0) == (k == 0));
        clear();
    }
}

/* the hero dies in the cave, twice of three times back at the gate; the end leads into the tower, whose rules are the same */
static void led(void)
{
    size_t         size;
    const uint8_t *blob = dgx_ge_pack_blob(&pack, number("BLOB_WORLD"), &size);
    dgx_ge_go_t    way  = {0};
    const int      cave = number("WORLD_MAP_CAVE"), tower = number("WORLD_MAP_TOWER"), death = number("EVENT_DEATH");
    CHECK(blob && dgx_ge_graph_open(&graph, blob, size));
    place = dgx_ge_graph_find(&graph, cave, 2);
    CHECK(!rules_told(death, 0, &way)); /* in no map yet */
    comes_to_map(cave, 0);
    CHECK(!rules_told(-1, 10, &way));
    for (int i = 1; i <= 4; i++) {
        CHECK(rules_told(death, 100u * i, &way));
        CHECK(way.scene == dgx_ge_graph_find(&graph, cave, i == 3 ? 1 : 2));
    }
    CHECK(rules_told(number("EVENT_END"), 1000, &way) && way.scene == dgx_ge_graph_find(&graph, tower, 1));
    place = way.scene;
    comes_to_map(tower, 1000);
    CHECK(rules.anim && rules.params[number("LEVEL_PARAM_DEATHS")] == 0);
}

/* two loose floors, in the room shown and in the one beside it: each shakes, falls, and the dagger on it falls after it */
static void falling(const dgx_ge_tileset_t *tiles)
{
    static uint8_t cells[2 * ROOM_ROWS * ROOM_COLS];
    const int      dagger = number("BLOB_DAGGER"), cave = number("WORLD_MAP_CAVE"), below = 2 * ROOM_COLS, second = ROOM_ROWS * ROOM_COLS, loose = ROOM_COLS + 4;
    dgx_ge_object_t o;
    for (int i = 0; i < ROOM_COLS; i++) cells[below + i] = cells[second + below + i] = 1;
    cells[loose] = cells[second + loose] = 2;
    CHECK(things_begin() && rooms_begin(tiles, NULL) && dgx_ge_rooms_map(&rooms, cave, cells, NULL));
    dgx_screen_t   *display = dgx_vscreen_init(COLS * CELL, ROWS * CELL, 16, DgxScreenRGB);
    dgx_ge_frame_t *frame   = dgx_ge_frame_create(display, 0, 0, COLS * CELL, ROWS * CELL);
    dgx_ge_scene_t *scene   = dgx_ge_scene_create(frame, 2, 8, 8);
    int32_t         lies[2];
    for (int i = 0; i < 2; i++)
        lies[i] = dgx_ge_world_add(world, &(dgx_ge_object_t){.scene = (uint16_t)dgx_ge_graph_find(&graph, cave, 1 + i), .kind = (uint16_t)dagger,
                                                             .script = (uint8_t)number("DAGGER_SCRIPT_LIES"), .x = 36 * 256, .y = (CELL - 1) * 256});
    comes_to_room(dgx_ge_graph_find(&graph, cave, 1), scene, 0);
    CHECK(dgx_ge_rooms_tell(&rooms, loose, number("EVENT_TRODDEN"), 0, 0) && dgx_ge_rooms_tell(&rooms, second + loose, number("EVENT_TRODDEN"), 0, 0));
    for (uint32_t t = 0; t <= 300; t += 10) rooms_drawn(scene, t);
    for (int i = 0; i < 2; i++) CHECK(dgx_ge_world_get(world, lies[i], &o) && o.y >> 8 == CELL - 1 && dgx_ge_rooms_tile(&rooms, i * second + loose) == 2);
    for (uint32_t t = 310; t <= 1000; t += 10) rooms_drawn(scene, t);
    for (int i = 0; i < 2; i++) {
        CHECK(dgx_ge_world_get(world, lies[i], &o) && o.script == number("DAGGER_SCRIPT_LIES") && dgx_ge_rooms_tile(&rooms, i * second + loose) == 0);
        CHECK(o.scene == dgx_ge_graph_find(&graph, cave, 1 + i) && o.y >> 8 >= 2 * CELL - 1 && o.y >> 8 <= 2 * CELL);
    }
    dgx_ge_scene_destroy(&scene);
    dgx_ge_frame_destroy(&frame);
    dgx_screen_destroy(&display);
    dgx_ge_things_destroy(&things);
    dgx_ge_world_destroy(&world);
    dgx_ge_rooms_destroy(&rooms);
}

/* actors of the map: a plate falls on a floor, breaks, and a loose floor it tells falls too; a stone flies into the next room */
static void through_rooms(const dgx_ge_tileset_t *tiles)
{
    static uint8_t cells[2 * ROOM_ROWS * ROOM_COLS];
    const int      cave = number("WORLD_MAP_CAVE"), below = 2 * ROOM_COLS, second = ROOM_ROWS * ROOM_COLS;
    for (int i = 0; i < ROOM_COLS; i++) cells[below + i] = cells[second + below + i] = 1;
    cells[1] = 2; /* the cell its script tells: it has cells of 32 x 64, these are of 8 x 8 */
    CHECK(things_begin() && rooms_begin(tiles, NULL) && roamers_begin() && dgx_ge_rooms_map(&rooms, cave, cells, NULL));
    dgx_screen_t   *display = dgx_vscreen_init(COLS * CELL, ROWS * CELL, 16, DgxScreenRGB);
    dgx_ge_frame_t *frame   = dgx_ge_frame_create(display, 0, 0, COLS * CELL, ROWS * CELL);
    dgx_ge_scene_t *scene   = dgx_ge_scene_create(frame, 2, 8, 8);
    const int       first = dgx_ge_graph_find(&graph, cave, 1), next = dgx_ge_graph_find(&graph, cave, 2);
    comes_to_room(first, scene, 0);
    dgx_ge_actor_t *plate = dgx_ge_roamers_add(&roamers, number("BLOB_PLATE"), 0, first, 36, 2, 0);
    dgx_ge_actor_t *stone = dgx_ge_roamers_add(&roamers, number("BLOB_STONE"), number("STONE_SCRIPT_FLIES"), first, 70, 14, 0);
    CHECK(plate && stone);
    dgx_ge_roamers_event(&roamers, plate, number("EVENT_FALLS"), 0, roamers_say, NULL);
    roamers_drawn(scene, 10);
    CHECK(roamers.count == 2 && scene->actor_count == 2 && plate->script == number("PLATE_SCRIPT_DROPS"));
    int broke = 0;
    for (uint32_t t = 20; t <= 1000; t += 10) {
        roamers_drawn(scene, t);
        if (broke || roamers.count == 2) continue;
        broke = (int)t;
        CHECK(dgx_ge_rooms_tile(&rooms, 1) == 2);
    }
    CHECK(broke > 200 && broke < 600 && roamers.count == 1 && dgx_ge_rooms_tile(&rooms, 1) == 0);
    CHECK(&roamers.first->actor == stone && stone->scene == next && stone->script == number("STONE_SCRIPT_LIES"));
    CHECK(dgx_ge_actor_x(stone) < ROOM_COLS * CELL && dgx_ge_actor_y(stone) >= 2 * CELL - 1 && dgx_ge_actor_y(stone) <= 2 * CELL);
    dgx_ge_roamers_destroy(&roamers);
    dgx_ge_scene_destroy(&scene);
    dgx_ge_frame_destroy(&frame);
    dgx_screen_destroy(&display);
    dgx_ge_things_destroy(&things);
    dgx_ge_world_destroy(&world);
    dgx_ge_rooms_destroy(&rooms);
}

static uint8_t        level_cells[2 * ROOM_ROWS * ROOM_COLS];
static const uint8_t *tiles_of(int map) { return (void)map, level_cells; }

/* the game led by its graph: begun, back at the gate after a death, all of the map as it was; the next map */
static void course_led(const dgx_ge_tileset_t *tiles)
{
    const int cave = number("WORLD_MAP_CAVE"), tower = number("WORLD_MAP_TOWER"), dagger = number("BLOB_DAGGER");
    CHECK(things_begin() && rooms_begin(tiles, NULL) && roamers_begin());
    dgx_screen_t   *display = dgx_vscreen_init(COLS * CELL, ROWS * CELL, 16, DgxScreenRGB);
    dgx_ge_frame_t *frame   = dgx_ge_frame_create(display, 0, 0, COLS * CELL, ROWS * CELL);
    dgx_ge_scene_t *scene   = dgx_ge_scene_create(frame, 2, 8, 8);
    CHECK(course_begins(frame, scene, 1000) && course.map == cave && place == dgx_ge_graph_find(&graph, cave, 1));
    CHECK(actors[0].anim && dgx_ge_actor_x(&actors[0]) == 40 && who[MYGAME_WHO_LEVEL].actor == &course.map_rules);
    CHECK(dgx_ge_ticks_frame(&ticks, 1000) && !dgx_ge_ticks_frame(&ticks, 1019) && dgx_ge_ticks_frame(&ticks, 1100));
    dgx_ge_rooms_put(&rooms, 3, 1, 1100);
    dgx_ge_world_add(world, &(dgx_ge_object_t){.scene = (uint16_t)place, .kind = (uint16_t)dagger, .x = 36 * 256, .y = 7 * 256});
    dgx_ge_course_event(&course, -1, number("EVENT_DEATH"), 1100);
    CHECK(course.going.going && place == dgx_ge_graph_find(&graph, cave, 1));
    for (uint32_t t = 1110; course.going.going && t < 5000; t += 10) dgx_ge_ticks_frame(&ticks, t);
    CHECK(place == dgx_ge_graph_find(&graph, cave, 2) && dgx_ge_actor_x(&actors[0]) == 160);
    CHECK(dgx_ge_rooms_tile(&rooms, 3) == 0 && dgx_ge_world_next(world, dgx_ge_graph_find(&graph, cave, 1), -1) < 0);
    CHECK(course.map_rules.params[number("LEVEL_PARAM_DEATHS")] == 1);
    dgx_ge_course_event(&course, -1, number("EVENT_END"), 5000);
    for (uint32_t t = 5000; t < 9000; t += 10) dgx_ge_ticks_frame(&ticks, t);
    CHECK(!course.going.going && course.map == tower && dgx_ge_actor_x(&actors[0]) == 20 && course.map_rules.params[number("LEVEL_PARAM_DEATHS")] == 0);
    clear();
    named(NULL, NULL);
    dgx_ge_course_destroy(&course);
    dgx_ge_timers_free(&timers);
    dgx_ge_roamers_destroy(&roamers);
    dgx_ge_scene_destroy(&scene);
    dgx_ge_frame_destroy(&frame);
    dgx_screen_destroy(&display);
    dgx_ge_things_destroy(&things);
    dgx_ge_world_destroy(&world);
    dgx_ge_rooms_destroy(&rooms);
}

/* a trap that snaps rouses the knight, and the rules of the map lead away; with nobody under the names, nothing */
static void by_name(void)
{
    const int touched = number("EVENT_TOUCHED");
    CHECK(MYGAME_WHO_KNIGHT == number("WHO_KNIGHT") && MYGAME_WHO_LEVEL == number("WHO_LEVEL") && MYGAME_WHO_COUNT == number("WHO_COUNT"));
    comes_to_map(number("WORLD_MAP_CAVE"), 0);
    dgx_ge_graph_rule(&rules, -1, 0, say, NULL);
    for (int there = 0; there <= 1; there++) {
        dgx_ge_actor_t *trap = put(0, "TRAP", "LIES", 50, 20), *knight = put(1, "KNIGHT", "STAND", 60, 20);
        named(there ? knight : NULL, there ? &rules : NULL);
        play(10);
        CHECK(dgx_ge_actor_event(trap, touched, 50, say, NULL) && trap->script == number("TRAP_SCRIPT_SNAPS"));
        CHECK(knight->script == number(there ? "KNIGHT_SCRIPT_STRIKE" : "KNIGHT_SCRIPT_STAND"));
        CHECK(led_out == (there ? number("WORLD_EXIT_CHECKPOINT") : -1) && rules.params[number("LEVEL_PARAM_DEATHS")] == there);
        clear();
    }
    named(NULL, NULL);
}

/* the knight asked too often draws; the hero with a flask is let through, and has none after */
static void talking(void)
{
    CHECK(MYGAME_BRIDGE_ROLE_KNIGHT == number("BRIDGE_ROLE_KNIGHT") && MYGAME_BRIDGE_ROLE_HERO == number("BRIDGE_ROLE_HERO"));
    const int flask = number("BLOB_FLASK");
    for (int has = 0; has <= 1; has++) {
        dgx_ge_actor_t *knight = put(0, "KNIGHT", "STAND", 50, 20), *hero = put(1, "HERO", "STAND", 30, 20);
        knight->pockets = dgx_ge_pockets_create(&kinds, 2, DGX_GE_ANIM_CARRIED);
        hero->pockets   = dgx_ge_pockets_create(&kinds, 2, DGX_GE_ANIM_CARRIED);
        if (has) hero->pockets->places[0] = (dgx_ge_pocket_t){.kind = (uint16_t)flask, .count = 1};
        CHECK(meets(knight, hero, 0));
        CHECK(!strcmp(dgx_ge_string(&strings, talk.string), "Halt! Nobody crosses this bridge."));
        uint32_t t = 0;
        for (; t < 60000 && talk.state != DGX_GE_TALK_OVER; t += 100) {
            if (talk.state == DGX_GE_TALK_CHOOSING && has && talk.pick == 0) dgx_ge_talk_event(&talk, DGX_GE_UI_NEXT, t, t);
            else dgx_ge_talk_event(&talk, DGX_GE_UI_ACTIVATE, t, t);
            dgx_ge_talk_play(&talk, t, t, true);
        }
        CHECK(talk.state == DGX_GE_TALK_OVER);
        CHECK((knight->script == number("KNIGHT_SCRIPT_STRIKE")) == !has);
        CHECK(dgx_ge_pockets_count(hero->pockets, flask) == 0 && dgx_ge_pockets_count(knight->pockets, flask) == has);
        dgx_ge_pockets_destroy(&knight->pockets);
        dgx_ge_pockets_destroy(&hero->pockets);
        clear();
    }
}

int main(int argc, char **argv)
{
    char                    path[512];
    size_t                  size;
    static dgx_tcl_t        tcl;
    static dgx_tcl_memory_t memory;
    static uint16_t         cells[ROWS * COLS];
    dgx_ge_scripts_t        scripts;
    dgx_ge_tileset_t        tiles;
    dgx_ge_vars_t           vars;

    if (argc < 2) return fprintf(stderr, "usage: %s <directory of the packs of the documents>\n", argv[0]), EXIT_FAILURE;
    snprintf(path, sizeof path, "%s/animation_en_pack.h", argv[1]);
    uint8_t *text = read_file(path, &size);
    header        = calloc(1, size + 1);
    if (!text || !header) return EXIT_FAILURE;
    memcpy(header, text, size);
    free(text);
    snprintf(path, sizeof path, "%s/animation_en.pack", argv[1]);
    uint8_t *data = read_file(path, &size);
    CHECK(data && dgx_ge_pack_open(&pack, data, size));

    const uint8_t *blob = dgx_ge_pack_blob(&pack, number("BLOB_VARIABLES"), &size);
    CHECK(dgx_ge_vars_open(&vars, blob, size));
    dgx_ge_game_vars = &vars;
    memory           = (dgx_tcl_memory_t)DGX_TCL_MEMORY_HEAP(256 * 1024);
    CHECK(dgx_tcl_init(&tcl, &(dgx_tcl_config_t){.memory = &memory, .error = on_error}) == DGX_TCL_OK);
    CHECK(dgx_ge_scripts_load(&scripts, &tcl, &pack, number("BLOB_SCRIPTS"), &vars));
    CHECK(dgx_ge_kinds_init(&kinds, &pack, 64));
    kinds.scripts = &scripts;

    blob = dgx_ge_pack_blob(&pack, number("BLOB_GROUND"), &size);
    CHECK(dgx_ge_tileset_open(&tiles, &pack, blob, size));
    for (int i = FLOOR * COLS; i < ROWS * COLS; i++) cells[i] = 1;
    grid   = (dgx_ge_grid_t){.tileset = &tiles, .cells = cells, .cols = COLS, .rows = ROWS};

    blob = dgx_ge_pack_blob(&pack, number("BLOB_STRINGS"), &size);
    CHECK(dgx_ge_strings_open(&strings, blob, size));

    CHECK(begin());
    question(&vars);
    appearing();
    touching();
    guarding();
    thrown();
    sensing();
    led();
    falling(&tiles);
    through_rooms(&tiles);
    course_led(&tiles);
    by_name();
    talking();
    CHECK(errors == 0);

    dgx_ge_collisions_destroy(&bodies);
    dgx_ge_tileset_close(&tiles);
    dgx_ge_kinds_free(&kinds);
    dgx_ge_scripts_close(&scripts);
    dgx_tcl_deinit(&tcl);
    dgx_ge_vars_free(&vars);
    free(header);
    free(data);
    CHECK_DONE();
}
