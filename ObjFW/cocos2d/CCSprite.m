/*
 * CCSprite, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCSprite.h"
#import "CCDirector.h"
#import "CCSpriteFrame.h"
#import "CCSpriteFrameCache.h"
#import "CCTextureCache.h"
#import "ccMacros.h"

@implementation CCSprite

@synthesize texture = _texture, textureRect = _rect, batchNode = _batchNode;
@synthesize flipX = _flipX, flipY = _flipY;

+(id)spriteWithFile:(OFString*)filename
{
	return [[[self alloc] initWithFile:filename] autorelease];
}

+(id)spriteWithSpriteFrame:(CCSpriteFrame*)spriteFrame
{
	return [[[self alloc] initWithSpriteFrame:spriteFrame] autorelease];
}

+(id)spriteWithSpriteFrameName:(OFString*)spriteFrameName
{
	CCSpriteFrame *frame = [[CCSpriteFrameCache sharedSpriteFrameCache] spriteFrameByName:spriteFrameName];

	CCAssert(frame!=nil, @"Invalid spriteFrameName: %@", spriteFrameName);
	return [self spriteWithSpriteFrame:frame];
}

// designated initializer
-(id) initWithTexture:(CCTexture2D*)texture rect:(CCRect)rect
{
	if( (self = [super init]) )
	{
		_flipY = _flipX = NO;

		// default transform anchor: center
		_anchorPoint =  ccp(0.5f, 0.5f);

		_batchNode = nil;

		[self setTexture:texture];
		[self setTextureRect:rect untrimmedSize:rect.size];
	}
	return self;
}

-(id) initWithFile:(OFString*)filename
{
	CCAssert(filename != nil, @"Invalid filename for sprite");

	CCTexture2D *texture = [[CCTextureCache sharedTextureCache] addImage: filename];
	if( texture ) {
		CCRect rect = CCRectZero;
		rect.size = texture.contentSize;
		return [self initWithTexture:texture rect:rect];
	}

	[self release];
	return nil;
}

- (id) initWithSpriteFrame:(CCSpriteFrame*)spriteFrame
{
	CCAssert(spriteFrame!=nil, @"Invalid spriteFrame for sprite");

	id ret = [self initWithTexture:spriteFrame.texture rect:spriteFrame.rect];
	[self setDisplayFrame:spriteFrame];
	return ret;
}

- (void) dealloc
{
	[_texture release];
	[super dealloc];
}

-(void) setTextureRect:(CCRect)rect untrimmedSize:(CCSize)untrimmedSize
{
	[self setContentSize:untrimmedSize];
	_rect = rect;
}

-(void) setDisplayFrame:(CCSpriteFrame*)frame
{
	_unflippedOffsetPositionFromCenter = frame.offset;

	// update texture before updating texture rect
	[self setTexture:frame.texture];
	[self setTextureRect:frame.rect untrimmedSize:frame.originalSize];
}

-(void) draw
{
	if( ! _texture )
		return;

	CCPoint relativeOffset = _unflippedOffsetPositionFromCenter;

	// issue #732
	if( _flipX )
		relativeOffset.x = -relativeOffset.x;
	if( _flipY )
		relativeOffset.y = -relativeOffset.y;

	CCDraw *draw = [[CCDirector sharedDirector].drawList addDraw:kCCDrawSprite from:self];

	draw->texture = _texture;
	draw->sourceX = _rect.origin.x;
	draw->sourceY = _rect.origin.y;
	draw->sourceWidth = _rect.size.width;
	draw->sourceHeight = _rect.size.height;
	draw->flipX = _flipX;
	draw->flipY = _flipY;
	draw->x = relativeOffset.x + (_contentSize.width - _rect.size.width) / 2;
	draw->y = relativeOffset.y + (_contentSize.height - _rect.size.height) / 2;
	draw->width = _rect.size.width;
	draw->height = _rect.size.height;
	draw->color = ccc4(_displayedColor.r, _displayedColor.g, _displayedColor.b, _displayedOpacity);
}

@end
