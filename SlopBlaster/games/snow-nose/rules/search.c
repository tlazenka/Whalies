/*
 * The search for a way (chapter 14): the pads that lead to what is wished for are found by trying them, on copies of
 * the game.  In every tick a share of that is done, and how far it has got is part of the game.
 */
#include "inside.h"

enum { PLACES = 2800, LONG = 200000, PARTS = 6, NOWHERE = -1 };
enum { FAR_AWAY = 1000000 };
enum { SEEN_SIZE = 8192 };                         /* of the table of what has been found: a power of two */
#define DONE 1e9f

static const uint8_t WAY_PAD[4] = { SN_UP | SN_RIGHT, SN_DOWN | SN_RIGHT, SN_DOWN | SN_LEFT, SN_UP | SN_LEFT };
static const int AHEAD_X[4] = { 0, 1, 0, -1 }, AHEAD_Y[4] = { -1, 0, 1, 0 };

/* Pads, as parts: one pad for so many passes each */
typedef struct { uint8_t n; struct { uint8_t pad, n; } part[PARTS]; } move;

/* Somewhere he can be, and stand: the game as it is there, and how he comes there */
typedef struct {
	sn_body game;
	move way_there;
	int16_t origin;
	uint8_t way;
	int32_t cost;
	double far;
	float rank;
} place;

/* What has been found out from one beginning.  The copies of a game have it together until one of them seeks on. */
typedef struct {
	int had_by;                                /* so many of them have it */
	sn_body root;                              /* the game from which the search begins */
	int toy_x, toy_y;                          /* and where the toy lies in it */
	int top[SN_HIGH][SN_WIDE];                 /* how high one stands in every cell, or -1 */
	int dist[SN_HIGH][SN_WIDE];                /* how far it is from there to where the wish is done */
	int16_t seen[SEEN_SIZE];                   /* the number of a place and 1, by where it is */
	place places[PLACES];
} finds;

struct sn_search {
	uint32_t spent, since, begun, most;
	int looked, left, best, nearest, best_cost;
	float miss;
	bool mapped;
	sn_wish wish;
	move tail;                                 /* what does the wish at the best place */
	uint8_t before[250];
	int before_n;
	int n;                                     /* so many places have been found */
	finds *found;                              /* NULL before the first search */
};

/* ---- what has been found ---- */

sn_search *new_search(void) { return calloc(1, sizeof(sn_search)); }

static void let_go(finds *f)
{
	if (f && !--f->had_by) free(f);
}

void end_search(sn_search *d)
{
	if (d) let_go(d->found);
	free(d);
}

sn_search *copy_of_search(const sn_search *from)
{
	sn_search *to = malloc(sizeof *to);
	if (!to) return NULL;
	*to = *from;
	if (to->found) to->found->had_by++;
	return to;
}

void no_search(sn_game *g)
{
	let_go(g->d->found);
	memset(g->d, 0, sizeof *g->d);
}

/* What has been found is this game's own from now on, so that it can go on with it.  False if there is no memory. */
static bool own(sn_search *d)
{
	finds *mine;
	if (d->found && d->found->had_by == 1) return true;
	mine = malloc(sizeof *mine);
	if (!mine) return false;
	if (d->found) {
		memcpy(mine, d->found, offsetof(finds, places) + (size_t)d->n * sizeof mine->places[0]);
		let_go(d->found);
	}
	mine->had_by = 1;
	d->found = mine;
	return true;
}

sn_sought sn_search_numbers(const sn_game *g)
{
	const sn_search *d = g->d;
	sn_sought s = {
		.n = (uint16_t)d->n, .looked = (uint16_t)d->looked, .spent = d->spent, .since = d->since, .most = d->most,
		.mapped = d->mapped, .wish = d->wish, .begun = d->begun, .before = (uint16_t)d->before_n
	};
	if (d->n) {
		s.best = (uint16_t)(d->best + 1);
		s.nearest = (uint16_t)(d->nearest + 1);
	}
	return s;
}

void look_about_counts(sn_game *g)
{
	if (is_free(g)) g->d->spent += MOMENT;
}

/* ---- trying (14, 2) ---- */

static void play(sn_game *g, int pad)
{
	tried(g, pad);
	g->d->spent++;
}

static bool stands(const sn_game *g) { return !(g->b.p.act & SN_AIR) && !g->b.p.jump; }

/* Is there anything under his feet?  (He falls only a pass after he has left it.) */
static bool held_up(const sn_game *g)
{
	const sn_player *p = &g->b.p;
	const sn_toy *t = &g->b.t;
	const box b = box_of(p->x, p->y);
	if (p->z == 0) return true;
	for (int cy = b.y0 >> 4; cy <= b.y1 >> 4; cy++)
		for (int cx = b.x0 >> 4; cx <= b.x1 >> 4; cx++)
			if (floor_at(g, cx, cy) == p->z) return true;
	return toy_solid(g) && t->z + T_TALL == p->z && meet(b, box_of(t->x, t->y));
}

