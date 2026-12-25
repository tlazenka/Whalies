/*
 * The C version of the game, made into a library for an Idris program that moves the whale: src/Inside.idr.
 *
 * Two programs of the C version go into the library as they are, the test that replays the recordings (tests/replay.c)
 * and, if there is raylib, gray-whale-c-raylib (frontends/raylib/main.c).  Only two names in them are changed when they
 * are compiled: main() is inside_check() in one and inside_play() in the other, and they make their games with
 * inside_create().
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "whaley.h"

int inside_check(int argc, char **argv);
int inside_play(int argc, char **argv);
whaley *inside_create(const whaley_config *cfg);

typedef void (*idris_mover)(int level, int water, whaley_whale *whale);
static idris_mover idris;
static int moves;

static void mover(void *context, int level, int water, whaley_whale *whale)
{
	(void)context;
	moves++;
	idris(level, water, whale);
}

whaley *inside_create(const whaley_config *cfg)
{
	whaley *g = whaley_create(cfg);
	whaley_set_mover(g, mover, NULL);
	return g;
}

/* Runs one of the two.  The arguments come in one string, a line for each, and the first one says which. */
int inside_run(const char *arguments, idris_mover move)
{
	char *lines = malloc(strlen(arguments) + 1), *argv[1000];
	int argc = 0, result = 2;
	if (!lines) abort();
	for (char *line = strtok(strcpy(lines, arguments), "\n"); line && argc < 999; line = strtok(NULL, "\n")) argv[argc++] = line;
	argv[argc] = NULL;
	idris = move;
	if (argc && !strcmp(argv[0], "check")) result = inside_check(argc, argv);
#if defined(INSIDE_PLAY)
	else if (argc && !strcmp(argv[0], "play")) result = inside_play(argc, argv);
#endif
	else fprintf(stderr, "usage: gray-whale-idris-inside check TRACE...\n"
	                     "       gray-whale-idris-inside play [what gray-whale-c-raylib takes], if that has been built\n");
	fflush(stdout);
	free(lines);
	return result;
}

/* How many times the whale has been moved */
int inside_moves(void) { return moves; }

int inside_width(int level)
{
	whaley_tilemap map;
	whaley_level_tilemap(level, &map);
	return map.map_w;
}

int inside_height(int level)
{
	whaley_tilemap map;
	whaley_level_tilemap(level, &map);
	return map.map_h;
}

/* What the game has there: 2 is a wall, 1 a platform, and 0 is neither, or outside of the level.  Rows are counted from
 * the bottom. */
int inside_tile(int level, int column, int row)
{
	whaley_tilemap map;
	whaley_level_tilemap(level, &map);
	if (column < 0 || column >= map.map_w || row < 0 || row >= map.map_h) return 0;
	int tile = map.meta[(map.map_h - 1 - row) * map.map_w + column];
	return tile == map.wall ? 2 : tile == map.ground ? 1 : 0;
}
