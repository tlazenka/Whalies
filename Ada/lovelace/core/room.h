/*
 * A reading room: a table with a sheet from the printer on it, and several who put it right at the same time. Each of them has a window of
 * their own, and that is a program of its own. All that these have in common is one file of SQLite.
 *
 * Nobody waits for anybody. Whoever writes a line says which version of it they have seen. If it is still that one, the line changes, and
 * it gets the next number. If it isn't, nothing changes, and settle() says how to go on: as long as only one of the two has changed
 * anything, there is one line that both can live with. If both have, nobody but a reader can know, and both can stay.
 */
#ifndef ADA_ROOM_H
#define ADA_ROOM_H

#include <stdbool.h>
#include <stdint.h>

#include <sqlite3.h>

/* A text line by line: how it is in the book, and how the printer has set it */
typedef struct {
    char title[160], who[24];
    int sheets;                                    /* there are so many. Then the first comes again. */
    struct { char *book, *printer; int part, indent; } *lines;
    int n;
} room_text;
typedef bool (*room_sets)(sqlite3 *shelf, int which, room_text *text);     /* from 0 on. `text` is empty. False if there is none. */
void room_text_free(room_text *t);

/* What becomes of a line that two have had in their hands. It is the rule of POTSLOP/COUNTEE-CULLEN.md, where Idris has looked at it. */
typedef enum { SETTLED_MINE, SETTLED_YOURS, SETTLED_BOTH } settled;
settled settle(const char *was, const char *mine, const char *yours);

enum { ROOM_CHAIRS = 6, ROOM_LINE = 240 };
typedef struct {
    char *text;                                    /* what it says now */
    int version;                                   /* 1 is the printer's */
    char by[32];                                   /* who has written it: a reader, or "" for the printer */
    char *beside, beside_by[32];                   /* another version of it that stays as well, or NULL */
} room_line;
typedef struct {
    char name[32];                                 /* of whoever sits there: "Reader 1", if they haven't said another one */
    bool taken;
    int line;                                      /* the one that they are at, or 0 */
} room_chair;

typedef struct {
    sqlite3 *db, *shelf;
    room_sets sets;
    room_text text;                                /* of the sheet that is on the table, */
    int64_t sheet;                                 /* which is so manieth since the room is there */
    room_line *lines;
    room_chair chairs[ROOM_CHAIRS];
    int chair;                                     /* mine, or -1 if all are taken */
    int line;                                      /* that I am at, from 1, or 0 */
    int left;                                      /* so many lines aren't as in the book yet */
    struct { int64_t id; int line; char by[32]; } last;    /* what somebody else has written last */
    struct { int line, version; char *was, *mine, *yours, by[32]; } clash;         /* two have changed that line. 0 if there is none. */
    bool shared;                                   /* somebody else can come in: it is a file */
    uint32_t serial;                               /* goes up when something is another than before */

    char name[32];                                 /* mine, or "" for the chair's */
    int64_t token;                                 /* with which I know that the chair is still mine */
    int64_t version;                               /* SQLite's, which is another one when somebody else has written */
    double looked, breathed;
} room;

/* `path` is the file, or NULL for a room that nobody else finds. `name` is "" for whoever sits at the screen. */
bool room_enter(room *r, const char *path, sqlite3 *shelf, room_sets sets, const char *name);
void room_leave(room *r);
/* As often as there are frames. `seconds` is any clock that goes on. True if something is another than before. */
bool room_look(room *r, double seconds);
void room_go(room *r, int line);                   /* where I am, which the others see */

typedef enum {
    ROOM_WRITTEN,                                  /* it is the next version */
    ROOM_SAME,                                     /* that is what somebody else has made of it in the meantime, */
    ROOM_THEIRS,                                   /* or they have changed it, and I haven't: so it is theirs */
    ROOM_BOTH,                                     /* both have. It is in `clash`, and nothing is written. */
    ROOM_NO                                        /* it can't be written just now */
} room_came;
/* `was` is what the line said when I had version `seen` of it before me. */
room_came room_write(room *r, int line, int seen, const char *was, const char *mine);
/* What becomes of the clash: SETTLED_MINE writes mine over it, now that I have seen theirs. */
room_came room_settle(room *r, settled how);

/* When all of it is as in the book, the next sheet can be put on the table. If two do that, it is there once. */
bool room_next(room *r);

/* Somebody who reads along if he is asked to: the teacher. He takes a chair like everybody else, and goes by the same rule. He finds one
 * mistake at a time, likes to look where somebody else is just writing, and takes his time. */
typedef struct {
    room at;
    int64_t sheet;
    int line, seen;
    char *was;
    double ready;                                  /* when he is done with what he is doing */
} guest;
bool guest_sits(guest *g, const room *r, const char *path, const char *name);
void guest_reads(guest *g, double seconds);
void guest_goes(guest *g);

#endif
