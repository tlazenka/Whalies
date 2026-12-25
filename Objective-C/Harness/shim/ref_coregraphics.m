/*
 * Reference harness: CoreGraphics geometry.
 *
 * Plain IEEE double arithmetic in the textbook operation order.  The game
 * only ever inverts and concatenates pure translations and applies them to
 * points, for which every correct formulation gives the same bits.
 *
 * Two behaviours are Apple implementation details that the game sources do
 * not define; the harness (and the C port) fix them as follows:
 *   - CGRectContainsPoint: min edges inclusive, max edges exclusive.
 *   - CGRectIntersectsRect: rectangles that merely share an edge do not
 *     intersect.
 */
#import <CoreGraphics/CoreGraphics.h>

const CGPoint CGPointZero = { 0, 0 };
const CGSize CGSizeZero = { 0, 0 };
const CGRect CGRectZero = { { 0, 0 }, { 0, 0 } };
const CGRect CGRectNull = { { INFINITY, INFINITY }, { 0, 0 } };
const CGAffineTransform CGAffineTransformIdentity = { 1, 0, 0, 1, 0, 0 };

CGRect CGRectStandardize(CGRect r)
{
	if (r.size.width < 0) { r.origin.x += r.size.width; r.size.width = -r.size.width; }
	if (r.size.height < 0) { r.origin.y += r.size.height; r.size.height = -r.size.height; }
	return r;
}

bool CGRectIsNull(CGRect r) { return isinf(r.origin.x) || isinf(r.origin.y); }
bool CGRectIsEmpty(CGRect r) { return CGRectIsNull(r) || r.size.width == 0 || r.size.height == 0; }
bool CGRectEqualToRect(CGRect a, CGRect b)
{
	a = CGRectStandardize(a); b = CGRectStandardize(b);
	return a.origin.x == b.origin.x && a.origin.y == b.origin.y && a.size.width == b.size.width && a.size.height == b.size.height;
}

CGFloat CGRectGetMinX(CGRect r) { r = CGRectStandardize(r); return r.origin.x; }
CGFloat CGRectGetMidX(CGRect r) { r = CGRectStandardize(r); return r.origin.x + r.size.width / 2; }
CGFloat CGRectGetMaxX(CGRect r) { r = CGRectStandardize(r); return r.origin.x + r.size.width; }
CGFloat CGRectGetMinY(CGRect r) { r = CGRectStandardize(r); return r.origin.y; }
CGFloat CGRectGetMidY(CGRect r) { r = CGRectStandardize(r); return r.origin.y + r.size.height / 2; }
CGFloat CGRectGetMaxY(CGRect r) { r = CGRectStandardize(r); return r.origin.y + r.size.height; }
CGFloat CGRectGetWidth(CGRect r) { return fabs(r.size.width); }
CGFloat CGRectGetHeight(CGRect r) { return fabs(r.size.height); }

bool CGRectContainsPoint(CGRect r, CGPoint p)
{
	if (CGRectIsNull(r)) return false;
	r = CGRectStandardize(r);
	return p.x >= r.origin.x && p.x < r.origin.x + r.size.width &&
	       p.y >= r.origin.y && p.y < r.origin.y + r.size.height;
}

bool CGRectContainsRect(CGRect a, CGRect b)
{
	if (CGRectIsNull(a) || CGRectIsNull(b)) return false;
	a = CGRectStandardize(a); b = CGRectStandardize(b);
	return b.origin.x >= a.origin.x && b.origin.y >= a.origin.y &&
	       b.origin.x + b.size.width <= a.origin.x + a.size.width &&
	       b.origin.y + b.size.height <= a.origin.y + a.size.height;
}

bool CGRectIntersectsRect(CGRect a, CGRect b)
{
	if (CGRectIsNull(a) || CGRectIsNull(b)) return false;
	a = CGRectStandardize(a); b = CGRectStandardize(b);
	if (a.origin.x + a.size.width <= b.origin.x) return false;
	if (b.origin.x + b.size.width <= a.origin.x) return false;
	if (a.origin.y + a.size.height <= b.origin.y) return false;
	if (b.origin.y + b.size.height <= a.origin.y) return false;
	return true;
}

