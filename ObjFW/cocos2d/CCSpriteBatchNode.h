/*
 * CCSpriteBatchNode, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2009-2010 Ricardo Quesada, (c) 2009 Matt Oswald, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCNode.h"
#import "CCSprite.h"

/** CCSpriteBatchNode is a node whose children are all sprites of one texture.

 In cocos2d it draws them in 1 single OpenGL call. Here the painter does that for whatever comes in a row with the
 same texture, so all that is left is where they belong.

 Limitations:
  - The only object that is accepted as child (or grandchild, grand-grandchild, etc...) is CCSprite or any subclass of CCSprite. eg: particles, labels and layer can't be added to a CCSpriteBatchNode.
  - Either all its children are Aliased or Antialiased. It can't be a mix. This is because "alias" is a property of the texture, and all the sprites share the same texture.
 */
@interface CCSpriteBatchNode : CCNode
{
	CCTexture2D *_texture;
}

/** the texture of all its children */
@property (nonatomic,readonly) CCTexture2D *texture;

/** creates a CCSpriteBatchNode with a file image.
 The file will be loaded using the CCTextureCache.
 */
+(id)batchNodeWithFile:(OFString*) fileImage;

/** initializes a CCSpriteBatchNode with a texture2d. */
-(id)initWithTexture:(CCTexture2D *)tex;

@end
