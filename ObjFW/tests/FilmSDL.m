#import "Film.h"
#import "CCSDLPainter.h"

static SDL_Window *window;
static SDL_Renderer *renderer;
static CCSDLPainter *painter;
static int width, height;

/* A surface's rows can have gaps between them. It is destroyed. */
static OFData *pixelsOf(SDL_Surface *picture)
{
	SDL_Surface *surface = SDL_ConvertSurface(picture, SDL_PIXELFORMAT_RGB24);
	OFMutableData *pixels = [OFMutableData dataWithCapacity:3 * surface->w * surface->h];

	for (int y = 0; y < surface->h; y++)
		[pixels addItems:(const uint8_t *)surface->pixels + y * surface->pitch count:3 * surface->w];
	SDL_DestroySurface(surface);
	SDL_DestroySurface(picture);
	return pixels;
}

void beginPainting(CCSize screen)
{
	width = screen.width;
	height = screen.height;
	if (!SDL_Init(SDL_INIT_VIDEO) ||
	    !SDL_CreateWindowAndRenderer("film", width, height, SDL_WINDOW_HIDDEN, &window, &renderer)) {
		[OFStdErr writeFormat:@"film: %s\n", SDL_GetError()];
		[OFApplication terminateWithStatus:2];
	}
	painter = [[CCSDLPainter alloc] initWithRenderer:renderer size:screen];
}

OFData *paintPicture(CCDrawList *list)
{
	[painter paint:list];
	return pixelsOf([painter copyPicture]);
}

OFString *endPainting(void)
{
	OFString *name = [OFString stringWithFormat:@"SDL's %s renderer", SDL_GetRendererName(renderer)];

	[painter release];
	SDL_Quit();
	return name;
}

void writePicture(OFData *pixels, OFString *path)
{
	SDL_Surface *surface = SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_RGB24, (void *)pixels.items, 3 * width);

	if (!SDL_SavePNG(surface, path.UTF8String))
		[OFStdErr writeFormat:@"%@: %s\n", path, SDL_GetError()];
	SDL_DestroySurface(surface);
}

OFData *readPicture(OFString *path)
{
	SDL_Surface *picture = SDL_LoadPNG(path.UTF8String);

	return picture != NULL ? pixelsOf(picture) : nil;
}
