/*
 * CCActionInterval, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2011 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */

#import "CCActionInterval.h"
#import "CCActionInstant.h"
#import "CCSprite.h"
#import "CCSpriteFrame.h"
#import "CCAnimation.h"
#import "CCNode.h"

#pragma mark - CCIntervalAction
@implementation CCActionInterval

@synthesize elapsed = _elapsed;

+(id) actionWithDuration: (ccTime) d
{
	return [[[self alloc] initWithDuration:d] autorelease];
}

-(id) initWithDuration: (ccTime) d
{
	if( (self=[super init]) ) {
		_duration = d;

		// prevent division by 0
		// This comparison could be in step:, but it might decrease the performance
		// by 3% in heavy based action games.
		if( _duration == 0 )
			_duration = FLT_EPSILON;
		_elapsed = 0;
		_firstTick = YES;
	}
	return self;
}

- (BOOL) isDone
{
	return (_elapsed >= _duration);
}

-(void) step: (ccTime) dt
{
	if( _firstTick ) {
		_firstTick = NO;
		_elapsed = 0;
	} else
		_elapsed += dt;

	[self update: MAX(0,					// needed for rewind. elapsed could be negative
					  MIN(1, _elapsed/
						  MAX(_duration,FLT_EPSILON)	// division by 0
						  )
					  )
	 ];
}

-(void) startWithTarget:(id)aTarget
{
	[super startWithTarget:aTarget];
	_elapsed = 0.0f;
	_firstTick = YES;
}

@end

#pragma mark - CCSequence
@implementation CCSequence
+(id) actions: (CCFiniteTimeAction*) action1, ...
{
	va_list args;
	va_start(args, action1);

	id ret = [self actions:action1 vaList:args];

	va_end(args);

	return  ret;
}

+(id) actions: (CCFiniteTimeAction*) action1 vaList:(va_list)args
{
	CCFiniteTimeAction *now;
	CCFiniteTimeAction *prev = action1;

	while( action1 ) {
		now = va_arg(args,CCFiniteTimeAction*);
		if ( now )
			prev = [self actionOne: prev two: now];
		else
			break;
	}

	return prev;
}

+(id) actionOne: (CCFiniteTimeAction*) one two: (CCFiniteTimeAction*) two
{
	return [[[self alloc] initOne:one two:two ] autorelease];
}

-(id) initOne: (CCFiniteTimeAction*) one two: (CCFiniteTimeAction*) two
{
	CCAssert( one!=nil && two!=nil, @"Sequence: arguments must be non-nil");
	CCAssert( one!=_actions[0] && one!=_actions[1], @"Sequence: re-init using the same parameters is not supported");
	CCAssert( two!=_actions[1] && two!=_actions[0], @"Sequence: re-init using the same parameters is not supported");

	ccTime d = [one duration] + [two duration];

	if( (self=[super initWithDuration: d]) ) {

		// XXX: Supports re-init without leaking. Fails if one==_one || two==_two
		[_actions[0] release];
		[_actions[1] release];

		_actions[0] = [one retain];
		_actions[1] = [two retain];
	}

	return self;
}

-(void) dealloc
{
	[_actions[0] release];
	[_actions[1] release];
	[super dealloc];
}

-(void) startWithTarget:(id)aTarget
{
	[super startWithTarget:aTarget];
	_split = [_actions[0] duration] / MAX(_duration, FLT_EPSILON);
	_last = -1;
}

-(void) stop
{
	// Issue #1305
	if( _last != - 1)
		[_actions[_last] stop];

	[super stop];
}

