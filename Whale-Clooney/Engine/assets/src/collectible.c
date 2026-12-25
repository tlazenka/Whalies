// The collectible as the app's scene draws it (see stadium/collectible.h), ported from CollectibleArt and PeopleScene
// in float and in the Swift's order; the head's tilt is the runtime's, so everything here is at rest (tilt 0).

#include "stadium/collectible.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "stadium/stacked.h"

const float sc_collectible_ink[3] = {0.06f, 0.06f, 0.08f}, sc_collectible_open[3] = {0.36f, 0.1f, 0.1f},
            sc_collectible_tongue[3] = {0.88f, 0.38f, 0.48f};

/// FieldGeometry.propParts' inputs: the library's own unit, the near detail and the scene's tessellation counts.
static int prop_parts(int prop, bool lit, fc_part *out, int cap) {
    fc_params *q = fc_params_create();
    fc_params_set(q, "prop.detail", 0);
    fc_params_set(q, "prop.fieldFinish", 1);
    fc_params_set(q, "collectible.lit", lit ? 1 : 0);
    fc_params_set(q, "prop.rings", 8);
    fc_params_set(q, "prop.segments", 14);
    int n = fc_prop_parts(prop, q, out, cap);
    fc_params_destroy(q);
    return n;
}

/// PeopleScene.headParts: everything above the collar, which turns with the head.
static bool head_part(const char *name) {
    static const char *const names[] = {"doll-head", "doll-cap", "doll-glow", "doll-jaw", "doll-hair", "doll-brim", "doll-neck", "doll-ear", "doll-nose"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        if (strcmp(names[i], name) == 0) {
            return true;
        }
    }
    return false;
}

int sc_collectible_body_parts(bool lit, fc_part *out, int cap) {
    fc_part all[64];
    int n = prop_parts(FC_PROP_COLLECTIBLE_BODY, lit, all, 64), k = 0;
    // collectibleBase: the "doll-" parts the head does not carry.
    for (int i = 0; i < n && i < 64; i++) {
        if (strncmp(all[i].name, "doll-", 5) == 0 && !head_part(all[i].name)) {
            if (out && k < cap) {
                out[k] = all[i];
            }
            k++;
        }
    }
    return k;
}

int sc_collectible_head_parts(fc_part *out, int cap) {
    fc_part body[64], head[64];
    int nb = prop_parts(FC_PROP_COLLECTIBLE_BODY, false, body, 64), nh = prop_parts(FC_PROP_COLLECTIBLE_HEAD, false, head, 64), k = 0;
    // constructedModel lists the body (its neck turned with the head), the glow when lit, then the head's parts;
    // mirrorCollectible keeps the head parts but the glow.
    for (int pass = 0; pass < 2; pass++) {
        const fc_part *list = pass == 0 ? body : head;
        int count = pass == 0 ? nb : nh;
        for (int i = 0; i < count && i < 64; i++) {
            if (head_part(list[i].name) && strcmp(list[i].name, "doll-glow") != 0) {
                if (out && k < cap) {
                    out[k] = list[i];
                }
                k++;
            }
        }
    }
    return k;
}

void sc_collectible_pivot(bool constructed, float out[3]) {
    out[0] = 0, out[1] = 0.15f, out[2] = 0;
    if (!constructed) {
        return;
    }
    fc_part body[64];
    int n = prop_parts(FC_PROP_COLLECTIBLE_BODY, false, body, 64);
    bool found = false;
    float top = 0;
    for (int i = 0; i < n && i < 64; i++) {
        if (strcmp(body[i].name, "doll-collar") == 0) {
            float y = body[i].centre[1] + body[i].radii[1];
            top = !found || y > top ? y : top;
            found = true;
        }
    }
    if (found) {
        out[1] = top;
    }
}

/// CollectibleArt.turned: about the pivot by `a` about the back axis.
static void turned(const float p[3], const float pivot[3], float a, float out[3]) {
    float d[3] = {p[0] - pivot[0], p[1] - pivot[1], p[2] - pivot[2]};
    float c = cosf(a), s = sinf(a);
    float q[3] = {d[0] * c - d[1] * s, d[0] * s + d[1] * c, d[2]};
    out[0] = pivot[0] + q[0], out[1] = pivot[1] + q[1], out[2] = pivot[2] + q[2];
}

/// The face's frame at rest: its centre, half extents and axes, and whether it curves.
typedef struct face_frame {
    float centre[3], r[3], hx[3], hy[3], z[3];
    bool curved;
} face_frame;

