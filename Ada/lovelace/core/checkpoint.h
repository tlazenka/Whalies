/*
 * Checkpoints of the interface. What the games and the screens look like is x-ui in the documents of the table ui, and a checkpoint is all
 * of these as they were at a time. They are kept in a repository of Fossil, a file beside the log: a checkpoint is a check-in there, and a
 * document is a file with a line for each value, so that Fossil can show what is different between two of them.
 *
 * What the programs have brought is on a branch of its own, "shipped". A document that was still like that follows its program after it is
 * restored, too: it is the one that the program brings now.
 *
 * On the connection of the log is a function checkpoint(name, id): what this document was then, or NULL if it was as it came. So this
 * restores one, whoever asks for it:
 *
 *     UPDATE ui SET document = coalesce(checkpoint('3f2a91c04d', id), shipped)
 */
#ifndef ADA_CHECKPOINT_H
#define ADA_CHECKPOINT_H

#include <stdbool.h>

#include <sqlite3.h>

#include "fossil.h"

typedef struct {
    char name[11];                                 /* the first ten digits of that of the check-in. Fossil shows as many. */
    char at[20], when[12];                         /* when it was, here: 2026-12-30 14:02; and the date alone, or if that is today the time */
    const char *comment;                           /* what is different from the one before: "backdrop #336698 (star)" */
    int parent, rail;                              /* the one that it goes on from, or -1; and the line that it is on, on a map of them */
    int differs;                                   /* so many documents are something else now */
} checkpoint;

typedef struct ui_document ui_document;            /* one of them as it is now */

typedef struct {
    sqlite3 *log;
    char path[1200];                               /* of the repository. "" if the log is in no file, and then the repository isn't either. */
    fossil repository;
    checkpoint *list;                              /* The first is the oldest. */
    int n, rails;
    int base;                                      /* what there is now goes on from this one, or -1 */
    int changed;                                   /* so many documents have been changed since, or since they came */
    char named[11];                                /* the base, if it is known: checkpoint_goes_on() */
    ui_document *now;
    int documents;
    char error[300];                               /* of what went wrong last, or "" */
} checkpoints;

/* `path` is the file of the repository, or NULL. It is made with the first checkpoint, and nothing is read before checkpoints_look(). */
void checkpoints_begin(checkpoints *c, sqlite3 *log, const char *path);
void checkpoints_end(checkpoints *c);

/* Reads what there is. `changed` says that a document may be another one than the last time. Without it, it looks whether another program has
 * saved one. True if anything is different then. */
bool checkpoints_look(checkpoints *c, bool changed);

/* Its place in the list, or -1 if it can't be saved: `error` says why. If nothing has been changed since the base, it is that one. */
int checkpoint_save(checkpoints *c);
int checkpoint_find(const checkpoints *c, const char *name);           /* or -1 */
/* What there is now goes on from that one: it has been restored, or the log says so. If nobody does, it is one with the same documents, or what
 * came last from the programs. */
void checkpoint_goes_on(checkpoints *c, const char *name);

#endif
