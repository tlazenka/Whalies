/*
 * CCTexture2D, the class of cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org) written anew, on ObjFW.
 * MIT licence: see LICENSE.
 */
#import "ccTypes.h"

/** A picture from a PNG file.

 cocos2d's nodes only need to know its size, so that is all that is read here. Whoever paints the draw list
 loads the pixels.
 */
@interface CCTexture2D : OFObject
{
	OFString *_path;
	CCSize _contentSize;
	BOOL _aliased;
	OFObject *_image;
}

/** where the file is */
@property (nonatomic,readonly) OFString *path;
/** size in pixels, which are points here */
@property (nonatomic,readonly) CCSize contentSize;
/** if it is enlarged, whether its pixels are to be seen as squares. The default is that they run into each other. */
@property (nonatomic,readonly) BOOL aliased;
/** for the painter: what it has made of the picture. It is released with the texture. */
@property (nonatomic,readwrite,retain) OFObject *image;

/** Initializes a texture from a PNG file. An OFException is thrown if it isn't one. */
- (id) initWithContentsOfFile:(OFString *)path;

/** sets alias texture parameters */
- (void) setAliasTexParameters;

@end
