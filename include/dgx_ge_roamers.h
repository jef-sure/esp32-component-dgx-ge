#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "dgx_ge_anim.h"
#include "dgx_ge_pack.h"
#include "dgx_ge_pockets.h"
#include "dgx_ge_rooms.h"
#include "dgx_ge_scene.h"

/*
 * The actors of a map: each in a room of it (dgx_ge_rooms.h), living by its script whether anybody looks at that room or
 * not. A floor that falls through three rooms and breaks what is under it, a mouse, one who walks his rounds. The things of
 * a scene (dgx_ge_things.h) are records where nobody looks, and a crowd (dgx_ge_crowd.h) is of one scene; these are for the
 * few that go on everywhere.
 *
 * - One appears by a script (appear, of another of them, or of the life of a cell, which the game hands on:
 *   dgx_ge_roamers_said) or by the game (dgx_ge_roamers_add), and is gone by vanish. It has memory of the heap from the one
 *   to the other, and none is taken for those who are not.
 * - A play moves on every one, in the order they appeared. One that appears within the play is played in it too, after
 *   the others.
 * - Its script knows its room (scene here) and goes to another (scene enter). With over_edges the engine takes it over an
 *   edge itself, as its point passes it, and one gone where the map has no room is lost.
 * - It touches and senses the ground of its own room (dgx_ge_rooms_ground).
 * - Those of the room shown are drawn, and those of the rooms round it whose picture reaches into it.
 *
 * They meet nobody by masks, and are not saved: a game saved while one lives has it no more when it is loaded.
 *
 * Nothing of it is in a game that does not call it. Memory: one that lives is an actor and a picture, about 330 bytes on an
 * ESP32, more in a game whose scripts need more cells.
 */
typedef struct dgx_ge_roamer {
    dgx_ge_actor_t        actor; /* the first: one is known by its actor; the scene it is in is actor.scene, -1 out of the map */
    dgx_image_t           image; /* the picture it shows, for the scene */
    struct dgx_ge_roamer *next;  /* the one that appeared after it */
    uint16_t              kind;  /* a blob of the pack */
    bool                  gone;  /* it vanished: it is no more after the play */
} dgx_ge_roamer_t;

typedef struct {
    /* the game's, set after the create */
    bool     over_edges; /* one whose point goes over the edge of its room is in the next one, by dgx_ge_rooms_leaves */
    unsigned asking;     /* what is solid to them, as asking of a ground (dgx_ge_rooms_ground) */
    /* its own */
    const dgx_ge_rooms_t *rooms;
    dgx_ge_kinds_t       *kinds;
    dgx_ge_roamer_t      *first; /* in the order they appeared; a game that draws them itself goes over them */
    int                   count, capacity;
    dgx_ge_ground_t       ground; /* of the one being played */
    dgx_ge_anim_say_fn    say;    /* during a play or an event */
    void                 *say_ctx;
    uint8_t               steps; /* plays and events that are on, one within another */
    bool                  told_full;
} dgx_ge_roamers_t;

/* So many at once at most, in these rooms, of the kinds of a pack. False when there are no rooms or kinds, or capacity is below 1. */
bool dgx_ge_roamers_create(dgx_ge_roamers_t *roamers, const dgx_ge_rooms_t *rooms, dgx_ge_kinds_t *kinds, int capacity);
void dgx_ge_roamers_destroy(dgx_ge_roamers_t *roamers);

/* None any more: before another map. In the say of one of them they are gone at once, and their memory after the next play. */
void dgx_ge_roamers_clear(dgx_ge_roamers_t *roamers);

/*
 * One of a kind in a script at x, y (points of its scene, one of the graph), from a moment on; its first step is made by the
 * next play, or by the one that is on. NULL: there are as many as there may be, or no memory (told in the log), or no such
 * kind.
 */
dgx_ge_actor_t *dgx_ge_roamers_add(dgx_ge_roamers_t *roamers, int kind, int script, int scene, int x, int y, uint32_t at_ms);

/* An event sent to one of them from without, over the ground of its room; what it says goes to say, but what is done here. */
void dgx_ge_roamers_event(dgx_ge_roamers_t *roamers, dgx_ge_actor_t *actor, int event, uint32_t at_ms, dgx_ge_anim_say_fn say, void *ctx);

/*
 * On to now. What they say goes to say, but what is done here: appear, one more of them; vanish; scene enter. It does not
 * catch up by itself: a game of ticks calls it once a tick, where it belongs in its order. In the say of one of them: nothing.
 */
void dgx_ge_roamers_play(dgx_ge_roamers_t *roamers, uint32_t now_ms, dgx_ge_anim_say_fn say, void *ctx);

/*
 * What a script of another says, handed on by the game in the say of it: an appear, one of them from now, which hears its
 * event and has its params; true, whether there was room for it or not. False for anything else, which is the game's. A
 * game where others appear too looks at the kind first (dgx_ge_anim_said(2)).
 */
bool dgx_ge_roamers_said(dgx_ge_roamers_t *roamers, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, dgx_ge_anim_say_fn say, void *ctx);

/*
 * Those seen from the room shown, as actors of this frame of a scene: their pictures by the maps of their sets, on a layer,
 * those of 1 bit in a color, as dgx_ge_item_picture has it. False when there was no room for all.
 */
bool dgx_ge_roamers_items(dgx_ge_roamers_t *roamers, const uint8_t *const *maps, int layer, uint8_t color, dgx_ge_scene_t *scene);

#ifdef __cplusplus
}
#endif
