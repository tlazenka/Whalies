#include "ccMath.h"

#include <math.h>

/* ---- random() ---------------------------------------------------------- */

enum { DEGREE = 31, SEPARATION = 3 };

unsigned long ccRandomCount = 0;

/* An additive feedback generator, x[n] = x[n - 31] + x[n - 3], started from seed 1. */
static uint32_t next(void)
{
	static uint32_t state[DEGREE];
	static int at = -1;

	if (at < 0) {
		int32_t word = 1;

		for (int i = 0; i < DEGREE; i++) {
			state[i] = (uint32_t)word;
			word = (int32_t)(16807LL * word % 2147483647);
		}
		at = 0;
		for (int i = 0; i < 10 * DEGREE; i++)
			next();
	}

	uint32_t *newest = &state[(at + SEPARATION) % DEGREE];

	*newest += state[at];
	at = (at + 1) % DEGREE;
	return *newest;
}

long ccRandom(void)
{
	ccRandomCount++;
	return next() >> 1;
}

/* ---- rand() ------------------------------------------------------------ */

static uint32_t randState = 1;

void ccSrand(unsigned int seed)
{
	randState = seed;
}

/* Park and Miller's "minimal standard" */
int ccRand(void)
{
	if (randState == 0)
		randState = 123459876;
	randState = (uint32_t)(16807ULL * randState % 0x7FFFFFFF);
	return (int)randState;
}

/* ---- sine and cosine ----------------------------------------------------
 * In double precision: the quadrant is taken off with pi/2 in two pieces, the rest goes through the polynomials of
 * FreeBSD's msun, and the result is rounded once. sinf() of the C library may be off in the last bit.
 *
 * About the polynomials (k_sin.c and k_cos.c):
 * Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.
 * Developed at SunSoft, a Sun Microsystems, Inc. business.
 * Permission to use, copy, modify, and distribute this software is freely granted, provided that this notice is
 * preserved. */

static double sine(double x)
{
	double z = x * x;
	double r = 8.33333333332248946124e-03 + z * (-1.98412698298579493134e-04 + z * (2.75573137070700676789e-06 +
	    z * (-2.50507602534068634195e-08 + z * 1.58969099521155010221e-10)));

	return x + z * x * (-1.66666666666666324348e-01 + z * r);
}

static double cosine(double x)
{
	double z = x * x;
	double r = z * (4.16666666666666019037e-02 + z * (-1.38888888888741095749e-03 + z * (2.48015872894767294178e-05 +
	    z * (-2.75573143513906633035e-07 + z * (2.08757232129817482790e-09 + z * -1.13596475577881948265e-11)))));
	double half = 0.5 * z, w = 1.0 - half;

	return w + (((1.0 - w) - half) + z * r);
}

static float sineOfQuadrant(double x, int quadrant)
{
	if (!isfinite(x))
		return NAN;

	double n = floor(x * 6.36619772367581382433e-01 + 0.5);
	double rest = (x - n * 1.57079632673412561417e+00) - n * 6.07710050650619224932e-11;

	quadrant += (int)(n - 4.0 * floor(n * 0.25));
	return (float)((quadrant & 2 ? -1.0 : 1.0) * (quadrant & 1 ? cosine(rest) : sine(rest)));
}

float ccSinf(float x)
{
	return sineOfQuadrant(x, 0);
}

float ccCosf(float x)
{
	return sineOfQuadrant(x, 1);
}
