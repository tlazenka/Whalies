/*
 * Whaley -- a game that is being played: what the front ends have in common.
 *
 * Every touch, every refresh of the display and every message from the system
 * goes through here on its way to the core, wherever it comes from: from
 * somebody who sits there, from a script, from a recording, or from another
 * program.  A front end is left with what a platform has to supply: something
 * to show the game on, a finger, and sound.
 *
 * A script has the steps of Objective-C/Harness (wait, tap, drag, down, move, up
 * and so on), run one display refresh after another.  "by NAME" says whose
 * touches the next ones are, and "by player" that they are the player's again.
 * At the start, "player NAME" says who plays, and "guard NAME" who decides
 * what of that gets to the game.  "wish N down X Y", or move, or up, is what
 * the player wanted to do then, N refreshes ago; only a record hears of that.
 *
 * A recording is a trace (Recordings/traces, unpacked): its launch conditions, its
 * saved game, its refreshes and its touches.
 */
#ifndef WHALEY_SESSION_H
#define WHALEY_SESSION_H

#include <stdbool.h>
#include <stdio.h>

#include "whaley.h"
#include "whaley_look.h"
#include "whaley_story.h"

/* What a session does with the game, for whoever keeps a record of it (runs/) */
typedef struct {
	enum { NOTED_INPUT, NOTED_WISH, NOTED_REFRESH, NOTED_HAPPENING } what;
	long refresh;                          /* after so many of them; for a happening, the first that shows it */
	const char *kind;                      /* input and wishes: began, moved, ended, cancelled; what iOS would say; invincible, mortal; a size */
	double x, y;                           /* where the finger is. Of a size in the game's world, x is what it is from then on. */
	const char *who;                       /* if it wasn't the player, else NULL */
	int drew;                              /* a refresh: whether the game drew a frame for it */
	const whaley_happening *happening;
} session_note;

typedef struct session session;
struct session {
	/* the front end fills these in, or leaves them */
	void (*refreshed)(session *s, int drew);       /* a script or a recording has had a refresh; 1 if the game drew a frame */
	void (*asked)(session *s);                     /* the game may have asked for a sound, or to be saved: fetch its events */
	bool (*closed)(session *s);                    /* whoever watches a script has had enough */
	void (*told)(session *s, const char *line);    /* a line of what happens: see session_tell() */
	void (*noted)(session *s, const session_note *note);           /* everything, in the order in which it comes */
	void *notes;                                                   /* the record's own */
	bool live;                             /* the script is shown at the game's own speed, and somebody may sit there */

	whaley *game;
	whaley_look *look;                     /* NULL: the look of 2010, which is the core's own */
	long refreshes;                        /* handed to the game so far, 60 a second */

	whaley_story *story;                   /* only while somebody wants to know */
	FILE *script;
	bool line_held;                        /* it has been read, but not played */
	long telling;                          /* so many times the other program has asked */
	char by[32];                           /* whose finger it is, if a script says so; empty for the player's */
	char player[64], guard[32];            /* who plays, and who stands between that and the game; empty if nobody has said */
};

void session_start(session *s, const whaley_config *cfg, bool look, bool reduced_motion);
void session_end(session *s);

/* From now on `told` and `noted` hear of everything that happens. A line for `told` has the level's clock, whoever has done it if
 * a script says that it wasn't the player, and a sentence. */
void session_tell(session *s);

int session_refresh(session *s);               /* the next refresh of a 60 Hz display: 1 if the game drew a frame for it */

/* 'b' the finger comes down, 'm' it moves, 'e' it goes up, 'c' the system takes it away: points, origin top left */
void session_touch(session *s, char what, double x, double y);

/* The same for the finger of whoever sits there.  With another program at the controls it is that one's to decide what
 * comes of it; it is told if it asks for things.  If it guards the game this is a wish. */
void session_finger(session *s, char what, double x, double y);

/* The extra that the original does not have: flames do nothing. */
void session_set_invincible(session *s, bool on);

/* A size in the game's world has another value from now on: whaley_world_find() in whaley.h. Nothing is noted if it has that already. */
void session_set_world(session *s, int which, int points);

/* What iOS would tell the app: resign, activate, background, foreground or timechange.  False if it is none of these. */
bool session_app(session *s, const char *what);

/* How the script or recording wants the game to start; false if there is no such file.  "-" is the standard input.  Then
 * the rest of it, which returns 0 if all went well. */
bool session_open_script(session *s, const char *path, whaley_config *cfg);
bool session_read_script(session *s, FILE *script, whaley_config *cfg);        /* one that is open already, or NULL */
int session_play_script(session *s, const char *path);
bool session_open_recording(session *s, const char *path, whaley_config *cfg);
int session_play_recording(session *s, const char *path);

/* What a note of NOTED_INPUT says, once more. False if the game knows no such thing. */
bool session_again(session *s, const char *kind, double x, double y);

/* The saved game in a file: its bytes, or NULL if there are none; and the game's last save, false if it cannot be written. */
char *session_read_save(const char *path, size_t *size);
bool session_write_save(session *s, const char *path);

#endif
