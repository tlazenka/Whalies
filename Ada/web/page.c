/*
 * What a page in a browser does for the desks (see page.h)
 */
#include "page.h"

#include <emscripten/emscripten.h>
#include <emscripten/html5.h>
#include <math.h>
#include <stdlib.h>

#include "raylib.h"

#define TURN (1000.0 / 60)                         /* milliseconds */
#define POINTS 42                                  /* So far is a step of a wheel at the desks: a page that is scrolled goes as far as the finger. */
#define LINE 18                                    /* points, for a browser that counts in lines */

/* keep() and `pasted` are in web.js. A browser may refuse to copy, and then nothing is. */
EM_JS_DEPS(page_deps, "$UTF8ToString,$stringToUTF8,$lengthBytesUTF8");
EM_JS(void, put_away, (void), { Module.keep(); });
EM_JS(void, copy_out, (const char *text), { if (navigator.clipboard) navigator.clipboard.writeText(UTF8ToString(text)).catch(function () {}); });
EM_JS(int, waiting, (void), { return Module.pasted ? lengthBytesUTF8(Module.pasted) : 0; });
EM_JS(void, take_in, (char *to, int size), { stringToUTF8(Module.pasted, to, size); Module.pasted = null; });

static void (*each)(void);
static double wheel_x, wheel_y;

static void turn(void)
{
    static double last, owed;
    const double now = emscripten_get_now();
    owed = fmin(owed + now - last, TURN * 1.5);
    last = now;
    /* A screen is not quite on time, and that is no reason to leave out a frame. One with 120 frames in a second gets every other one. */
    if (owed < TURN * 0.6) return;
    owed -= TURN;
    each();
}

/* raylib has asked for this as well, and before, so it knows already. */
static EM_BOOL seen(int type, const EmscriptenVisibilityChangeEvent *page, void *context)
{
    (void)type;
    (void)context;
    if (page->hidden) each();
    return EM_FALSE;
}

static EM_BOOL scrolls(int type, const EmscriptenWheelEvent *wheel, void *context)
{
    const double points = wheel->deltaMode == DOM_DELTA_PAGE ? GetScreenHeight() / emscripten_get_device_pixel_ratio() : wheel->deltaMode == DOM_DELTA_LINE ? LINE : 1;
    (void)type;
    (void)context;
    wheel_x -= wheel->deltaX * points / POINTS;
    wheel_y -= wheel->deltaY * points / POINTS;
    return EM_TRUE;                                /* The page itself doesn't move. */
}

void page_main_loop(void (*frame)(void))
{
    each = frame;
    emscripten_set_wheel_callback("#canvas", NULL, EM_TRUE, scrolls);
    emscripten_set_visibilitychange_callback(NULL, EM_TRUE, seen);
    emscripten_set_main_loop(turn, 0, EM_TRUE);
}

/* raylib would give a point of the page one pixel, and the browser would make that larger on a screen that has more of them. */
float page_fit(void)
{
    const double dense = emscripten_get_device_pixel_ratio();
    double wide = 0, high = 0;
    int w, h;
    emscripten_get_element_css_size("#canvas", &wide, &high);
    w = (int)lround(wide * dense);
    h = (int)lround(high * dense);
    if (w > 0 && h > 0 && (w != GetScreenWidth() || h != GetScreenHeight())) SetWindowSize(w, h);
    return (float)dense;
}

void page_scrolled(float *x, float *y)
{
    *x = (float)wheel_x;
    *y = (float)wheel_y;
    wheel_x = wheel_y = 0;
}

void page_copy(const char *text) { copy_out(text); }

char *page_pasted(void)
{
    const int n = waiting();
    char *text = n ? malloc((size_t)n + 1) : NULL;
    if (text) take_in(text, n + 1);
    return text;
}

void page_keep(int64_t last, bool now)
{
    static int64_t kept;
    static double at;
    const double time = emscripten_get_now();
    if (!now && (last == kept || time - at < 5000)) return;
    kept = last;
    at = time;
    put_away();
}
