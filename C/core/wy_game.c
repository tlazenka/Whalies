/*
 * Whaley portable core -- the level scene.
 *
 * A port of WhaleyScene.m together with Helpers.m, Player.m, Projectile.m,
 * Collectible.m and Hazard.m.  Statement order and arithmetic follow the
 * originals; comments point at what is being ported, not at how the game
 * "should" work.
 */
#include "wy_game.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* WhaleyScene.m constants */
#define ReallySmallScale 0L               /* const NSInteger ReallySmallScale = 0.1; */
#define CloseBubbleDivisor 16
/* TouchBubbleFudgeOffset 5 is in the world: WHALEY_WORLD_BUBBLE_REACH */
#define BackgroundZorder 1
#define CoinZorder 0
#define FlameZorder 3
#define PlayerZorder 2
#define BubbleZorder 4
#define MAX_BUBBLES 500
#define FLAME_DIMMED 100
#define FLAME_OPAQUE 230
#define CEILING_Y_POS 90.0
#define WaterLevelStart 4
#define MIDDLE_BOUNCE_RANGE 6

/* ======================================================================
 * Helpers.m
 * ====================================================================== */

wrc wy_sprite_rectangle(const wn *sprite)
{
	if (!sprite) return wr(0, 0, 0, 0);
	return wr(sprite->position.x, sprite->position.y,
	          sprite->contentSize.w * sprite->scaleX, sprite->contentSize.h * sprite->scaleY);
}

wpt wy_sprite_center(const wn *sprite)
{
	return wp(sprite->position.x + ((sprite->contentSize.w * sprite->scaleX) / 2),
	          sprite->position.y + ((sprite->contentSize.h * sprite->scaleY) / 2));
}

static cgf clamp(cgf value, cgf min, cgf max)
{
	cgf result = value;
	if (value > max) result = max;
	if (value < min) result = min;
	return result;
}

bool wy_rect_intersects_circle(wrc rect, wrc circle, long radiusOffset, long rectWidthOffset, long rectHeightOffset)
{
	cgf radius = (circle.s.w / 2.0f) + radiusOffset;
	cgf circleMiddleX = circle.o.x;
	cgf circleMiddleY = circle.o.y;
	cgf closestX = clamp(circleMiddleX, rect.o.x - rectWidthOffset, rect.o.x + rect.s.w + rectWidthOffset - 1);
	cgf closestY = clamp(circleMiddleY, rect.o.y - rectHeightOffset, rect.o.y + rect.s.h + rectHeightOffset - 1);
	cgf distanceX = circleMiddleX - closestX;
	cgf distanceY = circleMiddleY - closestY;
	cgf distanceSquared = (distanceX * distanceX) + (distanceY * distanceY);
	if (radius < -1) return false;            /* only in a world of somebody's own: here it is at least -1, for a bubble that has just been made */
	return distanceSquared < (radius * radius);
}

static cgf distance_between_points(wpt point1, wpt point2)
{
	cgf dx = point2.x - point1.x;
	cgf dy = point2.y - point1.y;
	return sqrt((dx * dx) + (dy * dy));
}

static bool circle_intersects_circle(wrc circle1, wrc circle2, long radius1Offset, long radius2Offset, long range)
{
	cgf radius1 = (circle1.s.w / 2.0f) + radius1Offset;
	cgf radius2 = (circle2.s.w / 2.0f) + radius2Offset;
	wpt middle1 = wp(circle1.o.x, circle1.o.y);
	wpt middle2 = wp(circle2.o.x, circle2.o.y);
	return distance_between_points(middle1, middle2) < (radius1 + radius2 - range);
}

/* CoreGraphics.  The sources do not define two edge cases; like the
 * reference harness the port takes: minimum edges inside, maximum edges
 * outside for points; rectangles that only share an edge do not intersect. */
static wrc rect_standardize(wrc r)
{
	if (r.s.w < 0) { r.o.x += r.s.w; r.s.w = -r.s.w; }
	if (r.s.h < 0) { r.o.y += r.s.h; r.s.h = -r.s.h; }
	return r;
}

bool wy_rect_contains_point(wrc r, wpt p)
{
	r = rect_standardize(r);
	return p.x >= r.o.x && p.x < r.o.x + r.s.w && p.y >= r.o.y && p.y < r.o.y + r.s.h;
}

bool wy_rect_intersects_rect(wrc a, wrc b)
{
	a = rect_standardize(a);
	b = rect_standardize(b);
	if (a.o.x + a.s.w <= b.o.x) return false;
	if (b.o.x + b.s.w <= a.o.x) return false;
	if (a.o.y + a.s.h <= b.o.y) return false;
	if (b.o.y + b.s.h <= a.o.y) return false;
	return true;
}

/* +tileCoordForPosition:withTileMap: */
static void tile_coord_for_position(const wy_levelinfo *map, wpt position, cgf *tx, cgf *ty)
{
	long x = (long)(position.x / (cgf)map->tile_w);
	long y = (long)((((cgf)map->map_h * (cgf)map->tile_h) - position.y - 1) / (cgf)map->tile_h);
	*tx = (cgf)x;
	*ty = (cgf)y;
}

static bool is_ypos_exactly_on_tile(const wy_levelinfo *map, wpt position)
{
	return (((long)position.y) % ((long)map->tile_h)) == 0;
}

static bool is_xpos_exactly_on_tile(const wy_levelinfo *map, wpt position)
{
	return (((long)position.x) % ((long)map->tile_w)) == 0;
}

/* +isAtHelper:...: is there a Meta tile at (tx, ty) carrying the property?
 * -[CCTMXLayer tileGIDAt:] indexes its array without a bounds check in a
 * release build; outside the map the original reads whatever lies beyond
 * the buffer.  The port treats that as "no tile". */
static bool is_at_helper(const wy_levelinfo *map, cgf tx, cgf ty, int gid)
{
	long idx = (long)(tx + ty * (cgf)map->map_w);
	if (idx < 0 || idx >= (long)map->map_w * map->map_h) return false;
	return map->meta[idx] == gid;
}

/* +isAt:withTileMap:withLayer:withKey:withValue:withDx:withDy: -> [result count] > 0 */
static bool is_at(const wy_levelinfo *map, wpt position, int gid, long dx, long dy)
{
	wpt tempPosition = wp(position.x + dx, position.y + dy);
	int count = 0;
	cgf tx, ty;

	tile_coord_for_position(map, tempPosition, &tx, &ty);
	if (is_at_helper(map, tx, ty, gid)) count++;

	tile_coord_for_position(map, tempPosition, &tx, &ty);
	if ((!is_xpos_exactly_on_tile(map, tempPosition)) && (tx < (map->map_w - 1))) tx++;
	if (is_at_helper(map, tx, ty, gid)) count++;

	tile_coord_for_position(map, tempPosition, &tx, &ty);
	if ((!is_ypos_exactly_on_tile(map, tempPosition)) && (ty > 0)) ty--;
	if (is_at_helper(map, tx, ty, gid)) count++;

	tile_coord_for_position(map, tempPosition, &tx, &ty);
	if ((!is_xpos_exactly_on_tile(map, tempPosition)) && (tx < (map->map_w - 1))) tx++;
	if ((!is_ypos_exactly_on_tile(map, tempPosition)) && (ty > 0)) ty--;
	if (is_at_helper(map, tx, ty, gid)) count++;

	return count > 0;
}

