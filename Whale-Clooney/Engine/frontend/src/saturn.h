// Shared drawing primitives for the Field gameplay models. A sprite or a four-corner panel
// costs one command. A lone triangle also costs one, even where raylib uses an indexed mesh.
#ifndef STADIUM_SATURN_H
#define STADIUM_SATURN_H

#include "internal.h"
#include "stadium/ride_scene.h"

typedef struct fe_saturn {
    sc_pinhole pin;
    sc_v3f right, up, forward, sun;
    float aspect;
    int left;
    float tan_x, tan_y, sec_x, sec_y;
    int refused, triangles;
} fe_saturn;

/// What is drawn through this camera, with no commands yet
fe_saturn fe_saturn_for(sc_pinhole pin, const sc_session *s, sc_v3f sun);
bool fe_visible(const fe_saturn *r, sc_v3f center, float radius);
bool fe_quad(fe_saturn *r, sc_v3f a, sc_v3f b, sc_v3f c, sc_v3f d, Color color);
bool fe_tri(fe_saturn *r, sc_v3f a, sc_v3f b, sc_v3f c, Color color);
// Source in texture pixels, corners in top-left, top-right, bottom-right, bottom-left order.
bool fe_tex(fe_saturn *r, Texture2D t, Rectangle uv, sc_v3f a, sc_v3f b, sc_v3f c, sc_v3f d, Color color);

typedef struct fe_park fe_park;
fe_park *fe_park_load(void);
int fe_park_texels(const fe_park *park);
void fe_park_unload(fe_park *park);
void fe_park_draw(fe_park *park, fe_saturn *r, const sc_session *s);

typedef struct fe_roster fe_roster;
fe_roster *fe_roster_load(void);
int fe_roster_texels(void);
void fe_roster_unload(fe_roster *roster);
void fe_roster_draw(fe_roster *roster, fe_saturn *r, const sc_session *s, const sc_people *people, const sc_field_cast *field, bool reduced_motion);

typedef struct fe_racer fe_racer;
fe_racer *fe_racer_load(fe_art *const ride[]);
int fe_racer_texels(const fe_racer *car);
void fe_racer_unload(fe_racer *car);
void fe_racer_draw(fe_racer *car, fe_saturn *r, const sc_cart_placement *placed, int count, float opacity, int pulse_age);

typedef struct fe_field fe_field;
struct fe_billboard;
/// The billboard is the front end's, and stands among the park's things.
fe_field *fe_field_load(fe_art *const ride[], const struct fe_billboard *billboard);
void fe_field_unload(fe_field *field);
sc_draw_stats fe_field_draw(fe_field *field, fe_people *people, const sc_session *s, const sc_cart_placement *placed, int count,
                            float opacity, sc_pinhole pin, sc_v3f sun, Material material, bool reduced_motion);
#endif
