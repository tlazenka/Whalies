/*
 * CCSpriteFrame, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2011 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCSpriteFrame.h"
#import "CCTextureCache.h"

@implementation CCSpriteFrame

@synthesize rect = _rect, offset = _offset, originalSize = _originalSize;

-(id) initWithTextureFilename:(OFString *)filename rect:(CCRect)rect offset:(CCPoint)offset originalSize:(CCSize)originalSize
{
	if( (self=[super init]) ) {
		_textureFilename = [filename copy];
		_rect = rect;
		_offset = offset;
		_originalSize = originalSize;
	}
	return self;
}

- (void) dealloc
{
	[_textureFilename release];
	[super dealloc];
}

-(CCTexture2D*) texture
{
	return [[CCTextureCache sharedTextureCache] addImage:_textureFilename];
}

@end
