/*
 * A game on raylib as an app for an iPhone, an iPad, or a Mac with Catalyst.
 *
 * UIKit has the main loop there, and calls for each frame, as a browser does. So main() does all that comes before the first one, hands over
 * what is to be called, and returns:
 *
 *     #if defined(PLATFORM_UIKIT)
 *     #include "uikit.h"
 *     #endif
 *     int main(int argc, char **argv)
 *     {
 *         InitWindow(...);
 *         ...
 *     #if defined(PLATFORM_UIKIT)
 *         uikit_main_loop(frame, leave);
 *         return 0;
 *
 * The app in the background is a window that is hidden and minimized: there is one frame more, in which the game can save, and then none until it
 * is back. An app that isn't active, as while a call comes in, has a window without the focus. leave() may never be called.
 */
#ifndef WHALEY_UIKIT_H
#define WHALEY_UIKIT_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define main uikit_main                            /* The app has a main() of its own, and calls this one. */
int uikit_main(int argc, char **argv);

void uikit_main_loop(void (*frame)(void), void (*leave)(void));
bool uikit_ends(void);                             /* The app can be left, as on a Mac. On a phone it goes on, whatever a game says. */

/* The view goes to the edges of the screen, below its bars and round its corners, and the game keeps from there what somebody has to see or
 * press. Without this it ends where they begin. */
void uikit_whole_screen(void);
typedef struct { float top, left, bottom, right; } uikit_edges;    /* points */
uikit_edges uikit_safe_edges(void);

#ifdef __cplusplus
}
#endif

#endif
