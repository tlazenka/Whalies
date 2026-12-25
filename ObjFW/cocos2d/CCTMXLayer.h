/*
 * CCTMXLayer, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2009-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCSpriteBatchNode.h"
#import "CCTMXXMLParser.h"

/** CCTMXLayer represents the TMX layer.

 It is a subclass of CCSpriteBatchNode. The tiles are drawn all at once: see CCDrawList.h.

 If you modify a tile on runtime, then, that tile will become a CCSprite, otherwise no CCSprite objects are created.
 */
@interface CCTMXLayer : CCSpriteBatchNode
{
	CCTMXTilesetInfo	*_tileset;
	OFString			*_layerName;
	CCSize				_layerSize;
	CCSize				_mapTileSize;
	GLubyte				_opacity;
	uint32_t			*_tiles;			// GID are 32 bit
	BOOL				*_isSprite;
}

/** name of the layer */
@property (nonatomic,readonly) OFString *layerName;
/** size of the layer in tiles */
@property (nonatomic,readonly) CCSize layerSize;
/** size of the map's tile (could be different from the tile's size) */
@property (nonatomic,readonly) CCSize mapTileSize;
/** Tileset information for the layer */
@property (nonatomic,readonly) CCTMXTilesetInfo *tileset;

/** creates a CCTMXLayer with an tileset info, a layer info and a map info */
+(id) layerWithTilesetInfo:(CCTMXTilesetInfo*)tilesetInfo layerInfo:(CCTMXLayerInfo*)layerInfo mapInfo:(CCTMXMapInfo*)mapInfo;
/** initializes a CCTMXLayer with a tileset info, a layer info and a map info */
-(id) initWithTilesetInfo:(CCTMXTilesetInfo*)tilesetInfo layerInfo:(CCTMXLayerInfo*)layerInfo mapInfo:(CCTMXMapInfo*)mapInfo;

/** returns the tile (CCSprite) at a given a tile coordinate.
 The returned CCSprite will be already added to the CCTMXLayer. Don't add it again.
 The CCSprite can be treated like any other CCSprite: rotated, scaled, translated, opacity, color, etc.
 You can remove either by calling:
	- [layer removeChild:sprite cleanup:cleanup];
 */
-(CCSprite*) tileAt:(CCPoint)tileCoordinate;

/** returns the tile gid at a given tile coordinate.
 if it returns 0, it means that the tile is empty, or outside of the map.
 */
-(uint32_t) tileGIDAt:(CCPoint)tileCoordinate;

/** returns the position in points of a given tile coordinate */
-(CCPoint) positionAt:(CCPoint)tileCoordinate;

/** for the painter: the gid of the tile that the layer draws in a column and a row (0 is the top one), 0 for none */
-(uint32_t) drawnGIDAtColumn:(size_t)column row:(size_t)row;

@end
