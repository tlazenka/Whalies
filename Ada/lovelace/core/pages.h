/*
 * Fossil itself, as pages in a browser. To write and to read a repository takes no Fossil (fossil.h). But if it is there, as a program of its
 * own, it shows one: which check-in goes on from which, and what is different between two of them, line by line.
 *
 * It serves this computer alone, and whoever looks at its pages can only read them. It ends with whoever has opened it, whatever that ends by.
 * On an iPhone no app can start another program, so there it is never there.
 */
#ifndef ADA_PAGES_H
#define ADA_PAGES_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    char program[1200];                            /* where it is, or "" */
    int line, process;                             /* to whatever watches over it, and Fossil itself. While it doesn't run: -1, 0 */
    int port;                                      /* at which it serves, or 0 */
    char said[400];                                /* by it, of late */
} pages;

/* The program is where FOSSIL in the environment says, or in `folder`, as with an app that has brought it, or it is installed. */
void pages_begin(pages *p, const char *folder);
bool pages_open(pages *p, const char *repository);     /* False if it can't be started. That it serves pages takes a moment longer: `port` */
bool pages_look(pages *p);                         /* What there is new of it. False if it doesn't run any more: `said` may have the reason. */
void pages_update(pages *p);                       /* Something has been added to the repository. */
void pages_close(pages *p);

#endif
