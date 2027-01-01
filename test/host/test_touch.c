/*
 * What the masks of an actor touch, as its script asks it (dgx_ge_touch.h), with build/touch/touch.pack: two rooms of 4 x 3
 * cells side by side, and one who feels about himself: a floor under his feet, a wall beside, one he is in, one in the room
 * beside and one beyond the map; mirrored and turned; as if he stood elsewhere; more than there is place for; his masks
 * themselves; what is an error, and what is nothing to touch.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "pack_scripts.h"
#include "dgx_ge_crowd.h"
#include "dgx_ge_rooms.h"
#include "dgx_ge_touch.h"
#include "touch_pack.h"

enum { COLS = 4, ROWS = 3, ROOM = COLS * ROWS };
enum { WALL = TC_TILES_TILE_WALL, FLOOR = TC_TILES_TILE_FLOOR, CLOTH = TC_TILES_TILE_CLOTH, POST = TC_TILES_TILE_POST };
enum { BODY = TC_MASK_BODY, FEET = TC_MASK_FEET, HAND = TC_MASK_HAND, WIDE = TC_MASK_WIDE };
enum { INSIDE = DGX_GE_TOUCH_INSIDE, BELOW = DGX_GE_TOUCH_BELOW, ABOVE = DGX_GE_TOUCH_ABOVE, LEFT = DGX_GE_TOUCH_LEFT, RIGHT = DGX_GE_TOUCH_RIGHT, FRONT = 32, BACK = 64, ANY = 31 };
enum { UNANSWERED = -7777 };
#define CELL(room, col, row) (((room) - 1) * ROOM + (row) * COLS + (col))

/* the top of the slab of a floor in the lowest row is at y 16; a wall fills its cell */
static const uint8_t house[2 * ROOM] = {
    /* 1 */ 0, 0, 0, 0,    0, 0, 0, WALL, FLOOR, FLOOR, FLOOR, FLOOR,
    /* 2 */ WALL, 0, 0, 0, 0, 0, 0, 0,    FLOOR, 0, 0, 0,
};

static dgx_ge_graph_t  graph;
static dgx_ge_rooms_t  rooms;
static dgx_ge_kinds_t  kinds;
static dgx_ge_ground_t ground[3]; /* of the rooms 1 and 2 */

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

/* one who feels, in a room at a point, his picture already drawn */
static dgx_ge_actor_t stand(int room, int x, int y, bool flip, int turn)
{
    dgx_ge_actor_t a;
    dgx_ge_actor_start(&a, dgx_ge_kind(&kinds, TC_BLOB_FEELER), 0, x, y, 0);
    a.terrain = &ground[room].terrain;
    a.flip = flip, a.turn = (uint8_t)turn;
    dgx_ge_actor_advance(&a, 0, NULL, NULL);
    return a;
}

/* told an event, his params as they were given before: what they are after it */
static const int32_t *told(dgx_ge_actor_t *a, int event)
{
    dgx_ge_actor_event(a, event, 0, NULL, NULL);
    dgx_ge_actor_advance(a, 0, NULL, NULL);
    return a->params;
}

typedef struct {
    int mask, within, ahead, down, sides;
} look_t;

/* how many touches a look finds; UNANSWERED after an error */
static int looks(dgx_ge_actor_t *a, look_t l)
{
    const int32_t x = a->x, y = a->y;
    const int32_t p[] = {l.mask, l.within, l.ahead, l.down, l.sides, 99, 0, UNANSWERED};
    memcpy(a->params, p, sizeof p);
    const int32_t *got = told(a, TC_EVENT_ASKS);
    CHECK(a->x == x && a->y == y); /* it only asks */
    return got[7] == UNANSWERED ? UNANSWERED : got[0];
}

enum { COLUMN, ROW, CELL_OF, TILE, SIDE, AT_LEFT, AT_RIGHT, AT_TOP, AT_BOTTOM, SOLID_LEFT, SOLID_RIGHT, SOLID_TOP, SOLID_BOTTOM, WHATS };

/* is the touch numbered i of a look this one, every word of it? */
static bool is(dgx_ge_actor_t *a, look_t l, int i, const int (*want)[WHATS])
{
    bool same = true;
    for (int q = 0; q < WHATS; ++q) {
        const int32_t p[] = {l.mask, l.within, l.ahead, l.down, l.sides, i, q, UNANSWERED};
        memcpy(a->params, p, sizeof p);
        const int got = told(a, TC_EVENT_ASKS)[7];
        if (got != (*want)[q]) fprintf(stderr, "touch %d, word %d: %d, not %d\n", i, q, got, (*want)[q]), same = false;
    }
    return same;
}
#define IS(a, look, i, ...) is(a, look, i, &(const int[WHATS]){__VA_ARGS__})

