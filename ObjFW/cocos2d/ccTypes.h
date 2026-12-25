/*
 * ccTypes, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "Support/ccGeometry.h"

/** Seconds. cocos2d has CGFloat here, a double on every iPhone since the 5s. */
typedef double ccTime;
typedef uint8_t GLubyte;

/** RGB color composed of bytes 3 bytes */
typedef struct ccColor3B { GLubyte r, g, b; } ccColor3B;
/** RGBA color composed of 4 bytes */
typedef struct ccColor4B { GLubyte r, g, b, a; } ccColor4B;
/** RGBA color composed of 4 floats */
typedef struct ccColor4F { float r, g, b, a; } ccColor4F;

static inline ccColor3B ccc3(GLubyte r, GLubyte g, GLubyte b) { return (ccColor3B){ r, g, b }; }
static inline ccColor4B ccc4(GLubyte r, GLubyte g, GLubyte b, GLubyte a) { return (ccColor4B){ r, g, b, a }; }

static const ccColor3B ccWHITE = { 255, 255, 255 };
static const ccColor3B ccBLACK = { 0, 0, 0 };
static const ccColor3B ccRED = { 255, 0, 0 };
static const ccColor3B ccGRAY = { 166, 166, 166 };
