/*
 * What the parts of the screen share: where the finger is and what it is on, what is scrolled how far, and the colours.
 * Only for play.c, window.c, tabs.c, guide.c, desk.c, log.c, pile.c, stream.c, film.c, roll.c, bench.c, timeline.c, reading.c, proofs.c, twin.c, passage.c, logon.c, game.c,
 * script.c and keys.c.
 */
#ifndef ADA_STAGE_H
#define ADA_STAGE_H

#include "help.h"
#include "music.h"
#include "paint.h"
#include "play.h"
#include "portrait.h"
#include "score.h"
#include "type.h"

/* Things that can be touched have a number: what kind of thing, and which one of them. */
typedef enum {
    ON_NOTHING, ON_TAB, ON_MUSIC, ON_KEYS, ON_NOTE, ON_CARD, ON_BUTTON, ON_TEXT, ON_CHIP, ON_ROW, ON_ENTRY,
    ON_LEAF, ON_TOKEN, ON_PAGE, ON_AWAY, ON_STORE, ON_SCENE, ON_PART, ON_ATTRIBUTE, ON_OPTION, ON_COLOUR, ON_SCROLL, ON_STEPS, ON_FOUND, ON_HELP, ON_WINDOW, ON_CORNER, ON_PIANO, ON_GAME, ON_LANE, ON_CHECKPOINT
} kind_of_thing;
#define THING(kind, which) ((uint32_t)(kind) << 20 | (uint32_t)(which))

typedef enum {
    SCROLL_NOTES, SCROLL_CARD, SCROLL_TEXT, SCROLL_ROWS, SCROLL_COLUMNS, SCROLL_LOG, SCROLL_LEAVES, SCROLL_CHIPS, SCROLL_TOKENS, SCROLL_WHOLE, SCROLL_DOCUMENT,
    SCROLL_OUTLINE, SCROLL_SCENE, SCROLL_ATTRIBUTES, SCROLL_FOUND, SCROLL_PAGE, SCROLL_TWIN, SCROLL_STREAM, SCROLL_SCORE, SCROLL_LANES, SCROLL_CHECKPOINTS, SCROLL_HELP, SCROLLS
} scroll_name;

/* each: how far an arrow of its bar goes. 0 is as usual. And how a pile has left it: pile.c */
typedef struct { float at, speed, most, to; bool goes; float each; struct { float at, to; bool goes; } left; } scroll;

/* The windows of a desk. A page has a place for each of its own, and somebody can take it by its title and put it somewhere else. */
typedef enum {
    WINDOW_NONE,                                   /* what is on the desk itself, or in a window without being one */
    WINDOW_PICTURE, WINDOW_READING, WINDOW_NOTES, WINDOW_SAID, WINDOW_QUESTION, WINDOW_SQL, WINDOW_ANSWER, WINDOW_STORE,
    WINDOW_LOG, WINDOW_PROPERTIES, WINDOW_DOCUMENT, WINDOW_SCENES, WINDOW_SCENE, WINDOW_SHELF, WINDOW_WAYS, WINDOW_ROW, WINDOW_FILTER, WINDOW_POSTGRES, WINDOW_SHEET,
    WINDOW_TABLE, WINDOW_SLIP, WINDOW_PASSAGE, WINDOW_SUMMARY, WINDOW_GAME, WINDOW_STREAMS, WINDOW_SCORE, WINDOW_ROLL, WINDOW_CHECKPOINTS, WINDOW_HUNG, WINDOW_LOGON, WINDOW_SCRIPT,
    WINDOW_PLAYED, WINDOW_PLAYED_LAST = WINDOW_PLAYED + GAMES - 1, WINDOW_HELP,
    WINDOWS, ABOVE = WINDOWS                       /* and what is in front of all of them */
} window_name;
/* How far from there it is, how much larger, how far its tab has been slid, and when it was taken: the last one is on top */
typedef struct { float x, y, wide, high; } place_of_window;
typedef struct { float x, y, wide, high, slide; uint32_t top; bool zoomed; place_of_window before; } shift;
typedef struct { window_name which; Rectangle r; uint32_t top; float from, tab; } lying;     /* tab: how wide that is, or 0 if it hasn't got one */

/* How a text looks where it is written */
typedef struct {
    face face;
    float em, leading, left;                       /* left: how far it is from the sides */
    words_reader words;                            /* which cuts it into words, as these have colours; or NULL */
    const char *nothing;                           /* what stands there while nothing is written, or NULL */
    int wrong;                                     /* the word at this byte of it is underlined; or -1 */
} hand;

/* Something on the scene of the Builder that can be touched, and what it is there: as for ada_choose_part() */
typedef struct { Rectangle r; char kind[12], key[96], attribute[20]; } spot;
enum { SPOTS = 64, STRIKES = 8, STREAMS = 48 };
typedef enum { PANE_SCENE, PANE_ATTRIBUTES, PANE_OUTLINE, PANE_CHECKPOINTS } pane;     /* what the keys go by there */

