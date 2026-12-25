// A minimal test harness: CHECK records a failure with its location and keeps going.

#ifndef STADIUM_CHECK_H
#define STADIUM_CHECK_H

#include <stdio.h>

#include "stadium/stadium.h"

extern int check_failures, check_count;
/// The repository's Whale-Clooney/Tests folder, where the Swift test fixtures live.
extern const char *fixtures_root;

#define CHECK(cond, ...)                                         \
    do {                                                         \
        check_count++;                                           \
        if (!(cond)) {                                           \
            check_failures++;                                    \
            fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__); \
            fprintf(stderr, __VA_ARGS__);                        \
            fputc('\n', stderr);                                 \
        }                                                        \
    } while (0)

/// Loads Whale-Clooney/Tests/<relative>; fails the run if it cannot.
sc_json *load_fixture(const char *relative);

/// Values from a fixture array of integers.
int64_t fixture_int(const sc_json *array, int i);

void test_base(void);
void test_kart(void);
void test_crowd(void);
void test_ballgame(void);
void test_game(void);
void test_controls(void);
void test_record(void);
void test_rules(void);

#endif
