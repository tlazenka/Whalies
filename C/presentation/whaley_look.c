/*
 * Whaley -- the look of 2026 (see whaley_look.h).
 *
 * What a face, a flame or a drop of water does is decided by the three
 * headers beside this file; here they are fed from the core's level views and
 * their answers put into its draw list.  Only operations every platform
 * rounds alike are used, so that the Scala port's look can be compared with
 * this one bit for bit.
 */
#include "whaley_look.h"

#include <stdlib.h>
#include <string.h>

#include "WhaleyExpressionPolicy.h"
#include "WhaleyFlameMotion.h"
#include "WhaleyJumpTrail.h"

#define FACES_A_BANK 9                 /* a row of faces: three banks, one per frame of the whale's animation */
#define FACE_SIZE 32

/* Today's images.  "whaleland-x" takes the place of the core's "x". */
static const char *const new_images[] = {
	"whaleland-tileset.png", "whaleland-tileset2.png", "whaleland-tileset3.png",
	"whaleland-flame01.png", "whaleland-flame02.png", "whaleland-spout.png",
	"whaley-expressions.png", "whaley-win-expressions.png"
};
enum { REPLACEMENTS = 6, FACES = 6, WINNERS_FACES = 7, NEW_IMAGES = 8 };

typedef struct {                       /* a level scene on screen */
	int scene;                     /* whaley_level_view.scene */
	int still_there;
	unsigned long updates;
	WhaleyExpressionState mood;
	WhaleyExpressionFrame face;
	WhaleyJumpTrail trail;
	double dance;                  /* the flames' clock */
	WhaleyTrailSurface *surfaces;  /* what water lands on, from the highest to the lowest */
	int nsurfaces;
	whaley_flame_view *flames;
	int nflames;
} watched;

struct whaley_look {
	bool reduced_motion;
	watched **levels;
	int nlevels, caplevels;
	whaley_draw *draws;
	int ndraws, capdraws;
	WhaleyExpressionTarget *targets;
	WhaleyExpressionEvent *events;
	int captargets, capevents;
};

/* an array with room for at least n elements */
static void *room(void *array, int *cap, int n, size_t size)
{
	if (n <= *cap && array) return array;
	*cap = n > *cap * 2 ? n : *cap * 2;
	array = whaley_memory(array, size * (size_t)(*cap ? *cap : 1));
	if (!array) abort();
	return array;
}

static void *zeroed(size_t size)
{
	void *p = whaley_memory(NULL, size);
	if (!p) abort();
	return memset(p, 0, size);
}

whaley_look *whaley_look_create(void) { return zeroed(sizeof(whaley_look)); }

static void forget(watched *w)
{
	whaley_memory(w->surfaces, 0);
	whaley_memory(w->flames, 0);
	whaley_memory(w, 0);
}

void whaley_look_destroy(whaley_look *look)
{
	if (!look) return;
	for (int i = 0; i < look->nlevels; i++) forget(look->levels[i]);
	whaley_memory(look->levels, 0);
	whaley_memory(look->draws, 0);
	whaley_memory(look->targets, 0);
	whaley_memory(look->events, 0);
	whaley_memory(look, 0);
}

void whaley_look_set_reduced_motion(whaley_look *look, int on) { look->reduced_motion = on != 0; }

/* ---- the images ---- */

int whaley_look_texture_count(void) { return whaley_texture_count() + NEW_IMAGES; }

const char *whaley_look_texture_file(int texture)
{
	int extra = texture - whaley_texture_count();
	if (extra < 0) return whaley_texture_file(texture);
	return extra < NEW_IMAGES ? new_images[extra] : NULL;
}

int whaley_look_texture_unsmoothed(int texture)
{
	const char *file = whaley_look_texture_file(texture);
	return file && (strstr(file, "tileset") || strstr(file, "expressions"));
}

static int replacement(int texture)
{
	const char *file = whaley_texture_file(texture);
	for (int i = 0; file && i < REPLACEMENTS; i++)
		if (!strcmp(new_images[i] + strlen("whaleland-"), file)) return whaley_texture_count() + i;
	return texture;
}

/* ---- looking on ---- */

/* The bottom edge of a ground tile and the top edge of a wall that nothing
 * stands on hold water.  Neighbours at one height make one ledge, so that a
 * puddle ends where the ledge does. */
static void find_surfaces(watched *w, int level)
{
	whaley_tilemap map;
	int cap = 0;
	whaley_level_tilemap(level, &map);
	for (int y = map.map_h; y >= 0; y--) {
		int start = -1;
		for (int x = 0; x <= map.map_w; x++) {
			bool exposed = false;
			if (x < map.map_w) {
				int above = y < map.map_h ? map.meta[(map.map_h - 1 - y) * map.map_w + x] : 0;
				int below = y > 0 ? map.meta[(map.map_h - y) * map.map_w + x] : 0;
				exposed = above != map.wall && (above == map.ground || below == map.wall);
			}
			if (exposed && start < 0) start = x;
			if (!exposed && start >= 0) {
				w->surfaces = room(w->surfaces, &cap, w->nsurfaces + 1, sizeof *w->surfaces);
				WhaleyTrailSurface *s = &w->surfaces[w->nsurfaces++];
				s->left = (double)start * map.tile_w;
				s->right = (double)x * map.tile_w;
				s->y = (double)y * map.tile_h;
				start = -1;
			}
		}
	}
}

