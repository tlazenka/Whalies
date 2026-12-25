/*
 * CCDirector, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCDrawList.h"
#import "CCTouchDispatcher.h"
#import "ccTypes.h"

@class CCActionManager;
@class CCScene;
@class CCScheduler;

/** Class that creates and handle the main Window and manages how
 and when to execute the Scenes.

 The CCDirector is also responsible for:
  - giving the game its time: a CADisplayLink on iOS, whoever calls displayDidRefresh: here
  - keeping what is to be painted
  - converting touches from the view's coordinates

 Since the CCDirector is a singleton, the standard way to use it is by calling:
  - [[CCDirector sharedDirector] xxxx];
 */
@interface CCDirector : OFObject
{
	CCSize				_winSize;
	CCDrawList			*_drawList;
	CCTouchDispatcher	*_touchDispatcher;
	CCScheduler			*_scheduler;
	CCActionManager		*_actionManager;

	/* scenes */
	CCScene				*_runningScene;
	CCScene				*_nextScene;			// a weak ref: the stack retains it
	OFMutableArray		*_scenesStack;
	BOOL				_sendCleanupToScene;

	/* time */
	double				_animationInterval, _oldAnimationInterval;
	BOOL				_isAnimating, _isPaused;
	unsigned int		_refreshesPerFrame, _refreshesToSkip;
	double				_displayTime, _lastDisplayTime;
	BOOL				_nextDeltaTimeZero;
	ccTime				_dt;
	size_t				_totalFrames;
}

/** returns a shared instance of the director */
+(CCDirector *) sharedDirector;

/** The size of the view the game is made for, in points. Set it before anything else. */
@property (nonatomic,readwrite) CCSize winSize;
/** What the last frame looks like */
@property (nonatomic,readonly) CCDrawList *drawList;
/** The CCTouchDispatcher associated with this director */
@property (nonatomic,readonly) CCTouchDispatcher *touchDispatcher;
/** CCScheduler associated with this director */
@property (nonatomic,readonly) CCScheduler *scheduler;
/** CCActionManager associated with this director */
@property (nonatomic,readonly) CCActionManager *actionManager;

/** The current running Scene. Director can only run one Scene at the time */
@property (nonatomic,readonly) CCScene* runningScene;
/** Whether or not the replaced scene will receive the cleanup message.
 If the new scene is pushed, then the old scene won't receive the "cleanup" message.
 If the new scene replaces the old one, the it will receive the "cleanup" message.
 */
@property (nonatomic,readonly) BOOL sendCleanupToScene;

/** The FPS value, as the seconds between two frames */
@property (nonatomic,readwrite) double animationInterval;
/** whether or not the next delta time will be zero */
@property (nonatomic,readwrite) BOOL nextDeltaTimeZero;
/** Whether or not the Director is paused */
@property (nonatomic,readonly) BOOL isPaused;
/** How many frames were called since the director started */
@property (nonatomic,readonly) size_t totalFrames;
/** The time that the last frame was given */
@property (nonatomic,readonly) ccTime deltaTime;

/** The display has shown a frame, and there is time for another one until it refreshes again, which it does 60 times
 a second. Returns whether one was made, and the draw list is new: a paused director makes four a second.
 `timestamp` is in seconds, on any clock that doesn't read 0.
 */
-(BOOL) displayDidRefresh:(double)timestamp;

/** Converts a point of the view, with the origin at its top left, to the coordinates of the game, where it is at the
 bottom left.
 */
-(CCPoint) convertToGL: (CCPoint) p;

/** Enters the Director's main loop with the given Scene.
 Call it to run only your FIRST scene.
 Don't call it if there is already a running scene.
 */
-(void) runWithScene:(CCScene*) scene;

/** Replaces the running scene with a new one. The running scene is terminated.
 ONLY call it if there is a running scene.
 */
-(void) replaceScene: (CCScene*) scene;

/** Pauses the running scene.
 The running scene will be _drawed_ but all scheduled timers will be paused
 While paused, the draw rate will be 4 FPS to reduce CPU consumption
 */
-(void) pause;

/** Resumes the paused scene
 The scheduled timers will be activated again.
 The "delta time" will be 0 (as if the game wasn't paused)
 */
-(void) resume;

/** Stops the animation. Nothing will be drawn. The main loop won't be triggered anymore.
 If you want to pause your animation call [pause] instead.
 */
-(void) stopAnimation;

/** The main loop is triggered again.
 Call this function only if [stopAnimation] was called earlier
 @warning Don't call this function to start the main loop. To run the main loop call runWithScene
 */
-(void) startAnimation;

/** Removes cached cocos2d cached data.
 It will purge the CCTextureCache, CCLabelBMFont cache
 */
-(void) purgeCachedData;

@end
