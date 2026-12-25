/*
 * CCScene, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCScene.h"
#import "CCDirector.h"

@implementation CCScene

-(id) init
{
	if( (self=[super init]) ) {
		CCSize s = [[CCDirector sharedDirector] winSize];
		self.ignoreAnchorPointForPosition = YES;
		_anchorPoint = ccp(0.5f, 0.5f);
		[self setContentSize:s];
	}

	return self;
}

@end
