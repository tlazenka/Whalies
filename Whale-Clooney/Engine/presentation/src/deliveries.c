// The deliveries, the residue and the presenter (see stadium/deliveries.h), ported from Presentation/Presenter.swift,
// Deliveries.swift and Residue.swift, and the last flight's age from Model/CannonArtwork.swift.

#include "stadium/deliveries.h"

#include <stdlib.h>
#include <string.h>

#include "internal.h"
#include "stadium/variation.h"

// MARK: DeliveryTiming

/// The same wave drives the launch sample, barrel recoil and muzzle flash.
static int firing_wave(int item, int age) {
    int waves = item == SC_ITEM_HOT_DOG ? SC_DELIVERY_WAVES : 1;
    return age >= 0 && age < sc_delivery_start(waves) ? age / SC_DELIVERY_WAVE_DELAY : -1;
}

int sc_delivery_accumulated(int age) {
    if (!(age <= SC_DELIVERY_MARK_AGE)) {
        return 0;
    }
    int waves = 0;
    for (int w = 0; w < SC_DELIVERY_WAVES; w++) {
        waves += sc_delivery_arrival(w) <= age;
    }
    return waves * SC_DELIVERY_PER_WAVE;
}

// MARK: Delivery

int sc_delivery_id_compare(sc_delivery_id a, sc_delivery_id b) {
    if (a.generation != b.generation) {
        return a.generation < b.generation ? -1 : 1;
    }
    if (a.tick != b.tick) {
        return a.tick < b.tick ? -1 : 1;
    }
    return a.ordinal < b.ordinal ? -1 : a.ordinal > b.ordinal;
}

int sc_delivery_lifetime(const sc_delivery *d) {
    if (!sc_delivery_hot_dogs(d)) {
        return SC_DELIVERY_SINGLE_TRAVEL;
    }
    return d->recipient < 0 ? SC_DELIVERY_MARK_AGE : SC_DELIVERY_CLEANUP_AGE;
}

static sc_piece_view piece(const sc_delivery *d, int wave, int position, int kind, int slot, float progress) {
    sc_piece_view v;
    v.id.delivery = d->id;
    v.id.wave = wave;
    v.id.position = position;
    v.kind = kind;
    v.slot = slot;
    v.progress = progress;
    return v;
}

int sc_delivery_pieces(const sc_delivery *d, int tick, bool holds_grip, sc_piece_view out[SC_DELIVERY_PIECES]) {
    int age = sc_delivery_age(d, tick);
    if (!sc_delivery_hot_dogs(d)) {
        if (age < 0) {
            out[0] = piece(d, 0, 0, SC_PIECE_WAITING, 0, 0);
        } else if (age < SC_DELIVERY_SINGLE_TRAVEL) {
            out[0] = piece(d, 0, 0, SC_PIECE_TRAVELLING, 0, (float)age / (float)SC_DELIVERY_SINGLE_TRAVEL);
        } else {
            out[0] = piece(d, 0, 0, SC_PIECE_CLEARED, 0, 0);
        }
        return 1;
    }
    int n = 0;
    for (int wave = 0; wave < SC_DELIVERY_WAVES; wave++) {
        int start = sc_delivery_start(wave), arrival = sc_delivery_arrival(wave);
        for (int position = 0; position < SC_DELIVERY_PER_WAVE; position++) {
            int index = wave * SC_DELIVERY_PER_WAVE + position;
            if (age < start) {
                out[n++] = piece(d, wave, position, SC_PIECE_WAITING, 0, 0);
            } else if (age < arrival) {
                out[n++] = piece(d, wave, position, SC_PIECE_TRAVELLING, 0, (float)(age - start) / (float)SC_DELIVERY_TRAVEL);
            } else if (d->recipient < 0) {
                out[n++] = piece(d, wave, position, SC_PIECE_CLEARED, 0, 0);
            } else if (wave == 0 && position == d->grip_position && holds_grip) {
                out[n++] = piece(d, wave, position, SC_PIECE_HELD, 0, 0);
            } else if (age <= SC_DELIVERY_MARK_AGE) {
                out[n++] = piece(d, wave, position, SC_PIECE_ATTACHED, index, 0);
            } else if (age < SC_DELIVERY_CLEANUP_AGE) {
                float fall = (float)(age - SC_DELIVERY_MARK_AGE) / (float)(SC_DELIVERY_CLEANUP_AGE - SC_DELIVERY_MARK_AGE);
                out[n++] = piece(d, wave, position, SC_PIECE_FALLING, index, fall);
            } else {
                out[n++] = piece(d, wave, position, SC_PIECE_CLEARED, 0, 0);
            }
        }
    }
    return n;
}

