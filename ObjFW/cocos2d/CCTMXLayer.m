/*
 * CCTMXLayer, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2009-2010 Ricardo Quesada, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCTMXLayer.h"
#import "CCDirector.h"
#import "CCDrawList.h"
#import "CCSprite.h"
#import "CCTextureCache.h"
#import "ccMacros.h"

@implementation CCTMXLayer

@synthesize layerSize = _layerSize, layerName = _layerName, tileset = _tileset, mapTileSize = _mapTileSize;

#pragma mark CCTMXLayer - init & alloc & dealloc

+(id) layerWithTilesetInfo:(CCTMXTilesetInfo*)tilesetInfo layerInfo:(CCTMXLayerInfo*)layerInfo mapInfo:(CCTMXMapInfo*)mapInfo
{
	return [[[self alloc] initWithTilesetInfo:tilesetInfo layerInfo:layerInfo mapInfo:mapInfo] autorelease];
}

-(id) initWithTilesetInfo:(CCTMXTilesetInfo*)tilesetInfo layerInfo:(CCTMXLayerInfo*)layerInfo mapInfo:(CCTMXMapInfo*)mapInfo
{
	CCTexture2D *tex = [[CCTextureCache sharedTextureCache] addImage:tilesetInfo.sourceImage];

	if((self = [super initWithTexture:tex])) {

		// layerInfo
		_layerName = [layerInfo.name copy];
		_layerSize = layerInfo.layerSize;
		_opacity = layerInfo.opacity;

		// tilesetInfo
		_tileset = [tilesetInfo retain];
		_tileset.imageSize = tex.contentSize;

		// By default all the tiles are aliased
		// pros:
		//  - easier to render
		// cons:
		//  - difficult to scale / rotate / etc.
		[tex setAliasTexParameters];

		// mapInfo
		_mapTileSize = mapInfo.tileSize;

		size_t count = _layerSize.width * _layerSize.height;
		_tiles = OFAllocMemory(count, sizeof(uint32_t));
		_isSprite = OFAllocZeroedMemory(count, sizeof(BOOL));
		memcpy(_tiles, layerInfo.tiles.items, count * sizeof(uint32_t));
		for( size_t i = 0; i < count; i++ )
			_tiles[i] = OFFromLittleEndian32(_tiles[i]);

		[self setContentSize:CCSizeMake( _layerSize.width * _mapTileSize.width, _layerSize.height * _mapTileSize.height )];
	}

	return self;
}

- (void) dealloc
{
	[_layerName release];
	[_tileset release];
	OFFreeMemory(_tiles);
	OFFreeMemory(_isSprite);

	[super dealloc];
}

#pragma mark CCTMXLayer - obtaining tiles/gids

-(CCSprite*) tileAt:(CCPoint)pos
{
	CCSprite *tile = nil;
	uint32_t gid = [self tileGIDAt:pos];

	// if GID == 0, then no tile is present
	if( gid ) {
		int z = pos.x + pos.y * _layerSize.width;
		tile = (CCSprite*) [self getChildByTag:z];

		// tile not created yet. create it
		if( ! tile ) {
			tile = [[CCSprite alloc] initWithTexture:self.texture rect:[_tileset rectForGID:gid]];
			[tile setPosition:[self positionAt:pos]];
			tile.anchorPoint = CCPointZero;
			[tile setOpacity:_opacity];

			[self addChild:tile z:z tag:z];
			[tile release];

			_isSprite[z] = YES;
		}
	}
	return tile;
}

-(uint32_t) tileGIDAt:(CCPoint)pos
{
	long idx = pos.x + pos.y * _layerSize.width;

	if( idx < 0 || idx >= _layerSize.width * _layerSize.height )
		return 0;
	return _tiles[idx];
}

-(uint32_t) drawnGIDAtColumn:(size_t)column row:(size_t)row
{
	size_t idx = column + row * (size_t)_layerSize.width;

	return _isSprite[idx] ? 0 : _tiles[idx];
}

-(CCPoint) positionAt:(CCPoint)pos
{
	return ccp( pos.x * _mapTileSize.width, (_layerSize.height - pos.y - 1) * _mapTileSize.height );
}

#pragma mark CCTMXLayer - draw

-(void) draw
{
	CCDraw *draw = [[CCDirector sharedDirector].drawList addDraw:kCCDrawTiles from:self];

	draw->texture = _texture;
	draw->width = _contentSize.width;
	draw->height = _contentSize.height;
	draw->color.a = _opacity;
}

@end
