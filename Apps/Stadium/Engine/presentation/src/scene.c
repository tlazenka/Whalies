// SceneMapping, PinholeCamera and Cameras (StadiumKit/Model/Cameras.swift), ScreenCorners (Model/Homography.swift) and
// RideRig.facing, pose and lookingDown (Model/CrewShot.swift), ported line by line: Float where the Swift uses Float,
// Double where it uses Double, in its order of operations.

#include <math.h>

#include "internal.h"
#include "stadium/presentation.h"

// MARK: Frames

sc_v3f sc_frame_point(const sc_frame *f, sc_v3f p) { return add(add(add(f->origin, mul(f->x, p.x)), mul(f->y, p.y)), mul(f->z, p.z)); }

static sc_v3f frame_direction(const sc_frame *f, sc_v3f d) { return add(add(mul(f->x, d.x), mul(f->y, d.y)), mul(f->z, d.z)); }

sc_frame sc_frame_compose(const sc_frame *parent, const sc_frame *child) {
    sc_frame f;
    f.origin = sc_frame_point(parent, child->origin);
    f.x = frame_direction(parent, child->x);
    f.y = frame_direction(parent, child->y);
    f.z = frame_direction(parent, child->z);
    return f;
}

sc_frame sc_frame_turn(sc_v3f axis, float angle) {
    sc_frame f;
    f.origin = V(0, 0, 0);
    f.x = sc_rotate(V(1, 0, 0), axis, angle);
    f.y = sc_rotate(V(0, 1, 0), axis, angle);
    f.z = sc_rotate(V(0, 0, 1), axis, angle);
    return f;
}

