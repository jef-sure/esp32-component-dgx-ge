/*
 * The actors of a map (dgx_ge_roamers.h), with build/rooms/rooms.pack: a board let fall by the life of a cell in a room nobody
 * looks at, through the rooms, taking a plank with it, down on a floor or out of the map; one that appears by a cell is played
 * from the next play, one that appears by another of them in the same; as many as there may be; a mouse over the edges, over
 * the ground of its own room; what is drawn from each room; the map taken away while one makes its step. And what the
 * commands give any actor: scene here, cell here, scene enter, appear -in.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "pack_scripts.h"
#include "dgx_ge_roamers.h"
#include "dgx_ge_things.h"
#include "dgx_vscreen.h"
#include "rooms_pack.h"

enum { COLS = 4, ROWS = 3, ROOM = COLS * ROWS, TOP = 8 };
enum { WALL = RM_TILES_TILE_WALL, FLOOR = RM_TILES_TILE_FLOOR, GATE = RM_TILES_TILE_GATE, PLANK = RM_TILES_TILE_PLANK };
#define CELL(room, col, row) (((room) - 1) * ROOM + (row) * COLS + (col))

/* rooms 1 and 2 side by side, 3 under 1, 4 under 2; 5 right of 2, and right of 5 is 1 again */
static const uint8_t house[5 * ROOM] = {
    /* 1 */ 0, 0, 0, 0, 0, 0, 0, 0, FLOOR, FLOOR, FLOOR, FLOOR,
    /* 2 */ 0, PLANK, 0, 0, 0, 0, 0, GATE, FLOOR, PLANK, 0, FLOOR,
    /* 3 */ 0, 0, 0, 0, 0, 0, 0, 0, FLOOR, 0, FLOOR, FLOOR,
    /* 4 */ 0, 0, 0, 0, 0, 0, 0, 0, FLOOR, WALL, 0, FLOOR,
    /* 5 */ 0, 0, 0, 0, 0, 0, 0, 0, FLOOR, FLOOR, FLOOR, FLOOR,
};

static dgx_ge_graph_t   graph;
static dgx_ge_rooms_t   rooms;
static dgx_ge_roamers_t roamers;
static dgx_ge_kinds_t   kinds;
static int              scene_of[6];
static int              sounds, signals;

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

static dgx_ge_actor_t *nudged; /* one told something at every sound, with nobody to hear it */

/* what the actors of the map say, but what is done for them */
static void says(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    (void)value, (void)at_ms;
    CHECK(ctx == &roamers);
    CHECK(what != DGX_GE_ANIM_APPEAR && what != DGX_GE_ANIM_VANISH && what != DGX_GE_ANIM_ENTER);
    sounds += what == DGX_GE_ANIM_SOUND;
    if (what == DGX_GE_ANIM_SOUND && nudged) dgx_ge_roamers_event(&roamers, nudged, RM_EVENT_BUMP, at_ms, NULL, NULL);
    if (what != DGX_GE_ANIM_SIGNAL) return;
    ++signals;
    dgx_ge_roamers_play(&roamers, at_ms, says, &roamers); /* within a play: nothing */
    CHECK(signals == 1 || roamers.steps == 1);
    dgx_ge_roamers_clear(&roamers); /* the map is taken away in the middle of its step */
    CHECK(roamers.first && &roamers.first->actor == a);
}

static int alive(void)
{
    int n = 0;
    for (const dgx_ge_roamer_t *m = roamers.first; m; m = m->next) ++n;
    CHECK(n == roamers.count);
    return n;
}

static bool at(const dgx_ge_roamer_t *m, int room, int x, int y)
{
    if (!m) return false;
    const int number = dgx_ge_rooms_number(&rooms, m->actor.scene), mx = dgx_ge_actor_x(&m->actor), my = dgx_ge_actor_y(&m->actor);
    if (number != room || mx != x || my != y) fprintf(stderr, "in room %d at %d, %d\n", number, mx, my);
    return number == room && mx == x && my == y;
}

/* what an actor of no map says of appearing and of rooms */
typedef struct {
    int     count;
    int     what[8];
    int32_t said[8][5];
} heard_t;

static void hears(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    (void)a, (void)value, (void)at_ms;
    heard_t *h = ctx;
    if ((what != DGX_GE_ANIM_APPEAR && what != DGX_GE_ANIM_ENTER) || h->count == 8) return;
    for (int i = 0; i < 5; ++i) h->said[h->count][i] = dgx_ge_anim_said(i);
    h->what[h->count++] = what;
}

