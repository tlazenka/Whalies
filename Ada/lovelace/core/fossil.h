/*
 * A repository of Fossil (https://fossil-scm.org): files, and check-ins of them, each with the one that it goes on from. It is one file of
 * SQLite, and what is in it is documented: www/fileformat.wiki in Fossil's own repository. So it takes no Fossil to write one, or to read it.
 *
 * What lasts are the artifacts: the contents of the files, and a text for each check-in. All the rest Fossil works out from them, and that
 * is left to it. Whenever something is added here, the repository is marked as one whose other tables are out of date. Then Fossil asks for
 * "fossil rebuild", and after that it has everything.
 */
#ifndef ADA_FOSSIL_H
#define ADA_FOSSIL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <sqlite3.h>

typedef struct {
    char *name, hash[65];                          /* of the file, and of what is in it */
    char mode;                                     /* 'x' if it is a program, 'l' for a link, or 0 */
} fossil_file;

typedef struct {
    char hash[65], at[24];                         /* its name; and when it was, in UTC: 2026-12-30T14:02:05.123 */
    char *comment, *branch;
    int parent;                                    /* the one that it goes on from, or -1 */
    fossil_file *files;                            /* all that there are, in the order of their names */
    int n;
} fossil_checkin;

typedef struct {
    sqlite3 *db;                                   /* NULL if it isn't open */
    fossil_checkin *list;                          /* the oldest first, and none before the one that it goes on from */
    int n;
    int64_t version;                               /* SQLite's, which is another one when another program has written */
    int64_t received;                              /* what is added just now has this number there */
    char error[240];                               /* of what went wrong last */
} fossil;

/* `path` is the file, or NULL for a repository in memory. With `make` it is made if it isn't there. False if it can't be opened, or if it is
 * a file of something else. */
bool fossil_open(fossil *f, const char *path, bool make);
void fossil_close(fossil *f);
bool fossil_look(fossil *f);                       /* True if another program has added something. Then it is read anew. */
void fossil_for_readers(fossil *f);                /* Whoever is at pages of Fossil without a name can read. Only if it is one that was made here. */

/* What has that name, with a 0 after it, for the caller to free. NULL if it isn't there, or damaged. */
char *fossil_content(fossil *f, const char *hash, size_t *size);
const fossil_file *fossil_has(const fossil_checkin *c, const char *name);      /* or NULL */

/* What is added between these two is there as a whole, or not at all. fossil_end() returns whether it is. */
bool fossil_begin(fossil *f);
bool fossil_end(fossil *f, bool good);
bool fossil_add(fossil *f, const char *content, size_t size, char hash[65]);
/* A check-in begins as one that is all 0, gets its files, whose contents have been added, and takes its place in the list, which is the
 * last. `branch` is the name of one that begins with it, or NULL if it goes on with that of its parent. Returns that place, or -1. Either way
 * the files are the list's then, or gone. */
void fossil_put(fossil_checkin *c, const char *name, const char *hash, char mode);      /* NULL for the hash takes the file out */
void fossil_drop(fossil_checkin *c);               /* if it doesn't come to that */
int fossil_check_in(fossil *f, fossil_checkin *c, int parent, const char *branch, const char *comment);

#endif
