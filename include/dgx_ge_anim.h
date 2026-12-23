#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "dgx_ge_input.h"
#include "dgx_ge_sound.h"
#include "dgx_ge_types.h"
#if DGX_GE_TCL
#include "dgx_tcl.h"
#endif

/*
 * The machine of the scripts in .anim, the bytecode of the blobs of versions 11 to 13: 1 there is one, 0 none, for a game
 * whose scripts are all in Tcl; its kinds of .anim are then refused. One value for the whole build, the engine's and the
 * game's (CONFIG_DGX_GE_ANIM; a build that says nothing has it).
 */
#ifndef DGX_GE_ANIM
#define DGX_GE_ANIM 1
#endif
#if !DGX_GE_ANIM && !DGX_GE_TCL
#error "DGX_GE_ANIM 0 is for a build with scripts in Tcl (DGX_GE_TCL 1): this one has no machine of actors"
#endif

/*
 * Animation: scripts and the rules of passing from one to another.
 *
 * A script is a little program of frames, written as text and put into the
 * pack by tools/dgx_ge_anim.py (see there for the language). A frame is a
 * picture shown for a time; between frames the script moves its actor, turns
 * it round (flip) or by quarter turns (rotate), sets its speed, tells the game
 * something. Time is real time: an
 * actor is moved on to a moment, and every step whose time has come is made,
 * so a slow frame rate shows fewer pictures but the same way travelled.
 *
 * Scripts are entry points; labels inside them are only places to go to. The
 * script an actor is in is the one it was last started at or sent to by name.
 *
 * Passing between scripts is a matrix: for a script and an event, the script
 * to go to and when: at once, at the next branch point of the script, or at
 * its end. An empty cell: the event means nothing there. Nothing else decides;
 * conditions are the game's, checked before it sends an event, or the keys
 * rules' of a script, which send events by the buttons (dgx_ge_actor_control).
 *
 * Params: numbers every actor keeps for itself (lives, what it is doing),
 * declared with the scripts, with the values they start with; scripts set and
 * change them, the game reads them by the numbers the pack gives. What they
 * mean is the game's. A param is a whole number of 32 bits (a moment of the
 * clock in seconds holds as long as the clock: dgx_ge_param); the values it
 * starts with are of 16, as the pack keeps them.
 *
 * The blob ("DGAN"), little-endian, read where it lies:
 *
 *   header   20 bytes: "DGAN", version, scripts, events, params, size of code u16,
 *            rules u16 (of the matrix);
 *            pockets u8 (places a character has), stack u8 (how many of the kind
 *            go into one place, 0 as 1), keys u16: where in the code the table of
 *            the keys rules lies + 1 (0 none; a blob made before them has 0): a
 *            u16 a script, where its rules begin in the code + 1, 0 none; when
 *            the code goes on past that table, a u16 after it: where the take
 *            rules lie + 1 (0 none): count u8, then each 6 bytes, the event u8,
 *            how u8 (DGX_GE_TAKE_*), the point u8 (0xFF none), the event for
 *            the taker u8 (0xFF none), the talk u16 (a blob, 0xFFFF none)
 *   scripts  2 bytes each: where in the code the script begins
 *   params   2 bytes each: the value it starts with
 *   matrix   the rules as written (on), 4 bytes each, each once, sorted by
 *            event and then source (the scripts, then the groups): event u8,
 *            source u8 (a script, or a group with DGX_GE_ANIM_RULE_GROUP in
 *            when), target script + 1 u8, when u8 (DGX_GE_WHEN_*, and
 *            DGX_GE_ANIM_RULE_GROUP); then the groups the rules name, each the
 *            bits of its scripts, (scripts + 7) / 8 bytes (script s: bit s & 7
 *            of byte s >> 3), as many as one more than the highest group a rule
 *            names (none when no rule names one). A script on an event goes
 *            where the first of the event's rules that names it, by itself or
 *            in a group, says (they all say the same); none: the event means
 *            nothing there. Blobs made before are read as they were: version
 *            12 (0.7.6) a rule a cell, script u8, event u8, target + 1 u8,
 *            when u8, sorted by script and then event, no groups; version 11
 *            (before 0.7.6) the code's size u32 in the header, and a matrix of
 *            every cell, scripts * events of 2 bytes, target + 1 (0 empty),
 *            when
 *   code     the steps, see dgx_ge_anim.c
 *
 * A kind of Tcl is a blob of version 14, which dgx_ge_anim_open_tcl opens: its scripts are methods of a class of a
 * module of bytecode, and the blob has their numbers there, as dgx_tclc -p tells them, in place of code. The numbers
 * little-endian too, read a byte at a time, so it may lie at any address; the parts each right after the one before:
 *
 *   header    28 bytes: "DGAN", version, scripts, events (of the pack), params, rules, groups u16, pockets u8, stack u8
 *             (as above), class u16, event names u16 (how many events the file of the class names), takes u16, keys u8
 *             (1: there is the table of the keys rules), three bytes of 0
 *   methods   2 bytes a script: the number of its method, a procedure of the module
 *   keys      2 bytes a script, only when the header says so: the number of the method of its keys rules + 1, 0 none
 *   initial   4 bytes a param: the value it starts with
 *   rules     as the matrix of version 13: the rules, 4 bytes each, then the groups, (scripts + 7) / 8 bytes each
 *   event_of  1 byte an event name: the pack's number of the event that has this number in the file of the class
 *   takes     the take rules, 6 bytes each, as above
 *   names     of the params, by their numbers, each with a 0 after it
 */
#define DGX_GE_ANIM_MAGIC       0x4E414744u /* "DGAN" */
#define DGX_GE_ANIM_VERSION     13u
#define DGX_GE_ANIM_TCL_VERSION 14u
/* In the when of a rule of the blob (version 13, 14): its source is a group, by its number among those after the rules. */
#define DGX_GE_ANIM_RULE_GROUP 0x80u

