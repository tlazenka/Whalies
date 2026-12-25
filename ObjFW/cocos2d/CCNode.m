/*
 * CCNode, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2009 Valentin Milea, (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */

#import "CCNode.h"
#import "CCActionManager.h"
#import "CCDirector.h"
#import "CCDrawList.h"
#import "CCGrid.h"
#import "CCScheduler.h"
#import "ccMacros.h"

#pragma mark - Node

@interface CCNode ()
// lazy allocs
-(void) childrenAlloc;
// helper that reorder a child
-(void) insertChild:(CCNode*)child z:(long)z;
// used internally to alter the zOrder variable. DON'T call this method manually
-(void) _setZOrder:(long) z;
-(void) detachChild:(CCNode *)child cleanup:(BOOL)doCleanup;
@end

@implementation CCNode

// XXX: Yes, nodes might have a sort problem once every 15 days if the game runs at 60 FPS and each frame sprites are reordered.
static size_t globalOrderOfArrival = 1;

@synthesize children = _children;
@synthesize visible = _visible;
@synthesize parent = _parent;
@synthesize grid = _grid;
@synthesize zOrder = _zOrder;
@synthesize tag = _tag;
@synthesize isRunning = _isRunning;
@synthesize orderOfArrival = _orderOfArrival;

#pragma mark CCNode - Transform related properties

@synthesize rotationX = _rotationX, rotationY = _rotationY, scaleX = _scaleX, scaleY = _scaleY;
@synthesize position = _position;
@synthesize anchorPoint = _anchorPoint;
@synthesize contentSize = _contentSize;
@synthesize ignoreAnchorPointForPosition = _ignoreAnchorPointForPosition;

#pragma mark CCNode - Init & cleanup

+(id) node
{
	return [[[self alloc] init] autorelease];
}

-(id) init
{
	if ((self=[super init]) ) {

		_isRunning = NO;

		_rotationX = _rotationY = 0.0f;
		_scaleX = _scaleY = 1.0f;
		_position = CCPointZero;
		_contentSize = CCSizeZero;
		_anchorPointInPoints = _anchorPoint = CCPointZero;

		// "whole screen" objects. like Scenes and Layers, should set ignoreAnchorPointForPosition to YES
		_ignoreAnchorPointForPosition = NO;

		_isTransformDirty = YES;

		_grid = nil;

		_visible = YES;

		_tag = kCCNodeTagInvalid;

		_zOrder = 0;

		// children (lazy allocs)
		_children = nil;

		//initialize parent to nil
		_parent = nil;

		_orderOfArrival = 0;

		// set default scheduler and actionManager
		CCDirector *director = [CCDirector sharedDirector];
		self.actionManager = [director actionManager];
		self.scheduler = [director scheduler];
	}

	return self;
}

- (void)cleanup
{
	// actions
	[self stopAllActions];
	[self unscheduleAllSelectors];

	// timers
	[_children makeObjectsPerformSelector:@selector(cleanup)];
}

- (void) dealloc
{
	[_actionManager release];
	[_scheduler release];
	[_grid release];

	// children
	CCNode *child;
	CCARRAY_FOREACH(_children, child)
		child.parent = nil;

	[_children release];

	[super dealloc];
}

#pragma mark Setters

// getters synthesized, setters explicit
-(void) setRotation: (float)newRotation
{
	_rotationX = _rotationY = newRotation;
	_isTransformDirty = YES;
}

-(float) rotation
{
	CCAssert( _rotationX == _rotationY, @"CCNode#rotation. RotationX != RotationY. Don't know which one to return");
	return _rotationX;
}

-(void) setRotationX: (float)newX
{
	_rotationX = newX;
	_isTransformDirty = YES;
}

-(void) setRotationY: (float)newY
{
	_rotationY = newY;
	_isTransformDirty = YES;
}

-(void) setScaleX: (float)newScaleX
{
	_scaleX = newScaleX;
	_isTransformDirty = YES;
}

-(void) setScaleY: (float)newScaleY
{
	_scaleY = newScaleY;
	_isTransformDirty = YES;
}

-(void) setPosition: (CCPoint)newPosition
{
	_position = newPosition;
	_isTransformDirty = YES;
}

-(void) setIgnoreAnchorPointForPosition: (BOOL)newValue
{
	if( newValue != _ignoreAnchorPointForPosition ) {
		_ignoreAnchorPointForPosition = newValue;
		_isTransformDirty = YES;
	}
}

-(void) setAnchorPoint:(CCPoint)point
{
	if( ! CCPointEqualToPoint(point, _anchorPoint) ) {
		_anchorPoint = point;
		_anchorPointInPoints = ccp( _contentSize.width * _anchorPoint.x, _contentSize.height * _anchorPoint.y );
		_isTransformDirty = YES;
	}
}

