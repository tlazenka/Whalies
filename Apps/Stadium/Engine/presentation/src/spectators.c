// The spectators at a tick (stadium/cast.h): PersonFrame and CrowdPerformance (Figures/PersonDepiction.swift),
// PortraitContext and CollectibleArt.tilt (Model/Portraits.swift), FigureAnchoring.anchors (Figures/FigureAnchors.swift),
// FigureConstruction.facePoint (Figures/FigureModel.swift), FieldGeometry.occupiedSeats (Model/FieldGeometry.swift),
// RideRig.onHisPhone (Model/CrewShot.swift), PeopleScene.mirrorCollectible (Views/PeopleScene.swift) and
// StadiumScene.mirrorPhone (Views/StadiumScene.swift), ported line by line.

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"
#include "stadium/cast.h"
#include "stadium/collectible.h"
#include "stadium/stacked.h"

bool sc_person_state_equal(const sc_person_state *a, const sc_person_state *b) {
    return a->pose == b->pose && a->signal == b->signal && a->gaze[0] == b->gaze[0] && a->gaze[1] == b->gaze[1];
}

bool sc_person_key_equal(const sc_person_key *a, const sc_person_key *b) {
    return a->role == b->role && a->variant == b->variant && a->wheelchair == b->wheelchair && sc_person_state_equal(&a->state, &b->state) &&
           a->holding == b->holding;
}

static sc_v3f v3(const float p[3]) { return V(p[0], p[1], p[2]); }

// MARK: Depictions

void sc_depiction_seated(sc_depiction *out, const sc_person *person, bool wheelchair, const sc_person_state *state, float head_height,
                         const fc_hand_targets *targets) {
    out->person = person;
    out->wheelchair = wheelchair;
    out->state = *state;
    sc_person_seated(person, state->pose, head_height, NULL, targets, &out->skeleton);
    if (wheelchair) {
        sc_person_support_feet(person, &out->skeleton);
    }
}

void sc_depiction_standing(sc_depiction *out, const sc_person *person, const sc_person_state *state, float crouch, float side,
                           const fc_hand_targets *targets) {
    out->person = person;
    out->wheelchair = false;
    out->state = *state;
    sc_person_standing(person, state->pose, crouch, side, targets, &out->skeleton);
}

int sc_depiction_parts(const sc_depiction *d, fc_part *out, int cap, int *joint_of) {
    int own[SC_DEPICTION_PARTS];
    if (!joint_of) {
        if (cap > SC_DEPICTION_PARTS) {
            cap = SC_DEPICTION_PARTS;
        }
        joint_of = own;
    }
    return sc_person_parts(d->person, &d->skeleton, d->state.gaze[0], d->state.gaze[1], out, cap, joint_of);
}

sc_v3f sc_depiction_face_point(const sc_depiction *d, float u, float v, float lift) {
    const fc_figure_build *b = &d->person->build;
    const fc_skeleton *s = &d->skeleton;
    // FigureConstruction.headFrame(nod).
    sc_v3f fx = V(1, 0, 0), fy = V(0, cosf(s->nod), -sinf(s->nod)), fz = V(0, sinf(s->nod), cosf(s->nod));
    float w = b->width * b->head / 2, h = b->head / 2, depth_half = b->depth * b->head / 2;
    float depth = d->person->stacked ? depth_half : depth_half * sqrtf(fmax_s(0, 1 - u * u - v * v));
    return sub(add(add(v3(s->head), mul(fx, u * w)), mul(fy, v * h)), mul(fz, depth + lift));
}

/// FigureAnchoring.headwear.
static bool headwear(const char *name) {
    static const char *const names[] = {"head",  "hair",     "hair-back", "hair-bun", "hair-side", "hair-top",
                                        "cap",   "cap-band", "cap-brim",  "hat",      "hat-brim",  "headband"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        if (strcmp(name, names[i]) == 0) {
            return true;
        }
    }
    return false;
}

/// FigureAnchoring.top: a part's highest point along +y.
static float top(const fc_part *p) {
    float ex = p->ax[1] * p->radii[0], ey = p->ay[1] * p->radii[1], ez = p->az[1] * p->radii[2];
    return p->shape == 1 ? p->centre[1] + fabsf(ex) + fabsf(ey) + fabsf(ez) : p->centre[1] + sqrtf(ex * ex + ey * ey + ez * ez);
}

