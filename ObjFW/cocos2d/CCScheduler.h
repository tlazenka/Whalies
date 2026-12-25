/*
 * CCScheduler, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */

#import "Support/uthash.h"
#import "ccTypes.h"
#import "ccMacros.h"

// Priority level reserved for system services.
#define kCCPrioritySystem INT_MIN

// Minimum priority level for user scheduling.
#define kCCPriorityNonSystemMin (kCCPrioritySystem+1)

typedef void (*TICK_IMP)(id, SEL, ccTime);

/** Light weight timer */
@interface CCTimer : OFObject
{
	ccTime		_interval;
	ccTime		_elapsed;
	BOOL		_runForever;
	BOOL		_useDelay;
	unsigned int		_nTimesExecuted;
	unsigned int		_repeat; //0 = once, 1 is 2 x executed
	ccTime		_delay;
}

/** interval in seconds */
@property (nonatomic, readwrite, assign) ccTime interval;

/** triggers the timer */
-(void) update: (ccTime) dt;
@end

@interface CCTimerTargetSelector : CCTimer
{
	id			_target;
	SEL			_selector;
	TICK_IMP	_impMethod;
}

/** selector */
@property (nonatomic,readonly)	SEL selector;

/** Initializes a timer with a target, a selector, an interval in seconds, repeat in number of times to repeat, delay in seconds */
-(id) initWithTarget:(id)t selector:(SEL)s interval:(ccTime) seconds repeat:(unsigned int) r delay:(ccTime) d;
@end

/** CCScheduler is responsible of triggering the scheduled callbacks.
 You should not use OFTimer. Instead use this class.

 There are 2 different types of callbacks (selectors):

	- update selector: the 'update' selector will be called every frame. You can customize the priority.
	- custom selector: A custom selector will be called every frame, or with a custom interval of time

 The 'custom selectors' should be avoided when possible. It is faster, and consumes less memory to use the 'update selector'.

*/

struct _listEntry;
struct _hashSelectorEntry;
struct _hashUpdateEntry;

@interface CCScheduler : OFObject
{
	//
	// "updates with priority" stuff
	//
	struct _listEntry			*updatesNeg;	// list of priority < 0
	struct _listEntry			*updates0;		// list priority == 0
	struct _listEntry			*updatesPos;	// list priority > 0
	struct _hashUpdateEntry		*hashForUpdates;	// hash used to fetch quickly the list entries for pause,delete,etc.

	// Used for "selectors with interval"
	struct _hashSelectorEntry	*hashForTimers;
	struct _hashSelectorEntry	*currentTarget;
	BOOL						currentTargetSalvaged;

	// Optimization
	TICK_IMP			impMethod;
	SEL					updateSelector;

	BOOL				updateHashLocked; // If true unschedule will not remove anything from a hash. Elements will only be marked for deletion.
}

/** 'update' the scheduler.
 You should NEVER call this method, unless you know what you are doing.
 */
-(void) update:(ccTime)dt;

/** The scheduled method will be called every 'interval' seconds.
 If paused is YES, then it won't be called until it is resumed.
 If 'interval' is 0, it will be called every frame, but if so, it recommended to use 'scheduleUpdateForTarget:' instead.
 If the selector is already scheduled, then only the interval parameter will be updated without re-scheduling it again.
 repeat lets the action be repeated repeat + 1 times, use kCCRepeatForever to let the action run continuously
 delay is the amount of time the action will wait before it'll start

 */
-(void) scheduleSelector:(SEL)selector forTarget:(id)target interval:(ccTime)interval repeat:(unsigned int)repeat delay:(ccTime)delay paused:(BOOL)paused;

/** Schedules the 'update' selector for a given target with a given priority.
 The 'update' selector will be called every frame.
 The lower the priority, the earlier it is called.
 */
-(void) scheduleUpdateForTarget:(id)target priority:(long)priority paused:(BOOL)paused;

/** Unshedules a selector for a given target.
 If you want to unschedule the "update", use unscheudleUpdateForTarget.
 */
-(void) unscheduleSelector:(SEL)selector forTarget:(id)target;

/** Unschedules the update selector for a given target
 */
-(void) unscheduleUpdateForTarget:(id)target;

/** Unschedules all selectors and blocks for a given target.
 This also includes the "update" selector.
 */
-(void) unscheduleAllForTarget:(id)target;

/** Pauses the target.
 All scheduled selectors/update for a given target won't be 'ticked' until the target is resumed.
 If the target is not present, nothing happens.
 */
-(void) pauseTarget:(id)target;

/** Resumes the target.
 The 'target' will be unpaused, so all schedule selectors/update will be 'ticked' again.
 If the target is not present, nothing happens.
 */
-(void) resumeTarget:(id)target;
@end
