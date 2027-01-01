/*
 * Whaley portable core -- the public interface (see whaley.h).
 */
#include "wy_game.h"

#include <stdlib.h>
#include <string.h>

/* AppDelegate.m, -application:didFinishLaunchingWithOptions: */
static whaley *create_game(const whaley_config *cfg, bool embedded)
{
	whaley *g = wy_alloc(sizeof *g);
	g->embedded = embedded;
	if (cfg) g->cfg = *cfg;
	if (g->cfg.screen_width <= 0 || g->cfg.screen_height <= 0) {
		g->cfg.screen_width = 320;
		g->cfg.screen_height = 568;
	}
	for (int i = 0; i < WHALEY_WORLD_COUNT; i++) g->world[i] = whaley_world_info(i)->original;
	g->winSize = ws(g->cfg.screen_width, g->cfg.screen_height);
	g->isiPhone5 = g->winSize.h >= 568;           /* +[Helpers isiPhone5] */
	g->dispatchEvents = true;
	wy_random_init(g);
	wy_set_projection(g);

	/* [GameState loadGameStateFromFile] */
	wy_gamestate_init(g);

	/* the configuration's buffer is the caller's */
	g->cfg.save_data = NULL;
	g->cfg.save_size = 0;

	int level = g->cfg.start_level;
	if (embedded && (level < 1 || level > WY_NUM_LEVELS)) level = 1;
	if (level >= 1 && level <= WY_NUM_LEVELS) {
		/* not the app's own start: straight into a level */
		wy_run_with_scene(g, wy_game_scene(g, &g->gs.levels[level - 1], g->cfg.start_mode));
	} else {
		/* NSString *backTrack = ([GameState gameState].levelsAchieved > NumLevels) ? (MusicFile2) : (MusicFile1);
		 * [[SimpleAudioEngine sharedEngine] playBackgroundMusic:backTrack loop:NO]; */
		wy_emit(g, WHALEY_EV_MUSIC_PLAY, 0, g->gs.levelsAchieved > NumLevels ? WHALEY_MUSIC_B : WHALEY_MUSIC_A, 0);
		wy_run_with_scene(g, wy_menu_scene(g, true));
	}

	wy_pool_drain(g);
	return g;
}

whaley *whaley_create(const whaley_config *cfg) { return create_game(cfg, false); }
whaley *whaley_create_embedded(const whaley_config *cfg) { return create_game(cfg, true); }

void whaley_start_level(whaley *g, int number)
{
	if (!g->embedded || number < 1 || number > WY_NUM_LEVELS) return;
	wy_level *level = &g->gs.levels[number - 1];
	level->checkpointIndex = -1;
	level->ncaptured = 0;
	level->bubblesUsed = 0;
	level->totalTime = 0;
	wy_replace_scene(g, wy_transition_new(g, 0.5f, wy_game_scene(g, level, level->gameMode)));
	wy_pool_drain(g);
}

void whaley_set_external_bubbles(whaley *g, const whaley_external_bubble *bubbles, int count)
{
	g->nexternal = 0;
	if (!g->embedded || !bubbles || count <= 0) return;
	if (count > g->capexternal) {
		g->external = wy_resize(g->external, sizeof *g->external * (size_t)count);
		g->capexternal = count;
	}
	memcpy(g->external, bubbles, sizeof *g->external * (size_t)count);
	g->nexternal = count;
}

void whaley_destroy(whaley *g)
{
	if (!g) return;
	wy_engine_destroy(g);
	for (int i = 0; i < g->ngridFlags; i++) wy_free(g->gridFlags[i]);
	wy_free(g->gridFlags);
	wy_free(g->external);
	wy_free(g->draws);
	wy_free(g->saveData);
	wy_free(g);
}

void whaley_set_invincible(whaley *g, int on) { g->invincible = on != 0; }
int whaley_invincible(const whaley *g) { return g->invincible; }

