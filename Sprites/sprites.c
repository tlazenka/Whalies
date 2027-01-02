/*
 * The model at work (see sprites.h).
 */
#include "sprites.h"

#include <string.h>

enum { HEAD = 16, LUCK = 256, SIDE = 16, MOST_CORNERS = 32 };

static unsigned word_at(const uint8_t *p) { return p[0] | (unsigned)p[1] << 8; }

bool sprites_open(sprites_model *m, const void *file, size_t size)
{
	const uint8_t *p = file;
	unsigned sum = 0;
	if (size < HEAD || memcmp(p, "SPRITES1", 8)) return false;
	const size_t n = p[8], r = p[9], w = p[10];
	if (n > SPRITES_MOST_IN_MIND || r > SPRITES_MOST_SIGNS || w > r || size != HEAD + r + LUCK * 2 + r * 3 * n + 3 * n * n + w * n + w || word_at(p + 12) != size) return false;
	for (size_t i = HEAD; i < size; i++) sum += p[i];
	if ((sum & 0xFFFF) != word_at(p + 14) || !memchr(p + HEAD, ':', r)) return false;
	*m = (sprites_model){ .mind = (int)n, .read = (int)r, .write = (int)w, .signs = (const char *)p + HEAD, .luck = p + HEAD + r };
	m->brings = (const int8_t *)m->luck + LUCK * 2;
	m->stays = m->brings + r * 3 * n;
	m->looks = m->stays + n * n;
	m->new = m->looks + n * n;
	m->fits = m->new + n * n;
	m->often = m->fits + w * n;
	return true;
}

uint32_t sprites_number(const char *text)
{
	uint32_t n = 0;
	for (; *text; text++) n = n * 31 + (uint8_t)*text;
	return n;
}

/* ---- the mind ---- */

static int between(int n, int low, int high) { return n < low ? low : n > high ? high : n; }

/* Down by a power of 2, and always to the smaller number, as the processor does it */
static int down(int n, int by) { return n >= 0 ? n >> by : -((-n + (1 << by) - 1) >> by); }

static int sum_of(const int8_t *row, const int8_t *mind, int count)
{
	int n = 0;
	for (int i = 0; i < count; i++) n += row[i] * mind[i];
	return n;
}

/* One sign is read, and that changes what is in mind. */
static void think(const sprites_model *m, int8_t *mind, int sign)
{
	const int n = m->mind;
	const int8_t *brings = m->brings + sign * 3 * n;
	int8_t seen[SPRITES_MOST_IN_MIND];
	int stays[SPRITES_MOST_IN_MIND];
	for (int i = 0; i < n; i++) {
		const int looks = between(down(down(sum_of(m->looks + i * n, mind, n) + 32, 6) + brings[n + i] * 4, 2) + 64, 0, 128);
		stays[i] = between(down(down(sum_of(m->stays + i * n, mind, n) + 32, 6) + brings[i] * 4, 2) + 64, 0, 128);
		seen[i] = (int8_t)down(looks * mind[i] + 64, 7);
	}
	for (int i = 0; i < n; i++) {
		const int new = between(down(sum_of(m->new + i * n, seen, n) + 32, 6) + brings[2 * n + i] * 4, -127, 127);
		mind[i] = (int8_t)down(stays[i] * mind[i] + (128 - stays[i]) * new + 64, 7);
	}
}

/* ---- writing ---- */

/* What can come next. A polygon begins with its colour, and has at least three corners, and a corner has two digits. */
typedef struct { int digits; bool begun; } grammar;

static bool can_come(const grammar *g, char sign)
{
	const bool digit = (sign >= '0' && sign <= '9') || (sign >= 'a' && sign <= 'g');
	if (g->digits % 2) return digit;
	if (digit) return g->begun && g->digits < MOST_CORNERS * 2;
	return sign == '.' ? g->begun && g->digits >= 6 : !g->begun || g->digits >= 6;
}

