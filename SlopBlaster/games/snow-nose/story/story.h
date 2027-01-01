/*
 * Snow Nose, told: a turn of the game.
 *
 * The world is the tables of the game (SnowNose.scala).  For each command, the story is run on Ada's machine.  It is a
 * program in Ada, snow_nose.adb, or another one in its place.  What it asks is answered from the tables, and the orders
 * that it gives are carried out by the rules of the kit (../rules), from where he stands to where he stands again.  That
 * goes back into the tables.
 *
 *     char wrong[500];
 *     slop_game game;
 *     if (!snow_nose_told(&game, NULL, wrong, sizeof wrong)) ...
 *     slop_run *r = slop_open(&game, "mine.sqlite", ...);
 *     slop_send(r, SNOW_NOSE_START, 0, 0, 0), slop_tick(r);              a turn, and then one for each command
 *     snow_nose_text(a)                                                  for each line SNOW_NOSE_TELLS that came into the log
 */
#ifndef SNOW_NOSE_STORY_H
#define SNOW_NOSE_STORY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "snow_nose.h"

/* The game with a story, which is a program in Ada: NULL is the one that is built in.  The file of a game knows its
 * story, and is not played on with another one.  False if something is wrong with the program; `wrong` then says what,
 * and where.  There is one story at a time, and the last one counts. */
bool snow_nose_told(slop_game *game, const char *ada, char *wrong, size_t size);

/* The text with this number, in the language of whoever plays; NULL if there is none. */
const char *snow_nose_text(int64_t which);

/* The cards of the story that is told, one in a line, with the Ada that they are for beside them */
const char *snow_nose_cards(void);

/* The package that a story has, as its specification in Ada, without remarks: story.ads has the same with them. */
void snow_nose_package(FILE *to);

/* What the exception is called that SNOW_NOSE_STOPS has */
const char *snow_nose_exception(int64_t which);

#endif