void sc_anchors_from_parts(const sc_depiction *d, const fc_part *parts, int count, sc_anchors *out) {
    const fc_figure_build *b = &d->person->build;
    const fc_skeleton *s = &d->skeleton;
    float crown_y = s->head[1] + b->head / 2;
    for (int i = 0; i < count; i++) {
        if (headwear(parts[i].name)) {
            crown_y = fmax_s(crown_y, top(&parts[i]));
        }
    }
    sc_v3f crown = V(s->head[0], crown_y, s->head[2]);
    sc_v3f pupils[2];
    int pupil_count = 0, hands = 0, feet = 0;
    const fc_part *chest = NULL;
    sc_v3f first_hand = v3(s->hands[0]), last_hand = v3(s->hands[1]), first_foot = v3(s->ankles[0]), last_foot = v3(s->ankles[1]);
    for (int i = 0; i < count; i++) {
        const fc_part *p = &parts[i];
        if (strcmp(p->name, "pupil") == 0) {
            if (pupil_count < 2) {
                pupils[pupil_count] = v3(p->centre);
            }
            pupil_count++;
        } else if (!chest && (strcmp(p->name, "chest") == 0 || strcmp(p->name, "band") == 0)) {
            chest = p;
        }
        if (strcmp(p->name, "hand") == 0) {
            if (hands == 0) {
                first_hand = v3(p->centre);
            }
            last_hand = v3(p->centre);
            hands++;
        } else if (strcmp(p->name, "foot") == 0) {
            sc_v3f sole = sub(v3(p->centre), V(0, p->radii[2], 0));
            if (feet == 0) {
                first_foot = sole;
            }
            last_foot = sole;
            feet++;
        }
    }
    out->seat = V(0, 0, 0);
    out->head = v3(s->head);
    out->crown = crown;
    out->gaze = pupil_count == 2 ? divs(add(pupils[0], pupils[1]), 2) : v3(s->head);
    out->face = sc_depiction_face_point(d, 0, 0, 0);
    out->torso = chest ? sub(v3(chest->centre), mul(v3(chest->az), chest->radii[2])) : divs(add(v3(s->hip), v3(s->neck)), 2);
    out->left_grip = first_hand;
    out->right_grip = last_hand;
    // FigureAnchoring.thoughtGap.
    out->thought = add(crown, V(0, 0.05f, 0));
    out->left_foot = first_foot;
    out->right_foot = last_foot;
}

void sc_depiction_anchors(const sc_depiction *d, sc_anchors *out) {
    fc_part parts[SC_DEPICTION_PARTS];
    int n = sc_depiction_parts(d, parts, SC_DEPICTION_PARTS, NULL);
    sc_anchors_from_parts(d, parts, n > 0 ? n : 0, out);
}

// MARK: Frames

/// RideRig.turn, the Swift's order: v cos a + (k x v) sin a + (k (k . v)) (1 - cos a).
static sc_v3f turn(sc_v3f v, sc_v3f k, float a) {
    return add(add(mul(v, cosf(a)), mul(cross(k, v), sinf(a))), mul(mul(k, dot(k, v)), 1 - cosf(a)));
}

sc_frame sc_person_frame_seated(const sc_figure *f, const sc_person *person, float head_height, float yaw) {
    sc_v3f forward = sc_fan_facing(f);
    if (yaw != 0) {
        forward = turn(forward, V(0, 1, 0), yaw);
    }
    sc_v3f up = V(0, 1, 0), right = cross(forward, up), back = V(-forward.x, -forward.y, -forward.z);
    fc_skeleton rest;
    sc_person_seated(person, FC_POSE_SEATED, head_height, NULL, NULL, &rest);
    sc_v3f head = sc_scene(sc_figure_head(f));
    sc_frame out;
    out.origin = sub(sub(sub(head, mul(right, rest.head[0])), mul(up, rest.head[1])), mul(back, rest.head[2]));
    out.x = right;
    out.y = up;
    out.z = back;
    return out;
}

/// PersonFrame.local.
static sc_v3f local(const sc_frame *f, sc_v3f p) {
    sc_v3f d = sub(p, f->origin);
    return V(dot(d, f->x), dot(d, f->y), dot(d, f->z));
}

static void set_target(fc_hand_targets *t, int side, sc_v3f at) {
    t->set[side] = 1;
    t->at[side][0] = at.x, t->at[side][1] = at.y, t->at[side][2] = at.z;
}

// MARK: The context

