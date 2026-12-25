/*
 * Game data compiled into the core (see tools/bake_assets.py).
 *
 * These tables are everything the game logic needs from the original
 * resource files; a front end can read them too (frame rectangles, glyph
 * rectangles, tile ids) to draw what the core describes.
 */
#ifndef WY_DATA_H
#define WY_DATA_H

#include "wy_data_ids.h"

#define WY_NUM_LEVELS 6
#define WY_LEVEL_VARIANTS 2          /* 0: 3.5-inch files, 1: the "-568h" files */

typedef struct {
	const char *file;            /* its file in Assets */
	int width, height;           /* pixels (== points: the game runs at content scale 1) */
	int has_alpha;
} wy_texinfo;

typedef struct {
	const char *name;            /* frame name in the sprite sheet's .plist */
	int tex;
	double x, y, w, h;           /* rectangle inside the texture, origin top-left */
	double offset_x, offset_y;
	int original_w, original_h;  /* untrimmed size: the sprite's content size */
} wy_frameinfo;

typedef struct {
	int id;                      /* character code */
	int x, y, width, height;     /* rectangle inside the font texture */
	int xoffset, yoffset, xadvance;
} wy_glyph;

typedef struct {
	const char *file;
	int tex;
	int common_height;
	int nglyphs;
	const wy_glyph *glyphs;
} wy_fontinfo;

enum { WY_OBJ_OTHER, WY_OBJ_BUBBLE, WY_OBJ_COIN };

typedef struct { int x, y, kind; } wy_object;      /* "Objects" group, file order */
typedef struct { int x, y, phase; } wy_flame;      /* "Flames" group, file order */

typedef struct {
	int map_w, map_h;            /* in tiles */
	int tile_w, tile_h;          /* in points */
	const unsigned char *meta;   /* "Meta" layer global tile ids, row 0 at the top */
	const unsigned char *bg;     /* "Background" layer global tile ids */
	int gid_wall, gid_ground;    /* meta tiles carrying IsWall / IsGround */
	int bg_tex, bg_first_gid, bg_spacing, bg_margin;   /* tileset the background draws with */
	int nobjects;
	const wy_object *objects;
	int nflames;
	const wy_flame *flames;
	int player_x, player_y;      /* "PlayerOrigin" */
	int goal_x, goal_y;          /* "Goal" */
} wy_levelinfo;

extern const wy_texinfo wy_textures[WY_TEX_COUNT];
extern const wy_frameinfo wy_frames[WY_FRAME_COUNT];
extern const wy_fontinfo wy_fonts[WY_FONT_COUNT];
extern const wy_levelinfo wy_levels[WY_LEVEL_VARIANTS * WY_NUM_LEVELS];

#endif
