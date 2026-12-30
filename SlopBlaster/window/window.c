/*
 * SlopBlaster -- a game in a window.
 *
 * It is the same program for every game, as the one for a terminal is (text/text.c): what a game is called, what its
 * keys are, and where its rows are is all in what the schema wrote (games/NAME/gen), and whose side a row is on is in
 * the file.  raylib opens the window, draws, and reads the keys, the mouse and a finger.  Somebody who sits there
 * plays at the speed of the game's clock.  A script plays at its own speed, with lines for what the mouse and the keys
 * do, and takes pictures of the window: that takes no display, if raylib is built for none.
 *
 *     NAME-window [FILE] [--player NAME] [--as person|llm|program] [--scale N]
 *     NAME-window [FILE] --script FILE [--words] [--shots FOLDER] [--like FOLDER] [--player NAME]
 *                 [--as person|llm|program] [--scale N]
 *
 *     FILE            where the game is kept, as in the terminal: an SQLite file, which is made if it is not there, and
 *                     played on if it is.  While it is played here it can be watched in a terminal beside the window
 *                     (NAME-text FILE --watch), and its world can be changed in SQL, which is seen here with the next
 *                     tick.
 *     --player NAME   who plays: for the log, and for what the file knows of who has been what
 *     --as KIND       and what that is.  At the window it is a person, and with a script a program.
 *     --scale N       so many pixels of the window is a part of a cell when the window opens: 3, unless this says so
 *     --script FILE   lines instead of a mouse and keys; - is the standard input
 *     --words         with a script: every sentence of the story as it happens
 *     --shots FOLDER  where the pictures go that a script takes
 *     --like FOLDER   the pictures that they are held to, each to the one of its name: a picture that is not like the
 *                     one that is kept there is told of, and the script has failed by it
 *
 * What is drawn is what there is without pictures of a game's own: every row as the letter of its state, in its cell,
 * in the colour of its side.  A cell has as many parts as the game says, and a part is a pixel of the picture, which
 * the window shows as large as it has room for.  Above the world is what a player wants to see at a glance, and below
 * it the story.  With b the boxes are drawn where they are, to the part: what is seen of a row, where it hits, and
 * where it can be hurt, also when they have been changed in the file a moment ago.
 *
 * The keys are the game's own, as in the terminal, and p pauses, b shows the boxes, and q or the escape key leaves.
 *
 * The mouse with its button down, or a finger, leads the first row that is on the player's side: a step towards the
 * cell that is pointed at when it goes down, as a key does it, and then ten in a second for as long as it stays down.
 * So a press that is let go of at once is one step.  A step goes along the longer way first, and along the other one
 * if a step along the longer one has moved nothing from where the row is, which is then not tried again from there.
 * A step is the input that the arrow key of that way sends, so the log has it as it has a key, and a game that has no
 * arrow keys is not led.
 *
 * A line of a script is one of these, or empty, or a remark after a #:
 *
 *     size 1000 700   how large the window is, in pixels: before the first picture.  Without it the window is as
 *                     large as its picture is with --scale.
 *     press 300 40    the button of the mouse goes down at that pixel of the window, or a finger does, and stays down
 *     move 310 40     it goes there, down or up as it is
 *     release         it goes up
 *     key left        a key is pressed, by its name as the game has it, or p, b, q: and a tick of the window's clock
 *     key left 3      the same three times
 *     wait 20         so many ticks of the window's clock.  The game plays a tick in each, unless it is paused or over.
 *     look            the world in letters, and what a player sees at a glance, as in the terminal
 *     shot NAME       a picture of the window as it is now: NAME.png, where --shots says.  A name is of small
 *                     letters, digits and -.
 *     sql STATEMENT   asks the file something, or changes the world: the rows that it gives, or why it could not be
 *     quit            the end, as is the end of the script
 *
 * raylib, POSIX for the script, and the game.
 */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "raylib.h"
#include "rlgl.h"

#include "slop.h"

enum { STORY = 8 };                        /* so many sentences are kept, */
enum { ROWS = 4 };                         /* and the window has so many lines for them */
enum { BAR = 16, LINE = 12, LETTERS = 10 }; /* in parts: how high the line at the top is, a line of text, its letters */

static const slop_game *game;
static slop_run *run;
static const char *kept_in;                /* the file that the game is kept in, if it is */
static char story[STORY][160];
static int told;
static bool words;                         /* a script: sentences go to the standard output as they come */
static bool paused, boxes_shown, leaving;
static int64_t beats;                      /* the ticks of the window's own clock, which goes on while the game does not */

/* ---- where the picture is in the window ---- */

static int wide, high;                     /* the picture, in parts of a cell: the line at the top, the world, a story */
static int world_wide, world_high;         /* the world in it, under the line at the top */
static int window_wide, window_high;       /* the window, in pixels */
static float zoom;                         /* so many pixels is a part */
static int left, top;                      /* where the picture begins in the window, which may be larger than it */
static bool opened;

/* The window is so large: the picture is in the middle of it, as large as there is room for, and with whole pixels to
 * a part unless the window is smaller than the picture. */
