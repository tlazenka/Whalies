/*
 * CCLayer, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCLayer.h"
#import "CCDirector.h"
#import "CCDrawList.h"
#import "ccMacros.h"

#pragma mark Layer

@implementation CCLayer

-(id) init
{
	if( (self=[super init]) ) {

		CCSize s = [[CCDirector sharedDirector] winSize];
		_anchorPoint = ccp(0.5f, 0.5f);
		[self setContentSize:s];
		self.ignoreAnchorPointForPosition = YES;

		_touchEnabled = NO;
	}

	return self;
}

#pragma mark Layer - Touch related

-(BOOL) isTouchEnabled
{
	return _touchEnabled;
}

-(void) setTouchEnabled:(BOOL)enabled
{
	if( _touchEnabled != enabled ) {
		_touchEnabled = enabled;
		if( _isRunning) {
			if( enabled )
				[self registerWithTouchDispatcher];
			else {
				CCDirector *director = [CCDirector sharedDirector];
				[[director touchDispatcher] removeDelegate:self];
			}
		}
	}
}

-(void) registerWithTouchDispatcher
{
	[[[CCDirector sharedDirector] touchDispatcher] addTargetedDelegate:self priority:0 swallowsTouches:YES];
}

-(BOOL) ccTouchBegan:(CCTouch *)touch
{
	CCAssert(NO, @"Layer#ccTouchBegan override me");
	return YES;
}

#pragma mark Layer - Callbacks

-(void) onEnter
{
	// register 'parent' nodes first
	// since events are propagated in reverse order
	if (_touchEnabled)
		[self registerWithTouchDispatcher];

	// then iterate over all the children
	[super onEnter];
}

-(void) onExit
{
	CCDirector *director = [CCDirector sharedDirector];

	if( _touchEnabled )
		[[director touchDispatcher] removeDelegate:self];

	[super onExit];
}

@end

#pragma mark - LayerRGBA

@implementation CCLayerRGBA

@synthesize cascadeColorEnabled = _cascadeColorEnabled;
@synthesize cascadeOpacityEnabled = _cascadeOpacityEnabled;

-(id) init
{
	if ( (self=[super init]) ) {
		_displayedOpacity = _realOpacity = 255;
		_displayedColor = _realColor = ccWHITE;
		self.cascadeOpacityEnabled = NO;
		self.cascadeColorEnabled = NO;
	}
	return self;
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

-(ccColor3B) color
{
	return _realColor;
}

-(ccColor3B) displayedColor
{
	return _displayedColor;
}

- (void) setColor:(ccColor3B)color
{
	_displayedColor = _realColor = color;

	if( _cascadeColorEnabled ) {
		ccColor3B parentColor = ccWHITE;
		if( [_parent conformsToProtocol:@protocol(CCRGBAProtocol)] && [(id<CCRGBAProtocol>)_parent isCascadeColorEnabled] )
			parentColor = [(id<CCRGBAProtocol>)_parent displayedColor];
		[self updateDisplayedColor:parentColor];
	}
}

- (void)updateDisplayedOpacity:(GLubyte)parentOpacity
{
	_displayedOpacity = _realOpacity * parentOpacity/255.0;

	if (_cascadeOpacityEnabled) {
		id<CCRGBAProtocol> item;
		CCARRAY_FOREACH(_children, item) {
			if ([item conformsToProtocol:@protocol(CCRGBAProtocol)]) {
				[item updateDisplayedOpacity:_displayedOpacity];
			}
		}
	}
}

- (void)updateDisplayedColor:(ccColor3B)parentColor
{
	_displayedColor.r = _realColor.r * parentColor.r/255.0;
	_displayedColor.g = _realColor.g * parentColor.g/255.0;
	_displayedColor.b = _realColor.b * parentColor.b/255.0;

	if (_cascadeColorEnabled) {
		id<CCRGBAProtocol> item;
		CCARRAY_FOREACH(_children, item) {
			if ([item conformsToProtocol:@protocol(CCRGBAProtocol)]) {
				[item updateDisplayedColor:_displayedColor];
			}
		}
	}
}

@end

#pragma mark - LayerColor

@implementation CCLayerColor

+ (id) layerWithColor:(ccColor4B)color width:(float)w height:(float)h
{
	return [[[self alloc] initWithColor:color width:w height:h] autorelease];
}

// Designated initializer
- (id) initWithColor:(ccColor4B)color width:(float)w height:(float)h
{
	if( (self=[super init]) ) {
		_displayedColor.r = _realColor.r = color.r;
		_displayedColor.g = _realColor.g = color.g;
		_displayedColor.b = _realColor.b = color.b;
		_displayedOpacity = _realOpacity = color.a;

		[self setContentSize:CCSizeMake(w, h) ];
	}
	return self;
}

- (void) draw
{
	CCDraw *draw = [[CCDirector sharedDirector].drawList addDraw:kCCDrawColor from:self];

	draw->width = _contentSize.width;
	draw->height = _contentSize.height;
	draw->color = ccc4(_displayedColor.r, _displayedColor.g, _displayedColor.b, _displayedOpacity);
}

@end