/* +setViewpointCenter:...withDamping:adjustY:YES forceCenter:YES */
static void set_viewpoint_center(whaley *g, wpt position, wn *layer, const wy_levelinfo *map, bool hasDamping)
{
	wsz winSize = g->winSize;
	cgf mapW = (cgf)map->map_w * (cgf)map->tile_w, mapH = (cgf)map->map_h * (cgf)map->tile_h;
	long x = (long)WY_MAX(position.x, winSize.w / 2);
	long y = (long)WY_MAX(position.y, winSize.h / 2);
	x = (long)WY_MIN(x, mapW - (winSize.w / 2));
	y = (long)WY_MIN(y, mapH - (winSize.h / 2));
	wpt actualPosition = wp((cgf)x, (cgf)y);
	wpt centerOfView = wp(winSize.w / 2, winSize.h / 2);
	wpt viewPoint = wp(centerOfView.x - actualPosition.x, centerOfView.y - actualPosition.y);
	if (hasDamping) {
		cgf damping = 0.1f;
		wpt d = wp(viewPoint.x - layer->position.x, viewPoint.y - layer->position.y);
		layer->position = wp(layer->position.x + d.x * damping, layer->position.y + d.y * damping);
	} else {
		layer->position = viewPoint;
	}
}

/* ======================================================================
 * Player.m, Collectible.m, Projectile.m
 * ====================================================================== */

/* +[Player initDefaults:].  The initializer's parameters are declared BOOL:
 * in the 64-bit build the jump difference 2 and the speeds NormYspd and
 * NormXspd all arrive as 1. */
wn *wy_player_new(whaley *g)
{
	bool win = g->gs.levelsAchieved > NumLevels;
	wn *player = wy_sprite_new_frame(g, win ? WY_FRAME_PLAYER_WIN1 : WY_FRAME_PLAYER1);
	wy_player *p = wy_alloc(sizeof *p);
	player->data = p;
	player->cls = WC_PLAYER;
	p->airMode = (bool)GROUNDED;
	p->isMovingLaterally = false;
	p->jumpDiff = (bool)2;
	p->yAdd = (bool)NormYspd;
	p->xAdd = (bool)NormXspd;
	p->groundYpos = 0;
	p->desiredPos = wp(0, 0);
	wy_set_anchor(player, wp(0, 0));
	p->isDead = false;
	p->hasWon = false;

	int frames[3];
	if (win) { frames[0] = WY_FRAME_PLAYER_WIN1; frames[1] = WY_FRAME_PLAYER_WIN2; frames[2] = WY_FRAME_PLAYER_WIN3; }
	else { frames[0] = WY_FRAME_PLAYER1; frames[1] = WY_FRAME_PLAYER2; frames[2] = WY_FRAME_PLAYER3; }
	wy_run_action(player, wy_repeat_forever(wy_animate(frames, 3, 0.25f)));
	return player;
}

int wy_whale_frame(int frame)
{
	switch (frame) {
	case WY_FRAME_PLAYER2: case WY_FRAME_PLAYER_WIN2: return 1;
	case WY_FRAME_PLAYER3: case WY_FRAME_PLAYER_WIN3: return 2;
	default: return 0;
	}
}

wn *wy_collectible_new(whaley *g)
{
	static const int frames[8] = {
		WY_FRAME_COIN1, WY_FRAME_COIN2, WY_FRAME_COIN3, WY_FRAME_COIN4,
		WY_FRAME_COIN5, WY_FRAME_COIN6, WY_FRAME_COIN7, WY_FRAME_COIN8
	};
	wn *c = wy_sprite_new_frame(g, WY_FRAME_COIN1);
	c->cls = WC_COLLECTIBLE;
	wy_run_action(c, wy_repeat_forever(wy_animate(frames, 8, 0.1f)));
	return c;
}

/* +[Projectile initWithFile:withIsFrozen:withSizeMode:withIsBeingMoved:withBouncesLeft:] */
static wn *projectile_new(whaley *g, int tex, bool f, cgf s, bool m, long b)
{
	wn *n = wy_sprite_new_file(g, tex);
	wy_projectile *p = wy_alloc(sizeof *p);
	n->data = p;
	n->cls = WC_PROJECTILE;
	p->isFrozen = f;
	/* -setSizeMode: */
	p->sizeMode = s;
	n->scaleX = (float)s;
	n->scaleY = (float)s;
	p->isBeingMoved = m;
	p->bouncesLeft = b;
	return n;
}

/* ======================================================================
 * WhaleyScene.m
 * ====================================================================== */

static void game_loop(wn *self, double dt);
static void switch_phase(wn *self, double dt);
static void play_bg(wn *self, double dt);
static bool player_is_resting_on_ground_tile(wy_game *gm);
static const wy_touch_vt game_touch;
static void game_dealloc(wn *self);
static void game_free(wn *self);

/* The original copies its arrays into a temporary NSMutableArray before
 * walking them, and that array keeps its elements alive until the walk is
 * over, even the ones removed from the level meanwhile. */
static wn **temp_array(int capacity)
{
	return wy_alloc(sizeof(wn *) * (size_t)(capacity + 1));
}

static void temp_add(wn **array, int *n, wn *node)
{
	array[(*n)++] = node;
	wy_retain(node);
}

static void temp_release(wn **array, int n)
{
	for (int i = 0; i < n; i++) wy_release(array[i]);
	wy_free(array);
}

static void projectiles_add(wy_game *gm, wn *p)
{
	if (gm->nprojectiles == gm->capprojectiles) {
		gm->capprojectiles = gm->capprojectiles ? gm->capprojectiles * 2 : 16;
		gm->projectiles = wy_resize(gm->projectiles, sizeof(wn *) * (size_t)gm->capprojectiles);
	}
	gm->projectiles[gm->nprojectiles++] = p;
	wy_retain(p);
	PROJ(p)->serial = ++gm->nextBubble;
}

/* for whaley_level_views(): the whale met a bubble */
static void note_contact(wy_game *gm, const wn *projectile, bool jumped, bool external)
{
	if (gm->ncontacts == gm->capcontacts) {
		gm->capcontacts = gm->capcontacts ? gm->capcontacts * 2 : 8;
		gm->contacts = wy_resize(gm->contacts, sizeof *gm->contacts * (size_t)gm->capcontacts);
	}
	cgf horizontal = wy_sprite_center(gm->player).x - projectile->position.x;
	whaley_contact *c = &gm->contacts[gm->ncontacts++];
	c->bubble = PROJ(projectile)->serial;
	c->side = horizontal < 0 ? -1 : horizontal > 0 ? 1 : gm->player->flipX ? -1 : 1;
	c->jumped = jumped;
	c->external = external;
	c->remaining_uses = (int)PROJ(projectile)->bouncesLeft;
	c->popped = c->remaining_uses == 0;
}