static void fit(int width, int height)
{
	float across = (float)width / (float)wide, down = (float)height / (float)high;
	window_wide = width;
	window_high = height;
	zoom = across < down ? across : down;
	if (zoom >= 1) zoom = (float)(int)zoom;
	if (zoom < 0.01f) zoom = 0.01f;            /* a window that is as good as closed */
	left = (int)(((float)width - (float)wide * zoom) / 2);
	top = (int)(((float)height - (float)high * zoom) / 2);
}

/* The cell of the world that a pixel of the window is in: false if it is in none. */
static bool cell_at(float x, float y, int64_t *cell_x, int64_t *cell_y)
{
	float part_x = (x - (float)left) / zoom, part_y = (y - (float)top) / zoom - (float)BAR;
	if (part_x < 0 || part_y < 0 || part_x >= (float)world_wide || part_y >= (float)world_high) return false;
	*cell_x = (int64_t)part_x / game->cell;
	*cell_y = (int64_t)part_y / game->cell;
	return true;
}

/* ---- the world, as the game has it ---- */

static int64_t number(const void *at, size_t offset)
{
	int64_t value;
	memcpy(&value, (const char *)at + offset, sizeof value);
	return value;
}

static const char *rows_of(const void *world, const slop_table *t)
{
	const char *rows;
	memcpy(&rows, (const char *)world + t->rows, sizeof rows);
	return rows;
}

/* Whose side the rows of a table are on.  The file says it, with the boxes, and never changes it. */
enum { NOBODY, PLAYER, ENEMY, HAZARD, TARGET };
static const char *const sides[] = { "", "player", "enemy", "hazard", "target" };
static int *side_of;

static void side_row(void *context, int columns, const char *const *names, const char *const *values)
{
	(void)context, (void)names;
	if (columns != 2) return;
	for (int t = 0; t < game->ntables; t++) {
		if (strcmp(game->tables[t].name, values[0])) continue;
		for (int side = PLAYER; side <= TARGET; side++) {
			if (!strcmp(sides[side], values[1])) side_of[t] = side;
		}
	}
}

/* ---- the story ---- */

static void time_of(int64_t tick, char *text, size_t size)
{
	int64_t seconds = tick / game->ticks_per_second;
	snprintf(text, size, "%lld:%02lld", (long long)(seconds / 60), (long long)(seconds % 60));
}

static void tell(const char *when, const char *line)
{
	snprintf(story[told++ % STORY], sizeof story[0], "%s%s%s", when, *when ? " " : "", line);
}

static void hear(void *context, int64_t seq, int64_t tick, int kind, int64_t entity, int64_t a, int64_t b)
{
	char line[128], when[32];
	(void)context, (void)seq;
	if (!slop_say(game, kind, entity, a, b, line, sizeof line)) return;
	time_of(tick, when, sizeof when);
	tell(when, line);
	if (words) printf("%s %s\n", when, line);
}

/* ---- the mouse, or a finger ---- */

enum { LEFT, RIGHT, UP, DOWN };
static const char *const ways[] = { "left", "right", "up", "down" };
static int way_sends[4];                   /* the input that the arrow key of a way sends: -1 if the game has none */
static int led = -1;                       /* the table whose first row goes where the pointer is: -1 if none does */
static int64_t every;                      /* so many ticks apart are its steps */

static struct {
	bool down;
	float x, y;                            /* in pixels of the window */
	bool pressed;                          /* it has gone down since the last tick, there: */
	float pressed_x, pressed_y;
} pointer;

/* The pointer is there, down or up.  That it has gone down is kept until the next tick, so that a press that is let
 * go of at once still leads a step: towards where it was pressed. */
static void point(bool down, float x, float y)
{
	if (down && !pointer.down) pointer.pressed = true, pointer.pressed_x = x, pointer.pressed_y = y;
	pointer.down = down;
	pointer.x = x, pointer.y = y;
}

static struct {
	bool known;
	int64_t x, y;                          /* where the row was when it was last looked at */
	bool futile[4];                        /* a step that way from there has moved nothing */
	int sent;                              /* the step that was sent and has not been played yet: -1 if there is none */
	int64_t next;                          /* the tick of the window's clock from which a pointer that stays down
	                                          leads another step */
} lead = { false, 0, 0, { false, false, false, false }, -1, 0 };

/* Where the row is that the pointer leads: false if there is none. */
static bool where(int64_t *x, int64_t *y)
{
	const slop_table *t = led < 0 ? NULL : &game->tables[led];
	const void *world = slop_world(run);
	if (!t || number(world, t->count) < 1) return false;
	*x = number(rows_of(world, t), t->columns[t->x].offset);
	*y = number(rows_of(world, t), t->columns[t->y].offset);
	return true;
}

/* The step that the row takes towards the pointer in the tick that comes, if it is time for one: at once when the
 * pointer has gone down, as with a key, and then every so many ticks while it stays down.  The longer way comes first,
 * and the other one if a step along the longer way has moved nothing from here, which is how the row is led around a
 * corner.  A step that has moved nothing is not sent again until the row is somewhere else, or the pointer has gone
 * up and down again. */
