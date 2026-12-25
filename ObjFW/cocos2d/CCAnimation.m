/*
 * CCAnimation, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */

#import "ccMacros.h"
#import "CCAnimation.h"
#import "CCSpriteFrame.h"

#pragma mark - CCAnimationFrame
@implementation CCAnimationFrame

@synthesize spriteFrame = _spriteFrame, delayUnits = _delayUnits;

-(id) initWithSpriteFrame:(CCSpriteFrame *)spriteFrame delayUnits:(float)delayUnits
{
	if( (self=[super init]) ) {
		self.spriteFrame = spriteFrame;
		self.delayUnits = delayUnits;
	}

	return self;
}

-(void) dealloc
{
	[_spriteFrame release];

	[super dealloc];
}

@end

#pragma mark - CCAnimation

@implementation CCAnimation
@synthesize frames = _frames, totalDelayUnits=_totalDelayUnits, delayPerUnit=_delayPerUnit, loops=_loops;

+(id) animationWithSpriteFrames:(OFArray*)frames delay:(float)delay
{
	return [[[self alloc] initWithSpriteFrames:frames delay:delay] autorelease];
}

-(id) initWithSpriteFrames:(OFArray*)array delay:(float)delay
{
	if( (self=[super init]) )
	{
		_loops = 1;
		_delayPerUnit = delay;

		self.frames = [OFMutableArray arrayWithCapacity:[array count]];

		for( CCSpriteFrame *frame in array ) {
			CCAnimationFrame *animFrame = [[CCAnimationFrame alloc] initWithSpriteFrame:frame delayUnits:1];

			[self.frames addObject:animFrame];
			[animFrame release];
			_totalDelayUnits++;
		}

	}
	return self;
}

-(float) duration
{
	return _totalDelayUnits * _delayPerUnit;
}

-(void) dealloc
{
	[_frames release];
	[super dealloc];
}

@end
