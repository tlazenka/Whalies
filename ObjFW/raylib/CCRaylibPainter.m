/*
 * Paints a CCDrawList with raylib.
 */
#import "CCRaylibPainter.h"

#include <rlgl.h>

/** What has become of a CCTexture2D */
@interface CCRaylibImage : OFObject
{
	Texture2D _texture;
}

@property (nonatomic,readonly) Texture2D texture;

-(id) initWithTexture:(CCTexture2D *)texture premultiply:(BOOL)premultiply;

@end

@implementation CCRaylibImage

@synthesize texture = _texture;

-(id) initWithTexture:(CCTexture2D *)texture premultiply:(BOOL)premultiply
{
	if( (self=[super init]) ) {
		Image image = LoadImage(texture.path.UTF8String);

		ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
		if( premultiply )
			ImageAlphaPremultiply(&image);
		_texture = LoadTextureFromImage(image);
		UnloadImage(image);
		if( ! IsTextureValid(_texture) )
			CCLOGWARN(@"%@ is not a picture that raylib can use", texture.path);

		SetTextureFilter(_texture, texture.aliased ? TEXTURE_FILTER_POINT : TEXTURE_FILTER_BILINEAR);
		SetTextureWrap(_texture, TEXTURE_WRAP_CLAMP);
	}
	return self;
}

-(void) dealloc
{
	UnloadTexture(_texture);
	[super dealloc];
}

@end

@implementation CCRaylibPainter

-(id) initWithSize:(CCSize)size
{
	if( (self=[super initWithSize:size]) ) {
		_picture = LoadRenderTexture(_width, _height);
		SetTextureFilter(_picture.texture, TEXTURE_FILTER_BILINEAR);
		// iOS loads pictures with their colors multiplied by their alpha, and cocos2d blends them that way. raylib's
		// software renderer has one way of blending, whatever rlSetBlendMode() is told. That is for plain colors, and
		// comes to the same.
		_premultiplies = rlGetVersion() != RL_OPENGL_SOFTWARE;
	}
	return self;
}

-(void) dealloc
{
	UnloadRenderTexture(_picture);
	[super dealloc];
}

#pragma mark CCRaylibPainter - painting

-(void) beginPicture
{
	BeginTextureMode(_picture);
	ClearBackground(BLACK);
	rlDisableBackfaceCulling();		// a node can be mirrored
}

-(void) endPicture
{
	EndBlendMode();
	rlEnableBackfaceCulling();
	EndTextureMode();
}

-(OFObject *) newImageOfTexture:(CCTexture2D *)texture
{
	return [[CCRaylibImage alloc] initWithTexture:texture premultiply:_premultiplies];
}

-(void) paintRects:(const CCCorner *)corners count:(size_t)count image:(OFObject *)image color:(ccColor4B)c additive:(BOOL)additive
{
	// raylib's default texture is a white pixel, or none with the software renderer: both leave the color as it is.
	const unsigned int texture = image ? ((CCRaylibImage *)image).texture.id : rlGetTextureIdDefault();

	if( image && ! texture )
		return;

	// BLEND_ADDITIVE multiplies with the alpha once more, as cocos2d's particles do. (The software renderer lays them
	// over the rest instead.) What has been painted so far keeps the blending it was painted with.
	rlSetBlendMode(additive ? BLEND_ADDITIVE : _premultiplies ? BLEND_ALPHA_PREMULTIPLY : BLEND_ALPHA);
	rlSetTexture(texture);
	rlBegin(RL_QUADS);
	if( _premultiplies )	// in whole numbers, like the colors of cocos2d's quads
		rlColor4ub(c.r * c.a / 255, c.g * c.a / 255, c.b * c.a / 255, c.a);
	else
		rlColor4ub(c.r, c.g, c.b, c.a);
	rlNormal3f(0, 0, 1);
	for( size_t i = 0; i < 4 * count; i++ ) {
		rlTexCoord2f(corners[i].u, corners[i].v);
		rlVertex2f(corners[i].x, corners[i].y);
	}
	rlEnd();
	rlSetTexture(0);
}

-(void) beginClipping:(CCRect)part
{
	BeginScissorMode(part.origin.x, part.origin.y, part.size.width, part.size.height);
}

-(void) endClipping
{
	EndScissorMode();
}

#pragma mark CCRaylibPainter - the window

-(void) show
{
	CCRect place = [self placeInWindow:CCSizeMake(GetScreenWidth(), GetScreenHeight())];

	ClearBackground(BLACK);
	// It is opaque, whatever painting has left in its alpha channel.
	rlDrawRenderBatchActive();
	rlDisableColorBlend();
	// A texture that has been painted is upside down.
	DrawTexturePro(_picture.texture, (Rectangle){ 0, 0, _width, -_height },
				   (Rectangle){ place.origin.x, place.origin.y, place.size.width, place.size.height }, (Vector2){ 0, 0 }, 0, WHITE);
	rlDrawRenderBatchActive();
	rlEnableColorBlend();
}

-(CCPoint) convertToView:(Vector2)windowPoint
{
	return [self convertToView:ccp(windowPoint.x, windowPoint.y) inWindow:CCSizeMake(GetScreenWidth(), GetScreenHeight())];
}

@end