CGRect CGRectIntersection(CGRect a, CGRect b)
{
	if (!CGRectIntersectsRect(a, b)) return CGRectNull;
	a = CGRectStandardize(a); b = CGRectStandardize(b);
	CGFloat x1 = MAX(a.origin.x, b.origin.x), y1 = MAX(a.origin.y, b.origin.y);
	CGFloat x2 = MIN(a.origin.x + a.size.width, b.origin.x + b.size.width);
	CGFloat y2 = MIN(a.origin.y + a.size.height, b.origin.y + b.size.height);
	return CGRectMake(x1, y1, x2 - x1, y2 - y1);
}

CGRect CGRectUnion(CGRect a, CGRect b)
{
	if (CGRectIsNull(a)) return b;
	if (CGRectIsNull(b)) return a;
	a = CGRectStandardize(a); b = CGRectStandardize(b);
	CGFloat x1 = MIN(a.origin.x, b.origin.x), y1 = MIN(a.origin.y, b.origin.y);
	CGFloat x2 = MAX(a.origin.x + a.size.width, b.origin.x + b.size.width);
	CGFloat y2 = MAX(a.origin.y + a.size.height, b.origin.y + b.size.height);
	return CGRectMake(x1, y1, x2 - x1, y2 - y1);
}

CGRect CGRectInset(CGRect r, CGFloat dx, CGFloat dy)
{
	r = CGRectStandardize(r);
	return CGRectMake(r.origin.x + dx, r.origin.y + dy, r.size.width - 2 * dx, r.size.height - 2 * dy);
}

CGRect CGRectOffset(CGRect r, CGFloat dx, CGFloat dy)
{
	r.origin.x += dx; r.origin.y += dy;
	return r;
}

CGAffineTransform CGAffineTransformMake(CGFloat a, CGFloat b, CGFloat c, CGFloat d, CGFloat tx, CGFloat ty)
{
	CGAffineTransform t = { a, b, c, d, tx, ty };
	return t;
}

CGAffineTransform CGAffineTransformMakeTranslation(CGFloat tx, CGFloat ty) { return CGAffineTransformMake(1, 0, 0, 1, tx, ty); }
CGAffineTransform CGAffineTransformMakeScale(CGFloat sx, CGFloat sy) { return CGAffineTransformMake(sx, 0, 0, sy, 0, 0); }

CGAffineTransform CGAffineTransformMakeRotation(CGFloat angle)
{
	CGFloat s = sin(angle), c = cos(angle);
	return CGAffineTransformMake(c, s, -s, c, 0, 0);
}

CGAffineTransform CGAffineTransformConcat(CGAffineTransform t1, CGAffineTransform t2)
{
	CGAffineTransform t;
	t.a = t1.a * t2.a + t1.b * t2.c;
	t.b = t1.a * t2.b + t1.b * t2.d;
	t.c = t1.c * t2.a + t1.d * t2.c;
	t.d = t1.c * t2.b + t1.d * t2.d;
	t.tx = t1.tx * t2.a + t1.ty * t2.c + t2.tx;
	t.ty = t1.tx * t2.b + t1.ty * t2.d + t2.ty;
	return t;
}

CGAffineTransform CGAffineTransformTranslate(CGAffineTransform t, CGFloat tx, CGFloat ty)
{
	return CGAffineTransformConcat(CGAffineTransformMakeTranslation(tx, ty), t);
}

CGAffineTransform CGAffineTransformScale(CGAffineTransform t, CGFloat sx, CGFloat sy)
{
	return CGAffineTransformConcat(CGAffineTransformMakeScale(sx, sy), t);
}

CGAffineTransform CGAffineTransformRotate(CGAffineTransform t, CGFloat angle)
{
	return CGAffineTransformConcat(CGAffineTransformMakeRotation(angle), t);
}

CGAffineTransform CGAffineTransformInvert(CGAffineTransform t)
{
	CGFloat det = t.a * t.d - t.b * t.c;
	if (det == 0) return t;
	CGAffineTransform r;
	r.a = t.d / det;
	r.b = -t.b / det;
	r.c = -t.c / det;
	r.d = t.a / det;
	r.tx = (t.c * t.ty - t.d * t.tx) / det;
	r.ty = (t.b * t.tx - t.a * t.ty) / det;
	return r;
}

