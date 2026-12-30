/*
 * The rooms of a map (dgx_ge_rooms.h), with build/rooms/rooms.pack: a house of five rooms of 4 x 3 cells that does not lie
 * flat. Cells found over the edges, a corner to be reached one way only, out of the map; what is solid there; the room shown
 * with its neighbours' pieces and the strip of the room above, and drawn after changes exactly as laid anew, in its own cells
 * and in those of every room round it, only what looks otherwise sent; the lives of cells; a floor gone from under things, in
 * the room shown and in another; a thing over the edge; the questions of scripts; saved and loaded.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "pack_scripts.h"
#include "dgx_ge_input.h"
#include "dgx_ge_rooms.h"
#include "dgx_ge_save.h"
#include "dgx_vscreen.h"
#include "rooms_pack.h"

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

enum { COLS = 4, ROWS = 3, ROOM = COLS * ROWS, TOP = 8 /* the strip is over it */ };
enum { AIR, WALL = RM_TILES_TILE_WALL, FLOOR = RM_TILES_TILE_FLOOR, GATE = RM_TILES_TILE_GATE, LOOSE = RM_TILES_TILE_LOOSE, SHELF = RM_TILES_TILE_SHELF, MOSS = RM_TILES_TILE_MOSS,
       POST = RM_TILES_TILE_POST, WATER = RM_TILES_TILE_WATER, HATCH = RM_TILES_TILE_HATCH };

/* the cell of a room (1..5) at a column and a row of its own */
#define CELL(room, col, row) (((room) - 1) * ROOM + (row) * COLS + (col))

static const uint8_t house[5 * ROOM] = {
    /* 1 */ 0, 0, 0, 0,          0, GATE, 0, 0,        FLOOR, FLOOR, LOOSE, FLOOR,
    /* 2 */ WALL, 0, 0, 0,       0, MOSS, 0, GATE,     FLOOR, LOOSE, FLOOR, WALL,
    /* 3 */ MOSS, 0, MOSS, 0,    0, 0, 0, 0,           FLOOR, FLOOR, FLOOR, FLOOR,
    /* 4 */ MOSS, 0, 0, 0,       0, 0, 0, 0,           FLOOR, FLOOR, FLOOR, FLOOR,
    /* 5 */ 0, 0, 0, 0,          MOSS, 0, 0, 0,        SHELF, 0, FLOOR, FLOOR,
};
static uint8_t house_mods[5 * ROOM];

static dgx_ge_graph_t  graph;
static dgx_ge_rooms_t  rooms;
static dgx_ge_things_t things;
static int             scene_of[6]; /* the numbers of the scenes of the rooms 1..5 */

/* the decoration of a room: the shade of each of its cells its column, and one more in the strip */
static uint32_t        shades[6][2][ROOM];
static const uint32_t *shades_of(int room, bool strip, void *ctx)
{
    (void)ctx;
    return shades[room][strip];
}

static int      signalled = -1, sounded = -1;
static uint32_t signalled_at;

static void on_signal(dgx_ge_rooms_t *r, int cell, int value, uint32_t at_ms, void *ctx)
{
    CHECK(r == &rooms && value == 1 && ctx == &signalled);
    signalled = cell, signalled_at = at_ms;
}

static void on_sound(dgx_ge_rooms_t *r, int cell, int sound, uint32_t at_ms, void *ctx)
{
    (void)at_ms, (void)ctx;
    CHECK(r == &rooms && sound == 0);
    sounded = cell;
}

/* what the game draws otherwise beyond the room: from the strip, the cell left of it is a wall when it says so */
static bool walls_left;
static bool seen(const dgx_ge_rooms_t *r, bool strip, int col, int row, dgx_ge_room_cell_t *cell, void *ctx)
{
    (void)r, (void)ctx;
    if (!walls_left || strip || col != -1 || row != 0) return false;
    *cell = (dgx_ge_room_cell_t){.tile = WALL};
    return true;
}

/* is the set of a scene what a room shown anew has? */
static bool as_shown_anew(const dgx_ge_scene_t *s, dgx_ge_scene_t *whole)
{
    static dgx_ge_rooms_t again; /* the same map, its room shown for the first time */
    CHECK(dgx_ge_rooms_create(&again, &graph, 5, COLS, ROWS, true));
    again.grid = rooms.grid;
    again.first = rooms.first, again.strip_tile = rooms.strip_tile, again.variants = rooms.variants, again.seen = rooms.seen;
    memcpy(again.solid, rooms.solid, sizeof again.solid), memcpy(again.drawn, rooms.drawn, sizeof again.drawn);
    CHECK(dgx_ge_rooms_map(&again, 0, rooms.tiles, rooms.mods));
    dgx_ge_scene_reset(whole, 0);
    CHECK(dgx_ge_rooms_show(&again, rooms.scene, whole));
    bool same = whole->set_count == s->set_count;
    for (int i = 0; same && i < s->set_count; ++i) same = dgx_ge_item_same(&s->set[i], &whole->set[i]);
    dgx_ge_rooms_destroy(&again);
    return same;
}

