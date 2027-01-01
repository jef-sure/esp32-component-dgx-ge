/*
 * What the masks of an actor touch, for the commands touch … (include/dgx_ge_touch.h). They come here through a pointer
 * (dgx_ge_ask_touch), so a game that does not ask for them has none of it.
 */
#include <limits.h>
#include <string.h>

#include "dgx_ge_ask.h"
#include "dgx_ge_step.h"
#include "dgx_ge_touch.h"
#include "esp_log.h"

typedef struct {
    int32_t       cell;
    int16_t       col, row;
    uint16_t      tile;
    uint8_t       from;
    int16_t       edges[2 * DGX_GE_ASK_EDGES]; /* of where the mask touches it, and its own */
} touched_t;

/* the last look, and whose it was */
static struct {
    const dgx_ge_actor_t *who;
    int                   count;
    touched_t             at[DGX_GE_TOUCHES];
} last;

/* the lists of tiles of contact watch, by their numbers from 1: an actor keeps the number */
static struct {
    int           count;
    dgx_ge_only_t kept[DGX_GE_ONLY_LISTS];
} lists;
static const dgx_ge_only_t every;

typedef struct {
    const dgx_ge_standing_t *s;
    void                    *ctx; /* of the terrain */
    unsigned                 sides;
    bool                     over;
} looking_t;

DGX_GE_STEP bool dgx_ge_actor_body(const dgx_ge_actor_t *a, const dgx_ge_pack_t *pack, int32_t x, int32_t y, dgx_ge_body_t *body)
{
    if (a->image < 0 || !pack) return false;
    const unsigned orient = dgx_ge_actor_orient(a);
    int32_t        dx = a->image_dx, dy = a->image_dy;
    dgx_ge_orient_apply(orient, &dx, &dy);
    *body = (dgx_ge_body_t){.pack = pack, .image = a->image, .x = (x >> 8) + dx, .y = (y >> 8) + dy, .flip = (uint8_t)orient};
    return true;
}

DGX_GE_STEP bool dgx_ge_grid_standing(const dgx_ge_actor_t *a, int32_t x, int32_t y, int mask, dgx_ge_standing_t *out, void *ctx)
{
    const dgx_ge_grid_t *g = ctx;
    out->grid              = g;
    return g->tileset && dgx_ge_actor_body(a, g->tileset->pack, x, y, &out->body);
}

DGX_GE_STEP static bool counts(const dgx_ge_only_t *only, int tile)
{
    for (int i = 0; i < only->count; ++i)
        if (only->tiles[i] == tile) return !only->except;
    return only->except || !only->count;
}

/* where the actor put at x, y stands, with this mask alone; false: nowhere anything is known to be solid, or it has no body */
DGX_GE_STEP static bool stands_at(const dgx_ge_actor_t *a, int32_t x, int32_t y, int mask, dgx_ge_standing_t *s)
{
    const dgx_ge_terrain_t *t = a->terrain;
    *s                        = (dgx_ge_standing_t){0};
    if (!t || !t->standing || !t->standing(a, x, y, mask, s, t->ctx)) return false;
    s->body.active = (uint16_t)(1u << mask);
    return true;
}

/* where it would stand now, so many points forward and down */
static bool stands(const dgx_ge_actor_t *a, int mask, int32_t dx, int32_t dy, dgx_ge_standing_t *s)
{
    if (!stands_at(a, a->x, a->y, mask, s)) return false;
    dgx_ge_orient_apply(dgx_ge_actor_orient(a), &dx, &dy);
    s->body.x += dx, s->body.y += dy;
    return true;
}

static int cell_of(const looking_t *l, int col, int row)
{
    const dgx_ge_grid_t *g = l->s->grid;
    if (l->s->cell) return l->s->cell(col, row, l->ctx);
    return col >= 0 && row >= 0 && col < g->cols && row < g->rows ? row * g->cols + col : -1;
}