void sc_people_make(sc_people *out, const sc_cast_package *p, const sc_stadium_parameters *parameters, const sc_figure *figures, int figure_count) {
    memset(out, 0, sizeof *out);
    out->package = p;
    out->seed = parameters->seed;
    out->stands = parameters->stands;
    out->figures = figures;
    out->figure_count = figure_count;
    out->head_height = (float)sc_fixed_to_double(parameters->stands.head_height);
    sc_crowd_cast_make(&out->cast, p, out->seed, &out->stands);
    sc_venue_layout_make(&out->venue, p, &out->cast, out->seed, &out->stands);
}

void sc_people_free(sc_people *c) {
    sc_crowd_cast_free(&c->cast);
    sc_venue_layout_free(&c->venue);
}

bool sc_on_his_phone(const sc_snapshot *s, int figure) {
    const sc_interlude_snapshot *i = &s->ride.interlude;
    if (!i->has_on || i->on.fan != figure || figure >= s->crowd_count) {
        return false;
    }
    return s->crowd[figure] != SC_CROWD_CATCHING;
}

static sc_person_state state_of(int pose, int signal, float gx, float gy) {
    sc_person_state s = {pose, signal, {gx, gy}};
    return s;
}

sc_person_state sc_crowd_performance_state(const sc_snapshot *s, int i) {
    if (i < 0 || i >= s->crowd_count) {
        return state_of(FC_POSE_SEATED, FC_SIGNAL_HAPPY, 0, 0);
    }
    int crowd = s->crowd[i];
    if (crowd == SC_CROWD_CATCHING) {
        return state_of(FC_POSE_RECEIVING, FC_SIGNAL_HAPPY, 0, 0.4f);
    }
    if (sc_on_his_phone(s, i)) {
        return state_of(FC_POSE_PHONE, FC_SIGNAL_PENSIVE, 0, -1);
    }
    switch (crowd) {
    case SC_CROWD_STRUCK:
        return state_of(FC_POSE_STRUCK, FC_SIGNAL_EXASPERATED, 0, 0);
    case SC_CROWD_WANTING_HOT_DOG:
        return state_of(FC_POSE_REQUEST, FC_SIGNAL_WHISTLING, 0, 0);
    case SC_CROWD_THINKING:
        return state_of(FC_POSE_SEATED, FC_SIGNAL_PENSIVE, 0, 0.3f);
    case SC_CROWD_WATCHING:
        return state_of(FC_POSE_SEATED, FC_SIGNAL_ALARMED, 0, 0.3f);
    default:
        return state_of(FC_POSE_SEATED, FC_SIGNAL_HAPPY, 0, 0);
    }
}

bool sc_holds_collectible(const sc_snapshot *s, int i) {
    const sc_incident *inc = sc_ride_crew_doll(s);
    if (!inc || inc->figure != i || i >= s->crowd_count) {
        return false;
    }
    return s->crowd[i] != SC_CROWD_CATCHING && !sc_on_his_phone(s, i);
}

bool sc_spectator_key(const sc_people *c, const sc_snapshot *s, int figure, sc_person_key *out) {
    const sc_cast_member *m = sc_crowd_cast_member(&c->cast, figure);
    if (!m) {
        return false;
    }
    out->role = m->role;
    out->variant = m->variant;
    out->wheelchair = m->wheelchair;
    out->state = sc_crowd_performance_state(s, figure);
    // Keep the miniature in the left palm while the right hand rises for a hot dog.
    out->holding = (out->state.pose == FC_POSE_SEATED || out->state.pose == FC_POSE_REQUEST) && sc_holds_collectible(s, figure);
    return true;
}

bool sc_spectator_frame(const sc_people *c, int figure, sc_frame *out) {
    const sc_cast_member *m = sc_crowd_cast_member(&c->cast, figure);
    if (figure < 0 || figure >= c->figure_count || !m) {
        return false;
    }
    *out = sc_person_frame_seated(&c->figures[figure], sc_cast_person(c->package, m->role, m->variant), c->head_height, 0);
    return true;
}

sc_v3f sc_collectible_target(const fc_figure_build *b) {
    float h = b->head, head_width = b->width * b->head;
    return V(-0.25f * b->shoulders * head_width, 0.2f * h + 0.55f * b->torso * h, -(0.35f * b->thigh * h + 0.55f * b->chest * h));
}