static bool surface_below(void *context, double x, double from_bottom, double to_bottom, WhaleyTrailSurface *surface)
{
	const watched *w = context;
	for (int i = 0; i < w->nsurfaces; i++) {
		const WhaleyTrailSurface *s = &w->surfaces[i];
		if (x >= s->left && x < s->right && from_bottom >= s->y - 1e-9 && to_bottom <= s->y + 1e-9) {
			*surface = *s;
			return true;
		}
	}
	return false;
}

static watched *find(whaley_look *look, int scene)
{
	for (int i = 0; i < look->nlevels; i++)
		if (look->levels[i]->scene == scene) return look->levels[i];
	return NULL;
}

static watched *meet(whaley_look *look, const whaley_level_view *v)
{
	watched *w = zeroed(sizeof *w);
	w->scene = v->scene;
	w->mood.previous.x = v->x;
	w->mood.previous.y = v->y;
	w->mood.hasPrevious = true;
	w->face.row = WhaleyExpressionNeutral;
	w->face.column = 4;                /* looking straight ahead */
	find_surfaces(w, v->level);
	int cap = 0;
	w->flames = room(NULL, &cap, v->nflames, sizeof *w->flames);
	look->levels = room(look->levels, &look->caplevels, look->nlevels + 1, sizeof *look->levels);
	look->levels[look->nlevels++] = w;
	return w;
}

/* the level's rules have run once more */
static void observe(whaley_look *look, watched *w, const whaley_level_view *v)
{
	bool playing = !v->dead && !v->won, jumped = false;

	w->dance = WhaleyFlameAdvance(w->dance, v->seconds, !playing);

	int nevents = 0;
	look->events = room(look->events, &look->capevents, v->ncontacts + v->coins_taken, sizeof *look->events);
	for (int i = 0; i < v->ncontacts; i++) {
		const whaley_contact *c = &v->contacts[i];
		WhaleyExpressionEvent *e = &look->events[nevents++];
		e->kind = c->jumped ? WhaleyExpressionJump : WhaleyExpressionBounce;
		e->identifier = (uint64_t)c->bubble;
		e->side = c->side;
		if (c->jumped) jumped = true;
	}
	for (int i = 0; i < v->coins_taken; i++) {
		WhaleyExpressionEvent *e = &look->events[nevents++];
		e->kind = WhaleyExpressionCollect;
		e->identifier = 0;
		e->side = 0;
	}

	WhaleyTrailAdvanceWithSurfaces(&w->trail, (WhaleyTrailPoint){ v->x, v->y }, v->seconds,
	                               v->air_mode != WHALEY_GROUNDED, playing, jumped, false, look->reduced_motion,
	                               surface_below, w);

	int ntargets = 0;
	look->targets = room(look->targets, &look->captargets, v->nflames + v->ncoins, sizeof *look->targets);
	for (int i = 0; i < v->nflames; i++) {
		WhaleyExpressionTarget *t = &look->targets[ntargets++];
		t->kind = WhaleyExpressionHazard;
		t->identifier = (uint64_t)i;
		t->point.x = v->flames[i].x;
		t->point.y = v->flames[i].y;
		t->active = v->flames[i].active != 0;
	}
	for (int i = 0; i < v->ncoins; i++) {
		WhaleyExpressionTarget *t = &look->targets[ntargets++];
		t->kind = WhaleyExpressionCoin;
		t->identifier = (uint64_t)v->coins[i].id;
		t->point.x = v->coins[i].x;
		t->point.y = v->coins[i].y;
		t->active = true;
	}
	int status = v->dead ? WhaleyExpressionDead : v->won ? WhaleyExpressionWon : WhaleyExpressionPlaying;
	w->face = WhaleyExpressionStep(&w->mood, (WhaleyExpressionPoint){ v->x, v->y }, v->facing_left != 0,
	                               v->air_mode == WHALEY_GROUNDED, status, look->targets, (size_t)ntargets,
	                               look->events, (size_t)nevents);
}

void whaley_look_watch(whaley_look *look, whaley *g)
{
	whaley_level_view views[8];
	int n = whaley_level_views(g, views, 8);
	for (int i = 0; i < look->nlevels; i++) look->levels[i]->still_there = 0;
	for (int i = 0; i < n; i++) {
		const whaley_level_view *v = &views[i];
		watched *w = find(look, v->scene);
		if (!w) w = meet(look, v);
		w->still_there = 1;
		if (w->updates != v->updates) {
			w->updates = v->updates;
			observe(look, w, v);
		}
		w->nflames = v->nflames;
		if (v->nflames) memcpy(w->flames, v->flames, sizeof *w->flames * (size_t)v->nflames);
	}
	int kept = 0;
	for (int i = 0; i < look->nlevels; i++) {
		if (look->levels[i]->still_there) look->levels[kept++] = look->levels[i];
		else forget(look->levels[i]);
	}
	look->nlevels = kept;
}