static face_frame frame_of(bool constructed, bool rounded) {
    face_frame f;
    memset(&f, 0, sizeof f);
    static const float zero[3] = {0, 0, 0}, x[3] = {1, 0, 0}, y[3] = {0, 1, 0};
    const float tilt = 0;
    turned(x, zero, tilt, f.hx);
    turned(y, zero, tilt, f.hy);
    f.z[2] = 1;
    float pivot[3];
    sc_collectible_pivot(constructed, pivot);
    if (constructed) {
        // The eyes and mouth sit on the library's "doll-head" part, its centre turned about the collar.
        fc_part head[64];
        int n = prop_parts(FC_PROP_COLLECTIBLE_HEAD, false, head, 64);
        for (int i = 0; i < n && i < 64; i++) {
            if (strcmp(head[i].name, "doll-head") == 0) {
                turned(head[i].centre, pivot, tilt, f.centre);
                memcpy(f.r, head[i].radii, sizeof f.r);
                break;
            }
        }
        f.curved = true;
    } else {
        // The Revision 1 head: a sphere (or a box) of radius 0.085 at (0, 0.25, 0).
        static const float centre[3] = {0, 0.25f, 0};
        turned(centre, pivot, tilt, f.centre);
        f.r[0] = f.r[1] = f.r[2] = 0.085f;
        f.curved = rounded;
    }
    return f;
}

/// The model's `face(u, v, lift)`: a point on the head from face space, lifted off it.
static void face_point(const face_frame *f, float u, float v, float lift, float out[3]) {
    float depth = f->curved ? sqrtf(fmaxf(0, 1 - u * u - v * v)) : 1;
    for (int k = 0; k < 3; k++) {
        out[k] = f->centre[k] + f->hx[k] * (u * f->r[0]) + f->hy[k] * (v * f->r[1]) - f->z[k] * (depth * f->r[2] + lift);
    }
}

int sc_collectible_pupils(bool constructed, bool rounded, fc_part out[2]) {
    face_frame f = frame_of(constructed, rounded);
    for (int side = 0; side < 2; side++) {
        float sx = side == 0 ? -1.0f : 1.0f;
        fc_part *p = &out[side];
        memset(p, 0, sizeof *p);
        snprintf(p->name, sizeof p->name, "pupil");
        // Ellipsoids on the constructed head and a rounded miniature, boxes on a stacked one; sized by the head's x.
        p->shape = constructed || rounded ? 0 : 1;
        p->slot = FC_PAINT_INK;
        face_point(&f, sx * 0.36f, 0.12f, 0, p->centre);
        memcpy(p->ax, f.hx, sizeof p->ax);
        memcpy(p->ay, f.hy, sizeof p->ay);
        memcpy(p->az, f.z, sizeof p->az);
        p->radii[0] = 0.075f * f.r[0] * 2, p->radii[1] = 0.094f * f.r[0] * 2, p->radii[2] = 0.03f * f.r[0] * 2;
    }
    return 2;
}

int sc_collectible_mouth(bool constructed, bool rounded, int signal, fc_face_strip out[2]) {
    face_frame f = frame_of(constructed, rounded);
    // CollectibleArt.mouthShift: Field's mouths sit on one face point whatever the signal (chapter 22).
    bool round = constructed || rounded;
    float shift = round ? fc_figure_mouth_shift(signal) : 0;
    sc_mouth_shape shapes[2];
    int n = sc_face_art_mouths(signal, round, shapes);
    for (int i = 0; i < n; i++) {
        const sc_mouth_shape *m = &shapes[i];
        fc_face_strip *strip = &out[i];
        memset(strip, 0, sizeof *strip);
        bool tongue = m->fill == FC_PAINT_TONGUE;
        snprintf(strip->name, sizeof strip->name, "%s", tongue ? "tongue" : "mouth");
        strip->paint = m->fill;
        float lift = tongue ? 0.003f : 0.002f;
        strip->upperCount = m->upper_count, strip->lowerCount = m->lower_count;
        for (int k = 0; k < m->upper_count; k++) {
            face_point(&f, m->upper[k][0], m->upper[k][1] + shift, lift, strip->upper[k]);
        }
        for (int k = 0; k < m->lower_count; k++) {
            face_point(&f, m->lower[k][0], m->lower[k][1] + shift, lift, strip->lower[k]);
        }
    }
    return n;
}
