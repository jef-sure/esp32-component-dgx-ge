/*
 * What the masks of an actor touch, for the commands touch … (include/dgx_ge_touch.h). They come here through a pointer
 * (dgx_ge_ask_touch), so a game that does not ask for them has none of it.
 */
#include <limits.h>

#include "dgx_ge_ask.h"
#include "dgx_ge_touch.h"
#include "esp_log.h"

typedef struct {
    int32_t       cell;
    int16_t       col, row;
    uint16_t      tile;
    uint8_t       from;
    dgx_ge_rect_t at, solid;
} touched_t;

/* the last look, and whose it was */
static struct {
    const dgx_ge_actor_t *who;
    int                   count;
    touched_t             at[DGX_GE_TOUCHES];
} last;

typedef struct {
    const dgx_ge_standing_t *s;
    void                    *ctx; /* of the terrain */
    unsigned                 sides;
    bool                     over;
} looking_t;

bool dgx_ge_actor_body(const dgx_ge_actor_t *a, const dgx_ge_pack_t *pack, int32_t x, int32_t y, dgx_ge_body_t *body)
{
    if (a->image < 0 || !pack) return false;
    const unsigned orient = dgx_ge_actor_orient(a);
    int32_t        dx = a->image_dx, dy = a->image_dy;
    dgx_ge_orient_apply(orient, &dx, &dy);
    *body = (dgx_ge_body_t){.pack = pack, .image = a->image, .x = (x >> 8) + dx, .y = (y >> 8) + dy, .flip = (uint8_t)orient};
    return true;
}

/* where the actor stands as it is, with this mask alone; false: nowhere anything is known to be solid, or it has no body */
static bool stands(const dgx_ge_actor_t *a, int mask, dgx_ge_standing_t *s)
{
    const dgx_ge_terrain_t *t = a->terrain;
    *s                        = (dgx_ge_standing_t){0};
    if (!t || !t->standing || !t->standing(a, a->x, a->y, mask, s, t->ctx)) return false;
    s->body.active = (uint16_t)(1u << mask);
    return true;
}

static int cell_of(const looking_t *l, int col, int row)
{
    const dgx_ge_grid_t *g = l->s->grid;
    if (l->s->cell) return l->s->cell(col, row, l->ctx);
    return col >= 0 && row >= 0 && col < g->cols && row < g->rows ? row * g->cols + col : -1;
}

static void keep(const dgx_ge_touch_t *t, void *ctx)
{
    looking_t *l = ctx;
    if (!(t->from & l->sides)) return;
    if (last.count == DGX_GE_TOUCHES) {
        l->over = true;
        return;
    }
    last.at[last.count++] =
        (touched_t){.cell = cell_of(l, t->col, t->row), .col = t->col, .row = t->row, .tile = t->tile, .from = t->from, .at = t->area.box, .solid = t->solid};
}

static int look(const dgx_ge_actor_t *a, int mask, unsigned sides, int reach, int32_t dx, int32_t dy)
{
    dgx_ge_standing_t s;
    last.who = a, last.count = 0;
    if (!stands(a, mask, &s)) return 0;
    dgx_ge_orient_apply(dgx_ge_actor_orient(a), &dx, &dy);
    s.body.x += dx, s.body.y += dy;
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
    const int edge = (int)what - DGX_GE_ASK_TOUCHED_AT;
    return edge_of(edge < DGX_GE_ASK_EDGES ? t->at : t->solid, edge % DGX_GE_ASK_EDGES);
}

static int32_t mask_edge(const dgx_ge_actor_t *a, int mask, dgx_ge_ask_edge_t edge)
{
    dgx_ge_standing_t s;
    dgx_ge_mask_t     masks[16];
    if (!stands(a, mask, &s) || !s.body.pack) return INT16_MIN;
    const int n = dgx_ge_pack_masks(s.body.pack, s.body.image, masks, 16);
    for (int i = 0; i < n && i < 16; ++i)
        if (masks[i].index == mask) return edge_of(dgx_ge_mask_place(&masks[i], s.body.x, s.body.y, s.body.flip), edge);
    return INT16_MIN;
}

void dgx_ge_touch_use(void)
{
    static const dgx_ge_ask_touch_t answers = {.look = look, .touches = touches, .get = get, .mask_edge = mask_edge};
    dgx_ge_ask_touch = &answers;
}
