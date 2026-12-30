// Field's ride, using the authored panels in the existing cart files. The holes
// between the wheel spokes, Flame's concentric bands and the burst of air are
// cutouts on one point-sampled sheet. Each moving part keeps the ride's pose.
#include "saturn.h"
#include "rlgl.h"

#include <stdlib.h>

enum { TREAD = 16, VIEWS = 8 };

struct fe_racer {
    const fe_art *piece[SC_PIECE_FLAME];
    Texture2D sheet;
    sc_v3f rim[TREAD];
    float half_width;
};

static sc_v3f offset(sc_v3f a, sc_v3f b, float k) {
    return (sc_v3f){a.x + b.x * k, a.y + b.y * k, a.z + b.z * k};
}

static float dot(sc_v3f a, sc_v3f b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

static sc_v3f point(const float *p, int i) { return (sc_v3f){p[3 * i], p[3 * i + 1], p[3 * i + 2]}; }

// 64-pixel wheel face. Sweep each brass spoke as it approaches the whitewall.
static Color spoke(float d, float angle) {
    if (d > 1) return BLANK;
    if (d > .89f) return (Color){25, 27, 31, 255};
    if (d > .85f || (d <= .78f && d > .74f)) return (Color){50, 45, 39, 255};
    if (d > .78f) return (Color){255, 241, 210, 255};
    if (d < .10f) return (Color){202, 58, 42, 255};
    if (d > .70f || d < .18f) return (Color){247, 176, 89, 255};
    float phase = cosf(5 * angle + 2.8f * d);
    if (d > .62f || phase > .57f) return (Color){183, 105, 36, 255};
    if (phase > .22f) return (Color){240, 161, 76, 255};
    return (Color){49, 37, 34, 255};
}

static Texture2D sheet(void) {
    Image im = GenImageColor(128, 128, BLANK);
    if (!im.data) return (Texture2D){0};
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            float u = (x - 31.5f) / 32, v = (y - 31.5f) / 32;
            ImageDrawPixel(&im, x, y, spoke(hypotf(u, v), atan2f(v, u)));
        }
    }
    // Eight elevations from looking at the pole of Flame to looking across it.
    // Rotate the card toward the pole at draw time, preserving the two bright ends.
    for (int y = 0; y < 32; ++y) {
        for (int x = 0; x < 32; ++x) {
            float u = (x - 15.5f) / 16, v = (y - 15.5f) / 16;
            float d = hypotf(u, v);
            if (d > 1) continue;
            ImageDrawPixel(&im, x, 64 + y, (Color){15, 16, 30, (unsigned char)(175 * (1 - d * d))});
            if (d > .35f && cosf(8 * atan2f(v, u)) < -d) {
                ImageDrawPixel(&im, x + 32, y + 64, d > .66f ? (Color){255, 214, 91, 255} : WHITE);
            }
            for (int i = 0; i < VIEWS; ++i) {
                float a = i * .5f * PI / (VIEWS - 1);
                float axis = fabsf(u * sinf(a) + sqrtf(fmaxf(0, 1 - d * d)) * cosf(a));
                int band = axis > .98f ? 3 : axis > .89f ? 2 : axis > .76f ? 1 : 0;
                const double *ink = sc_flame_palette[band];
                ImageDrawPixel(&im, 64 + x + (i % 2) * 32, y + (i / 2) * 32,
                               (Color){(unsigned char)(255 * ink[0]), (unsigned char)(255 * ink[1]), (unsigned char)(255 * ink[2]), 255});
            }
        }
    }
    Texture2D t = LoadTextureFromImage(im);
    UnloadImage(im);
    return t;
}

