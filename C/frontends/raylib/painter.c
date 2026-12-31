/* Whaley -- raylib painter for the portable game's draw list. */
#include "painter.h"
#include "rlgl.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- textures ----------------------------------------------------------
 * The original loads its images with premultiplied alpha and blends with
 * (ONE, ONE_MINUS_SRC_ALPHA); so does this.  raylib's software renderer
 * only knows (SRC_ALPHA, ONE_MINUS_SRC_ALPHA), which gives the same picture
 * from images and colours that are not premultiplied. */

#if defined(GRAPHICS_API_OPENGL_SOFTWARE)
#define PREMULTIPLIED 0
#else
#define PREMULTIPLIED 1
#endif

typedef struct { Texture2D image; bool loaded; } sprite;

struct whaley_painter {
	char *resources;
	int width, height;                   /* target pixels */
	float scale_x, scale_y;              /* target pixels per point */
	sprite textures[];
};

const char *whaley_painter_images(const char *given)
{
	static const char *const candidates[] = {
#if defined(PLATFORM_WEB)
		"assets",                             /* of the desks, which have those of the stadium there as well */
#endif
		"resources", "Assets", "../Assets",
		"%sresources", "%s../Resources", "%s../Resources/whaley", "%s.", "%swhaley", "%s../../Assets", "%s../../../Assets",
	};
	static char found[1024];
	for (size_t i = 0; i < (given ? 1 : sizeof candidates / sizeof *candidates); i++) {
		const char *where = given ? given : candidates[i];
		if (!given && strstr(where, "%s")) snprintf(found, sizeof found, where, GetApplicationDirectory());
		else snprintf(found, sizeof found, "%s", where);
		if (FileExists(TextFormat("%s/game_font.png", found))) return found;
	}
	return NULL;
}

whaley_painter *whaley_painter_create(const char *resources)
{
	whaley_painter *p = calloc(1, sizeof *p + (size_t)whaley_look_texture_count() * sizeof(sprite));
	if (!p) return NULL;
	size_t length = strlen(resources) + 1;
	p->resources = malloc(length);
	if (!p->resources) { free(p); return NULL; }
	memcpy(p->resources, resources, length);
	return p;
}

void whaley_painter_destroy(whaley_painter *p)
{
	if (!p) return;
	for (int i = 0; i < whaley_look_texture_count(); i++)
		if (p->textures[i].image.id) UnloadTexture(p->textures[i].image);
	free(p->resources);
	free(p);
}

static Texture2D get_texture(whaley_painter *p, int index)
{
	sprite *s = &p->textures[index];
	if (!s->loaded) {
		const char *file = whaley_look_texture_file(index);
		Image img = LoadImage(TextFormat("%s/%s", p->resources, file));
		if (img.data) {
			ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
			if (PREMULTIPLIED) ImageAlphaPremultiply(&img);
			s->image = LoadTextureFromImage(img);
			UnloadImage(img);
			/* cocos2d filters sprite textures linearly and tile sets not at all */
			SetTextureFilter(s->image, whaley_look_texture_unsmoothed(index) ? TEXTURE_FILTER_POINT : TEXTURE_FILTER_BILINEAR);
			SetTextureWrap(s->image, TEXTURE_WRAP_CLAMP);
		} else {
			TraceLog(LOG_WARNING, "WHALEY: missing image %s", file);
		}
		s->loaded = true;
	}
	return s->image;
}

/* ---- painting the draw list -------------------------------------------- */

static void vertex(whaley_painter *p, const whaley_draw *d, float x, float y, float u, float v)
{
	/* node space -> screen points, origin bottom-left -> raylib's top-left */
	float X = (float)(d->a * x + d->c * y + d->tx);
	float Y = (float)(d->b * x + d->d * y + d->ty);
	rlTexCoord2f(u, v);
	rlVertex2f(X * p->scale_x, (float)p->height - Y * p->scale_y);
}

static void quad(whaley_painter *p, const whaley_draw *d, Texture2D tex, float x, float y, float w, float h,
                 float u0, float v0, float u1, float v1)
{
	unsigned char a = d->alpha, r = d->red, g = d->green, b = d->blue;
	if (PREMULTIPLIED) {                  /* as cocos2d computes the colour of its quads */
		r = (unsigned char)(r * a / 255);
		g = (unsigned char)(g * a / 255);
		b = (unsigned char)(b * a / 255);
	}
	rlSetTexture(tex.id);
	rlBegin(RL_QUADS);
	rlColor4ub(r, g, b, a);
	rlNormal3f(0.0f, 0.0f, 1.0f);
	vertex(p, d, x, y + h, u0, v0);          /* top left */
	vertex(p, d, x, y, u0, v1);              /* bottom left */
	vertex(p, d, x + w, y, u1, v1);          /* bottom right */
	vertex(p, d, x + w, y + h, u1, v0);      /* top right */
	rlEnd();
	rlSetTexture(0);
}

