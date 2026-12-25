/*
 * CCTexture2D, the class of cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org) written anew, on ObjFW.
 * MIT licence: see LICENSE.
 */
#import "CCTexture2D.h"

@implementation CCTexture2D

@synthesize path = _path, contentSize = _contentSize, aliased = _aliased, image = _image;

static uint32_t bigEndian(const unsigned char *bytes)
{
	return (uint32_t)bytes[0] << 24 | (uint32_t)bytes[1] << 16 | (uint32_t)bytes[2] << 8 | bytes[3];
}

- (id) initWithContentsOfFile:(OFString *)path
{
	self = [super init];

	@try {
		// the signature, then the length and the name of the first chunk, which begins with width and height
		static const unsigned char start[16] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n', 0, 0, 0, 13, 'I', 'H', 'D', 'R' };
		unsigned char header[24];

		OFFile *file = [OFFile fileWithPath:path mode:@"r"];
		[file readIntoBuffer:header exactLength:sizeof(header)];
		if( memcmp(header, start, sizeof(start)) != 0 )
			@throw [OFInvalidFormatException exception];

		_contentSize = CCSizeMake(bigEndian(header + 16), bigEndian(header + 20));
		_path = [path copy];
	} @catch (id e) {
		[self release];
		@throw e;
	}
	return self;
}

- (void) dealloc
{
	[_path release];
	[_image release];
	[super dealloc];
}

- (void) setAliasTexParameters
{
	_aliased = YES;
}

@end
