/* Reference harness: sinf() and cosf().
 *
 * C libraries disagree in the last bit of these (and glibc picks its routine
 * by processor), so the harness does not use the host's.  It works them out
 * in double precision, from their series, and rounds once: that is the
 * correctly rounded result for all but a few arguments in a billion, and
 * what Apple's library aims for too.  Every port has functions of its own
 * that come to the same floats (the portable core's are in C/core/wy_trig.c). */

/* sin x = x - x^3/3! + x^5/5! - ..., from the inside out: for |x| <= pi/4,
 * where the first term that is left out is less than 1e-19 */
static double sine_series(double x)
{
	double sum = 1;
	for (int n = 17; n > 1; n -= 2) sum = 1 - x * x / (n * (n - 1)) * sum;
	return x * sum;
}

/* cos x = 1 - x^2/2! + x^4/4! - ... */
static double cosine_series(double x)
{
	double sum = 1;
	for (int n = 18; n > 0; n -= 2) sum = 1 - x * x / (n * (n - 1)) * sum;
	return sum;
}

/* The sine of x and a number of quarter turns */
static double sine(double x, int quarters)
{
	/* half of pi in two parts, the first short enough for exact multiples */
	const double half_pi = 1.57079632673412561417, more = 6.07710050650619224932e-11;
	if (x != x || x - x != 0) return x - x;           /* not a number, or infinite */
	double turns = x / half_pi;
	long n = (long)(turns < 0 ? turns - 0.5 : turns + 0.5);
	x = (x - n * half_pi) - n * more;
	switch ((n + quarters) & 3) {
	case 0: return sine_series(x);
	case 1: return cosine_series(x);
	case 2: return -sine_series(x);
	default: return -cosine_series(x);
	}
}

float sinf(float x) { return (float)sine(x, 0); }
float cosf(float x) { return (float)sine(x, 1); }

/* compilers like to merge a sinf/cosf pair into this GNU extension */
void sincosf(float x, float *s, float *c)
{
	*s = sinf(x);
	*c = cosf(x);
}

/* The double-precision pair has one caller: the perspective projection the
 * director builds when it is given its view, which the app delegate
 * replaces with the 2D projection before anything is drawn or touched.
 * The result never reaches the game, so a host-independent stand-in will do. */
double sin(double x) { return (double)sinf((float)x); }
double cos(double x) { return (double)cosf((float)x); }

/* Every other inexact function of the C library that the original sources
 * mention is out of reach of the game (eased actions, 3D effects, the
 * perspective projection).  Should a scenario ever reach one, the recording
 * stops here rather than depend on the host's library. */
extern void _ref_fatal(const char *fmt, ...) __attribute__((noreturn));

#define UNREACHED1(type, name) type name(type x) { (void)x; _ref_fatal("the game called " #name "(), which the harness does not define"); }
#define UNREACHED2(type, name) type name(type x, type y) { (void)x; (void)y; _ref_fatal("the game called " #name "(), which the harness does not define"); }

UNREACHED1(float, tanf)
UNREACHED1(float, acosf)
UNREACHED1(float, asinf)
UNREACHED1(float, atanf)
UNREACHED2(float, atan2f)
UNREACHED2(float, powf)
UNREACHED1(float, expf)
UNREACHED1(float, logf)
UNREACHED1(double, tan)
UNREACHED2(double, atan2)
UNREACHED2(double, pow)
UNREACHED1(double, exp)
UNREACHED1(double, log)
