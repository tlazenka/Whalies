/*
 * The game in a window of SDL's: see Desktop/DesktopApp.h.
 *
 * SDL's own settings apply too, such as SDL_RENDER_DRIVER=software and SDL_AUDIO_DRIVER=dummy.
 */
#import "DesktopApp.h"
#import "CCSDLPainter.h"

@interface SDLApp : DesktopApp
{
	SDL_Window		*_window;
	SDL_Renderer	*_renderer;
	CCSDLPainter	*_painter;
}
@end

OF_APPLICATION_DELEGATE(SDLApp)

@implementation SDLApp

-(OFString *) programFolder
{
	const char *folder = SDL_GetBasePath();

	return folder ? [OFString stringWithUTF8String:folder] : nil;
}

-(void) openWindow
{
	CCSize screen = self.screen;
	SDL_Rect desktop;
	float scale = 1;

	if( ! SDL_Init(SDL_INIT_VIDEO) )
		[self failWith:[OFString stringWithFormat:@"There is no display: %s", SDL_GetError()]];

	if( SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &desktop) )
		scale = windowScale(screen, desktop.h);

	// A finger is not a mouse as well.
	SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
	if( ! SDL_CreateWindowAndRenderer("Whaley", screen.width * scale, screen.height * scale,
									  SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY, &_window, &_renderer) )
		[self failWith:[OFString stringWithFormat:@"There is no window: %s", SDL_GetError()]];
	SDL_SetWindowMinimumSize(_window, screen.width / 2, screen.height / 2);
	SDL_SetRenderVSync(_renderer, 1);
	_painter = [[CCSDLPainter alloc] initWithRenderer:_renderer size:screen];
}

-(void) closeWindow
{
	[_painter release];
	SDL_Quit();
}

-(double) time
{
	return SDL_GetTicksNS() / 1e9;
}

-(void) paint:(CCDrawList *)list
{
	[_painter paint:list];
}

-(void) showAndWait:(double)seconds
{
	int vsync = 0;

	[_painter show];
	SDL_RenderPresent(_renderer);
	if( ! SDL_GetRenderVSync(_renderer, &vsync) || vsync == 0 )
		SDL_DelayPrecise(seconds * 1e9);
}

-(void) idle
{
	SDL_WaitEvent(NULL);
}

/** SDL has a finger's place as a part of the window. */
-(CCPoint) placeOf:(const SDL_TouchFingerEvent *)finger
{
	int width, height;

	SDL_GetWindowSize(_window, &width, &height);
	return [_painter convertToView:ccp(finger->x * width, finger->y * height)];
}

-(BOOL) handleEvents
{
	SDL_Event event;
	BOOL isWanted = YES;

	while( SDL_PollEvent(&event) ) {
		switch( event.type ) {
			case SDL_EVENT_QUIT:
				isWanted = NO;
				break;
			case SDL_EVENT_WINDOW_FOCUS_LOST:
				[self resignActive];
				break;
			case SDL_EVENT_WINDOW_FOCUS_GAINED:
				[self becomeActive];
				break;
			case SDL_EVENT_WINDOW_MINIMIZED:
			case SDL_EVENT_WINDOW_HIDDEN:
				[self enterBackground];
				break;
			case SDL_EVENT_WINDOW_RESTORED:
			case SDL_EVENT_WINDOW_SHOWN:
				[self enterForeground];
				if( SDL_GetWindowFlags(_window) & SDL_WINDOW_INPUT_FOCUS )
					[self becomeActive];
				break;
			case SDL_EVENT_LOW_MEMORY:
				[self receiveMemoryWarning];
				break;

			case SDL_EVENT_MOUSE_BUTTON_DOWN:
				if( event.button.button == SDL_BUTTON_LEFT )
					[self finger:SDL_MOUSE_TOUCHID touchesAt:[_painter convertToView:ccp(event.button.x, event.button.y)]];
				break;
			case SDL_EVENT_MOUSE_MOTION:
				[self finger:SDL_MOUSE_TOUCHID movesTo:[_painter convertToView:ccp(event.motion.x, event.motion.y)]];
				break;
			case SDL_EVENT_MOUSE_BUTTON_UP:
				if( event.button.button == SDL_BUTTON_LEFT )
					[self fingerLifts:SDL_MOUSE_TOUCHID];
				break;

			case SDL_EVENT_FINGER_DOWN:
				[self finger:event.tfinger.fingerID touchesAt:[self placeOf:&event.tfinger]];
				break;
			case SDL_EVENT_FINGER_MOTION:
				[self finger:event.tfinger.fingerID movesTo:[self placeOf:&event.tfinger]];
				break;
			case SDL_EVENT_FINGER_UP:
				[self fingerLifts:event.tfinger.fingerID];
				break;
			case SDL_EVENT_FINGER_CANCELED:
				[self fingerIsCancelled:event.tfinger.fingerID];
				break;
		}
	}
	return isWanted;
}

@end
