/*
 * What the interface looks like, as the table ui has it: the games' colours, and the screens that their events are
 * shown on. All of it is x-ui in JSON Schemas (schemas/), read with SQLite's own JSON functions, so somebody who
 * changes a document with UPDATE changes the interface, and nothing here parses JSON.
 */
#ifndef ADA_LOOK_H
#define ADA_LOOK_H

#include <stdbool.h>
#include <stdint.h>

#include <sqlite3.h>

typedef enum { PATTERN_PLAIN, PATTERN_WEAVE, PATTERN_SALT, PATTERN_SNOW, PATTERN_RAIN, PATTERN_DAMASK, PATTERN_ROAD, PATTERN_TURF,
               PATTERN_TILES, PATTERN_TUFTS, PATTERN_STIPPLE, PATTERNS } pattern;
typedef enum { LETTERS_ROMAN, LETTERS_GLYPHIC, LETTERS_BRUSH, LETTERS_POSTER, LETTERS_REGENCY, LETTERS_HIGHWAY, LETTERS_STADIUM, LETTERS_SANS, LETTERINGS } lettering;
/* What everything is on: cards of paper that are laced to each other, the windows of a desk that has icons, too, as on a Xerox Star, or
 * windows whose names are on tabs, as in BeOS */
typedef enum { SURFACE_CARDS, SURFACE_WINDOWS, SURFACE_TABS, SURFACES } surface;

typedef struct { uint8_t r, g, b; } tint;

typedef struct {
    char game[48], title[160];
    tint backdrop, paper, ink, faint, accent;      /* faint is for lines and what is only hinted at, not for text */
    tint thread;                                   /* what the pattern is woven with, */
    bool threaded;                                 /* if the theme says so. Otherwise it is a little lighter than the backdrop, or darker. */
    pattern pattern;
    lettering lettering;
    surface surface;
    tint tab;                                      /* that of the window in front, where windows have tabs */
} theme;

typedef enum { AS_LIST, AS_PAGES, AS_STREAM } presentation;

typedef struct {
    char id[32], title[48], help[160], empty[200];
    presentation presentation;
    int limit;
    /* SQL */
    char *order, *row_title, *row_subtitle, *row_caption, *markers, *suggestions, *items;
} screen_look;

enum { THEMES = 24 };

typedef struct {
    theme themes[THEMES];                          /* Ada's own is the first */
    int n;
    screen_look explorer, scrubapped;
    int64_t seen;                                  /* the state of the file that this was read from: goes up with changes from outside */
} look;

void look_load(look *l, sqlite3 *db);
void look_free(look *l);
bool look_is_old(const look *l, sqlite3 *db);      /* somebody else has changed the file since */

const theme *look_of(const look *l, const char *game);         /* Ada's own if there is none for that game */
bool look_knows(const look *l, const char *game);
theme look_between(const theme *a, const theme *b, double much_of_b);

double contrast(tint a, tint b);                   /* 1 to 21, as WCAG has it */
tint blend(tint a, tint b, double much_of_b);

/* What stands at a path of a value, for documents that are read by others here: a string, or lines of one joined, as
 * long statements are lists of their lines in the documents. The caller's to free; NULL if there is nothing. */
#define TEXT_AT(json, path) \
    "CASE json_type(" json ", " path ") WHEN 'array' THEN (SELECT group_concat(line.value, char(10)) FROM json_each(" json ", " path ") AS line) " \
    "ELSE json_extract(" json ", " path ") END"
char *json_text(sqlite3 *db, const char *json, const char *path);

#endif
