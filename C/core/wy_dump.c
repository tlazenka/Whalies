/*
 * Whaley portable core -- state dump.
 *
 * Produces the same keys and the same text for the same state as the
 * harness (Objective-C/Harness/src/driver.m) produces from the
 * original game, so the two can be compared frame by frame.
 */
#include "wy_game.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

typedef struct {
	whaley *g;
	void (*put)(void *ctx, const char *key, const char *value);
	void *ctx;
	char prefix[64];
} dumper;

static void putf(dumper *d, const char *key, const char *fmt, ...)
{
	char v[1100], k[160];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(v, sizeof v, fmt, ap);
	va_end(ap);
	snprintf(k, sizeof k, "%s%s", d->prefix, key);
	d->put(d->ctx, k, v);
}

#define PI(key, v) putf(d, key, "%ld", (long)(v))
#define PD(key, v) putf(d, key, "%.17g", (double)(v))
#define PF(key, v) putf(d, key, "%.9g", (double)(float)(v))
#define PB(key, v) putf(d, key, "%d", (v) ? 1 : 0)
#define PS(key, v) putf(d, key, "%s", (v))
#define PC(key, c) putf(d, key, "%d,%d,%d", (int)(c).r, (int)(c).g, (int)(c).b)

/* Scenes are numbered in the order the dump first meets them. */
static int scene_id(whaley *g, wn *scene)
{
	if (scene->serial < 0) scene->serial = g->nextSceneSerial++;
	return scene->serial;
}

static void number_scenes(whaley *g, wn *scene)
{
	if (!scene) return;
	if (scene->kind == WN_TRANSITION) {
		number_scenes(g, scene->outScene);
		number_scenes(g, scene->inScene);
	} else {
		scene_id(g, scene);
	}
}

static void describe(whaley *g, wn *scene, char *out, size_t size)
{
	size_t n = strlen(out);
	if (n + 1 >= size) return;
	if (!scene) {
		snprintf(out + n, size - n, "nil");
	} else if (scene->kind == WN_TRANSITION) {
		snprintf(out + n, size - n, "(");
		describe(g, scene->outScene, out, size);
		n = strlen(out);
		snprintf(out + n, size - n, ">");
		describe(g, scene->inScene, out, size);
		n = strlen(out);
		snprintf(out + n, size - n, ")");
	} else {
		snprintf(out + n, size - n, "s%d", scene_id(g, scene));
	}
}

static const char *frame_key(const wn *s)
{
	static char buf[64];
	snprintf(buf, sizeof buf, "%g,%g,%g,%g", s->rect.o.x, s->rect.o.y, s->rect.s.w, s->rect.s.h);
	return buf;
}

static void dump_node(dumper *d, const char *name, const wn *n)
{
	char k[96];
	snprintf(k, sizeof k, "%s.x", name); PD(k, n->position.x);
	snprintf(k, sizeof k, "%s.y", name); PD(k, n->position.y);
	snprintf(k, sizeof k, "%s.v", name); PB(k, n->visible);
}

static void dump_label(dumper *d, const char *name, const wn *l)
{
	char k[96];
	if (!l) return;
	dump_node(d, name, l);
	snprintf(k, sizeof k, "%s.s", name); PS(k, l->string ? l->string : "");
	snprintf(k, sizeof k, "%s.w", name); PD(k, l->contentSize.w);
	snprintf(k, sizeof k, "%s.h", name); PD(k, l->contentSize.h);
	snprintf(k, sizeof k, "%s.ax", name); PD(k, l->anchorPoint.x);
	snprintf(k, sizeof k, "%s.ay", name); PD(k, l->anchorPoint.y);
}