static void sides(void)
{
    /* feet on a slab; over the seam of two; a point over it, and within three */
    dgx_ge_actor_t a = stand(1, 4, 15, false, 0);
    const look_t   feet = {FEET, 1, 0, 0, BELOW};
    CHECK(looks(&a, feet) == 1);
    CHECK(IS(&a, feet, 0, 0, 2, CELL(1, 0, 2), FLOOR, BELOW, 3, 5, 15, 15, 0, 7, 16, 17));
    a = stand(1, 8, 15, false, 0);
    CHECK(looks(&a, feet) == 2);
    CHECK(IS(&a, feet, 0, 0, 2, CELL(1, 0, 2), FLOOR, BELOW, 7, 7, 15, 15, 0, 7, 16, 17));
    CHECK(IS(&a, feet, 1, 1, 2, CELL(1, 1, 2), FLOOR, BELOW, 8, 9, 15, 15, 8, 15, 16, 17));
    a = stand(1, 4, 13, false, 0);
    CHECK(looks(&a, feet) == 0 && looks(&a, (look_t){FEET, 2, 0, 0, BELOW}) == 0 && looks(&a, (look_t){FEET, 3, 0, 0, BELOW}) == 1);
    /* in it: inside, and not below */
    a = stand(1, 4, 16, false, 0);
    CHECK(looks(&a, feet) == 0 && looks(&a, (look_t){FEET, 0, 0, 0, INSIDE}) == 1);
    CHECK(IS(&a, ((look_t){FEET, 0, 0, 0, ANY}), 0, 0, 2, CELL(1, 0, 2), FLOOR, INSIDE, 3, 5, 16, 16, 0, 7, 16, 17));
    /* a wall on the right, and the floor: in the order of the cells, row by row */
    a = stand(1, 21, 15, false, 0);
    const look_t any = {BODY, 1, 0, 0, ANY};
    CHECK(looks(&a, any) == 2);
    CHECK(IS(&a, any, 0, 3, 1, CELL(1, 3, 1), WALL, RIGHT, 23, 23, 12, 15, 24, 31, 8, 15));
    CHECK(IS(&a, any, 1, 2, 2, CELL(1, 2, 2), FLOOR, BELOW, 19, 23, 15, 15, 16, 23, 16, 17));
    CHECK(looks(&a, (look_t){BODY, 1, 0, 0, RIGHT}) == 1 && looks(&a, (look_t){BODY, 1, 0, 0, LEFT}) == 0 && looks(&a, (look_t){BODY, 1, 0, 0, LEFT | RIGHT}) == 1);
    CHECK(looks(&a, (look_t){BODY, 1, 0, 0, ABOVE | LEFT | INSIDE}) == 0);
    /* a step into it: in it and beside it, two touches of one wall */
    a = stand(1, 22, 15, false, 0);
    const look_t in = {BODY, 1, 0, 0, INSIDE | LEFT | RIGHT};
    CHECK(looks(&a, in) == 2);
    CHECK(IS(&a, in, 0, 3, 1, CELL(1, 3, 1), WALL, INSIDE, 24, 24, 12, 15, 24, 31, 8, 15));
    CHECK(IS(&a, in, 1, 3, 1, CELL(1, 3, 1), WALL, RIGHT, 23, 23, 12, 15, 24, 31, 8, 15));
}

static void rooms_beside(void)
{
    /* the wall of room 1, from room 2: its column is beyond the edge, its cell the map's own */
    dgx_ge_actor_t a    = stand(2, 2, 15, false, 0);
    const look_t   left = {BODY, 1, 0, 0, LEFT};
    CHECK(looks(&a, left) == 1);
    CHECK(IS(&a, left, 0, -1, 1, CELL(1, 3, 1), WALL, LEFT, 0, 0, 12, 15, -8, -1, 8, 15));
    /* a wall over the head, which goes as the map changes */
    a = stand(2, 4, 11, false, 0);
    const look_t over = {BODY, 1, 0, 0, ABOVE};
    CHECK(IS(&a, over, 0, 0, 0, CELL(2, 0, 0), WALL, ABOVE, 2, 6, 8, 8, 0, 7, 0, 7));
    dgx_ge_rooms_put(&rooms, CELL(2, 0, 0), 0, 0);
    CHECK(looks(&a, over) == 0);
    dgx_ge_rooms_put(&rooms, CELL(2, 0, 0), WALL, 0);
    /* what stands beyond the map is no cell of it */
    a = stand(1, 2, 15, false, 0);
    CHECK(looks(&a, left) == 0);
    rooms.solid[1][0] = WALL;
    CHECK(looks(&a, left) == 1);
    CHECK(IS(&a, left, 0, -1, 1, -1, WALL, LEFT, 0, 0, 12, 15, -8, -1, 8, 15));
    rooms.solid[1][0] = 0;
}

static void the_way_he_faces(void)
{
    /* in front and behind: mirrored, the other side */
    dgx_ge_actor_t a = stand(1, 21, 15, false, 0);
    CHECK(looks(&a, (look_t){BODY, 1, 0, 0, FRONT}) == 1 && looks(&a, (look_t){BODY, 1, 0, 0, BACK}) == 0);
    a = stand(1, 21, 15, true, 0);
    CHECK(looks(&a, (look_t){BODY, 1, 0, 0, FRONT}) == 0 && looks(&a, (look_t){BODY, 1, 0, 0, BACK}) == 1);
    /* the mask itself goes with the picture */
    a = stand(1, 20, 15, false, 0);
    CHECK(looks(&a, (look_t){HAND, 1, 0, 0, FRONT}) == 1);
    a = stand(1, 20, 15, true, 0);
    CHECK(looks(&a, (look_t){HAND, 1, 0, 0, ANY}) == 0);
    /* turned a quarter clockwise he faces down, his hand 3 points below him and 2 to the right */
    a = stand(1, 4, 12, false, 1);
    const look_t hand = {HAND, 1, 0, 0, FRONT};
    CHECK(looks(&a, hand) == 1);
    CHECK(IS(&a, hand, 0, 0, 2, CELL(1, 0, 2), FLOOR, BELOW, 6, 6, 15, 15, 0, 7, 16, 17));
}