/* ---- moves (14, 3) ---- */

/* So many more passes with that pad, at the end of a move */
static bool add(move *m, int pad, int n)
{
	if (n <= 0) return true;
	if (m->n && m->part[m->n - 1].pad == pad && m->part[m->n - 1].n + n < 256) {
		m->part[m->n - 1].n = (uint8_t)(m->part[m->n - 1].n + n);
		return true;
	}
	if (m->n == PARTS || n > 255) return false;
	m->part[m->n].pad = (uint8_t)pad;
	m->part[m->n++].n = (uint8_t)n;
	return true;
}

static int length(const move *m)
{
	int n = 0;
	for (int i = 0; i < m->n; i++) n += m->part[i].n;
	return n;
}

/* On, with nothing pressed, until he stands on something.  False if that does not come, or does not fit. */
static bool come_to_rest(sn_game *g, move *m)
{
	int t = 0;
	while (!(stands(g) && held_up(g))) {
		if (t == 200) return false;
		play(g, 0);
		t++;
	}
	return add(m, 0, t);
}

/* That pad for so many passes.  `aloft`, if it is not NULL, counts the passes of a jump, and it ends when he stands
 * again.  False if it has not run its length, or does not fit. */
static bool give(sn_game *g, move *m, int pad, int n, int *aloft)
{
	for (int t = 1; t <= n; t++) {
		play(g, pad);
		if (aloft && ++*aloft > 2 && stands(g)) {
			add(m, pad, t);
			return false;
		}
	}
	return add(m, pad, n);
}

/* ---- the map (14, 5) ---- */

static bool inside(int cx, int cy) { return 0 <= cx && cx < SN_WIDE && 0 <= cy && cy < SN_HIGH; }
static int top_at(const sn_search *d, int cx, int cy) { return inside(cx, cy) ? d->found->top[cy][cx] : -1; }

/* How high one stands in every cell: on its floor, or on the toy; -1: nowhere */
static void heights(sn_game *g)
{
	sn_search *d = g->d;
	const sn_toy *t = &g->b.t;
	const box b = box_of(t->x, t->y);
	for (int cy = 0; cy < SN_HIGH; cy++)
		for (int cx = 0; cx < SN_WIDE; cx++) d->found->top[cy][cx] = high(g, cx, cy) == WALL ? -1 : 16 * high(g, cx, cy);
	if (!toy_solid(g) || d->wish.what == SN_FETCH) return;
	for (int cy = b.y0 >> 4; cy <= b.y1 >> 4; cy++)
		for (int cx = b.x0 >> 4; cx <= b.x1 >> 4; cx++) {
			const int mx = 16 * cx + 8, my = 16 * cy + 8;
			if (!inside(cx, cy) || mx < b.x0 - 2 || mx > b.x1 + 2 || my < b.y0 - 2 || my > b.y1 + 2 || d->found->top[cy][cx] < 0) continue;
			if (t->z <= d->found->top[cy][cx] + 30) d->found->top[cy][cx] = larger(d->found->top[cy][cx], t->z + T_TALL);
		}
}

/* What it costs to set foot there, beside the way: the door's own cells are dear. */
static int toll(const sn_game *g, int cx, int cy)
{
	const sn_room *r = g->room;
	return g->d->found->top[cy][cx] <= floor_at(g, cx, cy) && r->door_x0 <= cx && cx <= r->door_x1 && cy == r->door_y ? 30 : 0;
}

typedef struct { int first, n; bool queued[SN_HIGH][SN_WIDE]; uint8_t x[SN_WIDE * SN_HIGH], y[SN_WIDE * SN_HIGH]; } queue;

static void push(sn_search *d, queue *q, int cx, int cy, int v)
{
	if (v >= d->found->dist[cy][cx]) return;
	d->found->dist[cy][cx] = v;
	if (q->queued[cy][cx]) return;
	q->queued[cy][cx] = true;
	q->x[(q->first + q->n) % (SN_WIDE * SN_HIGH)] = (uint8_t)cx;
	q->y[(q->first + q->n++) % (SN_WIDE * SN_HIGH)] = (uint8_t)cy;
}