void sc_ride_item_flight(const sc_snapshot *s, const sc_stadium_parameters *p, const sc_figure *figures, int figure_count, int figure,
                         int part, sc_v3f *from, sc_v3f *to) {
    *from = sc_camera_muzzle(&s->car, p);
    if (figure >= 0 && figure < figure_count) {
        const sc_figure *f = &figures[figure];
        *to = sc_scene(part == 0 ? sc_figure_head(f) : sc_figure_torso(f));
        return;
    }
    sc_pinhole cam = sc_camera_turret_at(s, p);
    *to = add(cam.position, mul(sc_pinhole_forward(&cam), 60));
}

bool sc_delivery_make(const sc_ride_event *e, int ordinal, const sc_snapshot *s, int generation, int64_t seed, const sc_stadium_parameters *p,
                      const sc_figure *figures, int figure_count, sc_delivery *out) {
    if (e->kind != SC_EVENT_FIRED) {
        return false;
    }
    int recipient = e->figure >= 0 && e->figure < figure_count ? e->figure : -1;
    sc_v3f from, to;
    sc_ride_item_flight(s, p, figures, figure_count, recipient, e->part, &from, &to);
    const sc_incident *inc = s->ride.has_incident ? &s->ride.incident : NULL;
    const sc_incident *live = inc && (inc->shot == s->tick || sc_incident_is_live(inc)) ? inc : NULL;
    bool departure = s->ride.interlude.has_on && s->ride.interlude.on.shot == s->tick;
    int grip = sc_variation_pick(SC_DELIVERY_PER_WAVE, seed, "prop.hotDog", (int64_t)s->tick * 8 + ordinal, "grip");
    memset(out, 0, sizeof *out);
    out->id.generation = generation;
    out->id.tick = s->tick;
    out->id.ordinal = ordinal;
    out->item = e->item;
    out->recipient = recipient;
    out->part = recipient < 0 ? -1 : e->part;
    out->requester = departure || !live ? -1 : live->figure;
    out->departure = departure;
    out->from = from;
    out->away = to;
    out->grip_position = grip;
    return true;
}

// MARK: ResidueBook

const char *const sc_mark_region_names[SC_MARK_REGIONS] = {"leftCheek",     "rightCheek",    "chestLeft",  "chestRight",
                                                           "belly",         "leftShoulder",  "rightShoulder", "leftSleeve",
                                                           "rightSleeve",   "lapLeft",       "lapRight"};

bool sc_mark_equal(const sc_mark *a, const sc_mark *b) {
    return a->region == b->region && a->condiment == b->condiment && a->u == b->u && a->v == b->v && a->size == b->size && a->angle == b->angle &&
           a->streak == b->streak;
}

typedef struct layout_source {
    int64_t seed, index;
} layout_source;

static float unit_of(const layout_source *l, const char *channel) { return (float)sc_variation_unit(l->seed, "effect.residue", l->index, channel); }

static int pick_of(const layout_source *l, const int *list, int n, const char *channel) {
    return list[sc_variation_pick(n, l->seed, "effect.residue", l->index, channel)];
}

