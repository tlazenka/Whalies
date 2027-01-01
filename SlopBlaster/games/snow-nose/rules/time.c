/*
 * Time (chapter 15): the history of the game, a moment four times a second, and how it is held, wound and taken up
 * again.  And what is kept from one run of the program to the next (chapter 16).
 */
#include "inside.h"

#define APART (1.0 / 4 - 1e-7)                     /* so many seconds after a moment the next one is kept */
#define SPAN 0.54                                  /* how much of the window a hand slides to wind through all of the history */
#define SPAN_CLOCK 0.88                            /* and on a clock */
enum { LEAP = 5 };                                 /* so many seconds the up and down keys wind */

/* A way, as a moment holds it: its pads, and the steps that are still to come, which nobody reads before */
typedef struct { uint16_t at, n; sn_wish wish; sn_place end; sn_place steps[]; } way_kept;

/* A moment never changes, so the copies of a game have it together. */
struct sn_moment {
	int had_by;                                /* so many of them have it */
	double when;
	sn_course s;
	sn_body b;
	sn_finger f;
	struct { uint8_t what, cx, cy, face, here; } k;
	way_kept *w, *y;                           /* NULL for a way that there was not */
};

/* ---- what a moment holds (15, 1) ---- */

static size_t size_of_way(int at, int n) { return sizeof(way_kept) + ((size_t)(n - at) + 1) * sizeof(sn_place) + (size_t)n; }

static way_kept *way_to_keep(const sn_way *way)
{
	const size_t left = (size_t)(way->n - way->at) + 1;
	way_kept *to = malloc(size_of_way(way->at, way->n));
	if (!to) return NULL;
	to->at = way->at;
	to->n = way->n;
	to->wish = way->wish;
	to->end = way->end;
	memcpy(to->steps, way->steps + way->at, left * sizeof(sn_place));
	memcpy(to->steps + left, way->pads, way->n);
	return to;
}

static void way_back(sn_way *way, const way_kept *from)
{
	size_t left;
	memset(way, 0, sizeof *way);
	if (!from) return;
	left = (size_t)(from->n - from->at) + 1;
	way->at = from->at;
	way->n = from->n;
	way->pads_n = from->n;
	way->wish = from->wish;
	way->end = from->end;
	memcpy(way->steps + way->at, from->steps, left * sizeof(sn_place));
	memcpy(way->pads, from->steps + left, from->n);
}

static void let_go(sn_moment *m)
{
	if (--m->had_by) return;
	free(m->w);
	free(m->y);
	free(m);
}

static sn_moment *whole(const sn_game *g)
{
	sn_moment *m = calloc(1, sizeof *m);
	if (!m) return NULL;
	m->had_by = 1;
	m->when = g->m.elapsed;
	m->s = g->s;
	m->b = g->b;
	m->f = g->f;
	m->k.what = g->k.what;
	m->k.cx = g->k.cx;
	m->k.cy = g->k.cy;
	m->k.face = g->k.face;
	m->k.here = g->k.here;
	m->w = g->f.under_way ? way_to_keep(&g->w) : NULL;
	m->y = g->f.have ? way_to_keep(&g->y) : NULL;
	return m;
}

/* All of it comes back but how long the game has gone on in frames, and how many games there were. */
static void bring_whole(sn_game *g, const sn_moment *m)
{
	const uint32_t age = g->s.age;
	const uint16_t games = g->s.games;
	g->s = m->s;
	g->s.age = age;
	g->s.games = games;
	g->b = m->b;
	g->f = m->f;
	way_back(&g->w, m->w);
	way_back(&g->y, m->y);
	g->k.what = m->k.what;
	g->k.cx = m->k.cx;
	g->k.cy = m->k.cy;
	g->k.face = m->k.face;
	g->k.here = m->k.here;
}

double sn_moment_time(const sn_game *g, uint32_t i) { return i < g->m.n ? g->m.moments[i]->when : 0; }

static void forget_from(sn_time *m, uint32_t n)
{
	for (uint32_t i = n; i < m->n; i++) let_go(m->moments[i]);
	if (m->n > n) m->n = n;
}

void no_time(sn_game *g)
{
	forget_from(&g->m, 0);
	free(g->m.moments);
	memset(&g->m, 0, sizeof g->m);
}

