// The turf's wear in play (see stadium/wear.h): Ground, TurfWear and WheelTrack, ported line by line from
// Presentation/Wear.swift. The grid is an open-addressed hash table of cells and one of tiles; the Swift keeps both as
// dictionaries.

#include "stadium/wear.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"
#include "stadium/kart.h"
#include "stadium/variation.h"

// MARK: Ground

void sc_ground_field_centre(double *x, double *z) {
    sc_ground c = sc_field_centre();
    *x = sc_fixed_to_double(c.x);
    *z = sc_fixed_to_double(c.z);
}

double sc_ground_route_radius(void) {
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    return sc_fixed_to_double(p.ride.ring_radius);
}

double sc_ground_route_half(void) {
    sc_kart_parameters k;
    sc_kart_parameters_stadium(&k);
    return sc_fixed_to_double(k.road_half);
}

/// SceneMapping.mound's x and z (Model/Cameras.swift).
#define MOUND_X 0.0
#define MOUND_Z 18.44

sc_ground_kind sc_ground_at(double x, double z) {
    double cx, cz;
    sc_ground_field_centre(&cx, &cz);
    double dx = x - cx, dz = z - cz;
    double r = sqrt(dx * dx + dz * dz);
    if (!(r < SC_GROUND_FIELD_EDGE)) {
        return SC_GROUND_OUTSIDE;
    }
    // The route's rail edges and the foul lines are markings and stay clean.
    if (fabs(fabs(r - sc_ground_route_radius()) - sc_ground_route_half()) < SC_GROUND_RAIL_HALF_WIDTH) {
        return SC_GROUND_MARKING;
    }
    if (z >= 0 && fabs(fabs(x) - z) / sqrt(2.0) < 0.06) {
        return SC_GROUND_MARKING;
    }
    // Plate, bases and the mound sit on dirt; the infield grass inside the diamond is turf.
    static const double bases[4][2] = {{0.0, 0.0}, {19.4, 19.4}, {0.0, 38.8}, {-19.4, 19.4}};
    for (int i = 0; i < 4; i++) {
        if (fabs(x - bases[i][0]) < 0.35 && fabs(z - bases[i][1]) < 0.35) {
            return SC_GROUND_BASE;
        }
    }
    double mx = x - MOUND_X, mz = z - MOUND_Z;
    if (mx * mx + mz * mz < 2.7 * 2.7) {
        return SC_GROUND_DIRT;
    }
    double diamond = fabs(x) + fabs(z - 19.4);
    if (diamond <= 15 * sqrt(2.0) && diamond > 9 * sqrt(2.0)) {
        return SC_GROUND_DIRT;
    }
    return SC_GROUND_TURF;
}

// MARK: The tables

static uint32_t slot_of(int32_t x, int32_t z, int capacity) {
    uint64_t h = (uint64_t)(uint32_t)x * UINT64_C(0x9E3779B97F4A7C15) ^ (uint64_t)(uint32_t)z * UINT64_C(0xC2B2AE3D27D4EB4F);
    h ^= h >> 29;
    return (uint32_t)(h & (uint64_t)(capacity - 1));
}

static sc_turf_slot *find(const sc_turf_slot *slots, int capacity, int32_t x, int32_t z) {
    if (capacity == 0) {
        return NULL;
    }
    for (uint32_t i = slot_of(x, z, capacity);; i = (i + 1) & (uint32_t)(capacity - 1)) {
        const sc_turf_slot *s = &slots[i];
        if (!s->used) {
            return NULL;
        }
        if (s->x == x && s->z == z) {
            return (sc_turf_slot *)s;
        }
    }
}

/// The slot for (x, z), added (with value 0) when the table has none; the table grows to stay at most half full.
static sc_turf_slot *place(sc_turf_slot **slots, int *capacity, int *count, int32_t x, int32_t z) {
    sc_turf_slot *found = find(*slots, *capacity, x, z);
    if (found) {
        return found;
    }
    if (2 * (*count + 1) > *capacity) {
        int grown = *capacity ? 2 * *capacity : 1024;
        sc_turf_slot *next = calloc((size_t)grown, sizeof(sc_turf_slot));
        for (int i = 0; i < *capacity; i++) {
            const sc_turf_slot *s = &(*slots)[i];
            if (s->used) {
                uint32_t k = slot_of(s->x, s->z, grown);
                while (next[k].used) {
                    k = (k + 1) & (uint32_t)(grown - 1);
                }
                next[k] = *s;
            }
        }
        free(*slots);
        *slots = next;
        *capacity = grown;
    }
    uint32_t k = slot_of(x, z, *capacity);
    while ((*slots)[k].used) {
        k = (k + 1) & (uint32_t)(*capacity - 1);
    }
    (*slots)[k] = (sc_turf_slot){x, z, 0, true};
    *count += 1;
    return &(*slots)[k];
}

