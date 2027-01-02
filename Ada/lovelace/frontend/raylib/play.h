/*
 * The game on the screen: a frame at a time, from what the fingers, the mouse and the keys have done since the last.
 *
 * It needs raylib with a window, or without one. main.c gives it a person's input, and tests/window_test.c a script's.
 */
#ifndef ADA_PLAY_H
#define ADA_PLAY_H

#include <stdbool.h>
#include <stdint.h>

#include "ada.h"
#include "help.h"
#include "local.h"
#include "raylib.h"

enum { CONTACTS = 4, PRESSED = 16 };

typedef struct {
    int id;                                        /* of a finger, or -1 for the button of the mouse */
    float x, y;                                    /* pixels of the picture */
} contact;

typedef struct {
    contact contacts[CONTACTS];                    /* what is down now */
    int down;
    float mouse_x, mouse_y;                        /* where the pointer is, whether its button is down or not */
    float wheel_x, wheel_y;
    int keys[PRESSED];                             /* raylib's keys, as they were pressed or repeated */
    int pressed;
    bool shift, control, alt;
    char letters[64];                              /* what was typed, in UTF-8 */
    float seconds;                                 /* since the last frame */
    bool away;                                     /* The keys go to another program just now, so nobody is here. */
} input;

typedef struct play play;

/* `log` has a session of this game. `horizon` is as in ada_open(), and `live` as in play_frame(). */
play *play_open(eventlog *log, int64_t (*horizon)(void), bool live);
void play_close(play *p);

/* The picture is so large, in pixels, of which the screen has `density` where another has one. It is at the top left of
 * what is drawn on, which is as high as the picture unless play_high() says that it is higher. */
void play_size(play *p, float width, float height, float density);
bool play_upright(float width, float height);      /* One of so many points stands on its shorter side, and what is in it is laid out as for a phone. */
void play_high(play *p, float height);
float play_zoom(const play *p);                    /* pixels to a point, in which the picture is laid out */

/* Between BeginDrawing() and EndDrawing(), if it is to be drawn. Without `live`, a host plays an old part again. */
void play_frame(play *p, const input *in, bool draw, bool live);

ada *play_ada(play *p);
bool play_over(const play *p);                     /* somebody wants to leave */
void play_stays(play *p);                          /* Nobody leaves from here, and there is no Leave: on a phone an app has no end of its own. */
Color play_backdrop(const play *p);                /* for what is around the picture */

/* What there was to hear in the last frame */
bool play_heard_key(const play *p);
bool play_heard_punch(const play *p);

/* What the music is made from, to be drawn as a card */
struct music;
void play_with(play *p, const struct music *m);

/* Pictures of what the log is about, as PNG: the painting of that name, for one. On a desk they are shown beside a row that has the
 * name in it. The names have to stay where they are. */
enum { PICTURES = 16 };
typedef struct { const char *name; const unsigned char *png; int size; } picture;
void play_pictures(play *p, const picture *list, int n);

/* What the letters of a map stand for. An answer has one if a column is called `map`: every row of it is a line, and every letter a place.
 * On a desk it is drawn with these, in their colours, and a letter that has none is written where it is. If a letter has more than one,
 * they are put onto each other. */
enum { MAP_TILES = 24 };
typedef struct {
    char letter;
    int level;                                     /* the one that it is for, or 0: for the first number after the word `level` in the question */
    const unsigned char *png;
    int size;
    Rectangle from;                                /* this part of the picture */
    float much;                                    /* 1, or less if it is hardly there any more */
} map_tile;
void play_map(play *p, const map_tile *list, int n);

/* A session, and the one that it goes on from, or 0: so many ticks the game had had by then, and so many it has in this one */
typedef struct { int64_t session, parent, began, ticks; } game_stream;

/* What a game of the log looked like at any moment of it, if the game that she comes with can say so. The stream of the events shows that,
 * and there somebody can play it on, from any of these moments.
 *
 * `has` says whether there are pictures of a session. `show` goes to a tick of it, or as far as the log has it, and draws what there was to
 * see. True if it is there: it can take longer than there is time for in a frame, but for `at_once`. The picture is upside down, as one is
 * that raylib has drawn on. There can be two of them at the same time. */
