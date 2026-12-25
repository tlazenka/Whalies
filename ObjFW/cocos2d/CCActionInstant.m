/*
 * CCActionInstant, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */

#import "CCActionInstant.h"
#import "CCNode.h"

#pragma mark CCActionInstant

@implementation CCActionInstant

-(id) init
{
	if( (self=[super init]) )
		_duration = 0;

	return self;
}

-(void) update: (ccTime) t
{
	// nothing
}

@end

#pragma mark CCCallFunc

@implementation CCCallFunc

@synthesize targetCallback = _targetCallback;

+(id) actionWithTarget: (id) t selector:(SEL) s
{
	return [[[self alloc] initWithTarget: t selector: s] autorelease];
}

-(id) initWithTarget: (id) t selector:(SEL) s
{
	if( (self=[super init]) ) {
		self.targetCallback = t;
		_selector = s;
	}
	return self;
}

-(void) dealloc
{
	[_targetCallback release];
	[super dealloc];
}

-(void) update:(ccTime)time
{
	[self execute];
}

-(void) execute
{
	[_targetCallback performSelector:_selector];
}
@end

#pragma mark CCCallFuncN

@implementation CCCallFuncN

-(void) execute
{
	[_targetCallback performSelector:_selector withObject:_target];
}
@end
