#import "ccGeometry.h"

const CCPoint CCPointZero = { 0, 0 };
const CCSize CCSizeZero = { 0, 0 };
const CCRect CCRectZero = { { 0, 0 }, { 0, 0 } };
const CCAffineTransform CCAffineTransformIdentity = { 1, 0, 0, 1, 0, 0 };

/* A negative size goes the other way from the origin. */
static CCRect standardized(CCRect r)
{
	if (r.size.width < 0) {
		r.origin.x += r.size.width;
		r.size.width = -r.size.width;
	}
	if (r.size.height < 0) {
		r.origin.y += r.size.height;
		r.size.height = -r.size.height;
	}
	return r;
}

BOOL CCRectContainsPoint(CCRect rect, CCPoint point)
{
	rect = standardized(rect);
	return point.x >= rect.origin.x && point.x < rect.origin.x + rect.size.width &&
	    point.y >= rect.origin.y && point.y < rect.origin.y + rect.size.height;
}

BOOL CCRectIntersectsRect(CCRect a, CCRect b)
{
	a = standardized(a);
	b = standardized(b);
	return a.origin.x + a.size.width > b.origin.x && b.origin.x + b.size.width > a.origin.x &&
	    a.origin.y + a.size.height > b.origin.y && b.origin.y + b.size.height > a.origin.y;
}

CCAffineTransform CCAffineTransformConcat(CCAffineTransform t1, CCAffineTransform t2)
{
	return CCAffineTransformMake(t1.a * t2.a + t1.b * t2.c, t1.a * t2.b + t1.b * t2.d,
	    t1.c * t2.a + t1.d * t2.c, t1.c * t2.b + t1.d * t2.d,
	    t1.tx * t2.a + t1.ty * t2.c + t2.tx, t1.tx * t2.b + t1.ty * t2.d + t2.ty);
}

CCAffineTransform CCAffineTransformInvert(CCAffineTransform t)
{
	double determinant = t.a * t.d - t.b * t.c;

	if (determinant == 0)
		return t;
	return CCAffineTransformMake(t.d / determinant, -t.b / determinant, -t.c / determinant, t.a / determinant,
	    (t.c * t.ty - t.d * t.tx) / determinant, (t.b * t.tx - t.a * t.ty) / determinant);
}

CCPoint CCPointApplyAffineTransform(CCPoint point, CCAffineTransform t)
{
	return ccp(t.a * point.x + t.c * point.y + t.tx, t.b * point.x + t.d * point.y + t.ty);
}

/* In single precision, as cocos2d has it. */
double ccpLength(CCPoint v)
{
	return sqrtf(v.x * v.x + v.y * v.y);
}

CCPoint ccpNormalize(CCPoint v)
{
	return ccpMult(v, 1.0f / ccpLength(v));
}