static void as_if_elsewhere(void)
{
    /* forward and down of him, whichever way he faces */
    dgx_ge_actor_t a = stand(1, 4, 15, false, 0);
    CHECK(looks(&a, (look_t){FEET, 1, 4, 0, BELOW}) == 2 && looks(&a, (look_t){FEET, 1, 0, -1, BELOW}) == 0);
    CHECK(looks(&a, (look_t){FEET, 1, 0, 1, INSIDE}) == 1);
    a = stand(1, 12, 15, true, 0);
    CHECK(looks(&a, (look_t){FEET, 1, 4, 0, BELOW}) == 2 && looks(&a, (look_t){FEET, 1, -2, 0, BELOW}) == 1);
    CHECK(IS(&a, ((look_t){FEET, 1, 4, 0, BELOW}), 0, 0, 2, CELL(1, 0, 2), FLOOR, BELOW, 7, 7, 15, 15, 0, 7, 16, 17));
    a = stand(1, 4, 11, false, 1);
    CHECK(looks(&a, (look_t){HAND, 1, 0, 0, BELOW}) == 0 && looks(&a, (look_t){HAND, 1, 1, 0, BELOW}) == 1);
    /* a picture that stands beside the point of the actor: 3 forward, 1 up */
    a = stand(1, 18, 16, false, 0);
    told(&a, TC_EVENT_STANDS);
    CHECK(looks(&a, (look_t){BODY, 1, 0, 0, BELOW | RIGHT}) == 2);
    a = stand(1, 27, 16, true, 0);
    told(&a, TC_EVENT_STANDS);
    a.params[0] = HAND;
    CHECK(told(&a, TC_EVENT_EDGES)[1] == 21 && a.params[3] == 13);
}

static void words(void)
{
    /* with nothing said: every side, next to it */
    dgx_ge_actor_t a = stand(1, 21, 15, false, 0);
    const int32_t *p = told(&a, TC_EVENT_PLAIN);
    CHECK(p[0] == 1 && p[1] == 2 && p[2] == 1 && p[3] == 1);
    a = stand(1, 12, 15, false, 0);
    p = told(&a, TC_EVENT_PLAIN);
    CHECK(p[0] == 1 && p[1] == 1 && p[2] == 0 && p[3] == 0);
    p = told(&a, TC_EVENT_NAMED);
    CHECK(p[0] == 1 && p[1] == 2 && p[2] == CELL(1, 1, 2) && p[3] == FLOOR && p[4] == 11 && p[5] == 15);

    /* where a mask is: mirrored with its picture; none of that number, no picture with one */
    a = stand(1, 20, 15, false, 0);
    a.params[0] = HAND, p = told(&a, TC_EVENT_EDGES);
    CHECK(p[1] == 23 && p[2] == 23 && p[3] == 13 && p[4] == 13);
    a.params[0] = BODY, p = told(&a, TC_EVENT_EDGES);
    CHECK(p[1] == 18 && p[2] == 22 && p[3] == 12 && p[4] == 15);
    a.params[0] = 9, p = told(&a, TC_EVENT_EDGES);
    CHECK(p[1] == -32768 && p[2] == -32768 && p[3] == -32768 && p[4] == -32768);
    a = stand(1, 20, 15, true, 0);
    a.params[0] = HAND, p = told(&a, TC_EVENT_EDGES);
    CHECK(p[1] == 17 && p[2] == 17);
}

static void nothing_there(void)
{
    /* a mask the picture has not, a picture with none, nobody's ground: nothing is touched, and it is no error */
    dgx_ge_actor_t a = stand(1, 4, 15, false, 0);
    CHECK(looks(&a, (look_t){9, 1, 0, 0, ANY}) == 0);
    a.terrain = NULL;
    CHECK(looks(&a, (look_t){FEET, 1, 0, 0, BELOW}) == 0);
    a.params[0] = FEET;
    CHECK(told(&a, TC_EVENT_EDGES)[1] == -32768);
    a = stand(1, 4, 15, false, 0);
    told(&a, TC_EVENT_BARED);
    memcpy(a.params, (int32_t[]){FEET, 1, 0, 0, BELOW, 99, 0, UNANSWERED}, 8 * sizeof(int32_t));
    told(&a, TC_EVENT_ASKS);
    CHECK(a.params[0] == 0 && a.params[7] == -1);
}

static void wrong(void)
{
    /* words that say nothing: an error of the script, which goes no further */
    dgx_ge_actor_t a = stand(1, 4, 15, false, 0);
    CHECK(looks(&a, (look_t){16, 1, 0, 0, ANY}) == UNANSWERED);
    a = stand(1, 4, 15, false, 0);
    CHECK(looks(&a, (look_t){FEET, 256, 0, 0, ANY}) == UNANSWERED);
    a = stand(1, 4, 15, false, 0);
    CHECK(looks(&a, (look_t){FEET, 1, 0, 0, 0}) == UNANSWERED);
    /* a touch there was not */
    a = stand(1, 4, 15, false, 0);
    CHECK(looks(&a, (look_t){FEET, 1, 0, 0, BELOW}) == 1);
    a.params[5] = 0;
    CHECK(told(&a, TC_EVENT_LATE)[7] == FLOOR); /* remembered till the next look */
    a.params[5] = 1, a.params[7] = UNANSWERED;
    CHECK(told(&a, TC_EVENT_LATE)[7] == UNANSWERED && a.holding);
    /* what another has looked for is not his */
    a = stand(1, 4, 15, false, 0);
    dgx_ge_actor_t b = stand(1, 21, 15, false, 0);
    CHECK(looks(&a, (look_t){FEET, 1, 0, 0, BELOW}) == 1 && looks(&b, (look_t){BODY, 1, 0, 0, ANY}) == 2);
    a.params[5] = 0, a.params[7] = UNANSWERED;
    CHECK(told(&a, TC_EVENT_LATE)[7] == UNANSWERED);
}

