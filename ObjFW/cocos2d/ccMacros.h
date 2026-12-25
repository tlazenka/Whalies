/*
 * ccMacros, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import <ObjFW/ObjFW.h>

#include <float.h>
#include <limits.h>
#include <math.h>

#import "Support/ccMath.h"

/* Foundation has these, ObjFW does not. */
#ifndef MIN
#define MIN(A, B) ({ __typeof__(A) a_ = (A); __typeof__(B) b_ = (B); a_ < b_ ? a_ : b_; })
#endif
#ifndef MAX
#define MAX(A, B) ({ __typeof__(A) a_ = (A); __typeof__(B) b_ = (B); a_ < b_ ? b_ : a_; })
#endif
#ifndef ABS
#define ABS(A) ({ __typeof__(A) a_ = (A); a_ < 0 ? -a_ : a_; })
#endif

/* NSAssert, with its message. Like there, a release build (NDEBUG) checks nothing. */
#ifdef NDEBUG
#define CCAssert(condition, ...) do {} while (0)
#else
#define CCAssert(condition, ...) do { \
	if (!(condition)) { \
		OFLog(@"%s:%d: %@", __FILE__, __LINE__, [OFString stringWithFormat:__VA_ARGS__]); \
		abort(); \
	} \
} while (0)
#endif

/** Something is wrong with what the game was given, but it can go on. */
#define CCLOGWARN(...) OFLog(__VA_ARGS__)

/** returns a random float between -1 and 1 */
#define CCRANDOM_MINUS1_1() ((ccRandom() / (float)0x3fffffff) - 1.0f)
/** returns a random float between 0 and 1 */
#define CCRANDOM_0_1() ((ccRandom() / (float)0x7fffffff))

/** converts degrees to radians */
#define CC_DEGREES_TO_RADIANS(__ANGLE__) ((__ANGLE__) * 0.01745329252f) // PI / 180

#define kCCRepeatForever (UINT_MAX - 1)
