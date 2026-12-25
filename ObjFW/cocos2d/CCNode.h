/*
 * CCNode, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2009 Valentin Milea, (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */

#import "ccTypes.h"
#import "CCProtocols.h"
#import "Support/CCArray.h"

enum {
	kCCNodeTagInvalid = -1,
};

@class CCGrid;
@class CCScheduler;
@class CCActionManager;
@class CCAction;

/** CCNode is the main element. Anything thats gets drawn or contains things that get drawn is a CCNode.
 The most popular CCNodes are: CCScene, CCLayer, CCSprite, CCMenu.

 The main features of a CCNode are:
 - They can contain other CCNode nodes (addChild, getChildByTag, removeChild, etc)
 - They can schedule periodic callback (schedule, unschedule, etc)
 - They can execute actions (runAction, stopAction, etc)

 Some CCNode nodes provide extra functionality for them or their children.

 Subclassing a CCNode usually means (one/all) of:
 - overriding init to initialize resources and schedule callbacks
 - create callbacks to handle the advancement of time
 - overriding draw to render the node

 Order in transformations
 -# The node will be translated (position)
 -# The node will be rotated (rotation, rotationX, rotationY)
 -# The node will be scaled (scale, scaleX, scaleY)
 -# If the node has an active grid, only the grid's tiles that are on show it
 */
@interface CCNode : OFObject
{
	// rotation angle
	float _rotationX, _rotationY;

	// scaling factors
	float _scaleX, _scaleY;

	// position of the node
	CCPoint _position;

	// anchor point in points
	CCPoint _anchorPointInPoints;
	// anchor point normalized (NOT in points)
	CCPoint _anchorPoint;

	// untransformed size of the node
	CCSize	_contentSize;

	// transform
	CCAffineTransform _transform;
	BOOL _isTransformDirty;

	// a Grid
	CCGrid *_grid;

	// z-order value
	long _zOrder;

	// array of children
	CCArray *_children;

	// weak ref to parent
	CCNode *_parent;

	// a tag. any number you want to assign to the node
	long _tag;

	// used to preserve sequence while sorting children with the same zOrder
	size_t _orderOfArrival;

	// scheduler used to schedule timers and updates
	CCScheduler		*_scheduler;

	// ActionManager used to handle all the actions
	CCActionManager	*_actionManager;

	// Is running
	BOOL _isRunning;

	// is visible
	BOOL _visible;
	// If YES, the Anchor Point will be (0,0) when you position the CCNode.
	// Used by CCLayer and CCScene
	BOOL _ignoreAnchorPointForPosition;

	BOOL _isReorderChildDirty;
}

/** The z order of the node relative to its "siblings": children of the same parent */
@property(nonatomic,assign) long zOrder;
/** The rotation (angle) of the node in degrees. 0 is the default rotation angle. Positive values rotate node CW. */
@property(nonatomic,readwrite,assign) float rotation;
/** The rotation (angle) of the node in degrees. 0 is the default rotation angle. Positive values rotate node CW. It only modifies the X rotation performing a horizontal rotational skew . */
@property(nonatomic,readwrite,assign) float rotationX;
/** The rotation (angle) of the node in degrees. 0 is the default rotation angle. Positive values rotate node CW. It only modifies the Y rotation performing a vertical rotational skew . */
@property(nonatomic,readwrite,assign) float rotationY;

/** The scale factor of the node. 1.0 is the default scale factor. It modifies the X and Y scale at the same time. */
@property(nonatomic,readwrite,assign) float scale;
/** The scale factor of the node. 1.0 is the default scale factor. It only modifies the X scale factor. */
@property(nonatomic,readwrite,assign) float scaleX;
/** The scale factor of the node. 1.0 is the default scale factor. It only modifies the Y scale factor. */
@property(nonatomic,readwrite,assign) float scaleY;
/** Position (x,y) of the node in points. (0,0) is the left-bottom corner. */
@property(nonatomic,readwrite,assign) CCPoint position;
/** Array of children */
@property(nonatomic,readonly) CCArray *children;
/** A CCGrid object that is used when applying effects */
@property(nonatomic,readwrite,retain) CCGrid* grid;
/** Whether of not the node is visible. Default is YES */
@property(nonatomic,readwrite,assign) BOOL visible;
/** anchorPoint is the point around which all transformations and positioning manipulations take place.
 It's like a pin in the node where it is "attached" to its parent.
 The anchorPoint is normalized, like a percentage. (0,0) means the bottom-left corner and (1,1) means the top-right corner.
 But you can use values higher than (1,1) and lower than (0,0) too.
 The default anchorPoint is (0,0). It starts in the bottom-left corner. CCSprite and other subclasses have a different default anchorPoint.
 */
