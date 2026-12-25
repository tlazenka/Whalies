/*
 * CCScheduler, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */

// cocos2d imports
#import "CCScheduler.h"
#import "ccMacros.h"
#import "CCDirector.h"
#import "Support/uthash.h"
#import "Support/utlist.h"
#import "Support/ccCArray.h"

#pragma mark Data Structures

// A list double-linked list used for "updates with priority"
typedef struct _listEntry
{
	struct	_listEntry *prev, *next;
	TICK_IMP	impMethod;
	id			target;				// not retained (retained by hashUpdateEntry)
	long	priority;
	BOOL		paused;
	BOOL		markedForDeletion;	// selector will no longer be called and entry will be removed at end of the next tick
} tListEntry;

typedef struct _hashUpdateEntry
{
	tListEntry		**list;		// Which list does it belong to ?
	tListEntry		*entry;		// entry in the list
	id				target;		// hash key (retained)
	UT_hash_handle  hh;
} tHashUpdateEntry;

// Hash Element used for "selectors with interval"
typedef struct _hashSelectorEntry
{
	struct ccArray	*timers;
	id				target;		// hash key (retained)
	unsigned int	timerIndex;
	CCTimer			*currentTimer;
	BOOL			currentTimerSalvaged;
	BOOL			paused;
	UT_hash_handle  hh;
} tHashTimerEntry;

#pragma mark - CCTimer

@interface CCTimer ()
-(void) setupTimerWithInterval:(ccTime)seconds repeat:(unsigned int)r delay:(ccTime)d;
-(void) trigger;
-(void) cancel;
@end

@implementation CCTimer

@synthesize interval=_interval;

-(void) setupTimerWithInterval:(ccTime)seconds repeat:(unsigned int)r delay:(ccTime)d
{
	_elapsed = -1;
	_interval = seconds;
	_delay = d;
	_useDelay = (_delay > 0) ? YES : NO;
	_repeat = r;
	_runForever = (_repeat == kCCRepeatForever) ? YES : NO;
}

-(void) trigger
{
	// override me
}

-(void) cancel
{
	// override me
}

-(void) update: (ccTime) dt
{
	if( _elapsed == - 1)
	{
		_elapsed = 0;
		_nTimesExecuted = 0;
	}
	else
	{
		if (_runForever && !_useDelay)
		{//standard timer usage
			_elapsed += dt;
			if( _elapsed >= _interval ) {
				[self trigger];
				_elapsed = 0;

			}
		}
		else
		{//advanced usage
			_elapsed += dt;
			if (_useDelay)
			{
				if( _elapsed >= _delay )
				{
					[self trigger];
					_elapsed = _elapsed - _delay;
					_nTimesExecuted+=1;
					_useDelay = NO;
				}
			}
			else
			{
				if (_elapsed >= _interval)
				{
					[self trigger];
					_elapsed = 0;
					_nTimesExecuted += 1;

				}
			}

			if (!_runForever && _nTimesExecuted > _repeat)
			{	//unschedule timer
				[self cancel];
			}
		}
	}
}
@end

#pragma mark CCTimerTargetSelector

@implementation CCTimerTargetSelector

@synthesize selector=_selector;

-(id) initWithTarget:(id)t selector:(SEL)s interval:(ccTime) seconds repeat:(unsigned int) r delay:(ccTime) d
{
	if( (self=[super init]) ) {

		// target is not retained. It is retained in the hash structure
		_target = t;
		_selector = s;
		_impMethod = (TICK_IMP) [t methodForSelector:s];

		[self setupTimerWithInterval:seconds repeat:r delay:d];
	}
	return self;
}

-(void) trigger
{
	_impMethod(_target, _selector, _elapsed);
}

-(void) cancel
{
	[[[CCDirector sharedDirector] scheduler] unscheduleSelector:_selector forTarget:_target];
}

@end

#pragma mark - CCScheduler

@interface CCScheduler (Private)
-(void) removeHashElement:(tHashTimerEntry*)element;
@end

@implementation CCScheduler

