/*
 * Snow Nose in a terminal: what somebody can type, and which story is told.
 *
 *     snow-nose [FILE] [--story PROGRAM.adb] ...
 *     snow-nose --package
 *     snow-nose [--story PROGRAM.adb] --cards
 *
 * The other options are those of every game that is told: see text/told.c.  Another story is a program in Ada for the same
 * package, such as a copy of snow_nose.adb with something changed.  --package prints what is in that,
 * and --cards what the machine has of the story.
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "local.h"
#include "story.h"
#include "told.h"

static char *contents(const char *path)
{
	FILE *f = fopen(path, "rb");
	size_t n = 0, room = 65536;
	char *text = f ? malloc(room) : NULL;
	while (text) {
		n += fread(text + n, 1, room - n - 1, f);
		text[n] = 0;
		if (n < room - 1) break;
		char *larger = realloc(text, room *= 2);
		if (!larger) free(text);
		text = larger;
	}
	if (f) fclose(f);
	return text;
}

int main(int argc, char **argv)
{
	const slop_phrase phrases[] = {
		{ SNOW_NOSE_NORTH, 0, LOCAL(COMMAND_NORTH) }, { SNOW_NOSE_EAST, 0, LOCAL(COMMAND_EAST) },
		{ SNOW_NOSE_SOUTH, 0, LOCAL(COMMAND_SOUTH) }, { SNOW_NOSE_WEST, 0, LOCAL(COMMAND_WEST) },
		{ SNOW_NOSE_LOOK, 0, LOCAL(COMMAND_LOOK) }, { SNOW_NOSE_INVENTORY, 0, LOCAL(COMMAND_INVENTORY) },
		{ SNOW_NOSE_TAKE, 0, LOCAL(COMMAND_TAKE) }, { SNOW_NOSE_STAND, 0, LOCAL(COMMAND_STAND) },
		{ SNOW_NOSE_MARK, 0, LOCAL(COMMAND_MARK) }, { SNOW_NOSE_MARK, 1, LOCAL(COMMAND_MARK_WEST) }, { SNOW_NOSE_MARK, 2, LOCAL(COMMAND_MARK_EAST) },
		{ SNOW_NOSE_CALL, 0, LOCAL(COMMAND_CALL) }, { SNOW_NOSE_WAIT, 0, LOCAL(COMMAND_WAIT) },
		{ SLOP_AGAIN, 0, LOCAL(COMMAND_AGAIN) }, { SLOP_UNDO, 0, LOCAL(COMMAND_UNDO) }, { SLOP_RESTART, 0, LOCAL(COMMAND_RESTART) },
		{ SLOP_HELP, 0, LOCAL(COMMAND_HELP) }, { SLOP_QUIT, 0, LOCAL(COMMAND_QUIT) },
	};
	const slop_telling telling = {
		SNOW_NOSE_START, SNOW_NOSE_TELLS, SNOW_NOSE_STOPS, snow_nose_text, snow_nose_exception, phrases, sizeof phrases / sizeof *phrases,
		LOCAL(WORDS_SKIPPED), LOCAL(SAYS_UNKNOWN_WORD), LOCAL(SAYS_NOT_UNDERSTOOD), LOCAL(SAYS_NOTHING_TO_UNDO),
	};
	const char *path = NULL;
	char *story = NULL, wrong[600];
	bool cards = false;
	slop_game game;
	int n = 1;
	if (argc == 2 && !strcmp(argv[1], "--package")) {
		snow_nose_package(stdout);
		return 0;
	}
	for (int i = 1; i < argc; i++)                 /* these are taken out, and the others are for whoever plays it */
		if (!strcmp(argv[i], "--story") && i + 1 < argc) path = argv[++i];
		else if (!strcmp(argv[i], "--cards")) cards = true;
		else argv[n++] = argv[i];
	if (path && !(story = contents(path))) {
		fprintf(stderr, "%s: %s\n", path, strerror(errno));
		return 1;
	}
	if (!snow_nose_told(&game, story, wrong, sizeof wrong)) {
		fprintf(stderr, "%s:%s\n", path ? path : "snow_nose.adb", wrong);
		return 1;
	}
	if (cards) fputs(snow_nose_cards(), stdout);
	else n = slop_told(&game, &telling, n, argv);
	free(story);
	return cards ? 0 : n;
}
