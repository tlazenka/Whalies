/*
 * The game in letters (see letters.h).
 */
#include "letters.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "screen.h"

#define WALL 0x8A8A8Au
#define GROUND 0xD7AF5Fu
#define COIN 0xFFFF00u
#define FLAME 0xFF8700u
#define ASHES 0x585858u
#define WHALE 0xFFFFFFu
#define WRITING 0xFFFFFFu
#define FRAME 0xD7AF00u

static const viewport *view;
static const whaley_draw *hole;         /* what is drawn now is cut into squares, of which only some still show */
static double width, height;            /* of the game's screen, in points */
static int over_picture;

double viewport_y(const viewport *v, double row) { return row * v->height + (row < v->bar ? 0 : v->skipped); }

/* the middle of a character on the game's screen, from the top left */
static double mid_x(int col) { return (col + 0.5) * view->width; }
static double mid_y(int row) { return viewport_y(view, row) + view->height / 2; }

static int row_at(double y)
{
	int row = (int)floor(y / view->height);
	if (row < view->bar) return row;
	row = (int)floor((y - view->skipped) / view->height);
	return row < view->bar ? -1 : row;
}

static void put(int col, int row, unsigned ch, unsigned color)
{
	if (col < 0 || row < 0 || col >= view->cols || row >= view->rows) return;
	if (hole) {
		int c = (int)(mid_x(col) / width * hole->grid_cols), r = (int)((height - mid_y(row)) / height * hole->grid_rows);
		if (c < 0 || r < 0 || c >= hole->grid_cols || r >= hole->grid_rows || !hole->grid_on[c * hole->grid_rows + r]) return;
	}
	if (over_picture) screen_write(col, row, ch, color);
	else screen_put(col, row, ch, color, SCREEN_OWN);
}

static void put_text(int col, int row, const char *text, unsigned color)
{
	for (; *text; text++, col++) put(col, row, (unsigned char)*text, color);
}

/* Where a thing of the draw list is on the screen: its middle and its size, whichever way it is turned */
typedef struct { double x, y, w, h; } place;

static place place_of(const whaley_draw *d)
{
	double cx = d->x + d->w / 2, cy = d->y + d->h / 2;
	place p = { d->a * cx + d->c * cy + d->tx, height - (d->b * cx + d->d * cy + d->ty), hypot(d->a, d->b) * d->w, hypot(d->c, d->d) * d->h };
	return p;
}

/* A sprite of letters with its middle where the thing's is; a dot shows what is behind it. */
static void stamp(place p, const char *const *lines, int n, unsigned color)
{
	int w = (int)strlen(lines[0]), left = (int)floor(p.x / view->width - w / 2.0 + 0.5), top = row_at(p.y - n * view->height / 2 + view->height / 2);
	for (int i = 0; i < n; i++)
		for (int k = 0; k < w; k++) if (lines[i][k] != '.') put(left + k, top + i, (unsigned char)lines[i][k], color);
}

/* ---- what there is ---- */

static void tiles(const whaley_draw *d)
{
	whaley_tilemap m;
	whaley_level_tilemap(d->level, &m);
	for (int row = view->bar; row < view->rows; row++) {
		for (int col = 0; col < view->cols; col++) {
			double x = mid_x(col) - d->tx, up = height - mid_y(row) - d->ty;             /* in the level, from its lower left */
			int across = (int)floor(x / m.tile_w), high = (int)floor(up / m.tile_h);
			if (across < 0 || across >= m.map_w) continue;
			int here = high >= 0 && high < m.map_h ? m.meta[(m.map_h - 1 - high) * m.map_w + across] : 0;
			int over = high >= -1 && high < m.map_h - 1 ? m.meta[(m.map_h - 2 - high) * m.map_w + across] : 0;
			if (here == m.wall) put(col, row, '#', WALL);
			/* The whale stands on the lower edge of a tile of ground: that is the topmost row of the one below. */
			else if (over == m.ground && up + view->height > (high + 1) * m.tile_h) put(col, row, '=', GROUND);
		}
	}
}