static bool said(const heard_t *h, int i, int what, int32_t a, int32_t b, int32_t c, int32_t d, int32_t e)
{
    const int32_t *s = h->said[i];
    return i < h->count && h->what[i] == what && s[0] == a && s[1] == b && s[2] == c && s[3] == d && s[4] == e;
}

static const int32_t *ask(dgx_ge_actor_t *a, int scene, int event, heard_t *h)
{
    dgx_ge_actor_start(a, dgx_ge_kind(&kinds, RM_BLOB_ASKER), 0, 0, 0, 0);
    CHECK(a->scene == -1);
    a->scene = (int16_t)scene;
    dgx_ge_actor_event(a, event, 0, hears, h);
    dgx_ge_actor_advance(a, 0, hears, h);
    return a->params;
}

/* the life of a cell lets one appear */
static int heard_from = -1;
static void cell_says(dgx_ge_rooms_t *r, int cell, dgx_ge_actor_t *life, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    (void)life, (void)ctx;
    CHECK(r == &rooms);
    heard_from = cell;
    /* another that makes its step within that of the life is not the life */
    dgx_ge_actor_t other;
    heard_t        h = {0};
    const int32_t *p = ask(&other, scene_of[5], RM_EVENT_WHERE, &h);
    CHECK(p[0] == 5 && p[1] == -1);
    CHECK(dgx_ge_roamers_said(&roamers, what, value, at_ms, says, &roamers) == (what == DGX_GE_ANIM_APPEAR));
}

static unsigned hidden_by;
static int hides(const void *space, dgx_ge_rect_t body, int feet_x, int feet_y, unsigned what, dgx_ge_cut_t *cuts, int max)
{
    (void)space, (void)body, (void)feet_x, (void)feet_y, (void)cuts, (void)max;
    hidden_by |= what;
    return 0;
}

/* the actors of the frame, as the scene has them */
static int drawn(dgx_ge_scene_t *scene, const uint8_t *const *maps, int room, int *x, int *y)
{
    dgx_ge_scene_reset(scene, 0);
    CHECK(dgx_ge_rooms_show(&rooms, scene_of[room], scene));
    dgx_ge_scene_actors_begin(scene);
    CHECK(dgx_ge_roamers_items(&roamers, maps, 1, 0, scene));
    if (scene->actor_count) *x = scene->actors[scene->actor_count - 1].x, *y = scene->actors[scene->actor_count - 1].y;
    return scene->actor_count;
}

