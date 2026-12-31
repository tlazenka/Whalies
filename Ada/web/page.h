/*
 * What a page in a browser does for the desks: page.c, and web.js in the language of the browser. Only the build for the web has them.
 */
#ifndef ADA_PAGE_H
#define ADA_PAGE_H

#include <stdbool.h>
#include <stdint.h>

/* The browser has the loop. It calls `frame` 60 times in a second, as often as the log counts, whatever the screen can do, and a last time when
 * the page isn't to be seen any more: IsWindowHidden(). It doesn't come back from here. */
void page_main_loop(void (*frame)(void));

float page_fit(void);                              /* Makes the picture as large as the page. How many of its pixels are one of the page? */
void page_scrolled(float *x, float *y);            /* since the last time, in steps of a wheel, as GetMouseWheelMoveV() has them */
void page_copy(const char *text);
char *page_pasted(void);                           /* what somebody has pasted since the last time, to be freed, or NULL */

/* Files are in memory there. This puts them where the browser keeps them, from which web.js brings them the next time: at once with `now`, and
 * otherwise if there are new events, and five seconds have passed. `last` is eventlog_last(). */
void page_keep(int64_t last, bool now);

#endif
