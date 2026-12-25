#import "Film.h"
#import "CCRaylibPainter.h"

#include <rlgl.h>

static CCRaylibPainter *painter;

/* The image is unloaded. */
static OFData *pixelsOf(Image picture)
{
	ImageFormat(&picture, PIXELFORMAT_UNCOMPRESSED_R8G8B8);

	OFData *pixels = [OFData dataWithItems:picture.data count:3 * picture.width * picture.height];

	UnloadImage(picture);
	return pixels;
}

void beginPainting(CCSize screen)
{
	SetTraceLogLevel(LOG_WARNING);
	SetConfigFlags(FLAG_WINDOW_HIDDEN);
	InitWindow(screen.width, screen.height, "film");
	if (!IsWindowReady()) {
		[OFStdErr writeLine:@"film: There is no window."];
		[OFApplication terminateWithStatus:2];
	}
	painter = [[CCRaylibPainter alloc] initWithSize:screen];
}

/* raylib can't read a texture back everywhere, but it can the window. */
OFData *paintPicture(CCDrawList *list)
{
	[painter paint:list];
	BeginDrawing();
	[painter show];

	Image picture = LoadImageFromScreen();

	EndDrawing();
	/* The software renderer of raylib 6.2 has the lowest row first, and red and blue the other way round. */
	if (rlGetVersion() == RL_OPENGL_SOFTWARE) {
		ImageFlipVertical(&picture);
		for (uint8_t *p = picture.data, *end = p + 4 * picture.width * picture.height; p < end; p += 4) {
			uint8_t red = p[2];

			p[2] = p[0];
			p[0] = red;
		}
	}
	return pixelsOf(picture);
}

OFString *endPainting(void)
{
	OFString *name = rlGetVersion() == RL_OPENGL_SOFTWARE ? @"raylib's software renderer" : @"raylib on OpenGL";

	[painter release];
	CloseWindow();
	return name;
}

void writePicture(OFData *pixels, OFString *path)
{
	Image picture = { (void *)pixels.items, GetScreenWidth(), GetScreenHeight(), 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8 };

	if (!ExportImage(picture, path.UTF8String))
		[OFStdErr writeFormat:@"%@ can't be written\n", path];
}

OFData *readPicture(OFString *path)
{
	return FileExists(path.UTF8String) ? pixelsOf(LoadImage(path.UTF8String)) : nil;
}