/* -initWithLevel:withGameMode: */
static wn *game_layer_new(whaley *g, wy_level *level, long gameMode)
{
	wn *self = wy_layer_new(g);
	wy_game *gm = wy_alloc(sizeof *gm);
	self->data = gm;
	self->cls = WC_GAME;
	self->touch = &game_touch;
	self->on_dealloc = game_dealloc;
	self->on_free = game_free;
	gm->layer = self;
	gm->level = level;

	gm->waterLevel = (level->num >= WaterLevelStart);

	wy_emit(g, WHALEY_EV_MUSIC_PAUSE, 0, 0, 0);
	wy_set_touch_enabled(self, !g->embedded);
	gm->touchSustained = false;
	gm->isPaused = false;
	gm->phase = 0;
	gm->currentLocation = wp(-1, -1);

	if (level->checkpointIndex == -1) level->gameMode = gameMode;
	gm->defaultBounces = (level->gameMode == WY_EXTRA_BOUNCE) ? (3) : (2);
	gm->allowMiddleBounce = (level->gameMode == WY_EXTRA_BOUNCE);

	if (g->gs.levelsAchieved > NumLevels) {
		gm->hasInfiniteBubbles = true;
		gm->allowMiddleBounce = true;
	} else {
		gm->hasInfiniteBubbles = false;
	}

	gm->mapIndex = (g->isiPhone5 ? WY_NUM_LEVELS : 0) + (int)(level->num - 1);
	gm->map = &wy_levels[gm->mapIndex];
	const wy_levelinfo *map = gm->map;

	gm->tileMap = wy_node_new(g, WN_TILEMAP);
	gm->tileMap->level = map;
	wy_set_content_size(gm->tileMap, ws((cgf)map->map_w * map->tile_w, (cgf)map->map_h * map->tile_h));
	wy_set_anchor(gm->tileMap, wp(0, 0));
	wy_set_position(gm->tileMap, wp(0, 0));
	wy_add_child(self, gm->tileMap, BackgroundZorder, gm->tileMap->tag);

	wn *playerSpriteSheet = wy_node_new(g, WN_BATCH);
	playerSpriteSheet->tex = gm->hasInfiniteBubbles ? WY_TEX_PLAYER_WIN : WY_TEX_PLAYER;
	wy_add_child(self, playerSpriteSheet, PlayerZorder, playerSpriteSheet->tag);

	gm->player = wy_player_new(g);
	gm->player->role = WHALEY_ROLE_WHALE;
	wy_set_position(gm->player, wp(map->player_x, map->player_y));
	wy_add_child0(playerSpriteSheet, gm->player);

	gm->numBubbles = 0;
	level->totalCollectibles = 0;

	wn *collectibleSpriteSheet = wy_node_new(g, WN_BATCH);
	collectibleSpriteSheet->tex = WY_TEX_COIN;
	wy_add_child(self, collectibleSpriteSheet, CoinZorder, collectibleSpriteSheet->tag);

	long collectibleIndex = 0;
	gm->bubbleTex = gm->hasInfiniteBubbles ? WY_TEX_BUBBLE_INF : WY_TEX_BUBBLE;
	gm->collectibles = wy_alloc(sizeof(wn *) * (size_t)(map->nobjects + 1));

	for (int i = 0; i < map->nobjects; i++) {
		const wy_object *o = &map->objects[i];
		if (o->kind == WY_OBJ_BUBBLE) {
			long bubbleX = o->x, bubbleY = o->y;
			wn *bubble = projectile_new(g, gm->bubbleTex, true, SmallSize(g), false, gm->defaultBounces);
			wy_set_position(bubble, wp(bubbleX + (scaledWidth(bubble) / 2), bubbleY + (scaledHeight(bubble) / 2)));
			if (!gm->hasInfiniteBubbles) wy_set_color(bubble, COLOR_PURPLE);
			wy_add_child(self, bubble, BubbleZorder, bubble->tag);
			gm->numBubbles++;
			projectiles_add(gm, bubble);
		} else if (o->kind == WY_OBJ_COIN) {
			long collectibleX = o->x, collectibleY = o->y;
			if (level->checkpointIndex == collectibleIndex) {
				wy_set_position(gm->player, wp(collectibleX, collectibleY));
			} else {
				bool alreadyCollected = false;
				for (int k = 0; k < level->ncaptured; k++) {
					if (level->captured[k] == collectibleIndex) { alreadyCollected = true; break; }
				}
				if (!alreadyCollected) {
					wn *collectible = wy_collectible_new(g);
					wy_set_position(collectible, wp(collectibleX + (scaledWidth(collectible) / 2),
					                                collectibleY + (scaledHeight(collectible) / 2)));
					wy_add_child0(collectibleSpriteSheet, collectible);
					gm->collectibles[gm->ncollectibles++] = collectible;
					wy_retain(collectible);
					collectible->tag = collectibleIndex;
				}
			}
			collectibleIndex++;
		}
	}

	gm->hazards = wy_alloc(sizeof(wn *) * (size_t)(map->nflames + 1));
	for (int i = 0; i < map->nflames; i++) {
		const wy_flame *f = &map->flames[i];
		wn *hazard = wy_sprite_new_file(g, gm->waterLevel ? WY_TEX_FLAME2 : WY_TEX_FLAME1);
		wy_hazard *h = wy_alloc(sizeof *h);
		hazard->data = h;
		hazard->cls = WC_HAZARD;
		h->phase = f->phase;
		h->isActive = false;
		long hazardX = (long)(f->x + (scaledWidth(hazard) / 2));
		long hazardY = (long)(f->y + (scaledHeight(hazard) / 2));
		wy_set_position(hazard, wp(hazardX, hazardY));
		hazard->role = WHALEY_ROLE_FLAME;
		hazard->roleIndex = gm->nhazards;
		gm->hazards[gm->nhazards++] = hazard;
		wy_retain(hazard);
		wy_set_opacity(hazard, FLAME_DIMMED);
		wy_set_color(hazard, ccBLACK);
		if (h->phase == -1) {
			wy_set_opacity(hazard, FLAME_OPAQUE);
			wy_set_color(hazard, ccWHITE);
			h->isActive = true;
		}
		wy_run_action(hazard, wy_repeat_forever(wy_sequence2(wy_delay(0.5f), wy_rotate_by(0, 30))));
		wy_add_child(self, hazard, FlameZorder, hazard->tag);
	}

	gm->goal = wy_sprite_new_file(g, WY_TEX_GOAL);
	wy_retain(gm->goal);                  /* a retaining property: it outlives its removal from the layer */
	gm->goal->cls = WC_GOAL;
	wy_set_position(gm->goal, wp(map->goal_x + (scaledWidth(gm->goal) / 2), map->goal_y + (scaledHeight(gm->goal) / 2)));
	wy_add_child(self, gm->goal, CoinZorder, gm->goal->tag);

	gm->spoutSpriteSheet = wy_node_new(g, WN_BATCH);
	gm->spoutSpriteSheet->tex = WY_TEX_SPOUT;
	wy_add_child(self, gm->spoutSpriteSheet, PlayerZorder, gm->spoutSpriteSheet->tag);
	gm->spoutSpriteSheet->visible = false;
	{
		static const int frames[4] = { WY_FRAME_SPOUT1, WY_FRAME_SPOUT2, WY_FRAME_SPOUT3, WY_FRAME_SPOUT4 };
		gm->spout = wy_sprite_new_frame(g, WY_FRAME_SPOUT1);
		gm->spout->role = WHALEY_ROLE_SPOUT;
		wy_set_anchor(gm->spout, wp(0, 0));
		wy_run_action(gm->spout, wy_repeat_forever(wy_animate(frames, 4, 0.1f)));
		wy_add_child0(gm->spoutSpriteSheet, gm->spout);
	}

	gm->bounceSound = wy_sound_source(g, WHALEY_SND_BOUNCE);
	gm->flameSound = wy_sound_source(g, WHALEY_SND_FLAME);
	gm->jumpSound = wy_sound_source(g, WHALEY_SND_JUMP);
	gm->collectibleSound = wy_sound_source(g, WHALEY_SND_COIN);
	gm->goalSound = wy_sound_source(g, WHALEY_SND_GOAL);
	gm->bgSound = wy_sound_source(g, WHALEY_SND_BG);

	set_viewpoint_center(g, wy_sprite_center(gm->player), self, map, false);

	switch_phase(self, 0);
	wy_schedule(self, game_loop, 0);
	wy_schedule(self, switch_phase, 2.0f);
	if ((level->num == 1) || (level->num == 4)) wy_schedule(self, play_bg, 10.0f);

	PLAYER(gm->player)->airMode = FALLING;
	if (player_is_resting_on_ground_tile(gm)) PLAYER(gm->player)->airMode = GROUNDED;

	gm->ceilingFactor = 1;

	gm->sceneNumber = ++g->nextLevelScene;
	gm->flameViews = wy_alloc(sizeof *gm->flameViews * (size_t)(map->nflames + 1));
	gm->coinViews = wy_alloc(sizeof *gm->coinViews * (size_t)(map->nobjects + 1));
	return self;
}