static void too_many(void)
{
    for (int k = 0; k < 9; ++k) rooms.solid[k / 3][k % 3] = WALL;
    dgx_ge_actor_t a    = stand(1, 16, 30, false, 0);
    const look_t   wide = {WIDE, 1, 0, 0, INSIDE};
    CHECK(looks(&a, wide) == DGX_GE_TOUCHES);
    CHECK(IS(&a, wide, DGX_GE_TOUCHES - 1, DGX_GE_TOUCHES - 1 - 6, 3, -1, WALL, INSIDE, 40, 47, 30, 30, 40, 47, 24, 31));
    memset(rooms.solid, 0, sizeof rooms.solid);
}

/* ---- how far ---- */

#pragma GCC diagnostic ignored "-Wmissing-field-initializers" /* what is not said of a gap is 0 */

enum { G_BELOW, G_ABOVE, G_LEFT, G_RIGHT, G_FRONT, G_BACK };
enum { NEAR, TO_LEFT, TO_RIGHT };

typedef struct {
    int mask, side, within, ahead, down, only, or;
} gap_t;

static int gap(dgx_ge_actor_t *a, gap_t g)
{
    memcpy(a->params, (int32_t[]){g.mask, g.within, g.ahead, g.down, g.side, g.only, g.or, UNANSWERED}, 8 * sizeof(int32_t));
    return told(a, TC_EVENT_GAPS)[7];
}

static int out(dgx_ge_actor_t *a, int mask, int way, int within, int only, int or)
{
    memcpy(a->params, (int32_t[]){mask, within, 0, 0, way, only, or, UNANSWERED}, 8 * sizeof(int32_t));
    return told(a, TC_EVENT_OUTS)[7];
}

static void gaps(void)
{
    /* the points between the mask and the nearest solid on that side: none as it touches; within counts as of a look, 1 is next to it */
    dgx_ge_actor_t a = stand(1, 11, 15, false, 0);
    CHECK(gap(&a, (gap_t){BODY, G_RIGHT, 64}) == 10 && gap(&a, (gap_t){BODY, G_RIGHT, 11}) == 10 && gap(&a, (gap_t){BODY, G_RIGHT, 10}) == -1);
    CHECK(gap(&a, (gap_t){BODY, G_FRONT, 64}) == 10 && gap(&a, (gap_t){BODY, G_BACK, 64}) == -1 && gap(&a, (gap_t){BODY, G_LEFT, 64}) == -1);
    CHECK(gap(&a, (gap_t){BODY, G_BELOW, 64}) == 0 && gap(&a, (gap_t){BODY, G_ABOVE, 64}) == -1);
    CHECK(gap(&a, (gap_t){BODY, G_FRONT, 64, 10}) == 0 && gap(&a, (gap_t){BODY, G_FRONT, 64, -3}) == 13 && gap(&a, (gap_t){FEET, G_BELOW, 9, 0, -5}) == 5);
    a = stand(1, 11, 15, true, 0);
    CHECK(gap(&a, (gap_t){BODY, G_FRONT, 64}) == -1 && gap(&a, (gap_t){BODY, G_BACK, 64}) == 10 && gap(&a, (gap_t){BODY, G_BACK, 64, 3}) == 13);
    a = stand(2, 4, 11, false, 0);
    CHECK(gap(&a, (gap_t){BODY, G_ABOVE, 64}) == 0 && gap(&a, (gap_t){BODY, G_ABOVE, 64, 0, 3}) == 3 && gap(&a, (gap_t){BODY, G_BELOW, 64}) == 4);
    CHECK(gap(&a, (gap_t){BODY, G_LEFT, 64}) == 2); /* in the room beside */
    /* partly in the wall it touches it; standing in the floor to the ankles it is as far from the wall as it is */
    a = stand(1, 23, 15, false, 0);
    CHECK(gap(&a, (gap_t){BODY, G_RIGHT, 64}) == 0);
    a = stand(1, 11, 17, false, 0);
    CHECK(gap(&a, (gap_t){BODY, G_RIGHT, 64}) == 10 && gap(&a, (gap_t){BODY, G_LEFT, 64}) == -1);
    /* wholly in it: it touches it on every side */
    a = stand(1, 28, 13, false, 0);
    CHECK(gap(&a, (gap_t){BODY, G_RIGHT, 64}) == 0 && gap(&a, (gap_t){BODY, G_LEFT, 64}) == 0 && gap(&a, (gap_t){BODY, G_ABOVE, 64}) == 0);
    /* only such tiles */
    a = stand(1, 11, 15, false, 0);
    CHECK(gap(&a, (gap_t){BODY, G_RIGHT, 64, 0, 0, FLOOR, POST}) == -1 && gap(&a, (gap_t){BODY, G_RIGHT, 64, 0, 0, POST, WALL}) == 10);
    CHECK(gap(&a, (gap_t){BODY, G_BELOW, 64, 0, 0, FLOOR, FLOOR}) == 0 && gap(&a, (gap_t){BODY, G_BELOW, 64, 0, 0, WALL, WALL}) == -1);
    /* all but such tiles */
    CHECK(gap(&a, (gap_t){BODY, G_RIGHT, 64, 0, 0, -FLOOR, POST}) == 10 && gap(&a, (gap_t){BODY, G_RIGHT, 64, 0, 0, -POST, WALL}) == -1);
    CHECK(gap(&a, (gap_t){BODY, G_BELOW, 64, 0, 0, -FLOOR, FLOOR}) == -1 && gap(&a, (gap_t){BODY, G_BELOW, 64, 0, 0, -WALL, WALL}) == 0);
    /* the nearer of two */
    dgx_ge_rooms_put(&rooms, CELL(1, 2, 1), POST, 0);
    CHECK(gap(&a, (gap_t){BODY, G_RIGHT, 64}) == 5 && gap(&a, (gap_t){BODY, G_RIGHT, 64, 0, 0, WALL, WALL}) == 10);
    dgx_ge_rooms_put(&rooms, CELL(1, 3, 0), WALL, 0); /* at the height of his head, farther: looked at before it */
    a = stand(1, 11, 10, false, 0);
    CHECK(gap(&a, (gap_t){BODY, G_RIGHT, 64}) == 5);
    dgx_ge_rooms_put(&rooms, CELL(1, 3, 0), 0, 0);
    /*
     * A cloth stops nobody, but one wholly in it does not touch the wall behind: only takes of what is touched, it does not
     * take the cloth away. From before the cloth the wall is seen through it.
     */
    dgx_ge_rooms_put(&rooms, CELL(1, 2, 1), CLOTH, 0);
    a = stand(1, 21, 14, false, 0);
    CHECK(gap(&a, (gap_t){BODY, G_RIGHT, 64}) == 0 && gap(&a, (gap_t){BODY, G_RIGHT, 64, 0, 0, WALL, WALL}) == -1);
    a = stand(1, 15, 15, false, 0);
    CHECK(gap(&a, (gap_t){BODY, G_RIGHT, 64, 0, 0, WALL, WALL}) == 8);
    dgx_ge_rooms_put(&rooms, CELL(1, 2, 1), 0, 0);
}

