/*
 * The finger on the picture: its ring of commands, what a command means on what the finger is on, and orders
 * (chapters 12 and 13).
 */
#include "inside.h"

enum { RING_RADIUS = 78, RING_SIGN = 38, RING_BAND = 24, RING_CROSS = 30 };    /* for a ring of size 1, in pixels of the picture */
enum { HOLD = 12, SLOP = 36, NEAR_HIM = 170 };
enum { SEEN = 9, ASTRAY = 8, PATIENCE = 900, AHEAD_BY = 8 };

static const sn_wish NOTHING = { SN_NOTHING, 0, 0, 0 };

/* How long a line is that goes so far along both axes: a single */
float hyp(double a, double b) { return (float)sqrt(a * a + b * b); }

bool sn_locked(const sn_game *g) { return g->f.down && g->f.ring && g->f.option && g->f.press == SN_ON_HIM; }

static void no_aim(sn_game *g)
{
	g->f.aim = NOTHING;
	g->f.lit = 0;
}

void dismiss(sn_game *g)
{
	g->f.ring = 0;
	g->f.option = SN_NO_OPTION;
	no_aim(g);
	g->f.have = g->f.refused = 0;
}

static void forget(sn_game *g)
{
	g->f.sought = g->f.under_way = g->f.have = g->f.refused = 0;
	no_aim(g);
}

/* ---- what is meant (12, 6) ---- */

static bool is_nothing(const sn_wish *w) { return !w->what && !w->x && !w->y && !w->z; }

bool same_wish(const sn_wish *a, const sn_wish *b)
{
	if (a->what != b->what) return false;
	if (a->what == SN_NOTHING || a->what == SN_ONTO || a->what == SN_FETCH) return true;
	return a->x >> 4 == b->x >> 4 && a->y >> 4 == b->y >> 4 && abs(a->x - b->x) < 4 && abs(a->y - b->y) < 4 && a->z == b->z;
}

static sn_wish wish_of(int what, int x, int y, int z) { return (sn_wish){ (uint8_t)what, (uint16_t)x, (uint16_t)y, (uint16_t)z }; }

/* The place before the door: the middle of the north-west side of its cell */
sn_wish mat_of(const sn_game *g, int what)
{
	const int cx = g->room->door_x0 + 1, cy = g->room->door_y + 1;
	return wish_of(what, 16 * cx, 16 * cy + 8, floor_at(g, cx, cy));
}

static int within(int v, int low, int most) { return v < low ? low : v > most ? most : v; }

/* A place in a cell at which he could stand: not so near to a wall or a step that he would be in it */
static sn_wish settled(const sn_game *g, int cx, int cy, int x, int y)
{
	const int z = high(g, cx, cy);
	x = within(x, 16 * cx + 2, 16 * cx + 14);
	y = within(y, 16 * cy + 2, 16 * cy + 14);
	if (z != WALL) {
		if (high(g, cx - 1, cy) > z) x = larger(x, 16 * cx + 8);
		if (high(g, cx + 1, cy) > z) x = smaller(x, 16 * cx + 8);
		if (high(g, cx, cy - 1) > z) y = larger(y, 16 * cy + 8);
		if (high(g, cx, cy + 1) > z) y = smaller(y, 16 * cy + 8);
	}
	return wish_of(SN_GO, x, y, floor_at(g, cx, cy));
}

/* A command has been chosen, and the finger is there: what would be done if it were lifted now? */
static sn_wish chosen(sn_game *g)
{
	const sn_eye *eye = &g->l.given->eye;
	const sn_room *r = g->room;
	const sn_toy *t = &g->b.t;
	const sn_player *p = &g->b.p;
	const sn_seen e = eye->under_finger(eye->eye, g);
	const sn_wish fetch = wish_of(SN_FETCH, t->x, t->y, t->z);
	const sn_plant *plant = e.plant > 0 && e.plant <= SN_PLANTS ? &r->plants[e.plant - 1] : NULL;
	if (g->f.option == SN_WALK) {
		if (plant) return wish_of(SN_MARK, 16 * plant->cx + 8, 16 * plant->cy + 8, floor_at(g, plant->cx, plant->cy));
		if (e.thing == SN_THE_TOY && toy_solid(g)) return wish_of(SN_ONTO, t->x, t->y, t->z);
		if (e.door || e.out) return mat_of(g, SN_GO);
		return e.place ? settled(g, e.cx, e.cy, e.x, e.y) : NOTHING;
	}
	/* The mouth */
	if (t->aboard) {
		const bool beside = plant ? (plant->bit & 3) != 0
		                    : e.place && !e.wall && r->door_x0 - 2 <= e.cx && e.cx <= r->door_x1 + 2 && r->door_y <= e.cy && e.cy <= r->door_y + 1;
		return e.door || beside ? mat_of(g, SN_CALL) : NOTHING;
	}
	if (g->f.on_sign) {                                /* not aimed at anything yet: whatever is next to him */
		const bool near = abs(t->x - p->x) + abs(t->y - p->y) + 2 * abs(t->z - p->z) < NEAR_HIM;
		return reachable(g) || near ? fetch : NOTHING;
	}
	return eye->toy_near(eye->eye, g) ? fetch : NOTHING;
}

