/*
 * What is between raylib's platform (rcore_uikit.c) and the app around it: host.m, which has UIKit, or tests/host_script.c, which has a script.
 */
#ifndef WHALEY_HOST_H
#define WHALEY_HOST_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- the host does this ---- */

typedef struct {
    float width, height;                           /* of the view, in points */
    float density;                                 /* pixels a point */
    float screen_width, screen_height;             /* of all of the screen, points */
    int rate;                                      /* frames a second that it can show */
    float top, left, bottom, right;                /* So much of the view is under a bar or a corner. */
} host_view;

host_view host_look(void);
double host_seconds(void);                         /* a clock that only goes on */
void host_whole_screen(void);                      /* The view is to go to the edges of the screen. */
void host_title(const char *title);
void host_resize(int width, int height);           /* The game would like that. A host for a phone does nothing. */
void host_least(int width, int height);            /* and no smaller */
bool host_ends(void);                              /* An app that somebody leaves ends: on a Mac, and not on a phone. */
const char *host_clipboard(void);                  /* what was copied, until the next call. NULL for no text */
void host_copy(const char *text);
void host_open(const char *url);

/* ---- and calls this, in one thread ---- */

typedef enum { HOST_BEGAN, HOST_MOVED, HOST_ENDED, HOST_CANCELLED } host_phase;

/* A finger, by a number that it keeps while it is down. Points of the view, from the top left */
void uikit_touch(host_phase phase, int finger, float x, float y);
/* A mouse or a trackpad. Buttons are 0 for the left, 1 for the right and 2 for the middle one. */
void uikit_pointer(float x, float y);
void uikit_button(int button, bool down);
void uikit_wheel(float x, float y);                /* as raylib counts it: notches, up and left are positive */
/* A key, by its usage in the table of USB, page 7, which UIKey has as well, and what it writes, if it writes anything */
void uikit_key(int usage, bool down, const char *letters);

void uikit_resized(void);                          /* host_look() says something else. */
void uikit_active(bool active);                    /* The app is in front, and not interrupted. */
void uikit_hidden(bool hidden);                    /* The app is in the background. After this comes one frame more. */

int uikit_rate(void);                              /* frames a second that the game wants, or 0 */
bool uikit_frame(void);                            /* The next frame. False if the game wants no more of them. */
void uikit_leave(void);                            /* The app ends. */

#ifdef __cplusplus
}
#endif

#endif
