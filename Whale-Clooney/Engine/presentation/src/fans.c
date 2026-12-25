// The fans' thoughts, deliveries and marks in the world (see stadium/fans.h), ported from Figures/FigureAnchors.swift,
// Figures/DeliveryArt.swift, Figures/FieldFigures.swift's delivery calls, Model/Portraits.swift's billboard and
// Views/PeopleScene.swift's mirrors, in Float and in the Swift's order of operations.

#include "stadium/fans.h"

#include <math.h>
#include <string.h>

#include "internal.h"
#include "stadium/field_cast.h"
#include "stadium/shirt.h"

static sc_v3f neg(sc_v3f v) { return V(-v.x, -v.y, -v.z); }
static sc_v3f v3(const float p[3]) { return V(p[0], p[1], p[2]); }
static void put3(float out[3], sc_v3f v) { out[0] = v.x, out[1] = v.y, out[2] = v.z; }
static float flength(sc_v3f v) { return sqrtf(dot(v, v)); }

/// FigureRig.unit: the unit vector, or straight up for a vanishing one.
static sc_v3f unit(sc_v3f v) {
    float n = flength(v);
    return n > 1e-6f ? divs(v, n) : V(0, 1, 0);
}

static sc_frame placement(sc_v3f centre, sc_v3f ax, sc_v3f ay, sc_v3f az) {
    sc_frame f = {centre, ax, ay, az};
    return f;
}

static sc_frame from_fc(const fc_placement *p) { return placement(v3(p->centre), v3(p->ax), v3(p->ay), v3(p->az)); }

static fc_placement to_fc(const sc_frame *f) {
    fc_placement p;
    put3(p.centre, f->origin), put3(p.ax, f->x), put3(p.ay, f->y), put3(p.az, f->z);
    return p;
}

/// FigurePart.point: centre + ax * x + ay * y + az * z.
static sc_v3f part_point(const fc_part *p, sc_v3f local) {
    return add(add(add(v3(p->centre), mul(v3(p->ax), local.x)), mul(v3(p->ay), local.y)), mul(v3(p->az), local.z));
}

// MARK: FigureAnchoring

sc_frame sc_figure_slot(int index, const sc_depiction *d) {
    const fc_figure_build *b = &d->person->build;
    const fc_skeleton *s = &d->skeleton;
    // Field's slots come from the library, each at its own angle (chapter 27).
    if (!d->person->stacked) {
        fc_placement out;
        fc_figure_slot(index, b, s, &out);
        return from_fc(&out);
    }
    float h = b->head, w = b->width * b->head, depth = b->depth * b->head;
    sc_v3f hx = V(1, 0, 0), hy = V(0, cosf(s->nod), -sinf(s->nod)), hz = V(0, sinf(s->nod), cosf(s->nod));
    sc_v3f across = V(1, 0, 0), up = V(0, 1, 0), back = V(0, 0, 1);
    sc_v3f lap = add(divs(add(add(add(v3(s->knees[0]), v3(s->knees[1])), v3(s->hips[0])), v3(s->hips[1])), 4), mul(up, b->limb * h * 1.4f));
    sc_v3f chest = sub(add(v3(s->hip), mul(sub(v3(s->neck), v3(s->hip)), 0.62f)), mul(back, b->chest * h * 0.62f));
#define ON_HEAD(X, Y, Z) add(add(add(v3(s->head), mul(hx, (X))), mul(hy, (Y))), mul(hz, (Z)))
    const sc_v3f spots[16] = {
        sub(lap, mul(across, b->hips * w * 0.3f)),
        add(lap, mul(across, b->hips * w * 0.3f)),
        add(chest, mul(up, 0.05f * h)),
        sub(lap, mul(back, b->thigh * h * 0.25f)),
        add(v3(s->shoulders[0]), mul(up, b->limb * h * 1.2f)),
        add(v3(s->shoulders[1]), mul(up, b->limb * h * 1.2f)),
        add(sub(chest, mul(across, w * 0.32f)), mul(up, 0.25f * h)),
        add(add(chest, mul(across, w * 0.32f)), mul(up, 0.25f * h)),
        ON_HEAD(-w * 0.22f, h * 0.56f, 0),
        ON_HEAD(w * 0.22f, h * 0.56f, 0),
        ON_HEAD(-w * 0.62f, h * 0.05f, 0),
        ON_HEAD(w * 0.62f, h * 0.05f, 0),
        ON_HEAD(0, h * 0.12f, -depth * 0.62f),
        ON_HEAD(0, -h * 0.2f, -depth * 0.6f),
        ON_HEAD(0, h * 0.72f, -depth * 0.1f),
        ON_HEAD(0, h * 0.62f, depth * 0.3f),
    };
#undef ON_HEAD
    int i = index < 0 ? 0 : index > 15 ? 15 : index;
    bool sideways = i == 10 || i == 11;
    // The same turns as Field, so arrivals lie at varied angles in both packages (chapter 27).
    float turn = fc_figure_slot_turn(i) * FPI / 180;
    sc_v3f ax = sideways ? up : V(cosf(turn), 0, sinf(turn));
    sc_v3f ay = sideways ? neg(across) : up;
    return placement(spots[i], ax, ay, cross(ax, ay));
}