bool CGAffineTransformIsIdentity(CGAffineTransform t)
{
	return t.a == 1 && t.b == 0 && t.c == 0 && t.d == 1 && t.tx == 0 && t.ty == 0;
}

bool CGAffineTransformEqualToTransform(CGAffineTransform t1, CGAffineTransform t2)
{
	return t1.a == t2.a && t1.b == t2.b && t1.c == t2.c && t1.d == t2.d && t1.tx == t2.tx && t1.ty == t2.ty;
}

CGPoint CGPointApplyAffineTransform(CGPoint p, CGAffineTransform t)
{
	CGPoint r;
	r.x = t.a * p.x + t.c * p.y + t.tx;
	r.y = t.b * p.x + t.d * p.y + t.ty;
	return r;
}

CGSize CGSizeApplyAffineTransform(CGSize s, CGAffineTransform t)
{
	CGSize r;
	r.width = t.a * s.width + t.c * s.height;
	r.height = t.b * s.width + t.d * s.height;
	return r;
}

CGRect CGRectApplyAffineTransform(CGRect r, CGAffineTransform t)
{
	r = CGRectStandardize(r);
	CGPoint p[4] = {
		CGPointApplyAffineTransform(CGPointMake(r.origin.x, r.origin.y), t),
		CGPointApplyAffineTransform(CGPointMake(r.origin.x + r.size.width, r.origin.y), t),
		CGPointApplyAffineTransform(CGPointMake(r.origin.x, r.origin.y + r.size.height), t),
		CGPointApplyAffineTransform(CGPointMake(r.origin.x + r.size.width, r.origin.y + r.size.height), t),
	};
	CGFloat x1 = p[0].x, x2 = p[0].x, y1 = p[0].y, y2 = p[0].y;
	for (int i = 1; i < 4; i++) {
		if (p[i].x < x1) x1 = p[i].x;
		if (p[i].x > x2) x2 = p[i].x;
		if (p[i].y < y1) y1 = p[i].y;
		if (p[i].y > y2) y2 = p[i].y;
	}
	return CGRectMake(x1, y1, x2 - x1, y2 - y1);
}

NSString *NSStringFromCGPoint(CGPoint p) { return [NSString stringWithFormat:@"{%g, %g}", p.x, p.y]; }
NSString *NSStringFromCGSize(CGSize s) { return [NSString stringWithFormat:@"{%g, %g}", s.width, s.height]; }
NSString *NSStringFromCGRect(CGRect r) { return [NSString stringWithFormat:@"{{%g, %g}, {%g, %g}}", r.origin.x, r.origin.y, r.size.width, r.size.height]; }

/* "{a, b}" / "{{a, b}, {c, d}}": pull out up to four numbers, ignoring the punctuation. */
static int scan_numbers(NSString *s, double out[4])
{
	const char *p = [s UTF8String];
	int n = 0;
	while (*p && n < 4) {
		if ((*p >= '0' && *p <= '9') || *p == '-' || *p == '+' || *p == '.') {
			char *e;
			out[n++] = strtod(p, &e);
			if (e == p) break;
			p = e;
		} else {
			p++;
		}
	}
	return n;
}

CGPoint CGPointFromString(NSString *s)
{
	double v[4] = { 0, 0, 0, 0 };
	if (!s || scan_numbers(s, v) < 2) return CGPointZero;
	return CGPointMake(v[0], v[1]);
}

CGSize CGSizeFromString(NSString *s)
{
	double v[4] = { 0, 0, 0, 0 };
	if (!s || scan_numbers(s, v) < 2) return CGSizeZero;
	return CGSizeMake(v[0], v[1]);
}

CGRect CGRectFromString(NSString *s)
{
	double v[4] = { 0, 0, 0, 0 };
	if (!s || scan_numbers(s, v) < 4) return CGRectZero;
	return CGRectMake(v[0], v[1], v[2], v[3]);
}