/* +scene:withGameMode: */
wn *wy_game_scene(whaley *g, wy_level *level, long gameMode)
{
	wn *scene = wy_scene_node_new(g);

	wn *gameLayer = game_layer_new(g, level, gameMode);
	wy_game *gm = GAME(gameLayer);
	scene->levelScene = gm->sceneNumber;

	wn *background = wy_sprite_new_file(g, (g->isiPhone5 ? WY_TEX_LEVEL1_568H : WY_TEX_LEVEL1) + (int)(level->num - 1));
	background->role = WHALEY_ROLE_PAINTING;
	background->ignoreAnchorPointForPosition = false;
	wy_set_anchor(background, wp(0, 0));
	wsz s = g->winSize;
	background->scaleX = (float)(s.w / background->contentSize.w);
	background->scaleY = (float)(s.h / background->contentSize.h);
	wy_set_opacity(background, 190);
	if (g->embedded) {
		/* Keep the painting's proportions on a wide screen. */
		wy_set_scale(background, WY_MAX(background->scaleX, background->scaleY));
		wy_set_position(background, wp((s.w - scaledWidth(background)) / 2, (s.h - scaledHeight(background)) / 2));
	} else {
		wy_set_position(background, wp(gm->tileMap->position.x, gm->tileMap->position.y));
	}
	wy_add_child0(scene, background);

	wy_add_child0(scene, gameLayer);

	if (!g->embedded) {
		gm->hud = wy_hud_new(g, gameLayer);
		wy_add_child0(scene, gm->hud);
		gm->winScreen = wy_win_new(g, gameLayer);
		wy_add_child0(scene, gm->winScreen);
		wy_retain(gm->hud);
		wy_retain(gm->winScreen);
	}

	if (g->isiPhone5) {
		if ((level->num == 2) || (level->num == 5)) {
			wn *overlay = wy_layercolor_new(g, wc(0, 0, 0), 255, (float)s.w, 24);
			wy_set_anchor(overlay, wp(0, 0));
			wy_set_position(overlay, wp(0, 0));
			wy_add_child0(scene, overlay);
		}
	}

	if (level->num >= WaterLevelStart) {
		wn *layer = wy_layercolor_new(g, wc(102, 102, 255), 0x80, (float)s.w, (float)s.h);
		layer->role = WHALEY_ROLE_WATER;
		wy_set_anchor(layer, wp(0, 0));
		wy_set_position(layer, wp(gm->tileMap->position.x, gm->tileMap->position.y));
		wy_add_child0(scene, layer);
	} else if (level->num != 3) {
		wn *layer = wy_sprite_new_file(g, g->isiPhone5 ? WY_TEX_SCANLINES_568H : WY_TEX_SCANLINES);
		layer->role = WHALEY_ROLE_SCANLINES;
		wy_set_anchor(layer, wp(0, 0));
		wy_set_position(layer, wp(gm->tileMap->position.x, gm->tileMap->position.y));
		wy_add_child0(scene, layer);
	}
	return scene;
}

static void play_bg(wn *self, double dt)
{
	(void)dt;
	wy_sound_play_if_idle(self->g, GAME(self)->bgSound);
}

static bool is_at_ground(wy_game *gm, wpt position)
{
	return is_at(gm->map, position, gm->map->gid_ground, 0, 0);
}

static bool is_at_wall(wy_game *gm, wpt position, long dx, long dy)
{
	return is_at(gm->map, position, gm->map->gid_wall, dx, dy);
}

/* -isAtFlame:withDx:withDy:withPhase: */
static bool is_at_flame(wy_game *gm)
{
	const int *world = gm->layer->g->world;   /* -4, -2, -2 */
	const long beside = world[WHALEY_WORLD_WHALE_FLAMES];
	wrc playerRect = wy_sprite_rectangle(gm->player);
	for (int i = 0; i < gm->nhazards; i++) {
		wn *hazard = gm->hazards[i];
		if (HAZ(hazard)->isActive &&
		    wy_rect_intersects_circle(playerRect, wy_sprite_rectangle(hazard), world[WHALEY_WORLD_FLAME_HITBOX], beside, beside))
			return true;
	}
	return false;
}

/* The bubbles, the coins and the goal: -1, -1, 0 */
static bool whale_meets(const wy_game *gm, wrc playerRect, wrc circle, long hitbox)
{
	const int *world = gm->layer->g->world;
	return wy_rect_intersects_circle(playerRect, circle, hitbox, world[WHALEY_WORLD_WHALE_SIDES], world[WHALEY_WORLD_WHALE_ENDS]);
}

static bool is_projectile_at_flame(wy_game *gm, wn *projectile)
{
	wrc projectileRect = wy_sprite_rectangle(projectile);
	for (int i = 0; i < gm->nhazards; i++) {
		if (circle_intersects_circle(projectileRect, wy_sprite_rectangle(gm->hazards[i]), 0, 0, 0))
			return true;
	}
	return false;
}

static bool able_to_move_left(wy_game *gm, long dx) { return !is_at_wall(gm, gm->player->position, -dx, 0); }
static bool able_to_move_right(wy_game *gm, long dx) { return !is_at_wall(gm, gm->player->position, dx, 0); }
static bool able_to_move_up(wy_game *gm, long dy) { return !is_at_wall(gm, gm->player->position, 0, dy); }
static bool able_to_move_down(wy_game *gm, long dy) { return !is_at_wall(gm, gm->player->position, 0, -dy); }

static bool player_is_resting_on_ground_tile(wy_game *gm)
{
	return ((is_at_ground(gm, gm->player->position) || (!able_to_move_down(gm, PLAYER(gm->player)->yAdd)))
	        && is_ypos_exactly_on_tile(gm->map, gm->player->position));
}

static void projectile_move_done(wn *self, wn *sender)
{
	(void)self;
	PROJ(sender)->isFrozen = true;
}

/* -removeProjectile: */
static void remove_projectile(wy_game *gm, wn *projectile)
{
	wy_remove_child(gm->layer, projectile, true);
	gm->numBubbles--;
	for (int i = 0; i < gm->nprojectiles; i++) {
		if (gm->projectiles[i] == projectile) {
			memmove(gm->projectiles + i, gm->projectiles + i + 1, sizeof(wn *) * (size_t)(gm->nprojectiles - i - 1));
			gm->nprojectiles--;
			i--;
			wy_release(projectile);
		}
	}
}

static void enlarge_projectile_or_remove(wn *self, wn *sender)
{
	if (!PROJ(sender)->isBeingMoved) remove_projectile(GAME(self), sender);
}

static void remove_collectible(wy_game *gm, wn *collectible)
{
	wy_remove_child(collectible->parent, collectible, true);
	for (int i = 0; i < gm->ncollectibles; i++) {
		if (gm->collectibles[i] == collectible) {
			memmove(gm->collectibles + i, gm->collectibles + i + 1, sizeof(wn *) * (size_t)(gm->ncollectibles - i - 1));
			gm->ncollectibles--;
			i--;
			wy_release(collectible);
		}
	}
}

static void activate_hazard(wn *self, wn *sender) { (void)self; HAZ(sender)->isActive = true; }
static void deactivate_hazard(wn *self, wn *sender) { (void)self; HAZ(sender)->isActive = false; }
static void make_hazard_black(wn *self, wn *sender) { (void)self; wy_set_color(sender, ccBLACK); }

/* -switchPhase: */
static void switch_phase(wn *self, double dt)
{
	wy_game *gm = GAME(self);
	(void)dt;
	if (gm->phase == 0) gm->phase = 180;
	else gm->phase = 0;

	for (int i = 0; i < gm->nhazards; i++) {
		wn *hazard = gm->hazards[i];
		if (HAZ(hazard)->phase == gm->phase) {
			wy_set_color(hazard, ccWHITE);
			wy_run_action(hazard, wy_sequence2(wy_fade_to(0.25f, FLAME_OPAQUE),
			                                   wy_call_func_n(self, activate_hazard)));
		} else if (HAZ(hazard)->phase != -1) {
			wy_run_action(hazard, wy_sequence3(wy_call_func_n(self, deactivate_hazard),
			                                   wy_fade_to(0.25f, FLAME_DIMMED),
			                                   wy_call_func_n(self, make_hazard_black)));
		}
	}
}

