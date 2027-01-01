/*
 * The Builder: the interface, changed by choosing a part of it instead of writing UPDATE.
 *
 * What things look like is x-ui in the documents of the table ui. The Builder has them as scenes: the two screens that
 * go through the log, and for each game its look, its events as the Explorer shows them, and its cards of Scrubapped.
 * A scene has parts, and the part that is chosen has attributes. Which these are, and how each is changed, is x-ui as
 * well, in the document 'x-ui' (schemas/x-ui.schema.json).
 *
 * A game can also have sizes in its document that it is played by, as "x-world": how large a thing is, and where it is
 * met. They are a scene as well, whose parts are these things.
 *
 * What is only tried is seen like what is so, and is not in the file: a view temp.ui has the document that would come
 * of it. What is kept is one UPDATE, the same that somebody could ask of the Engine, and it can be undone.
 */
#ifndef ADA_BUILDER_H
#define ADA_BUILDER_H

#include <stdbool.h>
#include <stdint.h>

#include <sqlite3.h>

#include "explorer.h"
#include "look.h"
#include "words.h"
#include "wrapped.h"

typedef enum { SCENE_SCREEN, SCENE_LOOK, SCENE_WORLD, SCENE_EVENT, SCENE_CARD } scene_kind;

typedef struct {
    scene_kind kind;
    char document[48];                             /* the row of ui that it is in */
    char key[64];                                  /* the screen's id, the event, or the number of the card */
    char title[120];
    bool changed;                                  /* it is not as it came */
} scene;

typedef struct {
    char kind[16];                                 /* which of the $defs of 'x-ui' it is; "" if nothing is chosen */
    char key[96];                                  /* of a field, its path in an event, as explorer.h has it */
    char document[48];
    char node[240], shipped[240];                  /* its path in the document, and in the one that came: "" if it isn't there */
    char name[120], type[24];                      /* the type of a field, as its schema has it, or which thing it is */
    bool moved;                                    /* a field that isn't where it came */
} part;

enum { ATTRIBUTES = 40, CHOICES = 12, UNDONE = 64 };

typedef struct {
    char key[64], path[340], shipped_path[340];
    char label[80], help[240], format[16];         /* format: color, pattern, lettering, control, template, sql, or option */
    control control;
    bool whole;                                    /* it is an integer */
    bool optional;                                 /* its first choice is to leave it out */
    double least, most, step;
    char *value, *was;                             /* as it is, and as it came: NULL if there is none */
    bool changed;
    int choices, chosen;                           /* chosen is -1 if it is none of them */
    char choice[CHOICES][24], says[CHOICES][32];   /* as the document has it, and as it is shown */
} attribute;

/* A change that has been kept, and where it was made. If it was a checkpoint that was restored, that is about all documents: `document` is ""
 * then, and `before` and `after` are JSON, with those that it has changed by their ids. */
typedef struct {
    char document[48];
    char *before, *after, *sql;
    scene scene;
    char kind[16], key[96], attribute[64];         /* what was chosen there */
    bool list;                                     /* it was a card that has come or gone */
    char from[11], to[11];                         /* the checkpoints that the interface goes on from before it, and after it */
} step;

typedef struct {
    scene *scenes;
    int n, scene;                                  /* scene is -1 before there is one */
    part part;
    attribute attributes[ATTRIBUTES];
    int count, attribute;
    char *json;                                    /* what the document says about the part, in lines; or NULL */

    /* What the scene is shown with: an event, the last of its kind or one that is made up; the last few; or a card */
    explorer sample;
    wrap card;
    bool card_shows;
    char card_says[300];

    bool trying;
    char *expression;                              /* json_set(document, ...), as it is tried, */
    char *tried;                                   /* and the statement that it would be */
    const char *sql;                               /* the last one that has been one, and has not been undone; or NULL */
    char error[300];
    step steps[UNDONE];
    int done, known;                               /* so many of the steps are done, and can be undone */
} builder;

void builder_free(builder *b, sqlite3 *db);

/* The scenes, and what is chosen, anew: after the documents have changed. The same as before stays chosen if it is
 * still there. */
void builder_load(builder *b, sqlite3 *db, const look *l);
int builder_find(const builder *b, scene_kind kind, const char *document, const char *key);          /* -1 if there is none */
/* With the event of that number, or with 0 the last of its kind */
void builder_show(builder *b, sqlite3 *db, const look *l, int which, int64_t event);

/* A part of the scene: "field" with its path, "thing" with its name, or "" for what the scene is itself. With an attribute, that one. */
void builder_choose(builder *b, sqlite3 *db, const char *kind, const char *key, const char *attribute);
const attribute *builder_attribute(const builder *b);          /* the one that is chosen, or NULL */
const attribute *builder_has(const builder *b, const char *key);
bool builder_changed(const builder *b);            /* the part is not as it came */
bool builder_colour(const char *written, char colour[8]);      /* f5c6d6 is #F5C6D6, and #abc is #AABBCC. False if it is none. */

/* As if the attribute that is chosen were this. NULL or "" leaves it out. Look at everything anew afterwards, and after
 * every one of the following that returns true: then a document has changed. */
void builder_try(builder *b, sqlite3 *db, const char *value);
void builder_stop(builder *b, sqlite3 *db);        /* no, as it was */
bool builder_keep(builder *b, sqlite3 *db);        /* yes */

bool builder_put_back(builder *b, sqlite3 *db, const char *attribute); /* as it came: that one, or with NULL all of the part */
bool builder_move(builder *b, sqlite3 *db, const char *before);        /* a field, to before that one, or with NULL to the end */
bool builder_add_card(builder *b, sqlite3 *db, const char *document, const char *title, const char *sql);     /* NULL for both: how many events there are of each kind */
bool builder_drop_card(builder *b, sqlite3 *db);
bool builder_put_all_back(builder *b, sqlite3 *db, const char *document);      /* all that there is in it */
bool builder_restore(builder *b, sqlite3 *db, const char *from, const char *to);       /* all documents as they were in the checkpoint `to`: checkpoint.h */
const step *builder_undo(builder *b, sqlite3 *db);             /* what it was, or NULL */
const step *builder_redo(builder *b, sqlite3 *db);

/* What can be filled in at the cursor of a text: the names of what the event carries, or of the columns of the card's SQL */
void builder_suggest(const builder *b, sqlite3 *db, const char *text, int cursor, suggestions *out);

#endif