static int32_t edge_of(dgx_ge_rect_t r, dgx_ge_ask_edge_t edge)
{
    switch (edge) {
    case DGX_GE_ASK_EDGE_LEFT: return r.x;
    case DGX_GE_ASK_EDGE_RIGHT: return r.x + r.w - 1;
    case DGX_GE_ASK_EDGE_TOP: return r.y;
    case DGX_GE_ASK_EDGE_BOTTOM: break;
    }
    return r.y + r.h - 1;
}

static void keep(const dgx_ge_touch_t *t, void *ctx)
{
    looking_t *l = ctx;
    if (!(t->from & l->sides)) return;
    if (last.count == DGX_GE_TOUCHES) {
        l->over = true;
        return;
    }
    touched_t *k = &last.at[last.count++];
    *k           = (touched_t){.cell = cell_of(l, t->col, t->row), .col = t->col, .row = t->row, .tile = t->tile, .from = t->from};
    for (int e = 0; e < 2 * DGX_GE_ASK_EDGES; ++e) k->edges[e] = (int16_t)edge_of(e < DGX_GE_ASK_EDGES ? t->area.box : t->solid, e % DGX_GE_ASK_EDGES);
}

static int look(const dgx_ge_actor_t *a, int mask, unsigned sides, int reach, int32_t dx, int32_t dy)
{
    dgx_ge_standing_t s;
    last.who = a, last.count = 0;
    if (!stands(a, mask, dx, dy, &s)) return 0;
    looking_t l = {.s = &s, .ctx = a->terrain->ctx, .sides = sides};
    dgx_ge_grid_touching(s.grid, &s.body, mask, reach, keep, &l);
    static bool told;
    if (l.over && !told) ESP_LOGW("dgx-ge", "touch look: more than %d touches, the rest are dropped", DGX_GE_TOUCHES);
    told |= l.over;
    return last.count;
}

static int touches(const dgx_ge_actor_t *a)
{
    return last.who == a ? last.count : -1;
}

static int32_t get(int i, dgx_ge_ask_touched_t what)
{
    const touched_t *t = &last.at[i];
    switch (what) {
    case DGX_GE_ASK_TOUCHED_COLUMN: return t->col;
    case DGX_GE_ASK_TOUCHED_ROW: return t->row;
    case DGX_GE_ASK_TOUCHED_CELL: return t->cell;
    case DGX_GE_ASK_TOUCHED_TILE: return t->tile;
    case DGX_GE_ASK_TOUCHED_SIDE: return t->from;
    case DGX_GE_ASK_TOUCHED_AT: break;
    }
    return t->edges[(int)what - DGX_GE_ASK_TOUCHED_AT];
}

static int32_t mask_edge(const dgx_ge_actor_t *a, int mask, dgx_ge_ask_edge_t edge)
{
    dgx_ge_standing_t s;
    dgx_ge_mask_t     masks[16];
    if (!stands(a, mask, 0, 0, &s) || !s.body.pack) return INT16_MIN;
    const int n = dgx_ge_pack_masks(s.body.pack, s.body.image, masks, 16);
    for (int i = 0; i < n && i < 16; ++i)
        if (masks[i].index == mask) return edge_of(dgx_ge_mask_place(&masks[i], s.body.x, s.body.y, s.body.flip), edge);
    return INT16_MIN;
}

typedef struct {
    const dgx_ge_only_t *only;
    unsigned             sides, met; /* asked for; those of all the touches that count */
    int                  nearest;    /* -1 none */
} gap_t;

static void nearer(const dgx_ge_touch_t *t, void *ctx)
{
    gap_t *g = ctx;
    if (!counts(g->only, t->tile)) return;
    g->met |= t->from;
    if (!(t->from & g->sides)) return;
    const dgx_ge_rect_t a = t->area.box, s = t->solid;
    const int           n = t->from == DGX_GE_TOUCH_BELOW   ? s.y - (a.y + a.h)
                            : t->from == DGX_GE_TOUCH_ABOVE ? a.y - (s.y + s.h)
                            : t->from == DGX_GE_TOUCH_LEFT  ? a.x - (s.x + s.w)
                                                            : s.x - (a.x + a.w);
    if (g->nearest < 0 || n < g->nearest) g->nearest = n;
}

