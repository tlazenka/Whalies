/*
 * CCGrid, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2009 On-Core, (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCGrid.h"
#import "CCNode.h"
#import "ccMacros.h"

@implementation CCGrid

@synthesize active = _active, gridSize = _gridSize;

+(id) gridWithSize:(CCSize)gridSize
{
	return [[(CCGrid*)[self alloc] initWithSize:gridSize] autorelease];
}

-(id) initWithSize:(CCSize)gridSize
{
	if( (self=[super init]) ) {
		_gridSize = gridSize;

		size_t count = gridSize.width * gridSize.height;
		_tiles = OFAllocMemory(count, sizeof(BOOL));
		for( size_t i = 0; i < count; i++ )
			_tiles[i] = YES;
	}
	return self;
}

- (void) dealloc
{
	OFFreeMemory(_tiles);
	[super dealloc];
}

-(BOOL) isTileOn:(size_t)index
{
	return _tiles[index];
}

-(void) setTile:(size_t)index on:(BOOL)on
{
	_tiles[index] = on;
}

@end

@implementation CCTurnOffTiles

+(id) actionWithDuration:(ccTime)duration size:(CCSize)gridSize
{
	return [[[self alloc] initWithDuration:duration size:gridSize] autorelease];
}

-(id) initWithDuration:(ccTime)duration size:(CCSize)gridSize
{
	if( (self=[super initWithDuration:duration]) )
		_gridSize = gridSize;

	return self;
}

-(void) dealloc
{
	OFFreeMemory(_tilesOrder);
	[super dealloc];
}

-(void) shuffle:(size_t*)array count:(size_t)len
{
	for( long i = len - 1; i >= 0; i-- )
	{
		size_t j = ccRand() % (i+1);
		size_t v = array[i];
		array[i] = array[j];
		array[j] = v;
	}
}

-(void) startWithTarget:(id)aTarget
{
	[super startWithTarget:aTarget];

	CCGrid *grid = [CCGrid gridWithSize:_gridSize];
	[aTarget setGrid:grid];
	grid.active = YES;

	// Every scene change turns them off in the same order.
	ccSrand(0);

	_tilesCount = _gridSize.width * _gridSize.height;
	_tilesOrder = OFResizeMemory(_tilesOrder, _tilesCount, sizeof(size_t));

	for( size_t i = 0; i < _tilesCount; i++ )
		_tilesOrder[i] = i;

	[self shuffle:_tilesOrder count:_tilesCount];
}

-(void) update:(ccTime)time
{
	CCGrid *grid = [(CCNode*)_target grid];
	size_t l = (size_t)(time * (float)_tilesCount);

	for( size_t i = 0; i < _tilesCount; i++ )
		[grid setTile:_tilesOrder[i] on:i >= l];
}

@end

@implementation CCStopGrid

-(void) startWithTarget:(id)aTarget
{
	[super startWithTarget:aTarget];

	[(CCNode*)_target grid].active = NO;
}

@end
