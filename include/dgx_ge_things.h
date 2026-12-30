#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "dgx_ge_anim.h"
#include "dgx_ge_mask.h"
#include "dgx_ge_pack.h"
#include "dgx_ge_pockets.h"
#include "dgx_ge_scene.h"
#include "dgx_ge_world.h"

/*
 * The things of a scene: what lies in it, is taken, thrown and flies. The world (dgx_ge_world.h) keeps the things of
 * every scene as records; here those of the scene that is shown are actors, and what every game did with them itself is
 * done:
 *
 * - a scene is shown: its records become actors, moved on to now, those of the scene before stay in the world;
 * - a play: they live by their scripts, and their records are kept as they are now, so the world may be saved at any
 *   time. A thing the game lays into the scene or takes out of the world (dgx_ge_world_add, _put, _remove,
 *   dgx_ge_pockets_lay) is seen at the next play;
 * - a thing is taken when a hit of another actor sends it an event its kind has a rule for (take on <event>): into the
 *   pockets or the hand of the one who hit it (dgx_ge_take), out of the world. With no room there it is not touched: the
 *   event is not sent. Of all a hand meets in one play it takes one, and one of a stack: the rest lies as it lay. It is
 *   the first by the places here, not the nearest: a game that wants another passes the rest by in judge;
 * - one let go of a hand flies, in the scenes nobody looks at too, and is a record of the world again as soon as it is at
 *   rest: no velocity, no acceleration, no path. The script it comes to rest in is one it has entered there (on landed
 *   flying lies now): made again from its record it begins that script, at the point it entered it.
 *
 * - one out of a hand otherwise (dgx_ge_actor_drop, its holder begun anew) lies where it was held; one put away into the
 *   pockets (pocket stow) is there.
 *
 * Nothing of it is in a game that does not call it. Memory: a place is an actor and a picture, about 310 bytes on an
 * ESP32, more in a game whose scripts need more cells; the places are taken at the create.
 */

typedef struct {
    dgx_ge_actor_t  actor;  /* the first: a place is known by its actor */
    dgx_image_t     image;  /* the picture it shows, for the scene */
    int32_t         handle; /* its record; -1: it has none, being held or in flight */
    uint32_t        kept;   /* the record as it was written last, to know one the game has changed */
    dgx_ge_actor_t *taker;  /* who takes it, after the hits of this play */
    uint16_t        scene;
    int16_t         event;  /* by which event */
    bool            held;   /* it was in a hand at the last play */
    bool            used;   /* false: a free place, nothing else of it counts */
    bool            gone;   /* it vanished: the place is freed after the play */
    bool            falls;  /* the ground went from under it: it has its place until it is at rest, in whichever scene */
} dgx_ge_thing_t;

typedef struct dgx_ge_things dgx_ge_things_t;

/*
 * A thing taken, or one to be searched (taken->rule.how DGX_GE_TAKE_SEARCH: a chest, a heap; its box is
 * dgx_ge_world_box of the handle): what is left to the game, a talk to begin (taken->rule.talk), the box to show. The
 * thing is as it was taken; handle: what of it still lies there, -1 nothing.
 */
typedef void (*dgx_ge_things_taken_fn)(dgx_ge_things_t *things, const dgx_ge_actor_t *thing, int32_t handle, dgx_ge_actor_t *taker,
                                       const dgx_ge_taken_t *taken, uint32_t now_ms, void *ctx);

struct dgx_ge_things {
    /* the game's, set after the create; what is NULL is not asked */
    dgx_ge_collisions_t *bodies; /* the registry its things meet others in; NULL: they meet nobody */
    uint16_t             first;  /* their bodies there: so many handles from this one, by places */
    uint16_t             side;   /* their side there */
    /*
     * The ground of a scene, for the contacts and the senses of a thing in it; good until it is asked for another scene.
     * That of the scene shown is asked for last.
     */
    const dgx_ge_terrain_t *(*terrain)(int scene, void *ctx);
    /*
     * A thing that moves is at x, y (points of *scene). Past the edge: the scene it is in then goes to *scene, and how
     * far its point is moved there to *dx, *dy; false: there is none, the thing is lost. Within it: true, nothing changed.
     */
    bool (*leaves)(int *scene, int x, int y, int *dx, int *dy, void *ctx);
    bool (*thing)(const dgx_ge_object_t *object, void *ctx); /* is a record a thing to be shown? NULL: every one of a kind of the pack */
    dgx_ge_hit_fn          judge; /* of every hit of the registry, before it is sent (dgx_ge_collisions_hits) */
    dgx_ge_things_taken_fn taken;
    void                  *ctx; /* of these functions */

