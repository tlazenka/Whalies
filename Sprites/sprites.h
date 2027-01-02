/*
 * A small language model that writes sprites, without any network: it is a file of 42 kilobytes, and this reads from it.
 *
 * What goes in is a text such as "small whale", and what comes out is one as well: polygons, as Demandada's unit POLYGONS has them. "A 00 g0 gg 0g" is a
 * square in the first colour. With the same number it writes the same again, on every computer, as it only calculates with whole numbers.
 *
 *     char text[SPRITES_LONGEST];
 *     if (sprites_write(&model, "dinosaur", 7, text)) ...
 *
 * What is in the file, in this order, and everything from the lowest byte up. train.py writes it.
 *
 *     8 bytes     "SPRITES1"
 *     4           how many numbers the model has in mind (N), how many signs it can read (R) and write (W), and 0
 *     2 and 2     how long the file is, and the sum of all bytes after these 16
 *     R           the signs, and those that can be written come first
 *     256 x 2     luck: numbers of Gumbel's distribution in 4096ths, from the smallest to the largest
 *     R x 3N      what each sign brings along for how much stays, how much is looked at, and what is new, in 32nds
 *     N x N       for each number how much of it stays, by what is in mind, in 64ths
 *     N x N       the same for how much is looked at
 *     N x N       the same for what is new
 *     W x N       how well each sign fits to what is in mind, in 32nds
 *     W           and how well it fits in any case, in eighths
 */
#ifndef SPRITES_H
#define SPRITES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { SPRITES_LONGEST = 200, SPRITES_MOST_IN_MIND = 127, SPRITES_MOST_SIGNS = 64 };

typedef struct {
	int mind, read, write;
	const char *signs;
	const uint8_t *luck;
	const int8_t *brings, *stays, *looks, *new, *fits, *often;
} sprites_model;

/* False: this is not such a file, or not all of it. The model goes on reading from there, so it has to stay. */
bool sprites_open(sprites_model *model, const void *file, size_t size);

/* The number for a text, so that somebody can also choose a sprite by a word */
uint32_t sprites_number(const char *text);

/* Writes one. False: there is a sign in `what` that the model can't read, or there is no room. What it hasn't learned gets something all the same. */
bool sprites_write(const sprites_model *model, const char *what, uint32_t number, char text[SPRITES_LONGEST]);

/* The sprite as 16 rows of 16 points: 0 where nothing is, and 1, 2 or 3 for the colours A, B and C. It is filled as POLYGONS does it. */
void sprites_fill(const char *text, uint8_t points[16][16]);

#endif
