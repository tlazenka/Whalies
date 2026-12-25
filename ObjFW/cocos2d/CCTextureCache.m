/*
 * CCTextureCache, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCTextureCache.h"
#import "CCFileUtils.h"

@implementation CCTextureCache

static CCTextureCache *sharedTextureCache = nil;

+ (CCTextureCache *)sharedTextureCache
{
	if (!sharedTextureCache)
		sharedTextureCache = [[self alloc] init];

	return sharedTextureCache;
}

-(id) init
{
	if( (self=[super init]) )
		_textures = [[OFMutableDictionary alloc] init];

	return self;
}

-(void) dealloc
{
	[_textures release];
	[super dealloc];
}

-(CCTexture2D*) addImage: (OFString*) filename
{
	CCTexture2D *tex = [_textures objectForKey:filename];

	if( ! tex ) {
		OFString *path = [[CCFileUtils sharedFileUtils] fullPathForFilename:filename];
		if( ! [[OFFileManager defaultManager] fileExistsAtPath:path] )
			return nil;

		tex = [[[CCTexture2D alloc] initWithContentsOfFile:path] autorelease];
		[_textures setObject:tex forKey:filename];
	}
	return tex;
}

-(void) removeUnusedTextures
{
	for( OFString *key in [_textures allKeys] )
		if( [[_textures objectForKey:key] retainCount] == 1 )
			[_textures removeObjectForKey:key];
}

@end
