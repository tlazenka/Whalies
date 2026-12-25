/*
 * CCTextureCache, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCTexture2D.h"

/** Singleton that handles the loading of textures
 * Once the texture is loaded, the next time it will return
 * a reference of the previously loaded texture reducing memory
 */
@interface CCTextureCache : OFObject
{
	OFMutableDictionary *_textures;
}

/** Returns the shared instance of the cache */
+ (CCTextureCache *) sharedTextureCache;

/** Returns a Texture2D object given an file image
 * If the file image was not previously loaded, it will create a new CCTexture2D
 *  object and it will return it. It will use the filename as a key.
 * Otherwise it will return a reference of a previously loaded image.
 * It returns nil if there is no such file.
 */
-(CCTexture2D*) addImage: (OFString*) filename;

/** Removes unused textures
 * Textures that have a retain count of 1 will be deleted
 * It is convenient to call this method after when starting a new Scene
 */
-(void) removeUnusedTextures;

@end
