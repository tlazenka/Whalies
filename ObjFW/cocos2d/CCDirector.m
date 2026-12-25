/*
 * CCDirector, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCDirector.h"
#import "CCActionManager.h"
#import "CCLabelBMFont.h"
#import "CCScene.h"
#import "CCScheduler.h"
#import "CCTextureCache.h"
#import "CCTransition.h"
#import "ccMacros.h"

@interface CCDirector ()
-(void) drawScene;
-(void) setNextScene;
@end

@implementation CCDirector

@synthesize winSize = _winSize, drawList = _drawList, touchDispatcher = _touchDispatcher;
@synthesize scheduler = _scheduler, actionManager = _actionManager;
@synthesize runningScene = _runningScene, sendCleanupToScene = _sendCleanupToScene;
@synthesize animationInterval = _animationInterval, nextDeltaTimeZero = _nextDeltaTimeZero;
@synthesize isPaused = _isPaused, totalFrames = _totalFrames, deltaTime = _dt;

static CCDirector *_sharedDirector = nil;

+ (CCDirector *)sharedDirector
{
	if (!_sharedDirector)
		_sharedDirector = [[self alloc] init];

	return _sharedDirector;
}

- (id) init
{
	if( (self=[super init]) ) {
		_oldAnimationInterval = _animationInterval = 1.0 / 60;
		_scenesStack = [[OFMutableArray alloc] init];
		_drawList = [[CCDrawList alloc] init];
		_touchDispatcher = [[CCTouchDispatcher alloc] init];

		// scheduler
		_scheduler = [[CCScheduler alloc] init];

		// action manager
		_actionManager = [[CCActionManager alloc] init];
		[_scheduler scheduleUpdateForTarget:_actionManager priority:kCCPrioritySystem paused:NO];
	}

	return self;
}

- (void) dealloc
{
	[_runningScene release];
	[_scenesStack release];
	[_scheduler release];
	[_actionManager release];
	[_touchDispatcher release];
	[_drawList release];
	[super dealloc];
}

//
// Draw the Scene
//
- (void) drawScene
{
	/* calculate "global" dt */
	if( _nextDeltaTimeZero || _lastDisplayTime==0 ) {
		_dt = 0;
		_nextDeltaTimeZero = NO;
	} else {
		_dt = _displayTime - _lastDisplayTime;
		_dt = MAX(0,_dt);
	}
	_lastDisplayTime = _displayTime;

	if( ! _isPaused )
		[_scheduler update: _dt];

	/* to avoid flickr, nextScene MUST be here: after tick and before draw. */
	if( _nextScene )
		[self setNextScene];

	[_drawList removeAllDraws];
	[_runningScene visit];

	_totalFrames++;
}

#pragma mark Director - Display

- (BOOL) displayDidRefresh:(double)timestamp
{
	if( ! _isAnimating )
		return NO;

	if( _refreshesToSkip > 0 ) {
		_refreshesToSkip--;
		return NO;
	}
	_refreshesToSkip = _refreshesPerFrame - 1;
	_displayTime = timestamp;
	[self drawScene];
	return YES;
}

- (void) setAnimationInterval:(double)interval
{
	_animationInterval = interval;
	if( _isAnimating ) {
		[self stopAnimation];
		[self startAnimation];
	}
}

- (void) startAnimation
{
	_nextDeltaTimeZero = YES;

	if( _isAnimating )
		return;

	// assumes device refreshes at 60 fps
	_refreshesPerFrame = MAX(1, (int) floor(_animationInterval * 60.0f));
	_refreshesToSkip = 0;
	_isAnimating = YES;
}

- (void) stopAnimation
{
	_isAnimating = NO;
}

-(void) pause
{
	if( _isPaused )
		return;

	_oldAnimationInterval = _animationInterval;

	// when paused, don't consume CPU
	[self setAnimationInterval:1/4.0];

	_isPaused = YES;
}

-(void) resume
{
	if( ! _isPaused )
		return;

	[self setAnimationInterval: _oldAnimationInterval];

	_isPaused = NO;
	_dt = 0;
}

#pragma mark Director - Memory Helper

-(void) purgeCachedData
{
	[CCLabelBMFont purgeCachedData];
	[[CCTextureCache sharedTextureCache] removeUnusedTextures];
}

#pragma mark Director Point Convertion

// cocos2d inverts its projection matrix for this. For the 2D projection that comes down to these lines, in single
// precision as the matrix is: the rounding is part of where a touch lands.
-(CCPoint) convertToGL:(CCPoint)uiPoint
{
	float clipX = 2.0*uiPoint.x/_winSize.width - 1.0, clipY = 1.0 - 2.0*uiPoint.y/_winSize.height;
	float halfWidth = 1.0f / (2 / (float)_winSize.width), halfHeight = 1.0f / (2 / (float)_winSize.height);

	return ccp(clipX * halfWidth + halfWidth, clipY * halfHeight + halfHeight);
}

#pragma mark Director Scene Management

- (void) runWithScene:(CCScene*) scene
{
	CCAssert( scene != nil, @"Argument must be non-nil");
	CCAssert(_runningScene == nil, @"This command can only be used to start the CCDirector. There is already a scene present.");

	_sendCleanupToScene = NO;
	[_scenesStack addObject:scene];
	_nextScene = scene;	// _nextScene is a weak ref

	[self drawScene];
}

-(void) replaceScene: (CCScene*) scene
{
	CCAssert( _runningScene, @"Use runWithScene: instead to start the director");
	CCAssert( scene != nil, @"Argument must be non-nil");

	size_t index = [_scenesStack count];

	_sendCleanupToScene = YES;
	[_scenesStack replaceObjectAtIndex:index-1 withObject:scene];
	_nextScene = scene;	// _nextScene is a weak ref
}

-(void) setNextScene
{
	Class transClass = [CCTransitionScene class];
	BOOL runningIsTransition = [_runningScene isKindOfClass:transClass];
	BOOL newIsTransition = [_nextScene isKindOfClass:transClass];

	// If it is not a transition, call onExit/cleanup
	if( ! newIsTransition ) {
		[_runningScene onExitTransitionDidStart];
		[_runningScene onExit];

		// issue #709. the root node (scene) should receive the cleanup message too
		// otherwise it might be leaked.
		if( _sendCleanupToScene)
			[_runningScene cleanup];
	}

	[_runningScene release];

	_runningScene = [_nextScene retain];
	_nextScene = nil;

	if( ! runningIsTransition ) {
		[_runningScene onEnter];
		[_runningScene onEnterTransitionDidFinish];
	}
}

@end
