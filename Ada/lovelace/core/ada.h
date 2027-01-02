/*
 * Ada Lovelace teaches SQL: the game without its picture and its sound.
 *
 * It looks at an event log (log/eventlog.h) and writes to it what is done here. Alone, that is all there is in the
 * log. In a suite of games the log has the others as well. On the desktop are five things: her Notes, the Engine, which takes
 * any question, the Explorer, Scrubapped, and the Builder, which changes what all of it looks like. If the game that she comes with has a language
 * for scripts, there is a page for that as well. Somebody else who teaches here has the first two, a shelf, and a room where several can read.
 * A front end draws what is in `ada` and calls the functions below.
 */
#ifndef ADA_ADA_H
#define ADA_ADA_H

#include <stdbool.h>
#include <stdint.h>

#include "ask.h"
#include "builder.h"
#include "checkpoint.h"
#include "course.h"
#include "editor.h"
#include "eventlog.h"
#include "explorer.h"
#include "help.h"
#include "look.h"
#include "pages.h"
#include "postgres.h"
#include "reader.h"
#include "room.h"
#include "store.h"
#include "tunes.h"
#include "words.h"
#include "wrapped.h"

typedef enum { SCREEN_DESKTOP, SCREEN_NOTES, SCREEN_ENGINE, SCREEN_EXPLORER, SCREEN_SCRUBAPPED, SCREEN_BUILDER, SCREEN_SHELF, SCREEN_ROOM, SCREEN_MUSIC,
               SCREEN_SCRIPT, SCREEN_GAME, SCREEN_LOGON, SCREENS } screen;

/* Whose course it is. Ada's is about the log. Somebody else can teach here as well, and bring what he asks about: a shelf, for one. At a desk
 * where nobody teaches there are no Notes, and nothing that is done there is written: a game that somebody plays has a session of its own. */
typedef struct {
    const char *game;                              /* what is done at this desk is that game in the log: "adalove" */
    const char *notes;                             /* the Notes, as JSON: see course.h. NULL if nobody teaches */
    const char *look;                              /* whose look it has, if there is no Note that says so. NULL: that of `game` */
    screen opens;                                  /* and what it opens with then */
    store_bring brings;                            /* his tables, or NULL */
    const char *const *writes;                     /* those of them that can be changed, and NULL after the last. Or NULL */
    void (*takes_away)(sqlite3 *db);               /* these, when he leaves, so that whoever is next has the log alone. NULL if there are none. */
    char *(*match)(sqlite3 *db, const char *typed);        /* what somebody looks for on the shelf, as reader_search() takes it. NULL if there is none. */
    const word_index *indexes;                     /* his indexes, so that Postgres' words for a question can stand beside it. Or NULL: postgres.h */
    const char *room;                              /* the file of his reading room, which is beside the log. Or NULL: room.h */
    room_sets sets;                                /* and what lies on the table there */
    const char *name;                              /* what he is called there, if he reads along */
    const tune *const *tunes;                      /* his music, which can be asked as well, with NULL after the last. Or NULL: tunes.h */
} teacher;

/* A language in which somebody writes what happens in the game. What it means only the game knows: here are its words. */
typedef struct {
    const char *const *examples;                   /* scripts, and NULL after the last. The first is there at the beginning. */
    const char *const *usual;                      /* words that may come next, the likeliest first, and NULL after the last */
    words_reader words;                            /* what a text is made of */
} script_language;

/* What has become of a script that somebody has run. WRONG: it can't run. RAISED: something has gone wrong while it did, and that was its end. */
typedef enum { SCRIPT_NONE, SCRIPT_WRONG, SCRIPT_RUNS, SCRIPT_DONE, SCRIPT_STOPPED, SCRIPT_RAISED } script_state;
typedef struct {
    script_state state;
    char name[64];                                 /* as it calls itself */
    int64_t session, ticks;                        /* that of the game in the log, or 0 if there is none, and how long it has lasted */
    int line, at, n;                               /* where something is wrong: in which line, from 1 on, or 0 if it is in none; and which bytes of the text */
    char error[400];                               /* and what */
} script_status;

/* A question, and what came of it: there is one on a Note's card, and one on the Engine's */
typedef struct {
    editor text;
    answer answer;
    bool asked;                                    /* there is an answer: to this, which may have been changed since */
    char ran[WRITTEN + 1];
    uint32_t serial;                               /* goes up with every answer */
    short owner[ASK_ROWS];                         /* the game that a row is about, in look.themes; -1 if it is about none */
    int about;                                     /* and all of it; -1 */
} asking_card;

