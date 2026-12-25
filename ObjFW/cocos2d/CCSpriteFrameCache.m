/*
 * CCSpriteFrameCache, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2009 Jason Booth, (c) 2009 Robert J Payne, (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCSpriteFrameCache.h"
#import "CCFileUtils.h"
#import "ccMacros.h"

@implementation CCSpriteFrameCache

#pragma mark CCSpriteFrameCache - Alloc, Init & Dealloc

static CCSpriteFrameCache *_sharedSpriteFrameCache = nil;

+ (CCSpriteFrameCache *)sharedSpriteFrameCache
{
	if (!_sharedSpriteFrameCache)
		_sharedSpriteFrameCache = [[CCSpriteFrameCache alloc] init];

	return _sharedSpriteFrameCache;
}

-(id) init
{
	if( (self=[super init]) ) {
		_spriteFrames = [[OFMutableDictionary alloc] init];
		_loadedFilenames = [[OFMutableSet alloc] init];
	}
	return self;
}

- (void) dealloc
{
	[_spriteFrames release];
	[_loadedFilenames release];
	[super dealloc];
}

#pragma mark CCSpriteFrameCache - loading sprite frames

-(void) addSpriteFramesWithDictionary:(OFDictionary*)dictionary textureFilename:(OFString*)textureFilename
{
	OFDictionary *framesDict = [dictionary objectForKey:@"frames"];

	// get the format
	int format = [[[dictionary objectForKey:@"metadata"] objectForKey:@"format"] intValue];

	// check the format
	if( format != 0 )
		@throw [OFInvalidFormatException exception];

	for(OFString *frameDictKey in framesDict) {
		OFDictionary *frameDict = [framesDict objectForKey:frameDictKey];

		float x = [[frameDict objectForKey:@"x"] floatValue];
		float y = [[frameDict objectForKey:@"y"] floatValue];
		float w = [[frameDict objectForKey:@"width"] floatValue];
		float h = [[frameDict objectForKey:@"height"] floatValue];
		float ox = [[frameDict objectForKey:@"offsetX"] floatValue];
		float oy = [[frameDict objectForKey:@"offsetY"] floatValue];
		int ow = abs([[frameDict objectForKey:@"originalWidth"] intValue]);
		int oh = abs([[frameDict objectForKey:@"originalHeight"] intValue]);

		// add sprite frame
		CCSpriteFrame *spriteFrame = [[CCSpriteFrame alloc] initWithTextureFilename:textureFilename
																			   rect:CCRectMake(x, y, w, h)
																			 offset:ccp(ox, oy)
																	   originalSize:CCSizeMake(ow, oh)];
		[_spriteFrames setObject:spriteFrame forKey:frameDictKey];
		[spriteFrame release];
	}
}

-(void) addSpriteFramesWithFile:(OFString*)plist
{
	if( [_loadedFilenames containsObject:plist] )
		return;

	OFString *path = [[CCFileUtils sharedFileUtils] fullPathForFilename:plist];
	OFDictionary *dict = [[OFString stringWithContentsOfFile:path] objectByParsingPropertyList];

	// build texture path by replacing file extension
	OFString *texturePath = [[plist stringByDeletingPathExtension] stringByAppendingPathExtension:@"png"];

	[self addSpriteFramesWithDictionary:dict textureFilename:texturePath];
	[_loadedFilenames addObject:plist];
}

#pragma mark CCSpriteFrameCache - removing

-(void) removeUnusedSpriteFrames
{
	BOOL removed = NO;
	OFArray *keys = [_spriteFrames allKeys];

	for( OFString *key in keys ) {
		if( [[_spriteFrames objectForKey:key] retainCount] == 1 ) {
			[_spriteFrames removeObjectForKey:key];
			removed = YES;
		}
	}

	// XXX. Since we don't know the .plist file that originated the frame, we must remove all .plist from the cache
	if( removed )
		[_loadedFilenames removeAllObjects];
}

#pragma mark CCSpriteFrameCache - getting

-(CCSpriteFrame*) spriteFrameByName:(OFString*)name
{
	CCSpriteFrame *frame = [_spriteFrames objectForKey:name];
	if( ! frame )
		CCLOGWARN(@"cocos2d: CCSpriteFrameCache: Frame '%@' not found", name);

	return frame;
}

@end
