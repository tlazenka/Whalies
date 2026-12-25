/*
 * What a frame looks like: this takes the place of cocos2d's OpenGL calls.
 * MIT licence: see LICENSE.
 */
#import "CCDrawList.h"

@implementation CCDrawList

@synthesize draws = _draws, count = _count;

-(void) dealloc
{
	OFFreeMemory(_draws);
	OFFreeMemory(_transforms);
	[super dealloc];
}

-(void) removeAllDraws
{
	_count = 0;
	_depth = 0;
}

-(void) pushTransform:(CCAffineTransform)transform
{
	if( _depth == _maxDepth ) {
		_maxDepth = _maxDepth ? _maxDepth * 2 : 16;
		_transforms = OFResizeMemory(_transforms, _maxDepth, sizeof(CCAffineTransform));
	}
	CCAffineTransform parent = _depth ? _transforms[_depth - 1] : CCAffineTransformIdentity;
	_transforms[_depth++] = CCAffineTransformConcat(transform, parent);
}

-(void) popTransform
{
	_depth--;
}

-(CCDraw *) addDraw:(CCDrawKind)kind from:(CCNode *)node
{
	if( _count == _capacity ) {
		_capacity = _capacity ? _capacity * 2 : 256;
		_draws = OFResizeMemory(_draws, _capacity, sizeof(CCDraw));
	}
	CCDraw *draw = &_draws[_count++];
	*draw = (CCDraw){ .kind = kind, .node = node, .transform = CCAffineTransformIdentity, .color = { 255, 255, 255, 255 } };
	if( _depth )
		draw->transform = _transforms[_depth - 1];
	return draw;
}

-(void) beginGrid:(CCGrid *)grid
{
	CCDraw *draw = [self addDraw:kCCDrawGridBegin from:nil];
	draw->grid = grid;
	draw->transform = CCAffineTransformIdentity;
}

-(void) endGrid
{
	[self addDraw:kCCDrawGridEnd from:nil]->transform = CCAffineTransformIdentity;
}

@end
