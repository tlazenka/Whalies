/*
 * The characters that a desk needs, and the font "Xerox Star" by Saphina doesn't have: those of SQL, some that old poems are printed with,
 * and letters with accents. They are drawn here in the same dots, of which twelve are an em. type.c puts them among those of the font.
 */
#ifndef ADA_STAR_H
#define ADA_STAR_H

#include <stdbool.h>

enum { STAR_EM = 12, STAR_CAP = 8 };               /* dots: what a size is counted in, and how high a capital is */

typedef struct {
    short left, top;                               /* where its first dot is: from where the letter begins, and from the baseline up */
    short wide, high, next;                        /* and how far it is to the next letter */
    const char *dots;                              /* line by line, with a / after each: a # is a dot */
} star_letter;

/* False if it isn't here. If it is a letter with an accent, that is only the accent, and `under` is the letter. Otherwise that is 0. */
bool star_find(int codepoint, star_letter *it, int *under);

#endif