/* What somebody has used last. They can take whatever they like at any moment, so nothing goes by this but what is of no use otherwise:
 * whether the place is shown that the keys are at, and which of them a line of help is about. */
typedef enum { BY_NOTHING, BY_KEYS, BY_MOUSE, BY_FINGER } means;

/* What is asked before it is done, with Yes and No in the line at the top */
typedef enum { DECIDE_NOTHING, DECIDE_LEAVE, DECIDE_REMOVE, DECIDE_PUT_BACK, DECIDE_PUT_ALL_BACK, DECIDE_LEAVE_LINE } decision;

/* A place in the music, and what was looked for in it. Times are in seconds from the beginning of the tune. */
enum { PASSAGE_BARS = 6 };
typedef struct {
    const tune *of;
    int bar, last;                                 /* the bars that are shown */
    double at;                                     /* where that begins */
    double from, to, bars[PASSAGE_BARS];           /* and all of it, and each bar */
    struct { double at, until; int pitch; bool found; } *notes;
    int n, low, high;                              /* the lowest pitch, and the highest */
} passage;

/* Whose desktop this is: Ada's, that of the other one who teaches here, or that of whoever plays. Nobody's has only the Logon sheet. */
typedef enum { USER_ADA, USER_OTHER, USER_PLAYER, USER_NOBODY, USERS } user;

/* A finger that is on the virtual keyboard */
typedef struct { int id, key; float held; bool on; } thumb;
enum { KEYS = 64 };                                /* 16 for each of its rows, which have fewer */

/* What can have an icon on a desktop: a line of a text, in a book on the shelf. It is the first line of the book that the desk comes with, or one
 * that names whoever made its picture, and so is a source of that. there: it has the icon. */
enum { SOURCES = 4 };
typedef struct { char book[80], sheet[84], who[24], title[160], text[600], says[160]; int line; bool there; } source;

struct play {
    ada a;
    const music *music, *hers, *of_his;            /* what the piano plays from just now, and at either desk */
    const char *trouble;                           /* something that whoever plays should know */
    bool stays;                                    /* Nobody leaves. */
    char message[260];                             /* what this page has for the line at the top: see say() */
    decision decides;                              /* the question that stands there, and nothing else can be done until it has its answer */
    bool closes;                                   /* the window that the page is has been closed */
    const input *in;
    bool live, draw, over;
    float w, h, zoom;                              /* the picture in points, and the pixels of a point */
    bool upright;                                  /* it is higher than it is wide */
    float dt;
    double seconds;

    /* The finger that everything but the keyboard goes by, or the mouse */
    bool down, pressed, released, moved;           /* moved: too far for a tap */
    bool finger;
    int id;
    float x, y, start_x, start_y, dx, dy, mouse_x, mouse_y;
    float mouse_was_x, mouse_was_y;                /* in pixels */
    bool mouse_rests;
    uint32_t on;                                   /* what it went down on, */
    float far;                                     /* and how far beside it: a finger is wider than the arrow of a mouse */
    means by;
    int pulls_x, pulls_y;                          /* what it scrolls, or -1 */
    bool under;                                    /* what is drawn now is covered by something, and not to be touched */
    scroll scrolls[SCROLLS];

    /* The windows, as somebody has put them, on every desk, upright and not, and on every page of it */
    shift shifts[USERS][2][SCREENS][WINDOWS];
    lying lies[WINDOWS], lay[WINDOWS];             /* where those are that have been drawn, and as they were in the last frame, the lowest first */
    int lies_n, lay_n;
    bool desk;                                     /* this frame is one of a desk */
    int drawing;                                   /* the one that is drawn now. ABOVE is on top of all of them. */
    float away;                                    /* how much of the way from its place it is, from 0 to 1: for one that is still coming */
    bool slides;                                   /* what is drawn now goes along with a finger, so a window has to be held for a moment first */
    bool slides_tab;                               /* Shift was down when somebody took a tab, and it is only that which moves */
    bool held, loose;                              /* the one that somebody has by its title: whether it was one of those, and whether it comes along */
    float took_x, took_y, rested;                  /* where it was then; and seconds since */
    uint32_t tops, tapped;                         /* how often one was taken; and the one that was tapped last, */
    double tapped_at;                              /* and when */
    bool by_title;                                 /* the mouse is on the title of one */
    window_name opened;                            /* the one that was drawn last, for what is drawn on its paper */

    /* Windows with tabs: tabs.c */
    const char *wears;                             /* the look that the desks have for now, whatever their documents say, or NULL */
    float tabs[WINDOWS];                           /* how wide the tab of each was when it was drawn last */
    window_name front, writes;                     /* whose tab has a colour, and the one where the letters go */
    bool behind;                                   /* what is opened now is behind another one, and has a grey tab */
    bool menu;                                     /* the menu in the corner is open */