/* None of them can be so small that nothing is left of it: a coin has 16 points to each side of its middle, a flame 12, and the whale 16. */
static const whaley_world_size sizes[WHALEY_WORLD_COUNT] = {
	{ "bubble.size", 44, 8, 256 }, { "bubble.expanded", 128, 8, 256 }, { "bubble.reach", 5, 0, 64 }, { "bubble.hitbox", -1, -64, 64 },
	{ "coin.hitbox", -1, -15, 64 }, { "flame.hitbox", -4, -11, 64 },
	{ "whale.sides", -1, -15, 64 }, { "whale.ends", 0, -15, 64 }, { "whale.flames", -2, -15, 64 }
};

const whaley_world_size *whaley_world_info(int which) { return which >= 0 && which < WHALEY_WORLD_COUNT ? &sizes[which] : NULL; }

int whaley_world_find(const char *name)
{
	for (int i = 0; i < WHALEY_WORLD_COUNT; i++)
		if (!strcmp(sizes[i].name, name)) return i;
	return -1;
}

int whaley_world(const whaley *g, int which) { return whaley_world_info(which) ? g->world[which] : 0; }

void whaley_set_world(whaley *g, int which, int points)
{
	const whaley_world_size *size = whaley_world_info(which);
	if (!size) return;
	points = points < size->least ? size->least : points > size->most ? size->most : points;
	if (g->world[which] == points) return;
	g->world[which] = points;
	wy_game_world_changed(g);
}

void whaley_set_mover(whaley *g, whaley_mover move, void *context)
{
	g->mover = move;
	g->moverContext = context;
}

int whaley_screen_width(const whaley *g) { return g->cfg.screen_width; }
int whaley_screen_height(const whaley *g) { return g->cfg.screen_height; }

int whaley_texture_count(void) { return WY_TEX_COUNT; }

const char *whaley_texture_file(int texture)
{
	if (texture < 0 || texture >= WY_TEX_COUNT) return NULL;
	return wy_textures[texture].file;
}

void whaley_texture_size(int texture, int *width, int *height)
{
	if (texture < 0 || texture >= WY_TEX_COUNT) return;
	if (width) *width = wy_textures[texture].width;
	if (height) *height = wy_textures[texture].height;
}

int whaley_draw_letter(const whaley_draw *d)
{
	for (int f = 0; f < WY_FONT_COUNT; f++) {
		const wy_fontinfo *font = &wy_fonts[f];
		if (d->type != WHALEY_DRAW_QUAD || d->texture != font->tex) continue;
		for (int i = 0; i < font->nglyphs; i++) {
			const wy_glyph *l = &font->glyphs[i];
			if (d->src_x == l->x && d->src_y == l->y && d->src_w == l->width && d->src_h == l->height) return l->id;
		}
	}
	return 0;
}

void whaley_level_tilemap(int level, whaley_tilemap *out)
{
	if (!out) return;
	memset(out, 0, sizeof *out);
	if (level < 0 || level >= WY_LEVEL_VARIANTS * WY_NUM_LEVELS) return;
	const wy_levelinfo *l = &wy_levels[level];
	out->map_w = l->map_w;
	out->map_h = l->map_h;
	out->tile_w = l->tile_w;
	out->tile_h = l->tile_h;
	out->tiles = l->bg;
	out->texture = l->bg_tex;
	out->first_gid = l->bg_first_gid;
	out->spacing = l->bg_spacing;
	out->margin = l->bg_margin;
	out->meta = l->meta;
	out->wall = l->gid_wall;
	out->ground = l->gid_ground;
}

const char *whaley_sound_file(int sound)
{
	static const char *const files[WHALEY_SND_COUNT] = {
		"bounce01.wav", "flame01.wav", "jump01.wav", "coin01.wav", "goal01.wav",
		"bg01.mp3", "knock.mp3", "pause01.wav", "A.mp3", "B.mp3"
	};
	if (sound < 0 || sound >= WHALEY_SND_COUNT) return NULL;
	return files[sound];
}

size_t whaley_save_size(const whaley *g)
{
	return g->saveSize;
}

size_t whaley_save_data(const whaley *g, void *buffer, size_t size)
{
	if (buffer && size && g->saveSize) memcpy(buffer, g->saveData, size < g->saveSize ? size : g->saveSize);
	return g->saveSize;
}