static void outs(void)
{
    /* in none; in a wall by two points, out to the left, or through it to the right, into the room beside */
    dgx_ge_actor_t a = stand(1, 21, 15, false, 0);
    CHECK(out(&a, BODY, NEAR, 32, 0, 0) == 0);
    a = stand(1, 23, 15, false, 0);
    CHECK(out(&a, BODY, NEAR, 32, 0, 0) == -2 && out(&a, BODY, TO_LEFT, 32, 0, 0) == -2 && out(&a, BODY, TO_RIGHT, 32, 0, 0) == 11);
    CHECK(out(&a, BODY, TO_RIGHT, 11, 0, 0) == 11 && out(&a, BODY, TO_RIGHT, 10, 0, 0) == 0); /* no way out within so many */
    a = stand(1, 31, 15, true, 0);
    CHECK(out(&a, BODY, NEAR, 32, 0, 0) == 3); /* right is that of the scene, whichever way he faces */
    /* as far one way as the other: to the left */
    dgx_ge_rooms_put(&rooms, CELL(1, 1, 1), POST, 0); /* x 11..13 */
    a = stand(1, 12, 15, false, 0);
    CHECK(out(&a, BODY, NEAR, 32, 0, 0) == -4 && out(&a, BODY, TO_RIGHT, 32, 0, 0) == 4);
    a = stand(1, 13, 15, false, 0);
    CHECK(out(&a, BODY, NEAR, 32, 0, 0) == 3);
    /* out of one and into the next: out of both */
    dgx_ge_rooms_put(&rooms, CELL(1, 2, 1), POST, 0); /* x 19..21 */
    a = stand(1, 18, 15, false, 0);
    CHECK(out(&a, BODY, NEAR, 32, 0, 0) == -2 && out(&a, BODY, TO_RIGHT, 32, 0, 0) == 16);
    dgx_ge_rooms_put(&rooms, CELL(1, 1, 1), 0, 0), dgx_ge_rooms_put(&rooms, CELL(1, 2, 1), CLOTH, 0);
    /* only such tiles: a cloth and the wall behind it */
    a = stand(1, 23, 15, false, 0);
    CHECK(out(&a, BODY, NEAR, 32, 0, 0) == -10 && out(&a, BODY, NEAR, 32, WALL, WALL) == -2 && out(&a, BODY, NEAR, 32, FLOOR, FLOOR) == 0);
    CHECK(out(&a, BODY, NEAR, 32, -CLOTH, CLOTH) == -2 && out(&a, BODY, NEAR, 32, -CLOTH, WALL) == 0);
    dgx_ge_rooms_put(&rooms, CELL(1, 2, 1), 0, 0);

    /* in words, with nothing said */
    a = stand(1, 23, 15, false, 0);
    const int32_t *p = told(&a, TC_EVENT_BRIEF);
    CHECK(p[0] == 0 && p[1] == -2 && p[2] == -2 && p[3] == 11);
    /* nothing there */
    a.terrain = NULL;
    CHECK(gap(&a, (gap_t){BODY, G_RIGHT, 64}) == -1 && out(&a, BODY, NEAR, 32, 0, 0) == 0);
    /* wrong words */
    a = stand(1, 23, 15, false, 0);
    CHECK(out(&a, BODY, 3, 32, 0, 0) == UNANSWERED);
    a = stand(1, 23, 15, false, 0);
    CHECK(gap(&a, (gap_t){BODY, G_RIGHT, 300}) == UNANSWERED);
    a = stand(1, 23, 15, false, 0);
    CHECK(gap(&a, (gap_t){BODY, G_RIGHT, 64, 0, 0, WALL, 70000}) == UNANSWERED);
    a = stand(1, 23, 15, false, 0);
    a.params[0] = a.params[7] = UNANSWERED;
    CHECK(told(&a, TC_EVENT_MANY)[7] == 0 && a.params[0] == UNANSWERED); /* eight tiles, not nine */
    a = stand(1, 23, 15, false, 0);
    a.params[0] = a.params[7] = UNANSWERED;
    CHECK(told(&a, TC_EVENT_BOTH)[7] == 0 && a.params[0] == UNANSWERED);
}