/* -checkTouchedProjectile: */
static bool check_touched_projectile(wy_game *gm, wpt touchLocation)
{
	whaley *g = gm->layer->g;
	bool result = false;
	wrc touchRect = wr(touchLocation.x, touchLocation.y, 1, 1);

	int n = 0;
	wn **tempFrozenProjectiles = temp_array(gm->nprojectiles);
	for (int i = 0; i < gm->nprojectiles; i++)
		if (PROJ(gm->projectiles[i])->isFrozen) temp_add(tempFrozenProjectiles, &n, gm->projectiles[i]);

	for (int i = 0; i < n; i++) {
		wn *projectile = tempFrozenProjectiles[i];
		wy_projectile *p = PROJ(projectile);
		if (!p->isBeingMoved) {
			wrc projectileRect = wy_sprite_rectangle(projectile);
			if (wy_rect_intersects_circle(touchRect, projectileRect, g->world[WHALEY_WORLD_BUBBLE_REACH], 0, 0)) {
				if (p->bouncesLeft < 0) p->bouncesLeft = 2;
				p->isBeingMoved = true;

				/* UseRelativeProjectileOffset.  The original divides by SmallSize alone, as NormalSize is 1. */
				const cgf small = SmallSize(g) / NormalSize(g);
				p->relativeOffset = wp((touchLocation.x - projectile->position.x) / small,
				                       (touchLocation.y - projectile->position.y) / small);
				wpt projectileDestination = wp(touchLocation.x - p->relativeOffset.x,
				                               touchLocation.y - p->relativeOffset.y);
				wy_run_action(projectile, wy_move_to(0.1f, projectileDestination));

				wy_run_action(projectile, wy_sequence2(wy_scale_to(0.1f, (float)NormalSize(g)),
				                                       wy_call_func_n(gm->layer, enlarge_projectile_or_remove)));
				result = true;
				break;
			}
		}
	}
	temp_release(tempFrozenProjectiles, n);
	return result;
}

/* -ccTouchBegan:withEvent: */
static bool game_touch_began(wn *self, wpt ui)
{
	whaley *g = self->g;
	wy_game *gm = GAME(self);
	wy_player *pl = PLAYER(gm->player);
	wpt absoluteTouchLocation = wy_convert_to_gl(g, ui);
	wpt touchLocation = wy_convert_to_node_space(self, absoluteTouchLocation);

	/* messages to a nil hud (after -releaseRetained) yield zeros */
	wrc selfRect = wr(0, 0, 0, 0);
	if (gm->hud) {
		selfRect = wr(gm->hud->position.x - (gm->hud->contentSize.w / 2),
		              gm->hud->position.y - (gm->hud->contentSize.h / 2),
		              gm->hud->contentSize.w, gm->hud->contentSize.h);
	}

	if (wy_rect_contains_point(selfRect, absoluteTouchLocation)) {
		if (!gm->isPaused) {
			if (gm->hud) wy_hud_pause_game(gm->hud);
		} else if ((!pl->isDead) && (!pl->hasWon)) {
			if (gm->hud) wy_hud_resume_level(gm->hud);
		}
		return false;
	}

	if (gm->isPaused) return false;

	gm->touchSustained = true;
	gm->currentLocation = touchLocation;

	bool touchSwallowed = check_touched_projectile(gm, touchLocation);

	wpt playerCenter = wy_sprite_center(gm->player);

	if ((!touchSwallowed) && (touchLocation.y < (gm->player->position.y + scaledHeight(gm->player)))) {
		wn *projectile = projectile_new(g, gm->bubbleTex, false, SmallSize(g), false, gm->defaultBounces);
		wy_projectile *p = PROJ(projectile);

		/* projectile.sizeMode = SmallSize; */
		p->sizeMode = SmallSize(g);
		projectile->scaleX = (float)SmallSize(g);
		projectile->scaleY = (float)SmallSize(g);

		cgf projectileDestinationY = touchLocation.y;

		long yOffset = ((pl->airMode == JUMPING_DOWN) || (pl->airMode == FALLING)) ? (-1 - pl->yAdd) : (-1);

		bool animate = true;

		if ((projectileDestinationY + (scaledHeight(projectile) / 1)) > (gm->player->position.y + yOffset)) {
			projectileDestinationY = gm->player->position.y + yOffset - ((scaledHeight(projectile) / 2) * ReallySmallScale);
			animate = false;
		}

		if (projectileDestinationY < 0) projectileDestinationY = 0;

		cgf projectileDestinationX;

		if (gm->allowMiddleBounce) {
			if ((playerCenter.x - touchLocation.x) > ((scaledWidth(gm->player) / 2) + MIDDLE_BOUNCE_RANGE)) {
				projectileDestinationX = gm->player->position.x;
				gm->player->flipX = false;
			} else if ((touchLocation.x - playerCenter.x) > ((scaledWidth(gm->player) / 2) + MIDDLE_BOUNCE_RANGE)) {
				projectileDestinationX = gm->player->position.x + scaledWidth(gm->player) + 1;
				gm->player->flipX = true;
			} else {
				projectileDestinationX = playerCenter.x;
			}
		} else {
			if ((touchLocation.x - playerCenter.x) < 0) {
				projectileDestinationX = gm->player->position.x;
				gm->player->flipX = false;
			} else {
				projectileDestinationX = gm->player->position.x + scaledWidth(gm->player) + 1;
				gm->player->flipX = true;
			}
		}

		wy_set_position(projectile, wp(projectileDestinationX, gm->player->position.y));
		projectile->scaleX = (float)ReallySmallScale;
		projectile->scaleY = (float)ReallySmallScale;

		if (gm->numBubbles >= MAX_BUBBLES) remove_projectile(gm, gm->projectiles[0]);

		if (!gm->hasInfiniteBubbles) wy_set_color(projectile, COLOR_PURPLE);

		wy_add_child(self, projectile, BubbleZorder, projectile->tag);

		wpt projectileDestination = wp(projectileDestinationX, projectileDestinationY);

		if (animate) {
			wy_run_action(projectile, wy_sequence3(wy_scale_to(0.1f, (float)SmallSize(g)),
			                                       wy_move_to(0.1f, projectileDestination),
			                                       wy_call_func_n(self, projectile_move_done)));
		} else {
			wy_run_action(projectile, wy_scale_to(0.1f, (float)SmallSize(g)));
			wy_set_position(projectile, projectileDestination);
			projectile_move_done(self, projectile);
		}
		gm->numBubbles++;
		gm->level->bubblesUsed++;
		projectiles_add(gm, projectile);
	}
	return true;
}

/* -ccTouchMoved:withEvent: */
static void game_touch_moved(wn *self, wpt ui)
{
	whaley *g = self->g;
	wy_game *gm = GAME(self);
	gm->touchSustained = false;
	wpt touchLocation = wy_convert_to_gl(g, ui);
	touchLocation = wy_convert_to_node_space(self, touchLocation);

	bool foundProjectileBeingMoved = false;
	for (int i = 0; i < gm->nprojectiles; i++) {
		wn *projectile = gm->projectiles[i];
		wy_projectile *p = PROJ(projectile);
		if (p->isFrozen && p->isBeingMoved) {
			wy_set_position(projectile, wp(touchLocation.x - p->relativeOffset.x, touchLocation.y - p->relativeOffset.y));
			foundProjectileBeingMoved = true;
			break;
		}
	}
	if (!foundProjectileBeingMoved) check_touched_projectile(gm, touchLocation);
}

/* -ccTouchEnded:withEvent: */
static void game_touch_ended(wn *self, wpt ui)
{
	whaley *g = self->g;
	wy_game *gm = GAME(self);
	const cgf shrinks = 1 - SmallSize(g) / NormalSize(g);          /* NormalSize - SmallSize, as NormalSize is 1 */
	(void)ui;
	gm->touchSustained = false;
	for (int i = 0; i < gm->nprojectiles; i++) {
		wn *projectile = gm->projectiles[i];
		wy_projectile *p = PROJ(projectile);
		if (p->isFrozen && p->isBeingMoved) {
			wpt projectileDestination = wp(projectile->position.x + (p->relativeOffset.x * shrinks),
			                               projectile->position.y + (p->relativeOffset.y * shrinks));
			wy_run_action(projectile, wy_move_to(0.1f, projectileDestination));
			p->isBeingMoved = false;
			if (gm->hud) wy_hud_set_warning(gm->hud, false);
			/* -shrinkProjectile:withDestination: */
			wy_run_action(projectile, wy_scale_to(0.1f, (float)SmallSize(g)));
		}
	}
}

