/*
 * Plays the two games to the end, and sees to it that they get there.
 *
 *     demandada_games FOLDER [--all] [--log FILE] [--lines]
 *
 * Somebody has to play. So there is a player for each game, who looks at the variables of the program in the store, and presses the same keys
 * as a person would. What he does isn't what makes the game, and he may cheat as far as he sees everything.
 *
 * He gets his turn once in every picture, and in the menu once in every round. That is always at the same line of the program. With --log what
 * he has pressed there goes into a file, with a sum of all variables and of what is on the screen. So whoever runs the same program in another way
 * can press the same keys, and has to come to the same sums: tests/again.py does. A session begins with a line that has the name of the program,
 * with which number the random ones begin, and the colours that the screen has by itself.
 *
 * --all also plays the one session that takes long. --lines lists those lines of the programs that nobody has got to in all of this.
 */
#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "demandada.h"
#include "engine.h"
#include "sprites_rom.h"

enum { ESC = 1, TAB = 15, W = 17, CTRL = 29, ENTER = 28, A = 30, S = 31, D = 32, ALT = 56, SPACE = 57, UP = 72, LEFT = 75, RIGHT = 77, DOWN = 80 };

/* ---- a program on the PC ---- */

typedef struct {
	const char *name;
	char *source;
	demandada_translation *translation;
	engine_program *program;
	bool *reached;                 /* which cards have been done, by their lines */
	int menu_line, game_line;      /* where the player gets his turn */
} game;

typedef struct {
	game *of;
	engine e;
	bool down[128], wanted[128];   /* the keys */
	long turn;                     /* how often there has been one */
	bool in_menu;
	int last_line;
	uint16_t stack;                /* how far down the program itself has it, which is in the loop of a game */
	bool comes_back;               /* A key has come in between, and after that the program is at the same line again. */
	FILE *log;
} play;

static char *read_file(const char *path)
{
	FILE *f = fopen(path, "rb");
	if (!f) { perror(path); exit(2); }
	fseek(f, 0, SEEK_END);
	const long size = ftell(f);
	rewind(f);
	char *text = malloc((size_t)size + 1);
	if (!text || fread(text, 1, (size_t)size, f) != (size_t)size) { perror(path); exit(2); }
	text[size] = 0;
	fclose(f);
	return text;
}

static const char *unit(void *context, const char *name) { (void)context; return demandada_unit(name); }

/* The line in which this stands for the last time */
static int line_of(const char *source, const char *words)
{
	int line = 1, found = 0;
	for (const char *at = source; *at; at++) {
		if (!strncmp(at, words, strlen(words))) found = line;
		line += *at == '\n';
	}
	if (!found) { fprintf(stderr, "There is no \"%s\" in the program.\n", words); exit(2); }
	return found;
}

static void open_game(game *g, const char *folder, const char *name)
{
	char path[1000];
	demandada_complaint wrong;
	engine_complaint refused;
	const demandada_library library = { .find = unit };
	snprintf(path, sizeof path, "%s/%s", folder, name);
	g->name = name;
	g->source = read_file(path);
	g->translation = demandada_translate(name, g->source, &library, &wrong);
	if (!g->translation) { fprintf(stderr, "%s:%d:%d: %s\n", wrong.file, wrong.at.line, wrong.at.column, wrong.words); exit(1); }
	g->program = engine_read(g->translation->cards, &refused);
	if (!g->program) { fprintf(stderr, "%s, line %d of the cards: %s\n", name, refused.line, refused.words); exit(1); }
	g->reached = calloc((size_t)g->translation->count + 1, sizeof *g->reached);
	g->menu_line = line_of(g->source, "exitgame := keys[kesc];");
	g->game_line = line_of(g->source, "delay(maindval);");
}

static void close_game(game *g)
{
	free(g->reached);
	engine_free(g->program);
	demandada_translation_free(g->translation);
	free(g->source);
}

static const demandada_variable *variable(const play *p, const char *name)
{
	const demandada_translation *t = p->of->translation;
	for (int i = 0; i < t->variable_count; i++) if (!strcmp(t->variables[i].name, name)) return &t->variables[i];
	fprintf(stderr, "%s has no variable %s.\n", p->of->name, name);
	exit(2);
}

/* A number, so many bytes after where a variable begins */
static int get(const play *p, const char *name, int further, int size) { return (int)pc_load(p->e.pc, variable(p, name)->address + (uint32_t)further, size); }
static int get_byte(const play *p, const char *name) { return get(p, name, 0, 1); }
static int get_word(const play *p, const char *name) { return get(p, name, 0, 2); }

