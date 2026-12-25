// The view profiles (see stadium/view.h), ported line by line from Model/ViewProfile.swift, Float where it uses Float.

#include "stadium/view.h"

#include <math.h>
#include <stdio.h>

#include "internal.h"

const char *const sc_view_profile_names[SC_VIEW_PROFILES] = {"accepted", "centered"};

void sc_view_profile_apply(int profile, const sc_stadium_parameters *p, sc_stadium_parameters *out) {
    *out = *p;
    if (profile != SC_VIEW_CENTERED) {
        return;
    }
    out->ride.view.yaw_offset = 0;
    out->ride.view.pitch_below = sc_fixed_from_double(17.0 / 360.0);
    out->ride.view.tan_half_v = sc_fixed_from_double(0.67);
}

void sc_view_housing_corners(const sc_stadium_parameters *p, sc_v3f out[4]) {
    sc_v3f display[4];
    sc_camera_jumbotron_corners(p, display);
    sc_v3f centre = V(0, 0, 0);
    for (int k = 0; k < 4; k++) {
        centre = add(centre, display[k]);
    }
    centre = divs(centre, 4);
    sc_v3f across = normalize(sub(display[1], display[0])), down = normalize(sub(display[3], display[0]));
    // Step each corner half a metre outward along the board's own axes and back to the frame's face.
    sc_v3f back = mul(normalize(cross(across, down)), 0.05f);
    for (int k = 0; k < 4; k++) {
        sc_v3f d = sub(display[k], centre);
        float sx = dot(d, across) < 0 ? -0.5f : 0.5f, sy = dot(d, down) < 0 ? -0.5f : 0.5f;
        out[k] = add(add(add(display[k], mul(across, sx)), mul(down, sy)), back);
    }
}

bool sc_view_measure(const sc_snapshot *s, const sc_stadium_parameters *p, float width, float height, float top_inset, sc_view_composition *out) {
    sc_pinhole camera = sc_camera_ride_view(s, p);
    sc_v3f display[4], housing[4];
    sc_camera_jumbotron_corners(p, display);
    sc_view_housing_corners(p, housing);
    sc_v2f corners[4], frame[4];
    for (int k = 0; k < 4; k++) {
        if (!sc_pinhole_project(&camera, display[k], width, height, &corners[k].x, &corners[k].y) ||
            !sc_pinhole_project(&camera, housing[k], width, height, &frame[k].x, &frame[k].y)) {
            return false;
        }
    }
    sc_v2f mid = {0, 0};
    for (int k = 0; k < 4; k++) {
        mid.x += corners[k].x, mid.y += corners[k].y;
    }
    mid.x /= 4, mid.y /= 4;
    float area = 0;
    for (int k = 0; k < 4; k++) {
        sc_v2f a = corners[k], b = corners[(k + 1) % 4];
        area += a.x * b.y - b.x * a.y;
    }
    float top = corners[0].y;
    bool inside = true;
    for (int k = 0; k < 8; k++) {
        sc_v2f q = k < 4 ? corners[k] : frame[k - 4];
        top = fmin_s(top, q.y);
        inside = inside && q.x >= 0 && q.x <= width && q.y >= top_inset && q.y <= height;
    }
    out->tick = s->tick;
    out->offset = (double)(fabsf(mid.x - width / 2) / width);
    out->top = (double)top;
    out->inside = inside;
    out->share = (double)(fabsf(area) / 2 / (width * height));
    return true;
}

void sc_view_describe(const sc_view_composition *c, char *out, size_t size) {
    snprintf(out, size, "tick %d: midpoint %.3f of the width off centre, top corner at %.0f pt, %s, %.1f%% of the picture", c->tick, c->offset, c->top,
             c->inside ? "all corners inside" : "corners cut", c->share * 100);
}

bool sc_view_is_ordinary(const sc_snapshot *s) {
    const sc_ride_snapshot *r = &s->ride;
    return r->zoom == SC_ONE && !r->interlude.has_on && !r->jumbo.has_zoom && r->pitcher.crew == SC_CREW_FREE && r->pitcher.fade == 0;
}

double sc_view_board_distance(const sc_snapshot *s, const sc_stadium_parameters *p) {
    double dx = sc_fixed_to_double(p->jumbotron.x) - sc_fixed_to_double(s->car.x), dz = sc_fixed_to_double(p->jumbotron.z) - sc_fixed_to_double(s->car.z);
    return sqrt(dx * dx + dz * dz);
}

int sc_view_wheel_centres(const sc_snapshot *s, sc_v2f out[4]) {
    int n = 0;
    const sc_bullpen_cart_on_picture *c = &s->ride.bullpen_cart;
    for (int k = 0; k < 4; k++) {
        if (c->has_wheel[k]) {
            sc_picture_rect r = c->wheels[k];
            out[n].x = (float)sc_fixed_to_double(r.x + sc_div(r.w, sc_fixed_from_double(2.0)));
            out[n].y = (float)sc_fixed_to_double(r.y + sc_div(r.h, sc_fixed_from_double(2.0)));
            n++;
        }
    }
    return n;
}