    /* The help. It stays while somebody goes from page to page: guide.c */
    struct {
        bool open, above;                          /* above: it is about a sheet, and lies on that as long as that is there */
        help_topic topic, been[8];                 /* what it shows, and what was there before, the latest last */
        int been_n;
        bool keys;                                 /* the arrows go through the contents, until somebody does something else */
        help_topic choice;                         /* and are there */
        bool at_right;                             /* its place: at which side of the page, */
        float aside, down, wide, until;            /* how far from there and from its top, and how far down it may go: 0 is as far as the page */
        Rectangle lies;                            /* where it was in the last frame, */
        bool drawing;                              /* and whether it is drawn just now */
    } help;

    /* Colours */
    dress now, from, to;
    char dressed[48];
    uint32_t dressed_at;
    pattern pattern, pattern_from;
    float change;                                  /* 0 to 1 */

    /* The virtual keyboard. It comes wherever something is to be written, whatever somebody uses. A real one writes into the same text, and
     * neither puts the other away. Its sign does, or gets it back: a.keys. */
    bool keys_open, shifted, signs;
    float keys_up;                                 /* 0 to 1, how much of it is there */
    float lit[KEYS];                               /* for how long a key is still seen to be down that has been pressed on the real one */
    float keys_top;                                /* where it begins; h if it isn't there */
    thumb thumbs[CONTACTS];
    char key_shown[8];

    /* The rest */
    hand hand;                                     /* the text that was drawn last where somebody writes, */
    float hand_width;                              /* and how wide its lines are */
    int choice;                                    /* where the keys are on the title and in the lists */
    int whole;                                     /* the row that is shown as a whole, or -1 */
    int row_shown;                                 /* the one that the mouse was on last, or -1: a picture beside it is of that */
    bool look_at_answer, look_at_hint;             /* there is a new one, which may be out of sight */
    bool makes_card;                               /* the answer is to be a table of Scrubapped */
    float scrub_start, scrub_quiet;                /* where the finger was, or the steps of the keys; and seconds since one */
    bool scrub_keys;                               /* it is the keys that scrub */
    bool look_at_entry;                            /* the one that the keys have come to may be out of sight */
    float widths[ASK_COLUMNS], widest[ASK_COLUMNS];        /* of the columns of this answer: what they get at least, and what they would like */
    const void *widths_of;
    uint32_t widths_serial;
    float widths_zoom;
    int64_t events;
    int games;
    int counted;                                   /* the screen that these are for */

    /* The events as a stream: stream.c */
    struct {
        bool known;                                /* what follows is of the frame before, and the page hasn't just come */
        int64_t front, newest, all;                /* the event in front, or 0 if that is a question; the latest one; and how many there are */
        int past;                                  /* so many of them are in the stream */
        int64_t pictured;                          /* the event whose painting this is, */
        int picture;                               /* or -1 */
        char counted[WHERE];                       /* what the summary is of */
        int64_t counted_to;
        answer summary;
        /* The time can go on by itself, and stay between two events. Then it is a tick of a session. */
        bool apart, plays, presses;                /* presses: somebody has just pressed the picture */
        int64_t session, until;                    /* `until` is the last tick of it that there is */
        double tick;
        /* A game that is being played just now, in another program: how far the log has it, since when, and how far it is shown */
        int64_t live, live_ticks;
        double live_since, live_at, looked;
        /* Somebody plays here, in a session of its own, which goes on from the one that they were at */
        int64_t own, mine;                         /* this one, while they do; and the last that there was */
        float owed;                                /* so many ticks it hasn't had yet */
        int64_t heard;                             /* the last event of the log, */
        double heard_at;                           /* and when somebody has looked for it */
        /* All the sessions of this game. Each that goes on from another one is a stream, with what was before it. */
        game_stream lines[STREAMS];
        int line_n;
        double lines_at;
        int64_t here, other;                       /* the stream that somebody is at, and the one that they have come from: that is beside it */
        int64_t sides[2];                          /* whose pictures were at the left, and at the right */
        int64_t looked_at;                         /* the one whose line was scrolled to in that window */
        bool mapped;                               /* the window with the streams is there */
        bool shares;                               /* It has been since the page has come, and two pictures need more room than one, */
        float shared;                              /* which the documents leave them: 0 to 1 */
        bool large;                                /* on a phone: the game is in front of the documents */
        /* What somebody has just wanted there: the same moment in the other stream, one of this one, only the events of this one */
        bool switches, filters;
        int64_t goes_to;                           /* 0 is none */
        double goes_at;
        bool news;                                 /* The log has something that isn't in the list yet. */
    } stream;
    /* What the game looked like then: play_moments() */
    struct {
        const moments *by;
        void *of;                                  /* its own */
        bool at_once;
        /* The one that is shown, and beside it the same moment in another stream. Session 0 is none. */
        struct { int64_t session; double tick; Texture2D picture; } shown[2];
    } film;

