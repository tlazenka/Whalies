// The desks behind the billboard: Ada Lovelace teaches SQL, and Counter and Countee (POTSLOP/ADA.md, POTSLOP/COUNTEE-CULLEN.md). They open in the
// window of the ride, and have the log that whaley-ada has: WHALEY_LOG in the environment names another, or none.
//
// They need SQLite. Without it, as on the web, they are not in the program, and the billboard is a picture.
#ifndef STADIUM_TOOLS_DESKS_H
#define STADIUM_TOOLS_DESKS_H

#include <stdbool.h>

#if defined(STADIUM_DESKS)
enum { DESKS = 1 };
/// Makes room for them: a window that stands, as a phone does, becomes one for a desk, if the screen is large enough.
void desks_enter(void);
/// The window has that size now. It can take some frames, and a window manager can also leave it as it is.
bool desks_settled(void);
/// Opens them. False if they can't be opened, and then stderr says why. Their music begins switched off if it is to be quiet.
bool desks_open(bool quiet);
/// Their next frame, drawn. False once somebody has left.
bool desks_frame(void);
/// Closes them, if they are open.
void desks_close(void);
/// The window is as it was before desks_enter(), and has this title.
void desks_leave(const char *title);
#else
enum { DESKS = 0 };
static inline void desks_enter(void) {}
static inline bool desks_settled(void) { return true; }
static inline bool desks_open(bool quiet) { return quiet && false; }
static inline bool desks_frame(void) { return false; }
static inline void desks_close(void) {}
static inline void desks_leave(const char *title) { (void)title; }
#endif

#endif
