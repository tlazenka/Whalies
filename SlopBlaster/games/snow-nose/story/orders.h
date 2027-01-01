/*
 * Orders by words.  The kit has them by a finger: it is held on him until a ring comes out, goes over one of the ring's
 * signs to what is meant, and is lifted.  Here a program moves that finger, so that an order by words is one of the kit's
 * own, with its search for a way and all that follows from it.
 */
#ifndef SNOW_NOSE_ORDERS_H
#define SNOW_NOSE_ORDERS_H

#include "../rules/rules.h"

/* `what` is SN_GO, to the middle of the cell cx, cy; SN_ONTO, the toy; SN_FETCH, the toy; SN_MARK, the plant with this number
 * in the room, from 1 on; or SN_CALL, at the door.  Goes on until he has done it and everything lies still again, or until
 * the game is over if he has called.  False if there is no way, or nothing to do. */
typedef struct { int what, cx, cy, plant; } sn_order;
bool sn_do(sn_game *g, sn_order order);

/* So many frames in which nobody does anything, and then until everything lies still */
void sn_let_be(sn_game *g, int frames);

#endif
