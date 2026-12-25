/*
 * What a frame looks like: this takes the place of cocos2d's OpenGL calls.
 * MIT licence: see LICENSE.
 */
#import "ccTypes.h"

@class CCGrid;
@class CCNode;
@class CCTexture2D;

typedef enum CCDrawKind {
	kCCDrawSprite,		// a part of a texture
	kCCDrawColor,		// a rectangle of one color
	kCCDrawTiles,		// the tiles of a CCTMXLayer: node
	kCCDrawGridBegin,	// what comes before kCCDrawGridEnd is only seen through the tiles of the grid that are on
	kCCDrawGridEnd,
} CCDrawKind;

typedef struct CCDraw {
	CCDrawKind kind;
	CCNode *node;
	CCTexture2D *texture;
	CCGrid *grid;
	// the part of the texture, in its pixels with the origin at the top left
	float sourceX, sourceY, sourceWidth, sourceHeight;
	BOOL flipX, flipY;
	// where it goes, in the node's own space, and from there to the screen: points with the origin at the bottom left
	float x, y, width, height;
	CCAffineTransform transform;
	// Every texel is multiplied by this color and opacity, and blended over what is there already.
	ccColor4B color;
	// ... or added: what is there + texel * color * (texel's alpha * opacity)^2. That is OpenGL's
	// (GL_SRC_ALPHA, GL_ONE) on premultiplied textures, which the particles of cocos2d use.
	BOOL additive;
} CCDraw;

/** Everything that has been drawn for a frame, back to front.
 The nodes add to it while the director visits the running scene. It keeps nothing alive: paint it before the next
 frame or touch.
 */
@interface CCDrawList : OFObject
{
	CCDraw *_draws;
	size_t _count, _capacity;
	CCAffineTransform *_transforms;
	size_t _depth, _maxDepth;
}

@property (nonatomic,readonly) const CCDraw *draws;
@property (nonatomic,readonly) size_t count;

-(void) removeAllDraws;

/** From here on, up to popTransform, things are drawn in the space of a node with this transform to its parent. */
-(void) pushTransform:(CCAffineTransform)transform;
-(void) popTransform;

/** Adds something white, opaque and without a place. The caller fills in the rest, at once. */
-(CCDraw *) addDraw:(CCDrawKind)kind from:(CCNode *)node;

-(void) beginGrid:(CCGrid *)grid;
-(void) endGrid;

@end