/* ---- watched ---- */

/* one who goes from a point after an event, looked at every 7 ms for a while: how many times it was told of a touch, and where the last one was */
static int watched(int x, int y, int event, int only, int or, int *at_x, int *at_y)
{
    dgx_ge_actor_t a;
    dgx_ge_actor_start(&a, dgx_ge_kind(&kinds, TC_BLOB_WATCHER), 0, x, y, 0);
    a.terrain = &ground[1].terrain;
    dgx_ge_actor_advance(&a, 0, NULL, NULL);
    a.params[2] = only, a.params[3] = or;
    dgx_ge_actor_event(&a, event, 0, NULL, NULL);
    for (uint32_t ms = 0; ms <= 400; ms += 7) dgx_ge_actor_advance(&a, ms, NULL, NULL);
    *at_x = a.params[1] / 100, *at_y = a.params[1] % 100;
    return a.params[0];
}
#define MET(x, y, event, only, or, where_x, where_y) (watched(x, y, event, only, or, &at_x, &at_y) == 1 && at_x == (where_x) && at_y == (where_y))

static void watches(void)
{
    int at_x, at_y;
    /* in the rooms a mask is watched with nothing more said: the floor under the feet, a wall in front */
    CHECK(MET(4, 2, TC_EVENT_FALLS, 0, 0, 4, 15) && MET(3, 15, TC_EVENT_GOES, 0, 0, 21, 15));
    /* only such tiles: a floor that is none, a post gone by */
    CHECK(watched(4, 2, TC_EVENT_FALLS, WALL, POST, &at_x, &at_y) == 0 && MET(4, 2, TC_EVENT_FALLS, WALL, FLOOR, 4, 15));
    dgx_ge_rooms_put(&rooms, CELL(1, 1, 1), POST, 0);
    CHECK(MET(3, 15, TC_EVENT_GOES, 0, 0, 8, 15) && MET(3, 15, TC_EVENT_GOES, WALL, FLOOR, 21, 15));
    /* all but such tiles; the same tiles of the two words are two lists */
    CHECK(MET(3, 15, TC_EVENT_GOES, -POST, FLOOR, 21, 15) && MET(3, 15, TC_EVENT_GOES, -WALL, FLOOR, 8, 15));
    CHECK(watched(3, 15, TC_EVENT_GOES, -WALL, POST, &at_x, &at_y) == 0 && MET(3, 15, TC_EVENT_GOES, WALL, POST, 8, 15));
    /* begun anew for other tiles, touching already: no event */
    CHECK(watched(8, 15, TC_EVENT_AGAIN, WALL, POST, &at_x, &at_y) == 0);
    dgx_ge_rooms_put(&rooms, CELL(1, 1, 1), 0, 0);
    /* a cloth is no wall, but wholly in it the body does not touch the wall till it is in that */
    dgx_ge_rooms_put(&rooms, CELL(1, 2, 1), CLOTH, 0);
    CHECK(MET(3, 15, TC_EVENT_GOES, WALL, WALL, 22, 15));
    dgx_ge_rooms_put(&rooms, CELL(1, 2, 1), 0, 0);
    /* its head is in the row above, where a post stands: only the row it stands in counts */
    dgx_ge_rooms_put(&rooms, CELL(1, 1, 0), POST, 0);
    CHECK(MET(3, 10, TC_EVENT_GOES, 0, 0, 8, 10) && MET(3, 10, TC_EVENT_ROWS, 0, 0, 21, 10));
    dgx_ge_rooms_put(&rooms, CELL(1, 1, 0), 0, 0);
}

/* a game whose actors count their x in halves of a point, and whose hands touch nothing */
static bool halves(const dgx_ge_actor_t *actor, int32_t x, int32_t y, int mask, dgx_ge_body_t *body, void *ctx)
{
    ++*(int *)ctx;
    return mask != HAND && dgx_ge_actor_body(actor, rooms.grid.tileset->pack, x / 2, y, body);
}