/// FigureAnchoring.support: how far a part reaches from its centre along a unit direction.
static float support(const fc_part *p, sc_v3f d) {
    float a = p->radii[0] * dot(v3(p->ax), d), b = p->radii[1] * dot(v3(p->ay), d), c = p->radii[2] * dot(v3(p->az), d);
    return p->shape == 1 ? fabsf(a) + fabsf(b) + fabsf(c) : sqrtf(a * a + b * b + c * c);
}

sc_frame sc_figure_grip(const sc_depiction *d, const fc_part *parts, int count) {
    const fc_skeleton *s = &d->skeleton;
    const fc_part *hand = NULL;
    for (int i = 0; i < count && !hand; i++) {
        hand = strcmp(parts[i].name, "hand") == 0 ? &parts[i] : NULL;
    }
    sc_v3f centre = hand ? part_point(hand, V(0, 0.4f * hand->radii[1], 0)) : v3(s->hands[0]);
    sc_v3f f[3];
    sc_figure_along(v3(s->elbows[0]), v3(s->hands[0]), f);
    if (!d->person->stacked && hand) {
        sc_v3f dir = dot(f[2], V(0, 0.6f, -1)) >= 0 ? f[2] : neg(f[2]);
        centre = add(centre, mul(dir, support(hand, dir) + FC_GRIP_LIFT));
    }
    return placement(centre, f[0], f[1], f[2]);
}

void sc_figure_surface(const fc_part *part, sc_v3f dir, sc_v3f *point, sc_v3f *normal) {
    sc_v3f n = V(dot(dir, v3(part->ax)), dot(dir, v3(part->ay)), dot(dir, v3(part->az)));
    sc_v3f r = v3(part->radii);
    if (part->shape != 1) {
        sc_v3f scaled = V(r.x * r.x * n.x, r.y * r.y * n.y, r.z * r.z * n.z);
        float k = sqrtf(r.x * r.x * n.x * n.x + r.y * r.y * n.y * n.y + r.z * r.z * n.z * n.z);
        sc_v3f local = divs(scaled, fmax_s(k, 1e-6f));
        *point = part_point(part, local);
        *normal = unit(dir);
        return;
    }
    sc_v3f a = V(fabsf(n.x), fabsf(n.y), fabsf(n.z));
    sc_v3f local = V(n.x * r.x * 0.5f, n.y * r.y * 0.5f, n.z * r.z * 0.5f);
    if (a.x >= a.y && a.x >= a.z) {
        local.x = n.x < 0 ? -r.x : r.x;
        *normal = mul(v3(part->ax), n.x < 0 ? -1.0f : 1.0f);
    } else if (a.y >= a.z) {
        local.y = n.y < 0 ? -r.y : r.y;
        *normal = mul(v3(part->ay), n.y < 0 ? -1.0f : 1.0f);
    } else {
        local.z = n.z < 0 ? -r.z : r.z;
        *normal = mul(v3(part->az), n.z < 0 ? -1.0f : 1.0f);
    }
    *point = part_point(part, local);
}

