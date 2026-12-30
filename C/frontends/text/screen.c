/*
 * A terminal as a grid of cells (see screen.h).
 */
#include "screen.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <unistd.h>

typedef struct { unsigned ch, ink, paper; } cell;

static int cols, rows;
static cell *cells, *shown;              /* what is to be seen, and what the terminal shows */

static char *out;
static size_t nout, capout;

void screen_size(int c, int r)
{
	cols = c;
	rows = r;
	free(cells);
	free(shown);
	cells = calloc((size_t)(cols * rows) + 1, sizeof *cells);
	shown = calloc((size_t)(cols * rows) + 1, sizeof *shown);
	if (!cells || !shown) abort();
	screen_clear();
}

void screen_clear(void)
{
	for (int i = 0; i < cols * rows; i++) cells[i] = (cell){ ' ', SCREEN_OWN, SCREEN_OWN };
}

void screen_put(int col, int row, unsigned ch, unsigned ink, unsigned paper)
{
	if (col < 0 || row < 0 || col >= cols || row >= rows) return;
	cells[row * cols + col] = (cell){ ch, ink, paper };
}

void screen_write(int col, int row, unsigned ch, unsigned ink)
{
	if (col < 0 || row < 0 || col >= cols || row >= rows) return;
	cell *c = &cells[row * cols + col];
	unsigned paper = c->paper;
	if (c->ch != ' ' && c->paper != SCREEN_OWN) paper = (c->ink >> 1 & 0x7F7F7F) + (c->paper >> 1 & 0x7F7F7F);
	*c = (cell){ ch, ink, paper };
}

int screen_text(int col, int row, int width, const char *text, unsigned ink)
{
	int n = 0;
	const unsigned char *t = (const unsigned char *)text;
	while (*t && n < width) {
		unsigned ch = *t++;
		int more = ch >= 0xF0 ? 3 : ch >= 0xE0 ? 2 : ch >= 0xC0 ? 1 : 0;
		if (more) ch &= 0x3Fu >> more;
		while (more-- && *t) ch = ch << 6 | (*t++ & 0x3F);
		screen_put(col + n++, row, ch, ink, SCREEN_OWN);
	}
	return n;
}

/* ---- pictures ---- */

static unsigned color(const int *sum, int n)
{
	if (!n) return 0;
	return (unsigned)((sum[0] + n / 2) / n) << 16 | (unsigned)((sum[1] + n / 2) / n) << 8 | (unsigned)((sum[2] + n / 2) / n);
}

/* The character in which the pixels of `mask` are ink: bit 0 is the one at the top left, and so on to the right and down */
static unsigned glyph(int division, int mask)
{
	static const unsigned short quarters[16] = {
		' ', 0x2598, 0x259D, 0x2580, 0x2596, 0x258C, 0x259E, 0x259B, 0x2597, 0x259A, 0x2590, 0x259C, 0x2584, 0x2599, 0x259F, 0x2588
	};
	if (division == SCREEN_QUARTERS) return quarters[mask];
	/* The sixths are in a block of their own, without the four that are elsewhere. */
	return mask == 0 ? ' ' : mask == 21 ? 0x258C : mask == 42 ? 0x2590 : mask == 63 ? 0x2588
	     : 0x1FB00u + (unsigned)(mask - 1 - (mask > 21) - (mask > 42));
}

