/*
 * CCSpriteFrame, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2011 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCNode.h"
#import "CCTexture2D.h"

/** A CCSpriteFrame has:
	- texture: A CCTexture2D that will be used by the CCSprite
	- rectangle: A rectangle of the texture

 You can modify the frame of a CCSprite by doing:

	[sprite setDisplayFrame:frame];
 */
@interface CCSpriteFrame : OFObject
{
	CCRect		_rect;
	CCPoint		_offset;
	CCSize		_originalSize;
	OFString	*_textureFilename;
}

/** rect of the frame */
@property (nonatomic,readonly) CCRect rect;

/** offset of the frame */
@property (nonatomic,readonly) CCPoint offset;

/** original size of the trimmed image */
@property (nonatomic,readonly) CCSize originalSize;

/** texture of the frame */
@property (nonatomic,readonly) CCTexture2D *texture;

/** Initializes a CCSpriteFrame with a texture, rect, offset and originalSize.
 The originalSize is the size of the frame before being trimmed.
 */
-(id) initWithTextureFilename:(OFString*)filename rect:(CCRect)rect offset:(CCPoint)offset originalSize:(CCSize)originalSize;

@end