/* ---- turns ---- */

static uint32_t sum(uint32_t so_far, const uint8_t *bytes, size_t count)
{
	so_far = ~so_far;
	while (count--) {
		so_far ^= *bytes++;
		for (int i = 0; i < 8; i++) so_far = so_far >> 1 ^ (so_far & 1 ? 0xEDB88320u : 0);
	}
	return ~so_far;
}

/* Of all variables but those that have addresses in them, in the order of the program, and then of the screen with its colours */
static uint32_t sum_of_all(const play *p)
{
	const demandada_translation *t = p->of->translation;
	const pc *c = p->e.pc;
	uint32_t n = 0;
	for (int i = 0; i < t->variable_count; i++) {
		const demandada_variable *v = &t->variables[i];
		if (strchr(v->name, '.') || !strncmp(v->name, "old", 3) || !strncmp(v->name, "vir", 3) || !strcmp(v->name, "textscr1") || !strncmp(v->name, "vaddr", 5)) continue;
		n = sum(n, c->store + pc_place(v->address), (size_t)v->size);
	}
	n = c->mode == 3 ? sum(n, c->store + 0xB8000, 4000) : sum(n, c->store + 0xA0000, 64000);
	return sum(n, &c->colours[0][0], sizeof c->colours);
}

/* Goes on until somebody has his turn. False: the program is over. */
static bool next_turn(play *p)
{
	const demandada_place *lines = p->of->translation->lines;
	engine *e = &p->e;
	while (e->state == ENGINE_RUNS) {
		const int line = e->program->subprograms[e->now.which].cards[e->now.next].line, source_line = lines[line - 1].file ? 0 : lines[line - 1].line;
		const bool here = source_line != p->last_line && (source_line == p->of->menu_line || source_line == p->of->game_line);
		p->last_line = source_line;
		if (here && !p->comes_back) {
			p->in_menu = source_line == p->of->menu_line;
			return true;
		}
		if (here) p->comes_back = false;
		p->of->reached[line] = true;
		engine_run(e, e->pc->clock + 1);
	}
	return false;
}

/* The keys go down and up as the player wants them. The keyboard says one thing at a time, and needs a moment for it. In a game at its regular
 * pace there is time for all of them, as it waits here, and otherwise for one. */
static void press(play *p)
{
	const int most = !p->in_menu && get_word(p, "maindval") ? 20 : p->e.pc->clock >= p->e.pc->key_due;
	int count = 0;
	if (p->log && !p->turn) {
		fprintf(p->log, "%s %u ", p->of->name, (unsigned)pc_load(p->e.pc, variable(p, "system.randseed")->address, 4));
		for (int i = 0; i < 768; i++) fprintf(p->log, "%02x", p->e.pc->colours[i / 3][i % 3]);
		fputc('\n', p->log);
	}
	if (p->log) fprintf(p->log, "%08x", (unsigned)sum_of_all(p));
	for (int i = 1; i < 128 && count < most; i++)
		if (p->down[i] != p->wanted[i]) {
			const int scan = i | (p->wanted[i] ? 0 : 128);
			p->down[i] = p->wanted[i];
			p->comes_back = pc_key(p->e.pc, (uint8_t)scan);
			if (p->log) fprintf(p->log, " %d", scan);
			count++;
		}
	if (p->log) fputc('\n', p->log);
	p->turn++;
}

static void put(void *context, const char *text) { (void)context; fputs(text, stderr); }

static play *begin(game *g, uint32_t today, const char *given, FILE *log)
{
	static const engine_game nobody = { .put = put };
	static const engine_limits limits = { LONG_MAX, 1000, 1000 };
	play *p = calloc(1, sizeof *p);
	if (!p || !engine_start(&p->e, g->program, &nobody, &limits) || !(p->e.pc = pc_new(today))) { fputs("There isn't enough memory.\n", stderr); exit(2); }
	demandada_prepare(g->translation, p->e.pc);
	pc_put(p->e.pc, PC_EXTRA, sprites_rom, sizeof sprites_rom);
	pc_give(p->e.pc, given);
	p->of = g;
	p->log = log;
	/* "hit a key to begin." That is before anybody gets a turn. */
	pc_key(p->e.pc, SPACE);
	pc_key(p->e.pc, SPACE | 128);
	return p;
}

static void finish(play *p)
{
	pc_free(p->e.pc);
	engine_stop(&p->e);
	free(p);
}