- (id) init
{
	if( (self=[super init]) ) {
		// used to trigger CCTimer#update
		updateSelector = @selector(update:);
		impMethod = (TICK_IMP) [CCTimerTargetSelector instanceMethodForSelector:updateSelector];

		// updates with priority
		updates0 = NULL;
		updatesNeg = NULL;
		updatesPos = NULL;
		hashForUpdates = NULL;

		// selectors with interval
		currentTarget = NULL;
		currentTargetSalvaged = NO;
		hashForTimers = NULL;
    	updateHashLocked = NO;
	}

	return self;
}

#pragma mark CCScheduler - Timers

-(void) removeHashElement:(tHashTimerEntry*)element
{
	ccArrayFree(element->timers);
	[element->target release];
	HASH_DEL(hashForTimers, element);
	free(element);
}

-(void) scheduleSelector:(SEL)selector forTarget:(id)target interval:(ccTime)interval repeat:(unsigned int)repeat delay:(ccTime)delay paused:(BOOL)paused
{
	CCAssert( selector != NULL, @"Argument selector must be non-nil");
	CCAssert( target != nil, @"Argument target must be non-nil");

	tHashTimerEntry *element = NULL;
	HASH_FIND_PTR(hashForTimers, &target, element);

	if( ! element ) {
		element = calloc( sizeof( *element ), 1 );
		element->target = [target retain];
		HASH_ADD_PTR(hashForTimers, target, element);

		// Is this the 1st element ? Then set the pause level to all the selectors of this target
		element->paused = paused;

	} else
		CCAssert( element->paused == paused, @"CCScheduler. Trying to schedule a selector with a pause value different than the target");

	if( element->timers == NULL )
		element->timers = ccArrayNew(10);
	else
	{
		for( unsigned int i=0; i< element->timers->num; i++ ) {
			CCTimer *timer = element->timers->arr[i];
			if( [timer isKindOfClass:[CCTimerTargetSelector class]] && selector == [(CCTimerTargetSelector*)timer selector] ) {
				[timer setInterval: interval];
				return;
			}
		}
		ccArrayEnsureExtraCapacity(element->timers, 1);
	}

	CCTimerTargetSelector *timer = [[CCTimerTargetSelector alloc] initWithTarget:target selector:selector interval:interval repeat:repeat delay:delay];
	ccArrayAppendObject(element->timers, timer);
	[timer release];
}

-(void) unscheduleSelector:(SEL)selector forTarget:(id)target
{
	// explicity handle nil arguments when removing an object
	if( target==nil && selector==NULL)
		return;

	CCAssert( target != nil, @"Target MUST not be nil");
	CCAssert( selector != NULL, @"Selector MUST not be NULL");

	tHashTimerEntry *element = NULL;
	HASH_FIND_PTR(hashForTimers, &target, element);

	if( element ) {

		for( unsigned int i=0; i< element->timers->num; i++ ) {
			CCTimer *timer = element->timers->arr[i];

			if( [timer isKindOfClass:[CCTimerTargetSelector class]] && selector == [(CCTimerTargetSelector*)timer selector] ) {

				if( timer == element->currentTimer && !element->currentTimerSalvaged ) {
					[element->currentTimer retain];
					element->currentTimerSalvaged = YES;
				}

				ccArrayRemoveObjectAtIndex(element->timers, i );

				// update timerIndex in case we are in tick:, looping over the actions
				if( element->timerIndex >= i )
					element->timerIndex--;

				if( element->timers->num == 0 ) {
					if( currentTarget == element )
						currentTargetSalvaged = YES;
					else
						[self removeHashElement: element];
				}
				return;
			}
		}
	}

}

#pragma mark CCScheduler - Update Specific

-(void) appendIn:(tListEntry**)list target:(id)target paused:(BOOL)paused
{
	tListEntry *listElement = malloc( sizeof( * listElement ) );

	listElement->target = target;
	listElement->paused = paused;
	listElement->markedForDeletion = NO;
	listElement->impMethod = (TICK_IMP) [target methodForSelector:updateSelector];

	DL_APPEND(*list, listElement);

	// update hash entry for quicker access
	tHashUpdateEntry *hashElement = calloc( sizeof(*hashElement), 1 );
	hashElement->target = [target retain];
	hashElement->list = list;
	hashElement->entry = listElement;
	HASH_ADD_PTR(hashForUpdates, target, hashElement);
}

