/*
 * ccCArray, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2007 Scott Lembcke. MIT licence: see LICENSE.
 *
 * A C array of objects, retained while they are in it. Unlike OFMutableArray it takes nil: a node can be given a
 * sprite whose picture is missing.
 */
#import <ObjFW/ObjFW.h>

typedef struct ccArray {
	size_t num, max;
	id *arr;
} ccArray;

/** Allocates and initializes a new array with specified capacity */
ccArray *ccArrayNew(size_t capacity);
/** Frees array after removing all remaining objects. Silently ignores nil arr. */
void ccArrayFree(ccArray *arr);
/** Doubles array capacity */
void ccArrayDoubleCapacity(ccArray *arr);
/** Increases array capacity such that max >= num + extra. */
void ccArrayEnsureExtraCapacity(ccArray *arr, size_t extra);
/** Returns index of first occurence of object, OFNotFound if object not found. */
size_t ccArrayGetIndexOfObject(ccArray *arr, id object);
/** Returns a Boolean value that indicates whether object is present in array. */
BOOL ccArrayContainsObject(ccArray *arr, id object);
/** Appends an object. Bahaviour undefined if array doesn't have enough capacity. */
void ccArrayAppendObject(ccArray *arr, id object);
/** Appends an object. Capacity of arr is increased if needed. */
void ccArrayAppendObjectWithResize(ccArray *arr, id object);
/** Removes all objects from arr */
void ccArrayRemoveAllObjects(ccArray *arr);
/** Removes object at specified index and pushes back all subsequent objects. */
void ccArrayRemoveObjectAtIndex(ccArray *arr, size_t index);
/** Searches for the first occurance of object and removes it. If object is not found the function has no effect. */
void ccArrayRemoveObject(ccArray *arr, id object);
/** Sends to each object in arr the message identified by given selector. */
void ccArrayMakeObjectsPerformSelector(ccArray *arr, SEL sel);
