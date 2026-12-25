/*
 * Paints a CCDrawList with SDL's renderer.
 */
#import "cocos2d.h"

#include <SDL3/SDL.h>

@interface CCSDLPainter : CCPainter
{
	SDL_Renderer	*_renderer;
	SDL_Texture		*_picture;

	// which corners the two triangles of each rectangle have
	int				*_indices;
	size_t			_indexed;
}

/** The painter does not keep the renderer. It has to be released before that is destroyed. */
-(id) initWithRenderer:(SDL_Renderer *)renderer size:(CCSize)size;

/** Puts the picture into the window, which SDL_RenderPresent() then shows. */
-(void) show;

/** A point of the window, as SDL's events have it, in the game's view */
-(CCPoint) convertToView:(CCPoint)windowPoint;

/** The picture as it is. Free it with SDL_DestroySurface(). */
-(SDL_Surface *) copyPicture;

@end
