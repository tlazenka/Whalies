/*
 * CCLabelBMFont, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCSpriteBatchNode.h"

@class CCBMFontConfiguration;

/** CCLabelBMFont is a subclass of CCSpriteBatchNode

 Features:
 - Treats each character like a CCSprite. This means that each individual character can be:
   - rotated
   - scaled
   - translated
   - tinted
   - change the opacity
 - It can be used as part of a menu item.
 - anchorPoint can be used to align the "label"
 - Supports AngelCode text format

 Limitations:
  - All inner characters are using an anchorPoint of (0.5, 0.5) and it is not recommend to change it
    because it might affect the rendering
  - Here: no kerning, and lines are broken where the string says so, aligned at the left. The game's fonts have no
    kernings, and its labels are one line each.
 */
@interface CCLabelBMFont : CCSpriteBatchNode <CCRGBAProtocol>
{
	// string to render
	OFString *_string;

	CCBMFontConfiguration *_configuration;

	// texture RGBA
	GLubyte		_displayedOpacity, _realOpacity;
	ccColor3B	_displayedColor, _realColor;
	BOOL		_cascadeOpacityEnabled, _cascadeColorEnabled;
}

/** the string that is rendered */
@property (nonatomic,readwrite,copy) OFString *string;

/** Purges the cached data.
 Removes from memory the cached configurations.
 */
+(void) purgeCachedData;

/** creates a BMFont label with an initial string and the FNT file. */
+(id) labelWithString:(OFString*)string fntFile:(OFString*)fntFile;

/** init a BMFont label with an initial string and the FNT file */
-(id) initWithString:(OFString*)string fntFile:(OFString*)fntFile;

@end
