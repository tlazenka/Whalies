/*
 * CCSpriteBatchNode, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2009-2010 Ricardo Quesada, (c) 2009 Matt Oswald, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCSpriteBatchNode.h"
#import "CCTextureCache.h"
#import "ccMacros.h"

@implementation CCSpriteBatchNode

@synthesize texture = _texture;

+(id)batchNodeWithFile:(OFString*) imageFile
{
	CCTexture2D *tex = [[CCTextureCache sharedTextureCache] addImage:imageFile];
	return [[[self alloc] initWithTexture:tex] autorelease];
}

// Designated initializer
-(id)initWithTexture:(CCTexture2D *)tex
{
	if( (self=[super init]) )
		_texture = [tex retain];

	return self;
}

-(void)dealloc
{
	[_texture release];
	[super dealloc];
}

#pragma mark CCSpriteBatchNode - composition

// override addChild:
-(void) addChild:(CCSprite*)child z:(long)z tag:(long) aTag
{
	CCAssert( child != nil, @"Argument must be non-nil");
	CCAssert( [child isKindOfClass:[CCSprite class]], @"CCSpriteBatchNode only supports CCSprites as children");
	CCAssert( child.texture == _texture, @"CCSprite is not using the same texture id");

	[super addChild:child z:z tag:aTag];

	child.batchNode = self;
}

// override removeChild:
-(void)removeChild: (CCSprite *)sprite cleanup:(BOOL)doCleanup
{
	// explicit nil handling
	if (sprite == nil)
		return;

	CCAssert([_children containsObject:sprite], @"CCSpriteBatchNode doesn't contain the sprite. Can't remove it");

	// Cleanup sprite. It might be reused (issue #569)
	sprite.batchNode = nil;

	[super removeChild:sprite cleanup:doCleanup];
}

@end