/* How many points an actor holds things at (carry): a sword and a shield. */
#ifndef DGX_GE_ANIM_CARRIED
#define DGX_GE_ANIM_CARRIED 2
#endif

/* How many masks an actor may watch for touching at once (contact <mask> <side> ...), 6 bytes each. */
#ifndef DGX_GE_ANIM_CONTACTS
#define DGX_GE_ANIM_CONTACTS 2
#endif

/*
 * Events at once an actor's own say may give in one step, taken in turn (dgx_ge_actor_event), 2 bytes each; one more
 * is refused. One value for the whole build, the engine's and the game's: the actor's size depends on it (a game
 * says it by dgx_ge_now_events of project_include.cmake, for its boards and the computer alike).
 */
#ifndef DGX_GE_ANIM_NOW_EVENTS
#define DGX_GE_ANIM_NOW_EVENTS 4
#endif
#if DGX_GE_ANIM_NOW_EVENTS < 1 || DGX_GE_ANIM_NOW_EVENTS > 255
#error "DGX_GE_ANIM_NOW_EVENTS: 1 to 255"
#endif

/* Params an actor has room for, 8 bytes each (what it is, what it entered its script with); a blob that declares more does not open. */
#ifndef DGX_GE_ANIM_PARAMS
#define DGX_GE_ANIM_PARAMS 4
#endif

#if DGX_GE_TCL
/* The cells of the light context of an actor of a kind of Tcl: the local variables its methods may have, 5 bytes each. */
#ifndef DGX_GE_ACTOR_CELLS
#define DGX_GE_ACTOR_CELLS 4
#endif
/* The hits a script of Tcl may say in one step (hit), kept in the actor, 10 bytes each; one more is an error of Tcl. */
#ifndef DGX_GE_ANIM_HITS
#define DGX_GE_ANIM_HITS 4
#endif
#if DGX_GE_ANIM_HITS < 1 || DGX_GE_ANIM_HITS > 255
#error "DGX_GE_ANIM_HITS: 1 to 255"
#endif
#endif

/*
 * A whole number as a param keeps it: within its 32 bits, the nearest limit
 * beyond them (add, a hit's damage stop there instead of overflowing).
 */
static inline int32_t dgx_ge_param(int64_t v)
{
    return v < INT32_MIN ? INT32_MIN : v > INT32_MAX ? INT32_MAX : (int32_t)v;
}

typedef enum {
    DGX_GE_WHEN_NOW    = 0,
    DGX_GE_WHEN_BRANCH = 1, /* at the next branch point, or at the end */
    DGX_GE_WHEN_END    = 2, /* where the script would go on to another or hold */
} dgx_ge_when_t;

typedef struct {
    const uint8_t *base;
    uint16_t       scripts, events, params;
    uint16_t       rules;   /* of the matrix kept as rules (versions 12 to 14), 4 bytes each; 0 of a full one (11) */
    bool           sparse;  /* the matrix as rules (12 to 14), not every cell (11) */
    uint8_t        version; /* of the blob: 13, or 12 and 11 made before; 14 of a kind of Tcl */
    uint8_t        group_bytes;  /* of a group of the rules (version 13, 14): (scripts + 7) / 8 */
    uint16_t       group_count;  /* the groups the rules name (version 13, 14), 0 none */
    const uint8_t *groups;       /* their bits, after the rules: NULL none */
    uint16_t       id;      /* the kind it is: its blob in the pack (dgx_ge_kind), 0xFFFF not known */
    uint8_t        pockets; /* places for things of a character, 0 none */
    uint8_t        stack;   /* how many of a thing of this kind go into one place */
    uint32_t       code_size;
    const uint8_t *table, *initial, *matrix, *code;
    const uint8_t *tables;      /* its constant tables, after the code (table name 1 2 3): NULL none */
    const uint8_t *keys;        /* its keys rules by script (dgx_ge_actor_control), in the code: NULL none */
    const uint8_t *takes;       /* what is done with one of it taken (take on), in the code (of a kind of Tcl in its blob, without their count): NULL none */
    uint32_t       tables_size;
#if DGX_GE_TCL
    /* A kind of Tcl (dgx_ge_anim_open_tcl): a class of a module, whose methods are the scripts; code is NULL. The parts lie in its blob, any address */
    bool                  is_tcl;
    struct dgx_tcl_t     *tcl;
    const dgx_tcl_unit_t *unit; /* the module */
    dgx_tcl_ooclass_t     cls;
    const uint8_t        *methods;     /* the number of the method of each script, u16 */
    const uint8_t        *key_methods; /* the number of the method of the keys rules of each script + 1, 0 none, u16: NULL no rules */
    const uint8_t        *initial32;   /* the values the params start with, 32 bits each */
    const char           *param_names; /* the names of its params, by their numbers, one after another, each with its 0: NULL not known (of a kind of code dgx_ge_kind knows them, given scripts) */
    const uint8_t        *event_of;    /* the pack's number of each event of its file: NULL it names none */
    uint16_t              event_names; /* how many events its file names, in event_of */
    uint16_t              take_count;  /* the rules in takes */
#endif
} dgx_ge_anim_t;

#if DGX_GE_TCL
/*
 * Open the blob of a kind of Tcl (DGAN 14) at data, whose methods are those of the module unit of tcl. Nothing is
 * copied: the blob, at any address, the interpreter and unit stay as long as the kind is used. False, the kind left
 * empty, when it is no such blob or is cut, has a rule, a take rule or an event that no pack could have, more params than
 * an actor holds (DGX_GE_ANIM_PARAMS), or a class or a method that the module has not, or when the module is not loaded:
 * the log has one line with the cause, at every call, so a caller that would ask again remembers that it was refused.
 * Its kind is not known (id 0xFFFF).
 */
