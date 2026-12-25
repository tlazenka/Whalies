/*
 * CCTouch, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "ccTypes.h"

/** A finger on the screen, or the mouse with its button down: UITouch. */
@interface CCTouch : OFObject
{
	CCPoint _locationInView;
}

/** Where it is in the view: in points, with the origin at the top left. The director's convertToGL: turns that around. */
@property (nonatomic,readwrite) CCPoint locationInView;

@end

/**
 CCTouchOneByOneDelegate.

 You get exactly one CCTouch per call, and can *claim* it by returning YES in ccTouchBegan. Updates of claimed
 touches are sent only to the delegate(s) that claimed them. So if you get a move/
 ended/cancelled update you're sure it is your touch. This frees you from doing a
 lot of checks when doing multi-touch.
 */
@protocol CCTouchOneByOneDelegate <OFObject>

/** Return YES to claim the touch. */
- (BOOL)ccTouchBegan:(CCTouch *)touch;
@optional
// touch updates:
- (void)ccTouchMoved:(CCTouch *)touch;
- (void)ccTouchEnded:(CCTouch *)touch;
- (void)ccTouchCancelled:(CCTouch *)touch;
@end

/** CCTouchDispatcher.
 Object that handles all the touch events.
 The dispatcher dispatches events to the registered delegates, one touch at the time. They can "swallow" touches
 (avoid the propagation of the event).

 cocos2d also has "standard" delegates, which get all touches at once. They are not here.
 */
@interface CCTouchDispatcher : OFObject
{
	OFMutableArray	*_handlers;

	// While touches are on their way the handlers stay as they are; changes are made afterwards.
	BOOL			_locked;
	OFMutableArray	*_handlersToAdd;
	OFMutableArray	*_delegatesToRemove;

	BOOL			_dispatchEvents;
}

/** Whether or not the events are going to be dispatched. Default: YES */
@property (nonatomic,readwrite) BOOL dispatchEvents;

/** The delegates in the order in which they are offered a touch */
@property (nonatomic,readonly) OFArray *delegates;

/** Adds a touch delegate to the dispatcher's list. The lower the priority, the earlier it is asked, and among equals
 the last one added is asked first.
 IMPORTANT: The delegate will be retained.
 */
-(void) addTargetedDelegate:(id<CCTouchOneByOneDelegate>) delegate priority:(long)priority swallowsTouches:(BOOL)swallowsTouches;
/** Removes a touch delegate.
 The delegate will be released
 */
-(void) removeDelegate:(id) delegate;

-(void) touchBegan:(CCTouch *)touch;
-(void) touchMoved:(CCTouch *)touch;
-(void) touchEnded:(CCTouch *)touch;
-(void) touchCancelled:(CCTouch *)touch;

@end