/* The cells from which the wish can be done */
static void map_begins(sn_game *g, queue *q)
{
	sn_search *d = g->d;
	const sn_toy *t = &g->b.t;
	const int what = d->wish.what, x = d->wish.x, y = d->wish.y, z = d->wish.z, cx = x >> 4, cy = y >> 4;
	if (what == SN_FETCH) {                            /* from wherever it can be reached */
		const box b = box_of(t->x, t->y);
		for (int ty = 0; ty < SN_HIGH && !t->aboard; ty++)
			for (int tx = 0; tx < SN_WIDE; tx++) {
				const int mx = 16 * tx + 8, my = 16 * ty + 8;
				const int gx = mx < b.x0 ? b.x0 - mx : mx > b.x1 ? mx - b.x1 : 0, gy = my < b.y0 ? b.y0 - my : my > b.y1 ? my - b.y1 : 0;
				if (d->found->top[ty][tx] < 0 || gx > 20 || gy > 20 || (gx > 7 && gy > 7) || d->found->top[ty][tx] < t->z - UP_ONE) continue;
				push(d, q, tx, ty, toll(g, tx, ty));
			}
	} else if (what == SN_ONTO) {                      /* its top */
		if (!t->aboard) push(d, q, t->x >> 4, t->y >> 4, 0);
	} else if (what == SN_MARK) {                      /* from one of the cells beside it */
		for (int i = 0; i < 4; i++)
			if (top_at(d, cx + AHEAD_X[i], cy + AHEAD_Y[i]) == z) push(d, q, cx + AHEAD_X[i], cy + AHEAD_Y[i], 0);
	} else if (inside(cx, cy)) {
		if (what == SN_GO && d->found->top[cy][cx] >= 0) d->found->top[cy][cx] = z;
		if (d->found->top[cy][cx] < 0) d->found->top[cy][cx] = 0;
		push(d, q, cx, cy, 0);
	}
}

/* How far it is from every cell to where the wish is to be done: back from there, over every step and jump */
static void map_make(sn_game *g)
{
	sn_search *d = g->d;
	queue q;
	memset(&q, 0, sizeof q);
	g->b = d->found->root;
	heights(g);
	for (int cy = 0; cy < SN_HIGH; cy++)
		for (int cx = 0; cx < SN_WIDE; cx++) d->found->dist[cy][cx] = FAR_AWAY;
	map_begins(g, &q);
	while (q.n) {
		const int cx = q.x[q.first], cy = q.y[q.first], here = d->found->top[cy][cx];
		q.first = (q.first + 1) % (SN_WIDE * SN_HIGH);
		q.n--;
		q.queued[cy][cx] = false;
		for (int i = 0; i < 4; i++) {
			const int dx = AHEAD_X[i], dy = AHEAD_Y[i];
			int highest = here;                /* of what he flies over, and comes down on */
			for (int far = 1; far < 5; far++) {
				const int px = cx - dx * far, py = cy - dy * far, flat = top_at(d, px, py);
				if (flat < 0) break;
				for (int side = -1; side < 2; side++) {        /* straight ahead; or from the edge between two rows */
					const int qx = px + dy * side, qy = py + dx * side, from = top_at(d, qx, qy), up = here - from;
					if (side && (far < 2 || from < flat)) continue;
					if (highest > from + UP_ONE || (far == 4 && up > 0)) continue;
					push(d, &q, qx, qy, d->found->dist[cy][cx] + 8 * far + (up > 0 ? 10 : 0) + (far > 1 ? 8 : 0) + (side ? 8 : 0) + toll(g, qx, qy));
				}
				highest = larger(highest, flat);
			}
		}
	}
	d->mapped = true;
}

/* About how many passes it is from there to where the wish is done */
static double far_from(const sn_search *d, int x, int y, int z)
{
	const int cx = x >> 4, cy = y >> 4;
	double best = FAR_AWAY;
	int tx, ty;
	for (int i = -1; i < 4; i++) {
		const int nx = cx + (i < 0 ? 0 : AHEAD_X[i]), ny = cy + (i < 0 ? 0 : AHEAD_Y[i]);
		double v;
		if (!inside(nx, ny) || d->found->dist[ny][nx] >= FAR_AWAY || d->found->top[ny][nx] > z + UP_ONE) continue;
		v = d->found->dist[ny][nx] + (abs(x - 16 * nx - 8) + abs(y - 16 * ny - 8)) / 2.0;
		if (v < best) best = v;
	}
	if (best < FAR_AWAY) return best;
	/* The map knows no way from here: as the crow flies, and later than all others. */
	tx = 16 * (d->wish.x >> 4) + 8;
	ty = 16 * (d->wish.y >> 4) + 8;
	if (d->wish.what == SN_ONTO || d->wish.what == SN_FETCH) {
		tx = d->found->toy_x;
		ty = d->found->toy_y;
	}
	return 500 + (abs(x - tx) + abs(y - ty)) / 2.0;
}