bool dgx_ge_anim_open_tcl(dgx_ge_anim_t *kind, struct dgx_tcl_t *tcl, const dgx_tcl_unit_t *unit, const void *data, size_t size);
#endif

/*
 * Take the blob of scripts that lies at data; false when it is not one, is one of a kind of Tcl, or the build has no
 * machine for it (DGX_GE_ANIM 0): the log told once of either.
 * Its kind is not known (id 0xFFFF): dgx_ge_kind knows it.
 */
bool dgx_ge_anim_open(dgx_ge_anim_t *anim, const void *data, size_t size);

typedef struct dgx_ge_terrain dgx_ge_terrain_t;
struct dgx_ge_sense;  /* dgx_ge_sense_t, below */
struct dgx_ge_sensed; /* dgx_ge_sensed_t */
struct dgx_ge_pockets;

/*
 * What a mask of an actor does when it meets a mask of another (as
 * dgx_ge_collisions_look tells), as its script says (hit): the damage the
 * game takes off, an event for the one met and one for this actor itself
 * (-1 none). The game sends them, so the matrix of each decides what follows:
 * a blow on a guard that blocks, on one lying down.
 */
typedef struct {
    uint8_t  mask;
    uint16_t on; /* the masks of the other it does this on, a bit each */
    int16_t  damage;
    int16_t  event, recoil;
} dgx_ge_hit_t;

/* What an actor is: where it is, what it shows, what its script has set. */
typedef struct dgx_ge_actor {
    const dgx_ge_anim_t *anim;
    uint16_t             pc;     /* the next step in the code */
    uint8_t              script; /* the row of the matrix */
    uint8_t              pending; /* a transition waiting for a branch point or the end: target + 1, 0 none */
    uint8_t              pending_when;
    bool                 holding; /* the script has stopped on its last frame */
    bool                 keep;    /* its script says the world keeps it so (keep): newer things do not take its place */
    uint8_t              amount;  /* how many it is: a stack lying (1 as it starts); a frame may show so many (amount) */
    uint32_t             due_ms;  /* when the next step is made */
    uint32_t             moved_ms; /* the motion is counted up to here */
    /* set by the script */
    int16_t              image;    /* of the pack, -1 none yet */
    int8_t               image_dx; /* where the picture stands from the actor, forward */
    int8_t               image_dy; /* down, of its axes */
    bool                 flip;   /* facing the other way than its pictures */
    uint8_t              turn;   /* turned clockwise by so many quarter turns (0..3), after the mirror: dgx_ge_actor_rotation */
    uint16_t             masks;  /* the masks of collisions that are active */
    uint16_t             hits;   /* where what they do when they meet is in the code + 1 (hit), 0 nothing; of a kind of Tcl: hit[] */
    uint16_t             now[DGX_GE_ANIM_NOW_EVENTS]; /* events at once its own say gave in this step, in turn: event + 1, 0 none */
    /*
     * What is held, by points: the frame to show it by (carry: the hand as it
     * holds it now; -1: the thing's own), and the thing itself when it is an
     * actor of its own (a sword, a pot: dgx_ge_actor_hold), else NULL and the
     * frame is all there is.
     */
    int16_t              carried[DGX_GE_ANIM_CARRIED];
    uint8_t              carried_at[DGX_GE_ANIM_CARRIED]; /* at which point (its number in the pack) */
    struct dgx_ge_actor *items[DGX_GE_ANIM_CARRIED];
    struct dgx_ge_actor *holder;  /* a thing in a hand: whose, NULL free */
    uint8_t              held_at; /* at which of the holder's points */
    int32_t              x, y;   /* in 1/256 of a pixel of the scene */
    int32_t              vx, vy; /* 1/256 of a pixel a second */
    int32_t              ax, ay; /* 1/256 of a pixel a second a second */
    /*
     * What the motion has beyond those units, so that it adds up exactly
     * however it is cut into calls: of the place in 1/2000000 of a unit, of
     * the velocity in 1/1000 (while it accelerates); none at rest.
     */
    signed int           rest_x : 21, rest_vx : 11;
    signed int           rest_y : 21, rest_vy : 11;
    /* a path: the place a formula of the time gives, from where and when it began */
    uint16_t             path;   /* where its step is in the code + 1, of a kind of Tcl 1 (path_by); 0 none */
    uint8_t              path_orient; /* the way it faced when it began (dgx_ge_orient): its formula is of those axes */
    uint32_t             path_ms;
    int32_t              path_x, path_y;
    int32_t              params[DGX_GE_ANIM_PARAMS]; /* by the numbers the pack gives */
    /*
     * Where it entered the script it is in: when, where, which way it faced,
     * its params then. From there the script makes it what it is now, as far
     * as the script moves it (an object of the world is kept so: dgx_ge_world.h).
     */
    uint32_t             entered_ms;
    int32_t              entered_x, entered_y;
    bool                 entered_flip;
    uint8_t              entered_turn;
    int32_t              entered_params[DGX_GE_ANIM_PARAMS];
    /* what was let go last (release): the picture, -1 none, and its velocity, points a second (x as the scene goes) */
    struct {
        int16_t image;
        int16_t vx, vy;
    } released;
    /* what was fired last (shoot): the kind (the game's number of it), its velocity, points a second (x as the scene goes) */
    struct {
        uint16_t kind;
        int16_t  vx, vy;
    } shot;
    /* touching the terrain: set by the game after the start; looked for while the script says contact on */
    const dgx_ge_terrain_t *terrain;
    bool                 contact;  /* the script looks for contacts */
    uint8_t              contact_event; /* sent at the moment of a contact going in (contact on <event>), 0xFF none */
    bool                 touching; /* it touched at the last look: a contact is only going in */
    uint32_t             looked_ms; /* when it last looked */
    /* masks watched for touching (contact <mask> <side> on/off): what, on which sides, how near; whether it touched at the last look */
    struct {
        uint8_t mask;  /* 0xFF: nothing watched here */
        uint8_t from;  /* DGX_GE_TOUCH_* bits; 32 front, 64 back, by the way it faces */
        uint8_t reach; /* points */
        uint8_t on, off; /* the events, 0xFF none */
        uint8_t was;     /* the sides it touched on at the last look; 0xFF not looked yet (no terrain then) */
        uint8_t first;   /* begun with nothing within so many points: lost at once (at its first look with a terrain); 0 none */
    } contacts[DGX_GE_ANIM_CONTACTS];
    struct dgx_ge_pockets *pockets; /* what it has besides its hands (dgx_ge_pockets.h), NULL none; set by the game after the start */
#if DGX_GE_TCL
    /*
     * Of a kind of Tcl: the light context that runs the method of its script, paused at a frame; whether that method
     * has shown a frame since the script was entered; and a script entered whose method the light context is put at
     * the start of before it runs again (a script is entered while its light context runs, at a frame, too).
     */
    DGX_TCL_LIGHT_OF(DGX_GE_ACTOR_CELLS) steps;
    bool                 framed;
    bool                 entering;
    dgx_tcl_proc_t       path_by[2]; /* while it is on a path: the methods of t that give the place, x forward and y down */
    uint16_t             made; /* the frames shown since the script was entered, counted round: its place in the script, as pc is for a kind of code */
    /*
     * The params its script has changed that the game is still to be told of, a bit each: a write runs inside the
     * interpreter, where the game may not step an actor of Tcl, so it is told before the next step is made.
     */
    uint8_t              untold[(DGX_GE_ANIM_PARAMS + 7) / 8];
    /*
     * What its masks do when they meet others: the hits its script said in one step, how many, and the place of that
     * step in the script (made); the first hit of a later step takes the place of them all.
     */
    dgx_ge_hit_t         hit[DGX_GE_ANIM_HITS];
    uint8_t              hit_count;
    uint16_t             hit_step;
#endif
} dgx_ge_actor_t;

