/*
 * SlopBlaster -- what all of its games have in common.
 *
 * A game is a world of rows, in tables as an SQLite file has them, and state machines that take the rows from state to
 * state.  Both are written down once, in Scala (schema/), and the C and the SQL of a game are made from that
 * (games/NAME/gen).  Here is the rest, which is the same for every game: the file, the log of all that happens, the
 * clock, and the check that a log leads to the world it is kept with.
 *
 *     slop_run *r = slop_open(&trial_game, "mine.sqlite", "somebody", "person", error, sizeof error);
 *     in every tick:
 *         slop_send(r, TRIAL_LEFT, 0, 0, 0);       if somebody has done something
 *         slop_tick(r);
 *         show slop_world(r)
 *     slop_close(r);
 *
 * A tick is played in three steps.  What has been sent goes to the rows that listen, one event after the other, and
 * with it all that the game tells itself because of it.  Then the clock ticks, which is an event like the others but
 * for the log, where it is not written down.  After each of these the rules look at the rows that have met.  When all of
 * that is done the file has it: the world as it is now, and a line in the log for everything that led there.
 *
 * The file can be changed while the game runs, by whoever has it open: the rows of the world, what can be tuned, and the
 * boxes.  Before a tick the game looks at what the file has that it has not written itself, takes that for its world,
 * and writes a line into the log for each change, with what was there before.  While somebody else is writing, the
 * world waits (slop_waiting).
 *
 * A game counts things of its log: how often something was sent, how often a row got to a state, how often the game
 * was gone back to.  Its file says what they come to, in the view `tally`, and so does the game: as far as it has
 * been played (slop_counted), as far as it is shown to whoever goes through it again (slop_view_counted), and of
 * several files together (slop_tally).
 *
 * A game can add to some of what can be tuned, or take from it, because of what its log says: how hard it is then
 * follows from how it has gone.  Once in so many ticks, before the tick is played, it asks the log what is to be added
 * to each of these, and where that is not what it adds, the log gets a line.  It asks the log as far as it has been
 * played by then and no further, so the same log gives the same answers whenever it is asked again.  What somebody
 * tunes is theirs all the while: the game goes by that and what it adds, together.
 *
 * So the file is the saved game, and it can always be played again from its log (slop_check): from what was sent and
 * what was changed, which is all that comes from outside.  The numbers are whole numbers of 64 bits, here as in SQLite,
 * and a game does the same with them on every machine.
 *
 * And so a game can be gone through again (slop_view): to any of its ticks and to any line of its log, with the world
 * as it was then, forwards and backwards, also while it is still being played.  From any of its ticks it can be played
 * on in a file of its own (slop_view_from_here), which is going back and trying again.
 *
 * Plain C99, and SQLite 3.25 or later.
 */
#ifndef SLOP_H
#define SLOP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct sqlite3 sqlite3;

/* ---- what a game is made of: games/NAME/gen/NAME.c has one of each ---- */

/* Something that is sent to a game, or that it tells itself */
typedef struct {
	int kind;                          /* which of the game's kinds */
	int64_t entity;                    /* the row that it is for, or 0: every row that listens */
	int64_t a, b;                      /* what it carries */
} slop_event;

/* Where a game puts what comes of an event */
typedef struct slop_out slop_out;
void slop_emit(slop_out *out, int kind, int64_t entity, int64_t a, int64_t b);   /* an event of its own, played after this one */
void slop_became(slop_out *out, int kind, int64_t entity);                       /* a row has got to another state */

/* Where a kind of line in the log comes from: the clock, somebody who plays, the game, a row that gets to another
 * state, a change that somebody has made to the file from outside, or the game tuning something because of its log.
 * The lines of a change are called by what was changed: "swimmer:x" for a number of a row, with what it is now and what
 * it was, "swimmer+" and "swimmer-" for a row that was put into the world or taken out of it, "tune:breath" for something
 * that was tuned.  A state that was changed is the line of that state, "swimmer.home", with who did it.  What the game
 * adds to something that can be tuned is "adjust:breath", with what it adds now and what it added before, and nobody
 * did it. */
enum { SLOP_CLOCK, SLOP_INPUT, SLOP_GAME, SLOP_STATE, SLOP_CHANGE, SLOP_DIFFICULTY };

typedef struct {
	const char *name;                  /* as the log has it: "left", "food.eaten", "swimmer:x" */
	int source;                        /* SLOP_CLOCK and so on */
	const char *says;                  /* a sentence for whoever reads along, with # for the row's number, $ for what the
	                                      line carries and % for what was there before; "" for none */
} slop_kind;