typedef struct {
    void *(*open)(eventlog *log);                  /* NULL if it can't */
    void (*close)(void *it);
    bool (*has)(void *it, int64_t session);
    bool (*show)(void *it, int64_t session, double tick, bool at_once, Texture2D *picture);
    /* All the sessions of the same game, in the order in which they were made: one that it has begun with, and those that go on from a moment
     * of another one. If there are more than `most`, it is those that this one has come from, and the latest. Returns how many. */
    int (*streams)(void *it, int64_t session, game_stream *list, int most);
    /* Somebody plays from there on, in a session of its own, and the one that it leaves stays as it was. At the end of the one that was played
     * like that last, it goes on. Returns the session, or 0 if that can't be, or isn't there yet. */
    int64_t (*diverge)(void *it, int64_t session, double tick, bool at_once);
    void (*touch)(void *it, char what, float x, float y);          /* the finger goes down, 'b', moves, 'm', or goes up, 'e': points of the picture, from its top left */
    int64_t (*on)(void *it, int ticks);            /* So many more. Returns the tick that the session is at then. */
    void (*rest)(void *it, bool ends);             /* Nobody plays any more, until somebody does so again. `ends`: then it will be another session. */
} moments;
void play_moments(play *p, const moments *m, bool at_once);

/* A scene from the world of a game, for the Builder, which can change the sizes in it: always the same one, as the game draws it with those sizes.
 *
 * `show` gets the name of the document, and what that has under "x-world", as JSON. It draws the scene, upside down as above, and says which part
 * of the picture there is to see, and what is in it. Places are points of the picture, from its top left. Returns how many things there are. */
enum { WORLD_THINGS = 32 };
typedef struct {
    const char *thing, *size;                      /* "bubble", as it is called in the document, and "expanded" for the size that this one shows */
    bool round;
    Rectangle seen;                                /* where it is, */
    struct { const char *size; Rectangle at; } met[2];             /* and where it is met, with the size that decides about that: "hitbox" */
    int met_n;
} world_thing;
typedef struct {
    void *(*open)(eventlog *log);                  /* NULL if it can't */
    void (*close)(void *it);
    int (*show)(void *it, const char *document, const char *sizes, world_thing *things, int most, Texture2D *picture, Rectangle *part);
} world_scene;
void play_world(play *p, const world_scene *w);

/* A language in which somebody writes what happens in the game that she comes with. There is a page for it on her desktop then: a script, the game while
 * that runs, and what it writes: script.c. What happens in the game is in the log, as a session of it. */
typedef struct {
    script_language is;                            /* its words: core/ada.h */
    local_phrase name, icon, says;                 /* what it is called, the name on its icon, and what that is for, */
    const char *unit, *unit_name;                  /* what a script can use, as a text in that language, and what this is called: "WHALEY.PAS" */
    local_phrase game;                             /* what the game is called, */
    float shape;                                   /* and the width of its picture, divided by the height */
    void *(*open)(eventlog *log);                  /* NULL if it can't */
    void (*close)(void *it);
    const script_status *(*run)(void *it, const char *text);       /* from the beginning of the game. What this gives is kept up to date by the next two. */
    void (*on)(void *it, int ticks);               /* so many more, as long as it runs */
    void (*stop)(void *it);
    const char *(*written)(void *it);              /* what the script has written, or the last of it */
    void (*picture)(void *it, Texture2D *picture); /* draws what there is to see now. It is upside down, as above, and there is none if it has no pictures. */
} scripting;
void play_scripts(play *p, const scripting *s);

/* Chopin's Nocturne in E flat, op. 9 no. 2, which is hers */
extern const tune ada_nocturne;

/* Everybody here is a user, with a desktop of their own. End Session, in the line at the top, closes it, and then Logon has the names of all of
 * them: logon.c. It begins with Ada's. These are the others, and without them there is no End Session.
 *
 * A picture that a desktop can have. The books on the shelf that name whoever made it are its sources, and have icons there: hung.c. */
typedef struct {
    const char *title, *by, *when;                 /* "Angels Appearing before the Shepherds", "Henry Ossawa Tanner", "c. 1910" */
    const unsigned char *jpeg;
    int size;
    Rectangle part;                                /* where it is in the file, which can have something around it */
    const char *name;                              /* by which a search finds what the shelf has about them: "Tanner" */
} desk_picture;

