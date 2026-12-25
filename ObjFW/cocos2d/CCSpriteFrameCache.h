/*
 * CCSpriteFrameCache, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2009 Jason Booth, (c) 2009 Robert J Payne, (c) 2008-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCSpriteFrame.h"

/** Singleton that handles the loading of the sprite frames.
 It saves in a cache the sprite frames.
 */
@interface CCSpriteFrameCache : OFObject
{
	OFMutableDictionary *_spriteFrames;
	OFMutableSet *_loadedFilenames;
}

/** Returns the shared instance of the Sprite Frame cache */
+ (CCSpriteFrameCache *) sharedSpriteFrameCache;

/** Adds multiple Sprite Frames from a plist file, unless it is loaded already.
 A texture will be loaded automatically. The texture name will composed by replacing the .plist suffix with .png .
 Of the four formats that cocos2d reads this knows the first, 0.
 */
-(void) addSpriteFramesWithFile:(OFString*)plist;

/** Removes unused sprite frames.
 Sprite Frames that have a retain count of 1 will be deleted.
 It is convenient to call this method after when starting a new Scene.
 */
-(void) removeUnusedSpriteFrames;

/** Returns an Sprite Frame that was previously added.
 If the name is not found it will return nil.
 You should retain the returned copy if you are going to use it.
 */
-(CCSpriteFrame*) spriteFrameByName:(OFString*)name;

@end
