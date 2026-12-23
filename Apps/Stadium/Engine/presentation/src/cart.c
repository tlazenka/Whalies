// CartPose (StadiumKit/Model/CartPose.swift) and DetailSwitch with
// DetailBands.pixels (Model/FieldGeometry.swift), ported line by line.

#include <math.h>

#include "internal.h"
#include "stadium/presentation.h"

// MARK: CartPose

/// RideRig.driverSeat: forward 0.2 m and left 0.35 m of the centre, 1.15 m above the ground at rest.
const sc_v3f sc_cart_driver_seat = {-0.35f, 1.15f - (0.34f + SC_RIDE_HEIGHT), -0.2f};

static sc_v3f pose_direction(const sc_cart_pose *pose, sc_v3f local) {
    return add(add(mul(pose->right, local.x), mul(pose->up, local.y)), mul(pose->aft, local.z));
}

sc_v3f sc_cart_on_body(const sc_cart_pose *pose, sc_v3f local) { return add(pose->body, pose_direction(pose, local)); }

static bool wheel_is_left(int wheel) { return wheel == SC_WHEEL_REAR_LEFT || wheel == SC_WHEEL_FRONT_LEFT; }
static bool wheel_is_rear(int wheel) { return wheel == SC_WHEEL_REAR_LEFT || wheel == SC_WHEEL_REAR_RIGHT; }

sc_v3f sc_cart_turret_centre(const sc_snapshot *s, const sc_stadium_parameters *p) {
    return sc_scene_xyz(sc_fixed_to_double(s->car.x), sc_fixed_to_double(p->muzzle_height) - 0.15, sc_fixed_to_double(s->car.z));
}

sc_cart_pose sc_cart_pose_make(const sc_snapshot *s, const sc_stadium_parameters *p, const fc_fitting *t) {
    const sc_car *c = &s->car;
    const sc_bullpen_cart_parameters *h = &p->ride.bullpen_cart;
    int n = p->ride.hop.ticks;
    float lifts[4];
    for (int k = 0; k < 4; k++) {
        lifts[k] = sc_ride_hop_lift(s->ride.hops[k], n);
    }
    float plane[3] = {0, 0, 0};
    fc_car_pose((float)sc_fixed_to_double(h->wheel_side), (float)sc_fixed_to_double(h->wheel_front), (float)sc_fixed_to_double(h->wheel_back),
                lifts, plane);
    sc_cart_pose pose;
    pose.rise = plane[0], pose.roll = plane[1], pose.pitch = plane[2];
    // As the scene composes it: the heading, then the roll about the forward axis, then the pitch about the right axis.
    float yaw = (float)(-sc_fixed_to_double(c->heading) * 2 * M_PI);
    sc_v3f axes[3] = {V(1, 0, 0), V(0, 1, 0), V(0, 0, 1)};
    for (int i = 0; i < 3; i++) {
        sc_v3f a = sc_rotate(axes[i], V(1, 0, 0), pose.pitch);
        sc_v3f b = sc_rotate(a, V(0, 0, -1), pose.roll);
        axes[i] = sc_rotate(b, V(0, 1, 0), yaw);
    }
    pose.right = axes[0], pose.up = axes[1], pose.aft = axes[2];
    float origin = (float)sc_fixed_to_double(h->wheel_height) + SC_RIDE_HEIGHT;
    sc_v3f hubs = add(sc_scene_xyz(sc_fixed_to_double(c->x), sc_fixed_to_double(h->wheel_height), sc_fixed_to_double(c->z)), V(0, pose.rise, 0));
    pose.body = add(hubs, mul(pose.up, SC_RIDE_HEIGHT));
    pose.turret = sc_cart_turret_centre(s, p);
    for (int k = 0; k < 4; k++) {
        sc_vec3 centre = sc_kart_point(c, wheel_is_left(k) ? -h->wheel_side : h->wheel_side, wheel_is_rear(k) ? -h->wheel_back : h->wheel_front,
                                       h->wheel_height);
        pose.wheels[k] = add(sc_scene(centre), V(0, lifts[k], 0));
    }
    pose.driver = sc_cart_on_body(&pose, sc_cart_driver_seat);
    pose.race = sc_cart_on_body(&pose, V(0, t->race - origin, 0));
    pose.lower = add(pose.race, mul(pose.up, t->lower));
    pose.upper = sub(pose.turret, V(0, t->upper, 0));
    for (int k = 0; k < 2; k++) {
        sc_fixed x = k == 0 ? -h->pipe_side : h->pipe_side;
        pose.outlets[k] =
            sc_cart_on_body(&pose, V((float)sc_fixed_to_double(x), (float)sc_fixed_to_double(h->pipe_height) - origin, (float)sc_fixed_to_double(h->pipe_back)));
    }
    return pose;
}

sc_v3f sc_cart_strut(const sc_cart_pose *pose, float *out_length) {
    sc_v3f d = sub(pose->upper, pose->lower);
    float l = length(d);
    *out_length = l;
    return l > 1e-6f ? divs(d, l) : V(0, 1, 0);
}

void sc_cart_strut_stages(const sc_cart_pose *pose, const fc_fitting *t, float out[3]) {
    float d;
    sc_cart_strut(pose, &d);
    out[0] = 0;
    out[1] = (t->stage[0] + d - t->stage[2] - t->stage[1]) / 2;
    out[2] = d - t->stage[2];
}

// MARK: DetailSwitch

sc_detail_switch sc_detail_switch_make(float cutoff) {
    sc_detail_switch d = {cutoff, 0.06f, false};
    return d;
}

bool sc_detail_switch_update(sc_detail_switch *d, float pixels) {
    if (d->shown) {
        if (pixels < d->cutoff * (1 - d->band)) {
            d->shown = false;
        }
    } else if (pixels > d->cutoff * (1 + d->band)) {
        d->shown = true;
    }
    return d->shown;
}

float sc_detail_pixels(float length_metres, float distance, float fov_degrees, float display_pixels) {
    float tan_half = (float)tan((double)fov_degrees * M_PI / 360);
    if (!(distance > 0.001f && tan_half > 0)) {
        return 3.40282347e38f;
    }
    return length_metres * display_pixels / (2 * distance * tan_half);
}