static void dump_game_state(dumper *d)
{
	const wy_gamestate *gs = &d->g->gs;
	strcpy(d->prefix, "gs.");
	PI("levelsAchieved", gs->levelsAchieved);
	PB("hasExtraBounce", gs->hasExtraBounce);
	PB("transparentCredits", gs->transparentCredits);
	char title[16];
	for (int i = 0; i < 10; i++) title[i] = gs->titleTransparent[i] ? '1' : '0';
	title[10] = 0;
	PS("title", title);
	PI("levels", WY_MAX_NUM_LEVELS);
	for (long i = 0; i < NumLevels; i++) {
		const wy_level *l = &gs->levels[i];
		snprintf(d->prefix, sizeof d->prefix, "gs.l%ld.", i + 1);
		PI("num", l->num);
		PI("chk", l->checkpointIndex);
		PI("bub", l->bubblesUsed);
		PD("time", l->totalTime);
		PI("tot", l->totalCollectibles);
		PD("rot", l->levelImageRotation);
		PI("mode", l->gameMode);
		char cap[1024] = "";
		size_t o = 0;
		for (int k = 0; k < l->ncaptured && o < sizeof cap - 16; k++)
			o += (size_t)snprintf(cap + o, sizeof cap - o, "%s%d", o ? "," : "", l->captured[k]);
		PS("cap", cap);
		for (int m = 0; m < 3; m++) {
			const wy_score *s = &l->scores[m];
			char k[32];
			snprintf(k, sizeof k, "s%d.bb", m); PI(k, s->bestBubblesUsed);
			snprintf(k, sizeof k, "s%d.bc", m); PI(k, s->bestCollectiblesCaptured);
			snprintf(k, sizeof k, "s%d.bt", m); PD(k, s->bestTime);
			snprintf(k, sizeof k, "s%d.hs", m); PI(k, s->highScore);
		}
	}
	/* The other 95 levels never change after creation; their (random)
	 * rotations are folded into one number. */
	double sum = 0;
	for (int i = NumLevels; i < WY_MAX_NUM_LEVELS; i++) sum = sum * 7 + gs->levels[i].levelImageRotation;
	strcpy(d->prefix, "gs.");
	PD("restrot", sum);
}

