#include <stdlib.h>
#include <string.h>

#include "dgx_ge_ask.h"
#include "dgx_ge_rooms.h"
#include "dgx_ge_save.h"
#include "dgx_ge_timers.h"

#define EVERY_MASK 0xFFFFu
#define MARGIN     2 /* so many cells beyond the room shown a change is looked at: a piece laid with the next cell, by a rule of the one after */

enum { MARK_NONE, MARK_MOD, MARK_TILE };

static int room_cells(const dgx_ge_rooms_t *r)
{
    return r->cols * r->rows;
}

/* The room of a scene, from 0; -1: it is not of this map. */
static int room_of(const dgx_ge_rooms_t *r, int scene)
{
    int map, index;
    if (scene >= 0 && scene == r->scene) return r->around[1][1]; /* the one shown is asked of most */
    if (!r->count || !dgx_ge_graph_scene(r->graph, scene, &map, &index, NULL) || map != r->map) return -1;
    index -= r->first;
    return index >= 0 && index < r->count ? index : -1;
}

static int beside(const dgx_ge_rooms_t *r, int room, int side)
{
    return room < 0 ? -1 : room_of(r, dgx_ge_graph_side(r->graph, r->scenes[room], side));
}

/* ---- the memory ---- */

static int marks_cols(const dgx_ge_rooms_t *r)
{
    return r->cols + 2 * MARGIN;
}

/* the strip is a row more, and sees as far up from there */
static int marks_rows(const dgx_ge_rooms_t *r)
{
    return r->rows + 2 * MARGIN + 1;
}

bool dgx_ge_rooms_create(dgx_ge_rooms_t *r, const dgx_ge_graph_t *graph, int capacity, int cols, int rows, bool strip)
{
    memset(r, 0, sizeof(*r));
    r->map = r->scene = -1;
    if (!graph || capacity < 1 || capacity > 256 || cols < 1 || rows < 1 || (long)capacity * cols * rows > 0xFFFF) return false;
    r->graph     = graph;
    r->capacity  = (uint16_t)capacity;
    r->cols      = (uint16_t)cols;
    r->rows      = (uint16_t)rows;
    r->has_strip = strip;
    /* one piece: the words first, then the bytes */
    const size_t n = (size_t)cols * (size_t)rows, all = n * (size_t)capacity;
    const size_t shown = n + (n + 1) + (strip ? (size_t)cols + (size_t)cols + 1 : 0), words = shown + (size_t)capacity;
    uint16_t    *w = calloc(1, words * 2 + all * 2 + (all + 7) / 8 + (size_t)marks_cols(r) * (size_t)marks_rows(r));
    if (!w) return false;
    r->shown  = w;
    r->scenes = (int16_t *)w + shown;
    r->tiles  = (uint8_t *)(w + words);
    r->mods   = r->tiles + all;
    r->gone   = r->mods + all;
    r->marks  = r->gone + (all + 7) / 8;
    r->floor_x = r->floor_y = -1; /* until the game says: the middle of the top */
    return true;
}

void dgx_ge_rooms_destroy(dgx_ge_rooms_t *r)
{
    if (dgx_ge_ask_rooms.ctx == r) dgx_ge_rooms_use(NULL);
    dgx_ge_cells_free(&r->lives);
    free(r->shown);
    memset(r, 0, sizeof(*r));
    r->map = r->scene = -1;
}

static void nothing_shown(dgx_ge_rooms_t *r)
{
    r->scene   = -1;
    r->changed = r->anew = false;
    memset(r->marks, 0, (size_t)marks_cols(r) * (size_t)marks_rows(r));
}

