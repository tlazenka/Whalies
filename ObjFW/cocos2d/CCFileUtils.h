/*
 * CCFileUtils, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import <ObjFW/ObjFW.h>

/** Helper class to handle file operations: it knows where the game's files are.

 cocos2d's also looks for variants of a file for retina screens and iPads. The game has none.
 */
@interface CCFileUtils : OFObject
{
	OFString *_resourcePath;
}

/** The folder with the pictures, maps and sounds. NSBundle has no counterpart: the app says where they are. */
@property (nonatomic,readwrite,copy) OFString *resourcePath;

/** returns the shared file utils instance */
+(CCFileUtils*) sharedFileUtils;

/** Returns the fullpath of an filename, which is that itself if it is absolute. */
-(OFString*) fullPathForFilename:(OFString*)filename;

@end