fe_racer *fe_racer_load(fe_art *const ride[]) {
    fe_racer *car = calloc(1, sizeof *car);
    if (!car) return NULL;
    car->sheet = sheet();
    if (!car->sheet.id) {
        free(car);
        return NULL;
    }
    for (int i = 0; i < SC_PIECE_FLAME; ++i) car->piece[i] = ride[i];
    const fe_art *wheel = ride[SC_PIECE_WHEEL];
    float radius = 0;
    for (int m = 0; m < wheel->mesh_count; ++m) {
        const Mesh *mesh = &wheel->meshes[m].mesh;
        for (int i = 0; i < mesh->vertexCount; ++i) {
            sc_v3f v = point(mesh->vertices, i);
            radius = fmaxf(radius, hypotf(v.y, v.z));
            car->half_width = fmaxf(car->half_width, -v.x);
        }
    }
    for (int i = 0; i < TREAD; ++i) {
        float t = i * 2 * PI / TREAD;
        car->rim[i] = (sc_v3f){0, radius * cosf(t), radius * sinf(t)};
    }
    return car;
}

int fe_racer_texels(const fe_racer *car) { return car->sheet.width * car->sheet.height; }

void fe_racer_unload(fe_racer *car) {
    if (!car) return;
    UnloadTexture(car->sheet);
    free(car);
}

static void card(fe_saturn *r, Texture2D sheet_id, Rectangle uv, sc_v3f at, sc_v3f right, sc_v3f up, Color tint) {
    sc_v3f top = offset(at, up, 1), bottom = offset(at, up, -1);
    // Draw the cutout over solid surfaces without writing depth in its clear corners.
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    fe_tex(r, sheet_id, uv, offset(top, right, -1), offset(top, right, 1), offset(bottom, right, 1), offset(bottom, right, -1), tint);
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}

static void wheel_draw(const fe_racer *car, fe_saturn *r, const sc_frame *f, Color tint) {
    sc_v3f eye = fe_light_in(f, offset(r->pin.position, f->origin, -1)), light = fe_light_in(f, r->sun);
    float w = car->half_width, radius = car->rim[0].y;
    for (int i = 0; i < TREAD; ++i) {
        sc_v3f a = car->rim[i], b = car->rim[(i + 1) % TREAD];
        sc_v3f middle = offset(a, b, 1);
        if (dot(offset(eye, a, -1), middle) <= 0) continue;
        unsigned char grey = (unsigned char)(20 + 12 * fmaxf(0, dot(middle, light) / (2 * radius)));
        sc_v3f edge = offset((sc_v3f){0}, f->x, w);
        a = sc_frame_point(f, a);
        b = sc_frame_point(f, b);
        fe_quad(r, offset(a, edge, -1), offset(b, edge, -1), offset(b, edge, 1), offset(a, edge, 1), (Color){grey, grey, grey + 3, tint.a});
    }
    if (eye.x < 0) tint.r = tint.g = tint.b = 33;
    card(r, car->sheet, (Rectangle){0, 0, 64, 64}, offset(f->origin, f->x, eye.x < 0 ? -w : w),
         offset((sc_v3f){0}, f->z, radius), offset((sc_v3f){0}, f->y, radius), tint);
}

static void driver(const fe_racer *car, fe_saturn *r, const sc_frame *f, Color tint) {
    float x = dot(r->right, f->z), y = dot(r->up, f->z), d = hypotf(x, y);
    float a = d > .0001f ? atan2f(y, x) : 0;
    if (dot(r->forward, f->z) > 0) a += PI;
    int i = (int)roundf(asinf(fminf(1, d)) * (VIEWS - 1) / (.5f * PI));
    sc_frame facing = {f->origin, r->right, r->up, r->forward};
    sc_frame spun = sc_frame_turn((sc_v3f){0, 0, 1}, a);
    sc_frame view = sc_frame_compose(&facing, &spun);
    card(r, car->sheet, (Rectangle){64 + i % 2 * 32, i / 2 * 32, 32, 32}, f->origin,
         offset((sc_v3f){0}, view.x, SC_FLAME_RADIUS), offset((sc_v3f){0}, view.y, SC_FLAME_RADIUS), tint);
}