void sc_residue_layout(int64_t seed, int figure, int hit, sc_delivery_id delivery, sc_mark out[SC_RESIDUE_MARKS_PER_SET]) {
    layout_source l = {seed, (int64_t)figure * 1024 + delivery.tick % 1000};
    static const int cheeks[2] = {SC_MARK_LEFT_CHEEK, SC_MARK_RIGHT_CHEEK};
    static const int fronts[3] = {SC_MARK_CHEST_LEFT, SC_MARK_CHEST_RIGHT, SC_MARK_BELLY};
    static const int uppers[5] = {SC_MARK_CHEST_LEFT, SC_MARK_CHEST_RIGHT, SC_MARK_BELLY, SC_MARK_LEFT_SHOULDER, SC_MARK_RIGHT_SHOULDER};
    static const int lows[4] = {SC_MARK_LAP_LEFT, SC_MARK_LAP_RIGHT, SC_MARK_LEFT_SLEEVE, SC_MARK_RIGHT_SLEEVE};
    int face = pick_of(&l, cheeks, 2, "face");
    int chest = pick_of(&l, fronts, 3, "chest");
    int others[4], n = 0;
    for (int i = 0; i < 5; i++) {
        if (uppers[i] != chest) {
            others[n++] = uppers[i];
        }
    }
    int second = pick_of(&l, others, n, "second");
    int low = pick_of(&l, lows, 4, "low");
    int first = unit_of(&l, "condiment") < 0.5f ? SC_CONDIMENT_KETCHUP : SC_CONDIMENT_MUSTARD;
    int other = first == SC_CONDIMENT_KETCHUP ? SC_CONDIMENT_MUSTARD : SC_CONDIMENT_KETCHUP;
    sc_mark m[4] = {
        {face, first, unit_of(&l, "fu") * 0.6f - 0.3f, unit_of(&l, "fv") * 0.6f - 0.3f, 0.035f + 0.015f * unit_of(&l, "fs"),
         unit_of(&l, "fa") * FPI, false},
        {chest, SC_CONDIMENT_KETCHUP, unit_of(&l, "cu") * 1.2f - 0.6f, unit_of(&l, "cv") * 1.2f - 0.6f, 0.07f + 0.03f * unit_of(&l, "cs"),
         unit_of(&l, "ca") * FPI, true},
        {second, SC_CONDIMENT_MUSTARD, unit_of(&l, "su") * 1.2f - 0.6f, unit_of(&l, "sv") * 1.2f - 0.6f, 0.05f + 0.025f * unit_of(&l, "ss"),
         unit_of(&l, "sa") * FPI, unit_of(&l, "sk") < 0.5f},
        {low, other, unit_of(&l, "lu") * 1.2f - 0.6f, unit_of(&l, "lv") * 1.2f - 0.6f, 0.05f + 0.02f * unit_of(&l, "ls"), unit_of(&l, "la") * FPI,
         hit % 2 == 1},
    };
    memcpy(out, m, sizeof m);
}

static void residue_init(sc_residue_book *b, int figure_count) {
    memset(b, 0, sizeof *b);
    int n = figure_count > 0 ? figure_count : 0;
    b->figure_count = n;
    b->has_set = calloc((size_t)(n ? n : 1), sizeof(bool));
    b->set_delivery = calloc((size_t)(n ? n : 1), sizeof(sc_delivery_id));
    b->marks = calloc((size_t)(n ? n : 1), sizeof(sc_mark[SC_RESIDUE_MARKS_PER_SET]));
    b->hits = calloc((size_t)(n ? n : 1), sizeof(int));
}

static void residue_free(sc_residue_book *b) {
    free(b->has_set), free(b->set_delivery), free(b->marks), free(b->hits), free(b->committed);
    memset(b, 0, sizeof *b);
}