static const wy_touch_vt game_touch = { game_touch_began, game_touch_moved, game_touch_ended };

/* Not in the original: the world has another size for its bubbles. */
static void rescale_bubbles(wn *scene)
{
	if (!scene) return;
	if (scene->kind == WN_TRANSITION) {
		rescale_bubbles(scene->inScene);
		rescale_bubbles(scene->outScene);
	}
	for (int i = 0; i < scene->nkids; i++) {
		if (!scene->kids[i] || scene->kids[i]->cls != WC_GAME) continue;
		const wy_game *gm = GAME(scene->kids[i]);
		for (int k = 0; k < gm->nprojectiles; k++) {
			wn *bubble = gm->projectiles[k];
			PROJ(bubble)->sizeMode = SmallSize(bubble->g);
			wy_rescale(bubble, (float)(PROJ(bubble)->isBeingMoved ? NormalSize(bubble->g) : SmallSize(bubble->g)));
		}
	}
}

void wy_game_world_changed(whaley *g) { rescale_bubbles(g->runningScene); }

static void player_dead(wn *self, wn *sender)
{
	(void)sender;
	if (self->g->embedded) {
		wy_level *level = GAME(self)->level;
		wy_replace_scene(self->g, wy_transition_new(self->g, 0.5f, wy_game_scene(self->g, level, level->gameMode)));
	} else if (GAME(self)->hud) wy_hud_replay_level(GAME(self)->hud);
}

/* -calculateScore */
long wy_game_calculate_score(wn *gameLayer)
{
	wy_level *level = GAME(gameLayer)->level;
	return (long)((level->totalCollectibles * 100)
	              + (5000 / (level->bubblesUsed + 1))
	              + (30000 / (level->totalTime + .1)));
}

static void player_won(wn *self, wn *sender)
{
	(void)sender;
	if (GAME(self)->winScreen) wy_win_win_level(GAME(self)->winScreen);
}

/* What -gameLoop: does about the whale's own move: to the side, up or down, and off a ledge. */
static void move_player(wy_game *gm)
{
	wn *player = gm->player;
	wy_player *pl = PLAYER(player);
	const wy_levelinfo *map = gm->map;
	cgf mapW = (cgf)map->map_w * (cgf)map->tile_w, mapH = (cgf)map->map_h * (cgf)map->tile_h;

	wpt playerCenter = wy_sprite_center(player);

	if (pl->isMovingLaterally && ((!pl->isDead) || (pl->airMode == GROUNDED))) {
		wpt playerPos = player->position;
		cgf diffx = pl->desiredPos.x - playerCenter.x;
		bool movedLeft = false;
		bool movedRight = false;

		for (long i = pl->xAdd; i > 0; i--) {
			if ((diffx > 0) && able_to_move_right(gm, i)) {
				playerPos.x += i;
				movedRight = true;
				break;
			} else if ((diffx <= 0) && able_to_move_left(gm, i)) {
				playerPos.x -= i;
				movedLeft = true;
				break;
			}
		}

		if ((!movedLeft) && (!movedRight)) pl->isMovingLaterally = false;

		if ((playerPos.x <= (mapW - scaledWidth(player)))
		    && (playerPos.y <= (mapH - scaledHeight(player)))
		    && (playerPos.y >= 0)
		    && (playerPos.x >= 0)) {
			player->position = playerPos;
		} else {
			pl->isMovingLaterally = false;
		}

		if ((fabs(diffx) < pl->xAdd)
		    || (playerPos.x == (mapW - scaledWidth(player)))
		    || (playerPos.x == 0)) {
			pl->isMovingLaterally = false;
		}
	}

	if (pl->airMode != GROUNDED) {
		pl->xAdd = SlowXspd;
		if (((player->position.y + map->tile_h) >= mapH) || (!able_to_move_up(gm, pl->yAdd))) {
			/* AllowRichochet */
			if (pl->airMode == JUMPING_UP) {
				pl->airMode = JUMPING_DOWN;
				pl->yAdd = SlowYspd;
				gm->ceilingFactor = ((player->position.y - pl->groundYpos) / CEILING_Y_POS);
				if (gm->ceilingFactor < (1 / 3.0)) pl->airMode = FALLING;
			} else if (pl->airMode != JUMPING_DOWN) {
				pl->airMode = FALLING;
			}
		}

		if (pl->airMode == FALLING) pl->yAdd = SlowYspd;

		wpt newLocation = wp(player->position.x, player->position.y);

		if (gm->waterLevel) {
			gm->ceilingFactor = 0.5;
			pl->yAdd = SlowYspd;
		}

		if (pl->airMode == JUMPING_UP) {
			if (able_to_move_up(gm, pl->yAdd)) newLocation.y += pl->yAdd;
		} else {
			if (able_to_move_down(gm, pl->yAdd)) newLocation.y -= pl->yAdd;
		}

		player->position = newLocation;

		if (pl->airMode != FALLING) {
			cgf pos = (player->position.y - pl->groundYpos) * pl->jumpDiff;
			if (pos <= 0) {
				pl->airMode = FALLING;
			} else if (pos <= (45 * gm->ceilingFactor)) {
				pl->yAdd = FastYspd;
			} else if (pos <= (48 * gm->ceilingFactor)) {
				pl->yAdd = NormYspd;
			} else if (pos <= (75 * gm->ceilingFactor)) {
				pl->yAdd = NormYspd;
			} else if ((pos <= (87 * gm->ceilingFactor)) && (gm->ceilingFactor >= (4 / 5.0))) {
				pl->yAdd = NormYspd;
			} else if (pos <= (CEILING_Y_POS * gm->ceilingFactor)) {
				pl->yAdd = SlowYspd;
			} else {
				pl->yAdd = SlowYspd;
				pl->airMode = JUMPING_DOWN;
			}
		} else {
			pl->yAdd = SlowYspd;
		}

		if ((pl->airMode != JUMPING_UP)
		    && (is_at_ground(gm, player->position) || (!able_to_move_down(gm, pl->yAdd)))) {
			if (is_ypos_exactly_on_tile(map, player->position)) {
				pl->airMode = GROUNDED;
				pl->xAdd = NormXspd;
				pl->desiredPos = wp(playerCenter.x, pl->desiredPos.y);
				pl->groundYpos = player->position.y;
			} else {
				pl->airMode = FALLING;
			}
		}
	}

	if ((pl->airMode != JUMPING_UP)
	    && (pl->airMode != JUMPING_DOWN)
	    && (!is_at_ground(gm, player->position))
	    && able_to_move_down(gm, pl->yAdd)) {
		pl->airMode = FALLING;
		pl->isMovingLaterally = false;
		pl->yAdd = SlowYspd;
	}
}

/* whaley_set_mover(): somebody else does it. */
static void have_player_moved(whaley *g, wy_game *gm)
{
	wn *player = gm->player;
	wy_player *pl = PLAYER(player);
	whaley_whale w = { player->position.x, player->position.y, pl->desiredPos.x, pl->groundYpos, gm->ceilingFactor,
	                   pl->airMode, pl->isMovingLaterally, pl->isDead, (int)pl->xAdd, (int)pl->yAdd };
	g->mover(g->moverContext, gm->mapIndex, gm->waterLevel, &w);
	player->position = wp(w.x, w.y);
	pl->desiredPos.x = w.target_x;
	pl->groundYpos = w.takeoff_y;
	gm->ceilingFactor = w.ceiling;
	pl->airMode = w.air_mode;
	pl->isMovingLaterally = w.sideways != 0;
	pl->xAdd = w.speed_x;
	pl->yAdd = w.speed_y;
}

