/*
 * The unit WHALEY: what a script can do with the whale, and ask about it. scripts/WHALEY.PAS is what a script has of it, and this is what the game
 * does for that.
 *
 *     static const demandada_world world = { .name = "whaley", .unit = whaley_pas, .things = whaley_unit, .writes = writes };
 *
 * Such a script is begun with a whale (Ada/engine/whale.h), or with something that has one at its beginning.
 */
#ifndef DEMANDADA_WHALEY_UNIT_H
#define DEMANDADA_WHALEY_UNIT_H

#include "script.h"
#include "whale.h"

extern const demandada_thing whaley_unit[];

#endif