-(void) priorityIn:(tListEntry**)list target:(id)target priority:(long)priority paused:(BOOL)paused
{
	tListEntry *listElement = malloc( sizeof(*listElement) );

	listElement->target = target;
	listElement->priority = priority;
	listElement->paused = paused;
	listElement->impMethod = (TICK_IMP) [target methodForSelector:updateSelector];
	listElement->next = listElement->prev = NULL;
	listElement->markedForDeletion = NO;

	// empty list ?
	if( ! *list ) {
		DL_APPEND( *list, listElement );

	} else {
		BOOL added = NO;

		for( tListEntry *elem = *list; elem ; elem = elem->next ) {
			if( priority < elem->priority ) {

				if( elem == *list )
					DL_PREPEND(*list, listElement);
				else {
					listElement->next = elem;
					listElement->prev = elem->prev;

					elem->prev->next = listElement;
					elem->prev = listElement;
				}

				added = YES;
				break;
			}
		}

		// Not added? priority has the higher value. Append it.
		if( !added )
			DL_APPEND(*list, listElement);
	}

	// update hash entry for quicker access
	tHashUpdateEntry *hashElement = calloc( sizeof(*hashElement), 1 );
	hashElement->target = [target retain];
	hashElement->list = list;
	hashElement->entry = listElement;
	HASH_ADD_PTR(hashForUpdates, target, hashElement);
}

-(void) scheduleUpdateForTarget:(id)target priority:(long)priority paused:(BOOL)paused
{
	tHashUpdateEntry * hashElement = NULL;
	HASH_FIND_PTR(hashForUpdates, &target, hashElement);
	if( hashElement ) {
		hashElement->entry->markedForDeletion = NO;
		return;
	}

	// most of the updates are going to be 0, that's way there
	// is an special list for updates with priority 0
	if( priority == 0 )
		[self appendIn:&updates0 target:target paused:paused];

	else if( priority < 0 )
		[self priorityIn:&updatesNeg target:target priority:priority paused:paused];

	else // priority > 0
		[self priorityIn:&updatesPos target:target priority:priority paused:paused];
}

- (void) removeUpdateFromHash:(tListEntry*)entry
{
	tHashUpdateEntry * element = NULL;

	HASH_FIND_PTR(hashForUpdates, &entry->target, element);
	if( element ) {
		// list entry
		DL_DELETE( *element->list, element->entry );
		free( element->entry );

		// hash entry
		id target = element->target;
		HASH_DEL( hashForUpdates, element);
		free(element);

		// target#release should be the last one to prevent
		// a possible double-free. eg: If the [target dealloc] might want to remove it itself from there
		[target release];
	}
}

-(void) unscheduleUpdateForTarget:(id)target
{
	if( target == nil )
		return;

	tHashUpdateEntry * element = NULL;
	HASH_FIND_PTR(hashForUpdates, &target, element);
	if( element ) {
		if( updateHashLocked )
			element->entry->markedForDeletion = YES;
		else
			[self removeUpdateFromHash:element->entry];

	}
}

#pragma mark CCScheduler - Common for Update selector & Custom Selectors

-(void) unscheduleAllForTarget:(id)target
{
	// explicit nil handling
	if( target == nil )
		return;

	// Custom Selectors
	tHashTimerEntry *element = NULL;
	HASH_FIND_PTR(hashForTimers, &target, element);

	if( element ) {
		if( ccArrayContainsObject(element->timers, element->currentTimer) && !element->currentTimerSalvaged ) {
			[element->currentTimer retain];
			element->currentTimerSalvaged = YES;
		}
		ccArrayRemoveAllObjects(element->timers);
		if( currentTarget == element )
			currentTargetSalvaged = YES;
		else
			[self removeHashElement:element];
	}

	// Update Selector
	[self unscheduleUpdateForTarget:target];
}