typedef struct {
    eventlog *log;
    sqlite3 *db;
    const teacher *teacher;
    bool silent;                                   /* somebody plays this again: nothing of it is written */
    int64_t tick;

    look look;
    char wears[48];                                /* the look that this desk has for now, whatever its document says, or "" */
    course course;
    theme dressed[NOTES];                          /* what each Note looks like */
    store_table store[STORE];                      /* the tables that a game has brought */
    int stored;
    explorer explorer;
    wrapped wrapped;

    screen screen;
    bool music;                                    /* it is on */
    bool keys;                                     /* keys come up on the screen where something is to be written */

    int note, card;                                /* -1 is the list of the Notes; card 0 is what Ada says, 1 the first question */
    asked question;
    int tries, hints;
    bool right;                                    /* it has been answered since it was opened */
    char says[600];                                /* what she says to the last answer */
    uint32_t answered[NOTES];                      /* the questions that ever were, a bit for each */
    asking_card notes, engine;
    bool begun;                                    /* the Engine still has the statement that this desk has opened with */
    int recalled;                                  /* how far back in what has been asked before; 0 is not at all */
    suggestions next;

    const script_language *scripts;                /* NULL if there is no such page */
    editor script;                                 /* what is written there, */
    char script_ran[WRITTEN + 1];                  /* what has been run last, */
    script_status script_is;                       /* and what has become of that */

    int entry, leaf;                               /* where the keys are in the Explorer; leaf -1 is its title */
    bool viewed;                                   /* somebody has chosen how its events are shown, */
    presentation view;                             /* and this is how */
    bool choosing;                                 /* a filter from a list: first the place, then the value */
    token *tokens;
    int token_count, token;
    bool token_values;
    int page;                                      /* of Scrubapped */
    reader reader;                                 /* and at the shelf */

    room room;                                     /* the reading room, once somebody has gone there, until they leave this desk */
    editor slip;                                   /* the line that they are at, as they write it, */
    int slip_line, slip_seen;                      /* and which one that is, or 0; and the version that they have before them, */
    char *slip_was;                                /* in which it said this */
    char room_says[240];                           /* what has come of what was written last. "" if there is nothing to say */
    guest guest;                                   /* and him, if somebody has asked him to read along */

    builder builder;
    editor field;                                  /* where the text of an attribute is written, */
    bool writing;                                  /* while it is */
    int went;                                      /* so many steps back, or forward, that aren't logged yet, */
    char went_in[48];                              /* the last of them in this document */
    checkpoints checkpoints;                       /* what has been saved of all the documents. They are known once the Builder has been opened. */
    char checkpoint_says[240];                     /* what has come of what was done with one last, or "" */
    char checkpoint_told[11];                      /* the one that they go on from by the log */
    uint32_t looked;                               /* `changes`, when they were looked at */
    pages pages;                                   /* Fossil itself, which shows them in a browser, */
    bool pages_wanted;                             /* and somebody has asked for that: ada_page() */
    char address[120];
    screen built_from;                             /* where the Builder was opened, and Escape leads back to */
    bool winds;                                    /* a host may wind back what has been done */
    uint32_t changes;                              /* goes up when the interface has been read anew */
} ada;

/* Needs a session of the teacher's game in the log to write to it. A host that winds back opens the game again and does all that
 * was done, `silent`ly until it has caught up, as it is in the log already. With `horizon`, which gives the id of an
 * event, it is meanwhile as if nothing had happened after that one. */
bool ada_open(ada *a, eventlog *log, const teacher *t, int64_t (*horizon)(void), bool silent);
void ada_close(ada *a);
void ada_tick(ada *a, int64_t tick, bool silent);

void ada_show(ada *a, screen to);
void ada_play_music(ada *a, bool on);
void ada_show_keys(ada *a, bool on);
void ada_read_help(ada *a, help_topic which);      /* That is in the log, and nothing else comes of it here. */

void ada_open_note(ada *a, int note, int card);    /* note -1 for the list */
void ada_next_card(ada *a);                        /* after the last, the next Note; after the last Note, the list */
void ada_hint(ada *a);
const char *ada_hint_now(const ada *a);            /* NULL if none has been taken */
int ada_answered(const ada *a, int note);          /* so many of its questions */
bool ada_is_answered(const ada *a, int note, int card);

asking_card *ada_writing(ada *a);                  /* the one on the screen, or NULL */
editor *ada_editor(ada *a);                        /* where letters go, or NULL: there, or a text of the Builder */
void ada_run(ada *a);
bool ada_done(ada *a);                             /* what is written has been run, and nothing keeps from going on */
void ada_take(ada *a, int suggestion);
void ada_edited(ada *a);                           /* after every change of the text or the cursor */
void ada_recall(ada *a, int way);                  /* 1 to what was asked before, or run as a script, and -1 back */

