/*
 * CCGrid, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2009 On-Core, (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCActionInstant.h"
#import "CCActionInterval.h"

/** The screen cut into tiles, which can be on or off: what a node with an active grid draws is only seen through the
 tiles that are on.

 Of cocos2d's grids this has what CCTurnOffTiles needs. The others bend and move the tiles in space.
 */
@interface CCGrid : OFObject
{
	BOOL _active;
	CCSize _gridSize;
	BOOL *_tiles;
}

/** whether or not the grid is active */
@property (nonatomic,readwrite) BOOL active;
/** columns and rows of the grid */
@property (nonatomic,readonly) CCSize gridSize;

/** creates a grid with all its tiles on */
+(id) gridWithSize:(CCSize)gridSize;
-(id) initWithSize:(CCSize)gridSize;

/** Tiles are counted from the bottom left, column by column. */
-(BOOL) isTileOn:(size_t)index;
-(void) setTile:(size_t)index on:(BOOL)on;

@end

/** CCTurnOffTiles action. Turn off the tiles in random order */
@interface CCTurnOffTiles : CCActionInterval
{
	CCSize _gridSize;
	size_t _tilesCount;
	size_t *_tilesOrder;
}

/** creates the action with size and duration */
+(id) actionWithDuration:(ccTime)duration size:(CCSize)gridSize;
/** initializes the action with size and duration */
-(id) initWithDuration:(ccTime)duration size:(CCSize)gridSize;

@end

/** CCStopGrid action.
 Don't call this action if another grid action is active.
 Call if you want to remove the the grid effect. Example:
 [CCSequence actions:[Lens ...], [CCStopGrid action], nil];
 */
@interface CCStopGrid : CCActionInstant
@end