/* The likelier a place, the lower */
static float rank_of(const place *q) { return single(q->cost + (double)single(q->far * (double)1.15f)); }

/* ---- places (14, 4) ---- */

/* He walks from line to line of a grid of eight pixels, in which the middles of the cells lie. */
static bool on_line(int v) { return (v & 7) == (v & 1 ? 7 : 0); }

static int steps_to_line(int v, int by)
{
	int n = 1;
	while (n < 4 && !on_line(v + by * 2 * n)) n++;
	return n;
}

static uint32_t key_of(const sn_player *p)
{
	return (uint32_t)(p->x >> 3) | (uint32_t)(p->y >> 3) << 8 | (uint32_t)(p->z >> 2) << 16 | (uint32_t)on_line(p->x) << 30
	       | (uint32_t)on_line(p->y) << 31;
}

/* Where the table has the place with this key, or has room for it.  The first place is not in it: whoever comes back to
 * where the search begins is somewhere else. */
static int16_t *slot(sn_search *d, uint32_t key)
{
	uint32_t i = key * 2654435761u >> 19;
	while (d->found->seen[i] && key_of(&d->found->places[d->found->seen[i] - 1].game.p) != key) i = (i + 1) % SEEN_SIZE;
	return &d->found->seen[i];
}

/* The game at hand is somewhere: a new place, or a shorter way to one.  Its number, or -1. */
static int found(sn_game *g, int origin, const move *m, int way, int cost)
{
	sn_search *d = g->d;
	int16_t *at = slot(d, key_of(&g->b.p));
	place *q;
	if (*at) {
		if (d->found->places[*at - 1].cost <= cost + 1) return NOWHERE;
		d->found->places[*at - 1].rank = DONE;            /* (that one is not gone on from) */
	}
	if (d->n == PLACES) return NOWHERE;
	q = &d->found->places[d->n];
	q->game = g->b;
	q->way_there = *m;
	q->origin = (int16_t)origin;
	q->cost = cost;
	q->way = (uint8_t)way;
	q->far = far_from(d, g->b.p.x, g->b.p.y, g->b.p.z);
	q->rank = rank_of(q);
	*at = (int16_t)++d->n;
	return d->n - 1;
}

/* ---- is it done from here? (14, 7) ---- */

static bool turn(sn_game *g, int way, move *m)
{
	int t = 0;
	while (g->b.p.face != way && t < 12) {
		play(g, WAY_PAD[way]);
		t++;
	}
	return g->b.p.face == way && add(m, WAY_PAD[way], t);
}

/* So many steps along one of the two axes, as long as he stays on that floor */
static bool shift(sn_game *g, bool along_y, int by, move *m)
{
	const int way = along_y ? (by > 0 ? SN_SW : SN_NE) : (by > 0 ? SN_SE : SN_NW), n = abs(by) / 2, z = g->b.p.z;
	for (int i = 0; i < n; i++) {
		play(g, WAY_PAD[way]);
		if (!stands(g) || g->b.p.z != z) return false;
	}
	return add(m, WAY_PAD[way], n);
}

/* The wish is done from where he is in the game at hand, if it can be: what that costs, or -1 */
static int try_here(sn_game *g, move *m)
{
	const sn_wish *w = &g->d->wish;
	const sn_player *p = &g->b.p;
	int dx, dy, by_x, by_y, way;
	if (w->what == SN_FETCH) {
		if (g->b.t.aboard || !reachable(g)) return -1;
		if (g->d->found->root.p.z > g->b.t.z + T_TALL && p->z < g->d->found->root.p.z) return -1;    /* (he does not march off the bank for it) */
		play(g, SN_ACT);
		add(m, SN_ACT, 1);
		return g->b.t.aboard ? 1 : -1;
	}
	if (w->what == SN_CALL) {
		if (p->y >> 4 != w->y >> 4 || p->z != w->z || !g->b.t.aboard) return -1;
		by_x = w->x - p->x;
		by_y = w->y - p->y;
		return shift(g, false, by_x, m) && shift(g, true, by_y, m) && turn(g, SN_NE, m) && at_mat(g, true) ? length(m) : -1;
	}
	/* A mark */
	dx = (w->x >> 4) - (p->x >> 4);
	dy = (w->y >> 4) - (p->y >> 4);
	if (abs(dx) + abs(dy) != 1 || p->z != w->z) return -1;
	if (dy && w->y >> 4 == g->room->door_y) return -1;         /* the plants by the door only from the side */
	way = dy < 0 ? SN_SE : dy > 0 ? SN_NW : SN_NE;
	by_x = 16 * (p->x >> 4) + 8 - p->x;                        /* to the middle of his own cell */
	by_y = 16 * (p->y >> 4) + 8 - p->y;
	return shift(g, false, by_x, m) && shift(g, true, by_y, m) && turn(g, way, m) && beside_plant(g, w) ? length(m) : -1;
}

