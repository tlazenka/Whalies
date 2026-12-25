// The cart assembly as StadiumScene places it (see stadium/ride_scene.h): StadiumEntities.mirror, mirrorFitting and
// MascotModel.apply (StadiumKit/Views/StadiumScene.swift), with RideRig.sprayShown (Model/RideRig.swift).

#include "stadium/ride_scene.h"

#include <math.h>
#include <string.h>

#include "internal.h"

const char *const sc_cart_piece_names[SC_CART_PIECES] = {
    "cart-body",      "cart-detail", "cart-wheel",       "cart-turret",       "cart-barrel",     "cart-turntable",   "cart-strut-lower", "cart-strut-middle",
    "cart-strut-upper", "flame",     "whaley",           "whaley-fin.L",      "whaley-fin.R",    "whaley-tail",      "whaley-eyes.L",    "whaley-eyes.R"};

const sc_v3f sc_cart_barrel_pivot = {0, 0.1f, -0.55f};

static sc_v3f cradle(const sc_snapshot *s, const sc_stadium_parameters *p, double heading) {
    double gx, gz;
    sc_scene_forward(heading, &gx, &gz);
    return sc_scene_xyz(sc_fixed_to_double(s->car.x) - gx * 0.6, sc_fixed_to_double(p->muzzle_height) + 0.3, sc_fixed_to_double(s->car.z) - gz * 0.6);
}

sc_v3f sc_cart_whaley_origin(const sc_snapshot *s, const sc_stadium_parameters *p) {
    return cradle(s, p, sc_fixed_to_double(s->turret));
}

const sc_water_spray *sc_ride_spray_shown(const sc_snapshot *s, bool firing) {
    bool available = !s->ride.interlude.has_on && !s->ride.jumbo.has_zoom && sc_ride_crew_doll(s) == NULL && !firing;
    return available && s->ride.has_water_spray ? &s->ride.water_spray : NULL;
}

/// simd_quatf(from:to:) for unit vectors, as a frame: the shortest turn taking one onto the other.
static sc_frame turn_from_to(sc_v3f from, sc_v3f to) {
    float c = dot(from, to);
    sc_v3f axis = cross(from, to);
    float s = length(axis);
    if (s < 1e-7f) {
        if (c > 0) {
            return sc_frame_at(V(0, 0, 0));
        }
        // Opposite: half a turn about any axis square to `from`.
        sc_v3f other = fabsf(from.x) < 0.9f ? V(1, 0, 0) : V(0, 0, 1);
        return sc_frame_turn(normalize(cross(from, other)), FPI);
    }
    return sc_frame_turn(divs(axis, s), atan2f(s, c));
}

static sc_frame frame_axes(sc_v3f origin, sc_v3f x, sc_v3f y, sc_v3f z) {
    sc_frame f = {origin, x, y, z};
    return f;
}

static sc_frame placed(sc_v3f origin, sc_frame turn) {
    turn.origin = origin;
    return turn;
}

sc_v3f sc_cart_barrel_tip(const sc_frame *barrel) {
    // fc_build_mount sets the back of the sleeve at local +0.45 m and its lip 0.95 m forward.
    return sub(barrel->origin, mul(barrel->z, 0.5f));
}

typedef struct cannon {
    double heading;
    sc_frame turret, barrel;
} cannon;

static cannon mount(sc_v3f centre, double heading, float pitch) {
    sc_frame turret = placed(centre, sc_scene_orientation(heading));
    sc_frame barrel = placed(sc_cart_barrel_pivot, sc_frame_turn(V(1, 0, 0), pitch));
    return (cannon){heading, turret, sc_frame_compose(&turret, &barrel)};
}

// Solve the two joints separately. The pivot is forward of the vertical axis, so
// the elevation is measured from the pivot after the turret has turned.
static cannon point_at(sc_v3f centre, sc_v3f target) {
    sc_v3f d = sub(target, centre);
    double heading = sc_scene_heading(d.x, -d.z);
    float distance = hypotf(d.x, d.z) + sc_cart_barrel_pivot.z;
    return mount(centre, heading, atan2f(d.y - sc_cart_barrel_pivot.y, fmaxf(0, distance)));
}

sc_v3f sc_cart_launch(const sc_snapshot *s, const sc_stadium_parameters *p, sc_v3f target) {
    cannon gun = point_at(sc_cart_turret_centre(s, p), target);
    return sc_cart_barrel_tip(&gun.barrel);
}

/// A turn of `angle` about `axis` through `pivot`, in its parent's frame.
static sc_frame hinge(sc_v3f pivot, sc_v3f axis, float angle) {
    sc_frame at = sc_frame_at(pivot), back = sc_frame_at(V(-pivot.x, -pivot.y, -pivot.z));
    sc_frame turn = sc_frame_turn(axis, angle);
    sc_frame a = sc_frame_compose(&at, &turn);
    return sc_frame_compose(&a, &back);
}