/*
 * Contacts with the terrain: what is solid in the scene, floors, walls,
 * bumpers. The engine looks, at the bounds of the steps of the script and at
 * now, whether the actor touches something solid; it does not know the
 * terrain, the game tells it (or a module of tiles, later). Out at one look and in at the next: a
 * contact somewhere between. Between two looks no step is made: the actor
 * moves on as it moved, and dgx_ge_actor_state_at() gives it at any moment.
 * The game decides what follows, and may put the actor where and when it
 * touched exactly (dgx_ge_actor_restart()); the engine goes on from there.
 * A wall thinner than the way an actor goes between two looks is not seen:
 * that is for the game to avoid. A contact is the going in: an actor at rest
 * on a floor, or lying in it, is not told of again. However many contacts
 * lie on the way to now, each is dealt with at its moment; only a handler
 * that puts the actor back exactly as it was (the same contact for ever) is
 * stopped: the actor rests where it touched, and the log says so once.
 *
 * Contacts by masks (contact <mask> <side> on <event> off <event>): a mask
 * of the actor watched for touching anything solid on a side (the terrain
 * answers, sides); the moment it touches, or lets go, is found between two
 * looks by halving, the actor put there and told the event then. A floor
 * lost under the feet, a wall met, a ceiling: each at its moment, however
 * the calls come.
 */
typedef struct {
    uint32_t from_ms, to_ms; /* out at from, in at to */
    int32_t  x, y;           /* where it touches, 1/256 of a point of the scene, as the terrain tells */
    float    nx, ny;         /* the normal of the surface there: a floor (0, -1), a wall on the left (1, 0) */
    int      surface;        /* what is touched, a number of the game: a kind of tile, a material */
} dgx_ge_contact_t;

struct dgx_ge_terrain {
    /*
     * Does the actor, put at x, y (1/256 of a point), touch anything solid? If
     * so, say where, the normal and what. actor NULL: a point, for a ray.
     */
    bool (*touches)(const dgx_ge_actor_t *actor, int32_t x, int32_t y, dgx_ge_contact_t *contact, void *ctx);
    /* A ray of its own, exact (a grid of tiles walks it cell by cell); NULL: dgx_ge_terrain_ray() walks it by touches. */
    bool (*ray)(int32_t x0, int32_t y0, int32_t x1, int32_t y1, dgx_ge_contact_t *hit, void *ctx);
    /* A contact: what follows is the game's: bounce, stop, an event, nothing. */
    void (*contact)(dgx_ge_actor_t *actor, const dgx_ge_contact_t *contact, void *ctx);
    /*
     * The sides (DGX_GE_TOUCH_* bits of dgx_ge_mask.h) a mask of the actor, put
     * at x, y (1/256 of a point), touches anything solid on, within reach
     * points: a floor below its feet, a wall at its side, water around it. A
     * grid of tiles and the registry of bodies answer it (dgx_ge_grid_touch_sides,
     * dgx_ge_collisions_touch_sides); the game puts them together. NULL: masks are
     * not watched (contact <mask> ... in a script does nothing).
     */
    uint8_t (*sides)(const dgx_ge_actor_t *actor, int32_t x, int32_t y, int mask, int reach, void *ctx);
    /*
     * What the actor perceives (sense in a script): the nearest one the query
     * asks for, as found; false when there is none. The registry of bodies
     * and a grid of tiles answer it (dgx_ge_sense_bodies, dgx_ge_sense_cells);
     * the game puts them together, and gives a cell its number. NULL: sense
     * never finds anything.
     */
    bool (*sense)(const dgx_ge_actor_t *actor, const struct dgx_ge_sense *query, struct dgx_ge_sensed *found, void *ctx);
    /*
     * What a look from x0, y0 to x1, y1 (points of the scene) costs, as what lies between veils it (sense ... seen):
     * points, -1 when it costs more than radius or nothing is seen through. A grid answers it (dgx_ge_grid_sight).
     * NULL: the plain distance, nothing veils.
     */
    int (*sight)(int x0, int y0, int x1, int y1, int radius, void *ctx);
    void *ctx;
};