static void is_best(sn_search *d, int i, int cost, const move *tail)
{
	d->best = i;
	d->best_cost = cost;
	d->since = d->spent;
	if (tail) d->tail = *tail;
	else d->tail.n = 0;
}

/* Place i is looked at for the wish.  `at_hand`: the game is as it is there. */
static void look_at(sn_game *g, int i, bool at_hand)
{
	sn_search *d = g->d;
	const place *q = &d->found->places[i];
	const int what = d->wish.what, x = d->wish.x, y = d->wish.y, z = d->wish.z;
	const int qx = q->game.p.x, qy = q->game.p.y, qz = q->game.p.z;
	move m = { .n = 0 };
	int cost;
	if (what == SN_ONTO) {
		if (q->game.p.under && (d->best < 0 || q->cost < d->best_cost)) is_best(d, i, q->cost, NULL);
		return;
	}
	if (what == SN_GO) {
		float miss;
		bool nearer;
		if (g->room->door_x0 <= qx >> 4 && qx >> 4 <= g->room->door_x1 && qy >> 4 == g->room->door_y) return;      /* (no place to go to) */
		miss = single((double)hyp(qx - x, qy - y) + 2.0 * abs(qz - z));
		nearer = d->nearest < 0 || miss < single((double)d->miss - 0.5);
		if (nearer || (miss < single((double)d->miss + 0.5) && q->cost < d->found->places[d->nearest].cost)) {
			if (nearer) d->since = d->spent;
			d->nearest = i;
			d->miss = miss;
		}
		if (abs(qx - x) <= 4 && abs(qy - y) <= 4 && abs(qz - z) <= 4 && (d->best < 0 || q->cost < d->best_cost)) is_best(d, i, q->cost, NULL);
		return;
	}
	if (d->best >= 0 && d->best_cost <= q->cost) return;
	if (what == SN_FETCH) {                            /* (is it worth while to look closer?) */
		if (abs(qx - d->found->toy_x) > 80 || abs(qy - d->found->toy_y) > 80) return;
	} else if (abs((qx >> 4) - (x >> 4)) + abs((qy >> 4) - (y >> 4)) > 1) return;
	if (!at_hand) g->b = q->game;
	cost = try_here(g, &m);
	if (cost >= 0 && (d->best < 0 || q->cost + cost < d->best_cost)) is_best(d, i, q->cost + cost, &m);
}

/* ---- on from a place (14, 6) ---- */

static const int HOLDS[7] = { 60, 18, 10, 26, 22, 14, 6 };

/* What has been tried, with those pads, ends somewhere: is that a place?  False if it ends nowhere. */
static bool ended(sn_game *g, int origin, move *m, int way, bool jumped)
{
	const place *q = &g->d->found->places[origin];
	int i;
	if (!come_to_rest(g, m)) return false;
	i = found(g, origin, m, way, q->cost + length(m) + (way != q->way ? 2 : 0) + (jumped ? 4 : 0));
	if (i >= 0) look_at(g, i, true);
	return true;
}

/* A jump: so many steps to the edge, off, that way for so long, and down */
static bool leap(sn_game *g, int origin, int way, int edge, int hold)
{
	move m = { .n = 0 };
	int aloft = 0;
	g->b = g->d->found->places[origin].game;
	if (edge) give(g, &m, WAY_PAD[way], edge, NULL);
	if (give(g, &m, WAY_PAD[way] | SN_JUMP, 1, &aloft) && give(g, &m, WAY_PAD[way], hold, &aloft)) give(g, &m, 0, 80, &aloft);
	return ended(g, origin, &m, way, true);
}

/* Is what stops him that way a step that he could jump onto? */
static bool step_up(const sn_game *g, int way)
{
	const int dx = AHEAD_X[way], dy = AHEAD_Y[way], z = g->b.p.z, most = z + UP_ONE;
	box b = box_of(g->b.p.x, g->b.p.y);
	bool higher = false;
	if (dx) b.x0 = b.x1 = dx > 0 ? b.x1 + 2 : b.x0 - 2;        /* (a step is two pixels: he may stand one from what stops him) */
	if (dy) b.y0 = b.y1 = dy > 0 ? b.y1 + 2 : b.y0 - 2;
	for (int i = 0; i < 2; i++) {
		const int cx = (i ? b.x1 : b.x0) >> 4, cy = (i ? b.y1 : b.y0) >> 4, floor = floor_at(g, cx, cy);
		if (high(g, cx, cy) == WALL || floor > most) return false;
		higher = higher || floor > z;
	}
	if (toy_solid(g)) {
		const sn_toy *t = &g->b.t;
		const box c = box_of(t->x, t->y);
		if (!(c.x0 > b.x1 + (dx > 0 ? 7 : 0) || c.x1 < b.x0 - (dx < 0 ? 7 : 0) || c.y0 > b.y1 + (dy > 0 ? 7 : 0) || c.y1 < b.y0 - (dy < 0 ? 7 : 0)
		      || t->z > z + P_TALL - 1 || t->z + T_TALL - 1 < z)) {
			if (t->z + T_TALL > most) return false;
			higher = true;
		}
	}
	return higher;
}