static void residue_copy(sc_residue_book *out, const sc_residue_book *from) {
    residue_init(out, from->figure_count);
    size_t n = (size_t)from->figure_count;
    if (n) {
        memcpy(out->has_set, from->has_set, sizeof(bool) * n);
        memcpy(out->set_delivery, from->set_delivery, sizeof(sc_delivery_id) * n);
        memcpy(out->marks, from->marks, sizeof(sc_mark[SC_RESIDUE_MARKS_PER_SET]) * n);
        memcpy(out->hits, from->hits, sizeof(int) * n);
    }
    out->committed_count = out->committed_capacity = from->committed_count;
    out->committed = malloc(sizeof(sc_delivery_id) * (from->committed_count > 0 ? (size_t)from->committed_count : 1));
    if (from->committed_count > 0) {
        memcpy(out->committed, from->committed, sizeof(sc_delivery_id) * (size_t)from->committed_count);
    }
}

int sc_residue_marks(const sc_residue_book *b, int figure, sc_mark out[SC_RESIDUE_MAX_MARKS]) {
    if (figure < 0 || figure >= b->figure_count || !b->has_set[figure]) {
        return 0;
    }
    memcpy(out, b->marks[figure], sizeof(sc_mark[SC_RESIDUE_MARKS_PER_SET]));
    return SC_RESIDUE_MARKS_PER_SET;
}

static bool committed(const sc_residue_book *b, sc_delivery_id id) {
    for (int i = 0; i < b->committed_count; i++) {
        if (sc_delivery_id_equal(b->committed[i], id)) {
            return true;
        }
    }
    return false;
}

void sc_residue_commit(sc_residue_book *b, const sc_delivery *d, int64_t seed) {
    int figure = d->recipient;
    if (!sc_delivery_marks_recipient(d) || figure >= b->figure_count || committed(b, d->id)) {
        return;
    }
    if (b->committed_count == b->committed_capacity) {
        b->committed_capacity = b->committed_capacity ? 2 * b->committed_capacity : 16;
        b->committed = realloc(b->committed, sizeof(sc_delivery_id) * (size_t)b->committed_capacity);
    }
    b->committed[b->committed_count++] = d->id;
    int hit = b->hits[figure];
    b->hits[figure] = hit + 1;
    // One set per figure (SC_RESIDUE_SETS_PER_FIGURE): later hits count but leave no further marks.
    if (b->has_set[figure]) {
        return;
    }
    b->has_set[figure] = true;
    b->set_delivery[figure] = d->id;
    sc_residue_layout(seed, figure, hit, d->id, b->marks[figure]);
}

bool sc_residue_equal(const sc_residue_book *a, const sc_residue_book *b) {
    if (a->figure_count != b->figure_count || a->committed_count != b->committed_count) {
        return false;
    }
    for (int i = 0; i < a->figure_count; i++) {
        if (a->has_set[i] != b->has_set[i] || a->hits[i] != b->hits[i]) {
            return false;
        }
        if (a->has_set[i]) {
            if (!sc_delivery_id_equal(a->set_delivery[i], b->set_delivery[i])) {
                return false;
            }
            for (int k = 0; k < SC_RESIDUE_MARKS_PER_SET; k++) {
                if (!sc_mark_equal(&a->marks[i][k], &b->marks[i][k])) {
                    return false;
                }
            }
        }
    }
    // The committed deliveries as a set.
    for (int i = 0; i < a->committed_count; i++) {
        if (!committed(b, a->committed[i])) {
            return false;
        }
    }
    return true;
}

// MARK: MarkStyle

sc_mark_style sc_mark_style_default(void) {
    sc_mark_style s = {SC_STYLE_ROUNDED, {0.78, 0.1, 0.08}, {0.98, 0.78, 0.08}, false};
    return s;
}

static sc_mark mark_make(int region, int condiment, float u, float v, float size, float angle, bool streak) {
    sc_mark m = {region, condiment, u, v, size, angle, streak};
    return m;
}