/* What a sense looks for. */
typedef struct dgx_ge_sense {
    uint16_t       kind;   /* bodies: actors of this kind (a blob of the pack, dgx_ge_kind), 0xFFFF any */
    bool           cells;  /* cells of a grid (not empty), not bodies */
    int            x, y;   /* where the one looking is, points of the scene */
    int            radius; /* points */
    const uint8_t *where;  /* what the one found must make true: opaque, an expression of the one looking or, of a kind of Tcl,
                              what stands for its method. Only for dgx_ge_actor_sees with the actor this query came from,
                              good during the sense; NULL none */
    bool           seen;   /* only one the look reaches within radius, as the terrain's sight says (sense ... seen) */
} dgx_ge_sense_t;

/* What a sense found: from the one looking to it, points of the scene (x as the scene goes, not forward). */
typedef struct dgx_ge_sensed {
    int                        dx, dy;
    const struct dgx_ge_actor *actor;           /* a body: the actor it is */
    int                        col, row, tile, mod; /* a cell: where in the window, its tile, its modifier */
    int                        cell;            /* a cell: its number of the game (tell cell), the game's to give; row * cols + col until then */
} dgx_ge_sensed_t;

/*
 * A sense answered by the registry of bodies: the nearest actor of the kind
 * asked (its animation opened by dgx_ge_kind, so that its kind is known),
 * not of owner (the one looking, and what it holds), that makes where not 0.
 * Bodies that are no actors (dgx_ge_collisions_actor) are not seen.
 */
/*
 * Does where of the one looking hold of one found (its. reads it: a cell when cells)? NULL where: yes. For the answers to a
 * sense: where is opaque, that of the query being answered, and looking the actor the query came from, no other. One of a
 * kind of Tcl calls its method; when that breaks, no other is asked in this sense, and the answer is no.
 */
bool dgx_ge_actor_sees(const dgx_ge_actor_t *looking, const uint8_t *where, const dgx_ge_sensed_t *found, bool cells);

struct dgx_ge_collisions;
bool dgx_ge_sense_bodies(const struct dgx_ge_collisions *c, uint16_t owner, const dgx_ge_actor_t *actor, const dgx_ge_sense_t *query,
                         dgx_ge_sensed_t *found);

/*
 * Is there anything solid on the way from x0, y0 to x1, y1 (1/256 of a
 * point)? A guard looking at the kid, a shot, a fast stone checking its way.
 * By the ray of the terrain if it has one, else walked by steps of so many
 * points and found to a point between the last step clear and the first not.
 * hit: where it is, the normal, the surface. A wall thinner than a step is
 * not seen.
 */
bool dgx_ge_terrain_ray(const dgx_ge_terrain_t *terrain, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int step, dgx_ge_contact_t *hit);

/*
 * Where the actor is and how fast it goes at a moment between its last two looks (or any moment of its present motion).
 * On a path of Tcl whose formula breaks at that moment: where it is now, at rest; the path itself ends as it is moved on.
 */
void dgx_ge_actor_state_at(const dgx_ge_actor_t *actor, uint32_t ms, int32_t *x, int32_t *y, int32_t *vx, int32_t *vy);

/*
 * The contact found more exactly, by halving its time to a millisecond:
 * from_ms becomes the last moment out, to_ms the first in, and the place,
 * normal and surface are those the terrain tells at to_ms. Where the actor was
 * at from_ms gives dgx_ge_actor_state_at().
 */
void dgx_ge_contact_refine(const dgx_ge_actor_t *actor, dgx_ge_contact_t *contact);

/* From at_ms on the actor is at x, y with this velocity (1/256 of a point, a second); its acceleration stays, a path ends. */
void dgx_ge_actor_restart(dgx_ge_actor_t *actor, uint32_t at_ms, int32_t x, int32_t y, int32_t vx, int32_t vy);

/* What a mask of the actor does when it meets a mask of another now (dgx_ge_hit_t), of a kind of code or of Tcl. False: nothing. */
bool dgx_ge_actor_hit(const dgx_ge_actor_t *actor, int mask, int on_mask, dgx_ge_hit_t *hit);

/*
 * What the actor holds at a point (carry in its script): a picture of the
 * pack, a frame of what is in the hand as the hand moves; -1 nothing. Where it
 * is held is the point of the picture the actor shows (dgx_ge_item_held).
 */
int dgx_ge_actor_carried(const dgx_ge_actor_t *actor, int point);

/*
 * The frame a point shows what it holds by, or -1 (the thing's own frame), as
 * carry in a script does. False when every slot holds something else.
 */
bool dgx_ge_actor_carry(dgx_ge_actor_t *actor, int point, int picture);

/*
 * Things in hands. A thing is an actor of its own, with its own scripts: what
 * it is (masks, hits, what becomes of it) is its kind's. The holder holds it
 * at a point of its frames, how is the holder's (carry: the frame to show it
 * by); the game puts the thing where that point is every frame. The holder's
 * script lets it go (release): it is free, at the velocity and the moment of
 * the step. False when every slot holds something else.
 */
bool dgx_ge_actor_hold(dgx_ge_actor_t *holder, int point, dgx_ge_actor_t *thing);

