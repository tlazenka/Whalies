/*
 * Orders by words (see orders.h).
 */
#include "orders.h"

/* The picture is as large as it takes for the finger, and he is in its middle: the room is not drawn, so where things are
 * in it is for this file to say. */
enum { WIDE = 1000, MIDDLE = WIDE / 2, FAR = 300, STEP = 30 };

/* No way is longer than this, and nothing else takes as long */
enum { PATIENCE = 4000 };

/* What is under the finger: he himself at first, and then what is meant */
static bool on_him(void *eye, const sn_game *g) { (void)eye; (void)g; return true; }
static bool toy_near(void *eye, const sn_game *g) { (void)eye; (void)g; return true; }

static sn_seen under_finger(void *eye, const sn_game *g)
{
	const sn_order *order = eye;
	sn_seen seen = { .thing = SN_NOBODY };
	(void)g;
	switch (order->what) {
	case SN_GO:
		seen.place = true;
		seen.cx = order->cx;
		seen.cy = order->cy;
		seen.x = 16 * order->cx + 8;
		seen.y = 16 * order->cy + 8;
		break;
	case SN_ONTO: seen.thing = SN_THE_TOY; break;
	case SN_MARK: seen.plant = order->plant; break;
	case SN_CALL: seen.door = true; break;
	default: break;                                    /* to fetch the toy, the finger only has to be near it */
	}
	return seen;
}

static void frame(sn_game *g, sn_order *order, bool finger, int v)
{
	const sn_given given = { .finger = finger, .u = MIDDLE, .v = v, .wide = WIDE, .high = WIDE, .size = 1,
	                         .eye = { on_him, under_finger, toy_near, order } };
	sn_frame(g, &given);
}

void sn_let_be(sn_game *g, int frames)
{
	sn_order none = { SN_NOTHING, 0, 0, 0 };
	sn_rest rest;
	for (int i = 0; i < PATIENCE && (i < frames || !sn_at_rest(g, &rest)) && g->s.stage != SN_WHITE; i++) frame(g, &none, false, 0);
}

bool sn_do(sn_game *g, sn_order order)
{
	/* The mouth is the sign above him, and the one below is to walk. */
	const int way = order.what == SN_FETCH || order.what == SN_CALL ? -1 : 1;
	bool found;
	for (int i = 0; i < PATIENCE && !g->f.ring; i++) frame(g, &order, true, MIDDLE);
	for (int i = 1; i * STEP < FAR && !g->f.option; i++) frame(g, &order, true, MIDDLE + way * i * STEP);
	for (int i = 0; i < PATIENCE && g->f.option && !g->f.have && !g->f.refused && !(i && g->f.aim.what == SN_NOTHING); i++)
		frame(g, &order, true, MIDDLE + way * FAR);
	found = g->f.have;
	frame(g, &order, false, 0);
	sn_let_be(g, 0);
	return found;
}