static void nothing_said(dgx_ge_actor_t *a, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    (void)a, (void)ctx;
    dgx_ge_rooms_said(&rooms, what, value, at_ms);
}

static int32_t lay(dgx_ge_world_t *w, int room, int kind, int script, int x, int y)
{
    return dgx_ge_world_add(w, &(dgx_ge_object_t){.scene = (uint16_t)scene_of[room], .kind = (uint16_t)kind, .script = (uint8_t)script, .x = x * 256, .y = y * 256});
}

static bool lies(const dgx_ge_world_t *w, int32_t handle, int room, int x, int y)
{
    dgx_ge_object_t o;
    if (!dgx_ge_world_get(w, handle, &o)) return false;
    if (o.scene != scene_of[room] || o.x >> 8 != x || abs((o.y >> 8) - y) > 1)
        fprintf(stderr, "lies in scene %d at %d, %d\n", o.scene, (int)(o.x >> 8), (int)(o.y >> 8));
    return o.scene == scene_of[room] && o.x >> 8 == x && abs((o.y >> 8) - y) <= 1;
}

/* an actor of the asking kind, told an event: its params */
static const int32_t *ask(dgx_ge_kinds_t *kinds, dgx_ge_actor_t *a, int event, uint32_t now)
{
    dgx_ge_actor_start(a, dgx_ge_kind(kinds, RM_BLOB_ASKER), 0, 0, 0, now);
    dgx_ge_actor_event(a, event, now, nothing_said, NULL);
    dgx_ge_actor_advance(a, now, nothing_said, NULL);
    return a->params;
}

