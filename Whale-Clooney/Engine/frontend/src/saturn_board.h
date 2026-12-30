// Shared artwork for Field's in-world people and the Jumbotron.
#ifndef STADIUM_SATURN_BOARD_H
#define STADIUM_SATURN_BOARD_H

#include "saturn.h"
#include "painter.h"
#include "stadium/board.h"
#include "stadium/coverage.h"

enum {
    FE_DOG, FE_BREAD, FE_BOTTLE, FE_BALL, FE_MITT, FE_BAT, FE_SHADE, FE_DOLL, FE_DOLL_LIT,
    FE_PHONE, FE_MARKS, FE_WHEEL, FE_ARM, FE_NUMBERS, FE_END_PROPS
};
enum { FE_REST, FE_WAVE, FE_CLAP, FE_LOOK_DOWN, FE_BACK = FE_WAVE };

bool fe_roster_ready(fe_roster *roster, const sc_cast_package *package);
int fe_board_pose(int pose);
int fe_board_person(const fe_roster *roster, int role, int variant, int pose);
void fe_board_tile(Image *img, const fe_roster *roster, int tile, int x, int y, int w, int h);
void fe_mound_picture(Image *frame, const sc_session *s, const sc_people *people, const sc_field_cast *field, fe_roster *roster, int shows, bool split);
void fe_board_titles(Image *frame, const sc_board_overlays *overlays, int shows, const sc_board_looks *looks, const char *call, bool reader);
Image fe_target_image(RenderTexture2D target);

typedef struct fe_screen fe_screen;
fe_screen *fe_screen_load(void);
void fe_screen_unload(fe_screen *screen);
void fe_screen_prepare(fe_screen *screen, fe_roster *roster, fe_people *people, const sc_session *s, whaley_painter *painter, bool reduced_motion);
void fe_screen_stats(const fe_screen *screen, sc_draw_stats *stats);
Texture2D fe_screen_texture(const fe_screen *screen);
Image fe_screen_face(const fe_screen *screen);
fe_roster *fe_field_roster(fe_field *field);

#endif