-(void) update: (ccTime) t
{

	int found = 0;
	ccTime new_t = 0.0f;

	if( t < _split ) {
		// action[0]
		found = 0;
		if( _split != 0 )
			new_t = t / _split;
		else
			new_t = 1;

	} else {
		// action[1]
		found = 1;
		if ( _split == 1 )
			new_t = 1;
		else
			new_t = (t-_split) / (1 - _split );
	}

	if ( found==1 ) {

		if( _last == -1 ) {
			// action[0] was skipped, execute it.
			[_actions[0] startWithTarget:_target];
			[_actions[0] update:1.0f];
			[_actions[0] stop];
		}
		else if( _last == 0 )
		{
			// switching to action 1. stop action 0.
			[_actions[0] update: 1.0f];
			[_actions[0] stop];
		}
	}
	else if(found==0 && _last==1 )
	{
		// Reverse mode ?
		// XXX: Bug. this case doesn't contemplate when _last==-1, found=0 and in "reverse mode"
		// since it will require a hack to know if an action is on reverse mode or not.
		// "step" should be overriden, and the "reverseMode" value propagated to inner Sequences.
		[_actions[1] update:0];
		[_actions[1] stop];
	}

	// Last action found and it is done.
	if( found == _last && [_actions[found] isDone] ) {
		return;
	}

	// New action. Start it.
	if( found != _last )
		[_actions[found] startWithTarget:_target];

	[_actions[found] update: new_t];
	_last = found;
}

@end

#pragma mark - RotateBy

@implementation CCRotateBy
+(id) actionWithDuration: (ccTime) t angle:(float) a
{
	return [[[self alloc] initWithDuration:t angle:a ] autorelease];
}

-(id) initWithDuration: (ccTime) t angle:(float) a
{
	if( (self=[super initWithDuration: t]) )
		_angleX = _angleY = a;

	return self;
}

-(void) startWithTarget:(id)aTarget
{
	[super startWithTarget:aTarget];
	_startAngleX = [_target rotationX];
	_startAngleY = [_target rotationY];
}

-(void) update: (ccTime) t
{
	// XXX: shall I add % 360
	[_target setRotationX: (_startAngleX + _angleX * t )];
	[_target setRotationY: (_startAngleY + _angleY * t )];
}

@end

#pragma mark - MoveBy

@implementation CCMoveBy
+(id) actionWithDuration: (ccTime) t position: (CCPoint) p
{
	return [[[self alloc] initWithDuration:t position:p ] autorelease];
}

-(id) initWithDuration: (ccTime) t position: (CCPoint) p
{
	if( (self=[super initWithDuration: t]) )
		_positionDelta = p;
	return self;
}

-(void) startWithTarget:(CCNode *)target
{
	[super startWithTarget:target];
	_previousPos = _startPos = [target position];
}

-(void) update: (ccTime) t
{

	CCNode *node = (CCNode*)_target;

	CCPoint currentPos = [node position];
	CCPoint diff = ccpSub(currentPos, _previousPos);
	_startPos = ccpAdd( _startPos, diff);
	CCPoint newPos =  ccpAdd( _startPos, ccpMult(_positionDelta, t) );
	[_target setPosition: newPos];
	_previousPos = newPos;
}
@end

#pragma mark MoveTo

@implementation CCMoveTo
+(id) actionWithDuration: (ccTime) t position: (CCPoint) p
{
	return [[[self alloc] initWithDuration:t position:p ] autorelease];
}

-(id) initWithDuration: (ccTime) t position: (CCPoint) p
{
	if( (self=[super initWithDuration: t]) ) {
		_endPosition = p;
	}

	return self;
}

-(void) startWithTarget:(CCNode *)aTarget
{
	[super startWithTarget:aTarget];
	_positionDelta = ccpSub( _endPosition, [(CCNode*)_target position] );
}

@end

#pragma mark - CCScaleTo
@implementation CCScaleTo
+(id) actionWithDuration: (ccTime) t scale:(float) s
{
	return [[[self alloc] initWithDuration: t scale:s] autorelease];
}

-(id) initWithDuration: (ccTime) t scale:(float) s
{
	if( (self=[super initWithDuration: t]) ) {
		_endScaleX = s;
		_endScaleY = s;
	}
	return self;
}

-(void) startWithTarget:(CCNode *)aTarget
{
	[super startWithTarget:aTarget];
	_startScaleX = [_target scaleX];
	_startScaleY = [_target scaleY];
	_deltaX = _endScaleX - _startScaleX;
	_deltaY = _endScaleY - _startScaleY;
}