/* In the menu: down and up again with each of these keys */
static bool type(play *p, const int *keys)
{
	for (; *keys; keys++)
		for (int down = 1; down >= 0; down--) {
			p->wanted[*keys] = down;
			while (p->down[*keys] != p->wanted[*keys]) {
				if (!next_turn(p)) return false;
				press(p);
			}
		}
	return true;
}

static void want_only(play *p, int key)
{
	memset(p->wanted, 0, sizeof p->wanted);
	if (key) p->wanted[key] = true;
}

/* ---- the maze ---- */

enum { ROWS = 11, COLUMNS = 20, FAR = 1000 };
static const struct { int y, x, key; } ways[4] = { { -1, 0, UP }, { 1, 0, DOWN }, { 0, -1, LEFT }, { 0, 1, RIGHT } };

/* How far every place is from one. What is at the top of the tunnel goes on at the bottom. */
static void measure(const uint8_t *level, int y, int x, int far[ROWS][COLUMNS])
{
	int todo[ROWS * COLUMNS], first = 0, last = 0;
	for (int i = 0; i < ROWS * COLUMNS; i++) far[i / COLUMNS][i % COLUMNS] = FAR;
	far[y][x] = 0;
	todo[last++] = y * COLUMNS + x;
	while (first < last) {
		const int at = todo[first++];
		for (int w = 0; w < 4; w++) {
			const int ny = (at / COLUMNS + ways[w].y + ROWS) % ROWS, nx = at % COLUMNS + ways[w].x;
			if (nx < 0 || nx >= COLUMNS || far[ny][nx] != FAR || level[ny * COLUMNS + nx] == 1 || level[ny * COLUMNS + nx] == 16) continue;
			far[ny][nx] = far[at / COLUMNS][at % COLUMNS] + 1;
			todo[last++] = ny * COLUMNS + nx;
		}
	}
}

/* To the nearest dot by a way on which no whale could be first. If there is none, to where the whales are as far away as can be. */
static void play_maze(play *p, int whales)
{
	static int here[ROWS][COLUMNS], from[4][ROWS][COLUMNS];
	const int y = get_byte(p, "pypos"), x = get_word(p, "pxpos");
	const uint8_t *level = p->e.pc->store + pc_place(variable(p, "level")->address);
	if (y % 16 || x % 16 || y / 16 >= ROWS) return;
	int count = 0;
	for (int i = 0; i < whales; i++) {
		const int at = i * 10, wy = get(p, "whales", at, 1), wx = get(p, "whales", at + 1, 2);
		if (get(p, "whales", at + 7, 1) || get(p, "whales", at + 8, 1)) continue;      /* It is the one that runs away, or has been caught. */
		measure(level, (wy + 8) / 16 % ROWS, (wx + 8) / 16, from[count++]);
	}
	measure(level, y / 16, x / 16, here);
	int best = -1, key = 0;
	for (int w = 0; w < 4; w++) {
		const int ny = (y / 16 + ways[w].y + ROWS) % ROWS, nx = x / 16 + ways[w].x;
		if (nx < 0 || nx >= COLUMNS || here[ny][nx] != 1) continue;
		/* From there on */
		static int steps[ROWS][COLUMNS];
		int todo[ROWS * COLUMNS], first = 0, last = 0, found = FAR, room = 0;
		for (int i = 0; i < ROWS * COLUMNS; i++) steps[i / COLUMNS][i % COLUMNS] = FAR;
		steps[y / 16][x / 16] = 0;
		steps[ny][nx] = 1;
		todo[last++] = ny * COLUMNS + nx;
		while (first < last) {
			const int at = todo[first++], ay = at / COLUMNS, ax = at % COLUMNS;
			bool safe = true;
			for (int i = 0; i < count; i++) safe = safe && from[i][ay][ax] > steps[ay][ax] + 1;
			if (!safe) continue;
			room++;
			if (found == FAR && (level[at] == 2 || level[at] == 14)) found = steps[ay][ax];
			for (int v = 0; v < 4; v++) {
				const int by = (ay + ways[v].y + ROWS) % ROWS, bx = ax + ways[v].x;
				if (bx < 0 || bx >= COLUMNS || steps[by][bx] != FAR || here[by][bx] == FAR) continue;
				steps[by][bx] = steps[ay][ax] + 1;
				todo[last++] = by * COLUMNS + bx;
			}
		}
		const int good = found < FAR && room > 12 ? 2000 - found : room;
		if (good > best) { best = good; key = ways[w].key; }
	}
	want_only(p, key);
}

/* ---- the platforms ---- */

