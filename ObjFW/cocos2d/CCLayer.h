/*
 * CCLayer, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCNode.h"
#import "CCTouchDispatcher.h"

/** CCLayer is a subclass of CCNode that implements the CCTouchOneByOneDelegate protocol.

 All features from CCNode are valid, plus the following new features:
 - It can receive touches
*/
@interface CCLayer : CCNode <CCTouchOneByOneDelegate>
{
	BOOL _touchEnabled;
}

/** whether or not it will receive Touch events */
@property(nonatomic, assign, getter = isTouchEnabled) BOOL touchEnabled;

/** Called when the layer enters the stage with its touches enabled, or enables them there. It asks for touches with
 priority 0 and swallows those it claims. Override it to do otherwise.
 */
-(void) registerWithTouchDispatcher;

@end

/** CCLayerRGBA is a subclass of CCLayer that implements the CCRGBAProtocol protocol.

 All features from CCLayer are valid, plus the following new features that propagate into children that conform to the CCRGBAProtocol:
 - opacity
 - RGB colors
 */
@interface CCLayerRGBA : CCLayer <CCRGBAProtocol>
{
	GLubyte		_displayedOpacity, _realOpacity;
	ccColor3B	_displayedColor, _realColor;
	BOOL		_cascadeOpacityEnabled, _cascadeColorEnabled;
}
@end

/** CCLayerColor is a CCLayerRGBA with a solid color as the background. */
@interface CCLayerColor : CCLayerRGBA

/** creates a CCLayer with color, width and height in points */
+ (id) layerWithColor: (ccColor4B)color width:(float)w height:(float)h;

/** initializes a CCLayer with color, width and height in points.
 This is the designated initializer.
 */
- (id) initWithColor:(ccColor4B)color width:(float)w height:(float)h;

@end
