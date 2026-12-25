/*
 * CCArray, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2010 ForzeField Studios S.L. MIT licence: see LICENSE.
 */
#import "CCArray.h"

@implementation CCArray

- (id) initWithCapacity:(size_t)capacity
{
	self = [super init];
	data = ccArrayNew(capacity);
	return self;
}

- (void) dealloc
{
	ccArrayFree(data);
	[super dealloc];
}

- (size_t) count
{
	return data->num;
}

- (BOOL) containsObject:(id)object
{
	return ccArrayContainsObject(data, object);
}

- (void) removeObject:(id)object
{
	ccArrayRemoveObject(data, object);
}

- (void) makeObjectsPerformSelector:(SEL)aSelector
{
	ccArrayMakeObjectsPerformSelector(data, aSelector);
}

- (int) countByEnumeratingWithState:(OFFastEnumerationState *)state objects:(id *)objects count:(int)count
{
	if (state->state == 1)
		return 0;

	state->mutationsPtr = (unsigned long *)self;
	state->itemsPtr = data->arr;
	state->state = 1;
	return (int)data->num;
}

@end
