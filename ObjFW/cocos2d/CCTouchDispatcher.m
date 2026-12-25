/*
 * CCTouchDispatcher, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2009 Valentin Milea. MIT licence: see LICENSE.
 */
#import "CCTouchDispatcher.h"
#import "ccMacros.h"

@implementation CCTouch

@synthesize locationInView = _locationInView;

@end

/** A delegate, its priority, and the touches it has claimed */
@interface CCTouchHandler : OFObject
{
	id<CCTouchOneByOneDelegate>	_delegate;
	long						_priority;
	BOOL						_swallowsTouches;
	OFMutableSet				*_claimedTouches;
}

@property (nonatomic,readonly) id<CCTouchOneByOneDelegate> delegate;
@property (nonatomic,readonly) long priority;
@property (nonatomic,readonly) BOOL swallowsTouches;
@property (nonatomic,readonly) OFMutableSet *claimedTouches;

-(id) initWithDelegate:(id<CCTouchOneByOneDelegate>)delegate priority:(long)priority swallowsTouches:(BOOL)swallowsTouches;

@end

@implementation CCTouchHandler

@synthesize delegate = _delegate, priority = _priority, swallowsTouches = _swallowsTouches, claimedTouches = _claimedTouches;

-(id) initWithDelegate:(id<CCTouchOneByOneDelegate>)delegate priority:(long)priority swallowsTouches:(BOOL)swallowsTouches
{
	CCAssert(delegate != nil, @"Touch delegate may not be nil");

	if( (self=[super init]) ) {
		_delegate = [delegate retain];
		_priority = priority;
		_swallowsTouches = swallowsTouches;
		_claimedTouches = [[OFMutableSet alloc] init];
	}
	return self;
}

-(void) dealloc
{
	[_delegate release];
	[_claimedTouches release];
	[super dealloc];
}

@end

@implementation CCTouchDispatcher

@synthesize dispatchEvents = _dispatchEvents;

-(id) init
{
	if( (self=[super init]) ) {
		_dispatchEvents = YES;
		_handlers = [[OFMutableArray alloc] init];
		_handlersToAdd = [[OFMutableArray alloc] init];
		_delegatesToRemove = [[OFMutableArray alloc] init];
	}
	return self;
}

-(void) dealloc
{
	[_handlers release];
	[_handlersToAdd release];
	[_delegatesToRemove release];
	[super dealloc];
}

-(OFArray *) delegates
{
	OFMutableArray *delegates = [OFMutableArray array];

	for( CCTouchHandler *handler in _handlers )
		[delegates addObject:handler.delegate];
	return delegates;
}

#pragma mark TouchDispatcher - Add and remove

static BOOL removeHandler(OFMutableArray *handlers, id delegate)
{
	size_t i = 0;

	for( CCTouchHandler *handler in handlers ) {
		if( handler.delegate == delegate ) {
			[handlers removeObjectAtIndex:i];
			return YES;
		}
		i++;
	}
	return NO;
}

-(void) forceAddHandler:(CCTouchHandler*)handler
{
	size_t i = 0;

	for( CCTouchHandler *h in _handlers ) {
		if( h.priority < handler.priority )
			i++;

		CCAssert( h.delegate != handler.delegate, @"Delegate already added to touch dispatcher.");
	}
	[_handlers insertObject:handler atIndex:i];
}

-(void) addTargetedDelegate:(id<CCTouchOneByOneDelegate>) delegate priority:(long)priority swallowsTouches:(BOOL)swallowsTouches
{
	CCTouchHandler *handler = [[[CCTouchHandler alloc] initWithDelegate:delegate priority:priority swallowsTouches:swallowsTouches] autorelease];

	if( ! _locked ) {
		[self forceAddHandler:handler];
		return;
	}
	// it was to be removed, and stays
	size_t index = [_delegatesToRemove indexOfObjectIdenticalTo:delegate];
	if( index != OFNotFound )
		[_delegatesToRemove removeObjectAtIndex:index];
	else
		[_handlersToAdd addObject:handler];
}

-(void) removeDelegate:(id) delegate
{
	if( delegate == nil )
		return;

	if( ! _locked )
		removeHandler(_handlers, delegate);
	else if( ! removeHandler(_handlersToAdd, delegate) )
		[_delegatesToRemove addObject:delegate];
}

#pragma mark TouchDispatcher - dispatch

-(void) dispatchTouch:(CCTouch *)touch selector:(SEL)selector isOver:(BOOL)isOver
{
	if( ! _dispatchEvents )
		return;

	_locked = YES;

	for( CCTouchHandler *handler in _handlers ) {

		BOOL claimed = NO;
		if( selector == @selector(ccTouchBegan:) ) {
			claimed = [handler.delegate ccTouchBegan:touch];
			if( claimed )
				[handler.claimedTouches addObject:touch];
		}

		// else (moved, ended, cancelled)
		else if( [handler.claimedTouches containsObject:touch] ) {
			claimed = YES;
			if( [handler.delegate respondsToSelector:selector] )
				[handler.delegate performSelector:selector withObject:touch];
			if( isOver )
				[handler.claimedTouches removeObject:touch];
		}

		if( claimed && handler.swallowsTouches )
			break;
	}

	_locked = NO;

	//issue 1084, 1139 first add then remove
	for( CCTouchHandler *handler in _handlersToAdd )
		[self forceAddHandler:handler];
	[_handlersToAdd removeAllObjects];

	for( id delegate in _delegatesToRemove )
		removeHandler(_handlers, delegate);
	[_delegatesToRemove removeAllObjects];
}

-(void) touchBegan:(CCTouch *)touch
{
	[self dispatchTouch:touch selector:@selector(ccTouchBegan:) isOver:NO];
}

-(void) touchMoved:(CCTouch *)touch
{
	[self dispatchTouch:touch selector:@selector(ccTouchMoved:) isOver:NO];
}

-(void) touchEnded:(CCTouch *)touch
{
	[self dispatchTouch:touch selector:@selector(ccTouchEnded:) isOver:YES];
}

-(void) touchCancelled:(CCTouch *)touch
{
	[self dispatchTouch:touch selector:@selector(ccTouchCancelled:) isOver:YES];
}

@end
