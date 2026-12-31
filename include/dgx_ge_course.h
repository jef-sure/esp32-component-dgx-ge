#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "dgx_ge_anim.h"
#include "dgx_ge_frame.h"
#include "dgx_ge_graph.h"
#include "dgx_ge_pockets.h"
#include "dgx_ge_roamers.h"
#include "dgx_ge_rooms.h"
#include "dgx_ge_save.h"
#include "dgx_ge_scene.h"
#include "dgx_ge_show.h"
#include "dgx_ge_things.h"
#include "dgx_ge_timers.h"

/*
 * The course of a game: from its titles through its maps to its end, by the graph of scenes (dgx_ge_graph.h). The parts of
 * it the engine has already: the transitions, the shows, the timers, the rules of a map. Here they are put together, what
 * every game of rooms wrote itself:
 *
 * - going by an exit: the transition, the show ended, the map loaded, the hero placed at the entry, the scene shown;
 * - the shows: begun, cut short by a button, gone on from by their exit, a clock of the game standing meanwhile;
 * - the rules: actors with no picture, of the whole game and of a map; what they say is done in one place;
 * - the timers: gone off, each to its owner;
 * - the pockets of the hero as the map began, given back when it begins again;
 * - the place of a saved game: the map as it began.
 *
 * A tick is the game's: it calls the steps, dgx_ge_course_show, _play, _going, in the order it needs, its own between them.
 *
 * When a map begins anew: by an exit of the whole map (a death, the end of a level), and always after a show. An exit of
 * one scene, a door, into a scene of the same map changes nothing in it. By an exit marked in the graph (new_game=True) the
 * whole game begins from its start, as soon as one comes to a room, though a show be on the way.
 *
 * A go said in the middle of a step only begins the transition; the map changes in dgx_ge_course_going, when nobody is making
 * a step. So call it, dgx_ge_course_show, _begin, _begin_at, _to and _load from the tick of the game and never from a say.
 *
 * Nothing of it is in a game that does not call it, and one that gives it no rooms or no shows has not their code. Memory:
 * about 470 bytes, for each of the rules an actor (270), for the pockets 12 bytes a place.
 */

typedef struct dgx_ge_course dgx_ge_course_t;

/* An actor of rules: a kind with no picture, whose scripts hear events and say what comes of them. */
typedef struct {
    int16_t  who;    /* the name scripts send it events by (<PREFIX>_WHO_<NAME>), -1 none */
    uint16_t kind;   /* a blob of the pack */
    uint8_t  script; /* the one it begins in */
    uint8_t  begins; /* DGX_GE_OWNER_GAME: with the game, lives through all its maps; DGX_GE_OWNER_MAP: anew with every map */
    uint8_t  timers; /* whose the timers of its commands are: DGX_GE_OWNER_GAME, the clock of the hour; DGX_GE_OWNER_MAP */
} dgx_ge_course_rules_t;

/* The shows of a game: what the engine needs to play them. */
typedef struct {
    dgx_ge_scene_t       *scene;
    const uint8_t *const *maps;  /* the colors of the sets of the pack, as for dgx_ge_show_backdrop */
    int16_t               next;  /* the exit a show goes on by when it is over */
    int16_t               skip;  /* and when a button cuts it short; one that has no such exit goes to its end then; -1: none has */
    int16_t               timer; /* a timer of the game that stands while a show is on, -1 none */
    /* a show begins: what the game had open is closed, the sets of its pictures are given colors; NULL: nothing to do */
    void (*begins)(dgx_ge_course_t *course, int scene, uint32_t now_ms, void *ctx);
    dgx_ge_show_place_fn place;  /* a game that draws its people its own way; NULL: by their pictures */
    void                *ctx;    /* of these functions */
} dgx_ge_course_shows_t;

