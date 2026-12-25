/*
 * The draw list as a picture (see picture.h).
 *
 * This does what the window's painter has OpenGL do: textures with
 * premultiplied alpha, (ONE, ONE_MINUS_SRC_ALPHA), linear filtering but for
 * tiles and faces, and a pixel belongs to a quad if its centre does.
 */
#include "picture.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The one that raylib brings along */
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_NO_LINEAR
#define STBI_NO_GIF
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#endif
#include "stb_image.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

typedef struct { unsigned char r, g, b, a; } pixel;
typedef struct { pixel *pixels; int w, h; bool loaded; } image;
typedef struct { int left, top, right, bottom; } box;

static const char *folder;
static int width, height;
static pixel *canvas;
static image *images;
static bool with_writing;

static int mul(int a, int b) { int t = a * b + 128; return (t + (t >> 8)) >> 8; }              /* a * b / 255, rounded */

static const image *get_image(int texture)
{
	image *i = &images[texture];
	if (i->loaded) return i;
	char path[1024];
	int n;
	snprintf(path, sizeof path, "%s/%s", folder, whaley_look_texture_file(texture));
	i->pixels = (pixel *)stbi_load(path, &i->w, &i->h, &n, 4);
	for (int k = 0; i->pixels && k < i->w * i->h; k++) {
		pixel *p = &i->pixels[k];
		p->r = (unsigned char)mul(p->r, p->a);
		p->g = (unsigned char)mul(p->g, p->a);
		p->b = (unsigned char)mul(p->b, p->a);
	}
	i->loaded = true;
	return i;
}

bool picture_open(const char *resources, int w, int h)
{
	char path[1024];
	snprintf(path, sizeof path, "%s/game_font.png", resources);
	FILE *f = fopen(path, "rb");
	if (!f) return false;
	fclose(f);
	folder = resources;
	width = w;
	height = h;
	canvas = malloc(sizeof *canvas * (size_t)(w * h));
	images = calloc((size_t)whaley_look_texture_count(), sizeof *images);
	if (!canvas || !images) abort();
	return true;
}

void picture_close(void)
{
	for (int i = 0; images && i < whaley_look_texture_count(); i++) stbi_image_free(images[i].pixels);
	free(images);
	free(canvas);
	images = NULL;
	canvas = NULL;
}

/* A texel, or a mixture of four, tinted and put over what is there.  `tint` is premultiplied. */
static inline void put(pixel *under, pixel t, pixel tint, bool additive)
{
	if (!t.a) return;
	int r = mul(t.r, tint.r), g = mul(t.g, tint.g), b = mul(t.b, tint.b), a = mul(t.a, tint.a), rest = 255 - a;
	if (additive) { r = mul(r, a); g = mul(g, a); b = mul(b, a); rest = 255; }
	r += mul(under->r, rest);
	g += mul(under->g, rest);
	b += mul(under->b, rest);
	under->r = (unsigned char)(r > 255 ? 255 : r);
	under->g = (unsigned char)(g > 255 ? 255 : g);
	under->b = (unsigned char)(b > 255 ? 255 : b);
}

static int within(int v, int n) { return v < 0 ? 0 : v >= n ? n - 1 : v; }

static pixel mixed(const image *i, double x, double y)
{
	x -= 0.5;
	y -= 0.5;
	int x0 = (int)floor(x), y0 = (int)floor(y), fx = (int)((x - x0) * 256), fy = (int)((y - y0) * 256);
	const pixel *upper = &i->pixels[within(y0, i->h) * i->w], *lower = &i->pixels[within(y0 + 1, i->h) * i->w];
	int left = within(x0, i->w), right = within(x0 + 1, i->w);
	pixel p;
#define MIX(c) p.c = (unsigned char)(((upper[left].c * (256 - fx) + upper[right].c * fx) * (256 - fy) \
                                    + (lower[left].c * (256 - fx) + lower[right].c * fx) * fy + 32768) >> 16)
	MIX(r); MIX(g); MIX(b); MIX(a);
#undef MIX
	return p;
}