/* What a holder holds at a point, NULL nothing (or a frame alone). */
dgx_ge_actor_t *dgx_ge_actor_held(const dgx_ge_actor_t *holder, int point);

/* A thing out of its holder's hand where it is, not thrown (the holder fell, died). */
void dgx_ge_actor_drop(dgx_ge_actor_t *thing);

/* The picture a thing shows: the frame its holder holds it by, else its own. */
int dgx_ge_held_image(const dgx_ge_actor_t *thing);

/* The masks of a thing that are active: its own; in a hand, only those the holder's move has active too. */
uint16_t dgx_ge_held_masks(const dgx_ge_actor_t *thing);

/* The origin of the scene moved by dx, dy points (dgx_ge_scene_shift): the actor and a path it is on go with it, exactly. */
void dgx_ge_actor_shift(dgx_ge_actor_t *actor, int dx, int dy);

typedef enum {
    DGX_GE_ANIM_SIGNAL = 0, /* something for the game: a step touched the floor, the hand let go */
    DGX_GE_ANIM_SOUND  = 1,
    DGX_GE_ANIM_RELEASE = 2, /* let go what was held at a point (the value): actor->released; a thing of its own is free */
    DGX_GE_ANIM_PARAM   = 3, /* a param (the value: its number) has changed by the script (set, add): drunk, the world turns another color */
    DGX_GE_ANIM_TELL    = 4, /* an event (the value) for the one holding this actor (tell holder): the game sends it on */
    DGX_GE_ANIM_SHOOT   = 5, /* a shot fired from a point (the value): actor->shot; the game fires it (dgx_ge_shots_fire) */
    /* a timer of the pack (the value: its name) started, stopped, held, let go, its owner the one saying it (dgx_ge_timers_said) */
    DGX_GE_ANIM_TIMER_START = 6,
    DGX_GE_ANIM_TIMER_STOP  = 7,
    DGX_GE_ANIM_TIMER_HOLD  = 8,
    DGX_GE_ANIM_TIMER_GO    = 9,
    /*
     * The world of the map, the game's to do: a cell (dgx_ge_anim_said(0), a cell of the map as dgx_ge_cells counts
     * them) told an event (the value), its own param given dgx_ge_anim_said(1) (tell cell); a button in a cell
     * pressed as if trodden on (press); what lies in a cell gone (clear)
     */
    DGX_GE_ANIM_CELL  = 10,
    DGX_GE_ANIM_PRESS = 11,
    DGX_GE_ANIM_CLEAR = 12,
    /*
     * an actor of a kind comes where the player is (appear): the value its event, dgx_ge_anim_said 0, 1 where (x, y),
     * 2 its kind (a blob of the pack), 3 facing left; where it lives is the game's
     */
    DGX_GE_ANIM_APPEAR = 13,
    DGX_GE_ANIM_VANISH = 14, /* the actor is gone from the game (vanish): the game takes it away */
    /*
     * a music of the pack (the value: its number, <PREFIX>_MUSIC_<name>; 255: stop) for the game's output
     * (fm_synth_output_music), dgx_ge_anim_said(0) the ms of its fade (0: at once); the music's level by design (the
     * value: percent), dgx_ge_anim_said(0) the ms to reach it (fm_synth_output_music_level)
     */
    DGX_GE_ANIM_MUSIC       = 15,
    DGX_GE_ANIM_MUSIC_LEVEL = 16,
    DGX_GE_ANIM_VAR         = 17, /* a variable of the game (the value: its number) has changed by the script (set, add game_var.<name>; of Tcl ::game(<name>)) */
    /*
     * a tint of the frame (tint): the value its layer, dgx_ge_anim_said 0 the color (RGB888), 1 how much of it (0..255,
     * 0 none); the game's frame takes it (dgx_ge_frame_said)
     */
    DGX_GE_ANIM_TINT = 18,
} dgx_ge_anim_say_t;

/*
 * The numbers of the step being said (tell cell: 0 the cell, 1 the value; press, clear: 0 the cell; appear: x, y,
 * kind, left; music, its level: 0 the ms), worked out as it is made; good only in the say of it, and there to be read
 * before the game steps another actor (dgx_ge_actor_advance, dgx_ge_actor_event): the step of that one may write its own.
 */
int32_t dgx_ge_anim_said(int i);

/*
 * What a script says of sound handed on to the game's output, in its say: a sound played (DGX_GE_ANIM_SOUND), a
 * music played or stopped with its fade (DGX_GE_ANIM_MUSIC), the music's level (DGX_GE_ANIM_MUSIC_LEVEL); false for
 * anything else, which is the game's. A game that leaves out stale sounds plays them itself before it.
 */
bool dgx_ge_anim_said_sound(const fm_synth_output_t *out, dgx_ge_anim_say_t what, uint8_t value);

/*
 * appear ... with <param> = <expression>, ...: in the say of that appear
 * only, the params given to the one appearing, worked out by the one that
 * made it appear at the moment of its step, written into child (its params
 * and those it entered its script with). The game calls it after it has
 * started the child and before the child hears its event. How many were
 * written; 0 outside such a say. A script of Tcl (appear ... -with {<param>
 * <number> ...}) names them as the kind of child does (its param_names): a
 * name it has not, or any for a kind whose names are not known, is passed by,
 * and the log says so once.
 */
int dgx_ge_anim_said_params(dgx_ge_actor_t *child);

/*
 * What a script tells the game, as its step is made. at_ms is the moment of
 * the step: when the actor is moved on over a long time, the steps passed are
 * made at once, and a signal may come later than its moment. A signal that
 * changes the state of the game still counts; a sound long past may be left
 * unplayed.
 */
typedef void (*dgx_ge_anim_say_fn)(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx);

