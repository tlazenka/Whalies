/*
 * CCAction, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */

#import "ccMacros.h"
#import "CCAction.h"
#import "CCActionInterval.h"

#pragma mark Action
@implementation CCAction

@synthesize target = _target, originalTarget = _originalTarget;

+(id) action
{
	return [[[self alloc] init] autorelease];
}

-(id) init
{
	if( (self=[super init]) ) {
		_originalTarget = _target = nil;
	}
	return self;
}

-(void) startWithTarget:(id)aTarget
{
	_originalTarget = _target = aTarget;
}

-(void) stop
{
	_target = nil;
}

-(BOOL) isDone
{
	return YES;
}

-(void) step: (ccTime) dt
{
	CCAssert(NO, @"[Action step]. override me");
}

-(void) update: (ccTime) time
{
	CCAssert(NO, @"[Action update]. override me");
}

@end

#pragma mark FiniteTimeAction
@implementation CCFiniteTimeAction
@synthesize duration = _duration;
@end

#pragma mark RepeatForever
@implementation CCRepeatForever
@synthesize innerAction=_innerAction;
+(id) actionWithAction: (CCActionInterval*) action
{
	return [[[self alloc] initWithAction: action] autorelease];
}

-(id) initWithAction: (CCActionInterval*) action
{
	if( (self=[super init]) )
		self.innerAction = action;

	return self;
}

-(void) dealloc
{
	[_innerAction release];
	[super dealloc];
}

-(void) startWithTarget:(id)aTarget
{
	[super startWithTarget:aTarget];
	[_innerAction startWithTarget:_target];
}

-(void) step:(ccTime) dt
{
	[_innerAction step: dt];
	if( [_innerAction isDone] ) {
		ccTime diff = _innerAction.elapsed - _innerAction.duration;
		[_innerAction startWithTarget:_target];

		// to prevent jerk. issue #390, 1247
		[_innerAction step: 0.0f];
		[_innerAction step: diff];
	}
}

-(BOOL) isDone
{
	return NO;
}

@end