typedef struct {
	const char *key;                   /* "left", "right", "up", "down", "space", "enter", or a character */
	int kind;                          /* the input that it sends */
} slop_key;

/* A column of a table.  In a row it is an int64_t: a number, or which of the states if it has names for them. */
typedef struct {
	const char *name;
	size_t offset;                     /* in the row */
	const char *const *states;         /* NULL for a number */
	int nstates;
} slop_column;

/* A table, and where the world has its rows.  Every row begins with its id, an int64_t, which is not among the columns,
 * and the rows are in the order of their ids. */
typedef struct {
	const char *name;
	size_t row_size;
	size_t rows, count, changed;       /* in the world: a pointer to the rows, an int64_t, and a bool: not all of it is in the file */
	int ncolumns;
	const slop_column *columns;
	int x, y, state;                   /* the columns that say where a row is, and in which state: -1 if it has none */
	const char *glyphs;                /* a letter for every state, or one for all rows; a blank is not drawn */
	int64_t fixed;                     /* so many rows it has, with the ids from 1 on, and no others; 0 if rows come and go */
	int body, hit, hurt;               /* where the table of boxes has what is seen of a row, where it hits, and where it can
	                                      be hurt: the first of them, with one for each state after it; -1 if it has none */
} slop_table;

/* A box: a row of the table of boxes.  It is so many parts of a cell wide and high, and begins so many to the right of
 * and below the upper left corner of the cell that its row is in.  One that is not wide or not high is none. */
typedef struct {
	int64_t id;
	int64_t x, y, w, h;
} slop_box;

/* Two boxes have something in common: one of a row in the cell ax, ay, and one of a row in the cell bx, by.  `cell` is
 * how many parts a cell has. */
bool slop_touch(const slop_box *a, int64_t ax, int64_t ay, const slop_box *b, int64_t bx, int64_t by, int64_t cell);

typedef struct {
	const char *name;
	size_t offset;                     /* of its int64_t in the world */
} slop_tunable;

/* Something that a game counts of its log.  `asks` is a query that gives the number.  Its ?1 is how many ticks have
 * been played, and its ?2 how many lines the log has by then, of which it counts no later one: so it can be asked of
 * the log as far as any tick, and as far as any line in the middle of one.  It asks nothing but the log. */
typedef struct {
	const char *name, *says;           /* "nips", and what that counts */
	const char *asks;
} slop_count;

/* Something that can be tuned, and that the game adds to because of what its log says.  `follows` is a query that
 * gives what is to be added.  Its ?1 is how many ticks have been played, and it counts no line of the log that is of a
 * later tick: the game asks before a tick is played, when the file of a game that is played has no later line, and
 * the file of one that is played again has them all.  From ?2 on it takes what else can be tuned, as the world has it:
 * `takes` says which, in that order.  What comes of it is kept between `least` and `most`, and the game's own code goes
 * by what is tuned and this together. */
typedef struct {
	int tunable;                       /* which of the game's tunables */
	size_t adds;                       /* where the world has what is added to it: an int64_t, 0 as a game begins */
	int kind;                          /* the kind of line that the log gets when that changes */
	int64_t least, most;
	const char *follows;
	int ntakes;
	const int *takes;
} slop_adjustment;
typedef struct {
	const char *name, *says;           /* "won", and a sentence */
} slop_outcome;

typedef struct {
	const char *id, *title, *says;
	int ticks_per_second;
	int width, height;                 /* of the world, in cells */
	int cell;                          /* so many parts has a cell, which is what boxes are measured in */
	const char *const *sql;            /* the tables, and the world as it begins: statements, and NULL after the last */
	const char *machines;              /* a number for the machines as they are written, which changes when they do */
	int nkinds;
	const slop_kind *kinds;            /* the first is the clock */
	int nkeys;
	const slop_key *keys;
	int ntables;
	const slop_table *tables;          /* those drawn first come first */
	int boxes;                         /* which of them has the boxes: -1 if there are none */
	int ntunables;
	const slop_tunable *tunables;
	int ncounts;
	const slop_count *counts;          /* what the game counts of its log, in the order in which a file says it */
	int looks;                         /* so many ticks from one look at the log to the next */
	int nadjustments;
	const slop_adjustment *adjustments;        /* what the game then adds to, in this order */
	int noutcomes;
	const slop_outcome *outcomes;
	size_t world_size;                 /* a world begins with an int64_t: the tick that is being played */
	void (*apply)(void *world, const slop_event *event, slop_out *out);   /* what the rows make of an event */
	void (*rules)(void *world, slop_out *out);                             /* what rows that meet tell each other */
	const char *(*broken)(const void *world);  /* the name of something that must never be so, and is; NULL if all is well */
	int (*outcome)(const void *world);         /* 0 while the game goes on, and then which outcome, counted from 1 */
	void (*status)(const void *world, char *line, size_t size);            /* what a player wants to see at a glance */
} slop_game;