/* Its outline, row by row.  It takes a whole number of characters each way, so that it keeps its shape when it moves. */
static void bubble(place p, unsigned color)
{
	int across = (int)(p.w / view->width + 0.5), down = (int)(p.h / view->height + 0.5);
	int first = (int)floor((p.x - p.w / 2) / view->width + 0.5), top = row_at(p.y - p.h / 2 + view->height / 2), middle = row_at(p.y);
	if (across < 2 || down < 2) { put((int)(p.x / view->width), middle, 'o', color); return; }
	if (top < 0) top = middle - down / 2;
	for (int row = 0, before = across / 2; row < down; row++) {
		int k = row < down - 1 - row ? row : down - 1 - row;                 /* so many rows from the nearer end */
		double up = 1 - (k + 0.5) * 2 / down;
		int in = (int)((1 - sqrt(1 - up * up)) * across / 2 + 0.5);          /* so far in from the edge */
		int upper = row < down / 2, next = k ? before : across - 1 - in;     /* as far as the row beyond it leaves open */
		if (!upper && row != down - 1) {
			double beyond = 1 - (k - 0.5) * 2 / down;
			next = k ? (int)((1 - sqrt(1 - beyond * beyond)) * across / 2 + 0.5) : next;
		}
		for (int c = in + 1; c < across - 1 - in; c++) if (!k || c < next || c > across - 1 - next) put(first + c, top + row, '-', color);
		put(first + in, top + row, up < 0.45 ? '(' : upper ? '/' : '\\', color);
		put(first + across - 1 - in, top + row, up < 0.45 ? ')' : upper ? '\\' : '/', color);
		before = in;
	}
}

static void whale(whaley *g, const whaley_draw *d, place p)
{
	whaley_level_view v[8];
	int n = whaley_level_views(g, v, 8), dead = 0, won = 0;
	for (int i = 0; i < n; i++) if (v[i].scene == d->scene) { dead = v[i].dead; won = v[i].won; }
	/* 32 x 32 points: two, three or four rows, and an eye that looks where it goes */
	int rows = (int)(32 / view->height + 0.5), cols = (int)(32 / view->width + 0.5), eyes = rows > 2;
	char lines[8][24];
	const char *sprite[8];
	if (rows < 1) rows = 1;
	if (rows > 8) rows = 8;
	if (cols > 23) cols = 23;
	if (cols < 3) cols = 3;
	for (int y = 0; y < rows; y++) {
		memset(lines[y], y == rows - 1 ? '_' : y == 0 && eyes ? '-' : ' ', (size_t)cols);
		lines[y][cols] = 0;
		lines[y][0] = y == 0 ? '/' : y == rows - 1 ? '\\' : '|';
		lines[y][cols - 1] = y == 0 ? '\\' : y == rows - 1 ? '/' : '|';
		sprite[y] = lines[y];
	}
	char eye = dead ? 'x' : won ? '^' : 'o';
	int at = d->flip_x ? 1 : cols - 3;
	lines[eyes][at] = lines[eyes][at + 1] = eye;
	stamp(p, sprite, rows, dead ? 0xFF2C38u : WHALE);
}

/* A picture on the menu's wall: its frame, and the number of its level if there is one in it */
static void picture(place p, int level)
{
	int left = (int)(p.x / view->width - p.w / view->width / 2 + 0.5), right = left + (int)(p.w / view->width + 0.5) - 1;
	int top = row_at(p.y - p.h / 2 + view->height / 2), bottom = top + (int)(p.h / view->height + 0.5) - 1;
	if (level) {
		put((int)(p.x / view->width), row_at(p.y), (unsigned)('0' + level), WRITING);
		return;
	}
	for (int row = top; row <= bottom; row++)
		for (int col = left; col <= right; col++) {
			int side = col == left || col == right, end = row == top || row == bottom;
			if (side || end) put(col, row, side && end ? '+' : side ? '|' : '-', FRAME);
		}
}

/* Letters that stand in a line are a text, and go side by side, from where the first one is, or around the middle of the screen if
 * they are in the middle.  A space has no picture, so there is a gap instead. */
static int writing(const whaley_draw *d, int n)
{
	char text[80];
	int count = 0, used = 0;
	place first = place_of(d), last = first;
	double step = !strcmp(whaley_texture_file(d->texture), "game_font.png") ? 16 : first.w + 4;
	for (; used < n && count < (int)sizeof text - 12; used++) {
		int letter = whaley_draw_letter(&d[used]);
		place p = place_of(&d[used]);
		if (!letter || d[used].texture != d->texture) break;
		if (used && (fabs(p.y - last.y) > 10 || p.x <= last.x || p.x - last.x > 9 * step)) break;
		for (double gap = p.x - last.x - 1.5 * step; used && gap > 0; gap -= step) text[count++] = ' ';
		text[count++] = (char)(letter < 127 ? letter : '?');
		last = p;
	}
	text[count] = 0;
	double middle = (first.x + last.x) / 2;
	int left = (int)floor(fabs(middle - width / 2) < 6 ? middle / view->width - count / 2.0 + 0.5 : (first.x - first.w / 2) / view->width + 0.5);
	if (d->alpha) put_text(left, row_at(first.y), text, WRITING);
	return used ? used : 1;
}