bool sc_spectator_depiction(const sc_people *c, int figure, const sc_person_key *key, sc_depiction *out) {
    const sc_cast_member *m = sc_crowd_cast_member(&c->cast, figure);
    sc_frame frame;
    if (!m || !sc_spectator_frame(c, figure, &frame)) {
        return false;
    }
    const sc_person *person = sc_cast_person(c->package, m->role, m->variant);
    fc_hand_targets targets;
    memset(&targets, 0, sizeof targets);
    if (key->state.pose == FC_POSE_PHONE) {
        sc_fan_pose posed = sc_fan_looking_down(sc_fan_pose_seated(&c->figures[figure]));
        sc_v3f phone, hand;
        sc_fan_phone_in_hand(&posed, &phone, &hand);
        if (!person->stacked) {
            // Field's wrists go either side of the hold so the palms take the phone's edges (chapter 23).
            float spread = SC_FIELD_PHONE_SPREAD * person->build.head;
            set_target(&targets, 1, local(&frame, sub(add(phone, mul(posed.side, spread)), V(0, 0.05f, 0))));
            set_target(&targets, 0, local(&frame, sub(sub(phone, mul(posed.side, spread)), V(0, 0.05f, 0))));
        } else {
            set_target(&targets, 1, local(&frame, hand));
            set_target(&targets, 0, local(&frame, sub(sub(phone, mul(posed.side, 0.06f)), V(0, 0.05f, 0))));
        }
    } else if (key->holding) {
        const fc_figure_build *b = &person->build;
        sc_v3f hold = sc_collectible_target(b);
        if (person->stacked) {
            // Shapes' block hands need more room below the pedestal. Hold it half a head
            // below the neck, leaving space beside the face for the miniature's glow.
            hold.x = -0.5f * b->width * b->head - 0.15f;
            hold.y = (b->torso - 0.30f) * b->head;
        } else if (c->package->constructed_props && b->torso * b->head < 0.40f) {
            // Allow 40 cm for the 34 cm miniature, palm offset and chin clearance.
            // A shorter torso carries the pedestal lower, in line with the left shoulder.
            hold.x = -0.5f * b->shoulders * b->width * b->head;
            hold.y = 0.5f * b->head;
        }
        set_target(&targets, 0, hold);
    }
    sc_depiction_seated(out, person, m->wheelchair, &key->state, c->head_height, &targets);
    return true;
}

sc_person_state sc_companion_state(const sc_companion *c) { return state_of(FC_POSE_SEATED, FC_SIGNAL_HAPPY, c->gaze[0], c->gaze[1]); }

void sc_companion_depiction(const sc_people *c, const sc_companion *companion, sc_depiction *out) {
    sc_person_state state = sc_companion_state(companion);
    sc_depiction_seated(out, sc_cast_person(c->package, companion->role, companion->variant), false, &state, c->head_height, NULL);
}

sc_frame sc_companion_frame(const sc_people *c, const sc_companion *companion) {
    return sc_person_frame_seated(&companion->seat, sc_cast_person(c->package, companion->role, companion->variant), c->head_height, companion->yaw);
}

int sc_people_occupied_seats(const sc_people *c, fc_seat *out, int cap) {
    int n = 0;
    for (int i = 0; i < c->figure_count; i++) {
        const sc_cast_member *m = sc_crowd_cast_member(&c->cast, i);
        sc_frame frame;
        if (!m || !sc_spectator_frame(c, i, &frame)) {
            continue;
        }
        const sc_person *person = sc_cast_person(c->package, m->role, m->variant);
        float contact = person->stacked ? sc_stacked_seat_height(&person->build, c->head_height) : fc_figure_seat_height(&person->build, c->head_height);
        if (out && n < cap) {
            fc_seat s = {frame.origin.x, frame.origin.y - contact, -frame.origin.z, 0, contact, m->wheelchair ? 2 : 1};
            out[n] = s;
        }
        n++;
    }
    for (int g = 0; g < c->venue.group_count; g++) {
        for (int k = 0; k < c->venue.groups[g].companion_count; k++) {
            const sc_companion *companion = &c->venue.groups[g].companions[k];
            sc_depiction d;
            sc_companion_depiction(c, companion, &d);
            sc_frame frame = sc_companion_frame(c, companion);
            float contact = d.skeleton.seatHeight;
            if (out && n < cap) {
                fc_seat s = {frame.origin.x, frame.origin.y - contact, -frame.origin.z, 0, contact, 1};
                out[n] = s;
            }
            n++;
        }
    }
    return n;
}

