/*
 * The PC in a window, by raylib: its picture, and its keyboard.
 *
 * All keys of this keyboard are keys of that one. One of them can also press another: with "space=ctrl" the space bar presses Ctrl as well.
 */
#ifndef DEMANDADA_WINDOW_H
#define DEMANDADA_WINDOW_H

#include "engine.h"

/* False: there are no such keys, or this is not how it is written. */
bool window_key(const char *from_to);

/* Runs the program until it is over, or somebody has closed the window, or after so many pictures, if `most` isn't 0. */
void window_run(engine *e, const char *title, long most);

#endif
