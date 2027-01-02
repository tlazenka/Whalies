/*
 * demandada-whale -- scripts in Demandada that move the whale, in a terminal.
 *
 *     demandada-whale [--level N] [--finger FILE] SCRIPT.PAS...
 *
 * This is Gray Whale in C with the machine in it. If there are several scripts, they take turns in each tick, which is a sixtieth of a second. What
 * happens to the whale is told in sentences. It is over when all scripts are.
 *
 * --level      one of Gray Whale's, from 1 to 6
 * --finger     what the finger does goes into FILE. With that a version of the game that has a window can show it:
 *              gray-whale-c-raylib --live --script FILE
 *
 * It ends with 0 if all have got to their end, with 1 if one hasn't, and with 2 if one can't run.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "whaley_pas.h"
#include "whaley_unit.h"

enum { MOST_SCRIPTS = 16, CARDS_IN_A_TURN = 10000 };

static void writes(void *w, char letter) { (void)w; if (letter != '\r') putchar(letter); }
static void told(session *s, const char *sentence) { (void)s; puts(sentence); }

static const demandada_world world = { .name = "whaley", .unit = whaley_pas, .things = whaley_unit, .writes = writes };

/* ---- */

static char *read_file(const char *path)
{
	static char text[0x40000];
	FILE *f = fopen(path, "rb");
	if (!f) { perror(path); exit(2); }
	text[fread(text, 1, sizeof text - 1, f)] = 0;
	fclose(f);
	return text;
}

static demandada_program *load(const char *path)
{
	demandada_complaint wrong;
	demandada_program *p = demandada_program_new(path, read_file(path), &world, &wrong);
	if (!p) { fprintf(stderr, "%s:%d:%d: %s\n", wrong.file, wrong.at.line, wrong.at.column, wrong.words); exit(2); }
	return p;
}

int main(int argc, char **argv)
{
	static whale played;
	const char *paths[MOST_SCRIPTS], *finger = NULL;
	demandada_program *programs[MOST_SCRIPTS];
	demandada_script *scripts[MOST_SCRIPTS];
	demandada_state is[MOST_SCRIPTS];
	int count = 0, level = 1, over = 0, status = 0;
	bool good = true;
	FILE *file = NULL;
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--level") && i + 1 < argc) level = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--finger") && i + 1 < argc) finger = argv[++i];
		else if (*argv[i] == '-' || count == MOST_SCRIPTS) good = false;
		else paths[count++] = argv[i];
	}
	if (!good || !count || level < 1 || level > 6) { fputs("demandada-whale [--level N] [--finger FILE] SCRIPT.PAS...\n", stderr); return 2; }
	if (finger && !(file = fopen(finger, "w"))) { perror(finger); return 2; }

	whale_start(&played, level, told, file);
	for (int i = 0; i < count; i++) {
		programs[i] = load(paths[i]);
		if (!(scripts[i] = demandada_script_new(programs[i], &played))) { fputs("demandada-whale: there isn't enough memory\n", stderr); return 2; }
		is[i] = DEMANDADA_WAITS;
	}
	for (;;) {
		for (int i = 0; i < count; i++) {
			if (is[i] >= DEMANDADA_OVER || (is[i] = demandada_turn(scripts[i], CARDS_IN_A_TURN)) < DEMANDADA_OVER) continue;
			const engine_exception raised = demandada_script_raised(scripts[i]);
			if (raised) { fprintf(stderr, "%s:%d: this has raised %s.\n", paths[i], demandada_script_place(scripts[i]).line, engine_exception_name(raised)); status = 1; }
			over++;
		}
		if (over == count) break;
		whale_pass(&played, 1);
	}
	printf("The whale is %d tiles up. Coins left: %d.\n", (int)played.height, (int)played.coins);
	whale_end(&played);
	for (int i = 0; i < count; i++) {
		demandada_script_free(scripts[i]);
		demandada_program_free(programs[i]);
	}
	if (file && fclose(file)) { perror(finger); return 2; }
	return status;
}
