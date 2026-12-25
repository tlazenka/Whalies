/*
 * CCProtocols, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "ccTypes.h"

/// CC RGBA protocol
@protocol CCRGBAProtocol <OFObject>
/** sets and returns the color (tint) */
@property (nonatomic) ccColor3B color;
/** returns the displayed color */
@property (nonatomic, readonly) ccColor3B displayedColor;
/** whether or not color should be propagated to its children */
@property (nonatomic, getter = isCascadeColorEnabled) BOOL cascadeColorEnabled;

/** recursive method that updates display color */
- (void)updateDisplayedColor:(ccColor3B)color;

/** sets and returns the opacity.
 Values goes from 0 to 255, where 255 means fully opaque.
 */
@property (nonatomic) GLubyte opacity;
/** returns the displayed opacity */
@property (nonatomic, readonly) GLubyte displayedOpacity;
/** whether or not opacity should be propagated to its children */
@property (nonatomic, getter = isCascadeOpacityEnabled) BOOL cascadeOpacityEnabled;

/** recursive method that updates the displayed opacity */
- (void)updateDisplayedOpacity:(GLubyte)opacity;
@end
