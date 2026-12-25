/*
 * CCFileUtils, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCFileUtils.h"

@implementation CCFileUtils

@synthesize resourcePath = _resourcePath;

+ (CCFileUtils*) sharedFileUtils
{
	static CCFileUtils *sharedFileUtils = nil;

	if( ! sharedFileUtils )
		sharedFileUtils = [[self alloc] init];
	return sharedFileUtils;
}

-(id) init
{
	if( (self=[super init]) )
		_resourcePath = @".";

	return self;
}

-(void) dealloc
{
	[_resourcePath release];
	[super dealloc];
}

-(OFString*) fullPathForFilename:(OFString*)filename
{
	if( [filename isAbsolutePath] )
		return filename;

	return [_resourcePath stringByAppendingPathComponent:filename];
}

@end