/* ---- aiming, and orders (13) ---- */

/* A share of the search for what is wished; and is what was found still true? */
static void seek(sn_game *g, sn_wish wish)
{
	sn_finger *f = &g->f;
	sn_way *y = &g->y;
	if (f->have && y->pads[y->at] == g->s.last_pad && y->at < y->n - 1) y->at++;       /* (the way begins with what he has done meanwhile) */
	if (is_nothing(&wish) || !same_wish(&wish, f->have ? &y->wish : &f->aim)) {
		f->have = f->refused = 0;
		f->lit = f->denied = 0;
	}
	f->aim = wish;
	if (f->have && !holds(g, y, false)) f->have = 0;   /* it is played through once more */
	if (!f->have && !is_nothing(&wish)) {
		f->answer = (uint8_t)search(g, wish, SHARE, y);
		f->have = f->answer == SN_FOUND;
		f->refused = f->answer == SN_NO || (f->refused && !f->have);
	}
	if (f->down) f->denied = f->refused ? (uint16_t)(f->denied + 1) : 0;
	if (f->have && f->down) {
		f->lit++;
		f->lit_end = y->end;
	}
}

/* There is a way, but it would end somewhere else than the light has shown. */
static bool not_meant(const sn_game *g)
{
	const sn_place *a = &g->y.end, *b = &g->f.lit_end;
	return g->f.have && g->f.bound && (abs(a->x - b->x) > ASTRAY || abs(a->y - b->y) > ASTRAY || abs(a->z - b->z) > ASTRAY);
}

static void set_out(sn_game *g)
{
	g->w = g->y;                                       /* the way that is known is the way that he is on */
	g->f.under_way = 1;
	g->f.cut = g->f.sought = g->f.have = 0;
}

static void look_for(sn_game *g, sn_wish wish, uint32_t fine)
{
	g->f.order = wish;
	g->f.sought = 1;
	g->f.fine = fine;
	g->f.tries = g->f.since = 0;
}

static void refuse(sn_game *g)
{
	g->f.sought = g->f.have = 0;
	if (g->f.option != SN_MOUTH) emit(g, SN_SOUND_REFUSED);
}

/* The finger is lifted, and this is what it meant. */
static void order(sn_game *g, sn_wish wish)
{
	sn_finger *f = &g->f;
	f->sought = 0;
	if (is_nothing(&wish)) {
		if (f->option == SN_MOUTH) refuse(g);
		return;
	}
	f->bound = wish.what == SN_GO && f->lit >= SEEN;   /* what the light has shown, or nothing */
	if ((!f->have && f->refused) || not_meant(g)) {
		refuse(g);
		return;
	}
	if (f->have) set_out(g);
	else look_for(g, wish, f->lit >= SEEN ? 0x20 : 0x60);
}

/* Nobody presses on him: what has been ordered goes on. */
static void go_on_with_it(sn_game *g)
{
	sn_finger *f = &g->f;
	if (!f->sought || f->under_way) return;
	seek(g, f->order);
	if (not_meant(g)) refuse(g);
	else if (f->have) set_out(g);
	else if (f->answer == SN_NO) {
		f->tries++;
		refuse(g);
	} else if (++f->since > PATIENCE) refuse(g);
	else look_about_counts(g);
}

/* Something else is wanted of him: he comes to a stand where he next can.  False if he cannot just now. */
static bool prepare(sn_game *g)
{
	sn_finger *f = &g->f;
	sn_way *w = &g->w;
	g->s.handled = 1;
	if (f->under_way) {
		const sn_body game = g->b;
		int n = 0;
		bool stands;
		while ((n < AHEAD_BY || !is_free(g)) && n < w->n - w->at && n < 250) tried(g, w->pads[w->at + n++]);
		stands = is_free(g);
		g->b = game;
		if (!stands) return false;
		w->n = (uint16_t)(w->at + n);
		f->cut = 1;
		search_from(g, w->pads + w->at, n);        /* what is sought next begins where he will stand then */
	}
	f->sought = f->have = f->refused = 0;
	no_aim(g);
	return true;
}