int main(int argc, char **argv)
{
    size_t        size = 0;
    uint8_t      *data = read_file(argc > 1 ? argv[1] : "build/rooms/rooms.pack", &size);
    dgx_ge_pack_t pack;
    CHECK(data && dgx_ge_pack_open(&pack, data, size));
    open_pack_scripts(&pack, RM_BLOB_SCRIPTS, -1);
    dgx_ge_kinds_t kinds;
    CHECK(dgx_ge_kinds_init(&kinds, &pack, 8));
    kinds.scripts = &pack_scripts;
    size_t           bytes;
    const void      *blob = dgx_ge_pack_blob(&pack, RM_BLOB_MAPS, &bytes);
    dgx_ge_tileset_t tiles;
    CHECK(dgx_ge_graph_open(&graph, blob, bytes));
    blob = dgx_ge_pack_blob(&pack, RM_BLOB_TILES, &bytes);
    CHECK(dgx_ge_tileset_open(&tiles, &pack, blob, bytes));
    for (int n = 1; n <= 5; ++n) scene_of[n] = dgx_ge_graph_find(&graph, 0, n);
    for (int n = 0; n <= 5; ++n)
        for (int k = 0; k < ROOM; ++k) shades[n][0][k] = (uint32_t)k & 1u, shades[n][1][k] = ((uint32_t)k & 1u) + 1;

    dgx_screen_t   *display = dgx_vscreen_init(64, 48, 16, DgxScreenRGB);
    dgx_ge_frame_t *frame   = dgx_ge_frame_create(display, 0, 0, 64, 48);
    uint8_t         map[16];
    const uint8_t (*rgb)[3];
    const int       colors = dgx_ge_pack_set_colors(&pack, RM_SET_ART, &rgb);
    CHECK(colors && dgx_ge_frame_add_colors(frame, rgb, colors, map));
    const uint8_t  *maps[RM_SET_COUNT] = {[RM_SET_ART] = map};
    dgx_ge_scene_t *scene = dgx_ge_scene_create(frame, 2, 80, 8), *whole = dgx_ge_scene_create(frame, 2, 80, 8);
    CHECK(scene && whole);

    /* ---- the map ---- */
    CHECK(dgx_ge_rooms_create(&rooms, &graph, 5, COLS, ROWS, true));
    rooms.grid.tileset = &tiles, rooms.grid.maps = maps, rooms.grid.y = TOP, rooms.grid.bottom_up = true;
    rooms.grid.layer_of[0] = 0, rooms.grid.layer_of[1] = 1;
    rooms.first      = 1;
    rooms.empty_mod  = 7;
    rooms.strip_tile = FLOOR;
    rooms.ctx        = &signalled;
    rooms.signal = on_signal, rooms.sound = on_sound, rooms.variants = shades_of, rooms.seen = seen;
    memcpy(rooms.solid, (dgx_ge_beyond_t){{WALL, WALL, WALL}, {WALL, 0, WALL}, {0, 0, 0}}, sizeof rooms.solid);
    memcpy(rooms.drawn, (dgx_ge_beyond_t){{WALL, MOSS, WALL}, {WALL, 0, FLOOR}, {MOSS, 0, MOSS}}, sizeof rooms.drawn);
    CHECK(dgx_ge_rooms_at(&rooms, scene_of[1], 0, 0) == -1 && !dgx_ge_rooms_has(&rooms, 0)); /* no map yet */
    CHECK(!dgx_ge_rooms_map(&rooms, 7, house, house_mods));
    house_mods[CELL(3, 2, 1)] = 5;
    CHECK(dgx_ge_rooms_map(&rooms, 0, house, house_mods) && rooms.count == 5);
    {
        dgx_ge_rooms_t small;
        CHECK(dgx_ge_rooms_create(&small, &graph, 4, COLS, ROWS, false));
        small.first = 1;
        CHECK(!dgx_ge_rooms_map(&small, 0, house, NULL)); /* five rooms */
        CHECK(!dgx_ge_rooms_has(&small, 0) && dgx_ge_rooms_map(&small, 1, house, NULL) == false); /* the yard is numbered 0, before the first */
        small.first = 0;
        CHECK(dgx_ge_rooms_map(&small, 1, house, NULL) && small.count == 1 && dgx_ge_rooms_mod(&small, 0) == 0);
        dgx_ge_rooms_destroy(&small);
    }

    /* ---- cells over the edges ---- */
#define AT(room, col, row) dgx_ge_rooms_at(&rooms, scene_of[room], col, row)
    CHECK(AT(1, 0, 0) == 0 && AT(1, 3, 2) == ROOM - 1 && AT(2, 1, 1) == CELL(2, 1, 1));
    CHECK(AT(1, 4, 1) == CELL(2, 0, 1) && AT(2, -1, 1) == CELL(1, 3, 1) && AT(1, 1, 3) == CELL(3, 1, 0) && AT(3, 1, -1) == CELL(1, 1, 2));
    CHECK(AT(1, 4, 3) == CELL(4, 0, 0));                                /* across, then down */
    CHECK(AT(1, 8, 0) == CELL(5, 0, 0) && AT(1, 13, 0) == CELL(1, 1, 0)); /* round: right of 5 is 1 again */
    CHECK(AT(1, -1, 0) == -1 && AT(1, 0, -1) == -1 && AT(3, 0, 3) == -1); /* under 3 is a room of another map */
    CHECK(AT(3, 4, -1) == -1);                                          /* no way across from 3, though 2 is over there */
    CHECK(dgx_ge_rooms_at(&rooms, 99, 0, 0) == -1 && dgx_ge_rooms_at(&rooms, -1, 0, 0) == -1);
    for (int n = 1; n <= 5; ++n) CHECK(dgx_ge_rooms_numbered(&rooms, n) == scene_of[n] && dgx_ge_rooms_number(&rooms, scene_of[n]) == n);
    CHECK(dgx_ge_rooms_numbered(&rooms, 0) == -1 && dgx_ge_rooms_numbered(&rooms, 6) == -1);
    CHECK(dgx_ge_rooms_number(&rooms, -1) == -1 && dgx_ge_rooms_number(&rooms, dgx_ge_graph_find(&graph, 1, 0)) == -1);
    int col, row;
    CHECK(dgx_ge_rooms_scene(&rooms, CELL(4, 3, 1), &col, &row) == scene_of[4] && col == 3 && row == 1);
    CHECK(dgx_ge_rooms_scene(&rooms, -1, NULL, NULL) == -1 && dgx_ge_rooms_scene(&rooms, 60, NULL, NULL) == -1);
    CHECK(dgx_ge_rooms_tile(&rooms, CELL(1, 1, 1)) == GATE && dgx_ge_rooms_mod(&rooms, CELL(3, 2, 1)) == 5 && dgx_ge_rooms_tile(&rooms, -1) == 0);

    /* ---- what is solid ---- */
    {
        dgx_ge_ground_t  g;
        dgx_ge_contact_t c;
        dgx_ge_rooms_ground(&rooms, &g, scene_of[1], 0);
#define SOLID(x, y) g.terrain.touches(NULL, (x)*256, (y)*256, &c, g.terrain.ctx)
        CHECK(!SOLID(1, TOP + 1) && SOLID(1, TOP + 16) && c.ny < 0 && c.surface == FLOOR && !SOLID(1, TOP + 18));
        CHECK(!SOLID(33, TOP + 9) && SOLID(33, TOP + 1) && c.surface == WALL); /* the cells 4, 1 and 4, 0: the first column of 2 */
        CHECK(SOLID(-1, TOP + 1) && c.surface == WALL && SOLID(1, TOP - 1));       /* no room: a wall */
        dgx_ge_rooms_ground(&rooms, &g, scene_of[3], 0);
        CHECK(SOLID(1, TOP + 16) && !SOLID(1, TOP + 25));                       /* nothing under the map */
        CHECK(SOLID(33, TOP - 7) && c.surface == WALL);                         /* over the corner, across first: a wall, and not the floor of 2 */
        dgx_ge_rooms_ground(&rooms, &g, scene_of[5], 0);
        CHECK(!SOLID(3, TOP + 16) && SOLID(9, TOP + 16));                       /* a shelf into the next cell */
#undef SOLID
        CHECK(dgx_ge_rooms_floor(&rooms, CELL(1, 0, 2)) && !dgx_ge_rooms_floor(&rooms, CELL(1, 0, 1)) && !dgx_ge_rooms_floor(&rooms, -1));
        CHECK(!dgx_ge_rooms_floor(&rooms, CELL(1, 1, 1))); /* a gate stands there */
    }
    {
        int s = scene_of[1], dx = 5, dy = 5;
        CHECK(dgx_ge_rooms_leaves(&s, 10, TOP + 5, &dx, &dy, &rooms) && s == scene_of[1] && !dx && !dy);
        CHECK(dgx_ge_rooms_leaves(&s, 34, TOP + 5, &dx, &dy, &rooms) && s == scene_of[2] && dx == -32 && !dy);
        CHECK(dgx_ge_rooms_leaves(&s, 3, TOP + 24, &dx, &dy, &rooms) && s == scene_of[4] && !dx && dy == -24);
        CHECK(!dgx_ge_rooms_leaves(&s, 3, TOP + 24, &dx, &dy, &rooms) && s == scene_of[4]);
    }

    /* ---- a room shown ---- */
    dgx_ge_scene_reset(scene, 0);
    CHECK(!dgx_ge_rooms_show(&rooms, dgx_ge_graph_find(&graph, 1, 0), scene)); /* of another map */
    for (int room = 1; room <= 5; ++room) {
        dgx_ge_scene_reset(scene, 0);
        CHECK(dgx_ge_rooms_show(&rooms, scene_of[room], scene) && scene->set_count && as_shown_anew(scene, whole));
    }
    {
        /* what the neighbours make of 3: its first moss has the floor of 1 over it, no wall, no lip under it; so has the third; */
        /* of 4: its moss is under the floor of 2; of 2: over the room is no room, a wall in the drawn table is not over the moss in row 1 */
        dgx_ge_scene_reset(scene, 0);
        CHECK(dgx_ge_rooms_show(&rooms, scene_of[3], scene));
        const int plain = scene->set_count;
        dgx_ge_rooms_put(&rooms, CELL(1, 2, 2), WALL, 0); /* in the room above: over the moss of column 2 */
        CHECK(dgx_ge_rooms_draw(&rooms, scene, 0) && as_shown_anew(scene, whole));
        CHECK(scene->set_count == plain + 1); /* its lip; in the strip a brick for the slab */
        dgx_ge_rooms_put(&rooms, CELL(1, 2, 2), LOOSE, 0);
        CHECK(dgx_ge_rooms_draw(&rooms, scene, 0) && scene->set_count == plain && as_shown_anew(scene, whole));
        /* the corner over 3 to the right is seen though nobody goes there: the lip of the strip's last floor is not */
        CHECK(dgx_ge_rooms_tile(&rooms, CELL(2, 0, 2)) == FLOOR);
        dgx_ge_rooms_put(&rooms, CELL(2, 0, 2), AIR, 0);
        CHECK(dgx_ge_rooms_mod(&rooms, CELL(2, 0, 2)) == 7); /* an empty cell's */
        CHECK(dgx_ge_rooms_draw(&rooms, scene, 0) && as_shown_anew(scene, whole));
        dgx_ge_rooms_put(&rooms, CELL(2, 0, 2), WALL, 0);
        dgx_ge_rooms_put(&rooms, CELL(3, 3, 0), POST, 0); /* its lip: the wall is over it to the right */
        CHECK(dgx_ge_rooms_draw(&rooms, scene, 0) && as_shown_anew(scene, whole));
        const int with = scene->set_count;
        dgx_ge_rooms_put(&rooms, CELL(2, 0, 2), FLOOR, 0);
        CHECK(dgx_ge_rooms_draw(&rooms, scene, 0) && as_shown_anew(scene, whole) && scene->set_count == with - 1);
    }
    {
        /* two cells beyond the edge: the lip of the post beside the room is laid in it, by the wall on the far side of the post */
        dgx_ge_rooms_put(&rooms, CELL(1, 3, 1), POST, 0);
        dgx_ge_scene_reset(scene, 0);
        CHECK(dgx_ge_rooms_show(&rooms, scene_of[2], scene));
        const int without = scene->set_count;
        dgx_ge_rooms_put(&rooms, CELL(1, 2, 1), WALL, 0);
        CHECK(dgx_ge_rooms_draw(&rooms, scene, 0) && scene->set_count == without + 1 && as_shown_anew(scene, whole));
        dgx_ge_scene_reset(scene, 0);
        CHECK(dgx_ge_rooms_show(&rooms, scene_of[3], scene));
    }
    {
        /* what goes round by the time, in the room and in its strip, each in its place */
        dgx_ge_rooms_put(&rooms, CELL(3, 1, 1), WATER, 0), dgx_ge_rooms_put(&rooms, CELL(1, 1, 2), WATER, 0);
        CHECK(dgx_ge_rooms_draw(&rooms, scene, 0));
        dgx_ge_scene_render(scene);
        CHECK(dgx_ge_rooms_draw(&rooms, scene, 50) && frame->dirty_count == 0);
        CHECK(dgx_ge_rooms_draw(&rooms, scene, 150) && frame->dirty_count == 2 && as_shown_anew(scene, whole));
        dgx_ge_scene_render(scene);
        CHECK(dgx_ge_rooms_draw(&rooms, scene, 0));
        dgx_ge_scene_render(scene);
        CHECK(dgx_ge_rooms_map(&rooms, 0, house, house_mods));
    }
    {
        /* any change of any cell, in any room, seen from any room: as laid anew, and what is not seen draws nothing */
        uint32_t dice = 1;
        int      quiet = 0, loud = 0;
        for (int room = 1; room <= 5; ++room) {
            dgx_ge_scene_reset(scene, 0);
            CHECK(dgx_ge_rooms_show(&rooms, scene_of[room], scene));
            dgx_ge_scene_render(scene);
            for (int n = 0; n < 400; ++n) {
                dice = dice * 214013u + 2531011u;
                const int cell = (int)(dice >> 16) % (5 * ROOM), at = cell / ROOM + 1;
                dice = dice * 214013u + 2531011u;
                const int tile = (int)(dice >> 16) % 10, mod = (int)(dice >> 20) % 6;
                dgx_ge_rooms_put(&rooms, cell, tile, mod);
                CHECK(frame->dirty_count == 0);
                CHECK(dgx_ge_rooms_draw(&rooms, scene, 0));
                if (frame->dirty_count) ++loud;
                else ++quiet;
                /* the room under the one shown does not reach up into it, nor one two rooms away */
                if (room == 4 && at == 3) CHECK(frame->dirty_count == 0);
                const bool good = as_shown_anew(scene, whole);
                CHECK(good);
                if (!good) {
                    fprintf(stderr, "room %d, change %d: cell %d, tile %d, mod %d\n", room, n, cell, tile, mod);
                    break;
                }
                dgx_ge_scene_render(scene);
            }
        }
        CHECK(loud > 200 && quiet > 200);
        CHECK(dgx_ge_rooms_map(&rooms, 0, house, house_mods));
    }
    {
        /* only what looks otherwise is drawn: the gate at 5 looks as at 4; at 3 only its bars, where they were and are */
        dgx_ge_scene_reset(scene, 0);
        CHECK(dgx_ge_rooms_show(&rooms, scene_of[1], scene));
        dgx_ge_rooms_put(&rooms, CELL(1, 1, 1), GATE, 4);
        CHECK(dgx_ge_rooms_draw(&rooms, scene, 0));
        dgx_ge_scene_render(scene);
        dgx_ge_rooms_put(&rooms, CELL(1, 1, 1), GATE, 5);
        CHECK(!rooms.changed && dgx_ge_rooms_draw(&rooms, scene, 0) && frame->dirty_count == 0);
        dgx_ge_rooms_put(&rooms, CELL(1, 1, 1), GATE, 3);
        CHECK(dgx_ge_rooms_draw(&rooms, scene, 0) && frame->dirty_count == 1 && frame->dirty[0].w == 2 && frame->dirty[0].h == 9);
        dgx_ge_scene_render(scene);
        /* the gate of 2 at the far side is not seen; the game's word of what is drawn on the left */
        dgx_ge_rooms_put(&rooms, CELL(2, 3, 1), GATE, 3);
        CHECK(!rooms.changed);
        walls_left = true;
        dgx_ge_scene_reset(scene, 0);
        CHECK(dgx_ge_rooms_show(&rooms, scene_of[2], scene) && as_shown_anew(scene, whole));
        walls_left = false;
        /* a set with no room for it all: told, and again when there is */
        dgx_ge_scene_t *tight = dgx_ge_scene_create(frame, 2, 3, 2);
        CHECK(!dgx_ge_rooms_show(&rooms, scene_of[1], tight));
        dgx_ge_scene_destroy(&tight);
        CHECK(dgx_ge_rooms_map(&rooms, 0, house, house_mods));
    }

    /* ---- lives ---- */
    CHECK(!dgx_ge_rooms_tell(&rooms, CELL(1, 1, 1), RM_EVENT_OPEN, 0, 0)); /* the game has no lives yet */
    CHECK(dgx_ge_rooms_lives(&rooms, &kinds, 6));
    CHECK(dgx_ge_rooms_life_of(CELL(1, 1, 1), &rooms) == RM_BLOB_GATE && dgx_ge_rooms_life_of(CELL(1, 0, 0), &rooms) == 0xFFFF && dgx_ge_rooms_life_of(200, &rooms) == 0xFFFF);
    dgx_ge_scene_reset(scene, 0);
    CHECK(dgx_ge_rooms_show(&rooms, scene_of[1], scene));
    dgx_ge_scene_render(scene);
    CHECK(!dgx_ge_rooms_tell(&rooms, CELL(1, 0, 0), RM_EVENT_OPEN, 0, 0) && !dgx_ge_rooms_tell(&rooms, -1, RM_EVENT_OPEN, 0, 0));
    CHECK(dgx_ge_rooms_tell(&rooms, CELL(1, 1, 1), RM_EVENT_OPEN, 1, 0) && dgx_ge_rooms_tell(&rooms, CELL(2, 3, 1), RM_EVENT_OPEN, 2, 0));
    dgx_ge_rooms_play(&rooms, 100);
    CHECK(dgx_ge_rooms_mod(&rooms, CELL(1, 1, 1)) == 1 && dgx_ge_rooms_mod(&rooms, CELL(2, 3, 1)) == 2); /* the value into its own param */
    CHECK(dgx_ge_rooms_draw(&rooms, scene, 0) && frame->dirty_count == 1 && as_shown_anew(scene, whole));
    dgx_ge_scene_render(scene);
    dgx_ge_rooms_play(&rooms, 200);
    CHECK(signalled == CELL(2, 3, 1) && signalled_at == 200);
    /* its tile taken away by the game: that life is over; the same tile given again is no other */
    dgx_ge_rooms_put(&rooms, CELL(1, 1, 1), GATE, 0);
    CHECK(dgx_ge_cells_living(&rooms.lives, CELL(1, 1, 1)));
    dgx_ge_rooms_put(&rooms, CELL(1, 1, 1), FLOOR, 0);
    CHECK(!dgx_ge_cells_living(&rooms.lives, CELL(1, 1, 1)));
    dgx_ge_rooms_play(&rooms, 300);
    CHECK(dgx_ge_rooms_tile(&rooms, CELL(1, 1, 1)) == FLOOR);
    CHECK(dgx_ge_rooms_map(&rooms, 0, house, house_mods) && rooms.lives.count == 0);

    /* ---- the things: a floor gone from under them ---- */
    dgx_ge_world_t *w = dgx_ge_world_create(16);
    CHECK(w && dgx_ge_things_create(&things, w, &kinds, 4));
    things.ctx = &rooms, things.terrain = dgx_ge_rooms_terrain, things.leaves = dgx_ge_rooms_leaves;
    /* on the loose floor of 1, beside it, on that of 2 in a room nobody looks at, shards there, one that flies there by itself */
    const int     on = TOP + 16;
    const int32_t pot = lay(w, 1, RM_BLOB_POT, RM_POT_SCRIPT_LYING, 20, on), beside = lay(w, 1, RM_BLOB_POT, RM_POT_SCRIPT_LYING, 4, on),
                  far = lay(w, 2, RM_BLOB_POT, RM_POT_SCRIPT_LYING, 12, on), shard = lay(w, 2, RM_BLOB_SHARD, 0, 10, on),
                  edge = lay(w, 5, RM_BLOB_POT, RM_POT_SCRIPT_LYING, 9, on);
    dgx_ge_scene_reset(scene, 0);
    CHECK(dgx_ge_rooms_show(&rooms, scene_of[1], scene));
    dgx_ge_things_show(&things, scene_of[1], 0);
#define PLAY(ms) (dgx_ge_rooms_play(&rooms, ms), dgx_ge_rooms_fall(&rooms, &things, RM_EVENT_UNFLOORED, ms, nothing_said, NULL), dgx_ge_things_play(&things, ms, nothing_said, NULL))
    PLAY(10);
    CHECK(lies(w, pot, 1, 20, on) && lies(w, far, 2, 12, on));
    CHECK(dgx_ge_rooms_tell(&rooms, CELL(1, 2, 2), RM_EVENT_CRUMBLE, 0, 10) && dgx_ge_rooms_tell(&rooms, CELL(2, 1, 2), RM_EVENT_CRUMBLE, 0, 10));
    PLAY(100);
    CHECK(lies(w, pot, 1, 20, on));
    PLAY(220);
    CHECK(sounded == CELL(2, 1, 2) && dgx_ge_rooms_tile(&rooms, CELL(1, 2, 2)) == AIR && dgx_ge_rooms_mod(&rooms, CELL(1, 2, 2)) == 7);
    dgx_ge_object_t o;
    CHECK(dgx_ge_world_get(w, pot, &o) && o.script == RM_POT_SCRIPT_FALLING); /* before the eyes: it falls, and is not yet down */
    CHECK(!dgx_ge_world_get(w, shard, &o));
    for (uint32_t ms = 240; ms <= 1200; ms += 20) PLAY(ms);
    CHECK(lies(w, pot, 3, 20, on) && lies(w, far, 4, 12, on) && lies(w, beside, 1, 4, on)); /* a floor below, each in its room */
    CHECK(dgx_ge_world_get(w, far, &o) && o.script == RM_POT_SCRIPT_LYING);
    /* a floor that reaches into the next cell; the room under it is none: lost */
    dgx_ge_rooms_put(&rooms, CELL(5, 0, 2), AIR, 0);
    for (uint32_t ms = 1220; ms <= 2200; ms += 20) PLAY(ms);
    CHECK(!dgx_ge_world_get(w, edge, &o));
    /* another room shown while it falls: it goes on falling, and lies where it would */
    const int32_t late = lay(w, 1, RM_BLOB_POT, RM_POT_SCRIPT_LYING, 12, on);
    PLAY(2210);
    dgx_ge_rooms_put(&rooms, CELL(1, 1, 2), AIR, 0);
    PLAY(2220);
    dgx_ge_things_show(&things, scene_of[5], 2230);
    for (uint32_t ms = 2240; ms <= 3300; ms += 20) PLAY(ms);
    CHECK(lies(w, late, 3, 12, on));
    /* no place for it among the things: it is a record that falls, down once its room is shown */
    for (int i = 0; i < 4; ++i) lay(w, 5, RM_BLOB_POT, RM_POT_SCRIPT_LYING, 18 + i, on);
    const int32_t many = lay(w, 2, RM_BLOB_POT, RM_POT_SCRIPT_LYING, 1, on);
    PLAY(3310);
    dgx_ge_rooms_put(&rooms, CELL(2, 0, 2), AIR, 0);
    PLAY(3320);
    CHECK(dgx_ge_world_get(w, many, &o) && o.script == RM_POT_SCRIPT_FALLING && o.scene == scene_of[2]);
    dgx_ge_things_show(&things, scene_of[2], 4400);
    PLAY(4420);
    CHECK(lies(w, many, 4, 1, on));
    /* rolled over the edge: in the room beside */
    dgx_ge_things_show(&things, scene_of[1], 4430);
    const int32_t rolled = lay(w, 1, RM_BLOB_POT, RM_POT_SCRIPT_LYING, 28, on);
    PLAY(4440);
    for (int i = 0; i < things.capacity; ++i)
        if (things.places[i].used && things.places[i].handle == rolled) dgx_ge_actor_event(&things.places[i].actor, RM_EVENT_PUSHED, 4440, NULL, NULL);
    for (uint32_t ms = 4460; ms <= 4800; ms += 20) PLAY(ms);
    CHECK(dgx_ge_world_get(w, rolled, &o) && o.scene == scene_of[2]);
    /* recorded over the edge of its scene: on the floor of the room beside, on that of the one above, over the corner */
    dgx_ge_things_destroy(&things);
    dgx_ge_world_destroy(&w);
    w = dgx_ge_world_create(16);
    CHECK(w && dgx_ge_things_create(&things, w, &kinds, 4) && dgx_ge_rooms_map(&rooms, 0, house, house_mods));
    things.ctx = &rooms, things.terrain = dgx_ge_rooms_terrain, things.leaves = dgx_ge_rooms_leaves;
    dgx_ge_things_show(&things, scene_of[5], 4900);
    const int32_t past = lay(w, 1, RM_BLOB_POT, RM_POT_SCRIPT_LYING, 33, on), over = lay(w, 3, RM_BLOB_POT, RM_POT_SCRIPT_LYING, 12, TOP - 8),
                  corner = lay(w, 4, RM_BLOB_POT, RM_POT_SCRIPT_LYING, -6, on), firm = lay(w, 1, RM_BLOB_POT, RM_POT_SCRIPT_LYING, 49, on);
    PLAY(4910);
    dgx_ge_rooms_put(&rooms, CELL(2, 0, 2), AIR, 0), dgx_ge_rooms_put(&rooms, CELL(1, 1, 2), AIR, 0);
    for (uint32_t ms = 4920; ms <= 5900; ms += 20) PLAY(ms);
    CHECK(lies(w, past, 4, 1, on) && lies(w, over, 3, 12, on));
    CHECK(dgx_ge_world_get(w, corner, &o) && o.script == RM_POT_SCRIPT_LYING && dgx_ge_world_get(w, firm, &o) && o.scene == scene_of[1]);
    /* a floor that opens by its modifier, the tile the same; one whose modifier is its look alone is firm */
    dgx_ge_rooms_put(&rooms, CELL(1, 1, 2), HATCH, 0);
    const int32_t onto = lay(w, 1, RM_BLOB_POT, RM_POT_SCRIPT_LYING, 12, on);
    dgx_ge_rooms_put(&rooms, CELL(1, 1, 2), HATCH, 1);
    for (uint32_t ms = 5920; ms <= 6000; ms += 20) PLAY(ms);
    CHECK(lies(w, onto, 1, 12, on));
    dgx_ge_rooms_put(&rooms, CELL(1, 1, 2), HATCH, 2);
    for (uint32_t ms = 6020; ms <= 7000; ms += 20) PLAY(ms);
    CHECK(lies(w, onto, 3, 12, on));
    CHECK(dgx_ge_tile_bodies_change(&tiles, HATCH) && dgx_ge_tile_bodies_change(&tiles, GATE) && !dgx_ge_tile_bodies_change(&tiles, FLOOR));
    CHECK(!dgx_ge_tile_bodies_change(&tiles, AIR) && !dgx_ge_tile_bodies_change(&tiles, WALL) && !dgx_ge_tile_bodies_change(&tiles, 99));
    dgx_ge_things_destroy(&things);
    dgx_ge_world_destroy(&w);

    /* the empty tile of a set that has one of its own */
    rooms.empty_tile = MOSS;
    dgx_ge_rooms_put(&rooms, CELL(1, 0, 0), MOSS, 3);
    dgx_ge_rooms_put(&rooms, CELL(1, 1, 0), AIR, 3);
    CHECK(dgx_ge_rooms_mod(&rooms, CELL(1, 0, 0)) == 7 && dgx_ge_rooms_mod(&rooms, CELL(1, 1, 0)) == 3);
    rooms.empty_tile = AIR;

    /* ---- the questions of scripts ---- */
    CHECK(dgx_ge_rooms_map(&rooms, 0, house, house_mods));
    dgx_ge_scene_reset(scene, 0);
    CHECK(dgx_ge_rooms_show(&rooms, scene_of[1], scene));
    dgx_ge_actor_t asker;
    const int32_t *p = ask(&kinds, &asker, RM_EVENT_CELLS, 0); /* no rooms given: an error of the script, which holds */
    CHECK(asker.holding && !p[0]);
    dgx_ge_rooms_use(&rooms);
    dgx_ge_rooms_put(&rooms, CELL(2, 0, 1), GATE, 3);
    p = ask(&kinds, &asker, RM_EVENT_CELLS, 0);
    CHECK(p[0] == CELL(2, 0, 1) && p[1] == GATE && p[2] == 3 && p[3] == 2 && p[4] == 1);
    p = ask(&kinds, &asker, RM_EVENT_BEYOND, 0);
    CHECK(p[0] == -1 && p[1] == 0 && p[2] == 0 && p[3] == -1 && p[4] == 0);
    p = ask(&kinds, &asker, RM_EVENT_PUTS, 0);
    CHECK(p[0] == GATE && p[1] == 2 && dgx_ge_rooms_tile(&rooms, CELL(2, 1, 1)) == GATE);
    /* in the rules of keys too */
    {
        dgx_ge_input_t in = {0};
        dgx_ge_rooms_put(&rooms, CELL(2, 1, 1), MOSS, 0);
        ask(&kinds, &asker, RM_EVENT_KEYS, 0);
        dgx_ge_input_update(&in, DGX_GE_KEY_A);
        dgx_ge_actor_control(&asker, &in, 0, nothing_said, NULL);
        CHECK(dgx_ge_rooms_tile(&rooms, CELL(2, 1, 1)) == GATE && dgx_ge_rooms_mod(&rooms, CELL(2, 1, 1)) == 1);
        dgx_ge_rooms_put(&rooms, CELL(2, 1, 1), GATE, 2);
    }
    p = ask(&kinds, &asker, RM_EVENT_WRONG, 0);
    CHECK(p[0] == -1 && p[1] == -1);

    /* ---- saved ---- */
    {
        static uint8_t buffer[512];
        dgx_ge_save_t  s;
        dgx_ge_load_t  l;
        uint32_t       saved;
        dgx_ge_save_begin(&s, buffer, sizeof buffer, 1, 0);
        dgx_ge_rooms_save(&rooms, &s);
        const size_t n = dgx_ge_save_end(&s);
        CHECK(n && dgx_ge_load_open(&l, buffer, n, 1, &saved));
        CHECK(dgx_ge_rooms_map(&rooms, 0, house, house_mods) && dgx_ge_rooms_tile(&rooms, CELL(2, 1, 1)) == MOSS);
        CHECK(dgx_ge_rooms_load_check(&rooms, &l) && dgx_ge_rooms_tile(&rooms, CELL(2, 1, 1)) == MOSS);
        CHECK(dgx_ge_rooms_load(&rooms, &l) && dgx_ge_rooms_tile(&rooms, CELL(2, 1, 1)) == GATE && dgx_ge_rooms_mod(&rooms, CELL(2, 1, 1)) == 2 && rooms.scene == -1);
        CHECK(dgx_ge_load_open(&l, buffer, n, 1, &saved) && dgx_ge_rooms_map(&rooms, 0, house, house_mods));
        dgx_ge_tileset_t few = tiles;
        few.tiles            = 2;
        rooms.grid.tileset   = &few; /* of another set: a tile it has not */
        CHECK(!dgx_ge_rooms_load(&rooms, &l) && dgx_ge_rooms_tile(&rooms, CELL(2, 1, 1)) == MOSS);
        rooms.grid.tileset = &tiles;
        rooms.first        = 0;
        CHECK(dgx_ge_rooms_map(&rooms, 1, house, NULL) && !dgx_ge_rooms_load(&rooms, &l)); /* another map */
    }

    dgx_ge_rooms_destroy(&rooms); /* the scripts ask of it no more */
    p = ask(&kinds, &asker, RM_EVENT_CELLS, 0);
    CHECK(asker.holding && !p[0]);
    dgx_ge_scene_destroy(&scene);
    dgx_ge_scene_destroy(&whole);
    dgx_ge_frame_destroy(&frame);
    dgx_screen_destroy(&display);
    dgx_ge_tileset_close(&tiles);
    dgx_ge_kinds_free(&kinds);
    close_pack_scripts();
    free(data);
    CHECK_DONE();
}