/* ---- a game that is being played ---- */

typedef struct slop_run slop_run;

/* The game in a file, which is made if it is not there.  With NULL for the path it is kept nowhere.  `actor` is who
 * plays, and `actor_kind` what that is: "person", "llm" or "program".  NULL if the file is not this game's, if its log
 * does not lead to a world, or if it cannot be opened or written; `error` then says why.
 *
 * What the file's world has that its log does not lead to was changed while no game ran.  It is taken up like any other
 * change from outside, with the first tick. */
slop_run *slop_open(const slop_game *game, const char *path, const char *actor, const char *actor_kind, char *error, size_t size);
bool slop_close(slop_run *r);                  /* false if something could not be written */

void slop_send(slop_run *r, int kind, int64_t entity, int64_t a, int64_t b);    /* an input: it is played in the next tick */
bool slop_tick(slop_run *r);                   /* false if the file could not take it; slop_error() says why */

/* Somebody else is writing to the file, and the game cannot write what it has played.  Until it can, slop_tick() plays
 * nothing more: the world waits. */
bool slop_waiting(const slop_run *r);

/* A tick in which nothing happens is not written into the file at once: at the latest with the next full second.  This
 * writes what there is, for whoever is to read the file now.  False if it could not be written. */
bool slop_save(slop_run *r);

/* What somebody does to the world in SQL, or asks of the file: one statement.  Every row that it gives goes to `row`,
 * if that is not NULL: so many columns, what they are called, and what they have as text.  A statement can read
 * everything.  It can change the rows of the world, what can be tuned, and the boxes, and nothing else: not the log,
 * and not what the tables are.  A change is in the log with the next tick, as the change of whoever plays here.
 * False if it could not be done; `error` then says why, and the game goes on all the same. */
typedef void (*slop_row)(void *context, int columns, const char *const *names, const char *const *values);
bool slop_sql(slop_run *r, const char *sql, slop_row row, void *context, char *error, size_t size);

/* The same from outside, for a file that a game may be playing in at the moment, or not: the game takes the change
 * up when it next looks, as the change of `who`, which is a "person", an "llm" or a "program". */
bool slop_sql_from_outside(const slop_game *game, const char *path, const char *who, const char *who_kind, const char *sql,
                           slop_row row, void *context, char *error, size_t size);

const slop_game *slop_game_of(const slop_run *r);
const void *slop_world(const slop_run *r);
int64_t slop_now(const slop_run *r);           /* so many ticks have been played */

/* What the log comes to as far as the game has been played: the number of the count `which`, one of the game's counts.
 * False if there is no such count, or if the log cannot be asked now. */
bool slop_counted(slop_run *r, int which, int64_t *value);
const char *slop_error(const slop_run *r);     /* "" while all is well */
sqlite3 *slop_sqlite(slop_run *r);             /* to ask the file */

/* Whoever wants to hear of every line that goes into the log, as it does */
typedef void (*slop_hear)(void *context, int64_t seq, int64_t tick, int kind, int64_t entity, int64_t a, int64_t b);
void slop_listen(slop_run *r, slop_hear hear, void *context);

/* ---- a game that is watched ---- */

typedef struct slop_view slop_view;

/* The game in a file, to be gone through and not played: its log is played again, and what is shown is the world as
 * it was after any tick, or when the game had dealt with any line.  A view only reads the file, and a game can be
 * played in it meanwhile.  It begins at the end of the log.
 *
 * `who` watches, and is a "person", an "llm" or a "program".  The file gets to know them as a viewer, if it can be
 * written; with NULL nobody is written down.  NULL if the file is not this game's, or if its log does not lead to a
 * world; `error` then says why. */
slop_view *slop_view_open(const slop_game *game, const char *path, const char *who, const char *who_kind, char *error, size_t size);
void slop_view_close(slop_view *v);

int64_t slop_view_ticks(const slop_view *v);   /* so many ticks the log has */
int64_t slop_view_lines(const slop_view *v);   /* and so many lines, which are numbered from 1 */

/* To the world as it was after a tick: 0 is the world as the game begins.  A tick before the first or after the last
 * is the first or the last. */
bool slop_view_to_tick(slop_view *v, int64_t tick);

/* To the world as it was when a line of the log was written, in the middle of a tick.  For something that was sent, and
 * for something that the game told itself, that is the world that it was then played in.  For a state that a row got
 * to, and for a change, it is the world with that in place.  False if there is no such line. */
