/*
 * Plays a recording of the original game and compares: see Replay.m.
 */

/* Something that happens outside the game's state: a sound, or a game that is saved. */
void writeEvent(const char *format, ...);

/* Everything.m: puts the whole state of the game (State.h). */
void putEverything(void);
