#pragma once

/*
 * The actors whose steps are being made. Inside the engine only.
 *
 * What an actor says in its step may make the game step others, and one of those may be told to use the storage of an
 * actor anew while the step of that one still goes on. Whoever starts an actor in a place of its own choosing asks this
 * of the one that was there last.
 */
#include <stdbool.h>

#include "dgx_ge_anim.h"

/* Is a step of this actor being made now, by itself or under a step of another its say has led to? */
bool dgx_ge_actor_stepping(const dgx_ge_actor_t *actor);
