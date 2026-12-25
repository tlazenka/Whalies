/*
 * Whaley portable core -- sinf() and cosf().
 *
 * cocos2d calls the C library's single-precision sine and cosine: for the
 * direction of every dust particle, and for the transform of a rotated
 * node.  C libraries differ in the last bit of those results (and one of
 * them picks a different routine depending on the processor it finds), which
 * would make the game's state depend on where it runs.
 *
 * These two functions give every platform the same answer: the sine or
 * cosine is computed in double precision -- a quadrant reduction with pi/2
 * in two pieces and the classic polynomial kernels of FreeBSD's msun, here
 * in their simplest form -- and rounded once to float.  For the arguments
 * that occur (a few turns at most) that is the correctly rounded result in
 * all but astronomically rare cases, which is also what Apple's library
 * aims for.  The reference harness has functions of its own in place of its
 * C library's (Objective-C/Harness/shim/ref_trig.c).  They give the same float
 * for every argument up to 1000 either way, but for the sign of sin(-0).
 */
#include <math.h>

float wy_sinf(float x);
float wy_cosf(float x);

/* sin(x) for |x| <= pi/4 */
static double kernel_sin(double x)
{
	static const double
		S1 = -1.66666666666666324348e-01,
		S2 = 8.33333333332248946124e-03,
		S3 = -1.98412698298579493134e-04,
		S4 = 2.75573137070700676789e-06,
		S5 = -2.50507602534068634195e-08,
		S6 = 1.58969099521155010221e-10;
	double z = x * x;
	double v = z * x;
	double r = S2 + z * (S3 + z * (S4 + z * (S5 + z * S6)));
	return x + v * (S1 + z * r);
}

/* cos(x) for |x| <= pi/4 */
static double kernel_cos(double x)
{
	static const double
		C1 = 4.16666666666666019037e-02,
		C2 = -1.38888888888741095749e-03,
		C3 = 2.48015872894767294178e-05,
		C4 = -2.75573143513906633035e-07,
		C5 = 2.08757232129817482790e-09,
		C6 = -1.13596475577881948265e-11;
	double z = x * x;
	double r = z * (C1 + z * (C2 + z * (C3 + z * (C4 + z * (C5 + z * C6)))));
	double hz = 0.5 * z;
	double w = 1.0 - hz;
	return w + (((1.0 - w) - hz) + z * r);
}

/* x = n * pi/2 + r with |r| <= pi/4 (about); returns n mod 4 */
static int reduce(double x, double *r)
{
	static const double
		invpio2 = 6.36619772367581382433e-01,
		pio2_1 = 1.57079632673412561417e+00,      /* the first 33 bits of pi/2 */
		pio2_1t = 6.07710050650619224932e-11;     /* pi/2 - pio2_1 */
	double fn = floor(x * invpio2 + 0.5);
	*r = (x - fn * pio2_1) - fn * pio2_1t;
	/* fn mod 4 without leaving the range of exact integers */
	double q = fn - 4.0 * floor(fn * 0.25);
	return (int)q;
}

static double sin_cos(double x, int want_cos)
{
	double r;
	if (!(x == x) || x - x != 0) return x - x;      /* NaN or infinity */
	int n = reduce(x, &r) + want_cos;
	switch (n & 3) {
	case 0: return kernel_sin(r);
	case 1: return kernel_cos(r);
	case 2: return -kernel_sin(r);
	default: return -kernel_cos(r);
	}
}

float wy_sinf(float x) { return (float)sin_cos((double)x, 0); }
float wy_cosf(float x) { return (float)sin_cos((double)x, 1); }