bool dgx_ge_rooms_map(dgx_ge_rooms_t *r, int map, const uint8_t *tiles, const uint8_t *mods)
{
    int count = 0;
    for (int pass = 0; pass < 2; ++pass) {
        int m, index;
        for (int s = 0; dgx_ge_graph_scene(r->graph, s, &m, &index, NULL); ++s) {
            if (m != map || (index -= r->first) < 0) continue;
            if (!pass) count = index + 1 > count ? index + 1 : count;
            else r->scenes[index] = (int16_t)s;
        }
        if (pass) break;
        if (!count || count > r->capacity) return false;
        for (int i = 0; i < r->capacity; ++i) r->scenes[i] = -1;
    }
    const size_t all = (size_t)count * (size_t)room_cells(r);
    r->map   = map;
    r->count = (uint16_t)count;
    /* they may be those of these rooms, given back */
    memmove(r->tiles, tiles, all);
    if (mods) memmove(r->mods, mods, all);
    else memset(r->mods, 0, all);
    memset(r->gone, 0, (all + 7) / 8);
    r->lost = false;
    dgx_ge_cells_clear(&r->lives);
    r->lives.io.cells = (uint16_t)all;
    r->lives.map      = (uint8_t)map;
    nothing_shown(r);
    return true;
}

/* ---- the cells ---- */

/* The room a column and a row of another lie in, brought into it: across first, or up and down first; -1 none. */
static int locate(const dgx_ge_rooms_t *r, int room, int *col, int *row, bool across)
{
    for (int way = 0; way < 2; ++way, across = !across) {
        if (across) {
            while (room >= 0 && *col < 0) room = beside(r, room, DGX_GE_SIDE_LEFT), *col += r->cols;
            while (room >= 0 && *col >= r->cols) room = beside(r, room, DGX_GE_SIDE_RIGHT), *col -= r->cols;
        } else {
            while (room >= 0 && *row < 0) room = beside(r, room, DGX_GE_SIDE_UP), *row += r->rows;
            while (room >= 0 && *row >= r->rows) room = beside(r, room, DGX_GE_SIDE_DOWN), *row -= r->rows;
        }
    }
    return room;
}

static int cell_at(const dgx_ge_rooms_t *r, int room, int col, int row, bool across)
{
    if (col < 0 || col >= r->cols || row < 0 || row >= r->rows) room = locate(r, room, &col, &row, across); /* most are of the room itself */
    return room < 0 ? -1 : room * room_cells(r) + row * r->cols + col;
}

/* What stands beyond the map at a column and a row of a room. */
static uint8_t beyond(const dgx_ge_rooms_t *r, const dgx_ge_beyond_t tiles, int col, int row)
{
    return tiles[row < 0 ? 0 : row >= r->rows ? 2 : 1][col < 0 ? 0 : col >= r->cols ? 2 : 1];
}

int dgx_ge_rooms_at(const dgx_ge_rooms_t *r, int scene, int col, int row)
{
    return cell_at(r, room_of(r, scene), col, row, true);
}

int dgx_ge_rooms_scene(const dgx_ge_rooms_t *r, int cell, int *col, int *row)
{
    if (!dgx_ge_rooms_has(r, cell)) return -1;
    const int place = cell % room_cells(r);
    if (col) *col = place % r->cols;
    if (row) *row = place / r->cols;
    return r->scenes[cell / room_cells(r)];
}

/* ---- what is solid ---- */

static uint16_t ground_cell(const dgx_ge_grid_t *grid, int col, int row, uint8_t *mod, uint32_t *variant, void *ctx)
{
    const dgx_ge_ground_t *g    = ctx;
    const dgx_ge_rooms_t  *r    = g->rooms;
    const int              cell = cell_at(r, g->map == r->map ? g->room : room_of(r, g->scene), col, row, true);
    (void)grid;
    *variant = 0;
    *mod     = cell < 0 ? 0 : r->mods[cell];
    return cell < 0 ? beyond(r, r->solid, col, row) : r->tiles[cell];
}

static bool ground_touches(const dgx_ge_actor_t *actor, int32_t x, int32_t y, dgx_ge_contact_t *contact, void *ctx)
{
    const dgx_ge_ground_t *g = ctx;
    return dgx_ge_grid_solid_for(&g->grid, x >> 8, y >> 8, g->asking ? g->asking : actor && actor->masks ? actor->masks : EVERY_MASK, contact);
}

static int ground_number(int col, int row, void *ctx)
{
    const dgx_ge_ground_t *g = ctx;
    return dgx_ge_rooms_at(g->rooms, g->scene, col, row);
}

static int ground_row(const dgx_ge_actor_t *actor, int32_t x, int32_t y, void *ctx)
{
    const dgx_ge_rooms_t *r = ((const dgx_ge_ground_t *)ctx)->rooms;
    return r->row_of(actor, x, y, r->body_ctx);
}

