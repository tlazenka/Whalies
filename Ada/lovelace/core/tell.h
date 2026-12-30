/*
 * Asking the log from a terminal, and not at the desk: the same statement gives the same there, but all of the rows, as other programs read them.
 */
#ifndef ADA_TELL_H
#define ADA_TELL_H

#include <stdio.h>

#include <sqlite3.h>

/* A line with the names of the columns, and one for each row, with a tab between two values. What is wrong with the statement goes to the standard
 * error, with the advice. With `every` over 0 it is asked again every so many seconds, and a terminal is cleared before. Returns what the program
 * is to return: 0, or 1 if the statement hasn't run. */
int tell(sqlite3 *db, const char *sql, double every, FILE *to);

#endif