@property(nonatomic,readwrite) CCPoint anchorPoint;

/** The untransformed size of the node in points
 The contentSize remains the same no matter the node is scaled or rotated.
 All nodes has a size. Layer and Scene has the same size of the screen.
 */
@property (nonatomic,readwrite) CCSize contentSize;

/** whether or not the node is running */
@property(nonatomic,readonly) BOOL isRunning;
/** A weak reference to the parent */
@property(nonatomic,readwrite,assign) CCNode* parent;
/**  If YES, the Anchor Point will be (0,0) when you position the CCNode.
 Used by CCLayer and CCScene.
 */
@property(nonatomic,readwrite,assign) BOOL ignoreAnchorPointForPosition;
/** A tag used to identify the node easily */
@property(nonatomic,readwrite,assign) long tag;

/** used internally for zOrder sorting, don't change this manually */
@property(nonatomic,readwrite) size_t orderOfArrival;

/** CCActionManager used by all the actions.
 IMPORTANT: If you set a new CCActionManager, then previously created actions are going to be removed.
 */
@property (nonatomic, readwrite, retain) CCActionManager *actionManager;

/** CCScheduler used to schedule all "updates" and timers.
 IMPORTANT: If you set a new CCScheduler, then previously created timers/update are going to be removed.
 */
@property (nonatomic, readwrite, retain) CCScheduler *scheduler;

// initializers
/** allocates and initializes a node.
 The node will be created as "autorelease".
 */
+(id) node;
/** initializes the node */
-(id) init;

// scene management

/** Event that is called every time the CCNode enters the 'stage'.
 If the CCNode enters the 'stage' with a transition, this event is called when the transition starts.
 During onEnter you can't access a sibling node.
 If you override onEnter, you shall call [super onEnter].
 */
-(void) onEnter;

/** Event that is called when the CCNode enters in the 'stage'.
 If the CCNode enters the 'stage' with a transition, this event is called when the transition finishes.
 If you override onEnterTransitionDidFinish, you shall call [super onEnterTransitionDidFinish].
 */
-(void) onEnterTransitionDidFinish;

/** Event that is called every time the CCNode leaves the 'stage'.
 If the CCNode leaves the 'stage' with a transition, this event is called when the transition finishes.
 During onExit you can't access a sibling node.
 If you override onExit, you shall call [super onExit].
 */
-(void) onExit;

/** callback that is called every time the CCNode leaves the 'stage'.
 If the CCNode leaves the 'stage' with a transition, this callback is called when the transition starts.
 */
-(void) onExitTransitionDidStart;

// composition: ADD

/** Adds a child to the container with z-order as 0.
 If the child is added to a 'running' node, then 'onEnter' and 'onEnterTransitionDidFinish' will be called immediately.
 */
-(void) addChild: (CCNode*)node;

/** Adds a child to the container with a z-order.
 If the child is added to a 'running' node, then 'onEnter' and 'onEnterTransitionDidFinish' will be called immediately.
 */
-(void) addChild: (CCNode*)node z:(long)z;

/** Adds a child to the container with z order and tag.
 If the child is added to a 'running' node, then 'onEnter' and 'onEnterTransitionDidFinish' will be called immediately.
 */
-(void) addChild: (CCNode*)node z:(long)z tag:(long)tag;

/** Removes a child from the container. It will also cleanup all running actions depending on the cleanup parameter.
 */
-(void) removeChild: (CCNode*)node cleanup:(BOOL)cleanup;

