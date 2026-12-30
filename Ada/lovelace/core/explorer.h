/*
 * Going through the log with a finger: the JSONExplorer of Muttniks (Demos/Sources/Earthquakes) in portable C.
 *
 * Every event is an entry, and what it carries is a list of leaves under it. A finger that goes sideways over a leaf
 * scrubs through all the values that there are of its kind, and filters the log by the one it is at: a number from
 * there upward, anything else by being the same. Which leaves there are, what they are called, and how each is shown
 * is x-ui in the documents of the table ui.
 */
#ifndef ADA_EXPLORER_H
#define ADA_EXPLORER_H

#include <stdbool.h>
#include <stdint.h>

#include <sqlite3.h>

#include "ask.h"
#include "look.h"

typedef enum { CONTROL_TEXT, CONTROL_SLIDER, CONTROL_STEPPER, CONTROL_PICKER, CONTROL_SEGMENTED, CONTROL_TOGGLE, CONTROL_GROUP, CONTROL_HIDDEN } control;

enum { LEAVES = 32, OPTIONS = 6, SCRUB_STEP = 28 };        /* points that a finger goes from one value to the next */

/* Where one of the `properties` of a schema stands among them, as SQL: at x-ui.order, or else where it is in the document,
 * counted from 1. `row` is a row of json_each(). */
#define PLACE_OF(row) "coalesce(json_extract(" row ".value, '$.\"x-ui\".order'), row_number() OVER (ORDER BY " row ".id))"

/* A place in an event: a column, or something that is in its properties */
typedef struct {
    char path[96];                                 /* $.event, $.properties.damage */
    char sql[160];                                 /* event, json_extract(properties, '$.damage') */
    char label[64], unit[24], format[12];
    control control;
    bool number;                                   /* a filter by it is from its value upward */
    char marker[16];                               /* Popular, Trending, Frequent, New: how it has been filtered by */
} place;

typedef struct {
    place place;
    int depth;
    cell_type type;
    double value;
    char *raw;                                     /* the value as it is in the file */
    char shown[200];                               /* and as the interface shows it */
    double least, most;                            /* of all that there are, for a slider */
    int options, chosen;                           /* for a segmented control */
    char option[OPTIONS][28];
} leaf;

typedef struct {
    int64_t id, session, tick;
    double at;                                     /* seconds since 1970, UTC */
    char game[48];
    char *title, *subtitle, *caption;              /* NULL until somebody looks at it */
    leaf *leaves;
    int n;
} entry;

enum { WHERE = 2400 };                             /* so long can what is after it be: a stream can go on from many others */
typedef struct {
    place place;
    char *raw, shown[120];
    cell_type type;
    char where[WHERE];                             /* as SQL */
    char description[300];                         /* damage ≥ 12 */
    int64_t stream;                                /* it is all of the stream that has got to this session, or else 0 */
} filter;

typedef struct { char sql[160]; double least, most; } range;
typedef struct { char path[96], marker[16]; } mark;

typedef struct {
    entry *list;
    int n;
    int64_t all;                                   /* the events that there are, with the filter */
    bool filtered;
    filter filter;
    bool all_of_it;                                /* the leaves have what is hidden, too: for the Builder */
    bool made_up;                                  /* the one entry is not in the log, but in the table temp.made_up */
    bool in_time;                                  /* the latest event is the first, whatever order the document has */

    bool scrubbing;                                /* through the values of this place, which are in order */
    place scrubbed;
    char **values;
    double *numbers;
    cell_type *types;
    int count, start, at;                          /* at is -1 until the finger has moved */

    /* What has been asked about places already, each time of every event that there is: until the list is another one */
    range ranges[LEAVES * 2];
    int range_n;
    mark *marks;
    int mark_n;
    bool marks_known;
} explorer;

void explorer_load(explorer *e, sqlite3 *db, const look *l);           /* the entries, with the filter that there is */
void explorer_one(explorer *e, int64_t id, const char *game);          /* just this one */
void explorer_free(explorer *e);

/* What is in an entry, which is read when it is asked for the first time. The texts of its row alone take less. */
void explorer_row(explorer *e, sqlite3 *db, const look *l, int index);
void explorer_leaves(explorer *e, sqlite3 *db, const look *l, int index);

/* A finger goes down on a leaf, has gone so many values to the right since, and is lifted. It begins at the value that
 * it is on, or with `on` at the one that the filter has, if that is for the same place. The second is true if that has
 * changed the filter, and the third if any of it has. */
bool explorer_scrub(explorer *e, sqlite3 *db, const leaf *l, bool on);
bool explorer_scrub_to(explorer *e, sqlite3 *db, const look *l, int steps);
bool explorer_scrub_end(explorer *e);

const char *control_name(control c);               /* as the documents have it */

void explorer_filter(explorer *e, sqlite3 *db, const look *l, const place *p, cell_type type, const char *raw);
/* By a stream: a session, and what was before it in those that it goes on from. Whoever knows these says it as SQL. */
void explorer_filter_stream(explorer *e, sqlite3 *db, const look *l, int64_t session, const char *where);
void explorer_clear(explorer *e, sqlite3 *db, const look *l);
char *explorer_sql(const explorer *e);             /* the question that the filter is, to be asked. The caller's to free. */
char *explorer_summary(const explorer *e);         /* and one that has a row for each kind of event, with how many of them there are */

/* The other way to a filter: first a place, and then one of its values. */
typedef struct {
    place place;
    cell_type type;                                /* of a value: its `raw` */
    char *raw, shown[120];
    int64_t events;                                /* so many of them have it */
} token;
int explorer_places(explorer *e, sqlite3 *db, const look *l, token *out, int cap);
int explorer_values(const explorer *e, sqlite3 *db, const place *p, token *out, int cap);
void tokens_free(token *list, int n);

#endif
