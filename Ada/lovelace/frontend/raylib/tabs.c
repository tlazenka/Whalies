/*
 * What the windows of the desks are drawn with if they have tabs, after BeOS R5. window.c and play.c call this where p->now.tabs, and otherwise
 * draw the Star. Which window is where, what is pressed, and how far something is scrolled is the same for both.
 *
 * The greys, the lines of a border and the colour of a tab are those of BeOS as Haiku has them, under the MIT licence:
 * src/add-ons/decorators/BeDecorator, src/add-ons/control_look/BeControlLook, and src/kits/interface/InterfaceDefs.cpp. The drawing is our own,
 * and so are the signs. There is no logo.
 */
#include <math.h>

#include "raylib.h"
#include "stage.h"

enum { WHITE_LINE = 255, RAISED = 232, PANEL = 216, TROUGH = 200, SHADE = 184, CHOSEN = 152, MIDDLE = 128, DARK = 96, QUIET = 80 };

static Color gray(int v) { return (Color){(unsigned char)v, (unsigned char)v, (unsigned char)v, 255}; }

/* Haiku's tint_color(): below 1 a colour becomes lighter, and above 1 darker */
static Color tinted(Color c, float tint) { return tint < 1 ? mixed(WHITE, c, tint) : mixed(c, BLACK, tint - 1); }

/* The lines of a bevel are all as thick as each other: a pixel, or on a dense screen two. */
float tabs_unit(const play *p) { return fmaxf(1, floorf(p->zoom + 0.01f)) / p->zoom; }
static float on_pixel(const play *p, float x) { return roundf(x * p->zoom) / p->zoom; }
static Rectangle on_pixels(const play *p, Rectangle r)
{
    const float x = on_pixel(p, r.x), y = on_pixel(p, r.y);
    return (Rectangle){x, y, on_pixel(p, r.x + r.width) - x, on_pixel(p, r.y + r.height) - y};
}

static Rectangle inset(Rectangle r, float by) { return (Rectangle){r.x + by, r.y + by, r.width - by * 2, r.height - by * 2}; }

/* One line around it: this at the left and above, and that at the right and below */
static void edges(Rectangle r, float u, Color light, Color dark)
{
    box(r.x, r.y, r.width, u, light);
    box(r.x, r.y, u, r.height, light);
    box(r.x + u, r.y + r.height - u, r.width - u, u, dark);
    box(r.x + r.width - u, r.y, u, r.height, dark);
}

/* ---- a window ---- */

float tabs_high(const play *p) { return p->upright ? 25 : 20; }
float tabs_menu(const play *p) { return p->upright ? 26 : 18; }
float tabs_border(const play *p) { return tabs_unit(p) * 5; }

/* `r` is all of it, with the tab that comes later. Returns what is within the border. */
Rectangle tabs_window(const play *p, Rectangle r, Color paper, bool resizes)
{
    static const unsigned char light[5] = {CHOSEN, WHITE_LINE, PANEL, 136, CHOSEN}, dark[5] = {DARK, 136, PANEL, WHITE_LINE, CHOSEN};
    const float u = tabs_unit(p), top = tabs_high(p) - u;
    Rectangle at = on_pixels(p, (Rectangle){r.x, r.y + top, r.width, r.height - top});
    const Rectangle all = at;
    for (int i = 0; i < 5; i++) {
        edges(at, u, gray(light[i]), gray(dark[i]));
        at = inset(at, u);
    }
    box(at.x, at.y, at.width, at.height, paper);
    if (resizes) {
        /* the corner that it is drawn larger by */
        const float far = 17;
        for (int k = 0; k < 2; k++) {
            const Color c = gray(k ? WHITE_LINE : CHOSEN);
            box(all.x + all.width - far + u * (float)k, all.y + all.height - u * 4, u, u * 3, c);
            box(all.x + all.width - u * 4, all.y + all.height - far + u * (float)k, u * 3, u, c);
        }
    }
    return at;
}

