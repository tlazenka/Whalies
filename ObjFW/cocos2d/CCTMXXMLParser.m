/*
 * CCTMXXMLParser, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2009-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCTMXXMLParser.h"
#import "CCFileUtils.h"
#import "CCTMXObjectGroup.h"
#import "ccMacros.h"

enum {
	TMXPropertyNone,
	TMXPropertyMap,
	TMXPropertyLayer,
	TMXPropertyObjectGroup,
	TMXPropertyObject,
	TMXPropertyTile
};

#pragma mark TMXLayerInfo

@implementation CCTMXLayerInfo

@synthesize name = _name, layerSize = _layerSize, tiles = _tiles, visible = _visible, opacity = _opacity, properties = _properties;

-(id) init
{
	if( (self=[super init]) )
		_properties = [[OFMutableDictionary alloc] init];

	return self;
}

- (void) dealloc
{
	[_name release];
	[_tiles release];
	[_properties release];
	[super dealloc];
}

@end

#pragma mark TMXTilesetInfo

@implementation CCTMXTilesetInfo

@synthesize name = _name, firstGid = _firstGid, tileSize = _tileSize, spacing = _spacing, margin = _margin, sourceImage = _sourceImage, imageSize = _imageSize;

- (void) dealloc
{
	[_sourceImage release];
	[_name release];
	[super dealloc];
}

-(CCRect) rectForGID:(unsigned int)gid
{
	CCRect rect;
	rect.size = _tileSize;

	gid = gid - _firstGid;

	int max_x = (_imageSize.width - _margin*2 + _spacing) / (_tileSize.width + _spacing);

	rect.origin.x = (gid % max_x) * (_tileSize.width + _spacing) + _margin;
	rect.origin.y = (gid / max_x) * (_tileSize.height + _spacing) + _margin;

	return rect;
}

@end

#pragma mark CCTMXMapInfo

@implementation CCTMXMapInfo

@synthesize mapSize = _mapSize, layers = _layers, tilesets = _tilesets, tileSize = _tileSize, objectGroups = _objectGroups, properties = _properties;
@synthesize tileProperties = _tileProperties;

+(id) formatWithTMXFile:(OFString*)tmxFile
{
	return [[[self alloc] initWithTMXFile:tmxFile] autorelease];
}

-(id) initWithTMXFile:(OFString*)tmxFile
{
	self = [super init];

	@try {
		_filename = [tmxFile copy];
		_layers = [[OFMutableArray alloc] init];
		_tilesets = [[OFMutableArray alloc] init];
		_objectGroups = [[OFMutableArray alloc] init];
		_properties = [[OFMutableDictionary alloc] init];
		_tileProperties = [[OFMutableDictionary alloc] init];
		_currentString = [[OFMutableString alloc] init];
		_parentElement = TMXPropertyNone;

		OFXMLParser *parser = [OFXMLParser parser];
		parser.delegate = self;
		[parser parseStream:[OFFile fileWithPath:[[CCFileUtils sharedFileUtils] fullPathForFilename:tmxFile] mode:@"r"]];
	} @catch (id e) {
		[self release];
		@throw e;
	}
	return self;
}

- (void) dealloc
{
	[_tilesets release];
	[_layers release];
	[_filename release];
	[_currentString release];
	[_objectGroups release];
	[_properties release];
	[_tileProperties release];
	[super dealloc];
}

/** Those of the element whose <properties> are being read */
-(OFMutableDictionary *) propertiesOfParentElement
{
	switch( _parentElement ) {
		case TMXPropertyMap:
			return _properties;
		case TMXPropertyLayer:
			return [(CCTMXLayerInfo *)[_layers lastObject] properties];
		case TMXPropertyObjectGroup:
			return [(CCTMXObjectGroup *)[_objectGroups lastObject] properties];
		case TMXPropertyObject:
			return [[(CCTMXObjectGroup *)[_objectGroups lastObject] objects] lastObject];
		case TMXPropertyTile:
			return [_tileProperties objectForKey:[OFNumber numberWithInt:_parentGID]];
		default:
			return nil;
	}
}

