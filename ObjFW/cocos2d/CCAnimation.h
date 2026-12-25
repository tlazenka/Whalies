/*
 * CCAnimation, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */

#import <ObjFW/ObjFW.h>

@class CCSpriteFrame;

/** CCAnimationFrame
 A frame of the animation. It contains information like:
	- sprite frame name
	- # of delay units.
	- offset

 */
@interface CCAnimationFrame : OFObject
{
	CCSpriteFrame* _spriteFrame;
	float _delayUnits;
}

/** CCSpriteFrameName to be used */
@property (nonatomic, readwrite, retain) CCSpriteFrame* spriteFrame;

/**  how many units of time the frame takes */
@property (nonatomic, readwrite) float delayUnits;

/** initializes the animation frame with a spriteframe and number of delay units */
-(id) initWithSpriteFrame:(CCSpriteFrame*)spriteFrame delayUnits:(float)delayUnits;
@end

/** A CCAnimation object is used to perform animations on the CCSprite objects.

 The CCAnimation object contains CCAnimationFrame objects, and a possible delay between the frames.
 You can animate a CCAnimation object by using the CCAnimate action. Example:

  [sprite runAction:[CCAnimate actionWithAnimation:animation]];

 */
@interface CCAnimation : OFObject
{
	OFMutableArray	*_frames;
	float			_totalDelayUnits;
	float			_delayPerUnit;
	size_t		_loops;
}

/** total Delay units of the CCAnimation. */
@property (nonatomic, readonly) float totalDelayUnits;
/** duration in seconds of the whole animation. It is the result of totalDelayUnits * delayPerUnit */
@property (nonatomic,readonly) float duration;
/** delay in seconds of the "delay unit" */
@property (nonatomic,readwrite) float delayPerUnit;
/** array of CCAnimationFrames */
@property (nonatomic,readwrite,retain) OFMutableArray *frames;
/** how many times the animation is going to loop. 0 means animation is not animated. 1, animation is executed one time, ... */
@property (nonatomic, readwrite) size_t loops;

/* Creates an animation with an array of CCSpriteFrame and a delay between frames in seconds.
 The frames will be added with one "delay unit".
 */
+(id) animationWithSpriteFrames:(OFArray*)arrayOfSpriteFrameNames delay:(float)delay;

/** Initializes a CCAnimation with an array of CCSpriteFrames and a delay between frames in seconds.
 The frames will be added with one "delay unit".
 */
-(id) initWithSpriteFrames:(OFArray *)arrayOfSpriteFrameNames delay:(float)delay;
@end