/* From a place on, each of the four ways: a walk to the next line, and a jump where the walk ends */
static void go_on(sn_game *g, int origin)
{
	sn_search *d = g->d;
	const place *q = &d->found->places[origin];
	const int qx = q->game.p.x, qy = q->game.p.y;
	for (int way = 0; way < 4 && d->n < PLACES; way++) {
		const int dx = AHEAD_X[way], dy = AHEAD_Y[way], by = dx + dy, pad = WAY_PAD[way], steps = steps_to_line(dx ? qx : qy, by);
		move m = { .n = 0 };
		int edge = 0, moved;
		bool safe = true;
		g->b = q->game;
		for (int t = 1; t <= steps; t++) {
			play(g, pad);
			if (!stands(g) || !held_up(g)) safe = false;
			else if (safe) edge = t;
		}
		add(&m, pad, steps);
		moved = ((dx ? g->b.p.x - qx : g->b.p.y - qy)) * by;
		if (stands(g) && held_up(g)) {
			const bool up = safe && moved < 2 * steps && g->b.p.z == q->game.p.z && step_up(g, way);
			ended(g, origin, &m, way, false);
			if (up) {                          /* he stands before a step */
				const int close = (moved + 1) / 2;
				const bool a = leap(g, origin, way, close, 14), b = leap(g, origin, way, close, 60);
				if (!a && !b) {
					leap(g, origin, way, close, 10);
					leap(g, origin, way, close, 19);
				}
			}
		} else {                                   /* down from a ledge: beside it, and as far as he gets */
			move first = m;
			int aloft = 2;
			ended(g, origin, &m, way, false);
			g->b = q->game;
			for (int t = 0; t < steps; t++) play(g, pad);
			give(g, &first, pad, 60, &aloft);
			ended(g, origin, &first, way, false);
			safe = false;
		}
		if (!safe) {                               /* over what is not to be walked on, from its very edge */
			bool good = false;
			for (int i = 0; i < 7 && !(i >= 3 && good); i++) good = leap(g, origin, way, edge, HOLDS[i]) || good;
		}
	}
}

/* ---- the way (14, 9) ---- */

static bool lay(sn_way *way, const move *m)
{
	for (int i = 0; i < m->n; i++) {
		if (way->pads_n + m->part[i].n > SN_WAY_MOST) return false;
		memset(way->pads + way->pads_n, m->part[i].pad, m->part[i].n);
		way->pads_n += m->part[i].n;
	}
	return true;
}

static sn_place where(const sn_game *g) { return (sn_place){ g->b.p.x, g->b.p.y, g->b.p.z }; }
static bool close_to(sn_place a, sn_place b) { return abs(a.x - b.x) < 4 && abs(a.y - b.y) < 4 && abs(a.z - b.z) < 4; }

/* The way has been played to its end: is that what was wished for?  `had_toy`: it was aboard at the beginning. */
static bool came_true(const sn_game *g, const sn_way *way, bool had_toy)
{
	const bool there = close_to(where(g), way->end);
	switch (way->wish.what) {
	case SN_FETCH: return !had_toy && g->b.t.aboard && there;
	case SN_MARK: return there && beside_plant(g, &way->wish);
	case SN_CALL: return there && at_mat(g, true);
	default: break;
	}
	if (!stands(g) || !held_up(g)) return false;
	return way->wish.what == SN_ONTO ? g->b.p.under != 0 : there && !at_door(g);
}

/* `fresh`: it has just been found, and where it ends is where it is to end from now on. */
bool holds(sn_game *g, sn_way *way, bool fresh)
{
	const sn_body game = g->b;
	bool good;
	way->steps[way->at] = where(g);
	for (int i = way->at; i < way->n; i++) {
		play(g, way->pads[i]);
		way->steps[i + 1] = where(g);
	}
	if (fresh) way->end = way->steps[way->n];
	good = came_true(g, way, game.t.aboard);
	if (good && (way->wish.what == SN_GO || way->wish.what == SN_ONTO)) g->d->spent += MOMENT;     /* (would a blow wait for him there?) */
	g->b = game;
	return good;
}