static void dump_whaley(dumper *d, wn *layer)
{
	wy_game *gm = GAME(layer);
	PS("kind", "game");
	PI("level", gm->level->num);
	PB("running", layer->isRunning);
	PB("touch", layer->touchEnabled);
	PD("x", layer->position.x);
	PD("y", layer->position.y);
	PB("paused", gm->isPaused);
	PI("phase", gm->phase);
	PI("nb", gm->numBubbles);
	PD("cf", gm->ceilingFactor);
	PB("water", gm->waterLevel);
	PB("ts", gm->touchSustained);
	PB("inf", gm->hasInfiniteBubbles);
	PI("db", gm->defaultBounces);
	PB("amb", gm->allowMiddleBounce);
	PD("cl.x", gm->currentLocation.x);
	PD("cl.y", gm->currentLocation.y);
	PD("map.w", gm->map->map_w);
	PD("map.h", gm->map->map_h);
	PI("kids", layer->nkids);

	const wn *p = gm->player;
	const wy_player *pl = PLAYER(p);
	PD("p.x", p->position.x);
	PD("p.y", p->position.y);
	PD("p.w", scaledWidth(p));
	PD("p.h", scaledHeight(p));
	PI("p.am", pl->airMode);
	PB("p.dead", pl->isDead);
	PB("p.won", pl->hasWon);
	PB("p.lat", pl->isMovingLaterally);
	PI("p.jd", pl->jumpDiff);
	PI("p.ya", pl->yAdd);
	PI("p.xa", pl->xAdd);
	PD("p.gy", pl->groundYpos);
	PD("p.dx", pl->desiredPos.x);
	PD("p.dy", pl->desiredPos.y);
	PB("p.fx", p->flipX);
	PB("p.fy", p->flipY);
	PC("p.col", p->realColor);
	PS("p.fr", frame_key(p));

	PI("b.n", gm->nprojectiles);
	for (int i = 0; i < gm->nprojectiles; i++) {
		const wn *b = gm->projectiles[i];
		const wy_projectile *pb = PROJ(b);
		char k[48];
		snprintf(k, sizeof k, "b%d.x", i); PD(k, b->position.x);
		snprintf(k, sizeof k, "b%d.y", i); PD(k, b->position.y);
		snprintf(k, sizeof k, "b%d.sx", i); PF(k, b->scaleX);
		snprintf(k, sizeof k, "b%d.sy", i); PF(k, b->scaleY);
		snprintf(k, sizeof k, "b%d.fz", i); PB(k, pb->isFrozen);
		snprintf(k, sizeof k, "b%d.mv", i); PB(k, pb->isBeingMoved);
		snprintf(k, sizeof k, "b%d.bl", i); PI(k, pb->bouncesLeft);
		snprintf(k, sizeof k, "b%d.rx", i); PD(k, pb->relativeOffset.x);
		snprintf(k, sizeof k, "b%d.ry", i); PD(k, pb->relativeOffset.y);
		snprintf(k, sizeof k, "b%d.col", i); PC(k, b->realColor);
		snprintf(k, sizeof k, "b%d.in", i); PB(k, b->parent != NULL);
	}

	PI("h.n", gm->nhazards);
	for (int i = 0; i < gm->nhazards; i++) {
		const wn *h = gm->hazards[i];
		char k[48];
		snprintf(k, sizeof k, "h%d.x", i); PD(k, h->position.x);
		snprintf(k, sizeof k, "h%d.y", i); PD(k, h->position.y);
		snprintf(k, sizeof k, "h%d.ph", i); PI(k, HAZ(h)->phase);
		snprintf(k, sizeof k, "h%d.act", i); PB(k, HAZ(h)->isActive);
		snprintf(k, sizeof k, "h%d.op", i); PI(k, h->realOpacity);
		snprintf(k, sizeof k, "h%d.col", i); PC(k, h->realColor);
		snprintf(k, sizeof k, "h%d.rot", i); PF(k, h->rotationX);
	}

	PI("c.n", gm->ncollectibles);
	for (int i = 0; i < gm->ncollectibles; i++) {
		const wn *c = gm->collectibles[i];
		char k[48];
		snprintf(k, sizeof k, "c%d.tag", i); PI(k, c->tag);
		snprintf(k, sizeof k, "c%d.x", i); PD(k, c->position.x);
		snprintf(k, sizeof k, "c%d.y", i); PD(k, c->position.y);
		snprintf(k, sizeof k, "c%d.fr", i); PS(k, frame_key(c));
	}

	PD("goal.x", gm->goal->position.x);
	PD("goal.y", gm->goal->position.y);
	PB("goal.in", gm->goal->parent != NULL);
	PB("sp.v", gm->spoutSpriteSheet->visible);
	PD("sp.x", gm->spout->position.x);
	PD("sp.y", gm->spout->position.y);
	PS("sp.fr", frame_key(gm->spout));

	const wn *hud = gm->hud;
	PB("hud", hud != NULL);
	if (hud) {
		const wy_hud *h = HUD(hud);
		PB("hud.touch", hud->touchEnabled);
		PB("hud.running", hud->isRunning);
		PD("hud.x", hud->position.x);
		PD("hud.y", hud->position.y);
		PD("hud.w", hud->contentSize.w);
		PD("hud.h", hud->contentSize.h);
		dump_label(d, "hud.name", h->label1);
		dump_label(d, "hud.score", h->scoreLabel);
		dump_label(d, "hud.resume", h->resumeLabel);
		dump_label(d, "hud.quit", h->quitLabel);
		dump_label(d, "hud.warn", h->warningLabel);
		dump_node(d, "hud.coin", h->collectibleIcon);
		PS("hud.coin.fr", frame_key(h->collectibleIcon));
		dump_node(d, "hud.pq", h->playerQuitIcon);
		PS("hud.pq.fr", frame_key(h->playerQuitIcon));
		dump_node(d, "hud.pr", h->playerResumeIcon);
		PS("hud.pr.fr", frame_key(h->playerResumeIcon));
	}

	const wn *win = gm->winScreen;
	PB("win", win != NULL);
	if (win) {
		const wy_win *w = WIN(win);
		PB("win.v", win->visible);
		PB("win.touch", win->touchEnabled);
		PB("win.running", win->isRunning);
		dump_label(d, "win.l1", w->label1);
		dump_label(d, "win.l2", w->label2);
		PI("win.kids", win->nkids);
		if (win->nkids > 2) {
			const wn *labels[7] = { w->label3, w->label4, w->label5, w->label6, w->label7, w->label8, w->label9 };
			for (int k = 0; k < 7; k++) {
				char nm[32];
				snprintf(nm, sizeof nm, "win.l%d", k + 3);
				dump_label(d, nm, labels[k]);
			}
		}
	}
}