// MARK: The collectible and the phone

float sc_collectible_tilt(int t) {
    static const int ticks[4] = {0, 4, 10, 18};
    static const float degrees[4] = {0, 7, -3, 0};
    if (!(t > 0) || !(t < 18)) {
        return 0;
    }
    for (int k = 0; k < 3; k++) {
        if (ticks[k] <= t && t <= ticks[k + 1]) {
            float u = (float)(t - ticks[k]) / (float)(ticks[k + 1] - ticks[k]);
            u = u * u * (3 - 2 * u);
            return (degrees[k] + (degrees[k + 1] - degrees[k]) * u) * FPI / 180;
        }
    }
    return 0;
}

sc_v3f sc_collectible_base(const sc_anchors *a, const sc_frame *placed) { return sc_frame_point(placed, add(a->left_grip, V(0, 0.025f, 0))); }

bool sc_people_collectible(const sc_people *c, const sc_snapshot *s, bool reduced_motion, sc_collectible_shown *out) {
    const sc_incident *inc = sc_ride_crew_doll(s);
    sc_person_key key;
    sc_depiction person;
    sc_frame placed;
    if (!inc || !sc_holds_collectible(s, inc->figure) || !sc_spectator_key(c, s, inc->figure, &key) ||
        !sc_spectator_depiction(c, inc->figure, &key, &person) || !sc_spectator_frame(c, inc->figure, &placed)) {
        return false;
    }
    sc_anchors anchors;
    sc_depiction_anchors(&person, &anchors);
    out->body = placed;
    out->body.origin = sc_collectible_base(&anchors, &placed);
    // Without flashes, the collectible keeps a steady lit cue while the request is live (chapter 32).
    out->lit = s->ride.lit || (reduced_motion && sc_ride_live(s) != NULL);
    out->signal = key.state.signal;
    // The head, face, hair and cap turn together about the collar by the study's tilt from the hand lift.
    float pivot[3];
    sc_collectible_pivot(c->package->constructed_props, pivot);
    float tilt = reduced_motion ? 0 : sc_collectible_tilt(s->tick - inc->beep);
    out->head = sc_frame_turn(V(0, 0, 1), tilt);
    sc_v3f p = v3(pivot);
    out->head.origin = sub(p, sc_frame_point(&out->head, p));
    return true;
}

bool sc_people_phone(const sc_people *c, const sc_snapshot *s, sc_frame *out) {
    const sc_interlude_snapshot *i = &s->ride.interlude;
    if (!i->has_on || !sc_on_his_phone(s, i->on.fan) || i->on.fan < 0 || i->on.fan >= c->figure_count) {
        return false;
    }
    int fan = i->on.fan;
    sc_person_key key;
    sc_depiction d;
    sc_frame f;
    if (sc_spectator_key(c, s, fan, &key) && sc_spectator_depiction(c, fan, &key, &d) && sc_spectator_frame(c, fan, &f) && !d.person->stacked) {
        // Field's phone lies on the visitor's palms (chapter 23, L07).
        fc_part parts[SC_DEPICTION_PARTS];
        int n = sc_depiction_parts(&d, parts, SC_DEPICTION_PARTS, NULL);
        fc_placement hold;
        fc_figure_phone_hold(parts, n > 0 ? n : 0, &hold);
        out->origin = sc_frame_point(&f, v3(hold.centre));
        sc_frame axes = f;
        axes.origin = V(0, 0, 0);
        out->x = sc_frame_point(&axes, v3(hold.ax));
        out->y = sc_frame_point(&axes, v3(hold.ay));
        out->z = sc_frame_point(&axes, v3(hold.az));
        return true;
    }
    sc_fan_pose pose = sc_fan_looking_down(sc_fan_pose_seated(&c->figures[fan]));
    sc_v3f phone, hand;
    sc_fan_phone_in_hand(&pose, &phone, &hand);
    // simd_quatf(angle: -phoneTilt, axis: side) * simd_quatf(from: (0, 0, -1), to: forward): the forward turn about y,
    // then the tilt toward the face.
    float yaw = atan2f(-pose.forward.x, -pose.forward.z);
    sc_frame facing = sc_frame_turn(V(0, 1, 0), yaw);
    sc_frame tilt = sc_frame_turn(pose.side, -SC_PHONE_TILT);
    *out = sc_frame_compose(&tilt, &facing);
    out->origin = phone;
    return true;
}
