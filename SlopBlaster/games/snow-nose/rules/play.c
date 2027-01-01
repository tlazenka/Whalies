/*
 * The game by pad: a pass, the room, the player, his mouth, the toy, marks, the door, and the course of a game
 * (chapters 01 and 03 to 09).
 */
#include "inside.h"

/* ---- sound (01, 5) ---- */

void emit(sn_game *g, int sound)
{
	if (g->sounds_n < SN_SOUNDS) g->sounds[g->sounds_n++] = (uint8_t)sound;
}

/* Asks for a sound: it takes the first free place of four, or else the last. */
static void snd(sn_game *g, int sound)
{
	for (int i = 0; i < 4; i++) {
		if (g->b.snd[i] && i < 3) continue;
		g->b.snd[i] = (uint8_t)sound;
		return;
	}
}

/* Once a pass, before anything else, one request is passed on. */
static void sound_step(sn_game *g)
{
	uint8_t *q = g->b.snd;
	const int n = q[0];
	if (!(q[0] | q[1] | q[2] | q[3])) return;
	q[0] = q[1];
	q[1] = q[2];
	q[2] = q[3];
	q[3] = 0;
	if (!g->l.tried) emit(g, n);
}

/* ---- the room (03) ---- */

int high(const sn_game *g, int cx, int cy)
{
	char c;
	if (cx < 0 || cx >= SN_WIDE || cy < 0 || cy >= SN_HIGH) return WALL;
	c = g->room->map[cy][cx];
	return c == '#' ? WALL : c - '0';
}

int sn_floor_at(const sn_room *room, int cx, int cy)
{
	char c;
	if (cx < 0 || cx >= SN_WIDE || cy < 0 || cy >= SN_HIGH) return 0;
	c = room->map[cy][cx];
	return c == '#' ? 0 : 16 * (c - '0');
}

int floor_at(const sn_game *g, int cx, int cy) { return sn_floor_at(g->room, cx, cy); }

char sn_lies(const sn_room *room, int cx, int cy)
{
	return cx < 0 || cx >= SN_WIDE || cy < 0 || cy >= SN_HIGH ? '#' : room->ground[cy][cx];
}

/* The square that somebody takes up on the ground, all of its edges inside it */
box box_of(int x, int y) { return (box){ x - HALF, x + HALF, y - HALF, y + HALF }; }
static box his(const sn_game *g) { return box_of(g->b.p.x, g->b.p.y); }
static box its(const sn_game *g) { return box_of(g->b.t.x, g->b.t.y); }

bool meet(box a, box b) { return !(a.x0 > b.x1 || a.x1 < b.x0 || a.y0 > b.y1 || a.y1 < b.y0); }

/* The highest floor, not above `limit`, among the cells under a square */
static int floor_under(const sn_game *g, box b, int limit)
{
	int best = 0;
	for (int cy = b.y0 >> 4; cy <= b.y1 >> 4; cy++)
		for (int cx = b.x0 >> 4; cx <= b.x1 >> 4; cx++) {
			const int z = floor_at(g, cx, cy);
			if (best < z && z <= limit) best = z;
		}
	return best;
}

int ground(const sn_game *g) { return floor_at(g, g->b.p.x >> 4, g->b.p.y >> 4); }

/* ---- in the air (04, 1) ---- */

static const uint8_t FALL[17] = { 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 4, 4, 4, 5, 6, 7, 8 };
static const uint8_t RISE[12] = { 4, 4, 3, 3, 3, 2, 2, 2, 2, 1, 1, 1 };

/* How far he could fall: to the floor under him, or to the top of the toy */
static int drop_room(sn_game *g)
{
	sn_player *p = &g->b.p;
	int floor;
	if (p->moved & 0x0F) p->floor = (uint8_t)floor_under(g, his(g), p->z);
	floor = p->floor;
	if (toy_solid(g) && meet(his(g), its(g)) && p->z > g->b.t.z + T_TALL - 1) floor = larger(floor, g->b.t.z + T_TALL);
	return p->z - floor;
}

/* One pass of falling, and how far he fell in it */
static int fall_step(sn_game *g)
{
	sn_player *p = &g->b.p;
	const int was = p->z;
	if (p->z != 0 && !p->jump) {
		int n = smaller(p->fall, 16), d = FALL[n++];
		const int room = drop_room(g);
		if (room <= d) {
			n = 0;
			d = room;
		}
		p->z = (uint16_t)(p->z - d);
		p->fall = (uint8_t)n;
	}
	if (was != p->z) p->act |= SN_FELL;
	return was - p->z;
}

