/*
 * CCSprite, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCNode.h"
#import "CCTexture2D.h"

@class CCSpriteBatchNode;
@class CCSpriteFrame;

/** CCSprite is a 2d image ( http://en.wikipedia.org/wiki/Sprite_(computer_graphics) )
 *
 * CCSprite can be created with an image, or with a sub-rectangle of an image.
 *
 * To modify the opacity/color, change "opacity"/"color" properties. The default anchorPoint in CCSprite is (0.5, 0.5).
 */
@interface CCSprite : CCNodeRGBA
{
	CCTexture2D			*_texture;
	CCSpriteBatchNode	*_batchNode;	// weak reference

	// sprite rectangle
	CCRect	_rect;

	// Offset Position (used by Zwoptex)
	CCPoint _unflippedOffsetPositionFromCenter;

	// image is flipped
	BOOL	_flipX;
	BOOL	_flipY;
}

/** the texture used to draw it */
@property (nonatomic,readwrite,retain) CCTexture2D *texture;
/** returns the texture rect of the CCSprite in points */
@property (nonatomic,readonly) CCRect textureRect;
/** whether or not the sprite is flipped horizontally.
 It only flips the texture of the sprite, and not the texture of the sprite's children.
 Also, flipping the texture doesn't alter the anchorPoint.
 If you want to flip the anchorPoint too, and/or to flip the children too use:

	sprite.scaleX *= -1;
 */
@property (nonatomic,readwrite) BOOL flipX;
/** whether or not the sprite is flipped vertically.
 It only flips the texture of the sprite, and not the texture of the sprite's children.
 Also, flipping the texture doesn't alter the anchorPoint.
 If you want to flip the anchorPoint too, and/or to flip the children too use:

	sprite.scaleY *= -1;
 */
@property (nonatomic,readwrite) BOOL flipY;
/** weak reference to the CCSpriteBatchNode the CCSprite is in */
@property (nonatomic,readwrite,assign) CCSpriteBatchNode *batchNode;

/** Creates an sprite with an sprite frame.
 */
+(id) spriteWithSpriteFrame:(CCSpriteFrame*)spriteFrame;

/** Creates an sprite with an sprite frame name.
 An CCSpriteFrame will be fetched from the CCSpriteFrameCache by name.
 */
+(id) spriteWithSpriteFrameName:(OFString*)spriteFrameName;

/** Creates an sprite with an image filename.
 The rect used will be the size of the image.
 The offset will be (0,0).
 It returns nil if there is no such file.
 */
+(id) spriteWithFile:(OFString*)filename;

/** Initializes an sprite with a texture and a rect in points (unrotated)
 The offset will be (0,0).
 IMPORTANT: This is the designated initializer.
 */
-(id) initWithTexture:(CCTexture2D*)texture rect:(CCRect)rect;

/** Initializes an sprite with an sprite frame.
 */
-(id) initWithSpriteFrame:(CCSpriteFrame*)spriteFrame;

/** Initializes an sprite with an image filename.
 The rect used will be the size of the image.
 The offset will be (0,0).
 */
-(id) initWithFile:(OFString*)filename;

/** set the texture rect and untrimmed size of the CCSprite in points. */
-(void) setTextureRect:(CCRect)rect untrimmedSize:(CCSize)size;

/** sets a new display frame to the CCSprite. */
-(void) setDisplayFrame:(CCSpriteFrame*)newFrame;

@end