// the XML parser calls here with all the elements
-(void) parser:(OFXMLParser *)parser didStartElement:(OFString *)elementName prefix:(OFString *)prefix namespace:(OFString *)namespace attributes:(OFArray *)attributes
{
	OFMutableDictionary *attributeDict = [OFMutableDictionary dictionary];
	for( OFXMLAttribute *attribute in attributes )
		[attributeDict setObject:attribute.stringValue forKey:attribute.name];

	if([elementName isEqual:@"map"]) {
		if( ! [[attributeDict objectForKey:@"orientation"] isEqual:@"orthogonal"] )
			@throw [OFInvalidFormatException exception];

		_mapSize.width = [[attributeDict objectForKey:@"width"] intValue];
		_mapSize.height = [[attributeDict objectForKey:@"height"] intValue];
		_tileSize.width = [[attributeDict objectForKey:@"tilewidth"] intValue];
		_tileSize.height = [[attributeDict objectForKey:@"tileheight"] intValue];

		// The parent element is now "map"
		_parentElement = TMXPropertyMap;

	} else if([elementName isEqual:@"tileset"]) {

		CCTMXTilesetInfo *tileset = [[[CCTMXTilesetInfo alloc] init] autorelease];
		tileset.name = [attributeDict objectForKey:@"name"];
		tileset.firstGid = [[attributeDict objectForKey:@"firstgid"] intValue];
		tileset.spacing = [[attributeDict objectForKey:@"spacing"] intValue];
		tileset.margin = [[attributeDict objectForKey:@"margin"] intValue];
		tileset.tileSize = CCSizeMake([[attributeDict objectForKey:@"tilewidth"] intValue],
									  [[attributeDict objectForKey:@"tileheight"] intValue]);
		[_tilesets addObject:tileset];

	} else if([elementName isEqual:@"image"]) {

		// build full path
		CCTMXTilesetInfo *tileset = [_tilesets lastObject];
		tileset.sourceImage = [[_filename stringByDeletingLastPathComponent] stringByAppendingPathComponent:[attributeDict objectForKey:@"source"]];

	} else if([elementName isEqual:@"tile"]) {

		_parentGID = [(CCTMXTilesetInfo *)[_tilesets lastObject] firstGid] + [[attributeDict objectForKey:@"id"] intValue];
		[_tileProperties setObject:[OFMutableDictionary dictionary] forKey:[OFNumber numberWithInt:_parentGID]];

		_parentElement = TMXPropertyTile;

	} else if([elementName isEqual:@"layer"]) {

		CCTMXLayerInfo *layer = [[[CCTMXLayerInfo alloc] init] autorelease];
		layer.name = [attributeDict objectForKey:@"name"];
		layer.layerSize = CCSizeMake([[attributeDict objectForKey:@"width"] intValue],
									 [[attributeDict objectForKey:@"height"] intValue]);
		layer.visible = ![[attributeDict objectForKey:@"visible"] isEqual:@"0"];

		if( [attributeDict objectForKey:@"opacity"] )
			layer.opacity = 255 * [[attributeDict objectForKey:@"opacity"] floatValue];
		else
			layer.opacity = 255;

		[_layers addObject:layer];

		// The parent element is now "layer"
		_parentElement = TMXPropertyLayer;

	} else if([elementName isEqual:@"data"]) {

		if( ! [[attributeDict objectForKey:@"encoding"] isEqual:@"base64"] || ! [[attributeDict objectForKey:@"compression"] isEqual:@"gzip"] )
			@throw [OFInvalidFormatException exception];

		_storingCharacters = YES;

	} else if([elementName isEqual:@"objectgroup"]) {

		CCTMXObjectGroup *objectGroup = [[[CCTMXObjectGroup alloc] init] autorelease];
		objectGroup.groupName = [attributeDict objectForKey:@"name"];
		[_objectGroups addObject:objectGroup];

		// The parent element is now "objectgroup"
		_parentElement = TMXPropertyObjectGroup;

	} else if([elementName isEqual:@"object"]) {

		OFMutableDictionary *dict = [OFMutableDictionary dictionary];

		// Parse everything automatically
		for( OFString *key in [OFArray arrayWithObjects:@"name", @"type", @"width", @"height", @"gid", nil] ) {
			OFString *value = [attributeDict objectForKey:key];
			if( value )
				[dict setObject:value forKey:key];
		}

		// But X and Y since they need special treatment
		[dict setObject:[OFNumber numberWithInt:[[attributeDict objectForKey:@"x"] intValue]] forKey:@"x"];

		// Correct y position. (Tiled uses Flipped, cocos2d uses Standard)
		int y = (_mapSize.height * _tileSize.height) - [[attributeDict objectForKey:@"y"] intValue] - [[attributeDict objectForKey:@"height"] intValue];
		[dict setObject:[OFNumber numberWithInt:y] forKey:@"y"];

		// Add the object to the objectGroup
		[[(CCTMXObjectGroup *)[_objectGroups lastObject] objects] addObject:dict];

		// The parent element is now "object"
		_parentElement = TMXPropertyObject;

	} else if([elementName isEqual:@"property"])
		[[self propertiesOfParentElement] setObject:[attributeDict objectForKey:@"value"] forKey:[attributeDict objectForKey:@"name"]];
}

-(void) parser:(OFXMLParser *)parser didEndElement:(OFString *)elementName prefix:(OFString *)prefix namespace:(OFString *)namespace
{
	if([elementName isEqual:@"data"]) {
		_storingCharacters = NO;

		OFData *packed = [OFData dataWithBase64EncodedString:[_currentString stringByDeletingEnclosingWhitespaces]];
		OFStream *stream = [OFMemoryStream streamWithMemoryAddress:(void *)packed.items size:packed.count writable:NO];
		OFData *tiles = [[OFGZIPStream streamWithStream:stream mode:@"r"] readDataUntilEndOfStream];

		CCTMXLayerInfo *layer = [_layers lastObject];
		if( tiles.count != layer.layerSize.width * layer.layerSize.height * sizeof(uint32_t) )
			@throw [OFInvalidFormatException exception];
		layer.tiles = tiles;

		[_currentString deleteCharactersInRange:OFMakeRange(0, _currentString.length)];

	} else if ([elementName isEqual:@"map"] || [elementName isEqual:@"layer"] || [elementName isEqual:@"objectgroup"] || [elementName isEqual:@"object"])
		// It has ended
		_parentElement = TMXPropertyNone;
}

-(void) parser:(OFXMLParser *)parser foundCharacters:(OFString *)string
{
	if (_storingCharacters)
		[_currentString appendString:string];
}

@end
