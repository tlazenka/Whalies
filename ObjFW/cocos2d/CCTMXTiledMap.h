/*
 * CCTMXTiledMap, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2009-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCNode.h"
#import "CCTMXLayer.h"
#import "CCTMXObjectGroup.h"

/** CCTMXTiledMap knows how to parse and render a TMX map.

 It adds support for the TMX tiled map format used by http://www.mapeditor.org: see CCTMXMapInfo for what is read of it.

 Features:
 - Each layer is a CCTMXLayer, a child of the map with its number as z and tag. A layer that is switched off isn't there.
 - Its tiles become CCSprites on demand, when you call "[layer tileAt:]"
 - The TMX layers will be aliased by default
 - Each object group is a CCTMXObjectGroup, and each object in it an OFMutableDictionary

 Limitations:
 - It only supports one tileset per layer.
 */
@interface CCTMXTiledMap : CCNode
{
	CCSize				_mapSize;
	CCSize				_tileSize;
	OFMutableArray		*_objectGroups;
	OFMutableDictionary	*_tileProperties;
}

/** the map's size property measured in tiles */
@property (nonatomic,readonly) CCSize mapSize;
/** the tiles's size property measured in pixels */
@property (nonatomic,readonly) CCSize tileSize;

/** creates a TMX Tiled Map with a TMX file.*/
+(id) tiledMapWithTMXFile:(OFString*)tmxFile;

/** initializes a TMX Tiled Map with a TMX file */
-(id) initWithTMXFile:(OFString*)tmxFile;

/** return the TMXLayer for the specific layer */
-(CCTMXLayer*) layerNamed:(OFString *)layerName;

/** return the TMXObjectGroup for the specific group */
-(CCTMXObjectGroup*) objectGroupNamed:(OFString *)groupName;

/** return properties dictionary for tile GID */
-(OFDictionary*) propertiesForGID:(unsigned int)GID;

@end