/* and who counts as standing in the row the game says, wherever his point is */
static int its_row;
static int row_said(const dgx_ge_actor_t *actor, int32_t x, int32_t y, void *ctx)
{
    ++*(int *)ctx;
    return its_row;
}

static void its_own_bodies(void)
{
    int asked = 0, at_x, at_y;
    dgx_ge_rooms_touch(&rooms, halves, &asked);
    dgx_ge_rooms_ground(&rooms, &ground[1], dgx_ge_graph_find(&graph, 0, 1), 0);
    dgx_ge_actor_t a = stand(1, 42, 15, false, 0);
    const look_t   right = {BODY, 1, 0, 0, RIGHT};
    CHECK(IS(&a, right, 0, 3, 1, CELL(1, 3, 1), WALL, RIGHT, 23, 23, 12, 15, 24, 31, 8, 15) && asked == WHATS);
    CHECK(looks(&a, (look_t){BODY, 1, 1, 0, INSIDE}) == 1); /* -dx is in points all the same */
    CHECK(looks(&a, (look_t){HAND, 9, 0, 0, ANY}) == 0);
    CHECK(MET(32, 15, TC_EVENT_GOES, 0, 0, 42, 15));
    /* a post at his head, the wall at his feet: by his point he is in the row of the wall, the game says the other */
    dgx_ge_rooms_put(&rooms, CELL(1, 1, 0), POST, 0);
    CHECK(MET(12, 10, TC_EVENT_ROWS, 0, 0, 42, 10));
    rooms.row_of = row_said, its_row = 0, asked = 0;
    CHECK(MET(12, 10, TC_EVENT_ROWS, 0, 0, 16, 10) && asked > 0);
    its_row = 1;
    CHECK(MET(12, 10, TC_EVENT_ROWS, 0, 0, 42, 10));
    rooms.row_of = NULL;
    dgx_ge_rooms_put(&rooms, CELL(1, 1, 0), 0, 0);
    dgx_ge_rooms_touch(&rooms, NULL, NULL);
    dgx_ge_rooms_ground(&rooms, &ground[1], dgx_ge_graph_find(&graph, 0, 1), 0);
}

/* walls all round the grid */
static uint16_t walled(const dgx_ge_grid_t *grid, int col, int row, uint8_t *mod, uint32_t *variant, void *ctx)
{
    *mod = 0, *variant = 0;
    return WALL;
}

/* sides of its own, of a game that feels something everywhere */
static uint8_t everywhere(const dgx_ge_actor_t *actor, int32_t x, int32_t y, int mask, int reach, void *ctx)
{
    return 31;
}

/* a game with a grid of its own, and a crowd on one: the same questions */
static void other_grounds(const dgx_ge_pack_t *pack, const dgx_ge_tileset_t *tiles)
{
    static uint16_t cells[ROOM];
    for (int k = 0; k < ROOM; ++k) cells[k] = house[k];
    const dgx_ge_grid_t    grid    = {.tileset = tiles, .cells = cells, .cols = COLS, .rows = ROWS};
    const dgx_ge_terrain_t terrain = {.touches = dgx_ge_grid_touches, .standing = dgx_ge_grid_standing, .ctx = (void *)&grid};
    const look_t           feet = {FEET, 1, 0, 0, BELOW}, any = {BODY, 1, 0, 0, ANY};
    dgx_ge_actor_t         a = stand(1, 21, 15, false, 0);
    a.terrain = &terrain;
    CHECK(looks(&a, any) == 2 && IS(&a, any, 0, 3, 1, 7, WALL, RIGHT, 23, 23, 12, 15, 24, 31, 8, 15));
    /* beyond the grid there is no cell of a number */
    dgx_ge_grid_t    fenced = grid;
    dgx_ge_terrain_t round  = terrain;
    fenced.outside = walled, round.ctx = &fenced;
    a = stand(1, 2, 15, false, 0);
    a.terrain = &round;
    CHECK(IS(&a, ((look_t){BODY, 1, 0, 0, LEFT}), 0, -1, 1, -1, WALL, LEFT, 0, 0, 12, 15, -8, -1, 8, 15));
    /* some tiles alone, or those of a row: the tiles are asked, whatever sides of its own the game has */
    int at_x, at_y;
    round.sides                = everywhere;
    const dgx_ge_terrain_t was = ground[1].terrain;
    ground[1].terrain          = round;
    CHECK(MET(3, 15, TC_EVENT_GOES, WALL, WALL, 21, 15) && MET(3, 15, TC_EVENT_ROWS, 0, 0, 21, 15));
    CHECK(watched(3, 15, TC_EVENT_GOES, 0, 0, &at_x, &at_y) == 0); /* it touches from the start */
    ground[1].terrain = was;
    dgx_ge_actor_start(&a, dgx_ge_kind(&kinds, TC_BLOB_WATCHER), 0, 4, 2, 0);
    a.terrain = &terrain;
    dgx_ge_actor_advance(&a, 0, NULL, NULL);
    dgx_ge_actor_event(&a, TC_EVENT_FALLS, 0, NULL, NULL);
    for (uint32_t ms = 0; ms <= 400; ms += 7) dgx_ge_actor_advance(&a, ms, NULL, NULL);
    CHECK(a.params[0] == 1 && a.params[1] == 415);

    dgx_ge_crowd_t c;
    size_t         bytes;
    const void    *blob = dgx_ge_pack_blob(pack, TC_BLOB_CROWD, &bytes);
    CHECK(dgx_ge_crowd_open(&c, blob, bytes));
    dgx_ge_crowd_touch(&c);
    CHECK(dgx_ge_crowd_start(&c, pack, &kinds, &grid, 0));
    CHECK(looks(&c.members[0].actor, feet) == 1 && IS(&c.members[0].actor, feet, 0, 0, 2, 8, FLOOR, BELOW, 3, 5, 15, 15, 0, 7, 16, 17));
    dgx_ge_actor_t *w = &c.members[1].actor;
    w->params[2] = w->params[3] = FLOOR;
    dgx_ge_actor_event(w, TC_EVENT_FALLS, 0, NULL, NULL);
    for (uint32_t ms = 0; ms <= 400; ms += 7) dgx_ge_crowd_play(&c, ms, NULL, NULL);
    CHECK(w->params[0] == 1 && w->params[1] == 415);
    dgx_ge_crowd_stop(&c);
    /* of no grid: nothing to touch */
    CHECK(dgx_ge_crowd_start(&c, pack, &kinds, NULL, 0) && looks(&c.members[0].actor, feet) == 0);
    dgx_ge_crowd_stop(&c);
}