/* A box on a tab */
static void small_box(const play *p, Rectangle r, Color c, bool on)
{
    const float u = tabs_unit(p);
    const Color light = tinted(c, 0.19f), dark = tinted(c, 1.35f);
    r = on_pixels(p, r);
    edges(r, u, on ? light : dark, on ? light : dark);
    edges((Rectangle){r.x, r.y, r.width - u, r.height - u}, u, dark, dark);
    edges((Rectangle){r.x + u, r.y + u, r.width - u, r.height - u}, u, on ? dark : light, light);
    corners(inset(r, u * 2), on ? tinted(c, 1.2f) : tinted(c, 0.1f), c, on ? tinted(c, 0.3f) : tinted(c, 1.12f));
}

/* Its tab, on the border: the one of the window in front has the colour of the look, and the others are grey. */
void tabs_tab(const play *p, Rectangle r, bool front, tab_boxes with)
{
    const float u = tabs_unit(p);
    const Color c = front ? p->now.tab : gray(RAISED);
    r = on_pixels(p, r);
    box(r.x, r.y, r.width, r.height, c);
    box(r.x, r.y, r.width, u, gray(CHOSEN));
    box(r.x, r.y, u, r.height, gray(CHOSEN));
    box(r.x + r.width - u, r.y, u, r.height, gray(DARK));
    box(r.x + u, r.y + u, r.width - u * 2, u, tinted(c, 0.19f));
    box(r.x + u, r.y + u, u, r.height - u, tinted(c, 0.19f));
    box(r.x + r.width - u * 2, r.y + u * 2, u, r.height - u * 2, tinted(c, 1.0735f));
    if (with.closes) small_box(p, tabs_close(p, r), c, with.close_on);
    if (with.zooms) {
        /* a small window on a larger one */
        const Rectangle z = tabs_zoom(p, r);
        small_box(p, (Rectangle){z.x + z.width * 0.28f, z.y + z.height * 0.28f, z.width * 0.72f, z.height * 0.72f}, c, with.zoom_on);
        small_box(p, (Rectangle){z.x, z.y, z.width * 0.56f, z.height * 0.56f}, c, with.zoom_on);
    }
}

Rectangle tabs_close(const play *p, Rectangle tab)
{
    const float size = tabs_high(p) - 7;
    return (Rectangle){tab.x + 5, tab.y + 4, size, size};
}

Rectangle tabs_zoom(const play *p, Rectangle tab)
{
    const float size = tabs_high(p) - 7;
    return (Rectangle){tab.x + tab.width - size - 6, tab.y + 4, size, size};
}

Color tabs_writing(const play *p, bool front) { return front ? p->now.ink : gray(QUIET); }

/* The line with the commands, under the border */
void tabs_bar(const play *p, Rectangle r)
{
    const float u = tabs_unit(p);
    r = on_pixels(p, r);
    box(r.x, r.y, r.width, r.height, gray(PANEL));
    box(r.x, r.y, r.width, u, gray(WHITE_LINE));
    box(r.x, r.y, u, r.height, gray(WHITE_LINE));
    box(r.x, r.y + r.height - u, r.width, u, gray(CHOSEN));
}

void tabs_item(const play *p, Rectangle r, bool on)
{
    const float u = tabs_unit(p);
    r = on_pixels(p, r);
    if (on) box(r.x, r.y + u, r.width, r.height - u * 2, gray(CHOSEN));
}

/* ---- what is on it ---- */

/* A surface like those of a preferences window */
void tabs_panel(const play *p, Rectangle r)
{
    r = on_pixels(p, r);
    box(r.x, r.y, r.width, r.height, gray(PANEL));
    edges(r, tabs_unit(p), gray(WHITE_LINE), gray(CHOSEN));
}

/* One that lies on something, with a line around it: a menu, or the bar with the names */
void tabs_plate(const play *p, Rectangle r)
{
    const float u = tabs_unit(p);
    r = on_pixels(p, r);
    edges(r, u, gray(DARK), gray(DARK));
    tabs_panel(p, inset(r, u));
}