int main(int argc, char **argv)
{
    size_t        size = 0;
    uint8_t      *data = read_file(argc > 1 ? argv[1] : "build/rooms/rooms.pack", &size);
    dgx_ge_pack_t pack;
    CHECK(data && dgx_ge_pack_open(&pack, data, size));
    open_pack_scripts(&pack, RM_BLOB_SCRIPTS, -1);
    CHECK(dgx_ge_kinds_init(&kinds, &pack, 10));
    kinds.scripts = &pack_scripts;
    size_t           bytes;
    const void      *blob = dgx_ge_pack_blob(&pack, RM_BLOB_MAPS, &bytes);
    dgx_ge_tileset_t tiles;
    CHECK(dgx_ge_graph_open(&graph, blob, bytes));
    blob = dgx_ge_pack_blob(&pack, RM_BLOB_TILES, &bytes);
    CHECK(dgx_ge_tileset_open(&tiles, &pack, blob, bytes));
    for (int n = 1; n <= 5; ++n) scene_of[n] = dgx_ge_graph_find(&graph, 0, n);

    dgx_screen_t   *display = dgx_vscreen_init(64, 48, 16, DgxScreenRGB);
    dgx_ge_frame_t *frame   = dgx_ge_frame_create(display, 0, 0, 64, 48);
    uint8_t         map[16];
    const uint8_t (*rgb)[3];
    CHECK(dgx_ge_frame_add_colors(frame, rgb, dgx_ge_pack_set_colors(&pack, RM_SET_ART, &rgb), map));
    const uint8_t  *maps[RM_SET_COUNT] = {[RM_SET_ART] = map};
    dgx_ge_scene_t *scene = dgx_ge_scene_create(frame, 2, 80, 8);
    CHECK(scene);

    CHECK(dgx_ge_rooms_create(&rooms, &graph, 5, COLS, ROWS, true));
    rooms.grid.tileset = &tiles, rooms.grid.maps = maps, rooms.grid.y = TOP, rooms.grid.bottom_up = true;
    rooms.grid.layer_of[0] = 0, rooms.grid.layer_of[1] = 1;
    rooms.first = 1;
    rooms.said  = cell_says;
    CHECK(dgx_ge_rooms_map(&rooms, 0, house, NULL) && dgx_ge_rooms_lives(&rooms, &kinds, 6));
    dgx_ge_scene_reset(scene, 0);
    CHECK(dgx_ge_rooms_show(&rooms, scene_of[5], scene)); /* nobody looks at the rooms it falls through */

    /* ---- what the commands say of any actor ---- */
    dgx_ge_actor_t asker;
    heard_t        h = {0};
    const int32_t *p = ask(&asker, scene_of[2], RM_EVENT_WHERE, &h);
    CHECK(p[0] == 0 && asker.holding); /* no rooms given: an error of the script */
    dgx_ge_rooms_use(&rooms);
    p = ask(&asker, scene_of[2], RM_EVENT_WHERE, &h);
    CHECK(p[0] == 2 && p[1] == -1);
    p = ask(&asker, -1, RM_EVENT_WHERE, &h);
    CHECK(p[0] == -1 && p[1] == -1 && !h.count);
    ask(&asker, scene_of[2], RM_EVENT_LETS, &h);
    CHECK(h.count == 3 && said(&h, 0, DGX_GE_ANIM_APPEAR, 3, 4, RM_BLOB_MOUSE, 1, scene_of[2]));
    CHECK(said(&h, 1, DGX_GE_ANIM_APPEAR, 5, 6, RM_BLOB_MOUSE, 0, scene_of[4]) && said(&h, 2, DGX_GE_ANIM_APPEAR, 7, 8, RM_BLOB_MOUSE, 0, -1));
    h = (heard_t){0};
    ask(&asker, -1, RM_EVENT_LETS, &h);
    CHECK(said(&h, 0, DGX_GE_ANIM_APPEAR, 3, 4, RM_BLOB_MOUSE, 1, -1));
    h = (heard_t){0};
    p = ask(&asker, scene_of[2], RM_EVENT_MOVES, &h);
    CHECK(h.count == 2 && said(&h, 0, DGX_GE_ANIM_ENTER, scene_of[4], -8, 24, 0, 0) && said(&h, 1, DGX_GE_ANIM_ENTER, -1, 0, 0, 0, 0));
    CHECK(asker.scene == scene_of[2] && p[0] == 1 && asker.holding); /* the game's to do; 40000 points: an error */

    /* ---- made ---- */
    CHECK(!dgx_ge_roamers_create(&roamers, NULL, &kinds, 3) && !dgx_ge_roamers_create(&roamers, &rooms, NULL, 3) && !dgx_ge_roamers_create(&roamers, &rooms, &kinds, 0));
    dgx_ge_roamers_play(&roamers, 0, says, &roamers); /* none, of nothing */
    CHECK(dgx_ge_roamers_create(&roamers, &rooms, &kinds, 3) && !alive());

    /* ---- a board, let fall by a cell of a room nobody looks at ---- */
#define TICK(ms) (dgx_ge_roamers_play(&roamers, ms, says, &roamers), dgx_ge_rooms_play(&rooms, ms))
    CHECK(dgx_ge_rooms_tell(&rooms, CELL(2, 1, 0), RM_EVENT_CRUMBLE, 0, 0));
    TICK(100);
    CHECK(heard_from == CELL(2, 1, 0) && dgx_ge_rooms_tile(&rooms, CELL(2, 1, 0)) == 0 && alive() == 1);
    CHECK(at(roamers.first, 2, 8, 8) && roamers.first->actor.image == -1); /* it knows its room by the cell's, and has not played yet */
    CHECK(roamers.first->kind == RM_BLOB_BOARD && !roamers.first->actor.flip);
    TICK(100);
    CHECK(at(roamers.first, 2, 8, 8) && roamers.first->actor.image == RM_IMG_SLAB);
    TICK(199);
    CHECK(at(roamers.first, 2, 8, 8));
    TICK(200);
    CHECK(at(roamers.first, 2, 8, 16) && alive() == 1);
    /* through the plank of the last row: that goes, and one more falls from under it, in the room below, played in this play already */
    TICK(300);
    CHECK(alive() == 2 && dgx_ge_rooms_tile(&rooms, CELL(2, 1, 2)) == 0);
    CHECK(at(roamers.first, 2, 8, 24) && at(roamers.first->next, 4, 8, 8) && roamers.first->next->actor.image == RM_IMG_SLAB);
    TICK(400);
    CHECK(at(roamers.first, 4, 8, 8) && at(roamers.first->next, 4, 8, 16)); /* over the edge down by its script */
    CHECK(!sounds);
    TICK(500);
    CHECK(alive() == 1 && sounds == 1 && dgx_ge_rooms_tile(&rooms, CELL(4, 1, 2)) == FLOOR && at(roamers.first, 4, 8, 16));
    TICK(600);
    CHECK(!alive() && !roamers.first && sounds == 2);

    /* out of the map: under 3 no room of it; it goes on there till its script ends it */
    dgx_ge_actor_t *a = dgx_ge_roamers_add(&roamers, RM_BLOB_BOARD, 0, scene_of[3], 8, 24, 600);
    CHECK(a && a->scene == scene_of[3]);
    a->params[0] = 1, a->params[1] = 2;
    TICK(700);
    CHECK(alive() == 1 && a->scene == -1 && dgx_ge_actor_y(a) == 8 && !a->terrain && a->params[2] == -1);
    for (uint32_t ms = 800; ms <= 1300; ms += 100) TICK(ms);
    CHECK(alive() == 1);
    TICK(1400);
    CHECK(!alive());

    /* several ticks late in one call: the same */
    a = dgx_ge_roamers_add(&roamers, RM_BLOB_BOARD, 0, scene_of[2], 16, 8, 1400);
    a->params[0] = 2;
    TICK(1900);
    CHECK(alive() == 1 && at(roamers.first, 4, 16, 24));
    dgx_ge_roamers_clear(&roamers);
    CHECK(!alive());

    /* two come down at once; what one says is heard, whomever the game tells something meanwhile */
    nudged = dgx_ge_roamers_add(&roamers, RM_BLOB_MOUSE, 0, scene_of[1], 0, 0, 1900);
    for (int col = 0; col < 4; col += 3) {
        a = dgx_ge_roamers_add(&roamers, RM_BLOB_BOARD, 0, scene_of[4], 8 * col, 16, 1900);
        a->params[0] = col, a->params[1] = 1;
    }
    sounds = 0;
    TICK(2000);
    CHECK(alive() == 1 && sounds == 2);
    nudged = NULL;
    dgx_ge_roamers_clear(&roamers);

    /* as many as there may be, a kind there is none of */
    CHECK(!dgx_ge_roamers_add(&roamers, 999, 0, scene_of[1], 0, 0, 2000));
    for (int i = 0; i < 3; ++i) CHECK(dgx_ge_roamers_add(&roamers, RM_BLOB_MOUSE, 0, scene_of[1], i, 0, 2000));
    CHECK(!dgx_ge_roamers_add(&roamers, RM_BLOB_MOUSE, 0, scene_of[1], 9, 0, 2000) && alive() == 3 && roamers.told_full);
    CHECK(dgx_ge_actor_x(&roamers.first->actor) == 0 && dgx_ge_actor_x(&roamers.first->next->actor) == 1); /* in the order they came */
    /* one of them asks for the map to be taken away: the rest play no more, the memory goes after its step */
    dgx_ge_actor_event(&roamers.first->actor, RM_EVENT_CLEAR, 2000, NULL, NULL);
    CHECK(alive() == 3 && !signals);
    dgx_ge_roamers_clear(&roamers);
    a = dgx_ge_roamers_add(&roamers, RM_BLOB_MOUSE, 0, scene_of[1], 0, 0, 2000);
    dgx_ge_actor_t *b = dgx_ge_roamers_add(&roamers, RM_BLOB_MOUSE, 0, scene_of[1], 0, 0, 2000);
    CHECK(a && b);
    a->script = b->script = RM_MOUSE_SCRIPT_ENDS, a->entering = b->entering = true; /* to make their steps in the play; the second makes none */
    TICK(2000);
    CHECK(signals == 1 && !alive());
    /* and in the step an event of the game makes at once */
    a = dgx_ge_roamers_add(&roamers, RM_BLOB_MOUSE, 0, scene_of[1], 0, 0, 2100);
    dgx_ge_roamers_event(&roamers, a, RM_EVENT_CLEAR, 2100, says, &roamers);
    CHECK(signals == 2);
    TICK(2100);
    CHECK(!alive());

    /* ---- what they let appear: turned left or not, in its room, in another, out of the map ---- */
    a = dgx_ge_roamers_add(&roamers, RM_BLOB_ASKER, 0, scene_of[2], 0, 0, 2200);
    dgx_ge_roamers_event(&roamers, a, RM_EVENT_LETS, 2200, says, &roamers);
    TICK(2200);
    CHECK(alive() == 3 && roamers.told_full); /* no place for the third */
    CHECK(roamers.first->next->actor.flip && roamers.first->next->actor.scene == scene_of[2] && !roamers.first->next->next->actor.flip && roamers.first->next->next->actor.scene == scene_of[4]);
    /* an event to one that is none of them */
    ask(&asker, scene_of[2], RM_EVENT_WHERE, &h);
    CHECK(asker.script == RM_ASKER_SCRIPT_WHERE);
    dgx_ge_actor_start(&asker, dgx_ge_kind(&kinds, RM_BLOB_ASKER), 0, 0, 0, 0);
    dgx_ge_roamers_event(&roamers, &asker, RM_EVENT_WHERE, 2200, says, &roamers);
    CHECK(asker.script == 0);
    dgx_ge_roamers_clear(&roamers);
    /* the place of one that vanished is free in the same play */
    for (int i = 0; i < 2; ++i) dgx_ge_roamers_add(&roamers, RM_BLOB_MOUSE, 0, scene_of[1], 0, 0, 2300);
    a = dgx_ge_roamers_add(&roamers, RM_BLOB_MOUSE, 0, scene_of[1], 5, 5, 2300);
    dgx_ge_roamers_event(&roamers, a, RM_EVENT_SWAPS, 2300, says, &roamers);
    TICK(2300);
    CHECK(alive() == 3 && dgx_ge_actor_x(&roamers.first->next->next->actor) == 6);
    dgx_ge_roamers_clear(&roamers);
    /* one that lets another appear elsewhere in the middle of its run is over its own ground still: the gate of 2 stops it */
    a = dgx_ge_roamers_add(&roamers, RM_BLOB_MOUSE, 0, scene_of[2], 10, TOP + 14, 2400);
    roamers.asking = 1;
    dgx_ge_roamers_event(&roamers, a, RM_EVENT_LITTERS, 2400, says, &roamers);
    TICK(2700);
    CHECK(alive() == 2 && a->script == RM_MOUSE_SCRIPT_STOPPED && dgx_ge_actor_x(a) >= 28 && dgx_ge_actor_x(a) <= 30);
    CHECK(roamers.ground.asking == 1);
    roamers.asking = 0;
    dgx_ge_roamers_clear(&roamers);
    /* past the edge, which is the game's to see */
    a = dgx_ge_roamers_add(&roamers, RM_BLOB_MOUSE, 0, scene_of[1], 40, TOP + 14, 2800);
    TICK(2800);
    CHECK(at(roamers.first, 1, 40, TOP + 14));

    /* ---- over the edges by the engine: a mouse ---- */
    roamers.over_edges = true;
    TICK(2820);
    CHECK(at(roamers.first, 2, 8, TOP + 14));
    a->y += 24 * 256;
    TICK(2840);
    CHECK(at(roamers.first, 4, 8, TOP + 14));
    dgx_ge_roamers_clear(&roamers);
    a = dgx_ge_roamers_add(&roamers, RM_BLOB_MOUSE, 0, scene_of[1], 20, TOP + 14, 3000);
    dgx_ge_roamers_event(&roamers, a, RM_EVENT_RUNS, 3000, says, &roamers);
    int x = 0, y = 0;
    for (uint32_t ms = 3000; ms <= 3080; ms += 20) TICK(ms);
    CHECK(at(roamers.first, 1, 28, TOP + 14));
    /* its picture reaches into the room beside; that room round it on the other side too, from 2 */
    CHECK(drawn(scene, maps, 1, &x, &y) == 1 && x == 28 && y == TOP + 14);
    CHECK(drawn(scene, maps, 2, &x, &y) == 1 && x == -4 && y == TOP + 14);
    CHECK(drawn(scene, maps, 5, &x, &y) == 0 && drawn(scene, maps, 3, &x, &y) == 0 && drawn(scene, maps, 4, &x, &y) == 0);
    a->y += 2 * 256; /* lower: in the strip of the room above, over 3; and over 4, whose strip is the row of 2 */
    CHECK(drawn(scene, maps, 3, &x, &y) == 1 && x == 28 && y == TOP + 16 - 24);
    a->y -= 2 * 256;
    CHECK(drawn(scene, maps, 5, &x, &y) == 0);
    for (uint32_t ms = 3100; ms <= 3500; ms += 20) TICK(ms);
    CHECK(alive() == 1 && a->scene == scene_of[2] && a->script == RM_MOUSE_SCRIPT_STOPPED && a->params[0] == 2 && a->params[1] == 1);
    CHECK(dgx_ge_actor_x(a) >= 28 && dgx_ge_actor_x(a) <= 30); /* at the gate of the room it has come into */
    CHECK(drawn(scene, maps, 5, &x, &y) == 1 && x < 0 && drawn(scene, maps, 2, &x, &y) == 1);
    /* over an edge with no room behind it: lost */
    a->x = -3 * 256;
    a->scene = (int16_t)scene_of[3];
    TICK(3520);
    CHECK(!alive());

    /* what hides it, by what its script says it is behind */
    a = dgx_ge_roamers_add(&roamers, RM_BLOB_MOUSE, 0, scene_of[1], 8, 20, 3560);
    TICK(3560);
    CHECK(dgx_ge_scene_hides(scene, 1, hides));
    CHECK(drawn(scene, maps, 1, &x, &y) == 1 && !hidden_by);
    a->behind = 2;
    CHECK(drawn(scene, maps, 1, &x, &y) == 1 && hidden_by == 2);
    dgx_ge_roamers_clear(&roamers);

    /* no room for one in the scene: told */
    dgx_ge_scene_t *tight = dgx_ge_scene_create(frame, 2, 80, 1);
    for (int i = 0; i < 2; ++i) dgx_ge_roamers_add(&roamers, RM_BLOB_MOUSE, 0, scene_of[1], 8, 20, 3600);
    TICK(3600);
    CHECK(dgx_ge_rooms_show(&rooms, scene_of[1], tight));
    dgx_ge_scene_actors_begin(tight);
    CHECK(!dgx_ge_roamers_items(&roamers, maps, 1, 0, tight));
    dgx_ge_scene_destroy(&tight);

    /* ---- a thing of a scene knows its room as well ---- */
    {
        dgx_ge_things_t things;
        dgx_ge_world_t *w = dgx_ge_world_create(4);
        CHECK(w && dgx_ge_things_create(&things, w, &kinds, 2));
        dgx_ge_world_add(w, &(dgx_ge_object_t){.scene = (uint16_t)scene_of[4], .kind = RM_BLOB_ASKER, .x = 0, .y = 0});
        dgx_ge_things_show(&things, scene_of[4], 0);
        CHECK(things.places[0].used && things.places[0].actor.scene == scene_of[4]);
        /* over an edge of its scene: in the next one at once, before what it meets there */
        things.ctx = &rooms, things.leaves = dgx_ge_rooms_leaves;
        things.places[0].actor.x = 3 * 256, things.places[0].actor.y = (TOP - 3) * 256, things.places[0].actor.vx = 1;
        dgx_ge_things_play(&things, 10, NULL, NULL);
        CHECK(things.places[0].actor.scene == scene_of[2]);
        dgx_ge_things_destroy(&things);
        dgx_ge_world_destroy(&w);
    }

    dgx_ge_roamers_destroy(&roamers); /* with two alive */
    CHECK(!alive() && !dgx_ge_roamers_add(&roamers, RM_BLOB_MOUSE, 0, scene_of[1], 0, 0, 0));
    dgx_ge_rooms_destroy(&rooms);
    dgx_ge_scene_destroy(&scene);
    dgx_ge_frame_destroy(&frame);
    dgx_screen_destroy(&display);
    dgx_ge_tileset_close(&tiles);
    dgx_ge_kinds_free(&kinds);
    close_pack_scripts();
    free(data);
    CHECK_DONE();
}
