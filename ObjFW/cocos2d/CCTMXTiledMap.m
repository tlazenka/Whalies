/*
 * CCTMXTiledMap, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2009-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCTMXTiledMap.h"
#import "CCTMXXMLParser.h"
#import "ccMacros.h"

@implementation CCTMXTiledMap

@synthesize mapSize = _mapSize;
@synthesize tileSize = _tileSize;

+(id) tiledMapWithTMXFile:(OFString*)tmxFile
{
	return [[[self alloc] initWithTMXFile:tmxFile] autorelease];
}

-(id) initWithTMXFile:(OFString*)tmxFile
{
	if ((self=[super init]))
		[self buildWithMapInfo:[CCTMXMapInfo formatWithTMXFile:tmxFile]];

	return self;
}

-(void) dealloc
{
	[_objectGroups release];
	[_tileProperties release];
	[super dealloc];
}

-(void) buildWithMapInfo:(CCTMXMapInfo*)mapInfo
{
	_mapSize = mapInfo.mapSize;
	_tileSize = mapInfo.tileSize;
	_objectGroups = [mapInfo.objectGroups retain];
	_tileProperties = [mapInfo.tileProperties retain];

	int idx=0;

	for( CCTMXLayerInfo *layerInfo in mapInfo.layers ) {

		if( layerInfo.visible ) {
			CCNode *child = [CCTMXLayer layerWithTilesetInfo:[self tilesetForLayer:layerInfo map:mapInfo] layerInfo:layerInfo mapInfo:mapInfo];
			[self addChild:child z:idx tag:idx];

			// update content size with the max size
			CCSize childSize = [child contentSize];
			CCSize currentSize = [self contentSize];
			currentSize.width = MAX( currentSize.width, childSize.width );
			currentSize.height = MAX( currentSize.height, childSize.height );
			[self setContentSize:currentSize];

			idx++;
		}
	}
}

// The last tileset that begins at or before any tile of the layer
-(CCTMXTilesetInfo*) tilesetForLayer:(CCTMXLayerInfo*)layerInfo map:(CCTMXMapInfo*)mapInfo
{
	const uint32_t *tiles = layerInfo.tiles.items;
	size_t count = layerInfo.tiles.count / sizeof(uint32_t);

	for( CCTMXTilesetInfo *tileset in [mapInfo.tilesets reversedArray] ) {
		for( size_t pos = 0; pos < count; pos++ ) {
			uint32_t gid = OFFromLittleEndian32(tiles[pos]);

			// gid == 0 --> empty tile
			if( gid != 0 && gid >= tileset.firstGid )
				return tileset;
		}
	}

	// If all the tiles are 0, return empty tileset
	return nil;
}

-(CCTMXLayer*) layerNamed:(OFString *)layerName
{
	CCTMXLayer *layer;
	CCARRAY_FOREACH(_children, layer) {
		if([layer isKindOfClass:[CCTMXLayer class]] && [layer.layerName isEqual:layerName])
			return layer;
	}

	// layer not found
	return nil;
}

-(CCTMXObjectGroup*) objectGroupNamed:(OFString *)groupName
{
	for( CCTMXObjectGroup *objectGroup in _objectGroups ) {
		if( [objectGroup.groupName isEqual:groupName] )
			return objectGroup;
	}

	// objectGroup not found
	return nil;
}

-(OFDictionary*) propertiesForGID:(unsigned int)GID
{
	return [_tileProperties objectForKey:[OFNumber numberWithInt:GID]];
}

@end