struct dgx_ge_course {
    /* the game's, set after the create; what is NULL is not there, a number that is -1 is none (so they are at first) */
    dgx_ge_frame_t          *frame;  /* the transitions are played on it; NULL: they are all at once */
    dgx_ge_timers_t         *timers; /* made with dgx_ge_course_timer, the course its ctx */
    const fm_synth_output_t *sound;
    dgx_ge_who_t            *who;    /* the table of names; the course writes its rules there */
    int16_t                  who_count;
    int16_t                  map_who;     /* the name of the rules of the map there is */
    int16_t                  map_event;   /* what the rules of a map are told as it is loaded */
    int16_t                  show_event;  /* what those of the game are told as one comes from a show to a room */
    int16_t                  press_event; /* what the life of a cell is told by cell press */
    /*
     * A map is begun: its data into the rooms, the world, whatever the game keeps of it. False: it cannot be; one stays where
     * one is. Whether it is another map: map of the course is still that before (-1 none); whether the game begins: fresh.
     */
    bool (*load)(dgx_ge_course_t *course, int map, uint32_t now_ms, void *ctx);
    /* The hero to an entry of a scene (NULL: it has no such entry), sent what the entry says. going.go: the way he comes by. */
    void (*place)(dgx_ge_course_t *course, int scene, const dgx_ge_entry_t *entry, uint32_t now_ms, void *ctx);
    /* A scene is shown now: its people, its things. Its cells are drawn already, its event told. */
    void (*shown)(dgx_ge_course_t *course, int scene, uint32_t now_ms, void *ctx);
    /* A new map has begun, and all of it is as it begins: the time to save the game. */
    void (*keep)(dgx_ge_course_t *course, uint32_t now_ms, void *ctx);
    /*
     * What is said by the rules and by whom else the game hands on, before the course looks at it: true, the game has done it
     * (an appear of one of its own, a talk, a sound that is stale). It reads dgx_ge_anim_said before it steps another actor.
     */
    bool (*said)(dgx_ge_course_t *course, dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx);
    /* A timer gone off, before the course looks at it: true, the game has done it (one of its own owners) */
    bool (*fired)(dgx_ge_course_t *course, const dgx_ge_timer_t *timer, uint32_t at_ms, void *ctx);
    void *ctx; /* of these functions */

    /* its own, for the game to read */
    int      map, scene;    /* where one is: the map loaded, -1 none; the scene, a room or a show, -1 none */
    bool     showing;       /* a show is on */
    bool     fresh;         /* the game begins from its start as one comes to a room */
    bool     anew;          /* the map begins anew then */
    bool     loading;       /* a saved game is being taken */
    uint32_t laid;          /* the dice this map was begun with: the same map is laid the same by them */
    uint16_t begun_scene;   /* the way into the map, for the save */
    uint8_t  begun_entry;
    dgx_ge_going_t        going;     /* the transition */
    dgx_ge_show_t         show;
    dgx_ge_actor_t       *actors;    /* of the rules, as they are given */
    dgx_ge_actor_t        map_rules; /* those of the map, by the graph; anim NULL: it has none */
    /* what it was made of */
    const dgx_ge_graph_t        *graph;
    dgx_ge_kinds_t              *kinds;
    const dgx_ge_course_rules_t *rules;
    int                          rule_count;
    dgx_ge_rooms_t              *rooms;
    dgx_ge_roamers_t            *roamers;
    dgx_ge_things_t             *things;
    dgx_ge_scene_t              *into;
    dgx_ge_course_shows_t        shows;
    dgx_ge_pockets_t            *pockets;
    dgx_ge_pocket_t             *begun; /* the places of the pockets as the map began */
    const struct dgx_ge_course_rooms_part *rooms_part;
    const struct dgx_ge_course_shows_part *shows_part;
};

/* The course of a game by a graph; rules: so many, kept by the game, moved on in this order. False when there is no memory. */
bool dgx_ge_course_create(dgx_ge_course_t *course, const dgx_ge_graph_t *graph, dgx_ge_kinds_t *kinds, const dgx_ge_course_rules_t *rules, int count);
void dgx_ge_course_destroy(dgx_ge_course_t *course);

/*
 * Its maps are of rooms: the scene shown is laid into a scene, the cells are told what the rules say to them (cell tell,
 * press, clear), the timers of cells go to their lives. roamers, things: NULL when the game has none; an appear that the
 * game does not take is one of the roamers, and they are all gone when a map begins; cell clear takes the things.
 */
void dgx_ge_course_rooms(dgx_ge_course_t *course, dgx_ge_rooms_t *rooms, dgx_ge_roamers_t *roamers, dgx_ge_things_t *things, dgx_ge_scene_t *into);

/* It has shows. */
void dgx_ge_course_shows(dgx_ge_course_t *course, const dgx_ge_course_shows_t *shows);

