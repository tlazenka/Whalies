/*
 * CCTMXObjectGroup, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2010 Neophit, (c) 2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCTMXObjectGroup.h"

@implementation CCTMXObjectGroup

@synthesize groupName = _groupName, objects = _objects, properties = _properties;

-(id) init
{
	if( (self=[super init]) ) {
		_objects = [[OFMutableArray alloc] init];
		_properties = [[OFMutableDictionary alloc] init];
	}
	return self;
}

-(void) dealloc
{
	[_groupName release];
	[_objects release];
	[_properties release];
	[super dealloc];
}

-(OFMutableDictionary*) objectNamed:(OFString *)objectName
{
	for( OFMutableDictionary *object in _objects ) {
		if( [[object objectForKey:@"name"] isEqual:objectName] )
			return object;
	}

	// object not found
	return nil;
}

@end