static void lead_on(void)
{
	int64_t x, y, to_x, to_y, across, down;
	int along, other, first, second, way = -1;
	bool aimed = pointer.down ? cell_at(pointer.x, pointer.y, &to_x, &to_y)
	                          : pointer.pressed && cell_at(pointer.pressed_x, pointer.pressed_y, &to_x, &to_y);
	if (!aimed || !where(&x, &y)) {
		lead.known = false;
		return;
	}
	if (!lead.known || lead.x != x || lead.y != y) {
		memset(lead.futile, 0, sizeof lead.futile);
		lead.known = true;
		lead.x = x, lead.y = y;
	}
	across = to_x - x;
	down = to_y - y;
	if ((!across && !down) || lead.sent >= 0 || (beats < lead.next && !pointer.pressed)) return;
	along = across < 0 ? LEFT : RIGHT;
	other = down < 0 ? UP : DOWN;
	first = llabs(across) >= llabs(down) ? along : other;
	second = first == along ? (down ? other : -1) : (across ? along : -1);
	if (way_sends[first] >= 0 && !lead.futile[first]) way = first;
	else if (second >= 0 && way_sends[second] >= 0 && !lead.futile[second]) way = second;
	if (way < 0) return;
	slop_send(run, way_sends[way], 0, 0, 0);
	lead.sent = way;
	lead.next = beats + every;
}

/* The tick that a step was sent for has been played: one that has moved nothing is not taken again from there. */
static void lead_played(void)
{
	int64_t x, y;
	if (lead.sent < 0) return;
	if (lead.known && where(&x, &y) && x == lead.x && y == lead.y) lead.futile[lead.sent] = true;
	lead.sent = -1;
}

/* ---- the clock, and the keys ---- */

/* A tick of the window's clock.  The game plays one in it, unless it is paused or over.  While somebody else is
 * writing to the file the world waits: a script waits with it, and somebody at the window sees that it does. */
static void beat(bool wait)
{
	const struct timespec nap = { 0, 5000000 };
	int64_t before = slop_now(run);
	beats++;
	if (!paused && !game->outcome(slop_world(run))) {
		lead_on();
		while (slop_tick(run) && slop_now(run) == before && wait) nanosleep(&nap, NULL);
		if (slop_now(run) > before) lead_played();
	}
	pointer.pressed = false;
}

/* A key by its name: one of the game's, which sends what it sends, or else one of the window's own.  False if it is
 * neither. */
static bool key_pressed(const char *name)
{
	int kind = -1;
	for (int k = 0; k < game->nkeys; k++) {
		if (!strcmp(game->keys[k].key, name)) kind = game->keys[k].kind;
	}
	if (kind >= 0) {
		if (!paused && !game->outcome(slop_world(run))) slop_send(run, kind, 0, 0, 0);
	} else if (!strcmp(name, "q")) {
		leaving = true;
	} else if (!strcmp(name, "p")) {
		paused = !paused;
	} else if (!strcmp(name, "b")) {
		boxes_shown = !boxes_shown;
	} else {
		return false;
	}
	return true;
}

/* What somebody is told when the window opens: the keys, as the game has them, and what the mouse does. */
static void tell_how(void)
{
	char line[sizeof story[0]];
	size_t n = 0;
	line[0] = 0;
	for (int kind = 0; kind < game->nkinds; kind++) {
		if (game->kinds[kind].source != SLOP_INPUT) continue;
		if (n < sizeof line) n += (size_t)snprintf(line + n, sizeof line - n, "%s%s:", n ? "; " : "", game->kinds[kind].name);
		for (int k = 0, had = 0; k < game->nkeys; k++) {
			const char *key = game->keys[k].key;
			if (game->keys[k].kind != kind) continue;
			for (int way = 0; way < 4; way++) {
				if (!strcmp(key, ways[way])) key = "the arrow";
			}
			if (n < sizeof line) n += (size_t)snprintf(line + n, sizeof line - n, "%s %s", had++ ? "," : "", key);
		}
	}
	if (n) tell("", line);
	if (led >= 0) {
		snprintf(line, sizeof line, "Hold the mouse or a finger down, and the %.60s goes there.", game->tables[led].name);
		tell("", line);
	}
	tell("", "p pauses, b shows the boxes, and q leaves.");
}

/* ---- the picture ---- */

static const Color NIGHT = { 12, 18, 28, 255 }, WATER = { 16, 42, 66, 255 }, TEXT = { 222, 230, 238, 255 };
static const Color DIM = { 132, 146, 162, 255 };
static const Color OF_SIDE[] = {
	{ 126, 146, 166, 255 },                /* nobody's: rock, air */
	{ 252, 242, 206, 255 },                /* the player's */
	{ 244, 96, 78, 255 },                  /* an enemy's */
	{ 236, 128, 226, 255 },                /* a hazard's */
	{ 124, 224, 134, 255 },                /* a target's */
};

/* The boxes of a row, in the order in which they are drawn: what is seen of it, where it can be hurt, where it hits */
enum { BODY, HURT, HIT };
static const struct {
	Color colour;
	const char *says;
} OF_BOX[] = {
	{ { 150, 160, 172, 255 }, "is seen" }, { { 72, 136, 255, 255 }, "can be hurt" }, { { 236, 64, 64, 255 }, "hits" },
};

