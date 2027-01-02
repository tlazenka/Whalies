/*
 * sprites -- writes sprites by the model that is in it, and shows them in the terminal.
 *
 *     sprites [--model FILE] [--text] WHAT [NUMBER]
 *     sprites [--model FILE] --text --many N WHAT
 *
 * WHAT is a text such as "small whale", and NUMBER chooses one of many. It can also be a word. Without it there are the first four.
 *
 * --text       only the polygons as a text, as Demandada's unit POLYGONS reads them
 * --many       the first N of them
 * --model      another model than the one that is in the program, such as one that Sprites/train.py has just made
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sprites.h"
#include "sprites_rom.h"

enum { SIDE = 16, MANY = 4, IN_A_ROW = 2 };

static const void *read_model(const char *path, size_t *size)
{
	static uint8_t file[0x10000];
	FILE *f = fopen(path, "rb");
	if (!f) { perror(path); exit(2); }
	*size = fread(file, 1, sizeof file, f);
	fclose(f);
	return file;
}

/* Two next to one another, and a point is two signs wide, as a sign is about twice as high as it is wide */
static void show(char texts[][SPRITES_LONGEST], int count)
{
	static const char *const points[] = { "  ", "##", "++", "::" };
	for (int first = 0; first < count; first += IN_A_ROW) {
		const int last = first + IN_A_ROW < count ? first + IN_A_ROW : count;
		uint8_t sprites[IN_A_ROW][SIDE][SIDE];
		for (int i = first; i < last; i++) { puts(texts[i]); sprites_fill(texts[i], sprites[i - first]); }
		for (int y = 0; y < SIDE; y++)
			for (int i = first; i < last; i++) {
				for (int x = 0; x < SIDE; x++) fputs(points[sprites[i - first][y][x]], stdout);
				fputs(i + 1 < last ? "    " : "\n", stdout);
			}
	}
}

static uint32_t number_of(const char *text)
{
	char *end;
	const unsigned long n = strtoul(text, &end, 10);
	return *text && !*end ? (uint32_t)n : sprites_number(text);
}

int main(int argc, char **argv)
{
	const char *what = NULL, *number = NULL;
	const void *file = sprites_rom;
	size_t size = sizeof sprites_rom;
	bool only_text = false, good = true;
	long many = 0;
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--text")) only_text = true;
		else if (!strcmp(argv[i], "--many") && i + 1 < argc) good = good && (many = strtol(argv[++i], NULL, 10)) > 0;
		else if (!strcmp(argv[i], "--model") && i + 1 < argc) file = read_model(argv[++i], &size);
		else if (!what) what = argv[i];
		else if (!number) number = argv[i];
		else good = false;
	}
	if (!good || !what || (many && (number || !only_text))) {
		fputs("sprites [--model FILE] [--text] WHAT [NUMBER]\nsprites [--model FILE] --text --many N WHAT\n", stderr);
		return 2;
	}

	sprites_model model;
	char texts[MANY][SPRITES_LONGEST];
	const int count = number ? 1 : MANY;
	if (!sprites_open(&model, file, size)) { fputs("sprites: this is not a model\n", stderr); return 2; }
	for (long i = 0; i < (many ? many : count); i++) {
		char *text = texts[i % MANY];
		if (!sprites_write(&model, what, number ? number_of(number) : (uint32_t)i + 1, text)) {
			fprintf(stderr, "sprites: \"%s\" can't be read, or nothing has come of it. The model reads small letters and blanks.\n", what);
			return 1;
		}
		if (only_text) puts(text);
	}
	if (!only_text) show(texts, count);
	return 0;
}