/// FigureAnchoring.facing: a placement on a surface, its x turned by the mark's angle about the outward normal.
static sc_frame facing(sc_v3f p, sc_v3f n, float angle) {
    sc_v3f ref = fabsf(n.y) < 0.9f ? V(0, 1, 0) : V(1, 0, 0);
    sc_v3f t0 = unit(cross(ref, n));
    sc_v3f t1 = cross(n, t0);
    sc_v3f ax = add(mul(t0, cosf(angle)), mul(t1, sinf(angle)));
    sc_v3f ay = cross(n, ax);
    return placement(p, ax, ay, n);
}

bool sc_figure_mark(const sc_mark *m, const sc_depiction *d, const fc_part *parts, int count, sc_frame *out) {
    if (sc_mark_on_face(m->region)) {
        float side = m->region == SC_MARK_LEFT_CHEEK ? -1.0f : 1.0f;
        float u = side * (0.56f + 0.08f * m->u), v = -0.22f + 0.12f * m->v;
        sc_v3f p = sc_depiction_face_point(d, u, v, 0.003f);
        sc_v3f q = sc_depiction_face_point(d, u, v, 0.02f);
        *out = facing(p, unit(sub(q, p)), m->angle);
        return true;
    }
    // Each region names a receiving part and the outward direction, in figure-local space, it faces.
    const char *name;
    int index = 0;
    sc_v3f outward;
    switch (m->region) {
    case SC_MARK_CHEST_LEFT: name = "chest", outward = V(-0.38f, 0.12f, -1); break;
    case SC_MARK_CHEST_RIGHT: name = "chest", outward = V(0.38f, 0.12f, -1); break;
    case SC_MARK_BELLY: name = "belly", outward = V(0, -0.1f, -1); break;
    case SC_MARK_LEFT_SHOULDER: name = "upper-arm", outward = V(-0.35f, 1, -0.45f); break;
    case SC_MARK_RIGHT_SHOULDER: name = "upper-arm", outward = V(0.35f, 1, -0.45f), index = 1; break;
    case SC_MARK_LEFT_SLEEVE: name = "upper-arm", outward = V(-1, 0.1f, -0.6f); break;
    case SC_MARK_RIGHT_SLEEVE: name = "upper-arm", outward = V(1, 0.1f, -0.6f), index = 1; break;
    case SC_MARK_LAP_LEFT: name = "thigh", outward = V(-0.1f, 1, -0.3f); break;
    case SC_MARK_LAP_RIGHT: name = "thigh", outward = V(0.1f, 1, -0.3f), index = 1; break;
    default: return false;
    }
    // Vary the spot within the region without turning it away from view.
    outward = unit(outward);
    sc_v3f t0 = unit(add(cross(V(0, 1, 0), outward), V(0.0001f, 0, 0)));
    sc_v3f t1 = cross(outward, t0);
    sc_v3f jitter = add(mul(t0, 0.22f * m->u), mul(t1, 0.22f * m->v));
    sc_v3f dir = unit(add(outward, jitter));
    const fc_part *candidates[16];
    int n = 0;
    for (int i = 0; i < count && n < 16; i++) {
        if (strcmp(parts[i].name, name) == 0) {
            candidates[n++] = &parts[i];
        }
    }
    bool bands = n == 0;
    for (int i = 0; bands && i < count && n < 16; i++) {
        if (strcmp(parts[i].name, "band") == 0) {
            candidates[n++] = &parts[i];
        }
    }
    if (n == 0) {
        return false;
    }
    // Stacked torsos: the upper band for the chest, the lower for the belly.
    const fc_part *part = bands ? (m->region == SC_MARK_BELLY ? candidates[0] : candidates[n - 1]) : candidates[index < n - 1 ? index : n - 1];
    sc_v3f point, normal;
    sc_figure_surface(part, dir, &point, &normal);
    *out = facing(add(point, mul(normal, 0.004f)), normal, m->angle);
    return true;
}

// MARK: DeliveryArt