/* `strong` is the one that the enter key presses. */
void tabs_button(const play *p, Rectangle r, bool can, bool on, bool strong)
{
    const float u = tabs_unit(p);
    const Color line = gray(can ? DARK : SHADE), light = gray(WHITE_LINE), dark = gray(can ? CHOSEN : PANEL);
    r = on_pixels(p, r);
    if (strong) {
        box(r.x + u, r.y, r.width - u * 2, r.height, line);
        box(r.x, r.y + u, r.width, r.height - u * 2, line);
        r = inset(r, u);
        box(r.x, r.y, r.width, r.height, gray(SHADE));
        r = inset(r, u);
    }
    box(r.x + u, r.y, r.width - u * 2, r.height, line);
    box(r.x, r.y + u, r.width, r.height - u * 2, line);
    r = inset(r, u);
    box(r.x, r.y, r.width, r.height, gray(on ? DARK : RAISED));
    if (on) return;
    edges(r, u, gray(RAISED), dark);
    edges(inset(r, u), u, light, gray(PANEL));
    edges(inset(r, u * 2), u, light, gray(RAISED));
}

/* ---- bars ---- */

/* What a scroll bar is on, or a slider: it lies lower than what is around it. */
void tabs_trough(const play *p, Rectangle r, bool can)
{
    const float u = tabs_unit(p);
    r = on_pixels(p, r);
    edges(r, u, gray(CHOSEN), gray(CHOSEN));
    r = inset(r, u);
    box(r.x, r.y, r.width, r.height, gray(can ? TROUGH : 240));
    if (!can) return;
    box(r.x, r.y, r.width, u * 2, gray(SHADE));
    box(r.x, r.y, u * 2, r.height, gray(SHADE));
}

/* An end of the bar, with a triangle: up, down, left or right */
void tabs_arrow(const play *p, Rectangle r, int way, bool can, bool on)
{
    const float u = tabs_unit(p);
    const Color c = gray(can ? on ? 64 : MIDDLE : SHADE);
    r = on_pixels(p, r);
    edges(r, u, gray(CHOSEN), gray(CHOSEN));
    r = inset(r, u);
    box(r.x, r.y, r.width, r.height, gray(on ? 176 : can ? PANEL : 240));
    edges(r, u, on ? gray(144) : gray(WHITE_LINE), on ? gray(208) : gray(can ? SHADE : PANEL));
    {
        const float x = on_pixel(p, r.x + r.width / 2), y = on_pixel(p, r.y + r.height / 2);
        const int rows = 5;
        for (int i = 0; i < rows; i++) {
            const float n = (float)i * u, wide = n * 2 + u, from = (float)(rows / 2) * u;
            if (way == 0) box(x - n - u / 2, y - from + n, wide, u, c);
            else if (way == 1) box(x - n - u / 2, y + from - n, wide, u, c);
            else if (way == 2) box(x - from + n, y - n - u / 2, u, wide, c);
            else box(x + from - n, y - n - u / 2, u, wide, c);
        }
    }
}

void tabs_thumb(const play *p, Rectangle r, bool sideways)
{
    const float u = tabs_unit(p);
    const float x = on_pixel(p, r.x + r.width / 2), y = on_pixel(p, r.y + r.height / 2), size = sideways ? r.width : r.height;
    r = on_pixels(p, r);
    edges(r, u, gray(CHOSEN), gray(CHOSEN));
    r = inset(r, u);
    box(r.x, r.y, r.width, r.height, gray(PANEL));
    edges(r, u, gray(WHITE_LINE), gray(SHADE));
    for (int i = -1; i <= 1; i++) {
        const float to = (float)i * 6;
        if (size < 34 && i) continue;
        box(x + (sideways ? to : 0) - u, y + (sideways ? 0 : to) - u, u * 2, u * 2, gray(CHOSEN));
        box(x + (sideways ? to : 0), y + (sideways ? 0 : to), u * 2, u * 2, gray(WHITE_LINE));
    }
}
