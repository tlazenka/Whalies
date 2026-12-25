/*
 * CCTMXXMLParser, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2009-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "ccTypes.h"

@class CCTMXObjectGroup;

/* CCTMXLayerInfo contains the information about the layers like:
 - Layer name
 - Layer size
 - Layer opacity at creation time (it can be modified at runtime)
 - Whether the layer is visible (if it's not visible, then the CocosNode won't be created)

 This information is obtained from the TMX file.
 */
@interface CCTMXLayerInfo : OFObject
{
	OFString			*_name;
	CCSize				_layerSize;
	OFData				*_tiles;
	BOOL				_visible;
	GLubyte				_opacity;
	OFMutableDictionary	*_properties;
}

@property (nonatomic,readwrite,retain)	OFString *name;
@property (nonatomic,readwrite)			CCSize layerSize;
/** one little endian uint32_t for each tile, row by row from the top */
@property (nonatomic,readwrite,retain)	OFData *tiles;
@property (nonatomic,readwrite)			BOOL visible;
@property (nonatomic,readwrite)			GLubyte opacity;
@property (nonatomic,readonly)			OFMutableDictionary *properties;

@end

/* CCTMXTilesetInfo contains the information about the tilesets like:
 - Tileset name
 - Tileset spacing
 - Tileset margin
 - size of the tiles
 - Image used for the tiles
 - Image size

 This information is obtained from the TMX file.
 */
@interface CCTMXTilesetInfo : OFObject
{
	OFString		*_name;
	unsigned int	_firstGid;
	CCSize			_tileSize;
	unsigned int	_spacing;
	unsigned int	_margin;

	// filename containing the tiles (should be spritesheet / texture atlas)
	OFString		*_sourceImage;

	// size in pixels of the image
	CCSize			_imageSize;
}

@property (nonatomic,readwrite,retain) OFString *name;
@property (nonatomic,readwrite) unsigned int firstGid;
@property (nonatomic,readwrite) CCSize tileSize;
@property (nonatomic,readwrite) unsigned int spacing;
@property (nonatomic,readwrite) unsigned int margin;
@property (nonatomic,readwrite,retain) OFString *sourceImage;
@property (nonatomic,readwrite) CCSize imageSize;

/** where in the image a tile is */
-(CCRect) rectForGID:(unsigned int)gid;

@end

/* CCTMXMapInfo contains the information about the map like:
 - Map orientation (hexagonal, isometric or orthogonal)
 - Tile size
 - Map size

 And it also contains:
 - Layers (an array of TMXLayerInfo objects)
 - Tilesets (an array of TMXTilesetInfo objects)
 - ObjectGroups (an array of TMXObjectGroupInfo objects)

 This information is obtained from the TMX file.

 This reads orthogonal maps of Tiled's version 1.0, with layers in base64 and gzip and none of their tiles flipped.
 An OFException is thrown for others.
 */
@interface CCTMXMapInfo : OFObject <OFXMLParserDelegate>
{
	OFMutableString		*_currentString;
	BOOL				_storingCharacters;
	int					_parentElement;
	unsigned int		_parentGID;

	OFString			*_filename;
	CCSize				_mapSize;
	CCSize				_tileSize;
	OFMutableArray		*_layers;
	OFMutableArray		*_tilesets;
	OFMutableArray		*_objectGroups;
	OFMutableDictionary	*_properties;
	OFMutableDictionary	*_tileProperties;
}

@property (nonatomic,readonly) CCSize mapSize;
@property (nonatomic,readonly) CCSize tileSize;
@property (nonatomic,readonly) OFMutableArray *layers;
@property (nonatomic,readonly) OFMutableArray *tilesets;
@property (nonatomic,readonly) OFMutableArray *objectGroups;
@property (nonatomic,readonly) OFMutableDictionary *properties;
/** the properties of tiles, by their GID (an OFNumber) */
@property (nonatomic,readonly) OFMutableDictionary *tileProperties;

/** creates a TMX Format with a tmx file */
+(id) formatWithTMXFile:(OFString*)tmxFile;
/** initializes a TMX format with a tmx file */
-(id) initWithTMXFile:(OFString*)tmxFile;

@end
