/*
 * CCArray, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2010 ForzeField Studios S.L. MIT licence: see LICENSE.
 */
#import "ccCArray.h"

/** A convenience macro to iterate over a CCArray using. It is faster than the "fast enumeration" interface. */
#define CCARRAY_FOREACH(__array__, __object__) \
if (__array__ && __array__->data->num > 0) \
for (id const *__arr__ = __array__->data->arr, *end = __array__->data->arr + __array__->data->num - 1; \
	__arr__ <= end && ((__object__ = *__arr__) != nil || true); \
	__arr__++)

/** The children of a node */
@interface CCArray : OFObject <OFFastEnumeration>
{
	@public ccArray *data;
}

- (id) initWithCapacity:(size_t)capacity;

- (size_t) count;
- (BOOL) containsObject:(id)object;
- (void) removeObject:(id)object;
- (void) makeObjectsPerformSelector:(SEL)aSelector;

@end