bool copy_time(sn_time *to, const sn_time *from)
{
	*to = *from;
	to->moments = NULL;
	to->n = to->room = 0;
	if (!from->n) return true;
	to->moments = malloc(from->n * sizeof *to->moments);
	if (!to->moments) return false;
	memcpy(to->moments, from->moments, from->n * sizeof *to->moments);
	to->n = to->room = from->n;
	for (uint32_t i = 0; i < to->n; i++) to->moments[i]->had_by++;
	return true;
}

/* Room is made: of the first three quarters of the moments every other one goes, and the first of all never. */
static void thin(sn_time *m)
{
	const uint32_t n = m->n;
	uint32_t stay = 0, passed = 0;
	for (uint32_t i = 0; i < n; i++) {
		if (0 < i && i + 1 < n && i < n * 3 / 4 && ++passed % 2) {
			let_go(m->moments[i]);
			continue;
		}
		m->moments[stay++] = m->moments[i];
	}
	m->n = stay;
}

/* So many seconds have gone by.  If it is time for one, the game as it is becomes a moment of the history. */
void keep_moment(sn_game *g, double seconds, bool full)
{
	sn_time *m = &g->m;
	sn_moment *now;
	m->elapsed += seconds;
	if (m->n) {
		const double last = m->moments[m->n - 1]->when;
		if (last == m->elapsed || (seconds > 0 && m->elapsed - last < APART)) return;
	}
	if (m->n == m->room) {
		const uint32_t room = m->room ? 2 * m->room : 64;
		sn_moment **more = realloc(m->moments, room * sizeof *more);
		if (!more) return;
		m->moments = more;
		m->room = room;
	}
	now = whole(g);
	if (!now) return;
	m->moments[m->n++] = now;
	if (full) thin(m);
	if (m->active) m->index = m->n - 1;
}

/* ---- holding and winding (15, 3) ---- */

/* The moment that is nearest to a time */
static uint32_t nearest(const sn_time *m, double t)
{
	uint32_t low = 0, high = m->n - 1;
	while (high - low > 1) {
		const uint32_t middle = (low + high) / 2;
		if (m->moments[middle]->when > t) high = middle;
		else low = middle;
	}
	return t - m->moments[low]->when < m->moments[high]->when - t ? low : high;
}

/* A hand that winds: as it goes down the glass, time goes back. */
static int slide(sn_game *g, const sn_glass *glass)
{
	sn_time *m = &g->m;
	const uint32_t old = m->index;
	double span = glass->h * SPAN, cursor;
	if (m->clock) {
		const double most = single((double)(float)glass->h - m->grab) * SPAN_CLOCK;
		if (most < span) span = most;
	}
	cursor = m->cursor + single((double)m->last - glass->y) * (m->elapsed / (span > 1.0 ? span : 1.0));
	if (cursor > m->elapsed) cursor = m->elapsed;
	m->cursor = cursor > 0.0 ? cursor : 0.0;
	m->last = glass->y;
	m->index = nearest(m, m->cursor);
	return m->index == old ? HELD : WOUND;
}

/* Time by its keys, and by a hand that is not on a clock of the ring's */
static int keys_and_hand(sn_game *g, const sn_glass *glass, bool island)
{
	sn_time *m = &g->m;
	const bool press = glass->down && !m->down, grab = press && (m->active || (!island && glass->clock));
	const int keys = glass->keys;
	const uint32_t old = m->index;
	double t;
	m->down = glass->down;
	if (!m->active) {
		if (!m->n || !(keys & SN_KEY_H || grab)) return GOES_ON;
		m->active = 1;
		m->index = m->n - 1;
		m->dragging = grab;
		m->last = glass->y;
		m->cursor = m->elapsed;
		return HELD;
	}
	if (keys & (SN_KEY_H | SN_KEY_ESCAPE)) {
		m->index = m->n - 1;
		return LET_GO;
	}
	if (keys & SN_KEY_ENTER || (m->dragging && !glass->held)) return TAKEN_UP;
	if (grab && !m->dragging) {
		m->dragging = 1;
		m->last = glass->y;
		m->cursor = m->moments[old]->when;
	}
	if (m->dragging) return slide(g, glass);
	t = m->moments[old]->when;
	if (keys & SN_KEY_LEFT && old > 0) m->index = old - 1;
	if (keys & SN_KEY_RIGHT && old + 1 < m->n) m->index = old + 1;
	if (keys & SN_KEY_DOWN) m->index = nearest(m, t - LEAP);
	if (keys & SN_KEY_UP) m->index = nearest(m, t + LEAP);
	if (keys & SN_KEY_HOME) m->index = 0;
	if (keys & SN_KEY_END) m->index = m->n - 1;
	return m->index == old ? HELD : WOUND;
}

