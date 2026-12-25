/*
 * Paints a CCDrawList with a library: the part that is the same for every one.
 * MIT licence: see LICENSE.
 */
#import "CCPainter.h"
#import "CCGrid.h"
#import "CCTMXLayer.h"
#import "CCTMXXMLParser.h"
#import "CCTexture2D.h"

@interface CCPainter ()
-(void) paint:(CCDrawList *)list from:(size_t)from to:(size_t)to;
@end

@implementation CCPainter

-(id) initWithSize:(CCSize)size
{
	if( (self=[super init]) ) {
		_width = size.width;
		_height = size.height;
	}
	return self;
}

-(void) dealloc
{
	OFFreeMemory(_corners);
	[super dealloc];
}

#pragma mark CCPainter - rectangles

/** Adds a rectangle in the space of a node, and the part of the texture that goes there. What can't be seen is left out. */
-(void) addRect:(CCRect)rect part:(CCRect)part of:(const CCDraw *)draw
{
	const CCAffineTransform *t = &draw->transform;
	const float left = rect.origin.x, right = left + (float)rect.size.width;
	const float bottom = rect.origin.y, top = bottom + (float)rect.size.height;
	const float x[4] = { left, left, right, right }, y[4] = { top, bottom, bottom, top };
	float u[4] = { 0 }, v[4] = { 0 };
	int before = 0, after = 0, above = 0, below = 0;

	if( draw->texture ) {
		const CCSize size = draw->texture.contentSize;
		const float width = size.width, height = size.height;
		const float sourceLeft = part.origin.x, sourceRight = sourceLeft + (float)part.size.width;
		const float sourceTop = part.origin.y, sourceBottom = sourceTop + (float)part.size.height;

		u[0] = u[1] = (draw->flipX ? sourceRight : sourceLeft) / width;
		u[2] = u[3] = (draw->flipX ? sourceLeft : sourceRight) / width;
		v[0] = v[3] = (draw->flipY ? sourceBottom : sourceTop) / height;
		v[1] = v[2] = (draw->flipY ? sourceTop : sourceBottom) / height;
	}

	if( _count == _capacity ) {
		_capacity = _capacity ? _capacity * 2 : 64;
		_corners = OFResizeMemory(_corners, _capacity, 4 * sizeof(CCCorner));
	}

	CCCorner *corners = &_corners[4 * _count];

	for( int i = 0; i < 4; i++ ) {
		// from the bottom left of the screen, and then from the top left of the picture
		const float screenX = t->a * x[i] + t->c * y[i] + t->tx, screenY = t->b * x[i] + t->d * y[i] + t->ty;

		corners[i] = (CCCorner){ screenX, _height - screenY, u[i], v[i] };
		before += corners[i].x <= 0;
		after += corners[i].x >= _width;
		above += corners[i].y <= 0;
		below += corners[i].y >= _height;
	}
	if( before < 4 && after < 4 && above < 4 && below < 4 )
		_count++;
}

-(void) addTilesOf:(const CCDraw *)draw
{
	CCTMXLayer *layer = (CCTMXLayer *)draw->node;
	CCTMXTilesetInfo *tileset = layer.tileset;
	CCSize tile = layer.mapTileSize;
	size_t columns = layer.layerSize.width, rows = layer.layerSize.height;

	for( size_t row = 0; row < rows; row++ )
		for( size_t column = 0; column < columns; column++ ) {
			uint32_t gid = [layer drawnGIDAtColumn:column row:row];

			if( ! gid )
				continue;

			CCRect part = [tileset rectForGID:gid];

			[self addRect:CCRectMake(column * tile.width, (rows - row - 1) * tile.height, part.size.width, part.size.height)
					 part:part of:draw];
		}
}

/** Sprites, colors and tiles are all rectangles. */
-(void) paintDraw:(const CCDraw *)draw
{
	CCTexture2D *texture = draw->texture;

	if( texture && ! texture.image )
		texture.image = [[self newImageOfTexture:texture] autorelease];

	if( draw->kind == kCCDrawTiles )
		[self addTilesOf:draw];
	else
		[self addRect:CCRectMake(draw->x, draw->y, draw->width, draw->height)
				 part:CCRectMake(draw->sourceX, draw->sourceY, draw->sourceWidth, draw->sourceHeight) of:draw];
	if( _count )
		[self paintRects:_corners count:_count image:texture.image color:draw->color additive:draw->additive];
	_count = 0;
}

#pragma mark CCPainter - the list

/** A pixel belongs to the tile that its center is in. */
static int edge(double position)
{
	return ceil(position - 0.5);
}

/** Paints a part of the list once for each area of the grid that is on: tiles above each other are one area. There can't
 be another grid in it. */
-(void) paintGrid:(CCGrid *)grid list:(CCDrawList *)list from:(size_t)from to:(size_t)to
{
	size_t columns = grid.gridSize.width, rows = grid.gridSize.height;
	double width = (double)_width / columns, height = (double)_height / rows;

	for( size_t column = 0; column < columns; column++ )
		for( size_t row = 0; row < rows; row++ ) {
			size_t top = row;

			while( top < rows && [grid isTileOn:column * rows + top] )
				top++;
			if( top == row )
				continue;

			int left = edge(column * width), right = edge((column + 1) * width);
			int below = _height - edge(row * height), above = _height - edge(top * height);

			[self beginClipping:CCRectMake(left, above, right - left, below - above)];
			[self paint:list from:from to:to];
			[self endClipping];
			row = top;
		}
}

-(void) paint:(CCDrawList *)list from:(size_t)from to:(size_t)to
{
	for( size_t i = from; i < to; i++ ) {
		const CCDraw *draw = &list.draws[i];

		if( draw->kind == kCCDrawGridBegin ) {
			size_t end = i + 1;

			while( end < to && list.draws[end].kind != kCCDrawGridEnd )
				end++;
			[self paintGrid:draw->grid list:list from:i + 1 to:end];
			i = end;
		}
		else
			[self paintDraw:draw];
	}
}

-(void) paint:(CCDrawList *)list
{
	[self beginPicture];
	[self paint:list from:0 to:list.count];
	[self endPicture];
}

#pragma mark CCPainter - the window

-(CCRect) placeInWindow:(CCSize)window
{
	const float scale = fmin(window.width / _width, window.height / _height);

	return CCRectMake((window.width - _width * scale) / 2, (window.height - _height * scale) / 2, _width * scale, _height * scale);
}

-(CCPoint) convertToView:(CCPoint)windowPoint inWindow:(CCSize)window
{
	const CCRect place = [self placeInWindow:window];

	return ccp((windowPoint.x - place.origin.x) * _width / place.size.width,
			   (windowPoint.y - place.origin.y) * _height / place.size.height);
}

@end