-(void) setContentSize:(CCSize)size
{
	if( ! CCSizeEqualToSize(size, _contentSize) ) {
		_contentSize = size;

		_anchorPointInPoints = ccp( _contentSize.width * _anchorPoint.x, _contentSize.height * _anchorPoint.y );
		_isTransformDirty = YES;
	}
}

-(float) scale
{
	CCAssert( _scaleX == _scaleY, @"CCNode#scale. ScaleX != ScaleY. Don't know which one to return");
	return _scaleX;
}

-(void) setScale:(float) s
{
	_scaleX = _scaleY = s;
	_isTransformDirty = YES;
}

#pragma mark CCNode Composition

-(void) childrenAlloc
{
	_children = [[CCArray alloc] initWithCapacity:4];
}

-(CCNode*) getChildByTag:(long) aTag
{
	CCAssert( aTag != kCCNodeTagInvalid, @"Invalid tag");

	CCNode *node;
	CCARRAY_FOREACH(_children, node){
		if( node.tag == aTag )
			return node;
	}
	// not found
	return nil;
}

/* "add" logic MUST only be on this method
 * If a class want's to extend the 'addChild' behaviour it only needs
 * to override this method
 */
-(void) addChild: (CCNode*) child z:(long)z tag:(long) aTag
{
	CCAssert( child != nil, @"Argument must be non-nil");
	CCAssert( child.parent == nil, @"child already added. It can't be added again");

	if( ! _children )
		[self childrenAlloc];

	[self insertChild:child z:z];

	child.tag = aTag;

	[child setParent: self];

	[child setOrderOfArrival: globalOrderOfArrival++];

	if( _isRunning ) {
		[child onEnter];
		[child onEnterTransitionDidFinish];
	}
}

-(void) addChild: (CCNode*) child z:(long)z
{
	CCAssert( child != nil, @"Argument must be non-nil");
	[self addChild:child z:z tag:child.tag];
}

-(void) addChild: (CCNode*) child
{
	CCAssert( child != nil, @"Argument must be non-nil");
	[self addChild:child z:child.zOrder tag:child.tag];
}

/* "remove" logic MUST only be on this method
 * If a class wants to extend the 'removeChild' behavior it only needs
 * to override this method
 */
-(void) removeChild: (CCNode*)child cleanup:(BOOL)cleanup
{
	// explicit nil handling
	if (child == nil)
		return;

	if ( [_children containsObject:child] )
		[self detachChild:child cleanup:cleanup];
}

-(void) detachChild:(CCNode *)child cleanup:(BOOL)doCleanup
{
	// IMPORTANT:
	//  -1st do onExit
	//  -2nd cleanup
	if (_isRunning)
	{
		[child onExitTransitionDidStart];
		[child onExit];
	}

	// If you don't do cleanup, the child's actions will not get removed and the
	// its scheduledSelectors_ dict will not get released!
	if (doCleanup)
		[child cleanup];

	// set parent nil at the end (issue #476)
	[child setParent:nil];

	[_children removeObject:child];
}

// used internally to alter the zOrder variable. DON'T call this method manually
-(void) _setZOrder:(long) z
{
	_zOrder = z;
}

// helper used by reorderChild & add
-(void) insertChild:(CCNode*)child z:(long)z
{
	_isReorderChildDirty=YES;

	ccArrayAppendObjectWithResize(_children->data, child);
	[child _setZOrder:z];
}

- (void) sortAllChildren
{
	if (_isReorderChildDirty)
	{
		long i,j,length = _children->data->num;
		CCNode ** x = _children->data->arr;
		CCNode *tempItem;

		// insertion sort
		for(i=1; i<length; i++)
		{
			tempItem = x[i];
			j = i-1;

			//continue moving element downwards while zOrder is smaller or when zOrder is the same but mutatedIndex is smaller
			while(j>=0 && ( tempItem.zOrder < x[j].zOrder || ( tempItem.zOrder== x[j].zOrder && tempItem.orderOfArrival < x[j].orderOfArrival ) ) )
			{
				x[j+1] = x[j];
				j = j-1;
			}
			x[j+1] = tempItem;
		}

		//don't need to check children recursively, that's done in visit of each child

		_isReorderChildDirty = NO;
	}
}

#pragma mark CCNode Draw

-(void) draw
{
}