/* ---- arrival (13, 7) ---- */

bool at_door(const sn_game *g)
{
	const int cx = g->b.p.x >> 4;
	return g->room->door_x0 <= cx && cx <= g->room->door_x1 && g->b.p.y >> 4 == g->room->door_y;
}

bool at_mat(const sn_game *g, bool exact)
{
	const sn_wish mat = mat_of(g, SN_CALL);
	const sn_player *p = &g->b.p;
	const int dx = abs(p->x - mat.x), dy = p->y - mat.y;
	if (!is_free(g) || p->under || p->z != mat.z || p->face != SN_NE || !g->b.t.aboard) return false;
	return exact ? dx <= 3 && abs(dy) <= 3 : dx <= 16 && -16 <= dy && dy <= 14;
}

/* Does he stand beside that plant, a cell from it, with his side to it? */
bool beside_plant(const sn_game *g, const sn_wish *wish)
{
	const sn_player *p = &g->b.p;
	const bool along = !(p->face == SN_NE || p->face == SN_SW);    /* he looks along x */
	return is_free(g) && !p->under && p->z == wish->z && ground(g) == wish->z && !at_door(g)
	       && abs(abs(p->x - wish->x) - (along ? 0 : 16)) <= 3 && abs(abs(p->y - wish->y) - (along ? 16 : 0)) <= 3;
}

/* The last pad of the way has been given. */
static void arrived(sn_game *g)
{
	const sn_wish wish = g->w.wish;
	g->f.under_way = 0;
	if (g->f.cut) return;                              /* (what is sought is still sought) */
	if (wish.what == SN_CALL && at_mat(g, true)) g->s.called = 1;
	if (wish.what == SN_MARK && beside_plant(g, &wish)) begin_mark(g, wish.x, wish.y);
}

/* ---- the ring (12, 5) ---- */

/* On which of its signs, or over which side of its line, the finger has chosen; (x, y) is where it is from the middle */
static int option_of(const sn_game *g, int was_u, int was_v, bool lifted, float x, float y, float far, float radius, float line, float size)
{
	const sn_finger *f = &g->f;
	float ax, ay, cx = 0, cy = 0;
	if (!lifted && hyp(x, single(fabs((double)y) - radius)) <= single(RING_SIGN * (double)size)) return y < 0 ? SN_MOUTH : SN_WALK;
	if (far < line) return SN_NO_OPTION;
	ax = single(was_u - (double)f->ring_x);            /* over the line: where has it crossed it? */
	ay = single(was_v - (double)f->ring_y);
	for (int i = 0; i < 17; i++) {
		cx = single(ax + (double)single((double)single((double)x - ax) * (i / 16.0)));
		cy = single(ay + (double)single((double)single((double)y - ay) * (i / 16.0)));
		if (hyp(cx, cy) >= line) break;
	}
	if (fabs((double)cx) > fabs((double)cy)) return cx < 0 ? SN_LANGUAGE : SN_CLOCK;
	return cy < 0 ? SN_MOUTH : SN_WALK;
}

/* So far is a place from where the ring would be whole in the picture, along one axis. */
static float pushed(int from, float room, int most)
{
	const float end = single((double)most - room);
	if ((float)from < room) return single((double)room - from);
	if ((float)from > end) return single((double)end - from);
	return 0;
}

