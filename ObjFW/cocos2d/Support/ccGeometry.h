/*
 * Points, sizes, rectangles and transforms, which on iOS are CoreGraphics'.
 *
 * ObjFW has OFPoint, OFSize and OFRect, but with float members, and CGFloat is a double on every iPhone since the
 * 5s. The game's positions depend on that, so these are doubles.
 */
#import <ObjFW/ObjFW.h>

typedef struct CCPoint { double x, y; } CCPoint;
typedef struct CCSize { double width, height; } CCSize;
typedef struct CCRect { CCPoint origin; CCSize size; } CCRect;
/* x' = a*x + c*y + tx, y' = b*x + d*y + ty */
typedef struct CCAffineTransform { double a, b, c, d, tx, ty; } CCAffineTransform;

extern const CCPoint CCPointZero;
extern const CCSize CCSizeZero;
extern const CCRect CCRectZero;
extern const CCAffineTransform CCAffineTransformIdentity;

static inline CCPoint CCPointMake(double x, double y) { return (CCPoint){ x, y }; }
static inline CCSize CCSizeMake(double width, double height) { return (CCSize){ width, height }; }
static inline CCRect CCRectMake(double x, double y, double width, double height) { return (CCRect){ { x, y }, { width, height } }; }
static inline BOOL CCPointEqualToPoint(CCPoint a, CCPoint b) { return a.x == b.x && a.y == b.y; }
static inline BOOL CCSizeEqualToSize(CCSize a, CCSize b) { return a.width == b.width && a.height == b.height; }

/* A rectangle contains its left and bottom edges, and not its right and top ones. */
BOOL CCRectContainsPoint(CCRect rect, CCPoint point);
/* Rectangles that only share an edge do not intersect. */
BOOL CCRectIntersectsRect(CCRect a, CCRect b);

static inline CCAffineTransform CCAffineTransformMake(double a, double b, double c, double d, double tx, double ty)
{
	return (CCAffineTransform){ a, b, c, d, tx, ty };
}
/* first t1, then t2 */
CCAffineTransform CCAffineTransformConcat(CCAffineTransform t1, CCAffineTransform t2);
CCAffineTransform CCAffineTransformInvert(CCAffineTransform t);
CCPoint CCPointApplyAffineTransform(CCPoint point, CCAffineTransform t);

/* cocos2d's own helpers, from CGPointExtension.h: Copyright (c) 2007 Scott Lembcke, (c) 2010 Lam Pham. */
#define ccp(X, Y) CCPointMake((X), (Y))
static inline CCPoint ccpAdd(CCPoint a, CCPoint b) { return ccp(a.x + b.x, a.y + b.y); }
static inline CCPoint ccpSub(CCPoint a, CCPoint b) { return ccp(a.x - b.x, a.y - b.y); }
static inline CCPoint ccpMult(CCPoint a, double s) { return ccp(a.x * s, a.y * s); }
double ccpLength(CCPoint v);
CCPoint ccpNormalize(CCPoint v);