-(void) visit
{
	// quick return if not visible. children won't be drawn.
	if (!_visible)
		return;

	CCDrawList *list = [CCDirector sharedDirector].drawList;
	CCGrid *grid = _grid.active ? _grid : nil;

	if( grid )
		[list beginGrid:grid];

	[list pushTransform:[self nodeToParentTransform]];

	if(_children) {

		[self sortAllChildren];

		ccArray *arrayData = _children->data;
		size_t i = 0;

		// draw children zOrder < 0
		for( ; i < arrayData->num; i++ ) {
			CCNode *child = arrayData->arr[i];
			if ( [child zOrder] < 0 )
				[child visit];
			else
				break;
		}

		// self draw
		[self draw];

		// draw children zOrder >= 0
		for( ; i < arrayData->num; i++ ) {
			CCNode *child =  arrayData->arr[i];
			[child visit];
		}

	} else
		[self draw];

	// reset for next frame
	_orderOfArrival = 0;

	[list popTransform];

	if( grid )
		[list endGrid];
}

#pragma mark CCNode SceneManagement

-(void) onEnter
{
	[_children makeObjectsPerformSelector:@selector(onEnter)];
	[self resumeSchedulerAndActions];

	_isRunning = YES;
}

-(void) onEnterTransitionDidFinish
{
	[_children makeObjectsPerformSelector:@selector(onEnterTransitionDidFinish)];
}

-(void) onExitTransitionDidStart
{
	[_children makeObjectsPerformSelector:@selector(onExitTransitionDidStart)];
}

-(void) onExit
{
	[self pauseSchedulerAndActions];
	_isRunning = NO;

	[_children makeObjectsPerformSelector:@selector(onExit)];
}

#pragma mark CCNode Actions

-(void) setActionManager:(CCActionManager *)actionManager
{
	if( actionManager != _actionManager ) {
		[self stopAllActions];
		[_actionManager release];

		_actionManager = [actionManager retain];
	}
}

-(CCAction*) runAction:(CCAction*) action
{
	CCAssert( action != nil, @"Argument must be non-nil");

	[_actionManager addAction:action target:self paused:!_isRunning];
	return action;
}

-(void) stopAllActions
{
	[_actionManager removeAllActionsFromTarget:self];
}

#pragma mark CCNode - Scheduler

-(void) setScheduler:(CCScheduler *)scheduler
{
	if( scheduler != _scheduler ) {
		[self unscheduleAllSelectors];
		[_scheduler release];

		_scheduler = [scheduler retain];
	}
}

-(void) scheduleUpdateWithPriority:(long)priority
{
	[_scheduler scheduleUpdateForTarget:self priority:priority paused:!_isRunning];
}

-(void) unscheduleUpdate
{
	[_scheduler unscheduleUpdateForTarget:self];
}

-(void) schedule:(SEL)selector
{
	[self schedule:selector interval:0 repeat:kCCRepeatForever delay:0];
}

-(void) schedule:(SEL)selector interval:(ccTime)interval
{
	[self schedule:selector interval:interval repeat:kCCRepeatForever delay:0];
}

-(void) schedule:(SEL)selector interval:(ccTime)interval repeat: (unsigned int) repeat delay:(ccTime) delay
{
	CCAssert( selector != NULL, @"Argument must be non-nil");
	CCAssert( interval >=0, @"Arguemnt must be positive");

	[_scheduler scheduleSelector:selector forTarget:self interval:interval repeat:repeat delay:delay paused:!_isRunning];
}

-(void) unschedule:(SEL)selector
{
	// explicit nil handling
	if (selector == NULL)
		return;

	[_scheduler unscheduleSelector:selector forTarget:self];
}

-(void) unscheduleAllSelectors
{
	[_scheduler unscheduleAllForTarget:self];
}

- (void) resumeSchedulerAndActions
{
	[_scheduler resumeTarget:self];
	[_actionManager resumeTarget:self];
}

- (void) pauseSchedulerAndActions
{
	[_scheduler pauseTarget:self];
	[_actionManager pauseTarget:self];
}

#pragma mark CCNode Transform

