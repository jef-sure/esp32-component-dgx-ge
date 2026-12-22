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

/* Is a step of this actor being made now, by itself or under a step of another its say has led to? */
bool dgx_ge_actor_stepping(const dgx_ge_actor_t *actor);

/* The value a param of a kind begins with, of either language, by the number of the param, one the kind has. */
int32_t dgx_ge_anim_initial(const dgx_ge_anim_t *kind, int param);

/*
 * The ways of steer; the numbers of each: speed, force (the most the velocity changes at one steer), then seek, flee: dx,
 * dy; arrive: the radius of slowing, dx, dy; pursue, evade: dx, dy, its vx, vy; wander: the spread of the angle, degrees.
 */
enum { STEER_SEEK, STEER_FLEE, STEER_ARRIVE, STEER_PURSUE, STEER_EVADE, STEER_WANDER };
#define STEER_EXPRS 6
