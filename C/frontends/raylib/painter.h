/* Whaley's raylib draw-list painter, shared by the game window and the Jumbotron. */
#ifndef WHALEY_PAINTER_H
#define WHALEY_PAINTER_H

#include "raylib.h"
#include "whaley_look.h"

typedef struct whaley_painter whaley_painter;

/* The folder with the game's images: `given`, or where it is as a rule, such as Assets near the program. NULL if they aren't there. The
 * answer is good until the next call. */
const char *whaley_painter_images(const char *given);

/* Copies the directory name. Textures are loaded on first use and released
 * by destroy, which must run before CloseWindow(). */
whaley_painter *whaley_painter_create(const char *resources);
void whaley_painter_destroy(whaley_painter *p);

/* Clears and fills the caller's entire render texture. Pass NULL for look
 * to draw the original game. Does not advance either game or look. */
void whaley_painter_render(whaley_painter *p, RenderTexture2D target, const whaley *game, whaley_look *look);

#endif