int sc_mark_arranged(const sc_mark_style *s, const sc_mark *marks, int count, sc_mark *out, int cap) {
    int n = 0;
    if (!s->streak_and_drops) {
        for (int i = 0; i < count && n < cap; i++) {
            out[n++] = marks[i];
        }
        return n;
    }
    for (int start = 0; start + 2 <= count; start += SC_RESIDUE_MARKS_PER_SET) {
        const sc_mark *face = &marks[start], *chest = &marks[start + 1];
        bool streak_on_face = face->condiment == SC_CONDIMENT_KETCHUP;
        const sc_mark *streak_at = streak_on_face ? face : chest, *drops_at = streak_on_face ? chest : face;
        // A cheek streak stays short and near vertical, clear of the eye above and the mouth beside it.
        float size = sc_mark_on_face(streak_at->region) ? streak_at->size * 0.7f : streak_at->size * 1.1f;
        float angle = sc_mark_on_face(streak_at->region) ? FPI / 2 + (streak_at->angle / FPI - 0.5f) * FPI / 3 : streak_at->angle;
        if (n < cap) {
            out[n++] = mark_make(streak_at->region, SC_CONDIMENT_KETCHUP, streak_at->u, streak_at->v, size, angle, true);
        }
        float spread = sc_mark_on_face(drops_at->region) ? 0.12f : 0.2f;
        static const float sides[2] = {-1, 1};
        for (int k = 0; k < 2 && n < cap; k++) {
            float side = sides[k];
            out[n++] = mark_make(drops_at->region, SC_CONDIMENT_MUSTARD, drops_at->u + side * spread * cosf(drops_at->angle),
                                 drops_at->v + side * spread * sinf(drops_at->angle),
                                 drops_at->size * (sc_mark_on_face(drops_at->region) ? 0.5f : 0.4f), drops_at->angle + side * 0.5f, false);
        }
    }
    return n;
}

int sc_mark_outline(const sc_mark_style *s, const sc_mark *m, sc_v2f out[SC_MARK_OUTLINE]) {
    float along = m->streak ? m->size * 1.6f : m->size;
    float across = m->streak ? m->size * 0.45f : m->size * 0.8f;
    if (s->streak_and_drops && !m->streak && s->style == SC_STYLE_ROUNDED) {
        // A drop: round on one side, drawn to a short tail on the other.
        for (int n = 0; n < 14; n++) {
            float a = (float)n * 2 * FPI / 14;
            float c = fmax_s(0, cosf(a));
            float tail = 1 + 0.75f * c * c * c * c;
            out[n].x = cosf(a) * m->size * tail;
            out[n].y = sinf(a) * m->size * 0.82f;
        }
        return 14;
    }
    if (s->style == SC_STYLE_STACKED) {
        out[0].x = -along, out[0].y = -across;
        out[1].x = along, out[1].y = -across;
        out[2].x = along, out[2].y = across;
        out[3].x = -along, out[3].y = across;
        return 4;
    }
    for (int n = 0; n < 12; n++) {
        float a = (float)n * 2 * FPI / 12;
        float wobble = 1 + 0.12f * sinf(a * 3 + m->u * 5);
        out[n].x = cosf(a) * along * wobble;
        out[n].y = sinf(a) * across * wobble;
    }
    return 12;
}

// MARK: StadiumPresenter

void sc_presenter_init(sc_presenter *pr, int generation, int64_t seed, int figure_count) {
    memset(pr, 0, sizeof *pr);
    pr->generation = generation;
    pr->seed = seed;
    pr->tick = -1;
    pr->figure_count = figure_count > 0 ? figure_count : 0;
    pr->catching = calloc(pr->figure_count > 0 ? (size_t)pr->figure_count : 1, sizeof(bool));
    residue_init(&pr->residue, pr->figure_count);
    sc_turf_wear_initial(&pr->wear, seed);
}

void sc_presenter_free(sc_presenter *pr) {
    free(pr->deliveries);
    free(pr->catching);
    residue_free(&pr->residue);
    sc_turf_wear_free(&pr->wear);
    memset(pr, 0, sizeof *pr);
}