-(void) update: (ccTime) t
{
	[_target setScaleX: (_startScaleX + _deltaX * t ) ];
	[_target setScaleY: (_startScaleY + _deltaY * t ) ];
}
@end

#pragma mark - CCFadeIn
@implementation CCFadeIn
-(void) update: (ccTime) t
{
	[(id<CCRGBAProtocol>) _target setOpacity: 255 *t];
}

@end

#pragma mark - CCFadeOut
@implementation CCFadeOut
-(void) update: (ccTime) t
{
	[(id<CCRGBAProtocol>) _target setOpacity: 255 *(1-t)];
}

@end

#pragma mark - CCFadeTo
@implementation CCFadeTo
+(id) actionWithDuration: (ccTime) t opacity: (GLubyte) o
{
	return [[[ self alloc] initWithDuration: t opacity: o] autorelease];
}

-(id) initWithDuration: (ccTime) t opacity: (GLubyte) o
{
	if( (self=[super initWithDuration: t] ) )
		_toOpacity = o;

	return self;
}

-(void) startWithTarget:(CCNode *)aTarget
{
	[super startWithTarget:aTarget];
	_fromOpacity = [(id<CCRGBAProtocol>)_target opacity];
}

-(void) update: (ccTime) t
{
	[(id<CCRGBAProtocol>)_target setOpacity:_fromOpacity + ( _toOpacity - _fromOpacity ) * t];
}
@end

#pragma mark - CCDelayTime
@implementation CCDelayTime
-(void) update: (ccTime) t
{
	return;
}

@end

#pragma mark - CCAnimate
@implementation CCAnimate

@synthesize animation = _animation;

+(id) actionWithAnimation: (CCAnimation*)anim
{
	return [[[self alloc] initWithAnimation:anim] autorelease];
}

// delegate initializer
-(id) initWithAnimation:(CCAnimation*)anim
{
	CCAssert( anim!=nil, @"Animate: argument Animation must be non-nil");

	float singleDuration = anim.duration;

	if( (self=[super initWithDuration:singleDuration * anim.loops] ) ) {

		_nextFrame = 0;
		self.animation = anim;
		_executedLoops = 0;

		_splitTimes = [[OFMutableArray alloc] initWithCapacity:anim.frames.count];

		float accumUnitsOfTime = 0;
		float newUnitOfTimeValue = singleDuration / anim.totalDelayUnits;

		for( CCAnimationFrame *frame in anim.frames ) {

			OFNumber *value = [OFNumber numberWithFloat: (accumUnitsOfTime * newUnitOfTimeValue) / singleDuration];
			accumUnitsOfTime += frame.delayUnits;

			[_splitTimes addObject:value];
		}
	}
	return self;
}

-(void) dealloc
{
	[_splitTimes release];
	[_animation release];
	[super dealloc];
}

-(void) startWithTarget:(id)aTarget
{
	[super startWithTarget:aTarget];
	_nextFrame = 0;
	_executedLoops = 0;
}

-(void) update: (ccTime) t
{

	// if t==1, ignore. Animation should finish with t==1
	if( t < 1.0f ) {
		t *= _animation.loops;

		// new loop?  If so, reset frame counter
		size_t loopNumber = (size_t)t;
		if( loopNumber > _executedLoops ) {
			_nextFrame = 0;
			_executedLoops++;
		}

		// new t for animations
		t = fmodf(t, 1.0f);
	}

	OFArray *frames = [_animation frames];
	size_t numberOfFrames = [frames count];
	CCSpriteFrame *frameToDisplay = nil;

	for( size_t i=_nextFrame; i < numberOfFrames; i++ ) {
		OFNumber *splitTime = [_splitTimes objectAtIndex:i];

		if( [splitTime floatValue] <= t ) {
			CCAnimationFrame *frame = [frames objectAtIndex:i];
			frameToDisplay = [frame spriteFrame];
			[(CCSprite*)_target setDisplayFrame: frameToDisplay];

			_nextFrame = i+1;
		}
		// Issue 1438. Could be more than one frame per tick, due to low frame rate or frame delta < 1/FPS
		else
			break;
	}
}

@end