/* The finger is on him: the ring comes out, a command is chosen of it, and what it is aimed at is sought. */
static void ring_stage(sn_game *g, int was_u, int was_v, bool lifted)
{
	sn_finger *f = &g->f;
	const sn_given *given = g->l.given;
	const float size = given->size;
	const float radius = single(RING_RADIUS * (double)size), line = single((double)radius - single(RING_BAND * (double)size));
	const float cross = single(RING_CROSS * (double)size);
	float x, y, far;
	int option;
	sn_wish wish;
	if (!f->ring) {
		float room, most, dx, dy, off, part;
		if (f->held < HOLD && hyp(f->x - f->from_x, f->y - f->from_y) <= single(SLOP * (double)size)) return;
		if (lifted || !prepare(g)) return;         /* whatever he is about, he comes to a stand */
		/* It comes out round where the finger came down, but not over the edge of the picture; only never so far from
		 * the finger that the finger would be at its line. */
		room = single((double)radius + single((RING_SIGN + 12) * (double)size));
		most = single((double)line * 0.6f);
		dx = pushed(f->from_x, room, given->wide);
		dy = pushed(f->from_y, room, given->high);
		off = hyp(dx, dy);
		part = off > most ? single((double)most / off) : 1.0f;
		f->ring = 1;
		f->option = SN_NO_OPTION;
		f->cross = 0;
		f->ring_x = single(f->from_x + (double)single((double)dx * part));
		f->ring_y = single(f->from_y + (double)single((double)dy * part));
		emit(g, SN_SOUND_RING);
	}
	x = single(f->x - (double)f->ring_x);
	y = single(f->y - (double)f->ring_y);
	far = hyp(x, y);
	option = f->option ? f->option : option_of(g, was_u, was_v, lifted, x, y, far, radius, line, size);
	if (option != f->option) {
		f->option = (uint8_t)option;
		f->on_sign = 1;
		emit(g, SN_SOUND_CHOSEN);
	}
	if (f->option == SN_CLOCK || f->option == SN_LANGUAGE) {
		f->cross = far < cross;
		no_aim(g);
		return;
	}
	if (f->option && f->on_sign) {                     /* has the finger left the sign? */
		const float sign = single((double)f->ring_y + (f->option == SN_MOUTH ? -radius : radius));
		f->on_sign = hyp(single(f->x - (double)f->ring_x), single(f->y - (double)sign)) < single((RING_SIGN + 9) * (double)size);
	}
	f->cross = f->option && far < cross;
	wish = f->aim;                                     /* (lifted, it means what it meant a tick ago) */
	if (!lifted) wish = f->option && !f->cross ? chosen(g) : NOTHING;
	seek(g, wish);
}

/* ---- the finger's stage (12, 3) ---- */

/* The finger's part of a tick, and the pad that it gives */
static int in_room(sn_game *g, int was_u, int was_v, bool fresh, bool lifted)
{
	sn_finger *f = &g->f;
	sn_way *w = &g->w;
	if (g->s.mark) {
		if (f->down) f->press = SN_LOST;
		return 0;
	}
	if (f->under_way && w->at >= w->n) arrived(g);
	if (f->under_way && (w->steps[w->at].x != g->b.p.x || w->steps[w->at].y != g->b.p.y || w->steps[w->at].z != g->b.p.z)) {
		f->under_way = 0;                          /* somebody else has had a hand in the game: it is sought anew */
		if (!f->cut) look_for(g, w->wish, 1u << 20);
	}
	if (fresh) {                                       /* the eye is asked; a mark that has just begun counts more */
		const sn_eye *eye = &g->l.given->eye;
		f->press = eye->on_him(eye->eye, g) && !g->s.mark ? SN_ON_HIM : SN_ELSEWHERE;
	}
	if (f->press == SN_ON_HIM) ring_stage(g, was_u, was_v, lifted);
	if (lifted) {
		if (f->press == SN_ON_HIM && f->ring && f->option == SN_LANGUAGE) dismiss(g);
		else if (f->press == SN_ON_HIM && f->ring && f->option && f->option != SN_CLOCK && !f->cross) order(g, f->aim);
	} else if (f->press != SN_ON_HIM) go_on_with_it(g);
	if (!g->s.mark && f->seen && !f->under_way && !f->sought) look_about_counts(g);
	return f->under_way ? w->pads[w->at++] : 0;        /* the next pad of his way */
}

/* From the pad that is held, and the finger, to the pad that the rules get */
int finger_stage(sn_game *g, int pad)
{
	sn_finger *f = &g->f;
	const bool down = g->l.given->finger, fresh = down && !f->down, lifted = f->down && !down;
	int was_u = f->x, was_v = f->y;                    /* where the finger was a tick ago */
	f->down = down;
	if (down) {
		f->x = (int16_t)g->l.given->u;
		f->y = (int16_t)g->l.given->v;
		f->seen = 1;
	}
	if (fresh) {
		f->from_x = f->x;
		f->from_y = f->y;
		was_u = f->x;
		was_v = f->y;
		f->held = 0;
		f->press = SN_LOST;                        /* (unless he listens: below) */
	} else if (down && f->held < 10000) f->held++;
	if (pad) {                                         /* somebody plays with keys: then they are all that counts */
		forget(g);
		f->seen = 0;
		f->press = down ? SN_LOST : SN_NO_PRESS;
	} else pad = in_room(g, was_u, was_v, fresh, lifted);
	if (f->press != SN_ON_HIM || lifted) f->ring = 0;  /* the ring goes when the finger does */
	if (lifted) {
		f->press = SN_NO_PRESS;
		if (!f->sought) {
			no_aim(g);
			f->have = 0;
		}
	}
	return pad;
}