    /* The Builder */
    /* The scene from the world of a game: play_world() */
    struct {
        const world_scene *by;
        void *of;                                  /* its own */
        char document[48], *sizes;                 /* what it was drawn with last, */
        uint32_t changes;                          /* and how much had been changed by then, */
        Texture2D picture;                         /* and what came of it */
        Rectangle part;
        world_thing things[WORLD_THINGS];
        int n;
    } world;
    pane pane;
    spot spots[SPOTS];                             /* what is drawn last is on top */
    int spot_n;
    char dragged[96];                              /* the field that goes along with a finger; "" if none does */
    float scene_h, attributes_h, scenes_h;         /* as high as they were when they were drawn last */
    bool outline;                                  /* the scenes are open, where there is no room for them otherwise */
    bool look_at_scene, look_at_part, look_at_attribute;   /* what is chosen may be out of sight */
    int checkpoint;                                /* the one that is selected, from 1. 0 is Save. */
    bool look_at_checkpoint;                       /* it may be out of sight */
    float hue, vivid, bright;                      /* the colour that is chosen, */
    char hued[8];                                  /* as it was written when these were found */
    int slider;                                    /* one more than the attribute whose thumb is dragged in this frame, or let go; or 0, */
    char slid[32];                                 /* and the number that it is at now, or "" if it hasn't moved */

    /* What the game that she comes with has brought to look at: see play_pictures() */
    struct { const char *name; Texture2D t; } pictures[PICTURES];
    int picture_count;
    struct { char letter; int level; float much; Texture2D t; } map[MAP_TILES];    /* and play_map() */
    int map_n;

    /* Who is logged on: logon.c */
    user user, last;                               /* and who was before that */
    int next;                                      /* one more than who logs on now, before anything else happens. 0 is that nobody does. */
    bool goes_to_room;                             /* They go on to the reading room. */
    teacher vacant;                                /* a desk where nobody teaches, */
    char vacant_look[48];                          /* which looks like hers */
    /* Somebody else who teaches here: see play_colleague() */
    const colleague *other;
    /* The sources of the picture on that desk, and what the line at the top says if one of them has just been found, or "": hung.c */
    source sources[SOURCES];
    int sources_n;
    char news[160];
    /* The games that somebody plays at a desk of their own: play_player(), and game.c */
    struct {
        const playable *by;
        void *of;                                  /* its own, from when it is seen first until they log off, */
        bool tried;                                /* or NULL after that if it can't be opened */
        Texture2D picture;
        float owed;                                /* so many ticks it hasn't had yet */
        bool shut, rests, sings;                   /* shut: its window is closed. sings: it has music of its own */
    } plays[GAMES];
    int plays_n, played;                           /* how many there are, and the one in front: only that goes on */
    /* Scripts for the game that she comes with: play_scripts(), and script.c */
    struct {
        const scripting *by;
        void *of;                                  /* its own, from when the page is seen first until they log off, */
        bool tried;                                /* or NULL after that if it can't be opened */
        const script_status *is;                   /* what has become of the last one, or NULL */
        Texture2D picture;
        float owed;                                /* so many ticks the game hasn't had yet */
        bool unit;                                 /* Somebody has opened the text of the unit again. */
        size_t shown;                              /* so much of what a script has written was there to read in the last frame */
    } script;
    page beside;                                   /* what a row of an answer is from, if that is on the shelf, */
    bool reads;                                    /* and whether it is */
    const void *beside_of;
    uint32_t beside_serial;
    int beside_row;
    struct { const page *of; uint32_t serial; float width, zoom, em, all, *tops; } laid; /* where the lines of the page are that was drawn last, */
    const page *turned;                            /* and which one that was, */
    uint32_t turned_serial;
    struct { float opens, width, above; int line; } place;                               /* at which place: where it opens, and the first line in sight */

    /* The place in the music that a row is about: passage.c */
    passage passage;
    bool hears;                                    /* there is one */
    const void *heard_of;
    uint32_t heard_serial;
    int heard_row;
    /* The music, note by note: roll.c */
    score score;                                   /* the piece */
    struct {
        screen from;                               /* where it was opened, and Escape leads back to */
        bool known;                                /* the place on the scroll bar is one of this piece */
        bool opens;                                /* it has just been opened, at this time of it */
        double opens_at;
        bool leads;                                /* somebody scrolls, and the piano hasn't followed yet */
        double time;                               /* the seconds that it is at */
        int over;                                  /* the key that the mouse was on when they were drawn, or 0 */
        int asked[TUNE_MELODY], asked_n;           /* the keys that somebody has struck, and in how many places that melody is */
        int found;
    } roll;
    struct { int pitch, loud; double seconds; } strikes[STRIKES];  /* keys that are to be heard now */
    int strike_n;
    int piano;                                     /* 0 is the one of this desk. Or one more than the one that somebody wanted to hear. */
    double needle;                                 /* and from where */
    bool seeks;                                    /* they have just said so */

