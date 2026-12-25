/*
 * CCLabelBMFont, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCLabelBMFont.h"
#import "CCFileUtils.h"
#import "CCSprite.h"
#import "CCTextureCache.h"
#import "Support/uthash.h"
#import "ccMacros.h"

#pragma mark CCBMFontConfiguration

/** One character of the font */
typedef struct ccBMFontDef {
	// ID of the character
	OFUnichar charID;
	// origin and size of the font
	CCRect rect;
	// The X and Y amount the image should be offset when drawing the image (in pixels)
	short xOffset, yOffset;
	// The amount to move the current position after drawing the character (in pixels)
	short xAdvance;
	UT_hash_handle hh;
} ccBMFontDef;

/** Has the parsed configuration of the .fnt file */
@interface CCBMFontConfiguration : OFObject
{
@public
	ccBMFontDef	*_fontDefDictionary;
	// Common Height. Should be signed (issue #1343)
	long		_commonHeight;
	OFString	*_atlasName;
}

+(CCBMFontConfiguration *) configurationWithFNTFile:(OFString*)FNTfile;
-(id) initWithFNTfile:(OFString*)FNTfile;

@end

@implementation CCBMFontConfiguration

// They are kept: a level has a dozen labels of one font.
static OFMutableDictionary *configurations = nil;

+(CCBMFontConfiguration *) configurationWithFNTFile:(OFString*)fntFile
{
	if( configurations == nil )
		configurations = [[OFMutableDictionary alloc] init];

	CCBMFontConfiguration *configuration = [configurations objectForKey:fntFile];
	if( configuration == nil ) {
		configuration = [[[self alloc] initWithFNTfile:fntFile] autorelease];
		[configurations setObject:configuration forKey:fntFile];
	}
	return configuration;
}

// What follows "name=" in a line like: char id=32 x=155 y=75 width=0 ...
// (Foundation's intValue would stop at the blank after the number. ObjFW's throws an exception.)
static int intArgument(OFString *line, OFString *name)
{
	OFString *key = [OFString stringWithFormat:@" %@=", name];
	OFRange range = [line rangeOfString:key];

	if( range.location == OFNotFound )
		@throw [OFInvalidFormatException exception];
	return (int)strtol([line substringFromIndex:range.location + range.length].UTF8String, NULL, 10);
}

-(id) initWithFNTfile:(OFString*)fntFile
{
	self = [super init];

	@try {
		OFString *contents = [OFString stringWithContentsOfFile:[[CCFileUtils sharedFileUtils] fullPathForFilename:fntFile]];

		for( OFString *line in [contents componentsSeparatedByString:@"\n"] ) {
			if([line hasPrefix:@"common "])
				_commonHeight = intArgument(line, @"lineHeight");
			else if([line hasPrefix:@"page "])
				// page id=0 file="game_font.png"
				_atlasName = [[[line componentsSeparatedByString:@"\""] objectAtIndex:1] copy];
			else if([line hasPrefix:@"char "]) {
				ccBMFontDef *element = OFAllocZeroedMemory(1, sizeof(*element));

				element->charID = intArgument(line, @"id");
				element->rect = CCRectMake(intArgument(line, @"x"), intArgument(line, @"y"),
										   intArgument(line, @"width"), intArgument(line, @"height"));
				element->xOffset = intArgument(line, @"xoffset");
				element->yOffset = intArgument(line, @"yoffset");
				element->xAdvance = intArgument(line, @"xadvance");
				HASH_ADD_INT(_fontDefDictionary, charID, element);
			}
		}
	} @catch (id e) {
		[self release];
		@throw e;
	}
	return self;
}

- (void) dealloc
{
	ccBMFontDef *current, *tmp;

	HASH_ITER(hh, _fontDefDictionary, current, tmp) {
		HASH_DEL(_fontDefDictionary, current);
		OFFreeMemory(current);
	}
	[_atlasName release];
	[super dealloc];
}

@end

#pragma mark - CCLabelBMFont

@implementation CCLabelBMFont

@synthesize string = _string;
@synthesize cascadeColorEnabled = _cascadeColorEnabled, cascadeOpacityEnabled = _cascadeOpacityEnabled;

+(void) purgeCachedData
{
	[configurations removeAllObjects];
}

#pragma mark LabelBMFont - Creation & Init

+(id) labelWithString:(OFString *)string fntFile:(OFString *)fntFile
{
	return [[[self alloc] initWithString:string fntFile:fntFile] autorelease];
}

// designated initializer
-(id) initWithString:(OFString*)theString fntFile:(OFString*)fntFile
{
	CCBMFontConfiguration *configuration = [CCBMFontConfiguration configurationWithFNTFile:fntFile];
	CCTexture2D *texture = [[CCTextureCache sharedTextureCache] addImage:configuration->_atlasName];

	if ( (self=[super initWithTexture:texture]) ) {
		_configuration = [configuration retain];

		_displayedOpacity = _realOpacity = 255;
		_displayedColor = _realColor = ccWHITE;
		_cascadeOpacityEnabled = YES;
		_cascadeColorEnabled = YES;

		_anchorPoint = ccp(0.5f, 0.5f);

		[self setString:theString];
	}

	return self;
}

-(void) dealloc
{
	[_string release];
	[_configuration release];

	[super dealloc];
}

#pragma mark LabelBMFont - Atlas generation