void sc_presenter_copy(sc_presenter *out, const sc_presenter *from) {
    *out = *from;
    out->deliveries = malloc(sizeof(sc_delivery) * (from->delivery_count > 0 ? (size_t)from->delivery_count : 1));
    if (from->delivery_count > 0) {
        memcpy(out->deliveries, from->deliveries, sizeof(sc_delivery) * (size_t)from->delivery_count);
    }
    out->delivery_capacity = from->delivery_count;
    out->catching = calloc(from->figure_count > 0 ? (size_t)from->figure_count : 1, sizeof(bool));
    if (from->figure_count > 0) {
        memcpy(out->catching, from->catching, sizeof(bool) * (size_t)from->figure_count);
    }
    residue_copy(&out->residue, &from->residue);
    sc_turf_wear_copy(&out->wear, &from->wear);
}

static bool delivery_equal(const sc_delivery *a, const sc_delivery *b) {
    return sc_delivery_id_equal(a->id, b->id) && a->item == b->item && a->recipient == b->recipient && a->part == b->part &&
           a->requester == b->requester && a->departure == b->departure && a->from.x == b->from.x && a->from.y == b->from.y &&
           a->from.z == b->from.z && a->away.x == b->away.x && a->away.y == b->away.y && a->away.z == b->away.z &&
           a->grip_position == b->grip_position && a->launched == b->launched && memcmp(a->launch, b->launch, sizeof a->launch) == 0;
}

bool sc_presenter_equal(const sc_presenter *a, const sc_presenter *b) {
    if (a->generation != b->generation || a->seed != b->seed || a->tick != b->tick || a->delivery_count != b->delivery_count ||
        a->figure_count != b->figure_count || !sc_residue_equal(&a->residue, &b->residue) || !sc_turf_wear_equal(&a->wear, &b->wear) ||
        !sc_wheel_track_equal(&a->wheels, &b->wheels)) {
        return false;
    }
    for (int i = 0; i < a->delivery_count; i++) {
        if (!delivery_equal(&a->deliveries[i], &b->deliveries[i])) {
            return false;
        }
    }
    for (int i = 0; i < a->figure_count; i++) {
        if (a->catching[i] != b->catching[i]) {
            return false;
        }
    }
    return true;
}

bool sc_presenter_holds_grip(const sc_presenter *pr, const sc_delivery *d) {
    int r = d->recipient;
    if (r < 0 || !sc_delivery_hot_dogs(d) || r >= pr->figure_count || !pr->catching[r] || sc_delivery_age(d, pr->tick) < SC_DELIVERY_TRAVEL) {
        return false;
    }
    bool has = false;
    sc_delivery_id newest = {0, 0, 0};
    for (int i = 0; i < pr->delivery_count; i++) {
        const sc_delivery *other = &pr->deliveries[i];
        if (other->recipient == r && sc_delivery_hot_dogs(other) && sc_delivery_age(other, pr->tick) >= SC_DELIVERY_TRAVEL) {
            if (!has || sc_delivery_id_compare(newest, other->id) < 0) {
                newest = other->id;
                has = true;
            }
        }
    }
    return has && sc_delivery_id_equal(newest, d->id);
}

bool sc_presenter_finished(const sc_presenter *pr, const sc_delivery *d) {
    return sc_delivery_age(d, pr->tick) >= sc_delivery_lifetime(d) && !sc_presenter_holds_grip(pr, d);
}

int sc_presenter_pieces(const sc_presenter *pr, const sc_delivery *d, sc_piece_view out[SC_DELIVERY_PIECES]) {
    return sc_delivery_pieces(d, pr->tick, sc_presenter_holds_grip(pr, d), out);
}

