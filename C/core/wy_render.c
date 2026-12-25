/*
 * Whaley portable core -- -[CCNode visit] and what the nodes draw.
 *
 * Visiting is not only drawing: it is where cocos2d sorts children and
 * resets their arrival order, so it runs for every frame exactly as in the
 * original.  What a front end has to put on screen comes out as a flat,
 * back-to-front list of quads.
 */
#include "wy_game.h"
#include "wy_particles.h"

#include <stdlib.h>
#include <string.h>

static whaley_draw *draw_new(whaley *g, int type)
{
	if (g->ndraws == g->capdraws) {
		g->capdraws = g->capdraws ? g->capdraws * 2 : 512;
		g->draws = realloc(g->draws, sizeof(whaley_draw) * (size_t)g->capdraws);
		if (!g->draws) abort();
	}
	whaley_draw *d = &g->draws[g->ndraws++];
	memset(d, 0, sizeof *d);
	d->type = type;
	d->texture = -1;
	d->level = -1;
	d->red = d->green = d->blue = d->alpha = 255;
	d->a = d->d = 1;
	d->scene = g->drawnScene;
	return d;
}

static void set_transform(whaley_draw *d, waff t)
{
	d->a = t.a;
	d->b = t.b;
	d->c = t.c;
	d->d = t.d;
	d->tx = t.tx;
	d->ty = t.ty;
}

/* The quad of a CCSprite (-setTextureRect:rotated:untrimmedSize:) */
static void draw_sprite(whaley *g, const wn *s, waff t)
{
	if (s->tex < 0) return;
	whaley_draw *d = draw_new(g, WHALEY_DRAW_QUAD);
	wpt relativeOffset = s->unflippedOffset;
	if (s->flipX) relativeOffset.x = -relativeOffset.x;
	if (s->flipY) relativeOffset.y = -relativeOffset.y;
	d->texture = s->tex;
	d->src_x = (float)s->rect.o.x;
	d->src_y = (float)s->rect.o.y;
	d->src_w = (float)s->rect.s.w;
	d->src_h = (float)s->rect.s.h;
	d->flip_x = s->flipX;
	d->flip_y = s->flipY;
	d->x = (float)(relativeOffset.x + (s->contentSize.w - s->rect.s.w) / 2);
	d->y = (float)(relativeOffset.y + (s->contentSize.h - s->rect.s.h) / 2);
	d->w = (float)s->rect.s.w;
	d->h = (float)s->rect.s.h;
	set_transform(d, t);
	d->red = s->displayedColor.r;
	d->green = s->displayedColor.g;
	d->blue = s->displayedColor.b;
	d->alpha = s->displayedOpacity;
	d->additive = s->additive;
	d->role = s->role;
	d->role_index = s->role == WHALEY_ROLE_WHALE ? wy_whale_frame(s->frame) : s->roleIndex;
}

static void visit(whaley *g, wn *n, waff parent);

/* -[CCTiledGrid3D ...] as CCTurnOffTiles leaves it: which tiles still show */
static void grid_begin(whaley *g, const wn *n)
{
	int count = n->gridCols * n->gridRows;
	unsigned char *on = wy_alloc((size_t)count + 1);
	memset(on, 1, (size_t)count);
	for (int i = 0; i < count && i < n->gridTilesOff; i++) on[n->gridOrder[i]] = 0;
	if (g->ngridFlags == g->capgridFlags) {
		g->capgridFlags = g->capgridFlags ? g->capgridFlags * 2 : 4;
		g->gridFlags = realloc(g->gridFlags, sizeof(unsigned char *) * (size_t)g->capgridFlags);
		if (!g->gridFlags) abort();
	}
	g->gridFlags[g->ngridFlags++] = on;
	whaley_draw *d = draw_new(g, WHALEY_DRAW_GRID_BEGIN);
	d->grid_cols = n->gridCols;
	d->grid_rows = n->gridRows;
	d->grid_on = on;
}