/* The last steps to a place to go to, to stand just there.  False if they do not fit. */
static bool last_steps(sn_game *g, const place *q, sn_way *way)
{
	const sn_body game = g->b;
	const sn_wish *w = &g->d->wish;
	int end_x = q->game.p.x, end_y = q->game.p.y, n = 0;
	uint8_t last[8];
	for (int along = 0; along < 2; along++) {
		int by, steps, was_z, way_on;
		g->b = q->game;
		for (int i = 0; i < n; i++) tried(g, last[i]);
		by = along ? w->y - g->b.p.y : w->x - g->b.p.x;
		steps = abs(by) / 2;
		was_z = g->b.p.z;
		way_on = along ? (by > 0 ? SN_SW : SN_NE) : (by > 0 ? SN_SE : SN_NW);
		if (!steps || steps > 4) continue;
		for (int i = 0; i < steps; i++) tried(g, WAY_PAD[way_on]);
		if (!stands(g) || !held_up(g) || g->b.p.z != was_z || at_door(g)) continue;
		if (way->pads_n + steps > SN_WAY_MOST) {
			g->b = game;
			return false;
		}
		memset(way->pads + way->pads_n, WAY_PAD[way_on], (size_t)steps);
		memset(last + n, WAY_PAD[way_on], (size_t)steps);
		way->pads_n += steps;
		n += steps;
		if (along) end_y = g->b.p.y;
		else end_x = g->b.p.x;
	}
	way->end.x = (uint16_t)end_x;
	way->end.y = (uint16_t)end_y;
	g->b = game;
	return true;
}

/* From where the game is now, by way of that place, with the deed at the end */
static bool make_way(sn_game *g, int to, const move *tail, sn_way *way)
{
	const sn_search *d = g->d;
	const uint32_t gone = g->b.frames - d->begun;
	const place *q = &d->found->places[to];
	sn_place there;
	int chain[SN_WAY_MOST / 4], n = 0;
	way->wish = d->wish;
	way->at = 0;
	way->pads_n = 0;
	for (uint32_t i = gone; i < (uint32_t)d->before_n; i++) way->pads[way->pads_n++] = d->before[i];
	for (int i = to; i > 0 && n < SN_WAY_MOST / 4; i = d->found->places[i].origin) chain[n++] = i;
	while (n--)
		if (!lay(way, &d->found->places[chain[n]].way_there)) return false;
	if (!lay(way, tail)) return false;
	way->end = (sn_place){ q->game.p.x, q->game.p.y, q->game.p.z };
	if (d->wish.what == SN_GO && !tail->n && !last_steps(g, q, way)) return false;
	if (!way->pads_n) way->pads[way->pads_n++] = 0;    /* (he is there) */
	way->n = (uint16_t)way->pads_n;
	there = way->end;
	return holds(g, way, true) && (d->wish.what != SN_GO || close_to(way->end, there));
}

/* ---- a share (14, 8) ---- */

/* So many passes ago he was where the search begins; less than 0: he is still on his way there. */
static int64_t age(const sn_game *g) { return (int64_t)g->b.frames - g->d->begun - g->d->before_n; }

/* Can what has been found out be built on? */
static bool still_there(const sn_game *g)
{
	const sn_search *d = g->d;
	const sn_body *root;
	if (!d->n || g->b.frames < d->begun) return false;
	root = &d->found->root;
	if (age(g) < 0) return true;
	if (age(g) > 600) return false;
	if (g->b.t.aboard != root->t.aboard || (!root->t.aboard && g->b.t.ghost != root->t.ghost)) return false;       /* (the toy is no longer what it was) */
	return g->b.p.x == root->p.x && g->b.p.y == root->p.y && g->b.p.z == root->p.z;
}

/* Aboard, the toy is far outside the room all the same. */
static int gone_toy(int v) { return 32320 + (v ? (v + 192) & 255 : 0); }

void search_from(sn_game *g, const uint8_t *pads, int n)
{
	sn_search *d = g->d;
	const sn_body game = g->b;
	place *q;
	if (!own(d)) return;
	if (n > (int)sizeof d->before) n = (int)sizeof d->before;
	d->begun = g->b.frames;
	if (n) memcpy(d->before, pads, (size_t)n);
	d->before_n = n;
	for (int i = 0; i < n; i++) tried(g, d->before[i]);
	d->found->root = g->b;
	d->found->toy_x = g->b.t.aboard ? gone_toy(g->b.t.x) : g->b.t.x;
	d->found->toy_y = g->b.t.aboard ? gone_toy(g->b.t.y) : g->b.t.y;
	q = &d->found->places[0];
	memset(q, 0, sizeof *q);
	q->game = g->b;
	q->origin = NOWHERE;
	q->way = g->b.p.face;
	d->n = 1;
	memset(d->found->seen, 0, sizeof d->found->seen);
	d->mapped = false;
	g->b = game;
}

