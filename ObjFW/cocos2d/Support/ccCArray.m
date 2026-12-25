/*
 * ccCArray, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2007 Scott Lembcke. MIT licence: see LICENSE.
 */
#import "ccCArray.h"

ccArray *ccArrayNew(size_t capacity)
{
	if (capacity == 0)
		capacity = 1;

	ccArray *arr = OFAllocMemory(1, sizeof(ccArray));
	arr->num = 0;
	arr->arr = OFAllocZeroedMemory(capacity, sizeof(id));
	arr->max = capacity;
	return arr;
}

void ccArrayFree(ccArray *arr)
{
	if (arr == NULL)
		return;
	ccArrayRemoveAllObjects(arr);
	OFFreeMemory(arr->arr);
	OFFreeMemory(arr);
}

void ccArrayDoubleCapacity(ccArray *arr)
{
	arr->max *= 2;
	arr->arr = OFResizeMemory(arr->arr, arr->max, sizeof(id));
}

void ccArrayEnsureExtraCapacity(ccArray *arr, size_t extra)
{
	while (arr->max < arr->num + extra)
		ccArrayDoubleCapacity(arr);
}

size_t ccArrayGetIndexOfObject(ccArray *arr, id object)
{
	for (size_t i = 0; i < arr->num; i++)
		if (arr->arr[i] == object)
			return i;
	return OFNotFound;
}

BOOL ccArrayContainsObject(ccArray *arr, id object)
{
	return ccArrayGetIndexOfObject(arr, object) != OFNotFound;
}

void ccArrayAppendObject(ccArray *arr, id object)
{
	arr->arr[arr->num] = [object retain];
	arr->num++;
}

void ccArrayAppendObjectWithResize(ccArray *arr, id object)
{
	ccArrayEnsureExtraCapacity(arr, 1);
	ccArrayAppendObject(arr, object);
}

void ccArrayRemoveAllObjects(ccArray *arr)
{
	while (arr->num > 0)
		[arr->arr[--arr->num] release];
}

void ccArrayRemoveObjectAtIndex(ccArray *arr, size_t index)
{
	[arr->arr[index] release];
	arr->num--;

	size_t remaining = arr->num - index;
	if (remaining > 0)
		memmove(&arr->arr[index], &arr->arr[index + 1], remaining * sizeof(id));
}

void ccArrayRemoveObject(ccArray *arr, id object)
{
	size_t index = ccArrayGetIndexOfObject(arr, object);
	if (index != OFNotFound)
		ccArrayRemoveObjectAtIndex(arr, index);
}

void ccArrayMakeObjectsPerformSelector(ccArray *arr, SEL sel)
{
	for (size_t i = 0; i < arr->num; i++)
		[arr->arr[i] performSelector: sel];
}