    /* What is written, in the words of Postgres: twin.c */
    bool twinned;                                  /* there is a window for it */
    twin twin;
    char *twin_of;                                 /* the text that it is of */

    bool heard_key, heard_punch;
    char *copied;
};

void type_of_desk(const play *p);
#define EM 16.5f                                   /* the size that text is read in, in points */

bool inside(Rectangle r, float x, float y);
bool on_top(const play *p, float x, float y);      /* what is drawn now is seen there, and no other window lies on it */
bool tap(play *p, uint32_t thing, Rectangle r);    /* it has just been touched, and let go of */
bool twice(play *p, uint32_t thing);               /* and that was the second time, one right after the other. Only after a tap(). */
bool held(const play *p, uint32_t thing);          /* a finger is on it */
void take_hold(play *p, uint32_t thing);           /* It has just gone down there, and whatever is meant by that isn't a tap. */
bool tap_beside(play *p, Rectangle r);             /* beside a card that is above everything else. Before what is on it. */
bool hover(const play *p, Rectangle r);            /* or the mouse */
bool shows_choice(const play *p);                  /* the place that the keys are at is marked. Not for a finger, which goes by itself. */
void keys_come(play *p);                           /* Something is about to be written. */
bool keys_move(const play *p);                     /* These are coming or going just now, so there is less room, or more. */
float scrolled(play *p, scroll_name which, Rectangle r, float all, bool sideways);      /* how far it is */
void scroll_to(play *p, scroll_name which, float from, float to, float room);           /* so that this can be seen */
void scroll_top(play *p, scroll_name which);
bool key(const play *p, int k);                    /* it has just been pressed, or repeated */

/* The line at the top says what there is, and what can be done. The last one of a frame counts. */
void say(play *p, const char *format, ...) FILLS_IN(2, 3);
void ask_first(play *p, decision what);            /* It asks, and what is meant is done after Yes. */

/* Undo and Redo as one control: the thumb is at the step where something is, and whoever drags it goes back through them, and forward again.
 * A press on either end is one step. Returns the step to go to, or -1. */
int draw_steps_back(play *p, uint32_t which, Rectangle r, int step, int steps);
#define STEPS_HIGH 24.0f                           /* so high is that */
/* Only the thumb, at one of so many steps, from the first at the left to the last. Returns the one that somebody has dragged it to, or -1. What is
 * behind it is dark if it has been `done`. */
int draw_thumb(play *p, uint32_t thing, Rectangle r, int step, int steps, bool done);

/* A button of paper on the backdrop, or one that is an outline on paper. `with` says which key does the same. On a phone there is no room
 * for that. Returns true if it has been pressed. */
bool button(play *p, uint32_t thing, Rectangle r, const char *label, const char *with, bool strong);
float button_width(const play *p, const char *label, const char *with);

/* A game's title, in its own lettering */
face lettering_of(const theme *t);
float title_fit(face f, float em, const char *s, float width);         /* the size in which it fits, at most em */

/* A name in a room that it may not have: a little smaller at first, and then cut short. Returns where it ends. */
float draw_name(face f, float em, const char *s, float x, float base, float room, Color c, Color dots);

/* window.c: what is a card elsewhere is a window on a desk, if p->now.windows */
typedef struct {
    Rectangle in, head;                            /* what is left for what is in it, and its header */
    float right, between;                          /* where the next command goes, from the right to the left, and how far from that one */
    bool narrow;
    window_name which;
    /* If it has a tab, the commands are in a line under it, from the left to the right, and Close is a box on the tab. */
    bool tabs, front, closes, mute;                /* mute: its tab is there, but nothing can be read on it */
    float left;
    Rectangle all;
    uint32_t closer;                               /* the thing that closes it */
} window;
float window_head(const play *p);                  /* how high a header is */
float window_sides(const play *p);                 /* and so much narrower than a window is what is in it */
/* `r` is where the page has it. What is drawn next is in it, until there is another one, or window_end(). At the right of its header is a ?
 * for the help about it. */
