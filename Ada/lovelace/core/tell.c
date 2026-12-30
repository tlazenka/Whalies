/*
 * Asking the log from a terminal (see tell.h).
 */
#if !defined(_POSIX_C_SOURCE) && !defined(__APPLE__)
#define _POSIX_C_SOURCE 200809L                    /* fileno() and nanosleep() */
#endif
#include "tell.h"

#include <time.h>
#include <unistd.h>

#include "ask.h"

/* A value stays on its line, and in its column. */
static void write_value(FILE *to, const char *s, bool last)
{
    for (; s && *s; s++) putc(*s == '\t' || *s == '\n' || *s == '\r' ? ' ' : *s, to);
    putc(last ? '\n' : '\t', to);
}

static void write_row(void *context, sqlite3_stmt *st, bool names)
{
    const int n = sqlite3_column_count(st);
    for (int i = 0; i < n; i++) write_value(context, names ? sqlite3_column_name(st, i) : (const char *)sqlite3_column_text(st, i), i == n - 1);
}

int tell(sqlite3 *db, const char *sql, double every, FILE *to)
{
    const struct timespec pause = {(time_t)every, (long)((every - (double)(time_t)every) * 1e9)};
    answer a = {0};
    int status;
    setvbuf(to, NULL, _IOFBF, 1 << 16);            /* A terminal gets it in one piece. */
    for (;;) {
        if (every > 0 && isatty(fileno(to))) fputs("\033[H\033[2J", to);
        ask_all(db, sql, write_row, to, &a);
        fflush(to);
        status = a.good ? 0 : 1;
        if (!a.good) fprintf(stderr, "%s\n%s%s", a.error, a.advice, a.advice[0] ? "\n" : "");
        if (every <= 0 || !a.good || ferror(to)) break;
        nanosleep(&pause, NULL);
    }
    answer_free(&a);
    return status;
}