    /* its own */
    dgx_ge_world_t    *world;
    dgx_ge_kinds_t    *kinds;
    dgx_ge_thing_t    *places;
    int                capacity;
    int                scene; /* the one shown, -1 none */
    dgx_ge_anim_say_fn say;   /* during a play */
    void              *say_ctx;
    bool               told_full;
};

/* Places for so many things at once, lying in the scene shown, held and flying together; false when there is no memory. */
bool dgx_ge_things_create(dgx_ge_things_t *things, dgx_ge_world_t *world, dgx_ge_kinds_t *kinds, int capacity);
void dgx_ge_things_destroy(dgx_ge_things_t *things);

/* None shown, held or flying any more; the world as it is. Before a world is loaded, or begun anew. */
void dgx_ge_things_clear(dgx_ge_things_t *things);

/*
 * A scene is shown from now: its things become actors. What is held stays in the hand, what flies flies on. More than
 * there are places: the rest is not shown until one is free, told in the log once.
 */
void dgx_ge_things_show(dgx_ge_things_t *things, int scene, uint32_t now_ms);

/*
 * On to now. With a registry, the bodies of the things of the scene are given to it and its hits are sent
 * (dgx_ge_collisions_hits): those of the game's bodies too, which the game gives before, so it makes no look of its own.
 * What a thing says goes to say, but what is done here: tell holder is sent to the one who holds it, vanish takes it
 * away.
 */
void dgx_ge_things_play(dgx_ge_things_t *things, uint32_t now_ms, dgx_ge_anim_say_fn say, void *ctx);

/*
 * What a script lets go of (release): called by the game in the say of the one who held it, for DGX_GE_ANIM_RELEASE, with
 * the event that tells the thing it is thrown (-1 none). It flies from the point it was held at, facing as its holder, at
 * the velocity release has given it, in this scene; one drawn out of pockets too, whose hand is free again. The thing,
 * for a game that throws it from elsewhere (dgx_ge_actor_restart); NULL: what was let go is no actor, or no place is free
 * and it is the game's.
 */
dgx_ge_actor_t *dgx_ge_things_release(dgx_ge_things_t *things, dgx_ge_actor_t *holder, int scene, int event, uint32_t at_ms, dgx_ge_anim_say_fn say,
                                      void *ctx);

/*
 * What a script sends the thing in its hand (send <event> -held <point>), handed on in the say of the one who holds it:
 * as dgx_ge_anim_said_held, and what the thing answers by is done here, as in a play: tell holder, vanish. The rest it says
 * goes to say, all of it for one drawn out of the pockets and still in the hand, which is no place of these. False for
 * anything else said, which is the game's.
 */
bool dgx_ge_things_said_held(dgx_ge_things_t *things, dgx_ge_actor_t *holder, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms,
                             dgx_ge_anim_say_fn say, void *ctx);

/*
 * The ground of a place of a scene is gone (a floor has fallen: a rectangle in points of the scene, that of its cell): the
 * things at rest whose point is in it, or right over it, with nothing solid there or right under it now, are sent an event,
 * those of a scene nobody looks at too. What they do is their script's: one that falls does so before the eyes, through the
 * scenes under it too (leaves), and is a record where it comes to rest. With no place free for it, it falls as its record
 * has it when its scene is shown. What the things say goes to say.
 */
void dgx_ge_things_ground_gone(dgx_ge_things_t *things, int scene, dgx_ge_rect_t place, int event, uint32_t at_ms, dgx_ge_anim_say_fn say, void *ctx);

/*
 * The things of the scene shown that nobody holds, as actors of this frame of a scene: their pictures by the maps of
 * their sets, on a layer, those of 1 bit in a color, as dgx_ge_item_picture has it. False when there was no room for all.
 * A game that draws some of its own goes over the places itself: used, scene, actor.holder.
 */
bool dgx_ge_things_items(dgx_ge_things_t *things, const uint8_t *const *maps, int layer, uint8_t color, dgx_ge_scene_t *scene);

#ifdef __cplusplus
}
#endif