void screen_picture(int col, int row, int c, int r, int division, const unsigned char *rgb)
{
	int across = division == SCREEN_HALVES ? 1 : 2, down = division == SCREEN_SIXTHS ? 3 : 2, n = across * down;
	for (int y = 0; y < r; y++) {
		for (int x = 0; x < c; x++) {
			const unsigned char *p[6];
			int all[3] = { 0, 0, 0 };
			for (int i = 0; i < n; i++) {
				p[i] = &rgb[((y * down + i / across) * c * across + x * across + i % across) * 3];
				for (int k = 0; k < 3; k++) all[k] += p[i][k];
			}
			if (division == SCREEN_HALVES) {
				screen_put(col + x, row + y, 0x2580, color((int[]){ p[0][0], p[0][1], p[0][2] }, 1), color((int[]){ p[1][0], p[1][1], p[1][2] }, 1));
				continue;
			}
			/* Of all ways to divide the pixels into ink and paper the one with the least squares.  The last pixel is paper: the other
			 * half of the ways are the same with the colours changed. */
			double best = -1;
			int mask = 0, ink[3] = { 0, 0, 0 }, inked = 0;
			for (int m = 0; m < 1 << (n - 1); m++) {
				int sum[3] = { 0, 0, 0 }, count = 0;
				for (int i = 0; i < n - 1; i++) {
					if (!(m >> i & 1)) continue;
					count++;
					for (int k = 0; k < 3; k++) sum[k] += p[i][k];
				}
				double good = 0;
				for (int k = 0; k < 3; k++) {
					double rest = all[k] - sum[k];
					if (count) good += (double)sum[k] * sum[k] / count;
					good += rest * rest / (n - count);
				}
				if (good > best + 1e-6) { best = good; mask = m; inked = count; memcpy(ink, sum, sizeof ink); }
			}
			int paper[3] = { all[0] - ink[0], all[1] - ink[1], all[2] - ink[2] };
			unsigned under = color(paper, n - inked);
			screen_put(col + x, row + y, glyph(division, mask), inked ? color(ink, inked) : under, under);
		}
	}
}

/* ---- what a terminal is sent ---- */

static void put(const char *s, size_t n)
{
	if (nout + n > capout) {
		capout = (nout + n) * 2;
		out = realloc(out, capout);
		if (!out) abort();
	}
	memcpy(out + nout, s, n);
	nout += n;
}

static void put_string(const char *s) { put(s, strlen(s)); }

static void put_char(unsigned ch)
{
	char b[4];
	size_t n;
	if (ch < 0x80) { b[0] = (char)ch; n = 1; }
	else if (ch < 0x800) { b[0] = (char)(0xC0 | ch >> 6); b[1] = (char)(0x80 | (ch & 63)); n = 2; }
	else if (ch < 0x10000) { b[0] = (char)(0xE0 | ch >> 12); b[1] = (char)(0x80 | (ch >> 6 & 63)); b[2] = (char)(0x80 | (ch & 63)); n = 3; }
	else { b[0] = (char)(0xF0 | ch >> 18); b[1] = (char)(0x80 | (ch >> 12 & 63)); b[2] = (char)(0x80 | (ch >> 6 & 63)); b[3] = (char)(0x80 | (ch & 63)); n = 4; }
	put(b, n);
}

static int distance(unsigned a, unsigned b)
{
	int r = (int)(a >> 16 & 255) - (int)(b >> 16 & 255), g = (int)(a >> 8 & 255) - (int)(b >> 8 & 255), l = (int)(a & 255) - (int)(b & 255);
	return r * r + g * g + l * l;
}

static int of_256(unsigned c)
{
	static const int levels[6] = { 0, 95, 135, 175, 215, 255 };
	int at[3], grey = ((int)(c >> 16 & 255) + (int)(c >> 8 & 255) + (int)(c & 255)) / 3, step = grey < 4 ? 0 : grey > 238 ? 23 : (grey - 3) / 10;
	for (int k = 0; k < 3; k++) {
		int v = (int)(c >> (16 - 8 * k) & 255);
		at[k] = v < 48 ? 0 : v < 115 ? 1 : (v - 35) / 40;
	}
	unsigned cube = (unsigned)(levels[at[0]] << 16 | levels[at[1]] << 8 | levels[at[2]]), shade = (unsigned)(8 + 10 * step) * 0x10101u;
	return distance(c, shade) < distance(c, cube) ? 232 + step : 16 + 36 * at[0] + 6 * at[1] + at[2];
}

