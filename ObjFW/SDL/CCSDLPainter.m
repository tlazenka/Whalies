/*
 * Paints a CCDrawList with SDL's renderer.
 */
#import "CCSDLPainter.h"

/** What has become of a CCTexture2D */
@interface CCSDLImage : OFObject
{
	SDL_Texture *_texture;
}

@property (nonatomic,readonly) SDL_Texture *texture;

-(id) initWithTexture:(CCTexture2D *)texture renderer:(SDL_Renderer *)renderer;

@end

@implementation CCSDLImage

@synthesize texture = _texture;

-(id) initWithTexture:(CCTexture2D *)texture renderer:(SDL_Renderer *)renderer
{
	if( (self=[super init]) ) {
		SDL_Surface *file = SDL_LoadPNG(texture.path.UTF8String);
		SDL_Surface *surface = SDL_ConvertSurface(file, SDL_PIXELFORMAT_RGBA32);

		SDL_DestroySurface(file);
		// as iOS loads them, and cocos2d blends them
		SDL_PremultiplySurfaceAlpha(surface, false);
		_texture = SDL_CreateTextureFromSurface(renderer, surface);
		SDL_DestroySurface(surface);
		if( ! _texture )
			CCLOGWARN(@"%@: %s", texture.path, SDL_GetError());

		SDL_SetTextureScaleMode(_texture, texture.aliased ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
	}
	return self;
}

-(void) dealloc
{
	SDL_DestroyTexture(_texture);
	[super dealloc];
}

@end

@implementation CCSDLPainter

-(id) initWithRenderer:(SDL_Renderer *)renderer size:(CCSize)size
{
	if( (self=[super initWithSize:size]) ) {
		_renderer = renderer;
		_picture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, _width, _height);
		SDL_SetTextureScaleMode(_picture, SDL_SCALEMODE_LINEAR);
		// It is opaque, whatever painting has left in its alpha channel.
		SDL_SetTextureBlendMode(_picture, SDL_BLENDMODE_NONE);
	}
	return self;
}

-(void) dealloc
{
	SDL_DestroyTexture(_picture);
	OFFreeMemory(_indices);
	[super dealloc];
}

#pragma mark CCSDLPainter - painting

-(void) beginPicture
{
	SDL_SetRenderTarget(_renderer, _picture);
	SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
	SDL_RenderClear(_renderer);
}

-(void) endPicture
{
	SDL_SetRenderTarget(_renderer, NULL);
}

-(OFObject *) newImageOfTexture:(CCTexture2D *)texture
{
	return [[CCSDLImage alloc] initWithTexture:texture renderer:_renderer];
}

/** Two triangles for each rectangle. They meet from the bottom left to the top right: along the other diagonal SDL's
 software renderer recognizes upright rectangles, and blends those without a texture as if the color weren't premultiplied.
 */
-(void) indexRects:(size_t)count
{
	static const int triangles[6] = { 1, 2, 3, 1, 3, 0 };

	if( count <= _indexed )
		return;
	_indices = OFResizeMemory(_indices, count, sizeof(triangles));
	for( size_t i = 6 * _indexed; i < 6 * count; i++ )
		_indices[i] = 4 * (i / 6) + triangles[i % 6];
	_indexed = count;
}

-(void) paintRects:(const CCCorner *)corners count:(size_t)count image:(OFObject *)image color:(ccColor4B)c additive:(BOOL)additive
{
	SDL_Texture *texture = image ? ((CCSDLImage *)image).texture : NULL;
	// premultiplied in whole numbers, like the colors of cocos2d's quads
	const SDL_FColor color = { c.r * c.a / 255 / 255.0f, c.g * c.a / 255 / 255.0f, c.b * c.a / 255 / 255.0f, c.a / 255.0f };
	// SDL_BLENDMODE_ADD multiplies with the alpha once more, as cocos2d's particles do.
	const SDL_BlendMode mode = additive ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_BLEND_PREMULTIPLIED;

	if( image && ! texture )
		return;
	if( texture )
		SDL_SetTextureBlendMode(texture, mode);
	else
		SDL_SetRenderDrawBlendMode(_renderer, mode);

	[self indexRects:count];
	// All corners have the same color: from one to the next it is no step.
	SDL_RenderGeometryRaw(_renderer, texture, &corners->x, sizeof(CCCorner), &color, 0, &corners->u, sizeof(CCCorner),
						  4 * count, _indices, 6 * count, sizeof(int));
}

-(void) beginClipping:(CCRect)part
{
	SDL_SetRenderClipRect(_renderer, &(SDL_Rect){ part.origin.x, part.origin.y, part.size.width, part.size.height });
}

-(void) endClipping
{
	SDL_SetRenderClipRect(_renderer, NULL);
}

#pragma mark CCSDLPainter - the window

/** The window in its pixels, which can be smaller than the points that SDL's events count in */
-(CCSize) window
{
	int width = 0, height = 0;

	SDL_GetCurrentRenderOutputSize(_renderer, &width, &height);
	return CCSizeMake(width, height);
}

-(void) show
{
	CCRect place = [self placeInWindow:[self window]];

	SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
	SDL_RenderClear(_renderer);
	SDL_RenderTexture(_renderer, _picture, NULL,
					  &(SDL_FRect){ place.origin.x, place.origin.y, place.size.width, place.size.height });
}

-(CCPoint) convertToView:(CCPoint)windowPoint
{
	float x, y;

	SDL_RenderCoordinatesFromWindow(_renderer, windowPoint.x, windowPoint.y, &x, &y);
	return [self convertToView:ccp(x, y) inWindow:[self window]];
}

-(SDL_Surface *) copyPicture
{
	SDL_SetRenderTarget(_renderer, _picture);

	SDL_Surface *copy = SDL_RenderReadPixels(_renderer, NULL);

	SDL_SetRenderTarget(_renderer, NULL);
	return copy;
}

@end