/*
 * The dice of the game: rnd(n) of an expression casts the next of their
 * numbers, 0..n (a step of 214013 x + 2531011 on this seed, the high half of
 * it). The game points it at a seed of its own; NULL: rnd is 0.
 */
extern uint32_t *dgx_ge_dice;

/*
 * game.<name> of an expression: a question to the game, by its number (the
 * names an animation declares with game, in their order), answered by the
 * game's function with its context, at the moment of the step; NULL: 0.
 * who is the actor whose script asks: the one advanced or told, or the one an
 * event reaches from inside another's step (the game's say telling it), each
 * asking of itself. An actor the engine makes for a moment to play a script
 * (a cell's life, a thing lying or in a pocket, a control of a dialog) asks as
 * itself too: its params and kind are there, the pointer is good only while it
 * asks. NULL: no actor asks (an expression of no actor: none the assembler
 * makes asks the game). The game's variables (game_var.<name>, dgx_ge_game.h) are no questions: the engine reads
 * them itself.
 */
typedef float (*dgx_ge_ask_fn)(int what, const dgx_ge_actor_t *who, void *ctx);
extern dgx_ge_ask_fn dgx_ge_expr_ask;
extern void         *dgx_ge_expr_ask_ctx;

/*
 * axis(lx) of an expression: an axis of the pad of this input (dgx_ge_input.h), -1..1, a trigger 0..1, as it is at
 * the moment of the step; the game gives the input of its player once (NULL: every axis 0). key(), fresh(), pressed()
 * read its buttons the same way (NULL: 0); in dgx_ge_actor_control, the input given there.
 */
extern const dgx_ge_input_t *dgx_ge_expr_input;

/*
 * music of an expression: the music the game's output of sounds plays now (fm_synth_output_music_now: its number, -1
 * none), so a script waits for one to end (goto waiting if music >= 0); the game gives its output once (NULL: -1).
 */
extern const fm_synth_output_t *dgx_ge_expr_sound;

/* Put an actor at x, y (pixels) into a script, from now on, its params as they start. */
void dgx_ge_actor_start(dgx_ge_actor_t *actor, const dgx_ge_anim_t *anim, int script, int x, int y, uint32_t now_ms);

/*
 * An event: the matrix says what follows. Returns false when it means
 * nothing in the script the actor is in; a transition at a branch point or at
 * the end waits for it, and a later event takes the place of one waiting.
 * One at once sent from the actor's own say (the game answering what its
 * step tells) is taken at that step's moment, right after the say: the rest
 * of the step is not made. More sent so in one step wait in a queue, in the
 * order sent, and are taken one by one, each in the script the one before led
 * to, where that script would end the step (its frame, its hold), at the same
 * moment: as if the game sent them one by one after the step. One sent while
 * others wait is queued whatever it means where the actor is now (true); what
 * it means is found when its turn comes, in the script the actor is in then
 * (nothing: it is passed by; at a branch point or at the end: it waits as
 * such). The queue holds DGX_GE_ANIM_NOW_EVENTS; one more is refused (false),
 * the log says so once, those queued are still taken. One from before the
 * moment the actor has been moved to takes its motion back to it (the steps
 * made since stay made).
 */
bool dgx_ge_actor_event(dgx_ge_actor_t *actor, int event, uint32_t now_ms, dgx_ge_anim_say_fn say, void *ctx);

/*
 * What is done with a thing of a kind taken (take on <event>: of its animation): into the taker's pockets, as many of
 * its stack as go in (and one drawn into the taker's hand at a point); held in the taker's hand at a point, the thing's
 * actor itself; searched, what it holds shown by the game. The taker told an event, the game a talk to start.
 */
enum { DGX_GE_TAKE_NONE, DGX_GE_TAKE_POCKETS, DGX_GE_TAKE_HAND, DGX_GE_TAKE_SEARCH };
typedef struct {
    uint8_t how;   /* DGX_GE_TAKE_* */
    int16_t point; /* the taker's point: a pocket's thing drawn there (-1 none), held there */
    int16_t event; /* told to the taker, -1 none */
    int32_t talk;  /* a dialog of the pack (its blob) the game starts, -1 none */
} dgx_ge_take_t;

/* What a kind says is done with one of it taken by this event (the event its taker's hit sent it); false: not taken so. */
bool dgx_ge_take_rule(const dgx_ge_anim_t *kind, int event, dgx_ge_take_t *take);

/*
 * The keys rules of the script the actor is in (keys <scripts> of the animation): what the buttons of this input make
 * of it, worked out once a tick, before the actor is moved on to the tick (dgx_ge_actor_advance), as a game looks at
 * its buttons and then steps. Its lines in order, each one whose condition is true doing what it says: an event
 * (dgx_ge_actor_event at now), a use (dgx_ge_input_use of these buttons), a signal (the game's say at now, which may
 * send events itself: they are taken at now, as from the game), a stop (no line after it is looked at). A line reads
 * the actor as it is when it comes: after an event, in the script the event led to. key(), fresh() and pressed() of
 * its expressions read this input; no rules there, nothing is done. Each actor that has buttons has an input of its
 * own: a hero the player's buttons, another what its mind presses, each given by dgx_ge_input_update once a tick. True
 * when an event of its lines was taken.
 *
 * Called from what the actor's own step says, its events wait as those the game sends there (dgx_ge_actor_event).
 *
 * Of a kind of Tcl the rules are a method of its class that its blob names, run to its end by this call: send, key
 * use and signal are the event, the use and the signal, return the stop. It reads the params and the fields and asks the
 * questions; a step, a param or a variable of the game written is an error. An error ends the rules of this tick, told by
 * the error function of the interpreter: the actor and its script go on, what was done before it stays, and the answer is the same:
 * true when an event sent before the error was taken. The steps of Tcl they make in a tick are DGX_GE_TCL_CALL_STEPS at
 * most, those of the methods they call among them, 1024 unless a build says another: past them they end as by an error. The
 * steps of the script an event leads to are not of these. A rehearsal (dgx_ge_actor_rehearse) looks at no rules of keys.
 */