/* -gameLoop: */
static void game_loop(wn *self, double dt)
{
	whaley *g = self->g;
	wy_game *gm = GAME(self);
	wn *player = gm->player;
	wy_player *pl = PLAYER(player);
	const wy_levelinfo *map = gm->map;
	cgf mapW = (cgf)map->map_w * (cgf)map->tile_w;

	gm->updates++;
	gm->seconds = dt;
	gm->ncontacts = gm->coinsTaken = 0;

	gm->level->totalTime += dt;
	if (!g->invincible && is_at_flame(gm) && (!pl->isDead)) {
		wy_sound_play_if_idle(g, gm->flameSound);
		wy_set_color(player, ccRED);
		if (pl->airMode != GROUNDED) pl->airMode = FALLING;
		pl->isDead = true;
		player->flipY = true;
		pl->yAdd = SlowYspd;
		pl->xAdd = SlowXspd;
		wy_set_touch_enabled(self, false);
		wy_run_action(player, wy_sequence2(wy_delay(2.0f), wy_call_func_n(self, player_dead)));
	}

	if (g->mover) have_player_moved(g, gm);
	else move_player(gm);

	if ((!pl->isDead) && (pl->airMode != JUMPING_UP)) {
		wrc playerRect = wy_sprite_rectangle(player);

		int n = 0;
		wn **tempFrozenProjectiles = temp_array(gm->nprojectiles + g->nexternal);
		for (int i = 0; i < gm->nprojectiles; i++)
			if (PROJ(gm->projectiles[i])->isFrozen) temp_add(tempFrozenProjectiles, &n, gm->projectiles[i]);

		/* Project the host's bubbles through the camera seen on the previous
		 * frame. These proxies join this collision pass only, never the scene. */
		int local = n;
		for (int i = 0; i < g->nexternal; i++) {
			const whaley_external_bubble *b = &g->external[i];
			if (b->remaining_uses <= 0 || !(b->diameter > 0)) continue;
			wn *proxy = projectile_new(g, gm->bubbleTex, true, 1.0, b->moved, b->remaining_uses);
			PROJ(proxy)->serial = b->id;
			PROJ(proxy)->lasts = b->fixed;
			wy_set_content_size(proxy, ws(b->diameter, b->diameter));
			wy_set_position(proxy, wp(b->x - self->position.x, b->y - self->position.y));
			temp_add(tempFrozenProjectiles, &n, proxy);
		}

		for (int i = 0; i < n; i++) {
			wn *projectile = tempFrozenProjectiles[i];
			wy_projectile *p = PROJ(projectile);
			wrc projectileRect = wy_sprite_rectangle(projectile);

			wpt playerCenter2 = wy_sprite_center(player);
			wpt projectileCenter = wp(projectile->position.x, projectile->position.y);

			cgf diffx = playerCenter2.x - projectileCenter.x;
			cgf diffy = playerCenter2.y - projectileCenter.y;

			if (whale_meets(gm, playerRect, projectileRect, g->world[WHALEY_WORLD_BUBBLE_HITBOX])) {
				if ((fabs(diffx) <= (scaledWidth(player) / CloseBubbleDivisor))
				    && (fabs(diffy) <= (scaledHeight(player) / CloseBubbleDivisor))) {
					if (i < local) remove_projectile(gm, projectile);
					else {
						if (!p->lasts) p->bouncesLeft = 0;
						note_contact(gm, projectile, false, true);
					}
				} else {
					bool wasJump = false;
					cgf playerDesiredX = playerCenter2.x;
					if (diffy >= (scaledHeight(projectile) / 2)) {
						wy_sound_play_if_idle(g, gm->jumpSound);
						pl->airMode = JUMPING_UP;
						gm->ceilingFactor = 1;
						pl->groundYpos = player->position.y;
						pl->yAdd = FastYspd;

						wasJump = true;

						if (fabs(diffx) >= (scaledWidth(projectile) / 4)) {
							pl->isMovingLaterally = true;
							pl->xAdd = NormXspd;
							pl->jumpDiff = 1;
						} else {
							pl->isMovingLaterally = false;
							pl->jumpDiff = 1;
						}

						cgf desiredXoffset = (((cgf)map->tile_w * 3) / 2);

						if (projectileCenter.x < playerCenter2.x) playerDesiredX += desiredXoffset;
						else playerDesiredX -= desiredXoffset;
						pl->desiredPos = wp(playerDesiredX, player->position.y);
					} else {
						wy_sound_play_if_idle(g, gm->bounceSound);
						pl->isMovingLaterally = true;
						pl->xAdd = NormXspd;
						if (projectileCenter.x < playerCenter2.x) playerDesiredX = mapW - scaledWidth(player);
						else playerDesiredX = 0;
						pl->desiredPos = wp(playerDesiredX, player->position.y);
					}
					if ((i >= local || !gm->hasInfiniteBubbles) && !p->lasts && ((!p->isBeingMoved) || wasJump)) {
						p->bouncesLeft = p->bouncesLeft - 1;
						switch (p->bouncesLeft) {
						case 2:
							wy_set_color(projectile, COLOR_MAGENTA);
							break;
						case 1:
							wy_set_color(projectile, COLOR_RED);
							break;
						}
					}
					note_contact(gm, projectile, wasJump, i >= local);
				}
			}
		}

		bool foundProjectileBeingMoved = false;

		for (int i = 0; i < local; i++) {
			wn *projectile = tempFrozenProjectiles[i];
			wy_projectile *p = PROJ(projectile);
			if (p->isBeingMoved) {
				foundProjectileBeingMoved = true;
				if (gm->hud) wy_hud_set_warning(gm->hud, is_projectile_at_flame(gm, projectile));
			}
			if (p->bouncesLeft == 0) {
				if (p->isBeingMoved) {
					if (gm->hud) wy_hud_set_warning(gm->hud, false);
				}
				remove_projectile(gm, projectile);
			}
		}

		temp_release(tempFrozenProjectiles, n);

		if (gm->touchSustained && (!foundProjectileBeingMoved)) check_touched_projectile(gm, gm->currentLocation);
	}

	if (!pl->isDead) {
		wrc playerRect = wy_sprite_rectangle(player);

		int n = 0;
		wn **tempFrozenCollectibles = temp_array(gm->ncollectibles);
		for (int i = 0; i < gm->ncollectibles; i++) temp_add(tempFrozenCollectibles, &n, gm->collectibles[i]);

		for (int i = 0; i < n; i++) {
			wn *collectible = tempFrozenCollectibles[i];
			wrc collectibleRect = wy_sprite_rectangle(collectible);
			if (whale_meets(gm, playerRect, collectibleRect, g->world[WHALEY_WORLD_COIN_HITBOX])) {
				wy_sound_play(g, gm->collectibleSound);
				gm->level->totalCollectibles++;
				gm->coinsTaken++;
				if (gm->level->ncaptured < (int)(sizeof gm->level->captured / sizeof gm->level->captured[0]))
					gm->level->captured[gm->level->ncaptured++] = (int)collectible->tag;
				gm->level->checkpointIndex = collectible->tag;
				remove_collectible(gm, collectible);
				if (gm->hud) wy_hud_update_score(gm->hud);
			}
		}
		temp_release(tempFrozenCollectibles, n);

		wrc goalRect = wy_sprite_rectangle(gm->goal);
		if (whale_meets(gm, playerRect, goalRect, -1)) {
			wy_set_position(gm->spout, wp(player->position.x, player->position.y + scaledHeight(player) - 1));
			gm->spoutSpriteSheet->visible = true;
			pl->hasWon = true;
			wy_unschedule(self, game_loop);
			wy_unschedule(self, switch_phase);
			wy_set_touch_enabled(self, false);
			wy_remove_child(self, gm->goal, false);
			wy_sound_play_if_idle(g, gm->goalSound);
			if (!g->embedded) wy_run_action(player, wy_sequence2(wy_delay(0.5f), wy_call_func_n(self, player_won)));
		}

		set_viewpoint_center(g, wy_sprite_center(player), self, map, true);
	}
}

