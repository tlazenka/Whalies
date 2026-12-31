/*
 * What the font "Xerox Star" doesn't have (see star.h).
 */
#include "star.h"

#include <stddef.h>

static const struct { int codepoint; signed char left, top, next; const char *dots; } letters[] = {
    {'\'', 0, 9, 3, "#/#/#/"},
    {0x2019, 0, 8, 4, ".##/.#./#../"},             /* the quotes that the font has are two of these */
    {0x2018, 0, 8, 4, "..#/.#./##./"},
    {0x201a, -1, 0, 4, "..#/.#./#../"},
    {';', -1, 5, 4, "..#/..#/.../.../.../..#/.#./#../"},
    {'?', 0, 7, 7, ".###./#...#/....#/...#./..#../...../..#../..#../"},
    {'=', 0, 4, 8, "######/....../######/"},
    {'+', 0, 5, 7, "..#../..#../#####/..#../..#../"},
    {'_', 0, -1, 6, "#####/"},
    {'%', 0, 7, 10, ".##....#/#..#..#./.##..#../....#.../...#..../..#..##./.#..#..#/#....##./"},
    {'#', 0, 7, 9, "..#..#./..#..#./#######/..#..#./.#..#../#######/.#..#../.#..#../"},
    {'@', 0, 7, 11, "..#####../.#.....#./#..##.#.#/#.#..##.#/#.#...#.#/#.#..##.#/#..##.##./.#......./..#####../"},
    {'^', 0, 8, 7, "..#../.#.#./#...#/"},
    {'`', 0, 8, 4, "#./.#/"},
    {'\\', 0, 8, 5, "#../#../#../.#./.#./.#./..#/..#/..#/"},
    {'{', 0, 8, 5, "..#/.#./.#./.#./.#./#../.#./.#./.#./.#./..#/"},           /* The font has a place for this one, and nothing in it. */
    {'}', 0, 8, 5, "#../.#./.#./.#./.#./..#/.#./.#./.#./.#./#../"},
    {0x2014, 0, 3, 12, "##########/"},
    {0x2013, 0, 3, 10, "########/"},
    {0x2010, 0, 3, 8, "######/"},
    {0x2026, 0, 0, 9, "#..#..#/#..#..#/"},
    {0xb7, 0, 4, 3, "#/#/"},
    {0x2022, 0, 4, 5, ".#./###/.#./"},
    {0x2190, 0, 5, 10, "..#...../.#....../########/.#....../..#...../"},
    {0x2192, 0, 5, 10, ".....#../......#./########/......#./.....#../"},
    {0x2191, 0, 7, 7, "..#../.###./#.#.#/..#../..#../..#../..#../..#../"},
    {0x2193, 0, 7, 7, "..#../..#../..#../..#../..#../#.#.#/.###./..#../"},
    {0x266a, 0, 8, 8, "...#../...##./...#.#/...#.#/...#../...#../.###../####../.##.../"},
    {0xb0, 0, 8, 5, ".#./#.#/.#./"},
    {0xd7, 0, 5, 7, "#...#/.#.#./..#../.#.#./#...#/"},
    {0x2265, 0, 7, 7, "#..../.##../...##/.##../#..../...../#####/"},
    {0x2264, 0, 7, 7, "....#/..##./##.../..##./....#/...../#####/"},
    {0xa3, 0, 7, 7, "..##./.#..#/.#.../####./.#.../.#.../.#..#/#.##./"},
    {0xa7, 0, 8, 7, ".####/#..../.##../#..#./#...#/.#..#/..##./....#/####./"},
    {0xe6, 0, 5, 11, ".###.###./....#...#/.########/#...#..../#...#..../.###.####/"},
    {0x153, 0, 5, 11, ".###.###./#...#...#/#...#####/#...#..../#...#..../.###.####/"},
    {0xc6, 0, 7, 12, "....######/...#.#..../...#.#..../..#..####./..#..#..../.#####..../.#...#..../#....#####/"},
    {0x152, 0, 7, 13, "..#########/.#...#...../#....#...../#....#####./#....#...../#....#...../.#...#...../..#########/"},
    {0xdf, 0, 7, 7, ".##../#..#./#..#./#.#../#..#./#...#/#...#/#.##./"},
    {0x131, 0, 5, 3, "#/#/#/#/#/#/"},              /* an i without its dot, for those that have something else above them */
    {0x3c2, 0, 5, 6, ".####/#..../#..../#..../.###./....#/...#./"},                       /* a sigma, as it is at the end of a word */
};