static bool ground_standing(const dgx_ge_actor_t *actor, int32_t x, int32_t y, int mask, dgx_ge_standing_t *out, void *ctx)
{
    const dgx_ge_ground_t *g = ctx;
    const dgx_ge_rooms_t  *r = g->rooms;
    out->grid = &g->grid, out->cell = ground_number, out->row = r->row_of ? ground_row : NULL;
    return r->body_of ? r->body_of(actor, x, y, mask, &out->body, r->body_ctx) : dgx_ge_actor_body(actor, r->grid.tileset->pack, x, y, &out->body);
}

void dgx_ge_rooms_touch(dgx_ge_rooms_t *r, dgx_ge_body_fn body_of, void *ctx)
{
    r->body_of = body_of, r->body_ctx = ctx;
    r->standing = ground_standing;
    dgx_ge_touch_use();
}

void dgx_ge_rooms_ground(const dgx_ge_rooms_t *r, dgx_ge_ground_t *g, int scene, unsigned asking)
{
    memset(g, 0, sizeof(*g));
    g->rooms  = r;
    g->scene  = scene;
    g->asking = asking;
    g->map    = r->map;
    g->room   = room_of(r, scene);
    /* a window of no cells: every one is asked for */
    g->grid    = (dgx_ge_grid_t){.tileset = r->grid.tileset, .x = r->grid.x, .y = r->grid.y, .edge = r->grid.edge, .outside = ground_cell, .ctx = g};
    g->terrain = (dgx_ge_terrain_t){.touches = ground_touches, .standing = r->standing, .ctx = g};
}

const dgx_ge_terrain_t *dgx_ge_rooms_terrain(int scene, void *rooms)
{
    dgx_ge_rooms_t *r = rooms;
    dgx_ge_rooms_ground(r, &r->ground, scene, r->things_asking);
    return &r->ground.terrain;
}