bool dgx_ge_actor_control(dgx_ge_actor_t *actor, dgx_ge_input_t *input, uint32_t now_ms, dgx_ge_anim_say_fn say, void *ctx);

/*
 * The actor as it is at now: what it shows, where it is, how fast it moves.
 * It is worked out through every step from the last time on, however many,
 * for their moves add up and their branch points may change the script; time
 * is never lost. Give it the clock of the game, which stands while the game
 * is paused. A game does not advance an actor from inside that actor's own say
 * (a kind of Tcl then stops with an error); events may be sent to it there
 * (dgx_ge_actor_event).
 */
void dgx_ge_actor_advance(dgx_ge_actor_t *actor, uint32_t now_ms, dgx_ge_anim_say_fn say, void *ctx);

/*
 * A rehearsal: the actor moved on to now, or sent the event, as by dgx_ge_actor_advance and dgx_ge_actor_event, to learn
 * the state its script comes to, not as a step of the game: it says nothing and writes no variable of the game
 * (game_var.<name>). For an actor made again from its record (dgx_ge_object_actor, dgx_ge_pocket_actor) caught up to
 * now, whose script from where it entered it was played once already, and for a model that is no thing of the game. The
 * engine rehearses so itself where a thing of a pocket is made again (taken into a hand, caught up before its event) and
 * for a control of a dialog and the model of a shot. Without a say an actor's steps are still the game's: they write.
 */
void dgx_ge_actor_rehearse(dgx_ge_actor_t *actor, uint32_t now_ms);
bool dgx_ge_actor_rehearse_event(dgx_ge_actor_t *actor, int event, uint32_t now_ms);

/* What the game says of a hit about to be sent: send it, pass it by, or send none more in this look. */
typedef enum {
    DGX_GE_HIT_SEND = 0,
    DGX_GE_HIT_PASS = 1,
    DGX_GE_HIT_STOP = 2,
} dgx_ge_hit_verdict_t;

/*
 * A hit the actor of body by does to the actor of body on, as its script
 * says (dgx_ge_actor_hit). The game may change it (no damage while one cannot
 * be hurt) or judge it: a meeting that ends the round stops the rest.
 */
typedef dgx_ge_hit_verdict_t (*dgx_ge_hit_fn)(int by, dgx_ge_actor_t *actor, int on, dgx_ge_actor_t *other, dgx_ge_hit_t *hit, void *ctx);

/*
 * The hits of the frame: the registry looks at its bodies
 * (dgx_ge_collisions_look), and for every pair of masks of two actors that
 * met each does to the other what its script says, both ways, the lower
 * body's first: the damage off the other's param (dgx_ge_collisions_damage),
 * the event to the other, the recoil to itself, sent at now_ms with say and
 * ctx. The meetings go by their bodies' handles, the lower first, then by
 * their masks. What a hit does is read as it is sent, so an event sent before
 * counts (a sheep that died bites no more). A body removed by what an event
 * did, or given another actor, is not touched afterwards. fn (NULL: send
 * every one) judges each hit, its ctx the same. Bodies that are no actors
 * meet as the look has them and get nothing. How many hits were sent.
 */
int dgx_ge_collisions_hits(struct dgx_ge_collisions *c, uint32_t now_ms, dgx_ge_hit_fn fn, dgx_ge_anim_say_fn say, void *ctx);

/* The value of an expression of the blobs (dgx_ge_anim.py, Expr) for an actor: its params, its pockets (count), now its last step. */
float dgx_ge_actor_eval(const dgx_ge_actor_t *actor, const uint8_t *expr);

/* Where the actor is, in pixels. */
static inline int dgx_ge_actor_x(const dgx_ge_actor_t *actor)
{
    return actor->x >> 8;
}

static inline int dgx_ge_actor_y(const dgx_ge_actor_t *actor)
{
    return actor->y >> 8;
}

/*
 * The way an actor faces (dgx_ge_orient): mirrored by flip, turned by turn. Whatever is said in its axes (x forward,
 * y down of its pictures: a velocity, a path, the picture's offset, a point, a mask, front and back, a sense) is so
 * in the scene; the scene itself (the terrain, tiles, where things are) is not turned.
 */
static inline unsigned dgx_ge_actor_orient(const dgx_ge_actor_t *actor)
{
    return dgx_ge_orient(actor->flip, actor->turn);
}

/* Its turn in degrees clockwise: 0, 90, 180 or 270 (rotation in a script). */
static inline int dgx_ge_actor_rotation(const dgx_ge_actor_t *actor)
{
    return (actor->turn & 3) * 90;
}

/*
 * Turned so, as a script's rotate to: degrees clockwise to the nearest multiple of 90 (a half away from zero: 45 is
 * 90, -45 is 270), any whole number (-90 is 270, 450 is 90). As flip, the actor's own: one begun so (as the game sets
 * entered_flip) sets entered_turn = turn too.
 */
void dgx_ge_actor_set_rotation(dgx_ge_actor_t *actor, int degrees);

/* Where its picture's origin stands, in pixels: its place and the picture's offset (image_dx, image_dy), turned as it faces. */
static inline void dgx_ge_actor_picture_at(const dgx_ge_actor_t *actor, int *x, int *y)
{
    int32_t dx = actor->image_dx, dy = actor->image_dy;
    dgx_ge_orient_apply(dgx_ge_actor_orient(actor), &dx, &dy);
    *x = dgx_ge_actor_x(actor) + dx, *y = dgx_ge_actor_y(actor) + dy;
}

#ifdef __cplusplus
}
#endif