/* something opaque is drawn over it later */
static int covered(const whaley_draw *d, int i, int to)
{
	place p = place_of(&d[i]);
	while (++i < to) {
		if (d[i].type != WHALEY_DRAW_RECT || d[i].alpha <= 200) continue;
		place over = place_of(&d[i]);
		if (fabs(p.x - over.x) < over.w / 2 && fabs(p.y - over.y) < over.h / 2) return 1;
	}
	return 0;
}

static void range(whaley *g, const whaley_draw *d, int from, int to)
{
	static const char *const coin[] = { "($)" }, *const flame[] = { "^^^" }, *const ashes[] = { ",.," }, *const goal[] = { "(O)" };
	for (int i = from; i < to; i++) {
		const char *file = d[i].texture >= 0 ? whaley_texture_file(d[i].texture) : "";
		place p = place_of(&d[i]);
		int level = 0;
		if (over_picture && d[i].type != WHALEY_DRAW_GRID_BEGIN) {
			if (!strcmp(file, "game_font.png") && !covered(d, i, to)) i += writing(&d[i], to - i) - 1;
		} else if (d[i].type == WHALEY_DRAW_GRID_BEGIN) {
			const whaley_draw *outer = hole;
			int end = i + 1;
			for (int depth = 1; end < to; end++) {
				if (d[end].type == WHALEY_DRAW_GRID_BEGIN) depth++;
				else if (d[end].type == WHALEY_DRAW_GRID_END && --depth == 0) break;
			}
			/* what shows of it hides what is behind */
			hole = &d[i];
			for (int k = 0; !over_picture && k < view->rows * view->cols; k++) put(k % view->cols, k / view->cols, ' ', SCREEN_OWN);
			range(g, d, i + 1, end);
			hole = outer;
			i = end;
		} else if (d[i].type == WHALEY_DRAW_TILEMAP) {
			tiles(&d[i]);
		} else if (d[i].type == WHALEY_DRAW_RECT) {
			/* something opaque, like the bar */
			for (int row = 0; d[i].alpha > 200 && row < view->rows; row++)
				for (int col = 0; col < view->cols; col++)
					if (fabs(mid_x(col) - p.x) < p.w / 2 && fabs(mid_y(row) - p.y) < p.h / 2) put(col, row, ' ', SCREEN_OWN);
		} else if (d[i].type != WHALEY_DRAW_QUAD || !d[i].alpha) {
			continue;
		} else if (whaley_draw_letter(&d[i])) {
			i += writing(&d[i], to - i) - 1;
		} else if (d[i].role == WHALEY_ROLE_WHALE) {
			whale(g, &d[i], p);
		} else if (d[i].role == WHALEY_ROLE_FLAME) {
			int burns = strstr(file, "flame01") != NULL && d[i].alpha > 128;
			stamp(p, burns ? flame : ashes, 1, burns ? FLAME : ASHES);
		} else if (strstr(file, "bubble")) {
			bubble(p, (unsigned)d[i].red << 16 | (unsigned)d[i].green << 8 | d[i].blue);
		} else if (!strcmp(file, "coin.png")) {
			if (p.w > 2 * view->width) stamp(p, coin, 1, COIN);
			else put((int)(p.x / view->width), row_at(p.y), '$', COIN);
		} else if (!strcmp(file, "goal01.png")) {
			stamp(p, goal, 1, WRITING);
		} else if (d[i].role == WHALEY_ROLE_SPOUT) {
			put((int)(p.x / view->width), row_at(p.y), ':', 0x87D7FFu);
		} else if (!strcmp(file, "frame.png")) {
			picture(p, 0);
		} else if (d[i].role != WHALEY_ROLE_PAINTING && p.w < width / 2 && sscanf(file, "level%d", &level) == 1) {
			picture(p, level);
		}
	}
}

static void draw(whaley *g, const viewport *v)
{
	int n;
	const whaley_draw *list = whaley_draw_list(g, &n);
	view = v;
	hole = NULL;
	width = whaley_screen_width(g);
	height = whaley_screen_height(g);
	range(g, list, 0, n);
}

void letters_draw(whaley *g, const viewport *v)
{
	over_picture = 0;
	draw(g, v);
}

void letters_write(whaley *g, const viewport *v)
{
	over_picture = 1;
	draw(g, v);
}