static int floor_div(int a, int b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

bool dgx_ge_rooms_leaves(int *scene, int x, int y, int *dx, int *dy, void *rooms)
{
    const dgx_ge_rooms_t *r = rooms;
    *dx = *dy = 0;
    if (!r->grid.tileset) return true;
    const int w = r->grid.tileset->cell_w, h = r->grid.tileset->cell_h;
    const int col = floor_div(x - r->grid.x, w), row = floor_div(y - r->grid.y, h);
    int       c = col, l = row;
    const int room = locate(r, room_of(r, *scene), &c, &l, true);
    if (room < 0) return false;
    *scene = r->scenes[room];
    *dx = (c - col) * w, *dy = (l - row) * h;
    return true;
}

bool dgx_ge_rooms_floor(const dgx_ge_rooms_t *r, int cell)
{
    int       col, row;
    const int scene = dgx_ge_rooms_scene(r, cell, &col, &row);
    if (scene < 0 || !r->grid.tileset || !r->tiles[cell]) return false;
    const int        w = r->grid.tileset->cell_w, h = r->grid.tileset->cell_h;
    const int        x = r->grid.x + col * w + (r->floor_x < 0 ? w / 2 : r->floor_x), y = r->grid.y + row * h + (r->floor_y < 0 ? 0 : r->floor_y);
    dgx_ge_ground_t  g;
    dgx_ge_contact_t c;
    dgx_ge_rooms_ground(r, &g, scene, 0);
    return dgx_ge_grid_solid_for(&g.grid, x, y, r->floor_asking ? r->floor_asking : EVERY_MASK, &c) && c.ny < 0;
}

/* ---- the room shown ---- */

/* A cell round the room shown as it is drawn: the game's word first, then the map by either way to it, then what stands beyond. */
static uint16_t drawn_cell(const dgx_ge_rooms_t *r, bool strip, int col, int row, uint8_t *mod, uint32_t *variant)
{
    dgx_ge_room_cell_t c = {0};
    if (r->seen && r->seen(r, strip, col, row, &c, r->ctx)) {
        *mod = c.mod, *variant = c.variant;
        return c.tile;
    }
    const int room = room_of(r, r->scene);
    int       cell = cell_at(r, room, col, row, true);
    if (cell < 0) cell = cell_at(r, room, col, row, false);
    *mod = cell < 0 ? 0 : r->mods[cell], *variant = 0;
    return cell < 0 ? beyond(r, r->drawn, col, row) : r->tiles[cell];
}

static uint16_t round_room(const dgx_ge_grid_t *g, int col, int row, uint8_t *mod, uint32_t *variant, void *ctx)
{
    (void)g;
    return drawn_cell(ctx, false, col, row, mod, variant);
}

/* the strip is the row over the first of the room */
static uint16_t round_strip(const dgx_ge_grid_t *g, int col, int row, uint8_t *mod, uint32_t *variant, void *ctx)
{
    (void)g;
    return drawn_cell(ctx, true, col, row - 1, mod, variant);
}

/* The cells of the room shown and of its strip into their grids. */
static void grids(dgx_ge_rooms_t *r)
{
    const int n = room_cells(r), room = room_of(r, r->scene), index = room + r->first;
    r->grid.cells = r->shown, r->grid.laid = r->shown + n;
    for (int i = 0; i < n; ++i) r->grid.cells[i] = r->tiles[room * n + i];
    r->grid.cols = r->cols, r->grid.rows = r->rows;
    r->grid.mods     = r->mods + room * n;
    r->grid.variants = r->variants ? r->variants(index, false, r->ctx) : NULL;
    r->grid.outside  = round_room;
    r->grid.ctx      = r;
    if (!r->has_strip) return;
    uint16_t *cells = r->shown + 2 * n + 1;
    const int up = r->around[0][1], last = up * n + n - r->cols;
    r->strip       = r->grid;
    r->strip.cells = cells, r->strip.laid = cells + r->cols;
    for (int i = 0; i < r->cols; ++i) cells[i] = up < 0 ? r->strip_tile : r->tiles[last + i];
    r->strip.rows     = 1;
    r->strip.y        = (int16_t)(r->grid.y - (r->grid.tileset ? r->grid.tileset->cell_h : 0));
    r->strip.skip     = r->strip_skip;
    r->strip.mods     = up < 0 ? NULL : r->mods + last;
    r->strip.variants = r->variants ? r->variants(index, true, r->ctx) : NULL;
    r->strip.outside  = round_strip;
}

static bool lay(dgx_ge_rooms_t *r, dgx_ge_scene_t *into)
{
    const bool room = dgx_ge_grid_add(&r->grid, into);
    return (!r->has_strip || dgx_ge_grid_add(&r->strip, into)) && room;
}

bool dgx_ge_rooms_show(dgx_ge_rooms_t *r, int scene, dgx_ge_scene_t *into)
{
    const int room = room_of(r, scene);
    nothing_shown(r);
    if (room < 0) return false;
    r->around[1][1] = (int16_t)room; /* before the scene: room_of takes it from here */
    r->scene        = scene;
    /* the rooms round it, by the ways a cell is drawn */
    for (int dr = -1; dr <= 1; ++dr)
        for (int dc = -1; dc <= 1; ++dc) {
            int c = dc * r->cols, l = dr * r->rows, at = locate(r, room, &c, &l, true);
            if (at < 0) c = dc * r->cols, l = dr * r->rows, at = locate(r, room, &c, &l, false);
            r->around[dr + 1][dc + 1] = (int16_t)at;
        }
    grids(r);
    return lay(r, into);
}

/*
 * A cell is another now: noted at every place it is seen at from the room shown, itself or as a neighbour of what is. Of the
 * same tile only if it looks otherwise there.
 */
static void mark(dgx_ge_rooms_t *r, int cell, int tile_was, int mod_was)
{
    if (r->scene < 0) return;
    const int  n = room_cells(r), room = cell / n, col = cell % n % r->cols, row = cell % n / r->cols, tile = r->tiles[cell], mod = r->mods[cell];
    const int  top = -MARGIN - r->has_strip;
    for (int dr = -1; dr <= 1; ++dr)
        for (int dc = -1; dc <= 1; ++dc) {
            if (r->around[dr + 1][dc + 1] != room) continue;
            const int c = dc * r->cols + col, l = dr * r->rows + row;
            if (!dr && !dc) r->grid.cells[cell % n] = (uint16_t)tile;
            if (r->has_strip && dr < 0 && !dc && l == -1) r->strip.cells[col] = (uint16_t)tile;
            if (c < -MARGIN || c >= r->cols + MARGIN || l < top || l >= r->rows + MARGIN) continue;
            uint8_t *m = &r->marks[(l + MARGIN + 1) * marks_cols(r) + c + MARGIN];
            if (*m == MARK_TILE || (tile == tile_was && dgx_ge_grid_same_look(&r->grid, c, l, tile_was, (uint8_t)mod_was, tile, (uint8_t)mod))) continue;
            *m         = tile == tile_was ? MARK_MOD : MARK_TILE;
            r->changed = true;
        }
}

bool dgx_ge_rooms_draw(dgx_ge_rooms_t *r, dgx_ge_scene_t *into, uint32_t now_ms)
{
    if (r->scene < 0) return true;
    bool same = dgx_ge_grid_play(&r->grid, into, now_ms) && !r->anew;
    if (r->has_strip) same &= dgx_ge_grid_play(&r->strip, into, now_ms);
    r->anew = false;
    if (r->changed) {
        uint8_t *m = r->marks;
        for (int row = -MARGIN - 1; row < r->rows + MARGIN; ++row)
            for (int col = -MARGIN; col < r->cols + MARGIN; ++col, ++m) {
                if (*m == MARK_NONE) continue;
                same &= dgx_ge_grid_relay(&r->grid, into, col, row, *m == MARK_TILE);
                if (r->has_strip) same &= dgx_ge_grid_relay(&r->strip, into, col, row + 1, *m == MARK_TILE);
                *m = MARK_NONE;
            }
        r->changed = false;
    }
    if (same) return true;
    /* the places are marked already: the set given anew marks nothing */
    dgx_ge_scene_set_begin(into);
    const bool room = lay(r, into);
    dgx_ge_scene_set_end(into);
    return room;
}

/* ---- a cell changes ---- */

static void write_cell(dgx_ge_rooms_t *r, int cell, int tile, int mod)
{
    const int  tile_was = r->tiles[cell], mod_was = r->mods[cell];
    if (tile == r->empty_tile) mod = r->empty_mod;
    if (tile == tile_was && (uint8_t)mod == mod_was) return;
    /* a torch burns by its modifier many times a second: a floor is asked for only where there may be another one */
    const bool floor = (tile != tile_was || dgx_ge_tile_bodies_change(r->grid.tileset, tile)) && dgx_ge_rooms_floor(r, cell);
    r->tiles[cell]   = (uint8_t)tile;
    r->mods[cell]    = (uint8_t)mod;
    if (floor && !dgx_ge_rooms_floor(r, cell)) r->gone[cell / 8] |= (uint8_t)(1u << cell % 8), r->lost = true;
    mark(r, cell, tile_was, mod_was);
}

void dgx_ge_rooms_put(dgx_ge_rooms_t *r, int cell, int tile, int mod)
{
    if (!dgx_ge_rooms_has(r, cell)) return;
    const uint16_t life = dgx_ge_rooms_life_of((uint16_t)cell, r);
    write_cell(r, cell, tile, mod);
    if (dgx_ge_rooms_life_of((uint16_t)cell, r) != life) dgx_ge_cells_stop(&r->lives, (uint16_t)cell);
}

/*
 * A cell of a room has lost its floor: the things over it. Those recorded in another room, a little past its edge (a cell),
 * lie there too.
 */
static void unfloored(dgx_ge_rooms_t *r, int cell, dgx_ge_things_t *things, int event, uint32_t now_ms, dgx_ge_anim_say_fn say, void *ctx)
{
    const int w = r->grid.tileset->cell_w, h = r->grid.tileset->cell_h;
    int       col = 0, row = 0;
    const int own = dgx_ge_rooms_scene(r, cell, &col, &row);
    dgx_ge_things_ground_gone(things, own, dgx_ge_rect(r->grid.x + col * w, r->grid.y + row * h, w, h), event, now_ms, say, ctx);
    for (int dr = -1; dr <= 1; ++dr)
        for (int dc = -1; dc <= 1; ++dc) {
            const int c = col + dc * r->cols, l = row + dr * r->rows;
            if ((!dr && !dc) || c < -1 || c > r->cols || l < -1 || l > r->rows) continue;
            for (int room = 0; room < r->count; ++room)
                if (cell_at(r, room, c, l, true) == cell)
                    dgx_ge_things_ground_gone(things, r->scenes[room], dgx_ge_rect(r->grid.x + c * w, r->grid.y + l * h, w, h), event, now_ms, say, ctx);
        }
}

void dgx_ge_rooms_fall(dgx_ge_rooms_t *r, dgx_ge_things_t *things, int event, uint32_t now_ms, dgx_ge_anim_say_fn say, void *ctx)
{
    if (!r->lost || !r->grid.tileset) return;
    r->lost       = false;
    const int all = r->count * room_cells(r);
    for (int cell = 0; cell < all; ++cell) {
        if (!(r->gone[cell / 8] >> cell % 8 & 1)) continue;
        r->gone[cell / 8] &= (uint8_t)~(1u << cell % 8);
        int       col = 0, row = 0;
        const int scene = dgx_ge_rooms_scene(r, cell, &col, &row);
        /* a floor may reach into the cells beside its own */
        for (int c = col - 1; c <= col + 1; ++c) {
            const int at = dgx_ge_rooms_at(r, scene, c, row);
            if (at >= 0) unfloored(r, at, things, event, now_ms, say, ctx);
        }
    }
}

/* ---- the lives ---- */

static void life_gets(uint16_t cell, int *tile, int *mod, void *ctx)
{
    const dgx_ge_rooms_t *r = ctx;
    *tile = r->tiles[cell], *mod = r->mods[cell];
}

static void life_sets(uint16_t cell, int tile, int mod, void *ctx)
{
    write_cell(ctx, cell, tile, mod);
}

static void life_signals(uint16_t cell, int value, uint32_t at_ms, void *ctx)
{
    dgx_ge_rooms_t *r = ctx;
    if (r->signal) r->signal(r, cell, value, at_ms, r->ctx);
}

static void life_sounds(uint16_t cell, int sound, uint32_t at_ms, void *ctx)
{
    dgx_ge_rooms_t *r = ctx;
    if (r->sound) r->sound(r, cell, sound, at_ms, r->ctx);
}

static void life_says(uint16_t cell, dgx_ge_actor_t *life, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    dgx_ge_rooms_t *r = ctx;
    if (r->said) r->said(r, cell, life, what, value, at_ms, r->ctx);
}

bool dgx_ge_rooms_lives(dgx_ge_rooms_t *r, dgx_ge_kinds_t *kinds, int capacity)
{
    dgx_ge_cells_free(&r->lives);
    const bool good = dgx_ge_cells_init(&r->lives, kinds, capacity,
                                        &(dgx_ge_cells_io_t){life_gets, life_sets, life_signals, r, (uint16_t)(r->count * room_cells(r)), life_sounds, life_says});
    r->lives.map    = r->map < 0 ? 0 : (uint8_t)r->map;
    return good;
}

uint16_t dgx_ge_rooms_life_of(uint16_t cell, void *rooms)
{
    const dgx_ge_rooms_t *r = rooms;
    return dgx_ge_rooms_has(r, cell) ? dgx_ge_tile_life(r->grid.tileset, r->tiles[cell]) : 0xFFFF;
}

void dgx_ge_rooms_play(dgx_ge_rooms_t *r, uint32_t now_ms)
{
    dgx_ge_cells_play(&r->lives, now_ms);
}

bool dgx_ge_rooms_tell(dgx_ge_rooms_t *r, int cell, int event, int32_t value, uint32_t now_ms)
{
    if (!dgx_ge_rooms_has(r, cell) || !r->lives.capacity) return false;
    const uint16_t life = dgx_ge_rooms_life_of((uint16_t)cell, r);
    return life != 0xFFFF && dgx_ge_cells_event(&r->lives, (uint16_t)cell, life, event, 0, value, now_ms);
}

bool dgx_ge_rooms_said(dgx_ge_rooms_t *r, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms)
{
    if (what != DGX_GE_ANIM_CELL) return false;
    dgx_ge_rooms_tell(r, dgx_ge_anim_said(0), value, dgx_ge_anim_said(1), at_ms);
    return true;
}

/* ---- the questions of scripts: a room by its number in the map ---- */

int dgx_ge_rooms_numbered(const dgx_ge_rooms_t *r, int number)
{
    return number >= r->first && number - r->first < r->count ? r->scenes[number - r->first] : -1;
}

int dgx_ge_rooms_number(const dgx_ge_rooms_t *r, int scene)
{
    const int room = room_of(r, scene);
    return room < 0 ? -1 : room + r->first;
}

static int32_t asks(void *ctx, dgx_ge_ask_rooms_t what, int32_t a, int32_t b, int32_t c)
{
    dgx_ge_rooms_t *r = ctx;
    switch (what) {
    case DGX_GE_ASK_CELL_AT: return dgx_ge_rooms_at(r, dgx_ge_rooms_numbered(r, a), b, c);
    case DGX_GE_ASK_CELL_TILE: return dgx_ge_rooms_tile(r, a);
    case DGX_GE_ASK_CELL_MOD: return dgx_ge_rooms_mod(r, a);
    case DGX_GE_ASK_CELL_PUT: dgx_ge_rooms_put(r, a, b, c); return 0;
    case DGX_GE_ASK_CELL_FLOOR: return dgx_ge_rooms_floor(r, a);
    case DGX_GE_ASK_SCENE_SHOWN: return dgx_ge_rooms_number(r, r->scene);
    case DGX_GE_ASK_SCENE_BESIDE: return dgx_ge_rooms_number(r, dgx_ge_graph_side(r->graph, dgx_ge_rooms_numbered(r, a), b));
    case DGX_GE_ASK_SCENE_NUMBER: return dgx_ge_rooms_number(r, a);
    case DGX_GE_ASK_SCENE_NUMBERED: return dgx_ge_rooms_numbered(r, a);
    case DGX_GE_ASK_CELL_SCENE: return dgx_ge_rooms_scene(r, a, NULL, NULL);
    }
    return 0;
}

void dgx_ge_rooms_use(dgx_ge_rooms_t *r)
{
    dgx_ge_ask_rooms.asks = r ? asks : NULL;
    dgx_ge_ask_rooms.ctx  = r;
}

/* ---- the save ---- */

void dgx_ge_rooms_save(const dgx_ge_rooms_t *r, dgx_ge_save_t *s)
{
    const size_t all = (size_t)r->count * (size_t)room_cells(r);
    dgx_ge_save_chunk(s, "ROOM");
    dgx_ge_save_u8(s, (uint8_t)r->map);
    dgx_ge_save_u16(s, (uint16_t)all);
    dgx_ge_save_bytes(s, r->tiles, all);
    dgx_ge_save_bytes(s, r->mods, all);
    dgx_ge_save_chunk_end(s);
}

bool dgx_ge_rooms_load_check(const dgx_ge_rooms_t *r, const dgx_ge_load_t *l)
{
    dgx_ge_load_t at  = *l;
    const size_t  all = (size_t)r->count * (size_t)room_cells(r);
    if (!all || !dgx_ge_load_chunk(&at, "ROOM")) return false;
    const int map = dgx_ge_load_u8(&at), cells = dgx_ge_load_u16(&at);
    if (at.failed || map != r->map || (size_t)cells != all || dgx_ge_load_left(&at) != all * 2) return false;
    for (size_t i = 0; i < all; ++i)
        if (r->grid.tileset && dgx_ge_load_u8(&at) > r->grid.tileset->tiles) return false;
    return true;
}

bool dgx_ge_rooms_load(dgx_ge_rooms_t *r, dgx_ge_load_t *l)
{
    if (!dgx_ge_rooms_load_check(r, l)) return false;
    const size_t all = (size_t)r->count * (size_t)room_cells(r);
    dgx_ge_load_chunk(l, "ROOM");
    dgx_ge_load_u8(l), dgx_ge_load_u16(l);
    dgx_ge_load_bytes(l, r->tiles, all);
    dgx_ge_load_bytes(l, r->mods, all);
    memset(r->gone, 0, (all + 7) / 8);
    r->lost = false;
    nothing_shown(r);
    return true;
}