// composition: GET
/** Gets a child from the container given its tag
 @return returns a CCNode object
 */
-(CCNode*) getChildByTag:(long) tag;

/** performance improvement, Sort the children array once before drawing, instead of every time when a child is added or reordered
 don't call this manually unless a child added needs to be removed in the same frame */
- (void) sortAllChildren;

/** Event that is called when the running node is no longer running (eg: its CCScene is being removed from the "stage" ).
 On cleanup you should break any possible circular references.
 CCNode's cleanup removes any possible scheduled timer and/or any possible action.
 If you override cleanup, you shall call [super cleanup]
 */
-(void) cleanup;

// draw

/** Override this method to draw your own node.
 Add what is to be seen to the director's draw list: see CCDrawList.h.
 You shall NOT call [super draw];
 */
-(void) draw;

/** recursive method that visit its children and draw them */
-(void) visit;

// actions

/** Executes an action, and returns the action that is executed.
 The node becomes the action's target.
 @warning Starting from v0.8 actions don't retain their target anymore.
 @return An Action pointer
 */
-(CCAction*) runAction: (CCAction*) action;
/** Removes all actions from the running action list */
-(void) stopAllActions;

/** schedules the "update" selector with a custom priority. This selector will be called every frame.
 Scheduled selectors with a lower priority will be called before the ones that have a higher value.
 Only one "update" selector could be scheduled per node (You can't have 2 'update' selectors).

 */
-(void) scheduleUpdateWithPriority:(long)priority;

/* unschedules the "update" method.

 */
-(void) unscheduleUpdate;

/** schedules a selector.
 The scheduled selector will be ticked every frame
 */
-(void) schedule: (SEL) s;
/** schedules a custom selector with an interval time in seconds.
 If time is 0 it will be ticked every frame.
 If time is 0, it is recommended to use 'scheduleUpdate' instead.

 If the selector is already scheduled, then the interval parameter will be updated without scheduling it again.
 */
-(void) schedule: (SEL) s interval:(ccTime)seconds;
/**
 repeat will execute the action repeat + 1 times, for a continues action use kCCRepeatForever
 delay is the amount of time the action will wait before execution
 */
-(void) schedule:(SEL)selector interval:(ccTime)interval repeat: (unsigned int) repeat delay:(ccTime) delay;

/** unschedules a custom selector.*/
-(void) unschedule: (SEL) s;

/** unschedule all scheduled selectors: custom selectors, and the 'update' selector.
 Actions are not affected by this method.
 */
-(void) unscheduleAllSelectors;

/** resumes all scheduled selectors and actions.
 Called internally by onEnter
 */
-(void) resumeSchedulerAndActions;
/** pauses all scheduled selectors and actions.
 Called internally by onExit
 */
-(void) pauseSchedulerAndActions;

// transformation methods

/** Returns the matrix that transform the node's (local) space coordinates into the parent's space coordinates.
 */
- (CCAffineTransform)nodeToParentTransform;
/** Returns the world affine transform matrix. */
- (CCAffineTransform)nodeToWorldTransform;
/** Returns the inverse world affine transform matrix. */
- (CCAffineTransform)worldToNodeTransform;
/** Converts a Point to node (local) space coordinates.
 */
- (CCPoint)convertToNodeSpace:(CCPoint)worldPoint;
/** Converts a Point to world space coordinates.
 */
- (CCPoint)convertToWorldSpace:(CCPoint)nodePoint;
@end

#pragma mark - CCNodeRGBA

/** CCNodeRGBA is a subclass of CCNode that implements the CCRGBAProtocol protocol.

 All features from CCNode are valid, plus the following new features:
 - opacity
 - RGB colors

 Opacity/Color propagates into children that conform to the CCRGBAProtocol if cascadeOpacity/cascadeColor is enabled.
 */
@interface CCNodeRGBA : CCNode <CCRGBAProtocol>
{
	GLubyte		_displayedOpacity, _realOpacity;
	ccColor3B	_displayedColor, _realColor;
	BOOL		_cascadeColorEnabled, _cascadeOpacityEnabled;
}

@end
