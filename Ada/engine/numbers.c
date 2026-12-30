/*
 * Calculating with 64 bits (see inside.h). The machine does it this way, and so does the translator with what is known before a program runs.
 */
#include "inside.h"

bool number_add(int64_t x, int64_t y, int64_t *n)
{
	if (y > 0 ? x > INT64_MAX - y : x < INT64_MIN - y) return false;
	*n = x + y;
	return true;
}

bool number_subtract(int64_t x, int64_t y, int64_t *n)
{
	if (y < 0 ? x > INT64_MAX + y : x < INT64_MIN + y) return false;
	*n = x - y;
	return true;
}

bool number_multiply(int64_t x, int64_t y, int64_t *n)
{
	if (x > 0 ? (y > 0 ? x > INT64_MAX / y : y < INT64_MIN / x)
	          : (y > 0 ? x < INT64_MIN / y : x < 0 && y < INT64_MAX / x)) return false;
	*n = x * y;
	return true;
}

/* C leaves out what is behind the point, as Ada does. */
bool number_divide(int64_t x, int64_t y, int64_t *n)
{
	if (y == 0 || (x == INT64_MIN && y == -1)) return false;
	*n = x / y;
	return true;
}

/* What is left over then has the sign of x. */
bool number_rem(int64_t x, int64_t y, int64_t *n)
{
	if (y == 0) return false;
	*n = y == -1 ? 0 : x % y;              /* the smallest number by -1 is too much for some processors */
	return true;
}

/* And here it has the sign of y. */
bool number_mod(int64_t x, int64_t y, int64_t *n)
{
	if (!number_rem(x, y, n)) return false;
	if (*n != 0 && (*n < 0) != (y < 0)) *n += y;
	return true;
}