static void jump_step(sn_game *g)
{
	sn_player *p = &g->b.p;
	int n = p->jump;
	if (n == 0) {
		if (g->b.jump_lock || !(g->l.pad & SN_JUMP)) return;
		g->b.jump_lock = SN_JUMP;
		snd(g, SN_SOUND_JUMP);
	}
	p->z = (uint16_t)(p->z + RISE[n < 12 ? n : 11]);
	n++;
	p->jump = (uint8_t)(n < 12 ? n : 0);
}

/* He falls, or lands, or jumps. */
static void airborne(sn_game *g)
{
	int was;
	g->b.jump_lock &= (uint8_t)g->l.pad;
	if (fall_step(g)) return;
	if (g->b.p.pact & SN_FELL) snd(g, SN_SOUND_LAND);
	was = g->b.p.z;
	jump_step(g);
	if (g->b.p.z != was) g->b.p.act |= SN_ROSE;
}

/* ---- walking (04, 2) ---- */

/* The two cells under the leading edge of a step: is one of them too high for him, and which? */
typedef struct { bool wall, past0, past1; } edge;

static edge edge_of(const sn_game *g, int cx0, int cy0, int cx1, int cy1)
{
	const int level = g->b.p.z >> 4, h0 = high(g, cx0, cy0), h1 = high(g, cx1, cy1);
	return (edge){ level < h0 || level < h1, level >= h0, level >= h1 };
}

static edge edge_y(const sn_game *g, int y) { return edge_of(g, (g->b.p.x - HALF) >> 4, y >> 4, (g->b.p.x + HALF) >> 4, y >> 4); }
static edge edge_x(const sn_game *g, int x) { return edge_of(g, x >> 4, (g->b.p.y - HALF) >> 4, x >> 4, (g->b.p.y + HALF) >> 4); }

/* Would the toy be in the way of his box, moved so far? */
static bool bumps(const sn_game *g, int dx, int dy)
{
	const sn_player *p = &g->b.p;
	const sn_toy *t = &g->b.t;
	return toy_solid(g) && meet(box_of(p->x + dx, p->y + dy), its(g)) && !(p->z > t->z + T_TALL - 1 || p->z + P_TALL - 1 < t->z);
}

/* The end of a step, taken or not */
static void walked(sn_game *g, int face, int bit)
{
	g->b.p.face = (uint8_t)face;
	g->b.p.act |= (uint16_t)bit;
	g->b.p.moved |= (uint8_t)bit;
}

/* In the door's columns nobody walks farther north than the middle of the row before it (07, 2). */
static bool at_the_door(const sn_game *g)
{
	const int cx = g->b.p.x >> 4;
	return g->room->door_x0 <= cx && cx <= g->room->door_x1 && g->b.p.y <= 16 * g->room->door_y + 24;
}

static void walk_ne(sn_game *g);
static void walk_se(sn_game *g);
static void walk_sw(sn_game *g);
static void walk_nw(sn_game *g);

static void walk_ne(sn_game *g)
{
	const int st = g->l.step, old = g->b.p.y - HALF;
	edge e = { false, false, false };
	if (at_the_door(g)) {                              /* no farther than the mat */
		g->b.p.face = SN_NE;
		return;
	}
	if ((old & 8) < ((old - st) & 8)) e = edge_y(g, old - st);     /* the edge of his box comes into another cell */
	if (e.wall) {
		g->l.step = 1;
		if (e.past0) { walk_nw(g); return; }
		if (e.past1) { walk_se(g); return; }
	} else if (!bumps(g, 0, -st)) g->b.p.y = (uint16_t)(g->b.p.y - st);
	walked(g, SN_NE, SN_WENT_NE);
}

static void walk_se(sn_game *g)
{
	const int st = g->l.step, old = g->b.p.x + HALF;
	edge e = { false, false, false };
	if (((old + st) & 8) < (old & 8)) e = edge_x(g, old + st);
	if (e.wall) {
		g->l.step = 1;
		if (e.past0) { walk_ne(g); return; }
		if (e.past1) { walk_sw(g); return; }
	} else if (!bumps(g, st, 0)) g->b.p.x = (uint16_t)(g->b.p.x + st);
	walked(g, SN_SE, SN_WENT_SE);
}

