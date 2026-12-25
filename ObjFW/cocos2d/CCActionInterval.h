/*
 * CCActionInterval, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2011 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */

#import "CCNode.h"
#import "CCAction.h"
#import "ccMacros.h"
#import "CCProtocols.h"

/** An interval action is an action that takes place within a certain period of time.
It has an start time, and a finish time. The finish time is the parameter
duration plus the start time.

These CCActionInterval actions have some interesting properties, like:
 - They can run normally (default)
 - They can run reversed with the reverse method
 - They can run with the time altered with the Accelerate, AccelDeccel and Speed actions.

For example, you can simulate a Ping Pong effect running the action normally and
then running it again in Reverse mode.

Example:

	CCAction * pingPongAction = [CCSequence actions: action, [action reverse], nil];
*/
@interface CCActionInterval: CCFiniteTimeAction
{
	ccTime	_elapsed;
	BOOL	_firstTick;
}

/** how many seconds had elapsed since the actions started to run. */
@property (nonatomic,readonly) ccTime elapsed;

/** creates the action */
+(id) actionWithDuration: (ccTime) d;
/** initializes the action */
-(id) initWithDuration: (ccTime) d;
/** returns YES if the action has finished */
-(BOOL) isDone;
@end

/** Runs actions sequentially, one after another
 */
@interface CCSequence : CCActionInterval
{
	CCFiniteTimeAction *_actions[2];
	ccTime _split;
	int _last;
}

/** helper constructor to create an array of sequence-able actions */
+(id) actions: (CCFiniteTimeAction*) action1, ... OF_SENTINEL;
/** helper constructor to create an array of sequence-able actions */
+(id) actions: (CCFiniteTimeAction*) action1 vaList:(va_list) args;
/** creates the action */
+(id) actionOne:(CCFiniteTimeAction*)actionOne two:(CCFiniteTimeAction*)actionTwo;
/** initializes the action */
-(id) initOne:(CCFiniteTimeAction*)actionOne two:(CCFiniteTimeAction*)actionTwo;
@end

/** Rotates a CCNode object clockwise a number of degrees by modifying its rotation attribute.
*/
@interface CCRotateBy : CCActionInterval
{
	float _angleX;
	float _startAngleX;
	float _angleY;
	float _startAngleY;
}

/** creates the action */
+(id) actionWithDuration:(ccTime)duration angle:(float)deltaAngle;
/** initializes the action */
-(id) initWithDuration:(ccTime)duration angle:(float)deltaAngle;
@end

/**  Moves a CCNode object x,y pixels by modifying it's position attribute.
 x and y are relative to the position of the object.
 Several CCMoveBy actions can be concurrently called, and the resulting
 movement will be the sum of individual movements.
 */
@interface CCMoveBy : CCActionInterval
{
	CCPoint _positionDelta;
	CCPoint _startPos;
	CCPoint _previousPos;
}

/** creates the action */
+(id) actionWithDuration: (ccTime)duration position:(CCPoint)deltaPosition;
/** initializes the action */
-(id) initWithDuration: (ccTime)duration position:(CCPoint)deltaPosition;
@end

/** Moves a CCNode object to the position x,y. x and y are absolute coordinates by modifying it's position attribute.
 Several CCMoveTo actions can be concurrently called, and the resulting
 movement will be the sum of individual movements.
 */
@interface CCMoveTo : CCMoveBy
{
	CCPoint _endPosition;
}

/** creates the action */
+(id) actionWithDuration:(ccTime)duration position:(CCPoint)position;
/** initializes the action */
-(id) initWithDuration:(ccTime)duration position:(CCPoint)position;
@end

/** Scales a CCNode object to a zoom factor by modifying its scale attribute.
 @warning This action doesn't support "reverse"
 */
@interface CCScaleTo : CCActionInterval
{
	float _scaleX;
	float _scaleY;
	float _startScaleX;
	float _startScaleY;
	float _endScaleX;
	float _endScaleY;
	float _deltaX;
	float _deltaY;
}

/** creates the action with the same scale factor for X and Y */
+(id) actionWithDuration: (ccTime)duration scale:(float) s;
/** initializes the action with the same scale factor for X and Y */
-(id) initWithDuration: (ccTime)duration scale:(float) s;
@end

/** Fades In an object that implements the CCRGBAProtocol protocol. It modifies the opacity from 0 to 255.
 The "reverse" of this action is FadeOut
 */
@interface CCFadeIn : CCActionInterval

-(void) update:(ccTime)dt;
@end

/** Fades Out an object that implements the CCRGBAProtocol protocol. It modifies the opacity from 255 to 0.
 The "reverse" of this action is FadeIn
*/
@interface CCFadeOut : CCActionInterval

-(void) update:(ccTime)dt;
@end

/** Fades an object that implements the CCRGBAProtocol protocol. It modifies the opacity from the current value to a custom one.
 @warning This action doesn't support "reverse"
 */
@interface CCFadeTo : CCActionInterval
{
	GLubyte _toOpacity;
	GLubyte _fromOpacity;
}

/** creates an action with duration and opacity */
+(id) actionWithDuration:(ccTime)duration opacity:(GLubyte)opactiy;
/** initializes the action with duration and opacity */
-(id) initWithDuration:(ccTime)duration opacity:(GLubyte)opacity;
@end

/** Delays the action a certain amount of seconds
*/
@interface CCDelayTime : CCActionInterval

-(void) update:(ccTime)dt;
@end

@class CCAnimation;
/** Animates a sprite given the name of an Animation */
@interface CCAnimate : CCActionInterval
{
	OFMutableArray		*_splitTimes;
	long			_nextFrame;
	CCAnimation			*_animation;
	size_t			_executedLoops;
}

/** animation used for the image */
@property (readwrite,nonatomic,retain) CCAnimation * animation;

/** creates the action with an Animation */
+(id) actionWithAnimation:(CCAnimation*)animation;
/** initializes the action with an Animation */
-(id) initWithAnimation:(CCAnimation*)animation;
@end