void sc_presenter_consume(sc_presenter *pr, const sc_snapshot *s, const sc_stadium_parameters *p, const sc_figure *figures, int figure_count) {
    if (!(s->tick > pr->tick)) {
        return;
    }
    sc_wheel_track_step(&pr->wheels, s, p, &pr->wear);
    if (s->ride.cannon_quiet) {
        // Discard every wave, including those still waiting to leave the barrel. Keep marks already made.
        pr->delivery_count = 0;
    }
    for (int ordinal = 0; ordinal < s->ride.event_count; ordinal++) {
        sc_delivery d;
        if (!sc_delivery_make(&s->ride.events[ordinal], ordinal, s, pr->generation, pr->seed, p, figures, figure_count, &d)) {
            continue;
        }
        if (pr->delivery_count == pr->delivery_capacity) {
            pr->delivery_capacity = pr->delivery_capacity ? 2 * pr->delivery_capacity : 8;
            pr->deliveries = realloc(pr->deliveries, sizeof(sc_delivery) * (size_t)pr->delivery_capacity);
        }
        pr->deliveries[pr->delivery_count++] = d;
    }
    pr->tick = s->tick;
    for (int i = 0; i < pr->figure_count; i++) {
        pr->catching[i] = i < s->crowd_count && s->crowd[i] == SC_CROWD_CATCHING;
    }
    for (int i = 0; i < pr->delivery_count; i++) {
        sc_delivery *d = &pr->deliveries[i];
        int age = sc_delivery_age(d, pr->tick);
        // Sample at departure, even when this tick isn't drawn. Earlier waves must not follow the moving cart.
        int wave = firing_wave(d->item, age);
        if (wave >= 0 && age == sc_delivery_start(wave)) {
            d->launch[wave] = sc_cart_launch(s, p, d->away);
            d->launched |= 1u << wave;
        }
        if (sc_delivery_marks_recipient(d) && age >= SC_DELIVERY_MARK_AGE) {
            sc_residue_commit(&pr->residue, d, pr->seed);
        }
    }
    // Which have finished is decided over the whole list, then they leave together.
    bool *finished = malloc(sizeof(bool) * (pr->delivery_count > 0 ? (size_t)pr->delivery_count : 1));
    for (int i = 0; i < pr->delivery_count; i++) {
        finished[i] = sc_presenter_finished(pr, &pr->deliveries[i]);
    }
    int kept = 0;
    for (int i = 0; i < pr->delivery_count; i++) {
        if (!finished[i]) {
            pr->deliveries[kept++] = pr->deliveries[i];
        }
    }
    free(finished);
    pr->delivery_count = kept;
    if (pr->delivery_count > SC_PRESENTER_DELIVERIES) {
        int drop = pr->delivery_count - SC_PRESENTER_DELIVERIES;
        memmove(pr->deliveries, pr->deliveries + drop, sizeof(sc_delivery) * (size_t)SC_PRESENTER_DELIVERIES);
        pr->delivery_count = SC_PRESENTER_DELIVERIES;
    }
}

void sc_presenter_rebuild(sc_presenter *out, const sc_snapshot *snapshots, int count, int through, int generation, int64_t seed,
                          const sc_stadium_parameters *p, const sc_figure *figures, int figure_count) {
    sc_presenter_init(out, generation, seed, figure_count);
    for (int i = 0; i < count; i++) {
        if (snapshots[i].tick <= through) {
            sc_presenter_consume(out, &snapshots[i], p, figures, figure_count);
        }
    }
}

// MARK: The last flight

int sc_flight_active_age(const sc_flight *f, int tick) {
    if (!f || !f->has) {
        return -1;
    }
    int64_t age = (int64_t)tick - f->tick;
    int64_t span = f->item == SC_ITEM_HOT_DOG ? SC_CANNON_DURATION : SC_DELIVERY_SINGLE_TRAVEL;
    if (!(age >= 0 && age < span) || !finite3(f->from) || !finite3(f->to)) {
        return -1;
    }
    float distance = length(sub(f->to, f->from));
    return isfinite(distance) && distance > 0.001f ? (int)age : -1;
}

int sc_cannon_pulse_age(const sc_flight *flight, int tick) {
    int age = sc_flight_active_age(flight, tick);
    int wave = age < 0 ? -1 : firing_wave(flight->item, age);
    return wave < 0 ? -1 : age - sc_delivery_start(wave);
}