static int compare_slots(const void *a, const void *b) {
    const sc_turf_slot *p = a, *q = b;
    if (p->x != q->x) {
        return p->x < q->x ? -1 : 1;
    }
    return p->z < q->z ? -1 : p->z > q->z;
}

/// The used slots, sorted by x then z; free the result.
static sc_turf_slot *sorted(const sc_turf_slot *slots, int capacity, int count) {
    sc_turf_slot *out = malloc(sizeof(sc_turf_slot) * (size_t)(count > 0 ? count : 1));
    int n = 0;
    for (int i = 0; i < capacity; i++) {
        if (slots[i].used) {
            out[n++] = slots[i];
        }
    }
    qsort(out, (size_t)n, sizeof(sc_turf_slot), compare_slots);
    return out;
}

static bool tables_equal(const sc_turf_slot *a, int a_capacity, int a_count, const sc_turf_slot *b, int b_capacity, int b_count) {
    if (a_count != b_count) {
        return false;
    }
    for (int i = 0; i < a_capacity; i++) {
        if (a[i].used) {
            const sc_turf_slot *other = find(b, b_capacity, a[i].x, a[i].z);
            if (!other || other->value != a[i].value) {
                return false;
            }
        }
    }
    return true;
}

// MARK: TurfWear

void sc_turf_wear_init(sc_turf_wear *w) { memset(w, 0, sizeof *w); }

void sc_turf_wear_free(sc_turf_wear *w) {
    free(w->cells);
    free(w->tiles);
    memset(w, 0, sizeof *w);
}

void sc_turf_wear_copy(sc_turf_wear *out, const sc_turf_wear *from) {
    *out = *from;
    out->cells = calloc((size_t)(from->capacity > 0 ? from->capacity : 1), sizeof(sc_turf_slot));
    out->tiles = calloc((size_t)(from->tile_capacity > 0 ? from->tile_capacity : 1), sizeof(sc_turf_slot));
    if (from->capacity > 0) {
        memcpy(out->cells, from->cells, sizeof(sc_turf_slot) * (size_t)from->capacity);
    }
    if (from->tile_capacity > 0) {
        memcpy(out->tiles, from->tiles, sizeof(sc_turf_slot) * (size_t)from->tile_capacity);
    }
}

bool sc_turf_wear_equal(const sc_turf_wear *a, const sc_turf_wear *b) {
    return a->dropped == b->dropped && tables_equal(a->cells, a->capacity, a->count, b->cells, b->capacity, b->count) &&
           tables_equal(a->tiles, a->tile_capacity, a->tile_count, b->tiles, b->tile_capacity, b->tile_count);
}

sc_turf_cell sc_turf_cell_at(double x, double z) { return (sc_turf_cell){(int32_t)floor(x / SC_TURF_CELL), (int32_t)floor(z / SC_TURF_CELL)}; }

sc_turf_cell sc_turf_tile_of(sc_turf_cell c) {
    return (sc_turf_cell){(int32_t)floor((double)c.x / (double)SC_TURF_TILE), (int32_t)floor((double)c.z / (double)SC_TURF_TILE)};
}

void sc_turf_centre(sc_turf_cell c, double *x, double *z) {
    *x = ((double)c.x + 0.5) * SC_TURF_CELL;
    *z = ((double)c.z + 0.5) * SC_TURF_CELL;
}

int sc_turf_stage(uint8_t level) {
    if (level == 0) {
        return 0;
    }
    return level <= 80 ? 1 : level <= 180 ? 2 : 3;
}

void sc_turf_paint(int stage, const double worn[3], double out[3]) {
    // Scuffs darken the turf, worn patches take the package's wear colour, and the backing shows through last.
    static const double scuff[3] = {0.2, 0.42, 0.18}, backing[3] = {0.16, 0.15, 0.14};
    const double *from = stage == 1 ? scuff : stage == 3 ? backing : worn;
    for (int i = 0; i < 3; i++) {
        out[i] = from[i];
    }
}