/* ---- the draw list ---- */

static whaley_draw *put(whaley_look *look, const whaley_draw *d)
{
	look->draws = room(look->draws, &look->capdraws, look->ndraws + 1, sizeof *look->draws);
	look->draws[look->ndraws] = *d;
	return &look->draws[look->ndraws++];
}

/* The water behind everything a level's map holds: solid squares in the map's
 * own space, for which the list's tiles have the transform. */
static void put_trail(whaley_look *look, const watched *w, const whaley_draw *list, int from, int n)
{
	WhaleyTrailMark marks[WhaleyTrailMarkCapacity];
	size_t count = WhaleyTrailMarks(&w->trail, marks);
	const whaley_draw *tiles = NULL;
	for (int i = from; count && !tiles && i < n; i++)
		if (list[i].role == WHALEY_ROLE_TILES && list[i].scene == w->scene) tiles = &list[i];
	if (!tiles) return;
	for (size_t i = 0; i < count; i++) {
		const WhaleyTrailMark *m = &marks[i];
		whaley_draw *d = put(look, tiles);
		d->type = WHALEY_DRAW_RECT;
		d->texture = -1;
		d->level = -1;
		d->role = WHALEY_ROLE_NONE;
		d->x = (float)(m->center.x - m->width / 2);
		d->y = (float)(m->center.y - m->height / 2);
		d->w = (float)m->width;
		d->h = (float)m->height;
		d->red = m->red;
		d->green = m->green;
		d->blue = m->blue;
		d->alpha = (unsigned char)floor(fmax(0, fmin(1, m->alpha)) * 255 + 0.5);
	}
}

/* A flame keeps its place, size and brightness; how it is turned is the
 * dance's.  (The poses are multiples of thirty degrees.) */
static void pose_flame(whaley_draw *d, const whaley_draw *tiles, const watched *w, bool reduced_motion)
{
	static const double cosine[12] = {
		1, 0.8660254037844386, 0.5, 0, -0.5, -0.8660254037844386,
		-1, -0.8660254037844386, -0.5, 0, 0.5, 0.8660254037844386
	};
	if (d->role_index >= w->nflames) return;
	WhaleyFlamePose pose = WhaleyFlamePoseAt((size_t)d->role_index, w->dance, reduced_motion);
	int step = (int)(pose.clockwiseDegrees / 30);
	double c = cosine[((step % 12) + 12) % 12], s = cosine[((step % 12) + 12 + 9) % 12];      /* sin x = cos(x - 90) */
	double x = w->flames[d->role_index].x + pose.offsetX, y = w->flames[d->role_index].y;
	double left = -(double)d->w / 2, bottom = -(double)d->h / 2;
	/* the map's transform is a translation */
	d->a = c;
	d->b = -s;
	d->c = s;
	d->d = c;
	d->tx = tiles->tx + x + (c * left + s * bottom);
	d->ty = tiles->ty + y + (-s * left + c * bottom);
}

const whaley_draw *whaley_look_draw_list(whaley_look *look, const whaley *g, int *count)
{
	int n;
	const whaley_draw *list = whaley_draw_list(g, &n), *tiles = NULL;
	look->ndraws = 0;
	for (int i = 0; i < n; i++) {
		const whaley_draw *d = &list[i];
		if (d->role == WHALEY_ROLE_TITLE_BUBBLE) continue;
		const watched *w = d->scene ? find(look, d->scene) : NULL;
		whaley_draw *out = put(look, d);
		if (d->role == WHALEY_ROLE_TILES) tiles = d;
		switch (d->role) {
		case WHALEY_ROLE_PAINTING:
			if (w) put_trail(look, w, list, i, n);
			break;
		case WHALEY_ROLE_TILES:
		case WHALEY_ROLE_SPOUT:
			out->texture = replacement(d->texture);
			break;
		case WHALEY_ROLE_FLAME:
			out->texture = replacement(d->texture);
			if (w && tiles && tiles->scene == d->scene) pose_flame(out, tiles, w, look->reduced_motion);
			break;
		case WHALEY_ROLE_WHALE:
			if (!w) break;
			out->texture = whaley_texture_count()
			             + (strcmp(whaley_texture_file(d->texture), "player-win.png") ? FACES : WINNERS_FACES);
			out->src_x = (float)((d->role_index * FACES_A_BANK + w->face.column) * FACE_SIZE);
			out->src_y = (float)(w->face.row * FACE_SIZE);
			break;
		case WHALEY_ROLE_SCANLINES:
			out->alpha = (unsigned char)(d->alpha / 2 + 1);        /* 128 for 255 */
			break;
		case WHALEY_ROLE_WATER:
			out->alpha = (unsigned char)(d->alpha / 2);            /* 64 for 128 */
			break;
		default:
			break;
		}
	}
	if (count) *count = look->ndraws;
	return look->draws;
}
