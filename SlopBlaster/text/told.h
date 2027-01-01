/*
 * A game that is told: somebody types what is to be done, and reads what comes of it.  Every command is a tick of the
 * game, which says what there is to read in lines of its log that have the number of a text.
 *
 * What somebody types is sought among the phrases of the game, without the words that say nothing by themselves.
 */
#ifndef SLOP_TOLD_H
#define SLOP_TOLD_H

#include "slop.h"

/* What a phrase does that is no input of the game: the last command once more, a turn back, back to the beginning, a list
 * of the phrases, and the end */
enum { SLOP_AGAIN = -1, SLOP_UNDO = -2, SLOP_RESTART = -3, SLOP_HELP = -4, SLOP_QUIT = -5 };

typedef struct {
	int kind;                          /* the input that it sends, or one of these */
	int64_t entity;                    /* the row that it is for, or 0 */
	const char *typed;                 /* all that can be typed for it, with commas between: "take toy, get toy, take" */
} slop_phrase;

typedef struct {
	int starts;                        /* the input of the first turn */
	int tells, stops;                  /* the kinds of lines that have a text, and that say why a turn is not done */
	const char *(*text)(int64_t which);
	const char *(*exception)(int64_t which);
	const slop_phrase *phrases;
	int nphrases;
	const char *skipped;               /* "the, a, to": words that don't count */
	const char *unknown_word;          /* what is said of a word that no phrase has, with %s for it */
	const char *not_understood;        /* and of words that are no phrase together */
	const char *nothing_to_undo;
} slop_telling;

/* Plays it in a terminal, or by lines that come from a file, and takes the same options as slop_text() for the rest. */
int slop_told(const slop_game *game, const slop_telling *telling, int argc, char **argv);

int slop_text(const slop_game *game, int argc, char **argv);          /* text.c */

#endif