/* What of time is done in a frame, before anything else is */
int time_stage(sn_game *g, const sn_glass *glass)
{
	sn_time *m = &g->m;
	const bool island = g->s.stage == SN_PLAY;
	if (m->clock) {                                    /* a hand has taken a clock, and winds */
		m->down = glass->down;
		m->cancel = glass->cancel;
		if (glass->keys & SN_KEY_ESCAPE || (!glass->held && m->cancel)) {
			m->index = m->n - 1;
			return LET_GO;
		}
		return glass->held ? slide(g, glass) : TAKEN_UP;
	}
	if (m->active || !(island && (glass->busy || sn_locked(g)))) return keys_and_hand(g, glass, island);
	/* The front end's controller, or a command of the ring, has the hand. */
	if (!(glass->busy ? glass->grip : g->f.option == SN_CLOCK) || !m->n) return GOES_ON;
	m->clock = 1;                                      /* the hand is on a clock: it has taken it */
	m->grab = glass->grab;
	m->index = m->n - 1;
	m->cursor = m->elapsed;
	m->last = glass->grab;
	m->active = m->dragging = 1;
	return HELD;
}

/* ---- a frame of held time (15, 4) ---- */

/* Whatever a finger is about, it does not mean any more. */
static void lost(sn_game *g)
{
	if (g->f.press != SN_NO_PRESS) g->f.press = SN_LOST;
	if (g->f.ring) dismiss(g);
}

/* The game is as it was at the chosen moment. */
static void recall(sn_game *g)
{
	bring_whole(g, g->m.moments[g->m.index]);
	lost(g);
}

/* Time goes on from the chosen moment: what came after it has not been. */
static void take_up(sn_game *g)
{
	sn_time *m = &g->m;
	forget_from(m, m->index + 1);
	m->elapsed = m->moments[m->index]->when;
	m->active = m->dragging = m->clock = m->cancel = 0;
	m->grab = 0;
	lost(g);
	no_search(g);                                      /* (the way that he is on stays; what was being sought is sought anew) */
}

void time_held(sn_game *g, int what, bool was_held, bool full)
{
	if (!was_held) keep_moment(g, 0, full);            /* the game as it is, to come back to */
	if (what == WOUND || what == LET_GO) recall(g);
	if (what == TAKEN_UP || what == LET_GO) {
		take_up(g);
		if (what == TAKEN_UP) g->k.saved++;        /* what is kept is written */
	}
	if (g->s.stage != SN_WHITE) g->s.age++;
}

/* ---- what is kept (16) ---- */

enum { THRESHOLD = 132 };                          /* so many frames at the door, and he is indoors */

/* The first time in a game that he stands on a floor, where he stands is kept. */
void keep_place(sn_game *g)
{
	const sn_player *p = &g->b.p;
	if (g->k.here || p->act & SN_AIR || p->z != ground(g)) return;
	g->k.what = SN_A_PLACE;
	g->k.cx = (uint8_t)(p->x >> 4);
	g->k.cy = (uint8_t)(p->y >> 4);
	g->k.face = p->face;
	g->k.here = 1;
	g->k.saved++;
}

/* He has come home: that is kept, and no place. */
void keep_home(sn_game *g)
{
	g->k.what = SN_HOME;
	g->k.cx = g->k.cy = g->k.face = 0;
	g->k.saved++;
}

/* What has been reached is kept for good. */
void reached(sn_game *g)
{
	int got;
	if (g->s.stage == SN_PLAY || (g->s.stage == SN_DOOR && g->s.stage_t < THRESHOLD)) return;
	got = SN_INDOORS | (g->s.followed ? 0 : SN_ALONE);
	if (!(got & ~g->k.reached)) return;
	g->k.reached |= (uint8_t)got;
	g->k.saved++;
}