static void write_at(const char *text, int x, int y, Color colour) { DrawText(text, x, y, LETTERS, colour); }

/* A text in lines that are no wider than so many parts, broken between its words: how many lines it takes, of at most
 * so many.  What there is no line for is left out. */
static int in_lines(const char *text, int width, char lines[][160], int most)
{
	int n = 0;
	lines[0][0] = 0;
	while (*text) {
		size_t word = strcspn(text, " "), have = strlen(lines[n]);
		char longer[sizeof lines[0] + 2];
		if (!word) {
			text++;
			continue;
		}
		if (have + 1 + word >= sizeof lines[0]) break;     /* longer than a line can be */
		snprintf(longer, sizeof longer, "%s%s%.*s", lines[n], have ? " " : "", (int)word, text);
		if (have && MeasureText(longer, LETTERS) > width) {
			if (n + 1 == most) break;
			lines[++n][0] = 0;                 /* and the word again, which begins the next line */
			continue;
		}
		memcpy(lines[n], longer, strlen(longer) + 1);
		text += word;
	}
	return n + (lines[n][0] ? 1 : 0);
}

/* A box of a row that is in the cell x, y: what it covers, thinly, or else its edge.  What is outside the world is
 * not drawn. */
static void draw_box(const slop_box *box, int64_t x, int64_t y, Color colour, bool edge)
{
	int64_t l = x * game->cell + box->x, t = y * game->cell + box->y, r = l + box->w, b = t + box->h;
	if (l < 0) l = 0;
	if (t < 0) t = 0;
	if (r > world_wide) r = world_wide;
	if (b > world_high) b = world_high;
	if (l >= r || t >= b) return;              /* none of it is in the world, or it is not wide or not high: no box */
	if (!edge) {
		DrawRectangle((int)l, BAR + (int)t, (int)(r - l), (int)(b - t), Fade(colour, 0.3f));
		return;
	}
	DrawRectangle((int)l, BAR + (int)t, (int)(r - l), 1, colour);
	DrawRectangle((int)l, BAR + (int)b - 1, (int)(r - l), 1, colour);
	DrawRectangle((int)l, BAR + (int)t, 1, (int)(b - t), colour);
	DrawRectangle((int)r - 1, BAR + (int)t, 1, (int)(b - t), colour);
}

/* The boxes of every row, where they are: what is seen of it, unless its letter is a blank, then where it can be hurt,
 * and over that where it hits.  Either the edges of them all, or what those cover that are not only seen. */
static void draw_boxes(const void *world, bool edges)
{
	const slop_table *boxes = &game->tables[game->boxes];
	int64_t nboxes = number(world, boxes->count);
	for (int kind = BODY; kind <= HIT; kind++) {
		for (int i = 0; i < game->ntables; i++) {
			const slop_table *t = &game->tables[i];
			const char *rows = rows_of(world, t);
			int64_t n = number(world, t->count);
			if (t->x < 0 || t->y < 0) continue;
			for (int64_t row = 0; row < n; row++) {
				const char *at = rows + (size_t)row * t->row_size;
				int64_t state = t->state < 0 ? 0 : number(at, t->columns[t->state].offset);
				int64_t which = kind == BODY ? t->body : kind == HURT ? t->hurt : t->hit;
				if (which < 0) continue;
				if (kind != BODY) which += state;
				else if (t->glyphs && t->glyphs[state] == ' ') continue;
				if (which >= nboxes || (kind == BODY && !edges)) continue;
				draw_box((const slop_box *)(const void *)(rows_of(world, boxes) + (size_t)which * boxes->row_size),
				         number(at, t->columns[t->x].offset), number(at, t->columns[t->y].offset), OF_BOX[kind].colour, edges);
			}
		}
	}
}

/* The rows as letters: the letter of a row's state in its cell, in the colour of its side.  Where several rows are in
 * a cell it is the one that is drawn last, as in the terminal. */
static void draw_letters(const void *world)
{
	static char *letter;
	static int *whose;
	size_t cells = (size_t)game->width * (size_t)game->height;
	if (!letter) {
		letter = malloc(cells);
		whose = malloc(cells * sizeof *whose);
		if (!letter || !whose) abort();
	}
	memset(letter, ' ', cells);
	for (int i = 0; i < game->ntables; i++) {
		const slop_table *t = &game->tables[i];
		const char *rows = rows_of(world, t);
		int64_t n = number(world, t->count);
		if (!t->glyphs || t->x < 0 || t->y < 0) continue;
		for (int64_t row = 0; row < n; row++) {
			const char *at = rows + (size_t)row * t->row_size;
			int64_t x = number(at, t->columns[t->x].offset), y = number(at, t->columns[t->y].offset);
			char glyph = t->glyphs[t->state < 0 ? 0 : number(at, t->columns[t->state].offset)];
			if (glyph == ' ' || x < 0 || x >= game->width || y < 0 || y >= game->height) continue;
			letter[y * game->width + x] = glyph;
			whose[y * game->width + x] = i;
		}
	}
	for (int y = 0; y < game->height; y++) {
		for (int x = 0; x < game->width; x++) {
			char text[2] = { letter[y * game->width + x], 0 };
			if (text[0] == ' ') continue;
			write_at(text, x * game->cell + (game->cell - MeasureText(text, LETTERS)) / 2,
			         BAR + y * game->cell + (game->cell - LETTERS) / 2, OF_SIDE[side_of[whose[y * game->width + x]]]);
		}
	}
}