static void visit(whaley *g, wn *n, waff parent)
{
	if (!n) return;
	/* quick return if not visible. children won't be drawn. */
	if (!n->visible) return;

	int outerScene = g->drawnScene;
	if (n->levelScene) g->drawnScene = n->levelScene;

	bool grid = n->gridActive && n->gridOrder;
	if (grid) grid_begin(g, n);

	waff t = wy_aff_concat(wy_node_to_parent(n), parent);

	switch (n->kind) {
	case WN_BATCH:
	case WN_LABEL:
		/* -[CCSpriteBatchNode visit]: the children are drawn by the batch
		 * and are not visited themselves */
		wy_sort_all_children(n);
		for (int i = 0; i < n->nkids; i++) {
			const wn *c = n->kids[i];
			if (!c || !c->visible) continue;
			draw_sprite(g, c, wy_aff_concat(wy_node_to_parent(c), t));
		}
		break;

	case WN_TRANSITION:
		/* -[CCTransitionScene draw]; CCTransitionTurnOffTiles puts the
		 * incoming scene underneath */
		visit(g, n->inScene, t);
		visit(g, n->outScene, t);
		break;

	default: {
		int i = 0;
		wy_sort_all_children(n);
		for (; i < n->nkids; i++) {
			wn *c = n->kids[i];
			if (c && c->zOrder < 0) visit(g, c, t);
			else break;
		}
		/* [self draw] */
		if (n->kind == WN_SPRITE) {
			draw_sprite(g, n, t);
		} else if (n->kind == WN_LAYERCOLOR) {
			whaley_draw *d = draw_new(g, WHALEY_DRAW_RECT);
			d->w = (float)n->contentSize.w;
			d->h = (float)n->contentSize.h;
			set_transform(d, t);
			d->red = n->displayedColor.r;
			d->green = n->displayedColor.g;
			d->blue = n->displayedColor.b;
			d->alpha = n->displayedOpacity;
			d->role = n->role;
		} else if (n->kind == WN_PARTICLES) {
			/* -[CCParticleSystemQuad draw]: the quads the last update left */
			const wy_pquad *q;
			int count = wy_particles_quads(n, &q);
			for (int k = 0; k < count; k++) {
				whaley_draw *d = draw_new(g, WHALEY_DRAW_QUAD);
				d->texture = n->tex;
				d->src_w = (float)wy_textures[n->tex].width;
				d->src_h = (float)wy_textures[n->tex].height;
				d->x = q[k].x0;
				d->y = q[k].y0;
				d->w = q[k].x1 - q[k].x0;
				d->h = q[k].y1 - q[k].y0;
				set_transform(d, t);
				d->red = q[k].straight_r;
				d->green = q[k].straight_g;
				d->blue = q[k].straight_b;
				d->alpha = q[k].a;
				d->additive = 1;
			}
		} else if (n->kind == WN_TILEMAP && n->level) {
			whaley_draw *d = draw_new(g, WHALEY_DRAW_TILEMAP);
			d->level = (int)(n->level - wy_levels);
			d->texture = n->level->bg_tex;
			d->role = WHALEY_ROLE_TILES;
			d->w = (float)n->contentSize.w;
			d->h = (float)n->contentSize.h;
			set_transform(d, t);
		}
		for (; i < n->nkids; i++) visit(g, n->kids[i], t);
		break;
	}
	}

	/* reset for next frame */
	n->orderOfArrival = 0;

	if (grid) draw_new(g, WHALEY_DRAW_GRID_END);
	g->drawnScene = outerScene;
}

void wy_visit(whaley *g, wn *root)
{
	waff identity = { 1, 0, 0, 1, 0, 0 };
	g->ndraws = 0;
	g->drawnScene = 0;
	for (int i = 0; i < g->ngridFlags; i++) free(g->gridFlags[i]);
	g->ngridFlags = 0;
	visit(g, root, identity);
}

const whaley_draw *whaley_draw_list(const whaley *g, int *count)
{
	if (count) *count = g->ndraws;
	return g->draws;
}
