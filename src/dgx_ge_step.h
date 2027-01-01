#pragma once

/*
 * The steps of actors, for the sources of the engine only: the actors whose steps are being made, and the ways of steer.
 *
 * What an actor says in its step may make the game step others, and one of those may be told to use the storage of an
 * actor anew while the step of that one still goes on. Whoever starts an actor in a place of its own choosing asks this
 * of the one that was there last.
 */
#include <stdbool.h>

#include "dgx_ge_anim.h"

/*
 * DGX_GE_STEP marks the code that the steps of actors in Tcl run, tick after tick: the machine of the steps, the look for
 * contacts, the rules of keys, the commands of frames, moves, masks, senses and transitions. CONFIG_DGX_GE_TCL_IN_IRAM lays
 * it in IRAM, past the instruction cache: the actors step once a tick, and the drawing between two ticks has pushed their
 * code out of the cache. Not marked is what an actor does now and then: a shot, an actor that appears, a steering. It is a
 * section by itself for every function, so that the linker still drops those a game does
 * not use.
 *
 * The section is named only in a build that has the linker fragment for it (CMakeLists.txt defines DGX_GE_STEP_SECTION);
 * elsewhere the mark is empty.
 */
#ifdef DGX_GE_STEP_SECTION
#define DGX_GE_STEP_STR_(x) #x
#define DGX_GE_STEP_STR(x)  DGX_GE_STEP_STR_(x)
#define DGX_GE_STEP         __attribute__((section(".dgx_ge_step." DGX_GE_STEP_STR(__COUNTER__))))
#else
#define DGX_GE_STEP
#endif

/* Is a step of this actor being made now, by itself or under a step of another its say has led to? */
bool dgx_ge_actor_stepping(const dgx_ge_actor_t *actor);

/* The side (DGX_GE_TOUCH_*) of the scene where what lies ahead (1) or behind (-1) of an actor is, as it faces. */
unsigned dgx_ge_actor_side(const dgx_ge_actor_t *actor, int32_t ahead);

/* The value a param of a kind begins with, by the number of the param, one the kind has. */
int32_t dgx_ge_anim_initial(const dgx_ge_anim_t *kind, int param);

/*
 * The ways of steer; the numbers of each: speed, force (the most the velocity changes at one steer), then seek, flee: dx,
 * dy; arrive: the radius of slowing, dx, dy; pursue, evade: dx, dy, its vx, vy; wander: the spread of the angle, degrees.
 */
enum { STEER_SEEK, STEER_FLEE, STEER_ARRIVE, STEER_PURSUE, STEER_EVADE, STEER_WANDER };
#define STEER_EXPRS 6