/* Somebody else who teaches, at a desk of his own */
typedef struct {
    teacher teaches;
    bool (*describe)(eventlog *log);               /* puts his documents into the log. In it he is a game of his own. */
    local_phrase name;                             /* what his game is called */
    local_phrase notes_say, engine_says, shelf, shelf_says, room, room_says;           /* what is said there of his things, and what two of them are called */
    const char *called;                            /* he himself, by his whole name, */
    struct { const char *words, *from; } said;     /* something that he has written, and where: for beside the Notes, */
    const unsigned char *photo;                    /* and his picture, as PNG in greys, */
    int photo_size;
    const char *photo_by;                          /* and whose picture that is. It is never shown without that. */
    const desk_picture *picture;                   /* on his desktop, or NULL, */
    const char *book;                              /* and the book from the shelf that has an icon there from the beginning, or NULL: its title, with a
                                                      soft hyphen where a line on the icon can end */
} colleague;
void play_colleague(play *p, const colleague *c, const struct music *m);       /* who stays where he is. `m` is made from the first of his tunes. */
/* and whoever plays: the game that she comes with, and others. Each is in a window on their desktop, and has an icon. */
enum { GAMES = 2, SIGN_ROWS = 32 };
typedef struct {
    const char *who;                               /* "Whaley" */
    local_phrase name;                             /* what the game is called, */
    local_phrase icon, says;                       /* the name on its icon, and what that is for, */
    const char *const *sign;                       /* and what is on it: SIGN_ROWS rows of as many dots, where # is black */
    help_topic help;
    float slim, broad;                             /* The width of its picture, divided by the height, is at least the one, and at most the other. */
    void *(*open)(eventlog *log);                  /* begins it, or goes on from where it was saved. NULL if it can't */
    void (*close)(void *it);                       /* It is saved, and its session ends. */
    void (*size)(void *it, float width, float height);             /* There are so many pixels for its picture. NULL if that has a size of its own */
    void (*touch)(void *it, char what, float x, float y);          /* as for the moments */
    void (*key)(void *it, char letter);            /* that somebody has typed. NULL if it has no keys */
    bool (*on)(void *it, int ticks, bool music);   /* So many more. `music`: whether somebody wants to hear its music. True if it has any */
    void (*rest)(void *it, bool rests);            /* It stands still, or goes on again. */
    void (*picture)(void *it, Texture2D *picture); /* draws what there is to see now. It is upside down, as above. */
} playable;
void play_player(play *p, const playable *g);      /* once for each. They are all of one user, and the first is in front at first. */
bool play_log_on(play *p, const char *name);       /* as whoever's name begins like that. False if nobody's does */
bool play_piano_plays(const play *p);              /* the music of this desk is on */
int play_piano(const play *p);                     /* the one that is to be heard: 0 is hers, and 1 his */
bool play_seeks(play *p, double *seconds);         /* Somebody wants to hear that one from there on. True once for each time. */
bool play_strikes(play *p, int *pitch, int *loud, double *seconds);        /* or a single key of it. True once for each. */
/* The look of a document of the table ui for both desks, whatever theirs say, for as long as this is open: "beos". NULL for their own */
void play_wear(play *p, const char *look);
void play_show_stream(play *p);                    /* begins with the events, as a stream, */
void play_show_music(play *p);                     /* or with the music, note by note, */
void play_show_script(play *p);                    /* or with a script, if there is a page for that */
void play_go_to_room(play *p);                     /* It begins there, in his reading room. */

/* Something that whoever plays should know, for the line at the top of the desktop: that the log can't be kept, for one. NULL for nothing. */
void play_tell(play *p, const char *what);

/* For tests: told of every command of a window that the help about it doesn't have, or has with another key. NULL for nobody. */
void play_watch_help(void (*missing)(const char *topic, const char *command));

/* Somebody has given a text to paste, or wants the one that is copied: NULL if there is none. */
void play_paste(play *p, const char *text);
const char *play_copied(play *p);
const char *play_page(play *p);                    /* An address that is to be opened in a browser, or NULL */

#endif