static void draw_tilemap(whaley_painter *p, const whaley_draw *d)
{
	whaley_tilemap tm;
	whaley_level_tilemap(d->level, &tm);
	if (!tm.tiles) return;
	Texture2D tex = get_texture(p, d->texture);
	if (!tex.id) return;
	int per_row = (tex.width - tm.margin * 2 + tm.spacing) / (tm.tile_w + tm.spacing);
	if (per_row < 1) return;
	for (int row = 0; row < tm.map_h; row++) {
		for (int col = 0; col < tm.map_w; col++) {
			int gid = tm.tiles[row * tm.map_w + col];
			if (!gid) continue;
			int id = gid - tm.first_gid;
			float sx = (float)((id % per_row) * (tm.tile_w + tm.spacing) + tm.margin);
			float sy = (float)((id / per_row) * (tm.tile_h + tm.spacing) + tm.margin);
			quad(p, d, tex, (float)(col * tm.tile_w), (float)((tm.map_h - row - 1) * tm.tile_h), (float)tm.tile_w, (float)tm.tile_h,
			     sx / tex.width, sy / tex.height, (sx + tm.tile_w) / tex.width, (sy + tm.tile_h) / tex.height);
		}
	}
}

static void draw_one(whaley_painter *p, const whaley_draw *d)
{
	switch (d->type) {
	case WHALEY_DRAW_QUAD: {
		if (d->texture < 0) break;
		Texture2D tex = get_texture(p, d->texture);
		if (!tex.id) break;
		float u0 = d->src_x / tex.width, u1 = (d->src_x + d->src_w) / tex.width;
		float v0 = d->src_y / tex.height, v1 = (d->src_y + d->src_h) / tex.height;
		if (d->flip_x) { float t = u0; u0 = u1; u1 = t; }
		if (d->flip_y) { float t = v0; v0 = v1; v1 = t; }
		/* Dust: the original's (SRC_ALPHA, ONE) on its premultiplied colours.
		 * (The software renderer cannot add; there dust is blended like
		 * everything else.) */
		if (d->additive) { rlDrawRenderBatchActive(); rlSetBlendMode(BLEND_ADDITIVE); }
		quad(p, d, tex, d->x, d->y, d->w, d->h, u0, v0, u1, v1);
		if (d->additive) { rlDrawRenderBatchActive(); rlSetBlendMode(PREMULTIPLIED ? BLEND_ALPHA_PREMULTIPLY : BLEND_ALPHA); }
		break;
	}
	case WHALEY_DRAW_RECT: {
		Texture2D tex = GetShapesTexture();
		Rectangle s = GetShapesTextureRectangle();
		quad(p, d, tex, d->x, d->y, d->w, d->h, s.x / tex.width, s.y / tex.height,
		     (s.x + s.width) / tex.width, (s.y + s.height) / tex.height);
		break;
	}
	case WHALEY_DRAW_TILEMAP:
		draw_tilemap(p, d);
		break;
	default:
		break;
	}
}

/* A pixel belongs to a tile when its centre does, as a GPU rasterises the
 * tile's quad. */
static int edge(double v) { return (int)ceil(v - 0.5); }

static void draw_range(whaley_painter *p, const whaley_draw *d, int from, int to);

static void draw_grid(whaley_painter *p, const whaley_draw *d, int begin, int end)
{
	const whaley_draw *gd = &d[begin];
	double step_x = (double)p->width / gd->grid_cols, step_y = (double)p->height / gd->grid_rows;
	for (int col = 0; col < gd->grid_cols; col++) {
		/* neighbouring tiles of a column that still show are painted in one go */
		for (int row = 0; row < gd->grid_rows;) {
			if (!gd->grid_on[col * gd->grid_rows + row]) { row++; continue; }
			int last = row;
			while (last + 1 < gd->grid_rows && gd->grid_on[col * gd->grid_rows + last + 1]) last++;
			int x0 = edge(col * step_x), x1 = edge((col + 1) * step_x);
			int y0 = edge(row * step_y), y1 = edge((last + 1) * step_y);     /* from the bottom */
			if (x1 > x0 && y1 > y0) {
				BeginScissorMode(x0, p->height - y1, x1 - x0, y1 - y0);
				draw_range(p, d, begin + 1, end);
				EndScissorMode();
			}
			row = last + 1;
		}
	}
}

static void draw_range(whaley_painter *p, const whaley_draw *d, int from, int to)
{
	for (int i = from; i < to; i++) {
		if (d[i].type == WHALEY_DRAW_GRID_BEGIN) {
			int depth = 1, j = i + 1;
			for (; j < to; j++) {
				if (d[j].type == WHALEY_DRAW_GRID_BEGIN) depth++;
				else if (d[j].type == WHALEY_DRAW_GRID_END && --depth == 0) break;
			}
			draw_grid(p, d, i, j);
			i = j;
		} else {
			draw_one(p, &d[i]);
		}
	}
}

void whaley_painter_render(whaley_painter *p, RenderTexture2D target, const whaley *game, whaley_look *look)
{
	int n;
	const whaley_draw *d = look ? whaley_look_draw_list(look, game, &n) : whaley_draw_list(game, &n);
	p->width = target.texture.width;
	p->height = target.texture.height;
	p->scale_x = (float)p->width / whaley_screen_width(game);
	p->scale_y = (float)p->height / whaley_screen_height(game);
	BeginTextureMode(target);
	ClearBackground(BLACK);
	rlDisableBackfaceCulling();
	BeginBlendMode(PREMULTIPLIED ? BLEND_ALPHA_PREMULTIPLY : BLEND_ALPHA);
	draw_range(p, d, 0, n);
	EndBlendMode();
	rlEnableBackfaceCulling();
	EndTextureMode();
}
