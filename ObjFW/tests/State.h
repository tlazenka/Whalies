/*
 * The state of the game as the recordings have it: names and values, of which each step has the ones that changed.
 */
#include <stddef.h>

/* A name is put together from the groups it is in and its own: "s0." and "hud." and "x". */
void beginGroup(const char *format, ...);
void endGroup(void);

void putInteger(const char *name, long value);
void putDouble(const char *name, double value);
void putFloat(const char *name, float value);
void putText(const char *name, const char *format, ...);

/* Everything has been put. Writes the lines for what has changed since the last time: "S name=value", or "S -name" if
 * it isn't there any more. */
void endState(void (*write)(const char *format, ...));
