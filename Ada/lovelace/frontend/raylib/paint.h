/*
 * What the game is drawn with besides type: paper with holes in it, what is seen through them, and the cord that laces
 * one card to the next, as on the looms whose cards the Analytical Engine was to use.
 */
#ifndef ADA_PAINT_H
#define ADA_PAINT_H

#include <stdbool.h>

#include "look.h"
#include "raylib.h"

/* The colours of the moment, on their way from one game's to another's */
typedef struct {
    Color backdrop, paper, ink, faint, accent, tab;
    Color soft;                                    /* ink that says less, and can still be read */
    Color second;                                  /* the backdrop's colour, dark or light enough to write with on the paper */
    Color on_backdrop;                             /* and what to write with on the backdrop */
    Color thread;                                  /* of the pattern, or BLANK if it goes by the backdrop */
    bool windows;                                  /* on a desk, and not on cards, */
    bool tabs;                                     /* and the windows have tabs, as in BeOS */
} dress;

dress dress_of(const theme *t);
Color on_accent(const dress *d);                   /* for letters on a button of that colour */
Color raised(const dress *d, float much);          /* paper that is nearer to the light. A dark one gets less of it, so that what is on it can be read. */
dress dress_between(const dress *a, const dress *b, float much_of_b);
/* Something of another game on this page: on a card of that game, or on a desk like all the rest */
dress dress_beside(const dress *page, const theme *t);
Color mixed(Color a, Color b, float much_of_b);
/* On a desk what is chosen in a list is white on black, and a line on the paper is black. Where windows have tabs both are grey. */
Color chosen_paper(const dress *d);
Color chosen_ink(const dress *d);
Color line_on(const dress *d);

bool paint_open(void);
void paint_close(void);
void paint_zoom(float pixels, float density);
void paint_high(float pixels);                     /* what is drawn on is so high, which clip() has to know */
void paint_quiet(bool quiet);                      /* a picture begins. If it is quiet, nothing is drawn. */

/* On a desk one window lies on another, and which is on top has nothing to do with which is drawn first. So from the first paint_layer() on
 * what is drawn belongs to that layer, and is seen when paint_layers() puts those of a list onto each other, with the lowest first. */
void paint_layer(int layer);
void paint_layers(const int *layers, int n);
void paint_now(void);                              /* what has been drawn so far, since a texture that it is from is about to change */
void paint_picture(Texture2D what, Rectangle from, Rectangle to, Color c);
void paint_drawn(Texture2D what, Rectangle to);    /* all of one that raylib has drawn on, so it is upside down. What was drawn half through there isn't so here. */
void paint_drawn_part(Texture2D what, Rectangle part, Rectangle to);           /* or only that part of it, as it is seen */

#define box paint_box                              /* for the linker, as the stadium has a box() of its own */
void box(float x, float y, float w, float h, Color c);
void hole(float x, float y, float radius, const dress *d);     /* through the paper, onto the backdrop */
void disc(float x, float y, float radius, Color c);
void ring(float x, float y, float radius, Color c);            /* where a hole could be */

/* A card of paper, with the holes that it is laced through: at the top if it hangs from another one, and at the bottom
 * if another one hangs from it. */
void card(Rectangle r, const dress *d, bool from_above, bool to_below);
/* On a desk it is a sheet with a line around it, and nothing is laced. */
void cord(float x, float from, float to, const dress *d);
float card_lace(void);                             /* how far from the sides of a card the cords are */

void backdrop(float w, float h, const dress *d, pattern p, float strength, double seconds);
void swatch(Rectangle r, const dress *d, pattern p);           /* a piece of a backdrop */
void stipple(Rectangle r, Color c);                /* every other dot */
void shades(Rectangle r, Color left, Color right, Color below);        /* from the left to the right, and then down into the last */
void corners(Rectangle r, Color above_left, Color between, Color below_right);
void silhouette(Rectangle r, Color c);             /* Ada, seen from the side */
float silhouette_shape(void);                      /* its width divided by its height */

/* What stands on a desk, drawn in dots as large as a point: 64 of them wide and high, with room for a name from 40 on */
typedef enum { SIGN_FOLDER, SIGN_ENGINE, SIGN_RECORDS, SIGN_CHART, SIGN_OPTIONS, SIGN_DOCUMENT, SIGN_BOOKS, SIGN_GAME, SIGN_GAME_LAST = SIGN_GAME + 1, SIGN_TABLE, SIGN_MUSIC, SIGN_SCRIPT, SIGNS } sign;
enum { SIGN_SIZE = 64 };
void draw_sign(sign s, float x, float y, float size, Color ink, Color paper);
void paint_game_sign(sign s, const char *const *rows, int n);      /* what is on SIGN_GAME, or the next: n rows of dots, where # is black. It is to stay where it is. */
void small_document(float x, float y, Color ink, Color paper);         /* 11 wide and 13 high, before a title */
void frame(Rectangle r, float wide, Color c);
void hoop(Rectangle r, float wide, Color c);       /* the same of a circle that is just as wide as r */
void plate(Rectangle r, Color c);                  /* with round corners */

void clip(Rectangle r);                            /* nothing is drawn outside of it until clip_end(). One can be in another. */
void clip_end(void);

#endif