// FieldConstruction emits each panel as ABC ACD or, after reversing the
// winding, ACB ADC. Keep the exact shared diagonal. Isolated triangles stay
// triangles, each of them costing a full command.
static void panels(fe_saturn *r, const fe_art *art, const sc_frame *f, float opacity, bool glass) {
    sc_v3f eye = fe_light_in(f, offset(r->pin.position, f->origin, -1)), light = fe_light_in(f, r->sun);
    for (int k = 0; k < art->mesh_count; ++k) {
        const fe_mesh *m = &art->meshes[k];
        if ((m->alpha < 1) != glass) continue;
        const Mesh *mesh = &m->mesh;
        for (int j = 0; j < mesh->triangleCount;) {
            const unsigned short *idx = mesh->indices + 3 * j++;
            bool pair = j < mesh->triangleCount && idx[0] == idx[3] && (idx[2] == idx[4] || idx[1] == idx[5]);
            if (pair) ++j;
            sc_v3f normal = point(mesh->normals, idx[0]), v = point(mesh->vertices, idx[0]);
            // The wing, its supports and the windshield frame are thin sheets.
            // All of them reach the top of the body, 48 cm or more above its origin.
            if (!glass && dot(normal, offset(eye, v, -1)) <= 0) {
                bool exposed = false;
                for (int i = 0; i < (pair ? 6 : 3); ++i) {
                    if (mesh->vertices[3 * idx[i] + 1] >= .48f) exposed = true;
                }
                if (!exposed) continue;
            }
            float l = 255 * (m->unlit ? 1 : fe_diffuse(dot(normal, light), true, true));
            Color ink = {(unsigned char)(m->srgb[0] * l), (unsigned char)(m->srgb[1] * l), (unsigned char)(m->srgb[2] * l),
                         (unsigned char)(255 * m->alpha * opacity)};
            sc_v3f a = sc_frame_point(f, v);
            sc_v3f b = sc_frame_point(f, point(mesh->vertices, idx[1]));
            sc_v3f c = sc_frame_point(f, point(mesh->vertices, idx[2]));
            if (!pair) {
                fe_tri(r, a, b, c, ink);
            } else if (idx[2] == idx[4]) {
                fe_quad(r, a, b, c, sc_frame_point(f, point(mesh->vertices, idx[5])), ink);
            } else {
                fe_quad(r, a, sc_frame_point(f, point(mesh->vertices, idx[4])), b, c, ink);
            }
        }
    }
}

void fe_racer_draw(fe_racer *car, fe_saturn *r, const sc_cart_placement *placed, int count, float opacity, int pulse_age) {
    if (opacity <= 0 || count <= 0 || !fe_visible(r, placed[0].frame.origin, 3.3f)) return;
    Color tint = {255, 255, 255, (unsigned char)(255 * opacity)};
    for (int i = 0; i < count; ++i) {
        int piece = placed[i].piece;
        const sc_frame *f = &placed[i].frame;
        if (piece == SC_PIECE_BODY || piece == SC_PIECE_WHEEL) {
            bool body = piece == SC_PIECE_BODY;
            sc_v3f at = f->origin, side = placed[0].frame.x, aft = placed[0].frame.z;
            at.y = body ? .026f : .028f;
            side.y = aft.y = 0;
            card(r, car->sheet, (Rectangle){0, 64, 32, 32}, at, offset((sc_v3f){0}, side, body ? 1.45f : .37f),
                 offset((sc_v3f){0}, aft, body ? 2.20f : .48f), tint);
        }
        if (piece == SC_PIECE_WHEEL) {
            wheel_draw(car, r, f, tint);
        } else if (piece == SC_PIECE_FLAME) {
            driver(car, r, f, tint);
        } else if (piece < SC_PIECE_FLAME) {
            panels(r, car->piece[piece], f, opacity, false);
            if (piece == SC_PIECE_BARREL && pulse_age >= 0 && pulse_age < SC_DELIVERY_WAVE_DELAY) {
                float t = (float)pulse_age / SC_DELIVERY_WAVE_DELAY, radius = .28f + .21f * t;
                Color burst = {255, 255, 255, (unsigned char)(tint.a * (1 - t * t))};
                card(r, car->sheet, (Rectangle){32, 64, 32, 32}, offset(sc_cart_barrel_tip(f), f->z, -.025f - .42f * t),
                     offset((sc_v3f){0}, r->right, radius), offset((sc_v3f){0}, r->up, radius), burst);
            }
        }
    }
    panels(r, car->piece[SC_PIECE_BODY], &placed[0].frame, opacity, true);
}