/* Something that is said across the middle of the world, and a line under it */
static void draw_across(const char *text, const char *under)
{
	char lines[2][160];
	int n = in_lines(text, wide - 24, lines, 2), height = (n + (under ? 1 : 0)) * LINE + 8;
	int y = BAR + (world_high - height) / 2;
	DrawRectangle(0, y, wide, height, NIGHT);
	for (int i = 0; i < n; i++) write_at(lines[i], (wide - MeasureText(lines[i], LETTERS)) / 2, y + 5 + i * LINE, TEXT);
	if (under) write_at(under, (wide - MeasureText(under, LETTERS)) / 2, y + 5 + n * LINE, DIM);
}

/* The last sentences of the story, as many as there is room for, with the last one brighter than the others */
static void draw_story(void)
{
	char lines[ROWS][160];
	int first = told > STORY ? told - STORY : 0, from = told, rows = 0, row = 0;
	while (from > first) {
		int takes = in_lines(story[(from - 1) % STORY], wide - 8, lines, ROWS);
		if (rows + takes > ROWS) break;
		rows += takes;
		from--;
	}
	for (int i = from; i < told; i++) {
		int takes = in_lines(story[i % STORY], wide - 8, lines, ROWS);
		for (int l = 0; l < takes; l++) {
			write_at(lines[l], 4, BAR + world_high + 4 + row++ * LINE, i == told - 1 ? TEXT : DIM);
		}
	}
}

/* All of the picture: between BeginDrawing() and EndDrawing() */
static void draw(void)
{
	const void *world = slop_world(run);
	Camera2D picture = { { (float)left, (float)top }, { 0, 0 }, 0, zoom };
	char status[160], when[32];
	int64_t x, y;
	int outcome = game->outcome(world), at;

	ClearBackground(NIGHT);
	BeginMode2D(picture);
	game->status(world, status, sizeof status);
	write_at(status, 4, 3, TEXT);
	time_of(slop_now(run), when, sizeof when);
	at = wide - 4 - MeasureText(when, LETTERS);
	write_at(when, at, 3, DIM);
	if (paused && !outcome) write_at("paused", at - 10 - MeasureText("paused", LETTERS), 3, TEXT);
	at = 4 + MeasureText(status, LETTERS) + 14;
	for (int kind = HIT; boxes_shown && game->boxes >= 0 && kind >= BODY; kind--) {
		DrawRectangle(at, 5, 6, 6, OF_BOX[kind].colour);
		write_at(OF_BOX[kind].says, at + 9, 3, DIM);
		at += 9 + MeasureText(OF_BOX[kind].says, LETTERS) + 10;
	}

	/* The letters are over the boxes: over what those cover, and over their edges, since a box can be so small that its
	 * edge would be all that is seen of the letter under it. */
	DrawRectangle(0, BAR, world_wide, world_high, WATER);
	if (boxes_shown && game->boxes >= 0) draw_boxes(world, false);
	if (boxes_shown && game->boxes >= 0) draw_boxes(world, true);
	draw_letters(world);
	if (pointer.down && cell_at(pointer.x, pointer.y, &x, &y)) {
		/* The cell that is pointed at, so that it is seen around the finger that covers it */
		const slop_box cell = { 0, -1, -1, game->cell + 2, game->cell + 2 };
		draw_box(&cell, x, y, OF_SIDE[PLAYER], true);
	}
	if (outcome) draw_across(game->outcomes[outcome - 1].says, "q leaves");
	else if (slop_waiting(run)) draw_across("waiting for whoever is writing to the file", NULL);
	draw_story();
	EndMode2D();
}

/* ---- the window ---- */

/* What raylib has to say goes to the standard error, and only if something is wrong. */
static void raylib_says(int level, const char *text, va_list arguments)
{
	if (level < LOG_WARNING) return;
	fprintf(stderr, "raylib: ");
	vfprintf(stderr, text, arguments);
	fprintf(stderr, "\n");
}

/* The window, as large as fit() was last told.  With a script nothing of this goes to the standard output, where the
 * script is answered: raylib's own renderer says there that it has begun, and which instructions of the processor it
 * uses, which differs from one machine to the next. */
static bool open_window(bool script)
{
	int out = -1, nowhere = -1;
	SetTraceLogCallback(raylib_says);
	if (!script) SetConfigFlags(FLAG_WINDOW_RESIZABLE);
	if (script) {
		fflush(stdout);
		out = dup(STDOUT_FILENO);
		nowhere = open("/dev/null", O_WRONLY);
		if (out < 0 || nowhere < 0 || dup2(nowhere, STDOUT_FILENO) < 0) {
			if (out >= 0) close(out);
			out = -1;
		}
	}
	InitWindow(window_wide, window_high, game->title);
	if (out >= 0) {
		fflush(stdout);
		dup2(out, STDOUT_FILENO);
		close(out);
	}
	if (nowhere >= 0) close(nowhere);
	opened = IsWindowReady();
	if (!opened) fprintf(stderr, "%s: no window could be opened\n", game->title);
	return opened;
}