/* The accents, as they stand above a small letter. Above a capital they are two dots higher. Some Greek letters are Latin ones without any. */
typedef enum { GRAVE, ACUTE, CIRCUMFLEX, TILDE, DOTS, RING, CEDILLA, NONE } accent;
static const struct { signed char top; const char *dots; } accents[] = {
    {8, "#./.#/"}, {8, ".#/#./"}, {8, ".#./#.#/"}, {8, ".#.#/#.#./"}, {7, "#.#/"}, {9, ".#./#.#/.#./"}, {-1, ".#/##/"}, {0, ""}};

static const struct { short codepoint; char under, accent; } with_accents[] = {
    {0xc0, 'A', GRAVE}, {0xc1, 'A', ACUTE}, {0xc2, 'A', CIRCUMFLEX}, {0xc3, 'A', TILDE}, {0xc4, 'A', DOTS}, {0xc5, 'A', RING}, {0xc7, 'C', CEDILLA},
    {0xc8, 'E', GRAVE}, {0xc9, 'E', ACUTE}, {0xca, 'E', CIRCUMFLEX}, {0xcb, 'E', DOTS}, {0xcc, 'I', GRAVE}, {0xcd, 'I', ACUTE}, {0xce, 'I', CIRCUMFLEX},
    {0xcf, 'I', DOTS}, {0xd1, 'N', TILDE}, {0xd2, 'O', GRAVE}, {0xd3, 'O', ACUTE}, {0xd4, 'O', CIRCUMFLEX}, {0xd5, 'O', TILDE}, {0xd6, 'O', DOTS},
    {0xd9, 'U', GRAVE}, {0xda, 'U', ACUTE}, {0xdb, 'U', CIRCUMFLEX}, {0xdc, 'U', DOTS}, {0xe0, 'a', GRAVE}, {0xe1, 'a', ACUTE}, {0xe2, 'a', CIRCUMFLEX},
    {0xe3, 'a', TILDE}, {0xe4, 'a', DOTS}, {0xe5, 'a', RING}, {0xe7, 'c', CEDILLA}, {0xe8, 'e', GRAVE}, {0xe9, 'e', ACUTE}, {0xea, 'e', CIRCUMFLEX},
    {0xeb, 'e', DOTS}, {0xec, 'i', GRAVE}, {0xed, 'i', ACUTE}, {0xee, 'i', CIRCUMFLEX}, {0xef, 'i', DOTS}, {0xf1, 'n', TILDE}, {0xf2, 'o', GRAVE},
    {0xf3, 'o', ACUTE}, {0xf4, 'o', CIRCUMFLEX}, {0xf5, 'o', TILDE}, {0xf6, 'o', DOTS}, {0xf9, 'u', GRAVE}, {0xfa, 'u', ACUTE}, {0xfb, 'u', CIRCUMFLEX},
    {0xfc, 'u', DOTS}, {0xff, 'y', DOTS}, {0x3bd, 'v', NONE}, {0x3bf, 'o', NONE}, {0x1fe6, 'u', TILDE}};

static void measure(star_letter *it)
{
    int n = 0;
    it->wide = it->high = 0;
    for (const char *s = it->dots; *s; s++) {
        n = *s == '/' ? 0 : n + 1;
        it->high = (short)(it->high + (*s == '/'));
        if (n > it->wide) it->wide = (short)n;
    }
}

bool star_find(int codepoint, star_letter *it, int *under)
{
    *under = 0;
    if (codepoint == 0x2011) codepoint = 0x2010;
    if (codepoint == 0x2212) codepoint = 0x2013;
    for (size_t i = 0; i < sizeof letters / sizeof *letters; i++) {
        if (letters[i].codepoint != codepoint) continue;
        *it = (star_letter){letters[i].left, letters[i].top, 0, 0, letters[i].next, letters[i].dots};
        measure(it);
        return true;
    }
    for (size_t i = 0; i < sizeof with_accents / sizeof *with_accents; i++) {
        const int a = with_accents[i].accent, letter = with_accents[i].under;
        if (with_accents[i].codepoint != codepoint) continue;
        *it = (star_letter){0, (short)(accents[a].top + (letter < 'a' && a != CEDILLA ? 2 : 0)), 0, 0, 0, accents[a].dots};
        measure(it);
        *under = letter == 'i' ? 0x131 : letter;
        return true;
    }
    return false;
}