bool sc_turf_has(const sc_turf_wear *w, sc_turf_cell c) { return find(w->cells, w->capacity, c.x, c.z) != NULL; }

uint8_t sc_turf_level_of(const sc_turf_wear *w, sc_turf_cell c) {
    const sc_turf_slot *s = find(w->cells, w->capacity, c.x, c.z);
    return s ? (uint8_t)s->value : 0;
}

uint8_t sc_turf_level_at(const sc_turf_wear *w, double x, double z) { return sc_turf_level_of(w, sc_turf_cell_at(x, z)); }

uint8_t sc_turf_lookup(const void *grid, int32_t x, int32_t z) { return sc_turf_level_of((const sc_turf_wear *)grid, (sc_turf_cell){x, z}); }

int sc_turf_version_of(const sc_turf_wear *w, sc_turf_cell tile) {
    const sc_turf_slot *s = find(w->tiles, w->tile_capacity, tile.x, tile.z);
    return s ? s->value : 0;
}

void sc_turf_add(sc_turf_wear *w, sc_turf_cell c, uint8_t amount) {
    double x, z;
    sc_turf_centre(c, &x, &z);
    if (sc_ground_at(x, z) != SC_GROUND_TURF) {
        return;
    }
    sc_turf_slot *s = find(w->cells, w->capacity, c.x, c.z);
    int old = s ? s->value : 0;
    if (!(old < 255)) {
        return;
    }
    if (old == 0 && w->count >= SC_TURF_MAXIMUM_CELLS) {
        w->dropped += 1;
        return;
    }
    if (!s) {
        s = place(&w->cells, &w->capacity, &w->count, c.x, c.z);
    }
    int raised = old + (int)amount;
    s->value = raised < 255 ? raised : 255;
    sc_turf_slot *t = place(&w->tiles, &w->tile_capacity, &w->tile_count, sc_turf_tile_of(c).x, sc_turf_tile_of(c).z);
    t->value += 1;
}

void sc_turf_stamp(sc_turf_wear *w, double x, double z, double radius, uint8_t amount) {
    sc_turf_cell lo = sc_turf_cell_at(x - radius, z - radius), hi = sc_turf_cell_at(x + radius, z + radius);
    for (int32_t ix = lo.x; ix <= hi.x; ix++) {
        for (int32_t iz = lo.z; iz <= hi.z; iz++) {
            sc_turf_cell c = {ix, iz};
            double cx, cz;
            sc_turf_centre(c, &cx, &cz);
            if (!((cx - x) * (cx - x) + (cz - z) * (cz - z) <= radius * radius)) {
                continue;
            }
            sc_turf_add(w, c, amount);
        }
    }
}

void sc_turf_wear_initial(sc_turf_wear *w, int64_t seed) {
    sc_turf_wear_init(w);
    static const char *const role = "effect.wear";
    double cx, cz;
    sc_ground_field_centre(&cx, &cz);
    double route_radius = sc_ground_route_radius(), route_half = sc_ground_route_half();
    for (int n = 0; n < 28; n++) {
        double angle = 2 * M_PI * sc_variation_unit(seed, role, n, "arc");
        double across = (sc_variation_unit(seed, role, n, "across") * 2 - 1) * (route_half - 0.8);
        double radius = 0.35 + 0.9 * sc_variation_unit(seed, role, n, "size");
        int deep = sc_variation_pick(4, seed, role, n, "depth");
        double r = route_radius + across;
        double x = cx + r * sin(angle), z = cz + r * cos(angle);
        sc_turf_stamp(w, x, z, radius, deep == 0 ? 220 : (uint8_t)(30 + 40 * deep));
    }
}

int sc_turf_levels(const sc_turf_wear *w, const sc_turf_cell *tile, sc_turf_level *out, int cap) {
    sc_turf_slot *all = sorted(w->cells, w->capacity, w->count);
    int n = 0;
    for (int i = 0; i < w->count; i++) {
        if (tile) {
            sc_turf_cell t = sc_turf_tile_of((sc_turf_cell){all[i].x, all[i].z});
            if (t.x != tile->x || t.z != tile->z) {
                continue;
            }
        }
        if (n < cap) {
            out[n] = (sc_turf_level){all[i].x, all[i].z, (uint8_t)all[i].value};
        }
        n++;
    }
    free(all);
    return n;
}

