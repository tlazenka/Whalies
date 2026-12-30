/*
 * The pictures of a game of the log, and somebody who plays it on (see whaley_moments.h)
 */
#include "whaley_moments.h"

#include <stdlib.h>

#include "painter.h"
#include "whaley_replay.h"

/* What a frame has time for: twelve seconds of a game or so. In tests it is there at once. */
#define A_FRAME 700

/* A game that is played again, and its picture. There are two, so that two can be seen beside each other. */
typedef struct {
	whaley_replay *replay;
	RenderTexture2D target, last;          /* The last had another size. Somebody may still show it, until there is something on this one. */
	int64_t session;                       /* what is on it */
	long tick;
	unsigned long asked;                   /* when it was wanted last */
} player;

typedef struct {
	player players[2];
	whaley_painter *painter;
	eventlog *log, *mine;                  /* the second is for what somebody plays here. NULL until they do. */
	player *plays;                         /* the one that somebody plays, or has played last */
	unsigned long asked;
	sqlite3_stmt *streams;
} film;

static void leave(void *it)
{
	film *f = it;
	if (!f) return;
	for (int i = 0; i < 2; i++) {
		whaley_replay_close(f->players[i].replay);
		if (f->players[i].target.id) UnloadRenderTexture(f->players[i].target);
		if (f->players[i].last.id) UnloadRenderTexture(f->players[i].last);
	}
	whaley_painter_destroy(f->painter);
	eventlog_close(f->mine);
	sqlite3_finalize(f->streams);
	free(f);
}

static void *enter(eventlog *log)
{
	film *f = calloc(1, sizeof *f);
	const char *images = whaley_painter_images(NULL);
	bool good = f && images && (f->painter = whaley_painter_create(images));
	for (int i = 0; i < 2 && good; i++) good = (f->players[i].replay = whaley_replay_open(eventlog_sqlite(log))) != NULL;
	if (!good) {
		leave(f);
		return NULL;
	}
	f->log = log;
	return f;
}

/* The one that has this session already, or else the one that wasn't wanted for longer */
static player *player_of(film *f, int64_t session)
{
	player *p = &f->players[0], *other = &f->players[1];
	if (whaley_replay_session(p->replay) != session && (whaley_replay_session(other->replay) == session || other->asked < p->asked)) p = other;
	p->asked = ++f->asked;
	return p;
}

typedef struct { whaley_painter *with; player *on; } canvas;

static void paint(void *to, whaley *g, whaley_look *look)
{
	const canvas *c = to;
	player *p = c->on;
	const int wide = whaley_screen_width(g), high = whaley_screen_height(g);
	if (p->target.texture.width != wide || p->target.texture.height != high) {
		if (p->last.id) UnloadRenderTexture(p->last);
		p->last = p->target;
		p->target = LoadRenderTexture(wide, high);
		SetTextureFilter(p->target.texture, TEXTURE_FILTER_BILINEAR);
	}
	whaley_painter_render(c->with, p->target, g, look);
}

static bool has(void *it, int64_t session) { return whaley_replay_has(((film *)it)->players[0].replay, session); }

static bool show(void *it, int64_t session, double tick, bool at_once, Texture2D *picture)
{
	film *f = it;
	player *p = player_of(f, session);
	const bool there = whaley_replay_go(p->replay, session, (long)tick, at_once ? 0 : A_FRAME);
	if (there && (p->session != session || p->tick != whaley_replay_at(p->replay))) {
		again_look(whaley_replay_game(p->replay), paint, &(canvas){ f->painter, p });
		p->session = session;
		p->tick = whaley_replay_at(p->replay);
	}
	if (p->session == session) *picture = p->target.texture;
	return there;
}

static int streams(void *it, int64_t session, game_stream *list, int most)
{
	static const char sql[] =
		"WITH RECURSIVE up (session) AS (SELECT ?1 UNION ALL SELECT parent FROM up JOIN main.divergence USING (session)), "
		"down (session, parent, began) AS (SELECT session, 0, 0 FROM up WHERE session NOT IN (SELECT session FROM main.divergence) "
		"UNION ALL SELECT it.session, it.parent, it.began FROM down JOIN main.divergence AS it ON it.parent = down.session) "
		"SELECT * FROM (SELECT session, parent, began, ticks FROM down JOIN main.session ON id = session "
		"ORDER BY session IN (SELECT session FROM up) DESC, session DESC LIMIT ?2) ORDER BY session";
	film *f = it;
	int n = 0;
	if (!f->streams && sqlite3_prepare_v2(eventlog_sqlite(f->log), sql, -1, &f->streams, NULL) != SQLITE_OK) return 0;
	sqlite3_bind_int64(f->streams, 1, session);
	sqlite3_bind_int(f->streams, 2, most);
	while (n < most && sqlite3_step(f->streams) == SQLITE_ROW)
		list[n++] = (game_stream){ sqlite3_column_int64(f->streams, 0), sqlite3_column_int64(f->streams, 1), sqlite3_column_int64(f->streams, 2),
		                           sqlite3_column_int64(f->streams, 3) };
	sqlite3_reset(f->streams);
	return n;
}

/* ---- somebody plays ---- */

static void rest(void *it, bool ends)
{
	film *f = it;
	if (!f->plays) return;
	whaley_replay_rest(f->plays->replay, ends);
	if (ends) f->plays = NULL;
}

static int64_t diverge(void *it, int64_t session, double tick, bool at_once)
{
	film *f = it;
	player *p = player_of(f, session);
	int64_t mine;
	if (!whaley_replay_go(p->replay, session, (long)tick, at_once ? 0 : A_FRAME)) return 0;
	if (!f->mine && !(f->mine = eventlog_beside(f->log))) return 0;
	if (f->plays != p) rest(f, true);
	mine = whaley_replay_diverge(p->replay, f->mine);
	f->plays = mine ? p : NULL;
	return mine;
}

static void touch(void *it, char what, float x, float y)
{
	film *f = it;
	if (f->plays) whaley_replay_touch(f->plays->replay, what, x, y);
}

static int64_t on(void *it, int ticks)
{
	film *f = it;
	if (!f->plays) return 0;
	whaley_replay_on(f->plays->replay, ticks);
	f->plays->asked = ++f->asked;                  /* It stays, whatever else is looked at. */
	return whaley_replay_at(f->plays->replay);
}

const moments whaley_moments = { enter, leave, has, show, streams, diverge, touch, on, rest };