sc_frame sc_delivery_travel(sc_v3f a, sc_v3f b, int wave, int position, float k) {
    sc_v3f delta = sub(b, a);
    float distance = fmax_s(0.001f, flength(delta));
    sc_v3f forward = divs(delta, distance);
    sc_v3f ref = fabsf(forward.y) < 0.95f ? V(0, 1, 0) : V(1, 0, 0);
    sc_v3f side = unit(cross(ref, forward));
    sc_v3f lift = cross(forward, side);
    float angle = (float)position * FPI / 2 + (float)wave * FPI / 4;
    sc_v3f radial = mul(add(mul(side, cosf(angle)), mul(lift, sinf(angle))), SC_DELIVERY_SPREAD);
    sc_v3f arc = V(0, 2.5f * k * (1 - k), 0);
    sc_v3f centre = add(add(add(a, mul(delta, k)), arc), mul(radial, sinf(FPI * k)));
    sc_v3f tangent = add(add(delta, V(0, 2.5f * (1 - 2 * k), 0)), mul(radial, FPI * cosf(FPI * k)));
    sc_v3f along = unit(tangent);
    sc_v3f across = unit(add(cross(V(0, 1, 0), along), V(0, 0.001f, 0)));
    sc_v3f up = cross(along, across);
    return placement(centre, along, up, cross(along, up));
}

/// DeliveryArt.world: a figure-space placement in the scene.
static sc_frame world(const sc_frame *p, const sc_frame *f) {
    sc_frame axes = *f;
    axes.origin = V(0, 0, 0);
    return placement(sc_frame_point(f, p->origin), sc_frame_point(&axes, p->x), sc_frame_point(&axes, p->y), sc_frame_point(&axes, p->z));
}

sc_frame sc_delivery_rest(sc_v3f from, const sc_frame *resting, int wave, int position) {
    float start[3];
    put3(start, from);
    fc_placement p = to_fc(resting), out;
    fc_delivery_rest(start, &p, wave, position, &out);
    return from_fc(&out);
}

static sc_v3f wave_origin(const sc_delivery *d, int wave) {
    return (unsigned)wave < SC_DELIVERY_WAVES && (d->launched & (1u << wave)) ? d->launch[wave] : d->from;
}

static sc_frame rest_from(const sc_delivery *d, const sc_frame *place, int wave, int position) {
    return sc_delivery_rest(wave_origin(d, wave), place, wave, position);
}

/// DeliveryArt.slot: a slot on the recipient, end for end as the piece arrived.
static sc_frame slot(const sc_delivery *d, const sc_piece_id *piece, int index, const sc_depiction *r, const sc_frame *f) {
    sc_frame local = sc_figure_slot(index, r);
    sc_frame place = world(&local, f);
    return sc_delivery_hot_dogs(d) ? rest_from(d, &place, piece->wave, piece->position) : place;
}

/// DeliveryArt.grip: the receiving hand's grip, end for end as the piece arrived.
static sc_frame grip(const sc_delivery *d, const sc_piece_id *piece, const sc_depiction *r, const sc_frame *f) {
    fc_part parts[SC_DEPICTION_PARTS];
    int n = sc_depiction_parts(r, parts, SC_DEPICTION_PARTS, NULL);
    sc_frame local = sc_figure_grip(r, parts, n > 0 ? n : 0);
    sc_frame place = world(&local, f);
    return rest_from(d, &place, piece->wave, piece->position);
}

/// DeliveryArt.rest: the slot, or the receiving hand for the grip piece while the recipient is catching, so the piece
/// that lands at 30 arrives in the palm rather than jumping there.
static sc_frame rest(const sc_delivery *d, const sc_piece_id *piece, const sc_depiction *r, const sc_frame *f) {
    if (piece->wave == 0 && piece->position == d->grip_position && r->state.pose == FC_POSE_RECEIVING) {
        return grip(d, piece, r, f);
    }
    return slot(d, piece, sc_piece_index(piece), r, f);
}

sc_frame sc_delivery_settle(const sc_frame *flight, const sc_frame *resting, float k) {
    fc_placement a = to_fc(flight), b = to_fc(resting), out;
    fc_delivery_settle(&a, &b, k, &out);
    return from_fc(&out);
}

