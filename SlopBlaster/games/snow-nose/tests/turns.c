/*
 * Everything that can come of Snow Nose in turns: from the beginning every command is given, and then again from
 * everything that has come of that, until nothing new does.
 *
 *     snow-nose-turns
 *
 * It prints where each command leads from each place.  And it fails unless no turn stops, every turn tells something,
 * every text is told in some turn, nothing changes by itself between two turns, and the door can still be reached from
 * everywhere.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "story.h"

enum { MOST = 20000, TEXTS_MOST = 100, TOLD_MOST = 20, PLANTS = 3 };

/* The tables, and how one gets there: from which of the others, and by which command.  There is no file here and no log. */
typedef struct {
	snow_nose_plant plant[PLANTS];
	snow_nose_door door;
	snow_nose_toy toy;
	snow_nose_visitor visitor;
	snow_nose_player player;
} tables;

typedef struct { int kind; int64_t entity; } command;
typedef struct { tables is; int from, by; bool ends; } state;

struct slop_out { int texts[TOLD_MOST], n, stops; };

void slop_emit(slop_out *out, int kind, int64_t entity, int64_t a, int64_t b)
{
	(void)entity, (void)b;
	if (kind == SNOW_NOSE_TELLS && out->n < TOLD_MOST) out->texts[out->n++] = (int)a;
	else if (kind == SNOW_NOSE_STOPS) out->stops++;
}

void slop_became(slop_out *out, int kind, int64_t entity) { (void)out, (void)kind, (void)entity; }

static state *states;
static int count, failures;
static command commands[40];
static int command_count;

static void fail(const char *what, int from, int by)
{
	printf("FAIL  %s: ", what);
	if (by >= 0) printf("%s %lld", snow_nose_game.kinds[commands[by].kind].name, (long long)commands[by].entity);
	for (; from > 0; from = states[from].from) printf(" after %s %lld", snow_nose_game.kinds[commands[states[from].by].kind].name, (long long)commands[states[from].by].entity);
	printf("\n");
	failures++;
}

static slop_out turn(tables *t, command c)
{
	slop_out out = { .n = 0 };
	snow_nose_world w = { .nplant = PLANTS, .plant = t->plant, .ndoor = 1, .door = &t->door, .ntoy = 1, .toy = &t->toy, .nvisitor = 1, .visitor = &t->visitor,
	                      .nplayer = 1, .player = &t->player };
	const slop_event event = { c.kind, c.entity, 0, 0 };
	snow_nose_turn(&w, &event, &out);
	return out;
}

static int find(const tables *t)
{
	for (int i = 0; i < count; i++) if (!memcmp(&states[i].is, t, sizeof *t)) return i;
	return -1;
}

int main(void)
{
	static int went[SNOW_NOSE_PLAYER_INSIDE + 1][40][SNOW_NOSE_PLAYER_INSIDE + 1], next[MOST][40];
	static bool told[TEXTS_MOST];
	const char *const *places = NULL;
	slop_game game;
	char wrong[600];
	int turns = 0, ends = 0, deepest = 0;
	states = calloc(MOST, sizeof *states);
	if (!states || !snow_nose_told(&game, NULL, wrong, sizeof wrong)) {
		printf("%s\n", states ? wrong : "no memory");
		return 2;
	}
	for (int i = 0; i < game.ntables; i++) if (!strcmp(game.tables[i].name, "player")) places = game.tables[i].columns[game.tables[i].state].states;
	for (int kind = SNOW_NOSE_START; kind < SNOW_NOSE_TELLS; kind++)
		for (int64_t entity = 0; entity <= (kind == SNOW_NOSE_MARK ? PLANTS : 0); entity++) commands[command_count++] = (command){ kind, entity };

	/* The world as it begins: gen/snow_nose.sql has the same, and the games that are typed hold the two together. */
	states[0].is = (tables){ .plant = { { 1, 0, 8, 1 }, { 2, 0, 13, 1 }, { 3, 0, 12, 16 } }, .door = { .id = 1, .x = 10, .y = 1 }, .toy = { 1, 0, 9, 14, 8, 8 },
	                         .visitor = { 1, 0, 11, 18 }, .player = { .id = 1, .x = 9, .y = 14, .across = 8, .down = 8, .height = 16 } };
	count = 1;
	for (int i = 0; i < count; i++) {
		const int at = (int)states[i].is.player.state;
		int depth = 0;
		for (int k = i; k > 0; k = states[k].from) depth++;
		if (depth > deepest) deepest = depth;
		ends += at == SNOW_NOSE_PLAYER_INSIDE;
		for (int c = 0; c < command_count; c++) {
			tables t = states[i].is;
			const slop_out out = turn(&t, commands[c]);
			int to = find(&t);
			turns++;
			if (out.stops) fail("a turn that stops", i, c);
			if (!out.n) fail("a turn that tells nothing", i, c);
			for (int k = 0; k < out.n; k++) {
				if (!snow_nose_text(out.texts[k])) fail("a text that there isn't", i, c);
				else told[out.texts[k]] = true;
			}
			if (commands[c].kind == SNOW_NOSE_WAIT && to != i) fail("something happens by itself", i, c);
			if (to < 0) {
				if (count == MOST) {
					printf("more than %d\n", MOST);
					return 2;
				}
				to = count++;
				states[to] = (state){ .is = t, .from = i, .by = c };
			}
			next[i][c] = to;
			went[at][c][t.player.state]++;
		}
	}

	/* From everywhere to the door */
	for (bool more = true; more; ) {
		more = false;
		for (int i = count; i-- > 0; )
			for (int c = 0; c < command_count && !states[i].ends; c++)
				if (states[i].is.player.state == SNOW_NOSE_PLAYER_INSIDE || states[next[i][c]].ends) states[i].ends = more = true;
	}
	for (int i = 0; i < count; i++) if (!states[i].ends) fail("a game that cannot end", i, -1);
	for (int i = 0; snow_nose_text(i); i++) if (!told[i]) fail(snow_nose_text(i), 0, -1);

	for (int p = 0; p < SNOW_NOSE_PLAYER_INSIDE; p++)
		for (int c = 0; c < command_count; c++) {
			bool first = true;
			for (int q = 0; q <= SNOW_NOSE_PLAYER_INSIDE; q++) {
				if (q == p || !went[p][c][q]) continue;
				if (first) printf("%-15s %-10s ", places[p], game.kinds[commands[c].kind].name);
				printf("%s%s%s", first ? "" : ", ", places[q], went[p][c][p] ? " at times" : "");
				first = false;
			}
			if (!first) printf("\n");
		}
	printf("%d worlds, of which %d are an end, and %d commands.  None is further than %d from the beginning.\n", count, ends, turns, deepest);
	free(states);
	return failures != 0;
}
