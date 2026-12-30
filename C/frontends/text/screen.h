/*
 * A terminal as a grid of cells, of which only what has changed is sent.
 */
#ifndef WHALEY_SCREEN_H
#define WHALEY_SCREEN_H

#include <stdio.h>

/* A colour is 0xRRGGBB, or this: whatever the terminal has */
#define SCREEN_OWN 0xFF000000u

enum { SCREEN_PLAIN, SCREEN_16, SCREEN_256, SCREEN_ALL };                        /* how many colours the terminal has */
enum { SCREEN_HALVES, SCREEN_QUARTERS, SCREEN_SIXTHS };                          /* how a character is divided into pixels */

void screen_size(int cols, int rows);                                    /* empty, and nothing of it is on the terminal */
void screen_clear(void);
void screen_put(int col, int row, unsigned ch, unsigned ink, unsigned paper);    /* a character of Unicode; beside the grid nothing happens */
void screen_write(int col, int row, unsigned ch, unsigned ink);          /* over a picture: on the colour that is there */
int screen_text(int col, int row, int width, const char *text, unsigned ink);    /* UTF-8, cut off at `width`; how many columns it took */

/* A picture, r, g, b for each pixel: `cols` x `rows` characters from (col, row) on, with 1 x 2, 2 x 2 or 2 x 3 pixels in each.  A
 * character has two colours, so where there are more pixels than that it gets the two that come closest to them. */
void screen_picture(int col, int row, int cols, int rows, int division, const unsigned char *rgb);

size_t screen_show(int terminal, int colors);                            /* sends what has changed: so many bytes */
void screen_print(FILE *f, int colors);                                  /* all of it, line by line */
const char *screen_line(int row);                                        /* one line as UTF-8, without colours. It is good until the next call. */

#endif