/* ---- at the window ---- */

/* The mouse with its left button down, or else the first finger */
static void read_pointer(void)
{
	if (GetTouchPointCount() > 0) {
		Vector2 at = GetTouchPosition(0);
		point(true, at.x, at.y);
	} else {
		Vector2 at = GetMousePosition();
		point(IsMouseButtonDown(MOUSE_BUTTON_LEFT), at.x, at.y);
	}
}

/* The keys that were pressed since the last look, and those that are held and repeat.  The arrows, the space bar and
 * the enter key are called what the game calls them, and every other key is the character that it types. */
static void read_keys(void)
{
	static const struct {
		int key;
		const char *name;
	} named[] = {
		{ KEY_LEFT, "left" }, { KEY_RIGHT, "right" }, { KEY_UP, "up" }, { KEY_DOWN, "down" }, { KEY_SPACE, "space" },
		{ KEY_ENTER, "enter" },
	};
	for (size_t i = 0; i < sizeof named / sizeof named[0]; i++) {
		if (IsKeyPressed(named[i].key) || IsKeyPressedRepeat(named[i].key)) key_pressed(named[i].name);
	}
	for (int typed = GetCharPressed(); typed; typed = GetCharPressed()) {
		char name[2] = { (char)typed, 0 };
		if (typed > ' ' && typed < 127) key_pressed(name);
	}
}

/* Told to stop from outside, as by the terminal that the window was started from: the game is still given to its file. */
static volatile sig_atomic_t stopped;

static void stop(int signal)
{
	(void)signal;
	stopped = 1;
}

static int play_live(void)
{
	const double length = 1.0 / game->ticks_per_second;
	double due = 0;
	if (!open_window(false)) return 1;
	signal(SIGINT, stop);
	signal(SIGTERM, stop);
	signal(SIGHUP, stop);
	SetTargetFPS(60);
	while (!WindowShouldClose() && !leaving && !stopped && !*slop_error(run)) {
		fit(GetScreenWidth(), GetScreenHeight());
		read_pointer();
		read_keys();
		due += GetFrameTime();
		if (due > 5 * length) due = length;    /* it has been away: no catching up */
		for (; due >= length; due -= length) beat(false);
		BeginDrawing();
		draw();
		EndDrawing();
	}
	return 0;
}

/* ---- a script ---- */

static const char *shots, *like;
static bool unlike;                        /* a picture was not like the one that it was held to */

/* A picture of the window as it is now, in a file, and held to the one that is kept under its name, if any are.  Two
 * pictures are alike if no pixel of one is further than 3 of 255 from the other's in red, green or blue: so far apart
 * another compiler's arithmetic can leave them, and a letter or an edge that is somewhere else is much further.  False
 * if the picture could not be taken or written. */