/* Where what he looks at is in the records of the program */
enum { ROBOT = 13, ROBOT_Y = 0, ROBOT_X = 2, ROBOT_ACTIVE = 8, ROBOT_ENCLOSED = 9 };
enum { BUBBLES = 20, BUBBLE = 13, BUBBLE_THERE = 3, BUBBLE_MOVES = 4, BUBBLE_ENEMY = 5, BUBBLE_Y = 6, BUBBLE_X = 7, MIDDLE = 152, HOME = 200 };

/* He waits in a corner at the bottom, sends bubbles to robots that come, and goes after one that has a robot in it. Such a bubble gets to the
 * middle at the top in the end, and he can jump up there from one platform to the next. */
static void play_platforms(play *p, int robots)
{
	const int y = get_byte(p, "pypos"), x = get_word(p, "pxpos");
	const bool looks_right = get_byte(p, "pdir") == 1;
	int near = FAR, goal = y > 140 ? HOME : x < MIDDLE ? 30 : 280, above = 0;
	want_only(p, 0);
	for (int i = 0; i < robots; i++) {
		const int ry = get(p, "robots", i * ROBOT + ROBOT_Y, 1), rx = get(p, "robots", i * ROBOT + ROBOT_X, 2);
		if (!get(p, "robots", i * ROBOT + ROBOT_ACTIVE, 1) || get(p, "robots", i * ROBOT + ROBOT_ENCLOSED, 1) || abs(ry - y) > 14) continue;
		if (abs(rx - x) < abs(near)) near = rx - x;
	}
	if (abs(near) < 76) {
		if ((near > 0) != looks_right) p->wanted[near > 0 ? RIGHT : LEFT] = true;
		else p->wanted[ALT] = p->turn % 2;
		return;
	}
	for (int i = 0; i < BUBBLES; i++) {
		const int at = i * BUBBLE;
		if (!get(p, "blist", at + BUBBLE_THERE, 1) || !get(p, "blist", at + BUBBLE_ENEMY, 1) || get(p, "blist", at + BUBBLE_MOVES, 1)) continue;
		above = y - get(p, "blist", at + BUBBLE_Y, 1);
		goal = above > 40 ? MIDDLE : get(p, "blist", at + BUBBLE_X, 2);
		break;
	}
	if (abs(x - goal) > 3) p->wanted[x < goal ? RIGHT : LEFT] = true;
	p->wanted[CTRL] = above > 8 && abs(x - goal) < 12 && p->turn % 4 < 2;
}

/* ---- what is played ---- */

/* The whale, or the robot, of a second player goes this way and that. */
static void play_second(play *p, unsigned *chance)
{
	static const int keys[] = { A, D, S, W };
	*chance = *chance * 1103515245u + 12345u;
	for (int i = 0; i < 4; i++) p->wanted[keys[i]] = (p->turn / 20 * 7 + i * 3 + (int)(*chance >> 20 & 1)) % 4 == 0;
}

static const int one[] = { ENTER, 0 }, two[] = { TAB, RIGHT, ENTER, 0 }, one_quicker[] = { RIGHT, TAB, TAB, ENTER, 0 };

typedef enum { ANY_END, WON, LOST } ending;

static const struct {
	const char *name;
	uint32_t today;                /* what time it is, in hundredths of a second. The whales and the robots depend on that. */
	const int *menu;               /* the keys in the menu */
	long most;                     /* after so many pictures the player has had enough, and presses Esc */
	ending ends;
	bool is_long;
	const char *given;             /* With a number the sprites are those of the model. That is not for the log, as only this program has the model. */
} sessions[] = {
	{ "BUBBLE.PAS", 3000, one, 5000, LOST, false, NULL },
	{ "BUBBLE.PAS", 700000, two, 2500, ANY_END, false, NULL },
	{ "BUBBLE.PAS", 300, one_quicker, 400, ANY_END, false, NULL },
	{ "BOBBLE.PAS", 2000, one, 5000, WON, false, NULL },
	{ "BOBBLE.PAS", 8000, one, 5000, LOST, false, NULL },
	{ "BOBBLE.PAS", 4000, two, 2500, ANY_END, false, NULL },
	{ "BOBBLE.PAS", 5000, one_quicker, 400, ANY_END, false, NULL },
	{ "BUBBLE.PAS", 300, one, 200, ANY_END, false, "7" },
	{ "BOBBLE.PAS", 2000, one, 5000, WON, false, "7" },
	{ "BUBBLE.PAS", 19000, one, 20000, WON, true, NULL },
};
enum { SESSIONS = sizeof sessions / sizeof *sessions };