window window_open(play *p, window_name which, Rectangle r);
void window_end(play *p);                          /* what comes now is on the desk, */
void window_above(play *p);                        /* or in front of everything */
Rectangle window_where(const play *p, window_name which, Rectangle r);     /* and this is where somebody has put it */
void windows_drag(play *p);                        /* what somebody has by its title goes along */
void windows_begin(play *p);                       /* before the first of them is drawn, */
void windows_show(play *p);                        /* and after the last, when they are put onto each other */
void windows_back(play *p, screen on);             /* where the page has them */
void window_to_front(play *p, window_name which);
bool window_is_moved(const play *p, window_name which);
/* First the commands, then the name, which gets the room that is left. A header has nothing else. */
bool window_command(play *p, window *w, uint32_t thing, const char *label, const char *with);
void window_close(play *p, window *w);             /* Close, for the window that the page is, */
bool window_closes(play *p, window *w, uint32_t thing, bool by_key);       /* or for one of several. by_key: Escape means this one. True if it was closed just now */
Rectangle window_place(play *p, window *w, uint32_t thing, float width, bool here, bool *pressed);
void window_title(play *p, const window *w, const char *title);
float window_least(const play *p, const char *title);          /* So wide it has to be for the whole of its name, with nothing beside that but the ? */
bool window_has_room(const window *w, const char *title);              /* for all of that, once its commands are there */
float window_room(const window *w, const char *title);                 /* and so much is left for others, each of which takes this: */
float window_command_width(const play *p, const window *w, const char *label, const char *with);
/* The bar at its right, or below. Returns what it leaves of `in`, which is what scrolled() gets then. */
Rectangle window_scroll(play *p, scroll_name which, Rectangle in, bool sideways);
bool window_button(play *p, uint32_t thing, Rectangle r, const char *label, const char *with, bool strong);
float desk_strip(const play *p);                   /* the line at the top, with a message */
Rectangle page_room(const play *p);                /* what a page has for its windows */
float bar_height(const play *p);                   /* what is above a page: that line, and upright under it a bar with the names of what stands on the desk */
bool draw_icon(play *p, uint32_t thing, sign s, const char *name, float em, float x, float y, bool open, bool chosen);
float name_fit(sign s, const char *name);          /* the size in which it fits onto an icon. All on a desk have the smallest of these, and so have all documents. */
float picture_height(const play *p, int which, float width);
void draw_picture(play *p, Rectangle r, int which);
int picture_called(const play *p, const char *name);            /* or -1 */

/* tabs.c: what they are drawn with if they have tabs */
float tabs_unit(const play *p);                    /* how thick a line is */
float tabs_high(const play *p);                    /* the tab, */
float tabs_menu(const play *p);                    /* the line with the commands, */
float tabs_border(const play *p);                  /* and the border around all but the tab */
Rectangle tabs_window(const play *p, Rectangle r, Color paper, bool resizes);
/* Its two boxes can be there, and be pressed: the one at the left closes the window, and the one at the right makes it as large as the page. */
typedef struct { bool closes, zooms, close_on, zoom_on; } tab_boxes;
void tabs_tab(const play *p, Rectangle r, bool front, tab_boxes with);
Rectangle tabs_close(const play *p, Rectangle tab);
Rectangle tabs_zoom(const play *p, Rectangle tab);
Color tabs_writing(const play *p, bool front);     /* a name on a tab */
void tabs_bar(const play *p, Rectangle r);
void tabs_item(const play *p, Rectangle r, bool on);
void tabs_panel(const play *p, Rectangle r);
void tabs_plate(const play *p, Rectangle r);
void tabs_button(const play *p, Rectangle r, bool can, bool on, bool strong);
void tabs_trough(const play *p, Rectangle r, bool can);
void tabs_arrow(const play *p, Rectangle r, int way, bool can, bool on);
void tabs_thumb(const play *p, Rectangle r, bool sideways);

/* What stands on this desk */
enum { ICONS = 5 + SOURCES };
typedef struct { screen to; sign sign; const char *name, *says; const source *source; int game; } icon;      /* source: it is one of them, or NULL. game: which one */
int desk_icons(const play *p, icon list[ICONS]);
bool has_icon(const play *p, screen to);
/* Who teaches here, in dots, with whose picture it is under it, and something that they have written */
void draw_quote(play *p, Rectangle r, const char *words, const char *from);     /* if there is room for it */
void draw_keyboard_sign(float x, float y, float times, Color c, Color ground, bool outline);   /* 24 by 15 points, or so many times that */
void draw_teacher(play *p, Rectangle r, const char *words, const char *from);
float teacher_height(const play *p, float width, const char *words, const char *from);         /* of the window that has room for all of it */

/* logon.c */
int users_here(const play *p, user list[USERS]);   /* everybody who has a desktop, or how many those are with NULL */
bool can_end_session(const play *p);               /* There is somebody else who could log on. */
void end_session(play *p);                         /* The desktop is closed as it is, and Logon is there in the next frame. */
void log_on(play *p, user who);                    /* USER_NOBODY for Logon */
void draw_logon(play *p, Rectangle r);
void draw_vacant(play *p);                         /* what is there after its Cancel */

#define ASKEW 8.0f                                 /* so far are the first windows of a desk from being in line */

/* game.c */
void games_close(play *p);                         /* Whoever plays logs off. */
void games_picture(play *p);                       /* before anything else is drawn */
void world_picture(play *p);                       /* likewise: the scene of the Builder from the world of a game */
void draw_games(play *p, Rectangle r);
void games_on(play *p);                            /* at the end of a frame */
void game_go(play *p, int which);                  /* Its window opens, or comes to the front. */
bool game_shut(play *p, int which);                /* It is closed. True if another one is still there */
bool game_open(const play *p, int which);          /* It is on the desktop now. */
void game_keys(play *p);