static bool take(const char *name)
{
	char path[1024];
	Image shot;
	unsigned char *now;
	if (!opened && !open_window(true)) return false;
	BeginDrawing();
	draw();
	rlDrawRenderBatchActive();                 /* whatever raylib has still to draw, before the picture is read */
	shot = LoadImageFromScreen();
	EndDrawing();
	if (!shot.data || shot.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) {
		fprintf(stderr, "%s: the window gave no picture of itself\n", name);
		if (shot.data) UnloadImage(shot);
		return false;
	}
	now = shot.data;
	if (rlGetVersion() == RL_OPENGL_SOFTWARE) {
		/* raylib 6.2's own renderer hands the picture back with the last line first, and with blue where red is and
		 * red where blue is, which OpenGL does not. */
		ImageFlipVertical(&shot);
		now = shot.data;
		for (int i = 0; i < shot.width * shot.height; i++) {
			unsigned char red = now[i * 4 + 2];
			now[i * 4 + 2] = now[i * 4];
			now[i * 4] = red;
		}
	}
	snprintf(path, sizeof path, "%s/%s.png", shots, name);
	if (!ExportImage(shot, path)) {
		fprintf(stderr, "%s: the picture could not be written\n", path);
		UnloadImage(shot);
		return false;
	}
	if (like) {
		Image kept = { 0 };
		long differ = 0;
		int worst = 0;
		snprintf(path, sizeof path, "%s/%s.png", like, name);
		if (FileExists(path)) kept = LoadImage(path);
		if (kept.data) ImageFormat(&kept, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
		if (!kept.data) {
			fprintf(stderr, "%s: there is no picture to hold %s/%s.png to\n", path, shots, name);
			unlike = true;
		} else if (kept.width != shot.width || kept.height != shot.height) {
			fprintf(stderr, "%s is %d by %d pixels, and %s/%s.png is %d by %d\n", path, kept.width, kept.height, shots, name,
			        shot.width, shot.height);
			unlike = true;
		} else {
			const unsigned char *then = kept.data;
			for (int i = 0; i < shot.width * shot.height; i++) {
				int most = 0;
				for (int c = 0; c < 3; c++) {
					int apart = abs((int)now[i * 4 + c] - (int)then[i * 4 + c]);
					if (apart > most) most = apart;
				}
				if (most > 3) differ++;
				if (most > worst) worst = most;
			}
			if (differ) {
				fprintf(stderr, "%s/%s.png is not like %s: %ld of its %d pixels are not, the furthest by %d of 255\n", shots, name,
				        path, differ, shot.width * shot.height, worst);
				unlike = true;
			}
		}
		if (kept.data) UnloadImage(kept);
	}
	UnloadImage(shot);
	return true;
}

/* A row that a statement of SQL gives, as a line */
static void print_row(void *context, int columns, const char *const *names, const char *const *values)
{
	(void)context, (void)names;
	for (int c = 0; c < columns; c++) printf("%s%s", c ? " | " : "", values[c]);
	printf("\n");
}

static void look(void)
{
	char *cells = malloc((size_t)game->width * (size_t)game->height), status[160];
	if (!cells) abort();
	printf("tick %lld\n", (long long)slop_now(run));
	slop_letters(game, slop_world(run), cells);
	for (int y = 0; y < game->height; y++) printf("%.*s\n", game->width, cells + y * game->width);
	game->status(slop_world(run), status, sizeof status);
	printf("%s\n", status);
	free(cells);
}

/* Says how the game has ended, once. */
static void over(bool *said)
{
	int outcome = game->outcome(slop_world(run));
	if (!outcome || *said) return;
	printf("%s: %s\n", game->outcomes[outcome - 1].name, game->outcomes[outcome - 1].says);
	*said = true;
}

/* A whole number, and nothing after it */
static bool whole(const char *text, long *value)
{
	char *end;
	errno = 0;
	*value = strtol(text, &end, 10);
	return end != text && !*end && !errno;
}

static int play_script(FILE *script, const char *name)
{
	char line[1024], word[64], more[64], third[64], error[400];
	bool said = false;
	for (int n = 1; !leaving && fgets(line, sizeof line, script); n++) {
		const char *statement = line + strspn(line, " \t"), *why = NULL;
		long times = 1, x = 0, y = 0;
		bool known = true;
		int parts;
		if (!strncmp(statement, "sql ", 4)) {
			/* All of the line is the statement: a # in it is no remark. */
			line[strcspn(line, "\r\n")] = 0;
			if (!slop_sql(run, statement + 4, print_row, NULL, error, sizeof error)) printf("no: %s\n", error);
			if (*slop_error(run)) break;
			continue;
		}
		line[strcspn(line, "#\r\n")] = 0;
		parts = sscanf(line, "%63s %63s %63s", word, more, third);
		if (parts < 1) continue;
		if (!strcmp(word, "quit") && parts == 1) break;
		if (!strcmp(word, "size") && parts == 3 && whole(more, &x) && whole(third, &y)) {
			known = x >= 64 && y >= 64 && x <= 4096 && y <= 4096;
			if (known && opened) why = "the window is open, and as large as it is: its size comes before the first picture";
			else if (known) fit((int)x, (int)y);
		} else if (!strcmp(word, "look") && parts == 1) {
			look();
		} else if (!strcmp(word, "wait") && parts == 2 && whole(more, &times) && times > 0) {
			while (times-- > 0 && !*slop_error(run)) beat(true), over(&said);
		} else if ((!strcmp(word, "press") || !strcmp(word, "move")) && parts == 3 && whole(more, &x) && whole(third, &y)) {
			point(pointer.down || !strcmp(word, "press"), (float)x, (float)y);
		} else if (!strcmp(word, "release") && parts == 1) {
			point(false, pointer.x, pointer.y);
		} else if (!strcmp(word, "key") && (parts == 2 || (parts == 3 && whole(third, &times) && times > 0))) {
			while (known && times-- > 0 && !*slop_error(run)) {
				known = key_pressed(more);
				if (known) beat(true), over(&said);
			}
		} else if (!strcmp(word, "shot") && parts == 2 && !shots) {
			why = "a picture has nowhere to go: --shots FOLDER says where";
		} else if (!strcmp(word, "shot") && parts == 2 && more[strspn(more, "abcdefghijklmnopqrstuvwxyz0123456789-")] == 0) {
			if (!take(more)) return 1;
		} else {
			known = false;
		}
		if (why) {
			fprintf(stderr, "%s, line %d: %s\n", name, n, why);
			return 1;
		}
		if (!known) {
			fprintf(stderr, "%s, line %d: \"%s\" is nothing that %s knows in a window\n", name, n, line, game->title);
			return 1;
		}
		if (*slop_error(run)) break;
	}
	fflush(stdout);
	return unlike ? 1 : 0;
}

/* ---- */

static int usage(const char *program)
{
	fprintf(stderr, "usage: %s [FILE] [--player NAME] [--as person|llm|program] [--scale N]\n"
	                "       %s [FILE] --script FILE [--words] [--shots FOLDER] [--like FOLDER] [--player NAME]\n"
	                "       %*s [--as person|llm|program] [--scale N]\n", program, program, (int)strlen(program), "");
	return 2;
}

/* The lines of a script, which may be the standard input.  Nothing else is read from that while the script plays:
 * raylib looks there for a key when it is built for no display, and would take the script's letters for one.  So the
 * script is read from a copy of the standard input, and the standard input itself has nothing in it from then on. */
static FILE *lines_of(const char *script)
{
	int copy = strcmp(script, "-") ? -1 : dup(STDIN_FILENO), nowhere;
	FILE *lines = strcmp(script, "-") ? fopen(script, "r") : copy < 0 ? NULL : fdopen(copy, "r");
	if (!lines) {
		fprintf(stderr, "%s: %s\n", script, strerror(errno));
		if (copy >= 0) close(copy);
		return NULL;
	}
	nowhere = open("/dev/null", O_RDONLY);
	if (nowhere >= 0) {
		dup2(nowhere, STDIN_FILENO);
		close(nowhere);
	}
	return lines;
}

int slop_window(const slop_game *which, int argc, char **argv)
{
	const char *path = NULL, *player = getenv("USER"), *as = NULL, *script = NULL;
	char error[1024];
	long scale = 3;
	int result;
	game = which;
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--player") && i + 1 < argc) player = argv[++i];
		else if (!strcmp(argv[i], "--as") && i + 1 < argc) as = argv[++i];
		else if (!strcmp(argv[i], "--script") && i + 1 < argc) script = argv[++i];
		else if (!strcmp(argv[i], "--shots") && i + 1 < argc) shots = argv[++i];
		else if (!strcmp(argv[i], "--like") && i + 1 < argc) like = argv[++i];
		else if (!strcmp(argv[i], "--scale") && i + 1 < argc) {
			scale = strtol(argv[++i], NULL, 10);
			if (scale < 1 || scale > 16) return usage(argv[0]);
		}
		else if (!strcmp(argv[i], "--words")) words = true;
		else if (argv[i][0] != '-' && !path) path = argv[i];
		else return usage(argv[0]);
	}
	if (!player || !*player) player = "somebody";
	if ((shots || like || words) && !script) return usage(argv[0]);
	if (like && !shots) return usage(argv[0]);
#if defined(SLOP_NO_DISPLAY)
	if (!script) {
		fprintf(stderr, "%s is built for no display, so there is no window to play in. --script FILE plays without one,\n"
		                "and --shots FOLDER says where its pictures go.\n", argv[0]);
		return 2;
	}
#endif
	world_wide = game->width * game->cell;
	world_high = game->height * game->cell;
	wide = world_wide;
	high = BAR + world_high + 4 + ROWS * LINE;
	fit(wide * (int)scale, high * (int)scale);
	every = (game->ticks_per_second + 5) / 10 > 0 ? (game->ticks_per_second + 5) / 10 : 1;

	kept_in = path;
	run = slop_open(game, kept_in, player, as ? as : script ? "program" : "person", error, sizeof error);
	if (!run) {
		fprintf(stderr, "%s\n", error);
		return 1;
	}
	slop_listen(run, hear, NULL);

	/* Whose side every table is on, and so which row the pointer leads: the first one of the player's that is
	 * somewhere, if the game has arrow keys to take it there. */
	side_of = calloc((size_t)game->ntables, sizeof *side_of);
	if (!side_of) abort();
	if (game->boxes >= 0 && !slop_sql(run, "SELECT DISTINCT component, side FROM box", side_row, NULL, error, sizeof error)) {
		fprintf(stderr, "%s\n", error);
		slop_close(run);
		free(side_of);
		return 1;
	}
	for (int way = 0; way < 4; way++) {
		way_sends[way] = -1;
		for (int k = 0; k < game->nkeys; k++) {
			if (!strcmp(game->keys[k].key, ways[way])) way_sends[way] = game->keys[k].kind;
		}
	}
	for (int t = 0; t < game->ntables && led < 0; t++) {
		bool any = way_sends[LEFT] >= 0 || way_sends[RIGHT] >= 0 || way_sends[UP] >= 0 || way_sends[DOWN] >= 0;
		if (any && side_of[t] == PLAYER && game->tables[t].x >= 0 && game->tables[t].y >= 0) led = t;
	}
	tell_how();

	if (script) {
		FILE *lines = lines_of(script);
		if (!lines) {
			slop_close(run);
			free(side_of);
			return 1;
		}
		result = play_script(lines, script);
		fclose(lines);
	} else {
		words = false;
		result = play_live();
	}
	if (opened) CloseWindow();
	if (*slop_error(run)) {
		fprintf(stderr, "%s: %s\n", kept_in ? kept_in : game->title, slop_error(run));
		result = 1;
	}
	if (!slop_close(run) && !result) {
		fprintf(stderr, "%s: the last of it could not be written\n", kept_in ? kept_in : game->title);
		result = 1;
	}
	free(side_of);
	return result;
}

#if defined(SLOP_PLAYS)
extern const slop_game SLOP_PLAYS;

int main(int argc, char **argv) { return slop_window(&SLOP_PLAYS, argc, argv); }
#endif