static void new_wish(sn_game *g, sn_wish wish)
{
	sn_search *d = g->d;
	const sn_body game = g->b;
	const sn_player *p = &d->found->places[0].game.p;
	d->wish = wish;
	d->looked = 0;
	d->left = d->n;
	d->best = d->nearest = NOWHERE;
	d->spent = d->since = 0;
	d->tail.n = 0;
	map_make(g);
	g->b = game;
	d->most = far_from(d, p->x, p->y, p->z) < 500 ? LONG : LONG / 5;
	for (int i = 0; i < d->n; i++) {
		place *q = &d->found->places[i];
		q->far = far_from(d, q->game.p.x, q->game.p.y, q->game.p.z);
		if (q->rank < DONE) q->rank = rank_of(q);
	}
}

/* The place to go on from: the least rank, and of several the latest */
static int likeliest(const sn_search *d)
{
	int best = 0;
	for (int i = 1; i < d->n; i++)
		if (d->found->places[i].rank <= d->found->places[best].rank) best = i;
	return d->found->places[best].rank < DONE / 2 ? best : NOWHERE;
}

static int share(sn_game *g, int most, sn_way *way, const sn_body *game)
{
	sn_search *d = g->d;
	uint32_t spent = 0;                                /* in this call */
	while (spent < (uint32_t)most) {
		const uint32_t was = d->spent;
		int to = NOWHERE;
		if (d->looked < d->n) look_at(g, d->looked++, false);
		else {
			const int at = d->spent < d->most && d->n < PLACES ? likeliest(d) : NOWHERE;
			/* It can be done: at once, unless something may still be found that costs clearly less. */
			const bool sure = d->best >= 0 && (at < 0 || (float)d->best_cost <= single((double)d->found->places[at].rank + 48) || d->spent - d->since > 9000);
			/* Near enough, and nothing nearer for a while: the very place is taken. */
			const bool near = d->best < 0 && d->wish.what == SN_GO && d->nearest >= 0
			                  && ((at < 0 && d->miss < 40) || (d->miss < 13 && d->spent - d->since > 4000));
			if (sure) to = d->best;
			else if (near) {
				to = d->nearest;
				d->tail.n = 0;
			} else if (at >= 0) {
				d->found->places[at].rank = DONE;
				go_on(g, at);
				d->looked = d->n;                  /* (they have been looked at) */
			} else {                                   /* it cannot be done as things stood when the search began */
				g->b = *game;
				if (!is_free(g) || d->left <= 1 || d->n < PLACES) return SN_NO;
				spent += d->spent - was;           /* (what was found out for other wishes filled the search: once more) */
				search_from(g, NULL, 0);
				new_wish(g, d->wish);
				continue;
			}
		}
		if (to >= 0) {
			bool first;
			g->b = *game;
			if (make_way(g, to, &d->tail, way)) return SN_FOUND;
			/* The game has gone on, and it does not come true any more: again from here. */
			first = age(g) == 0 && !d->before_n;
			if (first || !is_free(g)) return first ? SN_NO : SN_SEEKS;
			spent += d->spent - was;
			search_from(g, NULL, 0);
			new_wish(g, d->wish);
			continue;
		}
		spent += d->spent - was;
	}
	return SN_SEEKS;
}

static bool equal(const sn_wish *a, const sn_wish *b) { return a->what == b->what && a->x == b->x && a->y == b->y && a->z == b->z; }

/* A share of the search for a way from the game as it is to what is wished for: about `most` passes are tried. */
int search(sn_game *g, sn_wish wish, int most, sn_way *way)
{
	sn_search *d = g->d;
	sn_body game;
	bool other;
	int answer;
	if (wish.what == SN_ONTO || wish.what == SN_FETCH) {
		if (g->b.t.aboard) return SN_NO;
		wish.x = wish.y = wish.z = 0;              /* whom it is about says enough: it may be moved meanwhile */
	}
	other = !d->mapped || !equal(&d->wish, &wish);
	if (!still_there(g) || (other && age(g) > 0 && d->n > PLACES / 2)) {
		if (!is_free(g)) return SN_SEEKS;
		search_from(g, NULL, 0);
	}
	if (!d->n || !own(d)) return SN_NO;                /* (there is no memory) */
	if (other || !d->mapped) new_wish(g, wish);
	game = g->b;
	answer = share(g, most, way, &game);
	g->b = game;
	return answer;
}