-(void) resumeTarget:(id)target
{
	CCAssert( target != nil, @"target must be non nil" );

	// Custom Selectors
	tHashTimerEntry *element = NULL;
	HASH_FIND_PTR(hashForTimers, &target, element);
	if( element )
		element->paused = NO;

	// Update selector
	tHashUpdateEntry * elementUpdate = NULL;
	HASH_FIND_PTR(hashForUpdates, &target, elementUpdate);
	if( elementUpdate ) {
		CCAssert( elementUpdate->entry != NULL, @"resumeTarget: unknown error");
		elementUpdate->entry->paused = NO;
	}
}

-(void) pauseTarget:(id)target
{
	CCAssert( target != nil, @"target must be non nil" );

	// Custom selectors
	tHashTimerEntry *element = NULL;
	HASH_FIND_PTR(hashForTimers, &target, element);
	if( element )
		element->paused = YES;

	// Update selector
	tHashUpdateEntry * elementUpdate = NULL;
	HASH_FIND_PTR(hashForUpdates, &target, elementUpdate);
	if( elementUpdate ) {
		CCAssert( elementUpdate->entry != NULL, @"pauseTarget: unknown error");
		elementUpdate->entry->paused = YES;
	}

}

#pragma mark CCScheduler - Main Loop

-(void) update: (ccTime) dt
{
	updateHashLocked = YES;

	// Iterate all over the Updates selectors
	tListEntry *entry, *tmp;

	// updates with priority < 0
	DL_FOREACH_SAFE( updatesNeg, entry, tmp ) {
		if( ! entry->paused && !entry->markedForDeletion )
			entry->impMethod( entry->target, updateSelector, dt );
	}

	// updates with priority == 0
	DL_FOREACH_SAFE( updates0, entry, tmp ) {
		if( ! entry->paused && !entry->markedForDeletion )
			entry->impMethod( entry->target, updateSelector, dt );
	}

	// updates with priority > 0
	DL_FOREACH_SAFE( updatesPos, entry, tmp ) {
		if( ! entry->paused  && !entry->markedForDeletion )
			entry->impMethod( entry->target, updateSelector, dt );
	}

	// Iterate all over the custom selectors (CCTimers)
	for(tHashTimerEntry *elt=hashForTimers; elt != NULL; ) {

		currentTarget = elt;
		currentTargetSalvaged = NO;

		if( ! currentTarget->paused ) {

			// The 'timers' ccArray may change while inside this loop.
			for( elt->timerIndex = 0; elt->timerIndex < elt->timers->num; elt->timerIndex++) {
				elt->currentTimer = elt->timers->arr[elt->timerIndex];
				elt->currentTimerSalvaged = NO;

				impMethod( elt->currentTimer, updateSelector, dt);

				if( elt->currentTimerSalvaged ) {
					// The currentTimer told the remove itself. To prevent the timer from
					// accidentally deallocating itself before finishing its step, we retained
					// it. Now that step is done, it is safe to release it.
					[elt->currentTimer release];
				}

				elt->currentTimer = nil;
			}
		}

		// elt, at this moment, is still valid
		// so it is safe to ask this here (issue #490)
		elt = elt->hh.next;

		// only delete currentTarget if no actions were scheduled during the cycle (issue #481)
		if( currentTargetSalvaged && currentTarget->timers->num == 0 )
			[self removeHashElement:currentTarget];
	}

	// delete all updates that are morked for deletion
	// updates with priority < 0
	DL_FOREACH_SAFE( updatesNeg, entry, tmp ) {
		if( entry->markedForDeletion )
			[self removeUpdateFromHash:entry];
	}

	// updates with priority == 0
	DL_FOREACH_SAFE( updates0, entry, tmp ) {
		if( entry->markedForDeletion )
			[self removeUpdateFromHash:entry];
	}

	// updates with priority > 0
	DL_FOREACH_SAFE( updatesPos, entry, tmp ) {
		if( entry->markedForDeletion )
			[self removeUpdateFromHash:entry];
	}

	updateHashLocked = NO;
	currentTarget = NULL;
}
@end
