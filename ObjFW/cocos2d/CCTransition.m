/*
 * CCTransition, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2009-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCTransition.h"
#import "CCDirector.h"
#import "CCGrid.h"
#import "ccMacros.h"

@interface CCTransitionScene ()
-(void) sceneOrder;
-(void) setNewScene:(ccTime)dt;
@end

@implementation CCTransitionScene

@synthesize inScene = _inScene, outScene = _outScene;

+(id) transitionWithDuration:(ccTime) t scene:(CCScene*)s
{
	return [[[self alloc] initWithDuration:t scene:s] autorelease];
}

-(id) initWithDuration:(ccTime) t scene:(CCScene*)s
{
	CCAssert( s != nil, @"Argument scene must be non-nil");

	if( (self=[super init]) ) {

		_duration = t;

		// retain
		_inScene = [s retain];
		_outScene = [[CCDirector sharedDirector] runningScene];
		[_outScene retain];

		CCAssert( _inScene != _outScene, @"Incoming scene must be different from the outgoing scene" );

		[self sceneOrder];
	}
	return self;
}

-(void) sceneOrder
{
	_inSceneOnTop = YES;
}

-(void) draw
{
	[super draw];

	if( _inSceneOnTop ) {
		[_outScene visit];
		[_inScene visit];
	} else {
		[_inScene visit];
		[_outScene visit];
	}
}

-(void) finish
{
	/* clean up */
	[_inScene setVisible:YES];
	[_inScene setPosition:ccp(0,0)];
	[_inScene setScale:1.0f];
	[_inScene setRotation:0.0f];

	[_outScene setVisible:NO];
	[_outScene setPosition:ccp(0,0)];
	[_outScene setScale:1.0f];
	[_outScene setRotation:0.0f];

	[self schedule:@selector(setNewScene:) interval:0];
}

-(void) setNewScene: (ccTime) dt
{
	[self unschedule:_cmd];

	CCDirector *director = [CCDirector sharedDirector];

	// Before replacing, save the "send cleanup to scene"
	_sendCleanupToScene = [director sendCleanupToScene];

	[director replaceScene: _inScene];

	// issue #267
	[_outScene setVisible:YES];
}

// custom onEnter
-(void) onEnter
{
	[super onEnter];

	// disable events while transitions
	CCDirector *director = [CCDirector sharedDirector];
	[[director touchDispatcher] setDispatchEvents: NO];

	// _outScene should not receive the onExit callback
	// only the onExitTransitionDidStart
	[_outScene onExitTransitionDidStart];

	[_inScene onEnter];
}

// custom onExit
-(void) onExit
{
	[super onExit];

	// enable events while transitions
	CCDirector *director = [CCDirector sharedDirector];
	[[director touchDispatcher] setDispatchEvents: YES];

	[_outScene onExit];

	// _inScene should not receive the onEnter callback
	// only the onEnterTransitionDidFinish
	[_inScene onEnterTransitionDidFinish];
}

// custom cleanup
-(void) cleanup
{
	[super cleanup];

	if( _sendCleanupToScene )
	   [_outScene cleanup];
}

-(void) dealloc
{
	[_inScene release];
	[_outScene release];
	[super dealloc];
}

@end

@implementation CCTransitionTurnOffTiles

// override addScenes, and change the order
-(void) sceneOrder
{
	_inSceneOnTop = NO;
}

-(void) onEnter
{
	[super onEnter];
	CCSize s = [[CCDirector sharedDirector] winSize];
	float aspect = s.width / s.height;
	int x = 12 * aspect;
	int y = 12;

	id toff = [CCTurnOffTiles actionWithDuration:_duration size:CCSizeMake(x,y)];
	[_outScene runAction: [CCSequence actions: toff,
						   [CCCallFunc actionWithTarget:self selector:@selector(finish)],
						   [CCStopGrid action],
						   nil]];
}

@end
