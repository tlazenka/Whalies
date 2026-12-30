/* How a test here says what is wrong */
#ifndef WHALEY_CHECK_H
#define WHALEY_CHECK_H

#include <stdio.h>

static int checks, failures;

#define CHECK(good, ...) \
    do { \
        checks++; \
        if (!(good)) { \
            failures++; \
            fprintf(stderr, "%s:%d: ", __FILE__, __LINE__); \
            fprintf(stderr, __VA_ARGS__); \
            fprintf(stderr, "\n"); \
        } \
    } while (0)

static int checked(const char *what)
{
    if (failures) fprintf(stderr, "%s: %d of %d checks failed\n", what, failures, checks);
    else printf("%s: %d checks\n", what, checks);
    return failures ? 1 : 0;
}

#endif