/* script.c */
void script_picture(play *p);                      /* before anything else is drawn */
void draw_script(play *p, Rectangle r);
void script_keys(play *p);
void script_run(play *p);                          /* what is written there, or stops it if it runs */
void script_on(play *p);                           /* at the end of a frame */
void script_close(play *p);                        /* Ada logs off. */

/* hung.c */
bool has_hung(const play *p);                      /* There is a picture on this desktop. */
float hung_height(const play *p);                  /* so high it can be if nothing is above it, */
Rectangle hung_window(const play *p, Rectangle r); /* and the window for all of it, in there */
Rectangle hung_place(const play *p, Rectangle room);       /* where that is on a desktop, but on a phone */
void draw_hung(play *p, Rectangle r);
void hung_close(void);
void sources_open(play *p);                        /* whenever somebody sits down */
void sources_look(play *p, const char *asked, const table *t);        /* after everything that somebody has asked: whether it has found one */
bool source_open(const play *p, const source *s);
void source_go(play *p, const source *s);

/* guide.c */
bool help_shown(const play *p);
bool help_covers(const play *p);                   /* It is a sheet on a phone, and there is nothing else to be touched. */
bool help_above(const play *p);                    /* It is that, or lies on another sheet. */
void help_for(play *p, window_name which, Rectangle r);        /* somebody has pressed the ? of this window, which is there */
void help_contents(play *p);
void help_close(play *p);
bool help_keys(play *p);                           /* True if what has been pressed was for the help. */
void draw_help(play *p, Rectangle room);
void help_check(const play *p, window_name which, const char *command, const char *with);     /* for play_watch_help() */

/* reading.c */
void draw_shelf(play *p, Rectangle r);
void shelf_keys(play *p);
void look_for(play *p);                                /* for what is written there */
/* A poem or an essay in a window of its own, with the line marked that it is open for. True if somebody closes it, for which it has a
 * command if `closes`. If it was printed again as another one, there are two arrows from printing to printing. */
bool draw_reading(play *p, Rectangle r, page *it, bool closes);
bool page_beside(play *p, const asking_card *c);   /* what a row of this answer is from. False if none of them is from the shelf. */
float reading_height(play *p, const page *it, float width);       /* of the window that shows all of it */

/* desk.c */
void draw_note(play *p, Rectangle r);
void draw_engine(play *p, Rectangle r);
void draw_writing(play *p, Rectangle r, editor *e, const hand *h);
/* The same in a window: under it are a line with the words that may come next, if that is to be so high and not 0, and one with Undo and Redo. */
void write_in(play *p, Rectangle in, float chips, editor *e, const hand *h);
float chips_room(play *p);                         /* so high that line is now */
/* Only to be read: the words of a text, and a line of it, from x on. `at` begins with 0, and goes on from line to line. Returns where the line ends. */
enum { WORDS_SEEN = 1200 };
int words_in(const hand *h, const char *s, word words[WORDS_SEEN]);
float draw_words(const play *p, const hand *h, const char *s, line l, float x, float base, const word *words, int n, int *at);
bool editing_key(play *p, editor *e, int k);       /* one of those that every text has. False if it is none of them. */
bool line_step(play *p, editor *e, int way);       /* up or down by a line; false if there is none */
bool typed(play *p, editor *e);                    /* the letters that have been typed */
void desk_keys(play *p);                           /* what the keys do in the Notes and at the Engine */
void draw_chips(play *p, Rectangle r, const dress *d, bool plates);        /* `plates`: they look like keys, and not like words on a line */
bool draw_whole(play *p);                          /* one row, all of it, above everything else */
void run(play *p);

/* proofs.c */
void draw_room(play *p, Rectangle r);
void room_keys(play *p);
void room_writes(play *p);                         /* the line that is written there */
bool room_back(play *p);                           /* one step back in the room. False if that leads out of it. */

/* passage.c */
bool passage_beside(play *p, const asking_card *c);        /* The row that the mouse has been on last, or the first, is about one. */
float passage_height(const play *p);
void draw_passage(play *p, Rectangle r);
void passage_free(passage *it);
int piano_with(const play *p, const tune *t);              /* the one that plays it: 0 is hers, 1 his, and -1 none */

/* roll.c: the music as documents, note by note */
void draw_music(play *p, Rectangle r);
void music_keys(play *p);
void show_music(play *p, const tune *of, double at);       /* that piece from there on. NULL is for the one that was there. */

/* twin.c */
bool has_twin(const play *p);                      /* at this desk there is a window with Postgres' words */
float twin_height(play *p, float width);           /* 0 if it isn't open */
void draw_twin(play *p, Rectangle r);