/* Each sign that can come gets some luck, and the one that has the most then is written. Luck counts half, so that what is rare stays rarer than in
 * what the model has learned from. */
static int choose(const sprites_model *m, const int8_t *mind, const grammar *g, uint32_t *number)
{
	int best = -1, most = 0;
	for (int i = 0; i < m->write; i++) {
		*number = *number * 134775813u + 1;
		if (!can_come(g, m->signs[i])) continue;
		const unsigned luck = word_at(m->luck + (*number >> 24) * 2);
		const int n = (sum_of(m->fits + i * m->mind, mind, m->mind) + m->often[i] * 512) * 2 + (luck > 0x7FFF ? (int)luck - 0x10000 : (int)luck);
		if (best < 0 || n > most) { best = i; most = n; }
	}
	return best;
}

static int found(const sprites_model *m, char sign)
{
	const char *at = memchr(m->signs, sign, (size_t)m->read);
	return at ? (int)(at - m->signs) : -1;
}

bool sprites_write(const sprites_model *m, const char *what, uint32_t number, char text[SPRITES_LONGEST])
{
	int8_t mind[SPRITES_MOST_IN_MIND] = { 0 };
	grammar g = { 0 };
	size_t size = 0;
	*text = 0;
	for (const char *c = what; *c; c++) {
		const int sign = found(m, *c);
		if (sign < 0) return false;
		think(m, mind, sign);
	}
	think(m, mind, found(m, ':'));
	for (;;) {
		const int sign = choose(m, mind, &g, &number);
		const char c = sign < 0 ? '.' : m->signs[sign];
		if (c == '.') break;
		if (size + 3 > SPRITES_LONGEST) return false;
		if (c >= 'A' && c <= 'C') g = (grammar){ .begun = true };
		else g.digits++;
		if (size && g.digits % 2 == (g.digits > 0)) text[size++] = ' ';
		text[size++] = c;
		text[size] = 0;
		think(m, mind, sign);
	}
	return true;
}

/* ---- filling ---- */

static int digit(char c) { return c <= '9' ? c - '0' : c - 'a' + 10; }

/* Through the middle of every row goes a line, and where that crosses the edges the inside begins and ends. This is procedure fill in POLYGONS.PAS. */
static void fill(const int (*corners)[2], int count, uint8_t colour, uint8_t points[SIDE][SIDE])
{
	for (int row = 0; row < SIDE; row++) {
		int crossed[MOST_CORNERS], n = 0;
		for (int i = 0; i < count; i++) {
			const int *a = corners[i], *b = corners[(i + 1) % count];
			if ((a[1] <= row) == (b[1] <= row)) continue;
			const int x = a[0] * 16 + (b[0] - a[0]) * (2 * row + 1 - 2 * a[1]) * 8 / (b[1] - a[1]);
			int at = n++;
			for (; at > 0 && crossed[at - 1] > x; at--) crossed[at] = crossed[at - 1];
			crossed[at] = x;
		}
		for (int i = 0; i + 1 < n; i += 2)
			for (int x = (crossed[i] + 7) / 16; x < (crossed[i + 1] + 7) / 16; x++) points[row][x] = colour;
	}
}

void sprites_fill(const char *text, uint8_t points[SIDE][SIDE])
{
	int corners[MOST_CORNERS][2], count = 0;
	uint8_t colour = 0;
	memset(points, 0, SIDE * SIDE);
	for (const char *c = text; ; c++) {
		if (!*c || (*c >= 'A' && *c <= 'C')) {
			fill((const int (*)[2])corners, count, colour, points);
			if (!*c) return;
			count = 0;
			colour = (uint8_t)(*c - 'A' + 1);
		} else if (*c != ' ' && c[1] && count < MOST_CORNERS) {
			corners[count][0] = digit(*c);
			corners[count++][1] = digit(*++c);
		}
	}
}
