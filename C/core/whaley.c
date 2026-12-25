/*
 * Whaley portable core -- the public interface (see whaley.h).
 */
#include "wy_game.h"

#include <stdlib.h>
#include <string.h>

/* AppDelegate.m, -application:didFinishLaunchingWithOptions: */
whaley *whaley_create(const whaley_config *cfg)
{
	whaley *g = wy_alloc(sizeof *g);
	if (cfg) g->cfg = *cfg;
	if (g->cfg.screen_width <= 0 || g->cfg.screen_height <= 0) {
		g->cfg.screen_width = 320;
		g->cfg.screen_height = 568;
	}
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

void whaley_destroy(whaley *g)
{
	if (!g) return;
	wy_engine_destroy(g);
	for (int i = 0; i < g->ngridFlags; i++) free(g->gridFlags[i]);
	free(g->gridFlags);
	free(g->draws);
	free(g->saveData);
	free(g);
}

void whaley_set_invincible(whaley *g, int on) { g->invincible = on != 0; }
int whaley_invincible(const whaley *g) { return g->invincible; }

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