int sc_delivery_placements(const sc_delivery *d, const sc_piece_view *pieces, int count, const sc_depiction *recipient,
                           const sc_frame *frame, bool reduced_motion, sc_piece_placement *out, int cap) {
    int n = 0;
    bool hot_dogs = sc_delivery_hot_dogs(d);
    for (int i = 0; i < count && n < cap; i++) {
        const sc_piece_view *piece = &pieces[i];
        sc_frame place;
        switch (piece->kind) {
        case SC_PIECE_TRAVELLING: {
            sc_v3f from = wave_origin(d, piece->id.wave);
            if (!recipient || !frame) {
                place = sc_delivery_travel(from, d->away, piece->id.wave, piece->id.position, piece->progress);
                break;
            }
            sc_frame resting = hot_dogs ? rest(d, &piece->id, recipient, frame) : slot(d, &piece->id, sc_piece_index(&piece->id), recipient, frame);
            sc_frame path = sc_delivery_travel(from, resting.origin, piece->id.wave, piece->id.position, piece->progress);
            // Over the last quarter of flight each hot dog turns into its resting frame, so nothing rolls on arrival
            // (chapter 27); the standalone items keep their 20-tick path unchanged.
            place = hot_dogs ? sc_delivery_settle(&path, &resting, piece->progress) : path;
            break;
        }
        case SC_PIECE_ATTACHED:
            if (!recipient || !frame) {
                continue;
            }
            place = slot(d, &piece->id, piece->slot, recipient, frame);
            break;
        case SC_PIECE_HELD:
            if (!recipient || !frame) {
                continue;
            }
            place = grip(d, &piece->id, recipient, frame);
            break;
        case SC_PIECE_FALLING: {
            if (!recipient || !frame) {
                continue;
            }
            place = slot(d, &piece->id, piece->slot, recipient, frame);
            float t = piece->progress * (float)(SC_DELIVERY_CLEANUP_AGE - SC_DELIVERY_MARK_AGE) / 60;
            place.origin.y -= fmin_s(1.6f, 0.5f * SC_DELIVERY_GRAVITY * t * t);
            float spin = reduced_motion ? 0 : piece->progress * FPI * 0.8f;
            sc_v3f ax = add(mul(place.x, cosf(spin)), mul(place.y, sinf(spin)));
            sc_v3f ay = sub(mul(place.y, cosf(spin)), mul(place.x, sinf(spin)));
            place.x = ax;
            place.y = ay;
            break;
        }
        default:
            continue;
        }
        out[n].id = piece->id;
        out[n].item = d->item;
        out[n].frame = place;
        n++;
    }
    return n;
}

int sc_people_delivery(const sc_people *c, const sc_presenter *pr, const sc_snapshot *s, const sc_delivery *d, bool reduced_motion,
                       sc_piece_placement *out, int cap) {
    sc_piece_view views[SC_DELIVERY_PIECES];
    int count = sc_presenter_pieces(pr, d, views);
    sc_depiction recipient;
    sc_frame frame;
    sc_person_key key;
    bool known = d->recipient >= 0 && sc_spectator_key(c, s, d->recipient, &key) && sc_spectator_depiction(c, d->recipient, &key, &recipient) &&
                 sc_spectator_frame(c, d->recipient, &frame);
    // Shapes uses the original logical muzzle. Field uses the actual tip for each wave, in the world and on the board.
    sc_delivery plain;
    if (!c->package->constructed_ride) {
        plain = *d;
        plain.launched = 0;
        d = &plain;
    }
    return sc_delivery_placements(d, views, count, known ? &recipient : NULL, known ? &frame : NULL, reduced_motion, out, cap);
}

int sc_people_deliveries(const sc_people *c, const sc_presenter *pr, const sc_snapshot *s, bool reduced_motion, sc_piece_placement *out,
                         int cap) {
    int used = 0;
    for (int i = 0; i < pr->delivery_count && used < cap; i++) {
        used += sc_people_delivery(c, pr, s, &pr->deliveries[i], reduced_motion, out + used, cap - used);
    }
    return used;
}

// MARK: Marks

