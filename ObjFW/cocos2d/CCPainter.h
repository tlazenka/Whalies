/*
 * Paints a CCDrawList with a library: the part that is the same for every one.
 * MIT licence: see LICENSE.
 */
#import "CCDrawList.h"

/** A corner of a rectangle: where it is in the picture, in pixels from its top left, and which place of the image goes
 there, from 0 to 1 */
typedef struct CCCorner {
	float x, y;
	float u, v;
} CCCorner;

/** The picture has one pixel for each of the game's points, as on the phones it was made for. The window shows it whole
 and as large as it can.

 There is a subclass for each library. It has the methods of the category below, a texture for the picture, and a method
 that puts that into the window.
 */
@interface CCPainter : OFObject
{
	int			_width, _height;

	// four corners for each rectangle that is painted next
	CCCorner	*_corners;
	size_t		_count, _capacity;
}

-(id) initWithSize:(CCSize)size;

/** Paints a frame. */
-(void) paint:(CCDrawList *)list;

/** Where the picture is in a window of this size */
-(CCRect) placeInWindow:(CCSize)window;
/** A point of that window in the game's view: points with the origin at the top left */
-(CCPoint) convertToView:(CCPoint)windowPoint inWindow:(CCSize)window;

@end

/** What the subclasses have */
@interface CCPainter (Library)

/** Paint into the picture until endPicture. It is black at first. */
-(void) beginPicture;
-(void) endPicture;

/** The library's own image of a texture, which keeps it */
-(OFObject *) newImageOfTexture:(CCTexture2D *)texture;

/** Paint `count` rectangles. Each has four corners, one after the other: top left, bottom left, bottom right, top right.
 What is painted is the image multiplied by the color and its alpha, or the color alone if the image is nil. It covers
 what is there, or is added to it in the way that CCDrawList.h describes.
 */
-(void) paintRects:(const CCCorner *)corners count:(size_t)count image:(OFObject *)image color:(ccColor4B)color additive:(BOOL)additive;

/** Leave everything outside of this part of the picture as it is, until endClipping. It is given in whole pixels from the
 top left. */
-(void) beginClipping:(CCRect)part;
-(void) endClipping;

@end