static void walk_sw(sn_game *g)
{
	const int st = g->l.step, old = g->b.p.y + HALF;
	edge e = { false, false, false };
	if (((old + st) & 8) < (old & 8)) e = edge_y(g, old + st);
	if (e.wall) {
		g->l.step = 1;
		if (e.past0) { walk_nw(g); return; }
		if (e.past1) { walk_se(g); return; }
	} else if (!bumps(g, 0, st)) g->b.p.y = (uint16_t)(g->b.p.y + st);
	walked(g, SN_SW, SN_WENT_SW);
}

static void walk_nw(sn_game *g)
{
	const int st = g->l.step, old = g->b.p.x - HALF;
	edge e = { false, false, false };
	if ((old & 8) < ((old - st) & 8)) e = edge_x(g, old - st);
	if (e.wall) {
		g->l.step = 1;
		if (e.past0) { walk_ne(g); return; }
		if (e.past1) { walk_sw(g); return; }
	} else if (!bumps(g, -st, 0)) g->b.p.x = (uint16_t)(g->b.p.x - st);
	walked(g, SN_NW, SN_WENT_NW);
}

static void walk_by_pad(sn_game *g)
{
	const bool across = g->b.p.face == SN_SE || g->b.p.face == SN_NW;      /* which of its two ways one direction alone means */
	g->l.step = 2;
	switch (g->l.pad & WAYS) {
	case SN_UP: if (across) walk_nw(g); else walk_ne(g); break;
	case SN_RIGHT: if (across) walk_se(g); else walk_ne(g); break;
	case SN_DOWN: if (across) walk_se(g); else walk_sw(g); break;
	case SN_LEFT: if (across) walk_nw(g); else walk_sw(g); break;
	case SN_UP | SN_LEFT: walk_nw(g); break;
	case SN_DOWN | SN_LEFT: walk_sw(g); break;
	case SN_UP | SN_RIGHT: walk_ne(g); break;
	case SN_DOWN | SN_RIGHT: walk_se(g); break;
	default: break;
	}
}

/* Which picture of his pose it is: the last thing a pass does to him (04, 3). */
static void player_picture(sn_game *g)
{
	sn_player *p = &g->b.p;
	const int was = p->pact, now = p->act;
	p->pact = p->act;
	if (now == 0) p->frame = 0;                        /* he stands */
	else if (now & SN_STROKES) p->frame = (uint8_t)(((now & SN_STROKES) >> 8) - 1);
	else if (now & SN_AIR) {
		p->frame = now & SN_FELL ? 1 : 0;
		p->cyc = 0;
	} else {                                           /* he walks */
		int old;
		if ((was & SN_WENT) != (now & SN_WENT)) p->cyc = 0;
		old = p->cyc;
		p->cyc = (uint8_t)((old + g->l.step) & -g->l.step);
		if (!(old & 7)) p->frame = (p->frame + 1) & 7;
	}
}

/* ---- the mouth (05) ---- */

enum { REACH = 30 };

bool reachable(const sn_game *g)
{
	const int dx = g->b.p.x - g->b.t.x, dy = g->b.p.y - g->b.t.y;
	return !(g->b.t.aboard || g->b.drop || g->b.p.under) && dx * dx + dy * dy <= REACH * REACH && !(g->b.p.act & SN_AIR);
}

/* Is the ground of the cells ahead higher than his feet? */
static bool wall_ahead(sn_game *g)
{
	box b = his(g);
	if (g->b.p.face == SN_NE) {
		b.y0 -= 16;
		b.x1 += 16;
	} else if (g->b.p.face == SN_NW) {
		b.x0 -= 16;
		b.y1 += 16;
	} else {
		b.x1 += 16;
		b.y1 += 16;
	}
	if (floor_under(g, b, 0xFF) <= g->b.p.z) return false;
	snd(g, SN_SOUND_CLANG);
	return true;
}

static void stroke_start(sn_game *g)
{
	g->b.stroke = 1;
	g->b.p.act = (uint16_t)((g->b.p.act & ~SN_STROKES) | 0x0100);
	g->l.pad &= ACTS;
	g->b.act_lock = ACTS;
	snd(g, SN_SOUND_STROKE);
}

static void stroke_on(sn_game *g)
{
	const int n = g->b.stroke + 1;
	int stage = 0x0100;
	bool over = false;
	g->b.stroke = (uint8_t)n;
	if (n >= 5) {
		if (wall_ahead(g)) over = true;
		else {
			stage = n < 10 ? 0x0200 : n < 15 ? 0x0300 : 0x0400;
			over = n >= 20;
		}
	}
	g->b.p.act = (uint16_t)((g->b.p.act & ~SN_STROKES) | stage);
	if (over) {
		g->b.p.act &= (uint16_t)~SN_STROKES;
		g->b.stroke = 0;
	}
	if (!(g->b.p.act & SN_AIR)) g->l.pad &= ACTS;
}