static int of_16(unsigned c)
{
	static const unsigned usual[16] = { 0x000000, 0xCD0000, 0x00CD00, 0xCDCD00, 0x0000EE, 0xCD00CD, 0x00CDCD, 0xE5E5E5,
	                                    0x7F7F7F, 0xFF0000, 0x00FF00, 0xFFFF00, 0x5C5CFF, 0xFF00FF, 0x00FFFF, 0xFFFFFF };
	int nearest = 0;
	for (int i = 1; i < 16; i++) if (distance(c, usual[i]) < distance(c, usual[nearest])) nearest = i;
	return nearest;
}

static void put_color(unsigned c, int ink, int colors)
{
	char b[32];
	if (c == SCREEN_OWN) snprintf(b, sizeof b, "\033[%dm", ink ? 39 : 49);
	else if (colors == SCREEN_ALL) snprintf(b, sizeof b, "\033[%d;2;%u;%u;%um", ink ? 38 : 48, c >> 16 & 255, c >> 8 & 255, c & 255);
	else if (colors == SCREEN_256) snprintf(b, sizeof b, "\033[%d;5;%dm", ink ? 38 : 48, of_256(c));
	else {
		int n = of_16(c);
		snprintf(b, sizeof b, "\033[%dm", (ink ? 30 : 40) + (n & 7) + (n > 7 ? 60 : 0));
	}
	put_string(b);
}

static void put_cell(const cell *c, unsigned *ink, unsigned *paper, int colors)
{
	if (colors != SCREEN_PLAIN) {
		if (c->paper != *paper) put_color(*paper = c->paper, 0, colors);
		if (c->ink != *ink && c->ch != ' ') put_color(*ink = c->ink, 1, colors);
	}
	put_char(c->ch);
}

size_t screen_show(int terminal, int colors)
{
	unsigned ink = SCREEN_OWN, paper = SCREEN_OWN;
	int at = -1;                      /* where the next character would go */
	nout = 0;
	for (int i = 0; i < cols * rows; i++) {
		if (!memcmp(&cells[i], &shown[i], sizeof *cells)) continue;
		if (!nout) put_string("\033[?2026h\033[m");       /* the terminal need not show any of it before all of it is there */
		if (at != i) {
			char b[32];
			snprintf(b, sizeof b, "\033[%d;%dH", i / cols + 1, i % cols + 1);
			put_string(b);
		}
		put_cell(&cells[i], &ink, &paper, colors);
		shown[i] = cells[i];
		at = (i + 1) % cols ? i + 1 : -1;
	}
	if (!nout) return 0;
	put_string("\033[m\033[?2026l");
	for (size_t sent = 0; sent < nout;) {
		ssize_t n = write(terminal, out + sent, nout - sent);
		if (n > 0) { sent += (size_t)n; continue; }
		if (n < 0 && errno != EINTR && errno != EAGAIN) break;
		fd_set ready;
		struct timeval for_a_while = { 0, 100000 };
		FD_ZERO(&ready);
		FD_SET(terminal, &ready);
		select(terminal + 1, NULL, &ready, NULL, &for_a_while);
	}
	return nout;
}

/* A line without what is empty at its end */
static void put_line(int row, int colors)
{
	const cell *c = &cells[row * cols];
	unsigned ink = SCREEN_OWN, paper = SCREEN_OWN;
	int end = cols;
	while (end > 0 && c[end - 1].ch == ' ' && c[end - 1].paper == SCREEN_OWN) end--;
	for (int col = 0; col < end; col++) put_cell(&c[col], &ink, &paper, colors);
	if (ink != SCREEN_OWN || paper != SCREEN_OWN) put_string("\033[m");
}

void screen_print(FILE *f, int colors)
{
	nout = 0;
	for (int row = 0; row < rows; row++) {
		put_line(row, colors);
		put_char('\n');
	}
	fwrite(out, 1, nout, f);
}

const char *screen_line(int row)
{
	nout = 0;
	put_line(row, SCREEN_PLAIN);
	put_char(0);
	return out;
}
