/*
 * What the ? in a header tells about its window: what is in it, what its commands do, and which keys do the same. These are the words, for
 * both desks. A front end knows which topic a window has, and what of all this there is at the desk that somebody is at.
 */
#ifndef ADA_HELP_H
#define ADA_HELP_H

#include <stdbool.h>
#include <stddef.h>

#include "local.h"

/* In the order in which the contents have them */
typedef enum {
    HELP_CONTENTS,
    HELP_DESKTOP, HELP_HUNG, HELP_LOGON, HELP_WINDOWS, HELP_KEYBOARD, HELP_UNDO, HELP_HELP,
    HELP_NOTES, HELP_NOTE, HELP_SQL, HELP_ENGINE, HELP_POSTGRES, HELP_TABLES, HELP_RESULT, HELP_ROW, HELP_PAINTING, HELP_TUNE, HELP_QUOTATION,
    HELP_PLAYED, HELP_RIDE, HELP_EXPLORER, HELP_STREAM, HELP_GAME, HELP_EVENT, HELP_FILTER, HELP_SCRUBAPPED,
    HELP_SCENES, HELP_SCENE, HELP_PART, HELP_CHECKPOINTS,
    HELP_SHELF, HELP_EXAMPLES, HELP_TEXT,
    HELP_SHEET, HELP_LINE, HELP_READERS,
    HELP_MUSIC,
    HELP_SCRIPT,
    HELP_TOPICS
} help_topic;

/* Some of the commands are only there at one of the desks, if the Explorer shows its events as pages, or if there is Fossil. On a phone nobody
 * leaves. */
typedef enum { ALWAYS, WITH_POSTGRES, WITH_SCRUBAPPED, WITH_ENGINE, WITH_BUILDER, WITH_PAGES, WITH_FOSSIL, WITH_USERS, WITH_LEAVE, WITHOUT_LEAVE } help_where;

/* A command, by the name that it has in its header, or a key that has none; and what that does */
typedef struct { local_phrase command, key, does; help_where where; } help_line;

enum { HELP_LINES = 16, HELP_NEAR = 6 };
typedef struct {
    local_phrase group;                            /* if it is the first of one in the contents, that one's name */
    local_phrase name, title;                      /* what it is called there, and above its page, if that is something else */
    local_phrase is;
    help_line lines[HELP_LINES];                   /* until one has nothing that it does */
    help_topic near[HELP_NEAR];                    /* the topics that have to do with it, until HELP_CONTENTS */
} help_page;

const help_page *help_about(help_topic which);

/* In some words there is a %s, for whoever teaches here. Returns `to`. */
const char *help_words(const char *words, const char *teacher, char *to, size_t size);

/* For tests: whether it has this command of a header, with the key that is beside it there, or NULL */
bool help_tells(help_topic which, const char *command, const char *key, const char *teacher);

#endif