sc_frame sc_frame_at(sc_v3f origin) {
    sc_frame f = {origin, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    return f;
}

sc_v3f sc_rotate(sc_v3f v, sc_v3f axis, float angle) {
    float c = cosf(angle), s = sinf(angle);
    return add(add(mul(v, c), mul(cross(axis, v), s)), mul(axis, dot(axis, v) * (1 - c)));
}

// MARK: SceneMapping

sc_v3f sc_scene(sc_vec3 v) {
    return V((float)sc_fixed_to_double(v.x), (float)sc_fixed_to_double(v.y), -(float)sc_fixed_to_double(v.z));
}

sc_v3f sc_scene_xyz(double x, double y, double z) { return V((float)x, (float)y, -(float)z); }

void sc_scene_forward(double h, double *x, double *z) {
    *x = sin(h * 2 * M_PI);
    *z = cos(h * 2 * M_PI);
}

void sc_scene_right(double h, double *x, double *z) {
    *x = cos(h * 2 * M_PI);
    *z = -sin(h * 2 * M_PI);
}

double sc_scene_heading(double dx, double dz) {
    double a = atan2(dx, dz) / (2 * M_PI);
    return a < 0 ? a + 1 : a;
}

sc_frame sc_scene_orientation(double heading_turns) { return sc_frame_turn(V(0, 1, 0), (float)(-heading_turns * 2 * M_PI)); }

// MARK: PinholeCamera

void sc_pinhole_basis(const sc_pinhole *c, sc_v3f *forward, sc_v3f *right, sc_v3f *up) {
    sc_v3f fwd = normalize(sub(c->target, c->position));
    sc_v3f r = cross(fwd, V(0, 1, 0));
    if (length(r) < 0.0001f) {
        r = V(1, 0, 0);
    }
    r = normalize(r);
    *forward = fwd;
    *right = r;
    *up = cross(r, fwd);
}

sc_v3f sc_pinhole_forward(const sc_pinhole *c) {
    sc_v3f f, r, u;
    sc_pinhole_basis(c, &f, &r, &u);
    return f;
}

static float pinhole_tan_half(const sc_pinhole *c) { return tanf(c->fov_degrees * FPI / 360); }

bool sc_pinhole_project(const sc_pinhole *c, sc_v3f p, float view_w, float view_h, float *x, float *y) {
    if (!(view_w > 0 && view_h > 0)) {
        return false;
    }
    sc_v3f f, r, u;
    sc_pinhole_basis(c, &f, &r, &u);
    sc_v3f v = sub(p, c->position);
    float depth = dot(v, f);
    if (!(depth > 0.01f)) {
        return false;
    }
    float aspect = view_w / view_h, tan_half = pinhole_tan_half(c);
    float ndc_x = dot(v, r) / (depth * tan_half * aspect);
    float ndc_y = dot(v, u) / (depth * tan_half);
    *x = (ndc_x + 1) / 2 * view_w;
    *y = (1 - ndc_y) / 2 * view_h;
    return true;
}

// MARK: RideRig's fan pose (Model/CrewShot.swift)

sc_v3f sc_fan_facing(const sc_figure *f) {
    sc_ground c = sc_field_centre();
    return normalize(V((float)(sc_fixed_to_double(c.x) - sc_fixed_to_double(f->x)), 0,
                       -(float)(sc_fixed_to_double(c.z) - sc_fixed_to_double(f->z))));
}

sc_fan_pose sc_fan_pose_seated(const sc_figure *f) {
    sc_fan_pose p;
    p.forward = sc_fan_facing(f);
    p.side = cross(p.forward, V(0, 1, 0));
    float drop = 0;
    p.head = add(sc_scene(sc_figure_head(f)), V(0, drop, 0));
    p.torso = add(sc_scene(sc_figure_torso(f)), V(0, drop / 2, 0));
    return p;
}

sc_fan_pose sc_fan_looking_down(sc_fan_pose p) {
    sc_fan_pose q = p;
    q.head = add(add(p.head, mul(p.forward, 0.05f)), V(0, -0.05f, 0));
    return q;
}

void sc_fan_phone_in_hand(const sc_fan_pose *p, sc_v3f *phone, sc_v3f *hand) {
    *phone = add(add(p->torso, mul(p->forward, 0.32f)), V(0, 0.16f, 0));
    *hand = add(add(*phone, mul(p->side, 0.06f)), V(0, -0.05f, 0));
}

// MARK: Cameras

float sc_smoothstep(double k) {
    float c = (float)dmin(1, dmax(0, k));
    return c * c * (3 - 2 * c);
}

float sc_camera_degrees(double tan_half) { return (float)(2 * atan(tan_half) * 180 / M_PI); }

sc_v3f sc_camera_muzzle(const sc_car *car, const sc_stadium_parameters *p) {
    return sc_scene_xyz(sc_fixed_to_double(car->x), sc_fixed_to_double(p->muzzle_height), sc_fixed_to_double(car->z));
}

sc_pinhole sc_camera_turret(const sc_car *car, const sc_stadium_parameters *p, sc_fixed zoom, sc_fixed on_him, const sc_jumbo_aim *jumbo) {
    sc_turret_camera t = sc_turret_camera_make(car->x, car->z, p, zoom, on_him, jumbo);
    double tan_half = jumbo == NULL ? sc_fixed_to_double(p->ride.view.tan_half_v) * sc_fixed_to_double(zoom) : sc_fixed_to_double(t.tan_half);
    sc_pinhole c = {sc_scene(t.eye), sc_scene(t.target), sc_camera_degrees(tan_half)};
    return c;
}

sc_pinhole sc_camera_turret_at(const sc_snapshot *s, const sc_stadium_parameters *p) {
    sc_jumbo_aim aim;
    const sc_jumbo_aim *a = NULL;
    if (s->ride.jumbo.has_zoom) {
        aim = sc_jumbo_zoom_aim(&s->ride.jumbo.zoom, p->ride.whaley.zoom_ticks);
        a = &aim;
    } else if (s->ride.interlude.has_on) {
        aim = sc_interlude_aim(&s->ride.interlude.on, p->ride.interlude.turn_ticks);
        a = &aim;
    }
    return sc_camera_turret(&s->car, p, s->ride.zoom, s->ride.pitcher.fade, a);
}

sc_pinhole sc_camera_ride_view(const sc_snapshot *s, const sc_stadium_parameters *p) {
    return sc_camera_turret(&s->car, p, s->ride.zoom, s->ride.pitcher.fade, NULL);
}

/// Cameras.eyesDown, degrees.
#define EYES_DOWN 25.0f

sc_pinhole sc_camera_eyes(const sc_figure *f, const sc_stadium_parameters *p) {
    sc_fan_pose bowed = sc_fan_looking_down(sc_fan_pose_seated(f));
    sc_v3f position = add(add(bowed.head, mul(bowed.forward, LOOK_HEAD + 0.03f)), V(0, 0.02f, 0));
    float down = EYES_DOWN * FPI / 180;
    sc_v3f target = add(position, mul(add(mul(bowed.forward, cosf(down)), V(0, -sinf(down), 0)), 10));
    sc_pinhole c = {position, target, sc_camera_degrees(sc_fixed_to_double(p->ride.view.tan_half_v))};
    return c;
}

// The interlude's moves: hold the ride view while the bubbles fade, swing out in front of the fan and into his eyes,
// and come back the same way (Cameras.InterludeMove).
#define IN_HOLD 6
#define OUT_HOLD 8
#define LOOK_UP 24
#define GLANCE 12
#define FRONT_DISTANCE 4.5f
#define FRONT_UP 0.45f
#define FRONT_TURN (20 * FPI / 180)
#define FRONT_MOST (75 * FPI / 180)
#define CHIN_DROP 0.3f
#define FRONT_IN 0.6
#define FRONT_OUT 0.4
#define BUMP 3.0f

static float wrap(float a) { return remainderf(a, 2 * FPI); }

static sc_v3f hermite(sc_v3f p0, sc_v3f v0, sc_v3f p1, sc_v3f v1, float t) {
    float t2 = t * t, t3 = t2 * t;
    sc_v3f a = add(mul(p0, 2 * t3 - 3 * t2 + 1), mul(v0, t3 - 2 * t2 + t));
    return add(add(a, mul(p1, 3 * t2 - 2 * t3)), mul(v1, t3 - t2));
}

/// Cameras.Gaze: yaw zero faces scene -z, positive toward +x; radians.
typedef struct gaze {
    float yaw, pitch;
} gaze;

static gaze gaze_of(sc_v3f v) {
    gaze g = {atan2f(v.x, -v.z), atan2f(v.y, sqrtf(v.x * v.x + v.z * v.z))};
    return g;
}

static sc_v3f gaze_direction(gaze g) { return V(cosf(g.pitch) * sinf(g.yaw), sinf(g.pitch), -cosf(g.pitch) * cosf(g.yaw)); }

static gaze gaze_toward(gaze g, gaze o, float w) {
    gaze r = {g.yaw + w * wrap(o.yaw - g.yaw), g.pitch + w * (o.pitch - g.pitch)};
    return r;
}

typedef struct interlude_move {
    sc_pinhole ride, eyes;
    sc_v3f front, chin;
    gaze ride_gaze, eyes_gaze, front_gaze, cannon_gaze;
    float swing_in, swing_out;
    sc_v3f through_in, through_out;
} interlude_move;

static interlude_move interlude_move_make(const sc_figure *f, sc_pinhole ride, sc_v3f muzzle, const sc_stadium_parameters *p) {
    interlude_move m;
    m.ride = ride;
    m.eyes = sc_camera_eyes(f, p);
    sc_v3f head = sc_scene(sc_figure_head(f));
    m.chin = sub(head, V(0, CHIN_DROP, 0));
    float ahead = gaze_of(sc_fan_facing(f)).yaw;
    float kart = wrap(gaze_of(sub(muzzle, head)).yaw - ahead);
    float side = kart >= 0 ? 1.0f : -1.0f;
    float off = fmin_s(FRONT_MOST, fmax_s(-FRONT_MOST, kart + side * FRONT_TURN));
    gaze level = {ahead + off, 0};
    m.front = add(add(head, mul(gaze_direction(level), FRONT_DISTANCE)), V(0, FRONT_UP, 0));
    m.ride_gaze = gaze_of(sc_pinhole_forward(&ride));
    m.eyes_gaze = gaze_of(sc_pinhole_forward(&m.eyes));
    m.front_gaze = gaze_of(sub(m.chin, m.front));
    m.cannon_gaze = gaze_of(sub(muzzle, m.eyes.position));
    m.swing_in = wrap(m.eyes_gaze.yaw - m.front_gaze.yaw);
    m.swing_out = wrap(m.front_gaze.yaw - m.cannon_gaze.yaw);
    float rest = length(sub(m.eyes.position, m.front));
    m.through_in = mul(normalize(sub(m.eyes.position, m.front)), rest / (float)(1 - FRONT_IN));
    m.through_out = mul(normalize(sub(ride.position, m.front)), rest / (float)FRONT_OUT);
    return m;
}

static sc_pinhole move_camera(sc_v3f position, gaze look, float fov) {
    sc_pinhole c = {position, add(position, mul(gaze_direction(look), 10)), fov};
    return c;
}

static sc_pinhole going_in(const interlude_move *m, int k, int n) {
    double u = dmin(1, dmax(0, (double)(k - IN_HOLD) / (double)(n - IN_HOLD > 1 ? n - IN_HOLD : 1)));
    if (u <= 0) {
        return m->ride;
    }
    sc_v3f position;
    sc_v3f zero = V(0, 0, 0);
    if (u <= FRONT_IN) {
        float w = (float)(u / FRONT_IN), lift = sinf(FPI * w);
        position = add(hermite(m->ride.position, zero, m->front, mul(m->through_in, (float)FRONT_IN), w), V(0, BUMP * lift * lift, 0));
    } else {
        float w = (float)((u - FRONT_IN) / (1 - FRONT_IN));
        position = hermite(m->front, mul(m->through_in, (float)(1 - FRONT_IN)), m->eyes.position, zero, w);
    }
    float a = sc_smoothstep(u / 0.25), mm = sc_smoothstep((u - 0.5) / 0.1), b = sc_smoothstep((u - 0.55) / 0.42);
    gaze him = gaze_of(sub(m->chin, position));
    gaze look = gaze_toward(gaze_toward(m->ride_gaze, him, a), m->front_gaze, mm);
    gaze turned = {look.yaw + b * m->swing_in, look.pitch + b * (m->eyes_gaze.pitch - m->front_gaze.pitch)};
    return move_camera(position, turned, m->ride.fov_degrees + (m->eyes.fov_degrees - m->ride.fov_degrees) * a);
}

static sc_pinhole coming_out(const interlude_move *m, int t, int n) {
    if (t <= LOOK_UP) {
        gaze look = gaze_toward(m->eyes_gaze, m->cannon_gaze, sc_smoothstep((double)t / (double)GLANCE));
        return move_camera(m->eyes.position, look, m->eyes.fov_degrees);
    }
    int span = n - OUT_HOLD - LOOK_UP;
    double v = dmin(1, (double)(t - LOOK_UP) / (double)(span > 1 ? span : 1));
    if (v >= 1) {
        return m->ride;
    }
    sc_v3f position;
    sc_v3f zero = V(0, 0, 0);
    if (v <= FRONT_OUT) {
        float w = (float)(v / FRONT_OUT);
        position = hermite(m->eyes.position, zero, m->front, mul(m->through_out, (float)FRONT_OUT), w);
    } else {
        float w = (float)((v - FRONT_OUT) / (1 - FRONT_OUT)), lift = sinf(FPI * w);
        position = add(hermite(m->front, mul(m->through_out, (float)(1 - FRONT_OUT)), m->ride.position, zero, w), V(0, BUMP * lift * lift, 0));
    }
    float d = sc_smoothstep(v / FRONT_OUT);
    gaze look = {m->cannon_gaze.yaw + d * m->swing_out, m->cannon_gaze.pitch + d * (m->front_gaze.pitch - m->cannon_gaze.pitch)};
    float n2 = sc_smoothstep((v - FRONT_OUT) / 0.1), e = sc_smoothstep((v - 0.7) / 0.3);
    look = gaze_toward(gaze_toward(look, gaze_of(sub(m->chin, position)), n2), m->ride_gaze, e);
    return move_camera(position, look, m->eyes.fov_degrees + (m->ride.fov_degrees - m->eyes.fov_degrees) * e);
}

sc_pinhole sc_camera_view(const sc_snapshot *s, const sc_stadium_parameters *p, const sc_figure *figures, int figure_count) {
    if (!s->ride.interlude.has_on || s->ride.interlude.on.fan < 0 || s->ride.interlude.on.fan >= figure_count) {
        return sc_camera_turret_at(s, p);
    }
    const sc_interlude *i = &s->ride.interlude.on;
    const sc_interlude_parameters *il = &p->ride.interlude;
    interlude_move m = interlude_move_make(&figures[i->fan], sc_camera_ride_view(s, p), sc_camera_muzzle(&s->car, p), p);
    switch (i->phase) {
    case SC_INTERLUDE_TURNING_IN:
        return going_in(&m, i->k, il->turn_ticks);
    case SC_INTERLUDE_BROWSING:
        return m.eyes;
    case SC_INTERLUDE_CATCH_WATCHED:
        return coming_out(&m, il->hold_ticks - i->left, il->hold_ticks + il->turn_ticks);
    default:
        return coming_out(&m, il->hold_ticks + il->turn_ticks - i->k, il->hold_ticks + il->turn_ticks);
    }
}

void sc_camera_jumbotron_corners(const sc_stadium_parameters *p, sc_v3f out[4]) {
    sc_vec3 c = p->jumbotron;
    double cx = sc_fixed_to_double(c.x), cy = sc_fixed_to_double(c.y), cz = sc_fixed_to_double(c.z);
    double tx = -cx, tz = sc_fixed_to_double(sc_field_centre().z) - cz;
    double length = sqrt(tx * tx + tz * tz);
    double nx = tx / length, nz = tz / length;
    // The viewer faces -n, so that heading gives screen right.
    double h = sc_scene_heading(-nx, -nz);
    double rx, rz;
    sc_scene_right(h, &rx, &rz);
    double fx = cx + nx * 0.55, fy = cy, fz = cz + nz * 0.55;
    double w = sc_fixed_to_double(p->jumbotron_width) / 2, ht = sc_fixed_to_double(p->jumbotron_height) / 2;
    out[0] = sc_scene_xyz(fx - rx * w, fy + ht, fz - rz * w);
    out[1] = sc_scene_xyz(fx + rx * w, fy + ht, fz + rz * w);
    out[2] = sc_scene_xyz(fx + rx * w, fy - ht, fz + rz * w);
    out[3] = sc_scene_xyz(fx - rx * w, fy - ht, fz - rz * w);
}

bool sc_screen_corners_on_view(const sc_v3f corners[4], const sc_pinhole *camera, float view_w, float view_h, float out_x[4], float out_y[4]) {
    for (int i = 0; i < 4; i++) {
        if (!sc_pinhole_project(camera, corners[i], view_w, view_h, &out_x[i], &out_y[i])) {
            return false;
        }
    }
    // CGFloat is a Double on every platform the app runs on.
    double area = 0;
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) % 4;
        area += (double)out_x[i] * (double)out_y[j] - (double)out_x[j] * (double)out_y[i];
    }
    return area > 4;
}
