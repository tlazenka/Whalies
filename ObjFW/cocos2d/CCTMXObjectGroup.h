/*
 * CCTMXObjectGroup, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2010 Neophit, (c) 2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import <ObjFW/ObjFW.h>

/** CCTMXObjectGroup represents the TMX object group.
*/
@interface CCTMXObjectGroup : OFObject
{
	OFString			*_groupName;
	OFMutableArray		*_objects;
	OFMutableDictionary	*_properties;
}

/** name of the group */
@property (nonatomic,readwrite,retain) OFString *groupName;
/** array of the objects: each is an OFMutableDictionary of its attributes and properties, "x" and "y" with the origin
 at the bottom left */
@property (nonatomic,readonly) OFMutableArray *objects;
/** list of properties stored in a dictionary */
@property (nonatomic,readonly) OFMutableDictionary *properties;

/** return the dictionary for the specific object name.
 It will return the 1st object found on the array for the given name.
 */
-(OFMutableDictionary*) objectNamed:(OFString *)objectName;

@end