/* lists of tiles: so many different ones in a game and no more; one said before is no new one */
static void many_lists(void)
{
    dgx_ge_actor_t a;
    int            at_x, at_y;
    for (int again = 0; again < 2; ++again) {
        dgx_ge_actor_start(&a, dgx_ge_kind(&kinds, TC_BLOB_WATCHER), 0, 3, 15, 0);
        dgx_ge_actor_advance(&a, 0, NULL, NULL);
        dgx_ge_actor_event(&a, TC_EVENT_LISTS, 0, NULL, NULL);
        dgx_ge_actor_advance(&a, 0, NULL, NULL);
        CHECK(a.params[1] > 0 && a.params[1] == DGX_GE_ONLY_LISTS - 9); /* nine are of the lines above */
    }
    CHECK(MET(3, 15, TC_EVENT_GOES, WALL, WALL, 21, 15));
}

int main(int argc, char **argv)
{
    size_t        size = 0;
    uint8_t      *data = read_file(argc > 1 ? argv[1] : "build/touch/touch.pack", &size);
    dgx_ge_pack_t pack;
    CHECK(data && dgx_ge_pack_open(&pack, data, size));
    open_pack_scripts(&pack, TC_BLOB_SCRIPTS, -1);
    CHECK(dgx_ge_kinds_init(&kinds, &pack, 2));
    kinds.scripts = &pack_scripts;
    size_t           bytes;
    const void      *blob = dgx_ge_pack_blob(&pack, TC_BLOB_MAPS, &bytes);
    dgx_ge_tileset_t tiles;
    CHECK(dgx_ge_graph_open(&graph, blob, bytes));
    blob = dgx_ge_pack_blob(&pack, TC_BLOB_TILES, &bytes);
    CHECK(dgx_ge_tileset_open(&tiles, &pack, blob, bytes));
    CHECK(dgx_ge_rooms_create(&rooms, &graph, 2, COLS, ROWS, false));
    rooms.grid.tileset = &tiles;
    rooms.first        = 1;
    CHECK(dgx_ge_rooms_map(&rooms, 0, house, NULL));

    /* a game that has not said it: an error of the script */
    dgx_ge_rooms_ground(&rooms, &ground[1], dgx_ge_graph_find(&graph, 0, 1), 0);
    dgx_ge_actor_t a = stand(1, 4, 15, false, 0);
    CHECK(looks(&a, (look_t){FEET, 1, 0, 0, BELOW}) == UNANSWERED && a.holding);
    int at_x, at_y;
    CHECK(watched(4, 2, TC_EVENT_FALLS, 0, 0, &at_x, &at_y) == 0); /* nothing to watch, and no error, as it was */
    CHECK(watched(4, 2, TC_EVENT_FALLS, FLOOR, FLOOR, &at_x, &at_y) == 0 && watched(3, 10, TC_EVENT_ROWS, 0, 0, &at_x, &at_y) == 0);
    dgx_ge_actor_start(&a, dgx_ge_kind(&kinds, TC_BLOB_WATCHER), 0, 3, 10, 0);
    dgx_ge_actor_advance(&a, 0, NULL, NULL);
    dgx_ge_actor_event(&a, TC_EVENT_ROWS, 0, NULL, NULL);
    dgx_ge_actor_advance(&a, 100, NULL, NULL);
    CHECK(a.holding && dgx_ge_actor_x(&a) == 3); /* the script goes no further than that */

    dgx_ge_rooms_touch(&rooms, NULL, NULL);
    for (int n = 1; n <= 2; ++n) dgx_ge_rooms_ground(&rooms, &ground[n], dgx_ge_graph_find(&graph, 0, n), 0);
    sides();
    rooms_beside();
    the_way_he_faces();
    as_if_elsewhere();
    words();
    nothing_there();
    wrong();
    too_many();
    gaps();
    outs();
    watches();
    its_own_bodies();
    other_grounds(&pack, &tiles);
    many_lists();

    dgx_ge_rooms_destroy(&rooms);
    dgx_ge_tileset_close(&tiles);
    dgx_ge_kinds_free(&kinds);
    close_pack_scripts();
    free(data);
    CHECK_DONE();
}