static int32_t gap(const dgx_ge_actor_t *a, int mask, unsigned sides, int reach, int32_t dx, int32_t dy, const dgx_ge_only_t *only)
{
    dgx_ge_standing_t s;
    gap_t             g = {.only = only, .sides = sides & ~(unsigned)DGX_GE_TOUCH_INSIDE, .nearest = -1};
    if (!stands(a, mask, dx, dy, &s)) return -1;
    dgx_ge_grid_touching(s.grid, &s.body, mask, reach, nearer, &g);
    return g.met == DGX_GE_TOUCH_INSIDE ? 0 : g.nearest; /* wholly in something: it touches it on every side, as a mask watched does */
}

typedef struct {
    const dgx_ge_only_t *only;
    int                  far;
} out_t;

/* out of this one it is no nearer than the width of what is inside: its last point has to pass where the first is */
static void farther(int col, int row, int tile, dgx_ge_rect_t in, void *ctx)
{
    (void)col, (void)row;
    out_t *o = ctx;
    if (counts(o->only, tile) && in.w > o->far) o->far = in.w;
}

/* how far one way out of everything that counts; 0, no way within so many points */
static int way_out(const dgx_ge_standing_t *s, int way, int most, const dgx_ge_only_t *only)
{
    dgx_ge_body_t body = s->body;
    for (int gone = 0; gone <= most;) {
        out_t o = {.only = only};
        dgx_ge_grid_overlap(s->grid, &body, farther, &o);
        if (!o.far) return gone;
        gone += o.far, body.x += way * o.far;
    }
    return 0;
}

static int32_t out(const dgx_ge_actor_t *a, int mask, int way, int most, const dgx_ge_only_t *only)
{
    dgx_ge_standing_t s;
    if (!stands(a, mask, 0, 0, &s)) return 0;
    const int left = way <= 0 ? way_out(&s, -1, most, only) : 0;
    const int right = way >= 0 ? way_out(&s, 1, left ? left : most, only) : 0;
    return right && (!left || right < left) ? right : -left;
}

typedef struct {
    const dgx_ge_only_t *only;
    unsigned             met;
    int                  row; /* this one alone; INT_MIN any */
} met_t;

DGX_GE_STEP static void meet(const dgx_ge_touch_t *t, void *ctx)
{
    met_t *m = ctx;
    if ((m->row == INT_MIN || t->row == m->row) && counts(m->only, t->tile)) m->met |= t->from;
}

static int floor_div(int a, int b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

DGX_GE_STEP static unsigned sides_at(const dgx_ge_actor_t *a, int32_t x, int32_t y, int mask, int reach, uint8_t only, bool row)
{
    dgx_ge_standing_t s;
    met_t             m = {.only = only ? &lists.kept[only - 1] : &every, .row = INT_MIN};
    if (!stands_at(a, x, y, mask, &s) || !s.grid->tileset) return 0;
    if (row) m.row = s.row ? s.row(a, x, y, a->terrain->ctx) : floor_div((int)(y >> 8) - s.grid->y, s.grid->tileset->cell_h);
    dgx_ge_grid_touching(s.grid, &s.body, mask, reach, meet, &m);
    return m.met;
}

static int keep_list(const dgx_ge_only_t *only)
{
    if (!only->count) return 0;
    for (int i = 0; i < lists.count; ++i)
        if (lists.kept[i].count == only->count && lists.kept[i].except == only->except &&
            !memcmp(lists.kept[i].tiles, only->tiles, only->count * sizeof(only->tiles[0])))
            return i + 1;
    if (lists.count == DGX_GE_ONLY_LISTS) return -1;
    lists.kept[lists.count] = *only;
    return ++lists.count;
}

void dgx_ge_touch_use(void)
{
    static const dgx_ge_ask_touch_t answers = {.look = look, .touches = touches, .get = get, .mask_edge = mask_edge, .gap = gap, .out = out, .sides = sides_at, .keep = keep_list};
    dgx_ge_ask_touch = &answers;
}