int sc_people_mark_polygons(const sc_people *c, const sc_presenter *pr, int figure, const sc_person_key *key, sc_mark_polygon *out, int cap) {
    sc_mark marks[SC_RESIDUE_MAX_MARKS];
    int count = sc_residue_marks(&pr->residue, figure, marks);
    sc_depiction d;
    if (count == 0 || !sc_spectator_depiction(c, figure, key, &d)) {
        return 0;
    }
    const sc_mark_style *style = &c->package->marks;
    sc_mark drawn[SC_PEOPLE_MARKS];
    int n = sc_mark_arranged(style, marks, count, drawn, SC_PEOPLE_MARKS);
    fc_part parts[SC_DEPICTION_PARTS];
    int part_count = sc_depiction_parts(&d, parts, SC_DEPICTION_PARTS, NULL);
    int written = 0;
    for (int i = 0; i < n && written < cap; i++) {
        sc_frame place;
        if (!sc_figure_mark(&drawn[i], &d, parts, part_count > 0 ? part_count : 0, &place)) {
            continue;
        }
        sc_v2f outline[SC_MARK_OUTLINE];
        int k = sc_mark_outline(style, &drawn[i], outline);
        sc_mark_polygon *p = &out[written++];
        p->region = drawn[i].region;
        p->count = k;
        for (int j = 0; j < k; j++) {
            p->points[j] = add(add(place.origin, mul(place.x, outline[j].x)), mul(place.y, outline[j].y));
        }
        p->normal = place.z;
        p->condiment = drawn[i].condiment;
    }
    return written;
}

sc_v3f sc_drape_mark(const sc_depiction *d, int region, sc_v3f *points, int count, sc_v3f *normal, bool coarse) {
    sc_v3f centre = V(0, 0, 0);
    if (count <= 0) {
        return centre;
    }
    for (int k = 0; k < count; k++) {
        centre = add(centre, points[k]);
    }
    centre = divs(centre, (float)count);
    if (d->person->stacked || (region != SC_MARK_CHEST_LEFT && region != SC_MARK_CHEST_RIGHT && region != SC_MARK_BELLY)) {
        return centre;
    }
    sc_shirt shirt = sc_shirt_make(&d->person->build, coarse);
    sc_v3f hip = v3(d->skeleton.hip), axes[3];
    sc_figure_along(hip, v3(d->skeleton.neck), axes);
    // Fit the fan centre separately so a wide streak's middle stays above the curved fabric.
    // Pull any tip outside the silhouette back toward the centre of the mark.
    sc_v3f mid = sub(centre, hip);
    for (int k = -1; k < count; k++) {
        sc_v3f q = k < 0 ? mid : sub(points[k], hip);
        float x = dot(q, axes[0]), y = dot(q, axes[1]), z, n[3];
        if (!sc_shirt_surface(&shirt, x, y, false, &z, n)) {
            if (k < 0) {
                return centre;
            }
            float lo = 0, hi = 1;
            for (int step = 0; step < 7; step++) {
                float t = (lo + hi) * 0.5f;
                sc_v3f p = add(mid, mul(sub(q, mid), t));
                if (sc_shirt_surface(&shirt, dot(p, axes[0]), dot(p, axes[1]), false, &z, n)) {
                    lo = t;
                } else {
                    hi = t;
                }
            }
            q = add(mid, mul(sub(q, mid), lo));
            sc_shirt_surface(&shirt, dot(q, axes[0]), dot(q, axes[1]), false, &z, n);
        }
        sc_v3f fitted = add(hip, add(q, mul(axes[2], z - 0.004f - dot(q, axes[2]))));
        if (k < 0) {
            centre = fitted;
            if (normal) {
                *normal = add(add(mul(axes[0], n[0]), mul(axes[1], n[1])), mul(axes[2], n[2]));
            }
        } else {
            points[k] = fitted;
        }
    }
    return centre;
}

// MARK: The thought cloud

bool sc_people_thought(const sc_people *c, const sc_snapshot *s, sc_thought_shown *out) {
    const sc_incident *inc = sc_ride_crew_doll(s);
    sc_thought_frame frame;
    sc_person_key key;
    sc_depiction d;
    sc_frame placed;
    if (!inc || !sc_incident_thought(inc, s->tick, &frame) || !sc_spectator_key(c, s, inc->figure, &key) ||
        !sc_spectator_depiction(c, inc->figure, &key, &d) || !sc_spectator_frame(c, inc->figure, &placed)) {
        return false;
    }
    sc_anchors a;
    sc_depiction_anchors(&d, &a);
    out->figure = inc->figure;
    out->key = sc_thought_key_of(&frame);
    out->anchor = sc_frame_point(&placed, a.thought);
    return true;
}

void sc_ride_billboard(sc_v3f anchor, sc_v3f eye, sc_v3f *right, sc_v3f *up) {
    sc_v3f toward = normalize(sub(eye, anchor));
    *right = normalize(cross(V(0, 1, 0), toward));
    *up = cross(toward, *right);
}
