/*
 * A game while nothing goes on: he stands, the toy is on his back or lies still, and no mark is being made.  Then a few
 * numbers are all that it takes to go on from there, so somebody who plays in turns can keep these and nothing else.
 *
 * The kit has nothing like it.  What it has of a run that begins where another one was kept (16) is the cell alone.
 */
#include "inside.h"

bool sn_at_rest(const sn_game *g, sn_rest *rest)
{
	const sn_body *b = &g->b;
	*rest = (sn_rest){ .x = b->p.x, .y = b->p.y, .z = b->p.z, .face = b->p.face, .wet = b->wet, .aboard = b->t.aboard, .marks = g->s.marks };
	if (!b->t.aboard) {
		rest->toy_x = b->t.x;
		rest->toy_y = b->t.y;
	}
	return g->s.stage == SN_PLAY && !g->s.mark && !g->m.active && is_free(g) && !(b->p.act & SN_WENT) && !b->drop && !sn_toy_drifts(g)
	       && !g->f.down && !g->f.sought && !g->f.under_way && (b->t.aboard || b->t.z == 0);
}

bool sn_start_at(sn_game *g, const sn_room *room, const sn_rest *rest)
{
	sn_body *b = &g->b;
	if (!sn_start(g, room, NULL)) return false;
	b->p.x = (uint16_t)rest->x;
	b->p.y = (uint16_t)rest->y;
	b->p.z = (uint16_t)rest->z;
	b->p.floor = (uint8_t)rest->z;
	b->p.face = (uint8_t)rest->face;
	b->t.aboard = (uint8_t)rest->aboard;
	b->t.x = (uint16_t)rest->toy_x;
	b->t.y = (uint16_t)rest->toy_y;
	b->t.z = 0;
	b->t.ghost = !rest->aboard && (sn_toy_drifts(g) || (rest->z < T_TALL && meet(box_of(rest->x, rest->y), box_of(rest->toy_x, rest->toy_y))));
	b->wet = (uint8_t)rest->wet;
	b->to_x = (uint8_t)(rest->x >> 4);
	b->to_y = (uint8_t)(rest->y >> 4);
	g->s.marks = (uint8_t)rest->marks;
	g->s.was_x = b->p.x;
	g->s.was_y = b->p.y;
	tried(g, 0);
	return true;
}