/* What is drawn covers (x, y)-(x + w, y + h) in its own space, and there it shows the rectangle (sx, sy, sw, sh) of the image,
 * from the top down.  Without an image it is of one colour. */
static void quad(const whaley_draw *d, const image *i, bool smooth, double x, double y, double w, double h,
                 double sx, double sy, double sw, double sh, box clip)
{
	pixel tint = { (unsigned char)(d->red * d->alpha / 255), (unsigned char)(d->green * d->alpha / 255),
	               (unsigned char)(d->blue * d->alpha / 255), d->alpha }, white = { 255, 255, 255, 255 };
	double det = d->a * d->d - d->b * d->c, minx = 1e9, maxx = -1e9, miny = 1e9, maxy = -1e9;
	if (!d->alpha || det == 0 || w <= 0 || h <= 0) return;
	for (int k = 0; k < 4; k++) {
		double cx = x + (k & 1 ? w : 0), cy = y + (k & 2 ? h : 0);
		double X = d->a * cx + d->c * cy + d->tx, Y = height - (d->b * cx + d->d * cy + d->ty);
		minx = fmin(minx, X); maxx = fmax(maxx, X); miny = fmin(miny, Y); maxy = fmax(maxy, Y);
	}
	int left = (int)fmax(clip.left, ceil(minx - 0.5)), right = (int)fmin(clip.right, ceil(maxx - 0.5));
	int top = (int)fmax(clip.top, ceil(miny - 0.5)), bottom = (int)fmin(clip.bottom, ceil(maxy - 0.5));
	bool upright = d->b == 0 && d->c == 0, plain = d->red == 255 && d->green == 255 && d->blue == 255 && d->alpha == 255 && !d->additive;
	for (int py = top; py < bottom; py++) {
		double X = left + 0.5 - d->tx, Y = height - (py + 0.5) - d->ty;
		/* 0 to 1 from left to right and from top to bottom, and how that changes from one pixel to the next */
		double u = ((d->d * X - d->c * Y) / det - x) / w, v = 1 - ((d->a * Y - d->b * X) / det - y) / h;
		double du = d->d / det / w, dv = d->b / det / h;
		if (d->flip_x) { u = 1 - u; du = -du; }
		if (d->flip_y) { v = 1 - v; dv = -dv; }
		u = sx + u * sw; du *= sw;
		v = sy + v * sh; dv *= sh;
		pixel *p = &canvas[py * width + left];
		if (!i) {
			for (int px = left; px < right; px++, p++, u += du, v += dv)
				if (upright || (u >= sx && u < sx + sw && v >= sy && v < sy + sh)) put(p, white, tint, d->additive);
			continue;
		}
		/* pixel on pixel there is nothing to mix */
		bool exact = !smooth || (upright && fabs(fabs(du) - 1) < 1e-9 && fabs(fabs(d->d) * h - sh) < 1e-6
		                         && fabs(u - floor(u) - 0.5) < 1e-6 && fabs(v - floor(v) - 0.5) < 1e-6);
		if (exact && upright) {
			const pixel *row = &i->pixels[within((int)floor(v), i->h) * i->w];
			for (int px = left; px < right; px++, p++, u += du) {
				pixel t = row[within((int)u, i->w)];
				if (plain && t.a == 255) *p = t;
				else put(p, t, tint, d->additive);
			}
		} else {
			for (int px = left; px < right; px++, p++, u += du, v += dv) {
				if (!upright && (u < sx || u >= sx + sw || v < sy || v >= sy + sh)) continue;
				pixel t = exact ? i->pixels[within((int)floor(v), i->h) * i->w + within((int)floor(u), i->w)] : mixed(i, u, v);
				put(p, t, tint, d->additive);
			}
		}
	}
}