/* A game from the menu on until it is over, and then by Esc out of the program. Returns how many pictures it had, or 0 if something is wrong. */
static long session(game *g, int which, FILE *log)
{
	const char *given = sessions[which].given ? sessions[which].given : "";
	play *p = begin(g, sessions[which].today, given, *given ? NULL : log);
	const bool maze = !strcmp(g->name, "BUBBLE.PAS"), both = sessions[which].menu == two;
	unsigned chance = sessions[which].today;
	bool good = type(p, sessions[which].menu);
	int level = 0;
	const long first = p->turn;
	while (good && (good = next_turn(p)) && !p->in_menu) {
		if (p->turn - first >= sessions[which].most) want_only(p, ESC);
		else {
			if (maze) play_maze(p, both ? 0 : 4);
			else play_platforms(p, both ? 1 : 3);
			if (both) play_second(p, &chance);
		}
		if (maze) level = get_byte(p, "thelev");
		p->stack = p->e.pc->registers[PC_SP];
		press(p);
	}
	const long pictures = p->turn - first;
	const bool won = maze ? level == 4 && get_byte(p, "dots") == get_byte(p, "totdots") : get_byte(p, "rgone") && !get_byte(p, "ate");

	/* All keys up, and then Esc. After that the program asks for nothing more. */
	want_only(p, 0);
	while (good && memcmp(p->down, p->wanted, sizeof p->down)) { press(p); good = next_turn(p); }
	want_only(p, ESC);
	if (good) press(p);
	while (next_turn(p)) press(p);

	const char *wrong = NULL;
	if (!good) wrong = "has ended too early";
	else if (p->e.state != ENGINE_DONE) wrong = engine_exception_name(p->e.raised);
	else if (p->e.pc->mode != 3) wrong = "has left the screen with points";
	else if (pc_load(p->e.pc, pc_address(0, 36), 4) != pc_address(PC_ROM, 9)) wrong = "has kept the keyboard";
	else if (p->e.pc->registers[PC_SP] != p->stack) wrong = "has left something on the stack";
	else if (sessions[which].ends == WON && !won) wrong = "should have been won";
	else if (sessions[which].ends == LOST && won) wrong = "should have been lost";
	if (wrong) {
		const engine_subprogram *s = &p->e.program->subprograms[p->e.now.which];
		const bool inside = p->e.now.next < s->count;
		const demandada_place at = inside ? g->translation->lines[s->cards[p->e.now.next].line - 1] : (demandada_place){ 0 };
		printf("session %d, %s%s:%d: %s\n", which + 1, at.file ? "a unit of " : "", g->name, at.line, wrong);
	} else printf("session %d, %s: %ld pictures%s\n", which + 1, g->name, pictures, won ? ", and won" : "");
	fflush(stdout);
	finish(p);
	return wrong ? 0 : pictures;
}

/* How many lines of the program have cards, and how many of these somebody has got to */
static bool lines_reached(const game *g, bool lists)
{
	const demandada_translation *t = g->translation;
	int all = 0, reached = 0;
	for (int line = 1; strchr(g->source, 0) && line < 10000; line++) {
		bool there = false, done = false;
		for (int i = 0; i < t->count; i++)
			if (!t->lines[i].file && t->lines[i].line == line) { there = true; done = done || g->reached[i + 1]; }
		all += there;
		reached += there && done;
		if (there && !done && lists) printf("%s:%d has not been done\n", g->name, line);
	}
	printf("%s: %d of %d lines have been done\n", g->name, reached, all);
	return reached * 100 >= all * 95;
}

int main(int argc, char **argv)
{
	const char *folder = NULL;
	FILE *log = NULL;
	bool lists = false, all = false, good = true;
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--lines")) lists = true;
		else if (!strcmp(argv[i], "--all")) all = true;
		else if (!strcmp(argv[i], "--log") && i + 1 < argc) { if (!(log = fopen(argv[++i], "w"))) { perror(argv[i]); return 2; } }
		else folder = argv[i];
	}
	if (!folder) { fputs("demandada_games FOLDER [--all] [--log FILE] [--lines]\n", stderr); return 2; }
	game games[2] = { { 0 } };
	open_game(&games[0], folder, "BUBBLE.PAS");
	open_game(&games[1], folder, "BOBBLE.PAS");
	for (int i = 0; i < SESSIONS; i++)
		if (all || !sessions[i].is_long) good = session(&games[strcmp(sessions[i].name, games[0].name) != 0], i, log) && good;
	for (int i = 0; i < 2; i++) {
		good = lines_reached(&games[i], lists) && good;
		close_game(&games[i]);
	}
	if (log) fclose(log);
	return !good;
}