/* -releaseRetained */
void wy_game_release_retained(wn *gameLayer)
{
	wy_game *gm = GAME(gameLayer);
	wn *hud = gm->hud;
	gm->hud = NULL;
	wy_release(hud);
	wn *winScreen = gm->winScreen;
	gm->winScreen = NULL;
	wy_release(winScreen);
}

/* -dealloc.  The layer, its HUD and its win screen retain each other, so
 * this only ever runs after -releaseRetained broke the cycle -- and not
 * even then if something else still holds the layer. */
static void game_dealloc(wn *self)
{
	whaley *g = self->g;
	wy_game *gm = GAME(self);

	wy_sound_stop(g, gm->goalSound);
	wy_sound_stop(g, gm->collectibleSound);
	wy_sound_stop(g, gm->bounceSound);
	wy_sound_stop(g, gm->jumpSound);
	wy_sound_stop(g, gm->flameSound);
	wy_sound_stop(g, gm->bgSound);

	wy_sound_free(g, gm->goalSound);
	wy_sound_free(g, gm->collectibleSound);
	wy_sound_free(g, gm->bounceSound);
	wy_sound_free(g, gm->jumpSound);
	wy_sound_free(g, gm->flameSound);
	wy_sound_free(g, gm->bgSound);

	while (gm->ncollectibles > 0) wy_release(gm->collectibles[--gm->ncollectibles]);
	while (gm->nhazards > 0) wy_release(gm->hazards[--gm->nhazards]);
	while (gm->nprojectiles > 0) wy_release(gm->projectiles[--gm->nprojectiles]);

	wn *goal = gm->goal;
	gm->goal = NULL;
	wy_release(goal);
}

static void game_free(wn *self)
{
	wy_game *gm = GAME(self);
	wy_free(gm->collectibles);
	wy_free(gm->hazards);
	wy_free(gm->projectiles);
	wy_free(gm->contacts);
	wy_free(gm->flameViews);
	wy_free(gm->coinViews);
	wy_free(gm->bubbleViews);
}

/* ---- looking on ---- */

static void level_view(wn *layer, whaley_level_view *v)
{
	wy_game *gm = GAME(layer);
	const wy_player *pl = PLAYER(gm->player);
	wpt center = wy_sprite_center(gm->player);
	memset(v, 0, sizeof *v);
	v->scene = gm->sceneNumber;
	v->level = gm->mapIndex;
	v->number = (int)gm->level->num;
	v->game_time = gm->level->totalTime;
	v->taken = gm->level->totalCollectibles;
	v->used = gm->level->bubblesUsed;
	v->score = wy_game_calculate_score(layer);
	v->layer_x = layer->position.x;
	v->layer_y = layer->position.y;
	v->updates = gm->updates;
	v->seconds = gm->seconds;
	v->x = center.x;
	v->y = center.y;
	v->air_mode = pl->airMode;            /* WHALEY_GROUNDED ... in the order of Player.h */
	v->facing_left = gm->player->flipX;
	v->dead = pl->isDead;
	v->won = pl->hasWon;
	v->paused = gm->isPaused;
	v->mode = (int)gm->level->gameMode;
	v->middle = gm->allowMiddleBounce;
	for (int i = 0; i < gm->nhazards; i++) {
		gm->flameViews[i].x = gm->hazards[i]->position.x;
		gm->flameViews[i].y = gm->hazards[i]->position.y;
		gm->flameViews[i].active = HAZ(gm->hazards[i])->isActive;
	}
	v->nflames = gm->nhazards;
	v->flames = gm->flameViews;
	for (int i = 0; i < gm->ncollectibles; i++) {
		gm->coinViews[i].x = gm->collectibles[i]->position.x;
		gm->coinViews[i].y = gm->collectibles[i]->position.y;
		gm->coinViews[i].id = (int)gm->collectibles[i]->tag;
	}
	v->ncoins = gm->ncollectibles;
	v->coins = gm->coinViews;
	if (gm->nprojectiles > gm->capbubbleViews) {
		gm->capbubbleViews = gm->nprojectiles * 2;
		gm->bubbleViews = wy_resize(gm->bubbleViews, sizeof *gm->bubbleViews * (size_t)gm->capbubbleViews);
	}
	for (int i = 0; i < gm->nprojectiles; i++) {
		const wn *p = gm->projectiles[i];
		whaley_bubble_view *b = &gm->bubbleViews[i];
		b->x = p->position.x;
		b->y = p->position.y;
		b->radius = scaledWidth(p) / 2;
		b->id = PROJ(p)->serial;
		b->held = PROJ(p)->isBeingMoved;
		b->bounces = (int)PROJ(p)->bouncesLeft;
	}
	v->nbubbles = gm->nprojectiles;
	v->bubbles = gm->bubbleViews;
	v->ncontacts = gm->ncontacts;
	v->contacts = gm->contacts;
	v->coins_taken = gm->coinsTaken;
}

/* the level scenes under a scene, in the order they are drawn */
static int level_views(wn *scene, whaley_level_view *views, int n, int max)
{
	if (!scene) return n;
	if (scene->kind == WN_TRANSITION) return level_views(scene->outScene, views, level_views(scene->inScene, views, n, max), max);
	if (scene->levelScene && n < max)
		for (int i = 0; i < scene->nkids; i++)
			if (scene->kids[i] && scene->kids[i]->cls == WC_GAME) { level_view(scene->kids[i], &views[n++]); break; }
	return n;
}

int whaley_level_views(whaley *g, whaley_level_view *views, int max)
{
	return level_views(g->runningScene, views, 0, max);
}

/* ---- where things are met ---- */

/* The same as wy_rect_intersects_circle() goes by: the middle of a circle may be one point less far to the right, and up. */
static whaley_hitbox around_whale(const whaley_level_view *v, int meets, double beside, double above)
{
	return (whaley_hitbox){ meets, 0, 0, v->x - 16 - beside, v->y - 16 - above, 32 + 2 * beside - 1, 32 + 2 * above - 1 };
}

static whaley_hitbox around(int meets, int index, double x, double y, double radius)
{
	radius = radius < -1 ? 0 : fabs(radius);                    /* the rules take its square */
	return (whaley_hitbox){ meets, index, 1, x - radius, y - radius, radius * 2, radius * 2 };
}

int whaley_hitboxes(const whaley *g, const whaley_level_view *v, whaley_hitbox *boxes, int max)
{
	const int *world = g->world;
	int n = 0;
#define ADD(box) do { if (n < max) boxes[n] = (box); n++; } while (0)
	ADD(around_whale(v, WHALEY_MEETS_WHALE, world[WHALEY_WORLD_WHALE_SIDES], world[WHALEY_WORLD_WHALE_ENDS]));
	ADD(around_whale(v, WHALEY_MEETS_WHALE_FLAMES, world[WHALEY_WORLD_WHALE_FLAMES], world[WHALEY_WORLD_WHALE_FLAMES]));
	for (int i = 0; i < v->nbubbles; i++) {
		const whaley_bubble_view *b = &v->bubbles[i];
		ADD(around(WHALEY_MEETS_BUBBLE, i, b->x, b->y, b->radius + world[WHALEY_WORLD_BUBBLE_HITBOX]));
		ADD(around(WHALEY_MEETS_FINGER, i, b->x, b->y, b->radius + world[WHALEY_WORLD_BUBBLE_REACH]));
	}
	for (int i = 0; i < v->ncoins; i++) ADD(around(WHALEY_MEETS_COIN, i, v->coins[i].x, v->coins[i].y, 16 + world[WHALEY_WORLD_COIN_HITBOX]));
	for (int i = 0; i < v->nflames; i++) ADD(around(WHALEY_MEETS_FLAME, i, v->flames[i].x, v->flames[i].y, 12 + world[WHALEY_WORLD_FLAME_HITBOX]));
#undef ADD
	return n < max ? n : max;
}