- (CCAffineTransform)nodeToParentTransform
{
	if ( _isTransformDirty ) {

		// Translate values
		float x = _position.x;
		float y = _position.y;

		if ( _ignoreAnchorPointForPosition ) {
			x += _anchorPointInPoints.x;
			y += _anchorPointInPoints.y;
		}

		// Rotation values
		// Change rotation code to handle X and Y
		// If we skew with the exact same value for both x and y then we're simply just rotating
		float cx = 1, sx = 0, cy = 1, sy = 0;
		if( _rotationX || _rotationY ) {
			float radiansX = -CC_DEGREES_TO_RADIANS(_rotationX);
			float radiansY = -CC_DEGREES_TO_RADIANS(_rotationY);
			cx = ccCosf(radiansX);
			sx = ccSinf(radiansX);
			cy = ccCosf(radiansY);
			sy = ccSinf(radiansY);
		}

		// inline anchor point calculation
		// Adjusted transform calculation for rotational skew
		if( !CCPointEqualToPoint(_anchorPointInPoints, CCPointZero) ) {
			x += cy * -_anchorPointInPoints.x * _scaleX + -sx * -_anchorPointInPoints.y * _scaleY;
			y += sy * -_anchorPointInPoints.x * _scaleX +  cx * -_anchorPointInPoints.y * _scaleY;
		}

		// Build Transform Matrix
		// Adjusted transform calculation for rotational skew
		_transform = CCAffineTransformMake( cy * _scaleX, sy * _scaleX,
										   -sx * _scaleY, cx * _scaleY,
										   x, y );

		_isTransformDirty = NO;
	}

	return _transform;
}

- (CCAffineTransform)nodeToWorldTransform
{
	CCAffineTransform t = [self nodeToParentTransform];

	for (CCNode *p = _parent; p != nil; p = p.parent)
		t = CCAffineTransformConcat(t, [p nodeToParentTransform]);

	return t;
}

- (CCAffineTransform)worldToNodeTransform
{
	return CCAffineTransformInvert([self nodeToWorldTransform]);
}

- (CCPoint)convertToNodeSpace:(CCPoint)worldPoint
{
	CCPoint ret = CCPointApplyAffineTransform(worldPoint, [self worldToNodeTransform]);
	return ret;
}

- (CCPoint)convertToWorldSpace:(CCPoint)nodePoint
{
	CCPoint ret = CCPointApplyAffineTransform(nodePoint, [self nodeToWorldTransform]);
	return ret;
}

@end

#pragma mark - NodeRGBA

@implementation CCNodeRGBA

@synthesize cascadeColorEnabled=_cascadeColorEnabled;
@synthesize cascadeOpacityEnabled=_cascadeOpacityEnabled;

-(id) init
{
	if ((self=[super init]) ) {
		_displayedOpacity = _realOpacity = 255;
		_displayedColor = _realColor = ccWHITE;
		_cascadeOpacityEnabled = NO;
		_cascadeColorEnabled = NO;
	}
	return self;
}

-(GLubyte) opacity
{
	return _realOpacity;
}

-(GLubyte) displayedOpacity
{
	return _displayedOpacity;
}

- (void) setOpacity:(GLubyte)opacity
{
	_displayedOpacity = _realOpacity = opacity;

	if( _cascadeOpacityEnabled ) {
		GLubyte parentOpacity = 255;
		if( [_parent conformsToProtocol:@protocol(CCRGBAProtocol)] && [(id<CCRGBAProtocol>)_parent isCascadeOpacityEnabled] )
			parentOpacity = [(id<CCRGBAProtocol>)_parent displayedOpacity];
		[self updateDisplayedOpacity:parentOpacity];
	}
}

- (void)updateDisplayedOpacity:(GLubyte)parentOpacity
{
	_displayedOpacity = _realOpacity * parentOpacity/255.0;

	if (_cascadeOpacityEnabled) {
		id<CCRGBAProtocol> item;
		CCARRAY_FOREACH(_children, item) {
			if ([item conformsToProtocol:@protocol(CCRGBAProtocol)]) {
				[item updateDisplayedOpacity:_displayedOpacity];
			}
		}
	}
}

-(ccColor3B) color
{
	return _realColor;
}

-(ccColor3B) displayedColor
{
	return _displayedColor;
}

- (void) setColor:(ccColor3B)color
{
	_displayedColor = _realColor = color;

	if( _cascadeColorEnabled ) {
		ccColor3B parentColor = ccWHITE;
		if( [_parent conformsToProtocol:@protocol(CCRGBAProtocol)] && [(id<CCRGBAProtocol>)_parent isCascadeColorEnabled] )
			parentColor = [(id<CCRGBAProtocol>)_parent displayedColor];
		[self updateDisplayedColor:parentColor];
	}
}

- (void)updateDisplayedColor:(ccColor3B)parentColor
{
	_displayedColor.r = _realColor.r * parentColor.r/255.0;
	_displayedColor.g = _realColor.g * parentColor.g/255.0;
	_displayedColor.b = _realColor.b * parentColor.b/255.0;

	if (_cascadeColorEnabled) {
		id<CCRGBAProtocol> item;
		CCARRAY_FOREACH(_children, item) {
			if ([item conformsToProtocol:@protocol(CCRGBAProtocol)]) {
				[item updateDisplayedColor:_displayedColor];
			}
		}
	}
}

@end