int sc_cart_scene(const sc_snapshot *s, const sc_stadium_parameters *p, const sc_cart_look *look, const float roll[4], const sc_figure *figures,
                  int figure_count, const sc_flight *flight, sc_cart_placement out[SC_CART_PLACEMENTS]) {
    int n = 0;
    const sc_car *c = &s->car;
    const fc_fitting *t = &look->fitting;
    sc_cart_pose pose = sc_cart_pose_make(s, p, t);
    sc_frame shell = frame_axes(pose.body, pose.right, pose.up, pose.aft);
    sc_frame heading = sc_scene_orientation(sc_fixed_to_double(c->heading));
    out[n++] = (sc_cart_placement){SC_PIECE_BODY, -1, shell};
    if (look->constructed && look->detail) {
        out[n++] = (sc_cart_placement){SC_PIECE_DETAIL, -1, shell};
    }
    for (int k = 0; k < 4; k++) {
        // Roll about the axle from signed travel along the heading, each wheel keeping its own lift.
        sc_frame spin = sc_frame_turn(V(1, 0, 0), roll[k]);
        sc_frame turned = sc_frame_compose(&heading, &spin);
        if (look->constructed && (k == SC_WHEEL_REAR_LEFT || k == SC_WHEEL_FRONT_LEFT)) {
            sc_frame outward = sc_frame_turn(V(0, 1, 0), FPI);
            turned = sc_frame_compose(&turned, &outward);
        }
        out[n++] = (sc_cart_placement){SC_PIECE_WHEEL, k, placed(pose.wheels[k], turned)};
    }
    // The sight and camera keep the core's bearing. Field's visible mount follows the
    // reticle and the actual recipient independently of the view through the sight.
    sc_v3f aim;
    bool aiming = sc_ride_whaley_aim(s, p, figures, figure_count, flight, &aim);
    cannon gun = look->constructed && aiming ? point_at(pose.turret, aim)
                                           : mount(pose.turret, sc_fixed_to_double(s->turret), sc_ride_barrel_pitch(s, p, figures, figure_count));
    int age = sc_cannon_pulse_age(flight, s->tick);
    if (look->constructed && !look->reduced_motion && age > 0) {
        // The wave leaves at full extension. Kick back on the next tick, then ease
        // the sleeve out to the launch position before the next wave.
        float remaining = (float)(SC_DELIVERY_WAVE_DELAY - age) / (SC_DELIVERY_WAVE_DELAY - 1);
        gun.barrel.origin = add(gun.barrel.origin, mul(gun.barrel.z, 0.13f * remaining * remaining));
    }
    out[n++] = (sc_cart_placement){SC_PIECE_TURRET, -1, gun.turret};
    out[n++] = (sc_cart_placement){SC_PIECE_BARREL, -1, gun.barrel};
    if (look->constructed) {
        // The turntable rides the deck's race and turns with the turret; the strut's stages lie along the line from the
        // deck's pivot to the bearing's, the middle stage centred between the other two.
        sc_frame spin = sc_frame_turn(V(0, 1, 0), (float)(-(gun.heading - sc_fixed_to_double(c->heading)) * 2 * M_PI));
        sc_frame table = sc_frame_compose(&shell, &spin);
        out[n++] = (sc_cart_placement){SC_PIECE_TURNTABLE, -1, placed(pose.race, table)};
        float strut_length;
        sc_v3f axis = sc_cart_strut(&pose, &strut_length);
        sc_frame along = turn_from_to(V(0, 1, 0), axis);
        float starts[3];
        sc_cart_strut_stages(&pose, t, starts);
        for (int k = 0; k < 3; k++) {
            // The upper tube's frame sits at the upper pivot and extends down from it.
            sc_v3f at = k == 2 ? pose.upper : add(pose.lower, mul(axis, starts[k]));
            out[n++] = (sc_cart_placement){SC_PIECE_STRUT_LOWER + k, -1, placed(at, along)};
        }
    }
    sc_frame flame_roll = sc_frame_turn(V(0, 0, -1), sc_flame_roll(s->tick));
    sc_frame flame = sc_frame_compose(&shell, &flame_roll);
    out[n++] = (sc_cart_placement){SC_PIECE_FLAME, -1, placed(pose.driver, flame)};
    // Whaley sits in the dish's cradle and looks where a shot flies or the reticle aims; cannon fire hides the spray.
    bool firing = sc_flight_active_age(flight, s->tick) >= 0;
    sc_whaley_pose w = sc_whaley_motion(cradle(s, p, gun.heading), sc_fixed_to_double(c->heading), aiming ? &aim : NULL,
                                        sc_ride_spray_shown(s, firing), s->tick, s->ride.beat_phase);
    sc_frame body = sc_whaley_frame(&w);
    out[n++] = (sc_cart_placement){SC_PIECE_WHALEY, -1, body};
    sc_whaley_part parts[SC_WHALEY_PARTS];
    sc_whaley_parts(parts);
    int fins = 0, eyes = 0;
    for (int i = 0; i < SC_WHALEY_PARTS; i++) {
        const sc_whaley_part *q = &parts[i];
        if (strcmp(q->name, "fin") == 0) {
            float side = q->centre.x < 0 ? -1.0f : 1.0f;
            sc_frame h = hinge(sc_whaley_fin_root(q), V(0, 0, 1), side * w.fin_angle);
            out[n++] = (sc_cart_placement){SC_PIECE_WHALEY_FIN_LEFT + fins++, -1, sc_frame_compose(&body, &h)};
        } else if (strcmp(q->name, "pupil") == 0) {
            // A pupil and its glint move together along the curved eye.
            sc_frame shift = sc_frame_at(sc_whaley_gaze_offset(q, w.gaze));
            out[n++] = (sc_cart_placement){SC_PIECE_WHALEY_EYES_LEFT + eyes++, -1, sc_frame_compose(&body, &shift)};
        }
    }
    sc_frame tail = hinge(sc_whaley_tail_root, V(1, 0, 0), w.tail_angle);
    out[n++] = (sc_cart_placement){SC_PIECE_WHALEY_TAIL, -1, sc_frame_compose(&body, &tail)};
    return n;
}