bool slop_view_to_line(slop_view *v, int64_t seq);

const void *slop_view_world(const slop_view *v);
int64_t slop_view_tick(const slop_view *v);    /* the tick that is shown */
int64_t slop_view_line(const slop_view *v);    /* the last line that was written by then; 0 if there is none yet */
bool slop_view_whole(const slop_view *v);      /* all of the tick is shown, and not only as far as a line */
int64_t slop_view_first(const slop_view *v);   /* the lines of the tick that is shown: from this one */
int64_t slop_view_last(const slop_view *v);    /* to this one; there are none if the first is beyond the last */

/* What the log came to as far as what is shown: to the end of the tick, or to the line in the middle of it, which is
 * then the last line that is counted.  A tick that is shown in part is none that has been played.  False if there is
 * no such count, or if the log cannot be asked now. */
bool slop_view_counted(slop_view *v, int which, int64_t *value);

/* What a game has played in the file since the view last looked: true if the log has more ticks now.  What is shown
 * stays where it is. */
bool slop_view_follow(slop_view *v);

/* A line of the log */
typedef struct {
	int64_t seq, tick;
	const char *actor;                 /* who sent it or changed it; NULL for the game itself */
	int kind;
	int64_t entity, a, b;
	int64_t cause;                     /* the line that it comes of; 0 if that is not in the log */
} slop_line;
typedef void (*slop_read)(void *context, const slop_line *line);

/* The lines of the log from one to another, in their order */
void slop_view_read(slop_view *v, int64_t first, int64_t last, slop_read read, void *context);

/* The next line that came from outside after a line, or the last one before it: 0 if there is none */
int64_t slop_view_outside(const slop_view *v, int64_t seq, bool onward);

/* What somebody who watches asks of the file: one statement, which can read everything and change nothing. */
bool slop_view_sql(slop_view *v, const char *sql, slop_row row, void *context, char *error, size_t size);

const char *slop_view_error(const slop_view *v);       /* "" while the log goes on as the game writes it */

/* The game as it was after the tick that is shown, in a file of its own: the log as far as that tick, the world as it
 * was then, and those who had sent or changed something by then.  It is a saved game like any other, so it can be
 * opened and played on, which is going back and trying again.  The file that is watched stays as it is, and whoever
 * it names as the one who changes it from outside is that for the new file as well.
 *
 * The new file says where the game was gone back to: a row of its table `retry` for each time, in the order in which
 * that happened and with this time last.  A row has the tick, how many ticks had been played by then, and who went
 * back, if the view was opened by somebody who said who they are.  The file passes slop_check(), or it is not left
 * there.  False if a tick is shown in part, if there is something at `path` already, or if the file cannot be written;
 * `error` then says why. */
bool slop_view_from_here(slop_view *v, const char *path, char *error, size_t size);

/* ---- for whoever shows a game ---- */

/* The sentence for a line of the log; false if there is nothing to tell. */
bool slop_say(const slop_game *game, int kind, int64_t entity, int64_t a, int64_t b, char *line, size_t size);

/* The world in letters: width x height characters, row after row from the top, and no end of line among them. */
void slop_letters(const slop_game *game, const void *world, char *cells);

/* Its boxes over the same cells: ! where something hits, o where something can be hurt, X where both is so, and a
 * blank elsewhere.  A cell has the letter of a box that has any part of it. */
void slop_boxes(const slop_game *game, const void *world, char *cells);

int slop_kind_named(const slop_game *game, const char *name);     /* -1 if there is none */

/* ---- what the logs of several games come to ---- */

/* What each of these files counts of its log, added up: a row for everything that the game counts, in its order, with
 * what it is called, how many of the files have it, the sum over them, the least and the most that one of them has,
 * and what it says.  The files are only read.  False if one of them is not this game's, or cannot be read; `error` then
 * says which, and why. */
bool slop_tally(const slop_game *game, const char *const *paths, int n, slop_row row, void *context, char *error, size_t size);

/* ---- the proof ---- */

/* Plays the log of a file again, from the world as it begins, and holds what comes of that to the file: every line
 * that the game has written itself, what a change says was there before, and the world at the end.  0 if they are the
 * same.  1 if they are not; then `report`, if it is not NULL, gets a line that says where.  A world that was changed
 * while no game ran is such a file, until a game has opened it and taken the change up.  2 if the file can't be read,
 * or is not this game's. */
int slop_check(const slop_game *game, const char *path, FILE *report);

#ifdef __cplusplus
}
#endif

#endif