void wy_dump_menu(void *dumper, wn *menu);       /* wy_menu.c */

static void dump_scene(dumper *d, wn *scene)
{
	if (!scene) return;
	if (scene->kind == WN_TRANSITION) {
		dump_scene(d, scene->outScene);
		dump_scene(d, scene->inScene);
		return;
	}
	snprintf(d->prefix, sizeof d->prefix, "s%d.", scene_id(d->g, scene));
	if (scene->gridActive && scene->gridOrder) {
		/* which tiles of the scene-change grid still show: tile (col, row) at [col * rows + row] */
		char tiles[160];
		int count = scene->gridCols * scene->gridRows;
		if (count > (int)sizeof tiles - 1) count = (int)sizeof tiles - 1;
		memset(tiles, '1', (size_t)count);
		tiles[count] = 0;
		for (int i = 0; i < count && i < scene->gridTilesOff; i++) tiles[scene->gridOrder[i]] = '0';
		PS("grid", tiles);
	}
	if (scene->cls == WC_MENU) {
		wy_dump_menu(d, scene);
		return;
	}
	wn *game = NULL;
	for (int i = 0; i < scene->nkids; i++)
		if (scene->kids[i] && scene->kids[i]->cls == WC_GAME) game = scene->kids[i];
	PI("scene.kids", scene->nkids);
	PB("scene.v", scene->visible);
	if (game) dump_whaley(d, game);
	else PS("kind", "other");
}

static const char *handler_name(const wn *delegate)
{
	static char buf[64];
	const wn *top = delegate;
	while (top->parent) top = top->parent;
	const char *what = delegate->cls == WC_MENU ? "menu" :
	                   delegate->cls == WC_GAME ? "game" :
	                   delegate->cls == WC_HUD ? "hud" :
	                   delegate->cls == WC_WIN ? "win" : "?";
	if (top->serial >= 0) snprintf(buf, sizeof buf, "s%d.%s", top->serial, what);
	else snprintf(buf, sizeof buf, "detached.%s", what);
	return buf;
}

void whaley_dump_state(whaley *g, void (*put)(void *ctx, const char *key, const char *value), void *ctx)
{
	dumper dd, *d = &dd;
	wn *running = g->runningScene;
	d->g = g;
	d->put = put;
	d->ctx = ctx;

	/* number the scenes first, in a fixed order */
	number_scenes(g, running);

	d->prefix[0] = 0;
	PB("dir.paused", g->dirPaused);
	PI("rng.n", g->rndCalls);
	if (running) {
		char desc[256] = "";
		describe(g, running, desc, sizeof desc);
		PS("scene", desc);
		dump_scene(d, running);
	} else {
		PS("scene", "none");
	}

	/* touch routing: who would be offered a new touch, in order */
	d->prefix[0] = 0;
	PB("td.on", g->dispatchEvents);
	char list[512] = "";
	size_t o = 0;
	for (int i = 0; i < g->nhandlers && o < sizeof list - 64; i++)
		o += (size_t)snprintf(list + o, sizeof list - o, "%s%s", o ? " " : "", handler_name(g->handlers[i]->delegate));
	PS("td.h", list);

	dump_game_state(d);
}

/* for wy_menu.c */
void wy_dump_put(void *dumper_, const char *key, const char *fmt, ...)
{
	dumper *d = dumper_;
	char v[1100], k[160];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(v, sizeof v, fmt, ap);
	va_end(ap);
	snprintf(k, sizeof k, "%s%s", d->prefix, key);
	d->put(d->ctx, k, v);
}