static void buttons(sn_game *g)
{
	g->b.act_lock &= (uint8_t)g->l.pad;
	if (g->b.stroke) stroke_on(g);
	else if (!g->b.act_lock && g->l.pad & ACTS) {      /* pressed afresh */
		if (reachable(g)) {
			g->b.t.aboard = 1;                 /* it is his again */
			g->b.act_lock = (uint8_t)(g->l.pad & ACTS);
			snd(g, SN_SOUND_PICK);
		} else stroke_start(g);
	}
}

/* ---- the toy (06) ---- */

/* Is it something to stand on, and to walk into? */
bool toy_solid(const sn_game *g) { return !g->b.t.aboard && !g->b.t.ghost; }
bool sn_toy_solid(const sn_game *g) { return toy_solid(g); }

/* What he stands on: 1 the toy, 0 nothing but ground */
static int under_of(const sn_game *g)
{
	const sn_player *p = &g->b.p;
	const sn_toy *t = &g->b.t;
	if (t->aboard || t->z + T_TALL != p->z || !meet(his(g), its(g))) return 0;
	return abs(p->x - t->x) == 2 * HALF && abs(p->y - t->y) == 2 * HALF ? 0 : 1;       /* (a single pixel of it under him does not count) */
}

static bool in_current(const sn_game *g, int cx, int cy)
{
	const sn_room *r = g->room;
	if (cy < r->current.row || cx < r->current.end) return false;
	if (cy < r->current.row + r->current.rows) return cx <= r->current.source;
	return cy <= r->current.side_y && cx <= r->current.side_x;
}

static bool drifting(const sn_game *g)
{
	return in_current(g, g->b.t.x >> 4, g->b.t.y >> 4) && g->b.t.x > 16 * g->room->current.end + 8;
}

bool sn_toy_drifts(const sn_game *g) { return !g->b.t.aboard && !g->b.drop && drifting(g); }

static void float_step(sn_game *g)
{
	sn_body *b = &g->b;
	sn_toy *t = &b->t;
	if (b->drop) {
		const int left = --b->drop, n = DROP - left, x = 16 * b->to_x + 8, y = 16 * b->to_y + 8;
		t->x = (uint16_t)((left * b->from_x + n * x) / DROP);
		t->y = (uint16_t)((left * b->from_y + n * y) / DROP);
		t->z = (uint16_t)(left * (b->from_z + 2 * n) / DROP);
		if (left) return;
	} else if (drifting(g)) {
		t->x--;
		t->z = 0;
	}
	/* Only the toy that has stopped bears weight, and it does not become a body inside somebody who wades there. */
	t->ghost = drifting(g) || (b->p.z < T_TALL && meet(his(g), its(g)));
}

static void toy_step(sn_game *g)
{
	sn_body *b = &g->b;
	const int cx = b->p.x >> 4, cy = b->p.y >> 4;
	if (!b->t.aboard) {
		if (b->t.ghost) float_step(g);
		return;
	}
	if (ground(g) == 0) {
		if (b->p.z == 0) b->wet = 1;
		if (b->wet && (b->p.z == 0 || !in_current(g, b->to_x, b->to_y) || !in_current(g, cx, cy))) {
			b->to_x = (uint8_t)cx;
			b->to_y = (uint8_t)cy;
		}
	}
	if (!b->wet || b->p.z != ground(g) || b->p.z == 0 || b->p.act & SN_ROSE) return;
	b->wet = 0;                                        /* he shakes himself, and it flies off */
	b->from_x = b->p.x;
	b->from_y = b->p.y;
	b->from_z = (uint16_t)(b->p.z + 19);
	b->from_face = b->p.face;
	b->drop = DROP;
	b->t.aboard = 0;
	b->t.ghost = 1;
	float_step(g);
}

/* ---- a pass (01, 3) ---- */

static void game_pass(sn_game *g, int pad)
{
	g->b.frames++;
	sound_step(g);
	g->l.pad = pad;
	g->b.p.act = 0;
	airborne(g);
	buttons(g);
	walk_by_pad(g);
	g->b.p.under = (uint8_t)under_of(g);
	toy_step(g);
	player_picture(g);
}

