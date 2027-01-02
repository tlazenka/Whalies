/*
 * demandada -- runs a program in Demandada, our variant of Pascal.
 *
 *     demandada [--key FROM=TO]... [--frames N] PROGRAM.PAS [WHAT IT IS GIVEN]
 *     demandada --print PROGRAM.PAS [WHAT IT IS GIVEN]
 *     demandada --cards PROGRAM.PAS
 *
 * The program runs on a PC in a window, until it is over or somebody closes the window. Units are looked for beside the program first, and
 * then among those that come along. What comes after the name of the program is for the program itself, which has it from PARAMSTR.
 *
 * --key        one key presses another as well, as in --key space=ctrl
 * --frames     so many pictures, and then it is enough. This is for the tests.
 * --print      without a window: what the program writes comes here. Nobody can press a key then.
 * --cards      what the program is translated to, for the machine in Ada/engine
 *
 * It ends with the number that the program has ended with, with 1 if something is wrong with the program, and with 2 if it can't run.
 */
#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "demandada.h"
#include "engine.h"
#include "sprites_rom.h"
#include "window.h"

/* What has been read, for as long as the translator needs it: the program, and the units beside it */
enum { MOST_TEXTS = 64 };
static char *texts[MOST_TEXTS];
static int text_count;

static char *read_file(const char *path)
{
	FILE *f = text_count < MOST_TEXTS ? fopen(path, "rb") : NULL;
	char *text = NULL;
	size_t size = 0, room = 0;
	if (!f) return NULL;
	do {
		if (size + 1 >= room) {
			room = room * 2 + 65536;
			text = realloc(text, room);
			if (!text) { perror("demandada"); exit(2); }
		}
		size += fread(text + size, 1, room - size - 1, f);
	} while (!feof(f) && !ferror(f));
	text[size] = 0;
	fclose(f);
	return texts[text_count++] = text;
}

static void forget_texts(void) { while (text_count) free(texts[--text_count]); }

/* The unit "maze" is in MAZE.PAS or maze.pas, beside the program. */
static const char *find(void *path, const char *name)
{
	const char *end = strrchr(path, '/');
	const int folder = end ? (int)(end - (const char *)path) + 1 : 0;
	const char *text;
	char file[1000];
	const int n = snprintf(file, sizeof file, "%.*s%s.pas", folder, (const char *)path, name);
	if (n > 0 && (size_t)n < sizeof file) {
		if ((text = read_file(file))) return text;
		for (char *c = file + folder; *c; c++) *c = (char)toupper((unsigned char)*c);
		if ((text = read_file(file))) return text;
	}
	return demandada_unit(name);
}

static void put(void *context, const char *text) { (void)context; fputs(text, stdout); }
static void put_letter(void *context, char letter) { (void)context; if (letter != '\r') putchar(letter); }

/* The program, and the line in which something is wrong, with a sign under the place */
static void complain(const char *file, const char *text, demandada_place at, const char *words)
{
	fprintf(stderr, "%s:%d:%d: %s\n", file, at.line, at.column, words);
	for (int i = 1; text && i < at.line; i++) {
		text = strchr(text, '\n');
		if (text) text++;
	}
	if (!text) return;
	const int length = (int)strcspn(text, "\r\n");
	fprintf(stderr, "%.*s\n", length, text);
	for (int i = 1; i < at.column && i <= length; i++) fputc(text[i - 1] == '\t' ? '\t' : ' ', stderr);
	for (int i = 0; i < (at.length > 0 ? at.length : 1); i++) fputc('^', stderr);
	fputc('\n', stderr);
}

/* What the clock on the wall says, in hundredths of a second since midnight */
static uint32_t today(void)
{
	const time_t now = time(NULL);
	const struct tm *t = localtime(&now);
	return t ? (uint32_t)((t->tm_hour * 60 + t->tm_min) * 60 + t->tm_sec) * 100 : 0;
}

/* Where the program is when it stops in the middle, which is a mistake in it, or in the translator */
static int stopped(const engine *e, const demandada_translation *translation, const char *path)
{
	const engine_subprogram *s = &e->program->subprograms[e->now.which];
	char card[300];
	if (e->state != ENGINE_RAISED) return e->pc->code;
	engine_write_card(e->program, &s->cards[e->now.next], card, sizeof card);
	fprintf(stderr, "%s:%d: %s has raised %s.\n", path, translation->lines[s->cards[e->now.next].line - 1].line, card, engine_exception_name(e->raised));
	return 2;
}

int main(int argc, char **argv)
{
	const char *path = NULL;
	char given[128] = "";
	bool only_cards = false, prints = false, good = true;
	long frames = 0;
	for (int i = 1; i < argc && good; i++) {
		if (path) good = strlen(given) + strlen(argv[i]) + 2 < sizeof given && strcat(strcat(given, *given ? " " : ""), argv[i]);
		else if (!strcmp(argv[i], "--cards")) only_cards = true;
		else if (!strcmp(argv[i], "--print")) prints = true;
		else if (!strcmp(argv[i], "--frames") && i + 1 < argc) good = (frames = strtol(argv[++i], NULL, 10)) > 0;
		else if (!strcmp(argv[i], "--key") && i + 1 < argc) good = window_key(argv[++i]);
		else if (*argv[i] == '-') good = false;
		else path = argv[i];
	}
	if (!good || !path) {
		fputs("demandada [--key FROM=TO]... [--frames N] PROGRAM.PAS [WHAT IT IS GIVEN]\ndemandada --print PROGRAM.PAS [WHAT IT IS GIVEN]\ndemandada --cards PROGRAM.PAS\n", stderr);
		return 2;
	}
	const char *source = read_file(path);
	if (!source) { perror(path); return 2; }

	const demandada_library library = { .find = find, .context = (void *)path };
	demandada_complaint wrong;
	engine_complaint refused;
	demandada_translation *translation = demandada_translate(path, source, &library, &wrong);
	if (!translation) complain(wrong.at.file ? wrong.file : path, wrong.at.file ? NULL : source, wrong.at, wrong.words);
	else if (only_cards) fputs(translation->cards, stdout);
	forget_texts();
	if (!translation || only_cards) { demandada_translation_free(translation); return !translation; }
	engine_program *program = engine_read(translation->cards, &refused);
	if (!program) { fprintf(stderr, "%s: a mistake of the translator, in line %d of the cards: %s\n", path, refused.line, refused.words); return 2; }

	engine e;
	const engine_game game = { .put = put };
	const engine_limits limits = { LONG_MAX, 1000, 1000 };
	if (!engine_start(&e, program, &game, &limits) || !(e.pc = pc_new(today()))) { fputs("demandada: there isn't enough memory\n", stderr); return 2; }
	demandada_prepare(translation, e.pc);
	pc_put(e.pc, PC_EXTRA, sprites_rom, sizeof sprites_rom);
	if (!pc_give(e.pc, given)) { fputs("demandada: a program can't be given more than 125 letters\n", stderr); return 2; }
	if (prints) {
		e.pc->writes = put_letter;
		engine_run(&e, UINT64_MAX);
	} else window_run(&e, translation->name, frames);
	const int code = stopped(&e, translation, path);
	pc_free(e.pc);
	engine_stop(&e);
	engine_free(program);
	demandada_translation_free(translation);
	return code;
}