/* The pockets of the hero: empty as the game begins, given back as they were when a map begins again. False: no memory. */
bool dgx_ge_course_pockets(dgx_ge_course_t *course, dgx_ge_pockets_t *pockets);

/* ---- going ---- */

/* The game from its start: to the start of its graph, at once. */
void dgx_ge_course_begin(dgx_ge_course_t *course, uint32_t now_ms);

/*
 * The game from its start, but at an entry of another scene: a level chosen in a menu, a scene shown to a visitor. False: no
 * such scene, and nothing changes.
 */
bool dgx_ge_course_begin_at(dgx_ge_course_t *course, int scene, int entry, uint32_t now_ms);

/* By an exit of the scene one is in, else of its map; its transition begins. False: there is none. Said by a script: go. */
bool dgx_ge_course_go(dgx_ge_course_t *course, int exit, uint32_t now_ms);

/* To an entry of a scene at once, whatever leads there; anew: its map begins anew though one is in it. False: no such scene. */
bool dgx_ge_course_to(dgx_ge_course_t *course, int scene, int entry, bool anew, uint32_t now_ms);

/*
 * The hero has walked into another scene of the map himself: it is shown, its event told to the rules of the map. leave,
 * before it: by which side he left the one shown (DGX_GE_SIDE_*), its event told.
 */
void dgx_ge_course_enter(dgx_ge_course_t *course, int scene, uint32_t now_ms);
void dgx_ge_course_leave(dgx_ge_course_t *course, int side, uint32_t now_ms);

/* ---- the steps of a tick ---- */

/*
 * A tick of a show, all of it: false when none is on, and the game plays its own. pressed: a button, it is cut short; seen:
 * this tick is drawn into the frame, which the game sends (dgx_ge_frame_present).
 */
bool dgx_ge_course_show(dgx_ge_course_t *course, uint32_t now_ms, bool pressed, bool seen);

/* The rules on to now: those of the game and of the map in their order, then those of the map by the graph. */
void dgx_ge_course_play(dgx_ge_course_t *course, uint32_t now_ms);

/*
 * The transition on to now, and in it the arrival. True: a show has begun by it and this tick is its, drawn; the game plays
 * and draws no more of its own.
 */
bool dgx_ge_course_going(dgx_ge_course_t *course, uint32_t now_ms, bool seen);

/* ---- what is told and said ---- */

/* An event to one of the rules by its place among them, -1: to those of the map by the graph; they make its step at once. */
void dgx_ge_course_event(dgx_ge_course_t *course, int which, int event, uint32_t now_ms);

/*
 * What an actor says, done: sounds and music, send -to; of the rules, timers and go; with rooms, cell tell, press, clear and
 * appear. False: it is not of these, and the game's said has not taken it either.
 */
bool dgx_ge_course_said(dgx_ge_course_t *course, dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms);

/* The same as a say, the course its ctx: for the things, the roamers, whoever the game plays itself. */
void dgx_ge_course_say(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *course);

/*
 * A timer gone off, for dgx_ge_timers_init, the course its ctx: one of a cell to its life; one of the game or
 * of the map to the rules whose timers are such (dgx_ge_course_rules_t), one of the map to its rules by the graph first.
 */
void dgx_ge_course_timer(const dgx_ge_timer_t *timer, uint32_t at_ms, void *course);

/* ---- the save ---- */

/*
 * The place of the game (a chunk CRSE): its map, the way into it and the dice it was laid with. In keep, among the chunks of
 * the game itself and the state of the engine (dgx_ge_state_save).
 */
void dgx_ge_course_save(const dgx_ge_course_t *course, dgx_ge_save_t *s);

/*
 * The saved game taken: checked whole first, and refused, nothing changes. Then the game begins from its start at the
 * beginning of that map, the state is laid over what it began with, and its scene is shown once more, its event not told
 * again. The rules begin as they always do: what they are to know after a load is kept in variables of the game. saved_ms: of
 * dgx_ge_load_open. A chunk of the game's own it checks before and takes after. False also when load would not begin that
 * map: then there is none (map -1), as after any map that was not loaded, and the game goes where it will (_begin, _begin_at, _to).
 */
bool dgx_ge_course_load(dgx_ge_course_t *course, const dgx_ge_state_t *state, dgx_ge_load_t *l, uint32_t saved_ms, uint32_t now_ms);

#ifdef __cplusplus
}
#endif