void tried(sn_game *g, int pad)
{
	g->l.tried = true;
	game_pass(g, pad);
	g->l.tried = false;
}

/* ---- marks (07, 1) ---- */

bool is_free(const sn_game *g) { return !(g->b.p.act & SN_AIR) && !g->b.p.jump && !g->b.stroke; }

void begin_mark(sn_game *g, int x, int y)
{
	for (int i = 0; i < SN_PLANTS; i++) {
		const sn_plant *p = &g->room->plants[i];
		if (16 * p->cx + 8 != x || 16 * p->cy + 8 != y || g->s.marks & p->bit) continue;
		g->s.marks |= (uint8_t)p->bit;
		g->s.mark = 1;
		g->s.mark_x = (uint16_t)x;
		g->s.mark_y = (uint16_t)y;
	}
}

static void walked_into_plant(sn_game *g)
{
	const sn_player *p = &g->b.p;
	const int vx = p->x - g->s.was_x, vy = p->y - g->s.was_y;      /* the step that he took in the last pass */
	if ((vx == 0 && vy == 0) || p->under || !is_free(g)) return;
	for (int i = 0; i < SN_PLANTS; i++) {
		const sn_plant *q = &g->room->plants[i];
		const int x = 16 * q->cx + 8, y = 16 * q->cy + 8, z = floor_at(g, q->cx, q->cy), dx = x - p->x, dy = y - p->y;
		const sn_wish there = { SN_MARK, (uint16_t)x, (uint16_t)y, (uint16_t)z };
		if (g->s.marks & q->bit) continue;
		if (g->f.under_way && g->w.wish.what == SN_MARK && same_wish(&g->w.wish, &there)) continue;     /* (he is on his way to that one) */
		if (p->z == z && dx * dx + dy * dy < 16 * 16 && dx * vx + dy * vy > 0) {
			begin_mark(g, x, y);
			return;
		}
	}
}

/* What a mark takes of a tick, before the finger's part of it (12, 3) */
static void mark_stage(sn_game *g)
{
	if (g->s.mark && ++g->s.mark > MARK_FRAMES) g->s.mark = 0;
	if (!g->s.mark && g->s.last_pad & WAYS) walked_into_plant(g);
	g->s.was_x = g->b.p.x;
	g->s.was_y = g->b.p.y;
}

/* ---- what a picture keeps (09) ---- */

enum { SEATED = 642 };

bool sn_in_water(const sn_game *g)
{
	const char c = sn_lies(g->room, g->b.p.x >> 4, g->b.p.y >> 4);
	return c == '~' || c == 'w';
}

static void picture(sn_game *g, int was_x, int was_y, int was_aboard)
{
	sn_course *s = &g->s;
	const sn_player *p = &g->b.p;
	if (p->under || p->z == ground(g)) {               /* he stands */
		const bool wading = !p->under && sn_in_water(g);
		if (wading) s->dried = 0;
		else if (s->wading) s->dried = g->b.frames;        /* he has come out of the water: he shakes */
		s->wading = wading;
	}
	if (s->wading || p->act || p->x != was_x || p->y != was_y) s->handled = 1;
	s->idle = s->handled ? 0 : (uint16_t)smaller((int)(g->b.frames - BORN), SEATED);
	if (!g->b.t.aboard) s->fetched = 0;
	else if (!was_aboard) s->fetched = g->b.frames;    /* he has just taken it up */
}

/* ---- the course of a game (08) ---- */

enum { DOOR_FRAMES = 327, CROSSING_FRAMES = 630, VISITOR_FRAMES = 151, CLOSING_FRAMES = 82 };

static void begin(sn_game *g)
{
	const uint16_t games = (uint16_t)(g->s.games + 1);
	int cx = g->room->start_x, cy = g->room->start_y, face = SN_NE;
	memset(&g->s, 0, sizeof g->s);
	memset(&g->b, 0, sizeof g->b);
	memset(&g->f, 0, sizeof g->f);
	memset(&g->w, 0, sizeof g->w);
	memset(&g->y, 0, sizeof g->y);
	no_search(g);
	g->s.games = games;
	if (games == 1 && g->k.what == SN_A_PLACE) {       /* a run begins where the run before it was kept (16) */
		cx = g->k.cx;
		cy = g->k.cy;
		face = g->k.face;
	}
	g->b.p.x = (uint16_t)(16 * cx + 8);
	g->b.p.y = (uint16_t)(16 * cy + 8);
	g->b.p.z = (uint16_t)floor_at(g, cx, cy);
	g->b.p.floor = (uint8_t)g->b.p.z;
	g->b.p.face = (uint8_t)face;
	g->b.t.aboard = 1;
	g->f.seen = 1;                                     /* (as if a finger had been there before) */
	g->k.here = 0;                                     /* (this game has not been kept yet) */
	for (int i = 0; i < BORN; i++) tried(g, 0);        /* the picture comes out of the dark: so long he is left alone */
	picture(g, g->b.p.x, g->b.p.y, 1);
}

