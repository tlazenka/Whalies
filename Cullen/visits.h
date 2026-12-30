/*
 * Who has been at the shelf before: a few visits in the log, so that there is something to ask about when somebody comes for the first time.
 *
 * The readers are made up, and visits.txt has what they do. What they look for is looked for on the shelf, and what the log says that they
 * have found is what is there.
 */
#ifndef CULLEN_VISITS_H
#define CULLEN_VISITS_H

#include <stdbool.h>

#include <sqlite3.h>

/* Whether they are in this log already */
bool visits_there(sqlite3 *log);

/* All of them, or none, for which the standard error has the reason. The shelf has to be beside the log, and `game` described in it. They
 * have just been there: if something else is in the log from meanwhile, they come after that, and in less time.
 *
 * Whoever has looked for something there already did so when the log didn't say yet what the index was asked. It says that then, too.
 *
 * With `part` it is the other log, in which not everybody has done all of that, and some numbers are not what the shelf has. */
bool visits_add(sqlite3 *log, const char *game, const char *visits, bool part);

#endif