/* From now on there is a page for scripts in this language. It has the one that was run there last. */
void ada_scripts(ada *a, const script_language *language);
void ada_script_ran(ada *a, const script_status *is);          /* Somebody has run what is written there: it runs now, or something is wrong with it. */
void ada_script_ended(ada *a, const script_status *is);        /* and now it has ended */

bool ada_scrub(ada *a, int entry, int leaf, bool keys);        /* a finger, or the keys, begin to go through the values */
void ada_scrub_to(ada *a, int steps);
void ada_scrub_end(ada *a, bool keys);
void ada_filter(ada *a, int entry, int leaf, bool keys);       /* by just the value that is there */
void ada_filter_stream(ada *a, int64_t session, const char *where, bool keys);        /* as explorer_filter_stream() has it */
void ada_clear(ada *a);
void ada_look_again(ada *a);                       /* Something has come into the log through what is open here. That isn't noticed by itself. */
void ada_choose(ada *a, bool open);                /* the list of places */
void ada_choose_token(ada *a, int index);
void ada_take_sql(ada *a);                         /* the question behind what is on the screen, to the Engine */
void ada_summarise(ada *a);                        /* and one that counts the events that the Explorer shows, by their kind */
presentation ada_view(const ada *a);               /* how the Explorer shows its events: as its document says, until somebody chooses */
void ada_show_as(ada *a, presentation view);
/* What is still to come: the questions that have no answer yet. The first, 0, is the next one. */
int ada_open_questions(const ada *a);
bool ada_open_question(const ada *a, int which, int *note, int *card);

void ada_search(ada *a);                           /* at the shelf, for what is written there */
bool ada_open_page(ada *a, int row);               /* where that line is from. False if there is no such page. */
/* From anywhere: this text of this book, open at a line. False if there is none. */
bool ada_open_source(ada *a, const char *book, const char *who, const char *title, int line);
void ada_found_source(ada *a, const char *book, const char *title, const char *names);        /* A search has found it, by the name that is in there. */
bool ada_turn_page(ada *a, page *it, int printing);        /* to how it was in that printing. False if there is no such one. */

/* In the reading room, whose lines count from 1 */
void ada_go_to_line(ada *a, int line);             /* and takes it as it is now. 0 is none. */
void ada_write_line(ada *a);
void ada_settle(ada *a, settled how);              /* what becomes of a line that two have changed */
void ada_next_sheet(ada *a);
bool ada_can_ask_along(const ada *a);              /* the teacher isn't there, and could be */
void ada_ask_along(ada *a, bool comes);

void ada_build(ada *a);                            /* opens the Builder on what is on the screen */
void ada_show_scene(ada *a, int which);
void ada_choose_part(ada *a, const char *kind, const char *key, const char *attribute);      /* as in builder.h */
void ada_choose_attribute(ada *a, int which);
void ada_try(ada *a, const char *value);           /* as if the attribute were that, until it is kept, or let go */
bool ada_keep(ada *a);
void ada_let_go(ada *a);
void ada_write(ada *a, bool select);               /* its text is going to be written, with all of it selected */
bool ada_written(ada *a, bool keep);               /* and has been. False if it can't be kept like that. */
void ada_put_back(ada *a, const char *attribute);  /* as it came: with NULL all of the part */
void ada_move_field(ada *a, const char *before);
void ada_add_card(ada *a, const char *document);
bool ada_can_add(const ada *a);                    /* the Engine has an answer with rows, */
void ada_make_card(ada *a);                        /* and this adds it to Scrubapped, as a table */
void ada_drop_card(ada *a);
void ada_put_all_back(ada *a, const char *document);
void ada_go_back(ada *a, int step);                /* or forward, to where it was after so many changes: 0 is before the first, and builder.known after the last */
void ada_gone_back(ada *a);                        /* and that is where it stays, so it is logged: once, however many steps it was */

/* Checkpoints of all documents: checkpoint.h. There are none while a host winds back. */
bool ada_has_checkpoints(const ada *a);
void ada_save_checkpoint(ada *a);
void ada_restore_checkpoint(ada *a, int which);    /* What hasn't been saved is saved first, so nothing is lost by it. */

/* Their timeline in a browser, as Fossil itself shows it, where that is there as a program: pages.h. `folder` is the one that this program is in. */
void ada_look_for_fossil(ada *a, const char *folder);
bool ada_has_timeline(const ada *a);
void ada_open_timeline(ada *a);
const char *ada_page(ada *a);                      /* An address for the browser, once for each time that one is to be opened. Otherwise NULL */

const theme *ada_theme(const ada *a);              /* whose game this is about just now, or else the Note that somebody is at */
void ada_wear(ada *a, const char *look);           /* the look of a document of the table ui, in place of this desk's own. NULL for its own */
int64_t ada_events(const ada *a, int *games);      /* how many events there are to look at, of how many games */

#endif