-(void) createFontChars
{
	long nextFontPositionX = 0;
	long nextFontPositionY = 0;
	long longestLine = 0;
	size_t quantityOfLines = 1;

	size_t stringLen = [_string length];
	if( ! stringLen )
		return;

	// quantity of lines NEEDS to be calculated before parsing the lines,
	// since the Y position needs to be calcualted before hand
	for(size_t i=0; i < stringLen-1;i++) {
		if( [_string characterAtIndex:i] == '\n')
			quantityOfLines++;
	}

	nextFontPositionY = _configuration->_commonHeight * (quantityOfLines - 1);

	ccBMFontDef *fontDef = NULL;

	for(size_t i = 0; i<stringLen; i++) {
		OFUnichar c = [_string characterAtIndex:i];

		if (c == '\n') {
			nextFontPositionX = 0;
			nextFontPositionY -= _configuration->_commonHeight;
			continue;
		}

		ccBMFontDef *element;
		HASH_FIND_INT(_configuration->_fontDefDictionary, &c, element);
		if( ! element ) {
			CCLOGWARN(@"cocos2d: CCLabelBMFont: Attempted to use character not defined in this bitmap: %C", c);
			continue;
		}
		fontDef = element;

		CCRect rect = fontDef->rect;

		CCSprite *fontChar = (CCSprite*) [self getChildByTag:i];
		if( fontChar )
		{
			// Reusing previous Sprite
			fontChar.visible = YES;
		}
		else
		{
			// New Sprite ? Set correct color, opacity, etc...
			fontChar = [[CCSprite alloc] initWithTexture:_texture rect:rect];
			[self addChild:fontChar z:i tag:i];
			[fontChar release];

			// Apply label properties
			[fontChar updateDisplayedColor:_displayedColor];
			[fontChar updateDisplayedOpacity:_displayedOpacity];
		}

		// updating previous sprite
		[fontChar setTextureRect:rect untrimmedSize:rect.size];

		// See issue 1343. cast( signed short + unsigned integer ) == unsigned integer (sign is lost!)
		long yOffset = _configuration->_commonHeight - fontDef->yOffset;
		fontChar.position = ccp( (double)nextFontPositionX + fontDef->xOffset + rect.size.width*0.5f,
								 (double)nextFontPositionY + yOffset - rect.size.height*0.5f );

		nextFontPositionX += fontDef->xAdvance;

		if (longestLine < nextFontPositionX)
			longestLine = nextFontPositionX;
	}

	CCSize size = CCSizeMake(longestLine, _configuration->_commonHeight * quantityOfLines);

	// If the last character processed has an xAdvance which is less that the width of the characters image, then we need
	// to adjust the width of the string to take this into account, or the character will overlap the end of the bounding
	// box
	if (fontDef && fontDef->xAdvance < fontDef->rect.size.width)
		size.width = longestLine + fontDef->rect.size.width - fontDef->xAdvance;

	[self setContentSize:size];
}

#pragma mark LabelBMFont - CCLabelProtocol protocol

- (void) setString:(OFString*) newString
{
	if( newString != _string ) {
		[_string release];
		_string = [newString copy];
	}

	CCSprite *child;
	CCARRAY_FOREACH(_children, child)
		child.visible = NO;

	[self createFontChars];
}

#pragma mark LabelBMFont - AnchorPoint

-(void) setAnchorPoint:(CCPoint)point
{
	if( ! CCPointEqualToPoint(point, _anchorPoint) ) {
		[super setAnchorPoint:point];
		[self createFontChars];
	}
}

#pragma mark LabelBMFont - CCRGBAProtocol protocol

-(ccColor3B) color
{
	return _realColor;
}

-(ccColor3B) displayedColor
{
	return _displayedColor;
}

-(void) setColor:(ccColor3B)color
{
	_displayedColor = _realColor = color;

	if( _cascadeColorEnabled ) {
		ccColor3B parentColor = ccWHITE;
		if( [_parent conformsToProtocol:@protocol(CCRGBAProtocol)] && [(id<CCRGBAProtocol>)_parent isCascadeColorEnabled] )
			parentColor = [(id<CCRGBAProtocol>)_parent displayedColor];
		[self updateDisplayedColor:parentColor];
	}
}

-(GLubyte) opacity
{
	return _realOpacity;
}

-(GLubyte) displayedOpacity
{
	return _displayedOpacity;
}

- (void) setOpacity:(GLubyte)opacity
{
	_displayedOpacity = _realOpacity = opacity;

	if( _cascadeOpacityEnabled ) {
		GLubyte parentOpacity = 255;
		if( [_parent conformsToProtocol:@protocol(CCRGBAProtocol)] && [(id<CCRGBAProtocol>)_parent isCascadeOpacityEnabled] )
			parentOpacity = [(id<CCRGBAProtocol>)_parent displayedOpacity];
		[self updateDisplayedOpacity:parentOpacity];
	}
}

- (void)updateDisplayedOpacity:(GLubyte)parentOpacity
{
	_displayedOpacity = _realOpacity * parentOpacity/255.0;

	CCSprite *item;
	CCARRAY_FOREACH(_children, item) {
		[item updateDisplayedOpacity:_displayedOpacity];
	}
}

- (void)updateDisplayedColor:(ccColor3B)parentColor
{
	_displayedColor.r = _realColor.r * parentColor.r/255.0;
	_displayedColor.g = _realColor.g * parentColor.g/255.0;
	_displayedColor.b = _realColor.b * parentColor.b/255.0;

	CCSprite *item;
	CCARRAY_FOREACH(_children, item) {
		[item updateDisplayedColor:_displayedColor];
	}
}

@end
