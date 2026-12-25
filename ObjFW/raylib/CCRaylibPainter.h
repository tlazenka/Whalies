/*
 * Paints a CCDrawList with raylib.
 */
#import "cocos2d.h"

#include <raylib.h>

@interface CCRaylibPainter : CCPainter
{
	RenderTexture2D	_picture;
	BOOL			_premultiplies;
}

/** There has to be a window. Release the painter before it is closed. */
-(id) initWithSize:(CCSize)size;

/** Puts the picture into the window, between BeginDrawing() and EndDrawing(). */
-(void) show;

/** A point of the window, as GetMousePosition() has it, in the game's view */
-(CCPoint) convertToView:(Vector2)windowPoint;

@end