int sc_turf_versions(const sc_turf_wear *w, sc_turf_version *out, int cap) {
    sc_turf_slot *all = sorted(w->tiles, w->tile_capacity, w->tile_count);
    for (int i = 0; i < w->tile_count && i < cap; i++) {
        out[i] = (sc_turf_version){all[i].x, all[i].z, all[i].value};
    }
    free(all);
    return w->tile_count;
}

// MARK: WheelTrack

static bool wheel_is_left(int wheel) { return wheel == SC_WHEEL_REAR_LEFT || wheel == SC_WHEEL_FRONT_LEFT; }
static bool wheel_is_rear(int wheel) { return wheel == SC_WHEEL_REAR_LEFT || wheel == SC_WHEEL_REAR_RIGHT; }

void sc_wheel_contact(const sc_car *car, int wheel, const sc_bullpen_cart_parameters *h, double *x, double *z) {
    sc_vec3 p = sc_kart_point(car, wheel_is_left(wheel) ? -h->wheel_side : h->wheel_side, wheel_is_rear(wheel) ? -h->wheel_back : h->wheel_front, 0);
    *x = sc_fixed_to_double(p.x);
    *z = sc_fixed_to_double(p.z);
}

void sc_wheel_track_step(sc_wheel_track *t, const sc_snapshot *s, const sc_stadium_parameters *p, sc_turf_wear *wear) {
    const sc_bullpen_cart_parameters *h = &p->ride.bullpen_cart;
    sc_vec3 forward = sc_forward(s->car.heading);
    double hx = sc_fixed_to_double(forward.x), hz = sc_fixed_to_double(forward.z);
    double radius = dmax(0.05, sc_fixed_to_double(h->wheel_radius));
    for (int k = 0; k < 4; k++) {
        double x, z;
        sc_wheel_contact(&s->car, k, h, &x, &z);
        if (t->has_previous[k]) {
            double mx = x - t->previous_x[k], mz = z - t->previous_z[k];
            double distance = sqrt(mx * mx + mz * mz);
            if (distance < SC_TURF_RELOCATION) {
                double signed_travel = mx * hx + mz * hz;
                t->roll[k] -= (float)(signed_travel / radius);
                t->roll[k] = fmodf(t->roll[k], 2 * FPI);
            }
        }
        t->has_previous[k] = true;
        t->previous_x[k] = x;
        t->previous_z[k] = z;
        bool grounded = s->ride.hops[k] <= 0;
        if (!grounded || !t->has_last[k]) {
            t->has_last[k] = grounded;
            t->last_x[k] = grounded ? x : 0;
            t->last_z[k] = grounded ? z : 0;
            t->pending[k] = 0;
            continue;
        }
        double fx = t->last_x[k], fz = t->last_z[k];
        double ddx = x - fx, ddz = z - fz;
        double distance = sqrt(ddx * ddx + ddz * ddz);
        if (distance >= SC_TURF_RELOCATION) {
            t->last_x[k] = x;
            t->last_z[k] = z;
            t->pending[k] = 0;
            continue;
        }
        // Footprints fall every sample spacing along the path, whatever the step length.
        double travelled = t->pending[k] + distance;
        double along = SC_TURF_SAMPLE_SPACING - t->pending[k];
        while (travelled >= SC_TURF_SAMPLE_SPACING && distance > 0) {
            double u = along / distance;
            double ax = fx + ddx * u, az = fz + ddz * u;
            sc_turf_stamp(wear, ax, az, SC_TURF_FOOTPRINT, SC_TURF_PER_STAMP);
            travelled -= SC_TURF_SAMPLE_SPACING;
            along += SC_TURF_SAMPLE_SPACING;
        }
        t->pending[k] = travelled;
        t->last_x[k] = x;
        t->last_z[k] = z;
    }
}

bool sc_wheel_track_equal(const sc_wheel_track *a, const sc_wheel_track *b) {
    for (int k = 0; k < 4; k++) {
        if (a->has_last[k] != b->has_last[k] || (a->has_last[k] && (a->last_x[k] != b->last_x[k] || a->last_z[k] != b->last_z[k])) ||
            a->pending[k] != b->pending[k] || a->roll[k] != b->roll[k] || a->has_previous[k] != b->has_previous[k] ||
            (a->has_previous[k] && (a->previous_x[k] != b->previous_x[k] || a->previous_z[k] != b->previous_z[k]))) {
            return false;
        }
    }
    return true;
}