static void tiles(const whaley_draw *d, box clip)
{
	whaley_tilemap m;
	whaley_level_tilemap(d->level, &m);
	const image *i = get_image(d->texture);
	if (!m.tiles || !i->pixels) return;
	int per_row = (i->w - m.margin * 2 + m.spacing) / (m.tile_w + m.spacing);
	for (int k = 0; k < m.map_w * m.map_h; k++) {
		int id = m.tiles[k] - m.first_gid, x = k % m.map_w * m.tile_w, y = (m.map_h - 1 - k / m.map_w) * m.tile_h;
		if (!m.tiles[k] || y + d->ty > height || y + d->ty < -m.tile_h || x + d->tx > width || x + d->tx < -m.tile_w) continue;
		quad(d, i, !whaley_look_texture_unsmoothed(d->texture), x, y, m.tile_w, m.tile_h,
		     id % per_row * (m.tile_w + m.spacing) + m.margin, id / per_row * (m.tile_h + m.spacing) + m.margin, m.tile_w, m.tile_h, clip);
	}
}

static int edge(double v) { return (int)ceil(v - 0.5); }

static void range(const whaley_draw *d, int from, int to, box clip)
{
	for (int i = from; i < to; i++) {
		if (d[i].type == WHALEY_DRAW_QUAD && d[i].texture >= 0) {
			const image *im = get_image(d[i].texture);
			if (!with_writing && !strcmp(whaley_look_texture_file(d[i].texture), "game_font.png")) continue;
			if (im->pixels) quad(&d[i], im, !whaley_look_texture_unsmoothed(d[i].texture), d[i].x, d[i].y, d[i].w, d[i].h,
			                     d[i].src_x, d[i].src_y, d[i].src_w, d[i].src_h, clip);
		} else if (d[i].type == WHALEY_DRAW_RECT) {
			quad(&d[i], NULL, false, d[i].x, d[i].y, d[i].w, d[i].h, 0, 0, 1, 1, clip);
		} else if (d[i].type == WHALEY_DRAW_TILEMAP) {
			tiles(&d[i], clip);
		} else if (d[i].type == WHALEY_DRAW_GRID_BEGIN) {
			/* of what follows only some squares of the screen still show */
			const whaley_draw *g = &d[i];
			int end = i + 1, count = g->grid_cols * g->grid_rows;
			for (int depth = 1; end < to; end++) {
				if (d[end].type == WHALEY_DRAW_GRID_BEGIN) depth++;
				else if (d[end].type == WHALEY_DRAW_GRID_END && --depth == 0) break;
			}
			for (int k = 0; k < count; k++) {
				double w = (double)width / g->grid_cols, h = (double)height / g->grid_rows;
				int col = k / g->grid_rows, row = k % g->grid_rows;
				box square = { edge(col * w), height - edge((row + 1) * h), edge((col + 1) * w), height - edge(row * h) };
				if (square.left < clip.left) square.left = clip.left;
				if (square.top < clip.top) square.top = clip.top;
				if (square.right > clip.right) square.right = clip.right;
				if (square.bottom > clip.bottom) square.bottom = clip.bottom;
				if (g->grid_on[k]) range(d, i + 1, end, square);
			}
			i = end;
		}
	}
}

void picture_paint(const whaley_draw *list, int n, bool writing)
{
	with_writing = writing;
	box all = { 0, 0, width, height };
	memset(canvas, 0, sizeof *canvas * (size_t)(width * height));
	range(list, 0, n, all);
}

void picture_shrink(double x, double y, double w, double h, int cols, int rows, unsigned char *rgb)
{
	for (int row = 0; row < rows; row++) {
		int top = edge(y + row * h / rows), bottom = edge(y + (row + 1) * h / rows);
		for (int col = 0; col < cols; col++, rgb += 3) {
			int left = edge(x + col * w / cols), right = edge(x + (col + 1) * w / cols), r = 0, g = 0, b = 0;
			int all = (right - left) * (bottom - top);
			for (int py = top < 0 ? 0 : top; py < bottom && py < height; py++) {
				const pixel *p = &canvas[py * width];
				for (int px = left < 0 ? 0 : left; px < right && px < width; px++) { r += p[px].r; g += p[px].g; b += p[px].b; }
			}
			if (all < 1) all = 1;
			rgb[0] = (unsigned char)((r + all / 2) / all);
			rgb[1] = (unsigned char)((g + all / 2) / all);
			rgb[2] = (unsigned char)((b + all / 2) / all);
		}
	}
}
