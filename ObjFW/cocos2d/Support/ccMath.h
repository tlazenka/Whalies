/*
 * What the game's state depends on and every C library does differently.
 */
#include <stdint.h>

/* random() as BSD's and glibc's C libraries have it when nobody calls srandom(): the game never does. */
long ccRandom(void);
/* how often the game has asked for a number */
extern unsigned long ccRandomCount;

/* rand() as Apple's C library has it. cocos2d shuffles the tiles of a scene change with it, seeded with 0 each time. */
int ccRand(void);
void ccSrand(unsigned int seed);

/* The sine and cosine of a float, correctly rounded. */
float ccSinf(float x);
float ccCosf(float x);