/* timeline.c */
float timeline_height(const play *p);              /* of the whole list of checkpoints */
void draw_timeline(play *p, Rectangle r);
void timeline_key(play *p, int k);                 /* while the keys are there: p->pane */
void timeline_save(play *p);
void say_checkpoint(play *p);

/* bench.c */
void draw_builder(play *p, Rectangle r);
bool draw_outline_sheet(play *p);                  /* the scenes and the checkpoints, above everything else */
void bench_keys(play *p);
bool written(play *p, bool keep);                  /* a text of the Builder has been. False if it can't be kept like that. */
void bench_opens(play *p);                         /* it has just come */

/* log.c */
#define LEAF 37.0f                                 /* how high a field is */
typedef enum { WRAP_TITLE, WRAP_ROWS, WRAP_SQL, WRAP_PARTS } wrap_part;
void draw_leaf(Rectangle r, const leaf *l, const dress *d, bool here, bool touched);
float entry_height(const entry *it, float width);
void draw_entry(Rectangle r, const entry *it, const dress *d, bool here, bool above, bool below);
/* A table or a chart of Scrubapped, from its top on. Returns how high it is. `parts`, if it isn't NULL, gets where they are. */
float draw_wrap(Rectangle r, const wrap *it, const dress *d, bool draw, Rectangle parts[WRAP_PARTS]);
void draw_explorer(play *p, Rectangle r);
void draw_scrubapped(play *p, Rectangle r);
void explorer_keys(play *p);
void scrubapped_keys(play *p);
bool draw_tokens(play *p);

/* pile.c: documents one behind the other, in order of time */
#define PILE_EACH 42.0f                            /* so far is it from one to the next, for a wheel or a finger */
typedef struct {
    scroll_name scroll;                            /* says which one is in front, */
    int n;                                         /* of so many */
    Rectangle area;
    float wide, high;                              /* of a document */
    void (*name)(play *p, int i, char *to, size_t size);
    bool (*fill)(play *p, Rectangle in, int i, bool front);        /* what is in it. False if the documents are others now. */
} pile;
void pile_go(play *p, scroll_name which, int i, int n);        /* It comes in front. */
void pile_left(play *p, scroll_name which);                    /* The program has put the scroll bar somewhere, and nobody by hand. */
float pile_place(const play *p, scroll_name which);            /* Between two of them it is on the way from one to the other. */
/* The same, once somebody has scrolled, who may have done that by the wheel, a finger or the bar. It doesn't stop between two. */
float pile_scrolled(play *p, const pile *it, bool *by_hand);
Rectangle pile_beside(const play *p, const pile *it);          /* the room at its right */
bool pile_draw(play *p, const pile *it, int *over, int *pressed);      /* `over`: the mouse is on it. -1 for none. False as from fill(). */
float pile_on_bar(const play *p, const pile *it, Rectangle in, float place);
/* What is above the scroll bar: the time of the one in front, that of the first, and a line for the present, or -1 for none */
void pile_time(play *p, const pile *it, Rectangle in, const char *now, const char *first, float present, const char *called);

/* stream.c: the events as documents, in order of time */
void draw_stream(play *p, Rectangle r);
bool stream_keys(play *p);                         /* True if what has been pressed was for it. */
bool stream_ahead(const play *p);                  /* it is at something that is still to come, and not at an event */

/* film.c: the game beside them, which somebody can play on. A stream is a session of it, with all that was before that in those that it goes on
 * from. Ticks are those of the session, but for `now`, which counts from the beginning of the game. */
bool film_has(const play *p, int64_t session);     /* pictures of it */
void film_look(play *p);                           /* which streams there are of the game that the page is at. Here they are, or NULL: */
const game_stream *film_stream(const play *p, int64_t session);
const game_stream *film_session(const play *p, int64_t stream, double now);        /* the session that this stream is in at that moment, */
const game_stream *film_other(const play *p);      /* that which is beside this one, */
double film_now(const play *p);
void film_picture(play *p);                        /* draws them, before anything else of the frame is drawn */
void film_show(play *p, int64_t session, double tick);         /* This one is to be seen in the next frame, */
void film_show_both(play *p);                      /* or that which the page is at, and the other one beside it. */
void film_on(play *p);                             /* Somebody plays, and it goes on. p->stream.until is where it is then. */
void film_stop(play *p);
void film_leave(play *p);                          /* They are on another page, so what they have played here has ended. */
bool film_back(play *p);                           /* Escape: somebody plays, or on a phone has the game before them, and now not any more. Or it is neither. */
Rectangle draw_film(play *p, Rectangle r, int which);
void draw_game(play *p, Rectangle r, const char *title, bool live);    /* live: that can be played, and there are commands for it */
float map_height(const play *p);
void draw_map(play *p, Rectangle r);               /* the streams */

/* keys.c */
float keys_height(const play *p);
void keys_follow(play *p);                         /* what goes down on the real ones goes down on the screen */
void keys_touch(play *p);
void draw_keys(play *p);
bool keys_wanted(const play *p);

#endif