/* No pad can be pressed both ways at once: two opposite directions are none. */
static int one_way(int pad)
{
	if ((pad & (SN_UP | SN_DOWN)) == (SN_UP | SN_DOWN)) pad &= ~(SN_UP | SN_DOWN);
	if ((pad & (SN_LEFT | SN_RIGHT)) == (SN_LEFT | SN_RIGHT)) pad &= ~(SN_LEFT | SN_RIGHT);
	return pad;
}

/* A sixtieth of a second of play */
static void tick(sn_game *g, int pad)
{
	const int x = g->b.p.x, y = g->b.p.y, aboard = g->b.t.aboard;
	pad = one_way(pad) & ~SN_START;
	if (sn_locked(g)) pad = 0;
	if (pad) g->s.handled = 1;
	mark_stage(g);
	pad = finger_stage(g, g->s.mark ? 0 : pad);        /* (he does not listen while he makes a mark) */
	g->s.last_pad = (uint8_t)pad;
	if (pad & SN_ACT && at_mat(g, false)) g->s.called = 1;
	if (!g->s.called) {                                /* (after a call no pass is made, in this frame or after it) */
		game_pass(g, pad);
		keep_place(g);
	}
	picture(g, x, y, aboard);
}

/* A frame of what is shown after the call */
static void stage_goes_on(sn_game *g)
{
	sn_course *s = &g->s;
	const int stage = s->stage;
	s->stage_t++;
	if (stage == SN_DOOR && s->stage_t == DOOR_FRAMES) s->stage = s->followed ? SN_CROSSING : SN_CLOSING;
	else if (stage == SN_CROSSING && s->stage_t == CROSSING_FRAMES) s->stage = SN_VISITOR;
	else if (stage == SN_VISITOR && s->stage_t == VISITOR_FRAMES) s->stage = SN_CLOSING;
	else if (stage == SN_CLOSING && s->stage_t == CLOSING_FRAMES) s->stage = SN_WHITE;
	if (s->stage != stage && s->stage != SN_WHITE) s->stage_t = 0;
	if (s->stage == SN_CLOSING && s->stage_t == 0) keep_home(g);
}

void sn_frame(sn_game *g, const sn_given *given)
{
	const sn_glass *glass = &given->glass;
	const bool held = g->m.active;
	int what;
	g->sounds_n = 0;
	g->l.given = given;
	what = time_stage(g, glass);
	if (what != GOES_ON) {
		time_held(g, what, held, glass->full);
		return;
	}
	if (g->s.stage == SN_WHITE) {
		if (!given->press && !glass->fresh) return;
		no_time(g);                                /* (the history is that game's, and goes with it) */
		begin(g);
	}
	g->s.age++;
	if (g->s.stage == SN_PLAY) {
		tick(g, given->pad);
		if (g->s.called) {
			g->s.stage = SN_DOOR;
			g->s.stage_t = 0;
			g->s.followed = (g->s.marks & 3) != 3;
		}
	} else stage_goes_on(g);
	reached(g);
	keep_moment(g, 1.0 / 60, glass->full);
}

bool sn_start(sn_game *g, const sn_room *room, const sn_keeps *kept)
{
	memset(g, 0, sizeof *g);
	g->room = room;
	g->l.step = 2;
	g->d = new_search();
	if (!g->d) return false;
	if (kept) {
		g->k.what = kept->what;
		g->k.cx = kept->cx;
		g->k.cy = kept->cy;
		g->k.face = kept->face;
		g->k.reached = kept->reached;
	}
	begin(g);
	return true;
}

void sn_end(sn_game *g)
{
	no_time(g);
	end_search(g->d);
	g->d = NULL;
}

bool sn_copy(sn_game *to, const sn_game *from)
{
	*to = *from;
	to->l.given = NULL;
	to->d = copy_of_search(from->d);
	if (to->d && copy_time(&to->m, &from->m)) return true;
	end_search(to->d);
	to->d = NULL;
	memset(&to->m, 0, sizeof to->m);
	return false;
}
