// The fans' thoughts, deliveries and marks (milestone 3c), against StadiumKit's own expectations.
//
// deliveries: the presenter's waves, grip and residue (RevisionThreeDeliveryTests M05 and M07, PersonTests B03 to B07,
// FieldConstructionTests.residueIsOneRedStreakAndAPairOfYellowDropsPerHit), on the scripted runs and on quiet stretches
// of the ride with chosen events written in, as the Swift builds them; and the layout, the grip, the requester and the
// presenter's bound, written again from the Swift.
// fans: where the world draws them (RevisionThreeDeliveryTests.arrivalsLieAtVariedAnglesAndTurnIntoThemWithoutARoll,
// RevisionThreePeopleTests.theDeliveredItemRestsOnTheReceivingPalmWithTheThumbBesideIt, PersonTests' thought origin
// and cloud, SessionTests.thoughtSymbolsStayInsideTheCloudDuringEveryTransition, ViewTests D06's world half,
// RevisionThreeFieldTests.theDeliveryOwnsWhaleysGazeUntilItsFinalArrivalThenTravel, RevisionThreeReleaseTests N09's
// food), the ports held to the library where it has the same functions (fc_delivery_travel, fc_figure_mark,
// fc_figure_grip), and the placements, the marks' drawing, the thought's key and reel written again from the Swift,
// with the shared artwork's decimals read from the Swift in order.
// swift: the Swift they follow, by digest and by its literals (named so that no other suite's name holds it).

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "swift_source.h"
#include "stadium/fans.h"
#include "stadium/field_cast.h"
#include "stadium/ride_scene.h"
#include "stadium/script.h"
#include "stadium/session.h"
#include "stadium/shirt.h"

extern const char *stadium_root;
const sc_cast_package *test_cast_package(int which);

static sc_stadium_parameters stadium(void) {
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    return p;
}

static float dist3(sc_v3f a, sc_v3f b) {
    float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

static float dot3(sc_v3f a, sc_v3f b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static sc_v3f sub3(sc_v3f a, sc_v3f b) { return sc_v3f_make(a.x - b.x, a.y - b.y, a.z - b.z); }
static sc_v3f v3(const float p[3]) { return sc_v3f_make(p[0], p[1], p[2]); }

// MARK: Runs

/// A run of snapshots that own their crowd and events, so a presenter can fold and refold them.
typedef struct run {
    sc_stadium_parameters p;
    sc_game figures_game;
    int count, crowd_count;
    sc_snapshot *snapshots;
    int *crowds;
    sc_ride_event *events;
} run;

#define RUN_EVENTS 8

typedef struct fired_at {
    int tick, item, figure, part;
} fired_at;

typedef struct catch_range {
    int figure, from, to;
} catch_range;

static void run_free(run *r) {
    free(r->snapshots), free(r->crowds), free(r->events);
    sc_game_free(&r->figures_game);
    memset(r, 0, sizeof *r);
}

/// Keeps a snapshot with its crowd and events copied in; the bubbles are not kept.
static sc_snapshot *keep(run *r, const sc_snapshot *s, int capacity) {
    if (r->count == 0) {
        r->crowd_count = s->crowd_count;
        r->snapshots = calloc((size_t)capacity, sizeof(sc_snapshot));
        r->crowds = calloc((size_t)capacity * (size_t)(r->crowd_count ? r->crowd_count : 1), sizeof(int));
        r->events = calloc((size_t)capacity * RUN_EVENTS, sizeof(sc_ride_event));
    }
    int i = r->count++;
    sc_snapshot *k = &r->snapshots[i];
    *k = *s;
    int *crowd = r->crowds + (size_t)i * (size_t)r->crowd_count;
    if (r->crowd_count > 0) {
        memcpy(crowd, s->crowd, sizeof(int) * (size_t)r->crowd_count);
    }
    k->crowd = crowd;
    sc_ride_event *events = r->events + (size_t)i * RUN_EVENTS;
    int n = s->ride.event_count < RUN_EVENTS ? s->ride.event_count : RUN_EVENTS;
    if (n > 0) {
        memcpy(events, s->ride.events, sizeof(sc_ride_event) * (size_t)n);
    }
    k->ride.events = events;
    k->ride.event_count = n;
    k->ride.bubbles = NULL;
    k->ride.bubble_count = 0;
    return k;
}

/// A scripted recording replayed from a fresh game, every snapshot kept (StadiumScript.recording(...).replay()).
static void recorded(run *r, int kind, const sc_stadium_parameters *p, int ticks) {
    memset(r, 0, sizeof *r);
    r->p = *p;
    sc_game_init(&r->figures_game, p);
    int count = 0;
    sc_input *inputs = sc_script_inputs(kind, p, ticks, &count);
    sc_game g;
    sc_game_init(&g, p);
    for (int t = 0; t < count; t++) {
        sc_snapshot s = sc_game_step(&g, &inputs[t]);
        keep(r, &s, count);
    }
    sc_game_free(&g);
    sc_inputs_free(inputs, count);
}

/// A quiet stretch of the scripted ride with chosen events and catch states written in, and the incident replaced.
static void synthetic(run *r, const fired_at *fired, int fired_count, const catch_range *catching, int catch_count, const sc_incident *incident,
                      int first, int last) {
    memset(r, 0, sizeof *r);
    r->p = stadium();
    sc_game_init(&r->figures_game, &r->p);
    int count = 0;
    sc_input *inputs = sc_script_inputs(SC_HAND_RIDE, &r->p, last + 1, &count);
    sc_game g;
    sc_game_init(&g, &r->p);
    for (int t = 0; t < count; t++) {
        sc_snapshot s = sc_game_step(&g, &inputs[t]);
        if (s.tick < first || s.tick > last) {
            continue;
        }
        sc_snapshot *k = keep(r, &s, last - first + 1);
        int n = 0;
        sc_ride_event *events = (sc_ride_event *)k->ride.events;
        for (int f = 0; f < fired_count && n < RUN_EVENTS; f++) {
            if (fired[f].tick == s.tick) {
                memset(&events[n], 0, sizeof events[n]);
                events[n].kind = SC_EVENT_FIRED;
                events[n].item = fired[f].item;
                events[n].figure = fired[f].figure;
                events[n].part = fired[f].part;
                events[n].distance = fired[f].figure >= 0 ? sc_fixed_from_double(30.0) : 0;
                n++;
            }
        }
        k->ride.event_count = n;
        k->ride.has_incident = incident != NULL;
        if (incident) {
            k->ride.incident = *incident;
        }
        int *crowd = (int *)k->crowd;
        for (int c = 0; c < catch_count; c++) {
            if (s.tick >= catching[c].from && s.tick <= catching[c].to && catching[c].figure < k->crowd_count) {
                crowd[catching[c].figure] = SC_CROWD_CATCHING;
            }
        }
    }
    sc_game_free(&g);
    sc_inputs_free(inputs, count);
}

static fired_at hit(int tick, int figure, int part) {
    fired_at f = {tick, SC_ITEM_HOT_DOG, figure, part};
    return f;
}

static void presenter_for(sc_presenter *pr, const run *r, int generation) {
    sc_presenter_init(pr, generation, r->p.seed, r->figures_game.figure_count);
}

static void consume(sc_presenter *pr, const run *r, int i) {
    sc_presenter_consume(pr, &r->snapshots[i], &r->p, r->figures_game.figures, r->figures_game.figure_count);
}

static const sc_delivery *delivery_at(const sc_presenter *pr, int tick) {
    for (int i = 0; i < pr->delivery_count; i++) {
        if (pr->deliveries[i].id.tick == tick) {
            return &pr->deliveries[i];
        }
    }
    return NULL;
}

static int marked_count(const sc_presenter *pr) {
    int n = 0;
    for (int i = 0; i < pr->residue.figure_count; i++) {
        n += pr->residue.has_set[i];
    }
    return n;
}

static int hits_total(const sc_presenter *pr) {
    int n = 0;
    for (int i = 0; i < pr->residue.figure_count; i++) {
        n += pr->residue.hits[i];
    }
    return n;
}

static int count_kind(const sc_piece_view *v, int n, int kind) {
    int c = 0;
    for (int i = 0; i < n; i++) {
        c += v[i].kind == kind;
    }
    return c;
}

static int count_on_recipient(const sc_piece_view *v, int n) {
    int c = 0;
    for (int i = 0; i < n; i++) {
        c += sc_piece_on_recipient(v[i].kind);
    }
    return c;
}

/// Whether every piece id in a list is distinct.
static bool distinct(const sc_piece_view *v, int n) {
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < i; j++) {
            if (sc_delivery_id_equal(v[i].id.delivery, v[j].id.delivery) && v[i].id.wave == v[j].id.wave && v[i].id.position == v[j].id.position) {
                return false;
            }
        }
    }
    return true;
}

// MARK: M05 · four waves of four, by identity (chapter 27)

static void schedule_matches_the_library_and_the_count_table(void) {
    CHECK(SC_DELIVERY_WAVES == FC_DELIVERY_WAVES && SC_DELIVERY_PER_WAVE == FC_DELIVERY_PER_WAVE && SC_DELIVERY_WAVE_DELAY == FC_DELIVERY_WAVE_DELAY &&
              SC_DELIVERY_TRAVEL == FC_DELIVERY_TRAVEL && SC_DELIVERY_MARK_AGE == FC_DELIVERY_MARK_AGE &&
              SC_DELIVERY_CLEANUP_AGE == FC_DELIVERY_CLEANUP_AGE && SC_DELIVERY_SINGLE_TRAVEL == FC_DELIVERY_SINGLE_TRAVEL,
          "DeliveryTiming is the library's schedule");
    sc_delivery d;
    memset(&d, 0, sizeof d);
    d.item = SC_ITEM_HOT_DOG, d.recipient = 40, d.part = 0, d.requester = 40, d.grip_position = 1;
    int wrong = 0;
    for (int age = -2; age <= 80; age++) {
        for (int holds = 0; holds < 2; holds++) {
            sc_piece_view v[SC_DELIVERY_PIECES];
            int n = sc_delivery_pieces(&d, age, holds, v);
            fc_piece_state raw[16];
            int m = fc_delivery_pieces(age, 1, 1, 1, holds, raw, 16);
            wrong += n != m;
            for (int i = 0; i < n && i < m; i++) {
                wrong += v[i].kind != raw[i].kind;
                if (v[i].kind == SC_PIECE_TRAVELLING || v[i].kind == SC_PIECE_FALLING) {
                    wrong += !(fabsf(v[i].progress - raw[i].progress) < 1e-6f);
                }
                if (v[i].kind == SC_PIECE_ATTACHED || v[i].kind == SC_PIECE_FALLING) {
                    wrong += v[i].slot != raw[i].slot;
                }
            }
        }
    }
    CHECK(wrong == 0, "every piece's state at every age is the library's (%d differ)", wrong);
    // The chapter 27 table for one uninterrupted hit with a free receiving hand.
    static const int rows[8][6] = {{0, 5, 12, 4, 0, 0},     {6, 11, 8, 8, 0, 0},    {12, 17, 4, 12, 0, 0}, {18, 29, 0, 16, 0, 0},
                                   {30, 35, 0, 12, 4, 1}, {36, 41, 0, 8, 8, 1}, {42, 47, 0, 4, 12, 1}, {48, 48, 0, 0, 16, 1}};
    int off = 0;
    for (int r = 0; r < 8; r++) {
        for (int age = rows[r][0]; age <= rows[r][1]; age++) {
            sc_piece_view v[SC_DELIVERY_PIECES];
            int n = sc_delivery_pieces(&d, age, age >= SC_DELIVERY_TRAVEL, v);
            int waiting = count_kind(v, n, SC_PIECE_WAITING), flying = count_kind(v, n, SC_PIECE_TRAVELLING);
            int arrived = count_on_recipient(v, n), held = count_kind(v, n, SC_PIECE_HELD);
            off += !(waiting == rows[r][2] && flying == rows[r][3] && arrived == rows[r][4] && held == rows[r][5]);
            off += !(waiting + flying + arrived == SC_DELIVERY_PIECES && n == SC_DELIVERY_PIECES && distinct(v, n));
        }
    }
    CHECK(off == 0, "yet to start, in flight, arrived and in grip, always sixteen, as the count table has them (%d ages off)", off);
    for (int age = 0; age <= 80; age++) {
        sc_piece_view v[SC_DELIVERY_PIECES];
        int n = sc_delivery_pieces(&d, age, false, v);
        int on = age <= SC_DELIVERY_MARK_AGE ? count_on_recipient(v, n) : 0;
        off += on != sc_delivery_accumulated(age);
    }
    CHECK(off == 0, "DeliveryTiming.accumulated counts the pieces resting on the recipient (%d off)", off);
}

// MARK: M07 · one grip and separate histories (chapter 27)

static void the_second_delivery_takes_the_hand(void) {
    fired_at fired[2] = {hit(110, 40, 0), hit(122, 40, 1)};
    catch_range catching[1] = {{40, 110, 250}};
    run r;
    synthetic(&r, fired, 2, catching, 1, NULL, 100, 400);
    sc_presenter pr;
    presenter_for(&pr, &r, 0);
    int first_grip[401], grip_slot = -1, double_held = 0, accounted = 0;
    for (int t = 0; t <= 400; t++) {
        first_grip[t] = -1;
    }
    for (int i = 0; i < r.count; i++) {
        consume(&pr, &r, i);
        int tick = r.snapshots[i].tick, held = 0;
        for (int k = 0; k < pr.delivery_count; k++) {
            sc_piece_view v[SC_DELIVERY_PIECES];
            int n = sc_presenter_pieces(&pr, &pr.deliveries[k], v);
            held += count_kind(v, n, SC_PIECE_HELD);
        }
        double_held += held > 1;
        const sc_delivery *first = delivery_at(&pr, 110);
        if (!first) {
            continue;
        }
        sc_piece_view v[SC_DELIVERY_PIECES];
        int n = sc_presenter_pieces(&pr, first, v);
        accounted += !(n == SC_DELIVERY_PIECES && distinct(v, n));
        grip_slot = first->grip_position;
        for (int k = 0; k < n; k++) {
            if (v[k].id.wave == 0 && v[k].id.position == first->grip_position) {
                first_grip[tick] = v[k].kind == SC_PIECE_ATTACHED ? 100 + v[k].slot : v[k].kind;
            }
        }
    }
    CHECK(double_held == 0 && accounted == 0, "a hand never holds two items; each delivery accounts for its own sixteen");
    int off = 0;
    for (int t = 140; t <= 151; t++) {
        off += first_grip[t] != SC_PIECE_HELD;
    }
    CHECK(off == 0, "held from age 30 through 41");
    for (int t = 152; t <= 158; t++) {
        off += first_grip[t] != 100 + grip_slot;
    }
    CHECK(off == 0, "at 42 the second delivery's first arrival takes the hand, and the piece rejoins its group");
    for (int t = 159; t <= 181; t++) {
        off += first_grip[t] != SC_PIECE_FALLING;
    }
    bool cleared = false;
    for (int t = 0; t <= 400; t++) {
        cleared = cleared || first_grip[t] == SC_PIECE_CLEARED;
    }
    CHECK(off == 0 && !cleared && first_grip[182] == -1, "it falls with its group and retires on the cleanup interval, never early");
    sc_presenter_free(&pr);
    run_free(&r);
}

static bool same_marks(const sc_mark *a, int na, const sc_mark *b, int nb) {
    if (na != nb) {
        return false;
    }
    for (int i = 0; i < na; i++) {
        if (!sc_mark_equal(&a[i], &b[i])) {
            return false;
        }
    }
    return true;
}

static void the_first_completed_marks_persist(void) {
    // A at 0 and A at 12, then A again after staining at 90; B at 14 beside them.
    fired_at fired[4] = {hit(110, 40, 0), hit(122, 40, 1), hit(124, 41, 0), hit(200, 40, 0)};
    catch_range catching[2] = {{40, 110, 290}, {41, 124, 213}};
    run r;
    synthetic(&r, fired, 4, catching, 2, NULL, 100, 400);
    sc_presenter pr;
    presenter_for(&pr, &r, 0);
    sc_mark first[SC_RESIDUE_MAX_MARKS];
    int first_count = 0, off = 0;
    for (int i = 0; i < r.count; i++) {
        consume(&pr, &r, i);
        int tick = r.snapshots[i].tick;
        sc_mark m[SC_RESIDUE_MAX_MARKS], b[SC_RESIDUE_MAX_MARKS];
        int n = sc_residue_marks(&pr.residue, 40, m), nb = sc_residue_marks(&pr.residue, 41, b);
        off += tick == 157 && n != 0;
        off += tick == 171 && nb != 0;
        off += tick == 172 && nb != SC_RESIDUE_MARKS_PER_SET;
        if (tick == 158) {
            first_count = n;
            memcpy(first, m, sizeof first);
        }
        if (tick == 170 || tick == 200 || tick == 248 || tick == 260 || tick == 400) {
            off += !same_marks(m, n, first, first_count);
        }
    }
    CHECK(off == 0 && first_count == SC_RESIDUE_MARKS_PER_SET, "not before age 48, each at its own 48, and the first marks keep their placement");
    CHECK(sc_residue_hits(&pr.residue, 40) == 3 && marked_count(&pr) == 2 && pr.residue.has_set[40] && pr.residue.has_set[41],
          "three hits on A count, A and B are marked");
    sc_presenter rebuilt;
    sc_presenter_rebuild(&rebuilt, r.snapshots, r.count, 400, 0, r.p.seed, &r.p, r.figures_game.figures, r.figures_game.figure_count);
    CHECK(sc_residue_equal(&rebuilt.residue, &pr.residue), "rebuilding from the events gives the same marks");
    sc_presenter fresh;
    sc_presenter_init(&fresh, 1, r.p.seed, r.figures_game.figure_count);
    CHECK(marked_count(&fresh) == 0, "a fresh generation begins clean");
    sc_presenter_free(&fresh);
    sc_presenter_free(&rebuilt);
    sc_presenter_free(&pr);
    run_free(&r);
}

static void two_people_are_marked_at_their_own_age(void) {
    fired_at fired[2] = {hit(110, 40, 0), hit(122, 41, 0)};
    catch_range catching[2] = {{40, 110, 199}, {41, 122, 211}};
    run r;
    synthetic(&r, fired, 2, catching, 2, NULL, 100, 400);
    sc_presenter pr;
    presenter_for(&pr, &r, 0);
    int off = 0;
    for (int i = 0; i < r.count; i++) {
        consume(&pr, &r, i);
        int tick = r.snapshots[i].tick;
        sc_mark m[SC_RESIDUE_MAX_MARKS];
        off += sc_residue_marks(&pr.residue, 40, m) != (tick >= 158 ? SC_RESIDUE_MARKS_PER_SET : 0);
        off += sc_residue_marks(&pr.residue, 41, m) != (tick >= 170 ? SC_RESIDUE_MARKS_PER_SET : 0);
        for (int f = 0; f < pr.residue.figure_count; f++) {
            off += pr.residue.has_set[f] && f != 40 && f != 41;
        }
    }
    CHECK(off == 0, "A at 48, B at 60, nobody else (%d off)", off);
    sc_presenter_free(&pr);
    run_free(&r);
}

// MARK: B03 to B06 · deliveries and residue

static int fired_to(const sc_snapshot *s, int item, int figure) {
    int n = 0;
    for (int e = 0; e < s->ride.event_count; e++) {
        const sc_ride_event *ev = &s->ride.events[e];
        n += ev->kind == SC_EVENT_FIRED && (item < 0 || ev->item == item) && (figure < -1 ? ev->figure >= 0 : ev->figure == figure);
    }
    return n;
}

static void one_served_hot_dog_arrives_in_four_waves(void) {
    sc_stadium_parameters p = stadium();
    run r;
    recorded(&r, SC_HAND_RIDE, &p, -1);
    int t0 = -1, shot = -1;
    for (int i = 0; i < r.count && t0 < 0; i++) {
        if (fired_to(&r.snapshots[i], SC_ITEM_HOT_DOG, 85)) {
            t0 = r.snapshots[i].tick, shot = i;
        }
    }
    CHECK(t0 > 0 && r.snapshots[shot].ride.has_last_result && r.snapshots[shot].ride.last_result.result == SC_SHOT_SERVED,
          "the ride serves fan 85 a hot dog");
    sc_presenter pr;
    presenter_for(&pr, &r, 0);
    int resting[101], held[101], marks[101], off = 0;
    for (int i = 0; i < r.count && r.snapshots[i].tick <= t0 + 100; i++) {
        consume(&pr, &r, i);
        int age = r.snapshots[i].tick - t0;
        if (age < 0) {
            continue;
        }
        const sc_delivery *mine = delivery_at(&pr, t0);
        int mine_count = 0;
        for (int k = 0; k < pr.delivery_count; k++) {
            mine_count += pr.deliveries[k].id.tick == t0;
        }
        off += mine_count > 1;
        sc_piece_view v[SC_DELIVERY_PIECES];
        int n = mine ? sc_presenter_pieces(&pr, mine, v) : 0;
        off += !distinct(v, n);
        resting[age] = count_on_recipient(v, n);
        held[age] = count_kind(v, n, SC_PIECE_HELD);
        sc_mark m[SC_RESIDUE_MAX_MARKS];
        marks[age] = sc_residue_marks(&pr.residue, 85, m);
    }
    CHECK(off == 0, "one delivery for the shot, its pieces distinct");
    CHECK(resting[29] == 0 && resting[30] == 4 && resting[36] == 8 && resting[42] == 12 && resting[47] == 12 && resting[48] == 16,
          "four waves of four come to rest (%d %d %d %d %d %d)", resting[29], resting[30], resting[36], resting[42], resting[47], resting[48]);
    int grip = 0;
    for (int a = 0; a < 30; a++) {
        grip += held[a] != 0;
    }
    for (int a = 30; a <= 89; a++) {
        grip += held[a] != 1;
    }
    CHECK(grip == 0, "one grip transfer, held through the catch pose");
    CHECK(marks[47] == 0 && marks[48] == SC_RESIDUE_MARKS_PER_SET && marked_count(&pr) == 1 && pr.residue.has_set[85], "marks at 48, on fan 85 alone");
    int results = 0;
    for (int i = 0; i < r.count; i++) {
        results += fired_to(&r.snapshots[i], -1, 85) > 0;
    }
    CHECK(results == 1, "one result for fan 85");
    sc_presenter_free(&pr);
    run_free(&r);
}

static void only_an_actual_recipient_is_marked_in_every_scripted_run(void) {
    for (int v = -1; v < SC_SCRIPT_VARIANT_COUNT; v++) {
        sc_stadium_parameters base = stadium(), p = base;
        int kind = SC_HAND_RIDE, ticks = -1;
        if (v >= 0) {
            sc_script_variant_parameters(&sc_script_variants[v], &base, &p);
            kind = sc_script_variants[v].kind;
            ticks = SC_SCRIPT_VARIANT_TICKS;
        }
        run r;
        recorded(&r, kind, &p, ticks);
        int last = r.snapshots[r.count - 1].tick, hits = 0;
        bool *expected = calloc((size_t)r.figures_game.figure_count, sizeof(bool));
        for (int i = 0; i < r.count; i++) {
            const sc_snapshot *s = &r.snapshots[i];
            for (int e = 0; e < s->ride.event_count; e++) {
                const sc_ride_event *ev = &s->ride.events[e];
                if (ev->kind == SC_EVENT_FIRED && ev->item == SC_ITEM_HOT_DOG && ev->figure >= 0 && s->tick + SC_DELIVERY_MARK_AGE <= last) {
                    expected[ev->figure] = true;
                    hits++;
                }
            }
        }
        sc_presenter pr;
        sc_presenter_rebuild(&pr, r.snapshots, r.count, last, 0, p.seed, &p, r.figures_game.figures, r.figures_game.figure_count);
        int off = 0;
        for (int f = 0; f < r.figures_game.figure_count; f++) {
            off += pr.residue.has_set[f] != expected[f];
        }
        CHECK(off == 0 && hits_total(&pr) == hits, "%s: only the hot dogs' recipients are marked, and every hit counts (%d off, %d of %d hits)",
              sc_hand_kind_name(kind), off, hits_total(&pr), hits);
        free(expected);
        sc_presenter_free(&pr);
        run_free(&r);
    }
}

static void misses_and_single_items_leave_no_residue(void) {
    fired_at fired[3] = {{120, SC_ITEM_HOT_DOG, -1, -1}, {140, SC_ITEM_BUN, 40, 1}, {160, SC_ITEM_MUSTARD, 41, 0}};
    run r;
    synthetic(&r, fired, 3, NULL, 0, NULL, 100, 400);
    sc_presenter pr;
    presenter_for(&pr, &r, 3);
    int miss_in_flight = 0, singles = 0;
    for (int i = 0; i < r.count; i++) {
        consume(&pr, &r, i);
        for (int k = 0; k < pr.delivery_count; k++) {
            const sc_delivery *d = &pr.deliveries[k];
            sc_piece_view v[SC_DELIVERY_PIECES];
            int n = sc_presenter_pieces(&pr, d, v);
            if (d->recipient < 0) {
                int flying = count_kind(v, n, SC_PIECE_TRAVELLING);
                miss_in_flight = flying > miss_in_flight ? flying : miss_in_flight;
            }
            singles += !sc_delivery_hot_dogs(d) && n != 1;
        }
    }
    CHECK(miss_in_flight == SC_DELIVERY_PIECES && singles == 0, "a miss keeps the visual flight count; a bun or mustard is one piece");
    CHECK(marked_count(&pr) == 0 && hits_total(&pr) == 0, "misses and single items leave no residue");
    sc_presenter_free(&pr);
    run_free(&r);
}

static void a_wrong_recipient_or_early_catch_marks_whoever_the_food_reached(void) {
    // Fan 60 asked; the hot dog reached fan 61 first, then fan 60 before the reveal.
    sc_incident asked;
    memset(&asked, 0, sizeof asked);
    asked.beep = 50, asked.figure = 60, asked.garden = false, asked.symbol = SC_SYMBOL_HOT_DOG, asked.start = 350, asked.end = 410;
    asked.locked = 1, asked.lock_tick = -1, asked.item = SC_ITEM_HOT_DOG, asked.shot = -1, asked.ended = -1, asked.result = -1;
    fired_at fired[2] = {hit(150, 61, 0), hit(200, 60, 1)};
    catch_range catching[2] = {{61, 150, 239}, {60, 200, 289}};
    run r;
    synthetic(&r, fired, 2, catching, 2, &asked, 100, 400);
    sc_presenter pr;
    presenter_for(&pr, &r, 0);
    int signals[2] = {-1, -1};
    bool requested = false;
    for (int i = 0; i < r.count; i++) {
        consume(&pr, &r, i);
        int tick = r.snapshots[i].tick;
        if (tick == 210 || tick == 230) {
            signals[tick == 230] = sc_crowd_performance_state(&r.snapshots[i], 60).signal;
        }
        if (tick == 160) {
            requested = pr.delivery_count > 0 && pr.deliveries[0].requester == 60 && pr.deliveries[0].recipient == 61;
        }
    }
    CHECK(requested, "the request's figure is kept as the requester, the food's as the recipient");
    CHECK(marked_count(&pr) == 2 && pr.residue.has_set[60] && pr.residue.has_set[61], "whoever the food reached is marked");
    // Revision 3 (chapter 22): a catch is happy from the first tick, even early or unintended.
    CHECK(signals[0] == FC_SIGNAL_HAPPY && signals[1] == FC_SIGNAL_HAPPY, "the early catch is happy");
    sc_presenter_free(&pr);
    run_free(&r);
}

static void the_presentation_rebuilds_the_same_from_any_tick(void) {
    sc_stadium_parameters p = stadium();
    run r;
    recorded(&r, SC_HAND_RIDE, &p, -1);
    int contact = -1;
    for (int i = 0; i < r.count && contact < 0; i++) {
        contact = fired_to(&r.snapshots[i], -1, -2) ? r.snapshots[i].tick : -1;
    }
    sc_presenter live;
    presenter_for(&live, &r, 0);
    int revisits = 0, rebuilds = 0;
    for (int i = 0; i < r.count && r.snapshots[i].tick <= contact + 51; i++) {
        consume(&live, &r, i);
        sc_presenter again;
        sc_presenter_copy(&again, &live);
        consume(&again, &r, i);
        revisits += !sc_presenter_equal(&again, &live);
        sc_presenter_free(&again);
        if (r.snapshots[i].tick >= contact + 29) {
            sc_presenter rebuilt;
            sc_presenter_rebuild(&rebuilt, r.snapshots, r.count, r.snapshots[i].tick, 0, p.seed, &p, r.figures_game.figures,
                                 r.figures_game.figure_count);
            rebuilds += !sc_presenter_equal(&rebuilt, &live);
            sc_presenter_free(&rebuilt);
        }
    }
    CHECK(contact > 0 && revisits == 0 && rebuilds == 0, "revisiting a tick changes nothing, and a rebuild from the start matches (%d, %d)", revisits,
          rebuilds);
    sc_presenter rewound;
    sc_presenter_rebuild(&rewound, r.snapshots, r.count, contact - 1, 0, p.seed, &p, r.figures_game.figures, r.figures_game.figure_count);
    bool earlier = true;
    for (int k = 0; k < rewound.delivery_count; k++) {
        earlier = earlier && rewound.deliveries[k].id.tick < contact;
    }
    CHECK(marked_count(&rewound) == 0 && earlier, "rewinding is a rebuild that omits later ticks");
    sc_presenter_free(&rewound);
    sc_presenter_free(&live);
    run_free(&r);
}

static void overlapping_deliveries_share_one_hand(void) {
    fired_at fired[3] = {hit(110, 40, 0), hit(120, 40, 1), hit(130, 40, 0)};
    catch_range catching[1] = {{40, 110, 219}};
    run r;
    synthetic(&r, fired, 3, catching, 1, NULL, 100, 400);
    sc_presenter pr;
    presenter_for(&pr, &r, 0);
    int owners[401], off = 0;
    for (int t = 0; t <= 400; t++) {
        owners[t] = -1;
    }
    for (int i = 0; i < r.count; i++) {
        consume(&pr, &r, i);
        int holding = 0, held = 0, owner = -1;
        sc_piece_view all[SC_PEOPLE_PIECES];
        int total = 0;
        for (int k = 0; k < pr.delivery_count; k++) {
            if (sc_presenter_holds_grip(&pr, &pr.deliveries[k])) {
                holding++;
                owner = pr.deliveries[k].id.tick;
            }
            sc_piece_view v[SC_DELIVERY_PIECES];
            int n = sc_presenter_pieces(&pr, &pr.deliveries[k], v);
            held += count_kind(v, n, SC_PIECE_HELD);
            for (int j = 0; j < n && total < SC_PEOPLE_PIECES; j++) {
                all[total++] = v[j];
            }
        }
        off += holding > 1 || held != holding || !distinct(all, total);
        owners[r.snapshots[i].tick] = owner;
    }
    CHECK(off == 0, "one receiving hand, one held piece for it, distinct pieces throughout");
    CHECK(owners[140] == 110 && owners[150] == 120 && owners[160] == 130 && owners[219] == 130 && owners[220] == -1,
          "each newest arrival takes the hand until the catch ends (%d %d %d %d %d)", owners[140], owners[150], owners[160], owners[219],
          owners[220]);
    sc_mark m[SC_RESIDUE_MAX_MARKS];
    CHECK(sc_residue_hits(&pr.residue, 40) == 3 && sc_residue_marks(&pr.residue, 40, m) == SC_RESIDUE_MAX_MARKS, "three hits, bounded marks");
    sc_presenter_free(&pr);
    run_free(&r);
}

static void residue_is_one_red_streak_and_a_pair_of_yellow_drops(void) {
    const sc_cast_package *field = test_cast_package(0);
    if (!field) {
        return;
    }
    sc_stadium_parameters p = stadium();
    const sc_mark_style *style = &field->marks;
    CHECK(style->streak_and_drops, "Field r2 draws streaks and drops");
    int off = 0;
    for (int h = 0; h < 6; h++) {
        sc_delivery_id id = {0, 300 + 37 * h, 0};
        sc_mark marks[SC_RESIDUE_MARKS_PER_SET], drawn[8], again[8];
        sc_residue_layout(p.seed, 40 + h, h, id, marks);
        int n = sc_mark_arranged(style, marks, SC_RESIDUE_MARKS_PER_SET, drawn, 8);
        int streaks = 0, drops = 0, other = 0;
        for (int i = 0; i < n; i++) {
            streaks += drawn[i].condiment == SC_CONDIMENT_KETCHUP && drawn[i].streak;
            drops += drawn[i].condiment == SC_CONDIMENT_MUSTARD && !drawn[i].streak;
            other += drawn[i].region != marks[0].region && drawn[i].region != marks[1].region;
        }
        bool both = false, first = false, second = false;
        for (int i = 0; i < n; i++) {
            first = first || drawn[i].region == marks[0].region;
            second = second || drawn[i].region == marks[1].region;
        }
        both = first && second;
        off += !(n == 3 && streaks == 1 && drops == 2 && other == 0 && both);
        int m = sc_mark_arranged(style, marks, SC_RESIDUE_MARKS_PER_SET, again, 8);
        off += !same_marks(drawn, n, again, m);
    }
    CHECK(off == 0, "each hit: one red streak and a pair of yellow drops across the cheek and the committed chest region (%d off)", off);
    sc_mark_style plain = *style;
    plain.streak_and_drops = false;
    sc_delivery_id id = {0, 99, 1};
    sc_mark marks[SC_RESIDUE_MARKS_PER_SET], drawn[8];
    sc_residue_layout(p.seed, 7, 0, id, marks);
    int n = sc_mark_arranged(&plain, marks, SC_RESIDUE_MARKS_PER_SET, drawn, 8);
    CHECK(same_marks(drawn, n, marks, SC_RESIDUE_MARKS_PER_SET), "other packages draw the committed set as it is");
}

/// The region lists of ResidueBook.layout, as the test reads the Swift: each must be in the Swift as written here.
typedef struct region_list {
    const char *name;
    int count;
    int regions[5];
} region_list;

static const region_list residue_lists[4] = {
    {"cheeks", 2, {SC_MARK_LEFT_CHEEK, SC_MARK_RIGHT_CHEEK}},
    {"fronts", 3, {SC_MARK_CHEST_LEFT, SC_MARK_CHEST_RIGHT, SC_MARK_BELLY}},
    {"uppers", 5, {SC_MARK_CHEST_LEFT, SC_MARK_CHEST_RIGHT, SC_MARK_BELLY, SC_MARK_LEFT_SHOULDER, SC_MARK_RIGHT_SHOULDER}},
    {"lows", 4, {SC_MARK_LAP_LEFT, SC_MARK_LAP_RIGHT, SC_MARK_LEFT_SLEEVE, SC_MARK_RIGHT_SLEEVE}},
};

/// The Swift's lines the oracle below follows, word for word.
static const char *const residue_lines[] = {
    "let role = SkinRole.effectResidue.rawValue",
    "let face = pick(cheeks, \"face\")",
    "let chest = pick(fronts, \"chest\")",
    "let second = pick(uppers.filter { $0 != chest }, \"second\")",
    "let low = pick(lows, \"low\")",
    "let other: Condiment = first == .ketchup ? .mustard : .ketchup",
    "Mark(region: face, condiment: first, u: u(\"fu\")",
    "angle: u(\"fa\") * .pi, streak: false)",
    "Mark(region: chest, condiment: .ketchup, u: u(\"cu\")",
    "angle: u(\"ca\") * .pi, streak: true)",
    "Mark(region: second, condiment: .mustard, u: u(\"su\")",
    "angle: u(\"sa\") * .pi, streak: u(\"sk\") < 0.5)",
    "Mark(region: low, condiment: other, u: u(\"lu\")",
    "angle: u(\"la\") * .pi, streak: hit % 2 == 1)",
};

static float residue_unit(int64_t seed, int64_t index, const char *channel) {
    return (float)sc_variation_unit(seed, "effect.residue", index, channel);
}

static int residue_pick(int64_t seed, int64_t index, const int *list, int n, const char *channel) {
    return list[sc_variation_pick(n, seed, "effect.residue", index, channel)];
}

/// ResidueBook.layout written again from the Swift, with its literals read from the Swift's text: the port's marks must
/// be these, so a slipped region, condiment, streak or number on either side fails.
static void the_layout_is_the_swifts_formula(void) {
    const char *file = "Sources/StadiumKit/Presentation/Residue.swift";
    char *text = swift_declaration(file, "struct ResidueBook: Equatable, Sendable {");
    CHECK(text != NULL, "ResidueBook reads");
    if (!text) {
        return;
    }
    int missing = 0;
    for (int i = 0; i < 4; i++) {
        char line[200];
        int n = snprintf(line, sizeof line, "let %s: [MarkRegion] = [", residue_lists[i].name);
        for (int r = 0; r < residue_lists[i].count; r++) {
            n += snprintf(line + n, sizeof line - (size_t)n, "%s.%s", r ? ", " : "", sc_mark_region_names[residue_lists[i].regions[r]]);
        }
        snprintf(line + n, sizeof line - (size_t)n, "]");
        missing += strstr(text, line) == NULL;
    }
    for (size_t i = 0; i < sizeof residue_lines / sizeof residue_lines[0]; i++) {
        missing += strstr(text, residue_lines[i]) == NULL;
    }
    CHECK(missing == 0 && swift_occurrences("Sources/StadiumKit/Skin/SkinRole.swift", "effectResidue = \"effect.residue\"") == 1,
          "the layout's regions, picks, condiments and streaks are the Swift's as the oracle reads them (%d missing)", missing);
    static const char *const keys[4] = {"f", "c", "s", "l"};
    float k[4][6], threshold = 0;
    int parsed = 0;
    for (int m = 0; m < 4; m++) {
        char pattern[160];
        snprintf(pattern, sizeof pattern, "u: u(\"%su\") * ", keys[m]);
        const char *at = strstr(text, pattern);
        char format[200];
        snprintf(format, sizeof format, "u: u(\"%su\") * %%f - %%f, v: u(\"%sv\") * %%f - %%f, size: %%f + %%f * u(\"%ss\")", keys[m], keys[m], keys[m]);
        parsed += at && sscanf(at, format, &k[m][0], &k[m][1], &k[m][2], &k[m][3], &k[m][4], &k[m][5]) == 6;
    }
    const char *condiment = strstr(text, "let first: Condiment = u(\"condiment\") < ");
    parsed += condiment && sscanf(condiment, "let first: Condiment = u(\"condiment\") < %f ? .ketchup : .mustard", &threshold) == 1;
    CHECK(parsed == 5, "the four marks' literals and the condiment's split read from the Swift (%d)", parsed);
    free(text);
    if (parsed != 5) {
        return;
    }
    sc_stadium_parameters p = stadium();
    int off = 0, firsts[2] = {0, 0}, streaks = 0;
    for (int figure = 0; figure < 192; figure += 3) {
        for (int hit = 0; hit < 3; hit++) {
            sc_delivery_id id = {hit, 100 + 41 * figure + 389 * hit, figure % 3};
            sc_mark marks[SC_RESIDUE_MARKS_PER_SET];
            sc_residue_layout(p.seed, figure, hit, id, marks);
            int64_t index = (int64_t)figure * 1024 + id.tick % 1000;
            const region_list *cheeks = &residue_lists[0], *fronts = &residue_lists[1], *uppers = &residue_lists[2], *lows = &residue_lists[3];
            int face = residue_pick(p.seed, index, cheeks->regions, cheeks->count, "face");
            int chest = residue_pick(p.seed, index, fronts->regions, fronts->count, "chest");
            int others[5], n = 0;
            for (int i = 0; i < uppers->count; i++) {
                if (uppers->regions[i] != chest) {
                    others[n++] = uppers->regions[i];
                }
            }
            int second = residue_pick(p.seed, index, others, n, "second");
            int low = residue_pick(p.seed, index, lows->regions, lows->count, "low");
            int first = residue_unit(p.seed, index, "condiment") < threshold ? SC_CONDIMENT_KETCHUP : SC_CONDIMENT_MUSTARD;
            int other = first == SC_CONDIMENT_KETCHUP ? SC_CONDIMENT_MUSTARD : SC_CONDIMENT_KETCHUP;
            const int regions[4] = {face, chest, second, low}, condiments[4] = {first, SC_CONDIMENT_KETCHUP, SC_CONDIMENT_MUSTARD, other};
            const bool streak[4] = {false, true, residue_unit(p.seed, index, "sk") < 0.5f, hit % 2 == 1};
            firsts[first == SC_CONDIMENT_KETCHUP]++;
            for (int m = 0; m < 4; m++) {
                char channel[4] = {keys[m][0], 'u', 0, 0};
                float u = residue_unit(p.seed, index, channel);
                channel[1] = 'v';
                float v = residue_unit(p.seed, index, channel);
                channel[1] = 's';
                float sz = residue_unit(p.seed, index, channel);
                channel[1] = 'a';
                float a = residue_unit(p.seed, index, channel);
                off += marks[m].region != regions[m] || marks[m].condiment != condiments[m] || marks[m].streak != streak[m];
                off += marks[m].u != u * k[m][0] - k[m][1] || marks[m].v != v * k[m][2] - k[m][3] || marks[m].size != k[m][4] + k[m][5] * sz ||
                       marks[m].angle != a * 3.14159250f;
                streaks += marks[m].streak;
            }
        }
    }
    CHECK(off == 0, "every mark's region, condiment, streak, place, size and turn is the Swift's formula (%d off)", off);
    CHECK(firsts[0] > 0 && firsts[1] > 0 && streaks > 0, "both condiments lead and streaks occur over the sample");
}

/// Delivery.make's grip: Variation.pick over a wave, by the shot's tick and the event's place among the tick's events.
static void the_grip_is_the_swifts_pick(void) {
    sc_stadium_parameters p = stadium();
    sc_game g;
    sc_game_init(&g, &p);
    sc_input none = sc_input_none();
    sc_snapshot s = sc_game_step(&g, &none);
    int off = 0, seen[SC_DELIVERY_PER_WAVE] = {0};
    for (int tick = 100; tick < 900; tick += 7) {
        for (int ordinal = 0; ordinal < 3; ordinal++) {
            s.tick = tick;
            sc_ride_event e;
            memset(&e, 0, sizeof e);
            e.kind = SC_EVENT_FIRED, e.item = SC_ITEM_HOT_DOG, e.figure = 40 + ordinal, e.part = 0;
            sc_delivery d;
            if (!sc_delivery_make(&e, ordinal, &s, 0, p.seed, &p, g.figures, g.figure_count, &d)) {
                off++;
                continue;
            }
            int grip = sc_variation_pick(SC_DELIVERY_PER_WAVE, p.seed, "prop.hotDog", (int64_t)tick * 8 + ordinal, "grip");
            off += d.grip_position != grip;
            seen[grip]++;
        }
    }
    CHECK(off == 0 && seen[0] && seen[1] && seen[2] && seen[3], "the grip piece is the Swift's pick, and every position is picked (%d off)", off);
    CHECK(swift_occurrences("Sources/StadiumKit/Skin/SkinRole.swift", "propHotDog = \"prop.hotDog\"") == 1, "the role is the Swift's prop.hotDog");
    sc_game_free(&g);
}

/// Delivery.make's requester and departure: the live request's figure, unless the shot is the phone visit's own.
static void the_requester_is_the_live_request_unless_the_shot_is_the_visits(void) {
    sc_stadium_parameters p = stadium();
    sc_game g;
    sc_game_init(&g, &p);
    sc_input none = sc_input_none();
    sc_snapshot s = sc_game_step(&g, &none);
    s.tick = 500;
    sc_ride_event e;
    memset(&e, 0, sizeof e);
    e.kind = SC_EVENT_FIRED, e.item = SC_ITEM_HOT_DOG, e.figure = 61, e.part = 0;
    sc_incident asked;
    memset(&asked, 0, sizeof asked);
    asked.figure = 60, asked.symbol = SC_SYMBOL_HOT_DOG, asked.start = 520, asked.end = 580, asked.locked = 1, asked.lock_tick = -1;
    asked.item = SC_ITEM_HOT_DOG, asked.shot = -1, asked.ended = -1, asked.result = -1;
    sc_interlude visit;
    memset(&visit, 0, sizeof visit);
    visit.fan = 61, visit.number = 1, visit.phase = SC_INTERLUDE_BROWSING, visit.k = 1, visit.shot = -1, visit.zoom = sc_fixed_from_double(1);
    struct {
        bool incident, ended, visit;
        int visit_shot, requester;
        bool departure;
    } cases[6] = {
        {false, false, false, -1, -1, false}, // no request: nobody asked
        {true, false, false, -1, 60, false},  // a live request: its figure asked
        {true, true, false, -1, -1, false},   // a request that has ended is not live
        {true, false, true, -1, 60, false},   // a visit on screen whose shot is not this one
        {true, false, true, 500, -1, true},   // the visit's own shot: a departure, nobody asked
        {false, false, true, 500, -1, true},
    };
    int off = 0;
    for (int c = 0; c < 6; c++) {
        sc_snapshot k = s;
        k.ride.has_incident = cases[c].incident;
        k.ride.incident = asked;
        if (cases[c].ended) {
            k.ride.incident.ended = 490;
        }
        k.ride.interlude.has_on = cases[c].visit;
        k.ride.interlude.on = visit;
        k.ride.interlude.on.shot = cases[c].visit_shot;
        sc_delivery d;
        bool made = sc_delivery_make(&e, 0, &k, 0, p.seed, &p, g.figures, g.figure_count, &d);
        off += !made || d.requester != cases[c].requester || d.departure != cases[c].departure || d.recipient != 61;
    }
    // A request whose shot is this tick still counts after it ends at the shot (incident.shot == s.tick || isLive).
    sc_snapshot k = s;
    k.ride.has_incident = true;
    k.ride.incident = asked;
    k.ride.incident.shot = 500, k.ride.incident.ended = 500;
    sc_delivery d;
    off += !sc_delivery_make(&e, 0, &k, 0, p.seed, &p, g.figures, g.figure_count, &d) || d.requester != 60;
    // A miss has no recipient and no part.
    e.figure = -1, e.part = 2;
    off += !sc_delivery_make(&e, 0, &s, 0, p.seed, &p, g.figures, g.figure_count, &d) || d.recipient != -1 || d.part != -1;
    CHECK(off == 0, "the requester is the live request's figure, the departure the visit's own shot (%d off)", off);
    sc_game_free(&g);
}

/// StadiumPresenter.consume: finished deliveries leave, then the oldest beyond maximumDeliveries.
static void the_presenter_keeps_the_newest_six(void) {
    fired_at fired[8];
    for (int i = 0; i < 8; i++) {
        fired[i] = hit(110 + 2 * i, 40 + i, 0);
    }
    run r;
    synthetic(&r, fired, 8, NULL, 0, NULL, 100, 300);
    sc_presenter pr;
    presenter_for(&pr, &r, 0);
    int off = 0, most = 0;
    for (int i = 0; i < r.count; i++) {
        consume(&pr, &r, i);
        int tick = r.snapshots[i].tick;
        most = pr.delivery_count > most ? pr.delivery_count : most;
        if (tick == 124) {
            off += pr.delivery_count != SC_PRESENTER_DELIVERIES;
            for (int k = 0; k < pr.delivery_count; k++) {
                off += pr.deliveries[k].id.tick != 114 + 2 * k;
            }
        }
    }
    CHECK(off == 0 && most == SC_PRESENTER_DELIVERIES, "the six newest stay, oldest first (%d off, at most %d)", off, most);
    CHECK(pr.delivery_count == 0, "and every one leaves when it finishes");
    sc_presenter_free(&pr);
    run_free(&r);
}

// MARK: B07 · the phone visit's delivery, and marks through a session

static void advance(sc_session *s, int n) {
    sc_input none = sc_input_none();
    for (int i = 0; i < n; i++) {
        sc_session_advance_with(s, &none);
    }
}

static void the_phone_visit_delivers_once_without_a_request_result(void) {
    sc_stadium_parameters p = stadium();
    sc_session s;
    sc_session_init(&s, &p);
    advance(&s, 4414 - s.snapshot.tick);
    const sc_interlude_snapshot *in = &s.snapshot.ride.interlude;
    CHECK(in->has_on && sc_interlude_is_browsing(&in->on) && in->on.fan == 153, "fan 153 is browsing at 4414");
    sc_ride_tally tally = s.snapshot.ride.tally;
    bool had_result = s.snapshot.ride.has_last_result;
    sc_alarm_result result = s.snapshot.ride.last_result;
    int completed = in->count;
    sc_session_done(&s);
    sc_session_advance(&s);
    CHECK(fired_to(&s.snapshot, -1, 153) == 1 && fired_to(&s.snapshot, -1, -2) == 1, "Done sends one item, to fan 153");
    const sc_delivery *d = s.presenter.delivery_count ? &s.presenter.deliveries[s.presenter.delivery_count - 1] : NULL;
    CHECK(s.presenter.delivery_count == 1 && d && d->departure && d->recipient == 153 && d->requester == -1,
          "one delivery, the departure's, to fan 153 and no requester");
    advance(&s, SC_DELIVERY_MARK_AGE);
    sc_mark m[SC_RESIDUE_MAX_MARKS];
    CHECK(marked_count(&s.presenter) == 1 && sc_residue_marks(&s.presenter.residue, 153, m) == SC_RESIDUE_MARKS_PER_SET, "fan 153 alone is marked");
    advance(&s, 4565 - s.snapshot.tick);
    // PersonTests has count == completed + 1 here, but `completed` is read during the visit, and the game counts a visit
    // as it begins (Game.swift's interludeCount += 1 beside Interlude(fan:number:...)): the count stays as it was.
    CHECK(!s.snapshot.ride.interlude.has_on && s.snapshot.ride.interlude.count == completed, "the visit ends, counted once, as it began");
    CHECK(s.snapshot.ride.tally.served == tally.served && s.snapshot.ride.tally.points == tally.points &&
              s.snapshot.ride.has_last_result == had_result && memcmp(&s.snapshot.ride.last_result, &result, sizeof result) == 0,
          "no new request result, no points");
    CHECK(sc_residue_hits(&s.presenter.residue, 153) == 1, "one hit");
    sc_session_free(&s);
}

/// StadiumScript.Hand through the session's finger, as the Swift tests play it (at the game's tick, the one it steps
/// next); stops when `until` holds.
static void play(sc_session *s, sc_hand *h, int most, bool (*until)(const sc_session *)) {
    for (int i = 0; i < most; i++) {
        sc_input in = sc_hand_input(h, &s->game, s->game.tick);
        double x = sc_fixed_to_double(in.finger.x), y = sc_fixed_to_double(in.finger.y);
        switch (in.finger.phase) {
        case SC_TOUCH_BEGAN: sc_session_finger_began(s, x, y); break;
        case SC_TOUCH_MOVED: sc_session_finger_moved(s, x, y); break;
        case SC_TOUCH_ENDED: sc_session_finger_ended(s, x, y); break;
        case SC_TOUCH_CANCELLED: sc_session_finger_cancelled(s); break;
        default: break;
        }
        sc_input_free(&in);
        sc_session_advance(s);
        if (until(s)) {
            return;
        }
    }
}

static bool has_result(const sc_session *s) { return s->snapshot.ride.has_last_result; }

static float nearest_part(const fc_part *parts, int n, sc_v3f p) {
    float best = 1;
    for (int i = 0; i < n; i++) {
        float r = parts[i].radii[0] > parts[i].radii[1] ? parts[i].radii[0] : parts[i].radii[1];
        r = parts[i].radii[2] > r ? parts[i].radii[2] : r;
        float d = dist3(v3(parts[i].centre), p) - r;
        best = d < best ? d : best;
    }
    return best;
}

static void marks_follow_one_individual_and_play_again_clears_them(void) {
    const sc_cast_package *field = test_cast_package(0);
    if (!field) {
        return;
    }
    sc_stadium_parameters p = stadium();
    sc_session s;
    sc_session_init(&s, &p);
    sc_hand h;
    sc_hand_init(&h, SC_HAND_RIGHT);
    play(&s, &h, 3000, has_result);
    int recipient = -1;
    for (int e = 0; e < s.snapshot.ride.event_count && recipient < 0; e++) {
        const sc_ride_event *ev = &s.snapshot.ride.events[e];
        recipient = ev->kind == SC_EVENT_FIRED && ev->item == SC_ITEM_HOT_DOG && ev->figure >= 0 ? ev->figure : -1;
    }
    CHECK(recipient >= 0, "the right hand serves someone");
    if (recipient < 0) {
        sc_session_free(&s);
        return;
    }
    sc_people people;
    sc_people_make(&people, field, &s.parameters, s.game.figures, s.game.figure_count);
    const sc_cast_member *member = sc_crowd_cast_member(&people.cast, recipient);
    int twin = -1;
    for (int i = 0; i < people.cast.count && twin < 0; i++) {
        const sc_cast_member *m = &people.cast.members[i];
        twin = m->index != recipient && m->role == member->role && m->variant == member->variant ? m->index : -1;
    }
    advance(&s, SC_DELIVERY_MARK_AGE);
    sc_mark marks[SC_RESIDUE_MAX_MARKS], none[SC_RESIDUE_MAX_MARKS];
    int n = sc_residue_marks(&s.presenter.residue, recipient, marks);
    CHECK(n == SC_RESIDUE_MARKS_PER_SET && twin >= 0 && sc_residue_marks(&s.presenter.residue, twin, none) == 0 && marked_count(&s.presenter) == 1,
          "the recipient alone is marked; another instance of the same variant stays clean");
    // The same marks attach to the same individual in every pose a view can show.
    static const int poses[5] = {FC_POSE_SEATED, FC_POSE_REQUEST, FC_POSE_RECEIVING, FC_POSE_STRUCK, FC_POSE_PHONE};
    int floating = 0;
    for (int k = 0; k < 5; k++) {
        sc_person_key key;
        memset(&key, 0, sizeof key);
        key.role = member->role, key.variant = member->variant, key.wheelchair = member->wheelchair;
        key.state.pose = poses[k], key.state.signal = FC_SIGNAL_PENSIVE;
        sc_depiction d;
        if (!sc_spectator_depiction(&people, recipient, &key, &d)) {
            floating++;
            continue;
        }
        fc_part parts[SC_DEPICTION_PARTS];
        int count = sc_depiction_parts(&d, parts, SC_DEPICTION_PARTS, NULL);
        for (int i = 0; i < n; i++) {
            sc_frame place;
            floating += !sc_figure_mark(&marks[i], &d, parts, count, &place) || !(nearest_part(parts, count, place.origin) < 0.02f);
        }
    }
    CHECK(floating == 0, "no mark floats off the body in any pose (%d)", floating);
    advance(&s, 600);
    sc_mark later[SC_RESIDUE_MAX_MARKS];
    int nl = sc_residue_marks(&s.presenter.residue, recipient, later);
    CHECK(same_marks(later, nl, marks, n) || sc_residue_hits(&s.presenter.residue, recipient) > 1, "the marks stay");
    int generation = s.presenter.generation;
    sc_session_play_again(&s, p.seed);
    CHECK(marked_count(&s.presenter) == 0 && s.presenter.delivery_count == 0 && s.presenter.generation == generation + 1,
          "play again clears the deliveries and the residue");
    sc_people_free(&people);
    sc_session_free(&s);
}

void test_fans_deliveries(void) {
    schedule_matches_the_library_and_the_count_table();
    the_second_delivery_takes_the_hand();
    the_first_completed_marks_persist();
    two_people_are_marked_at_their_own_age();
    one_served_hot_dog_arrives_in_four_waves();
    only_an_actual_recipient_is_marked_in_every_scripted_run();
    misses_and_single_items_leave_no_residue();
    a_wrong_recipient_or_early_catch_marks_whoever_the_food_reached();
    the_presentation_rebuilds_the_same_from_any_tick();
    overlapping_deliveries_share_one_hand();
    residue_is_one_red_streak_and_a_pair_of_yellow_drops();
    the_layout_is_the_swifts_formula();
    the_grip_is_the_swifts_pick();
    the_requester_is_the_live_request_unless_the_shot_is_the_visits();
    the_presenter_keeps_the_newest_six();
    the_phone_visit_delivers_once_without_a_request_result();
    marks_follow_one_individual_and_play_again_clears_them();
}

// MARK: Where the world draws them

static const sc_person *first_of(const sc_cast_package *pkg, int role) { return pkg->count[role] > 0 ? &pkg->people[role][0] : NULL; }

static void seated(sc_depiction *d, const sc_person *person, int pose) {
    sc_person_state st;
    memset(&st, 0, sizeof st);
    st.pose = pose, st.signal = FC_SIGNAL_PENSIVE;
    sc_stadium_parameters p = stadium();
    sc_depiction_seated(d, person, false, &st, (float)sc_fixed_to_double(p.stands.head_height), NULL);
}

static void arrivals_lie_at_varied_angles_and_turn_into_them_without_a_roll(void) {
    const sc_cast_package *field = test_cast_package(0);
    const sc_person *v = field ? first_of(field, SC_ROLE_ADULT) : NULL;
    if (!v) {
        return;
    }
    sc_depiction d, stacked;
    seated(&d, v, FC_POSE_RECEIVING);
    sc_person flat = *v;
    flat.stacked = true;
    stacked = d;
    stacked.person = &flat;
    int off = 0;
    bool turns[361] = {false};
    int distinct_turns = 0;
    for (int i = 0; i < SC_DELIVERY_PIECES; i++) {
        sc_frame a = sc_figure_slot(i, &d), b = sc_figure_slot(i, &stacked);
        // Shapes keeps its slot positions and shares the turns: the same frame from the same skeleton.
        off += !(dist3(a.origin, b.origin) < 1e-4f && dist3(a.x, b.x) < 1e-4f && dist3(a.y, b.y) < 1e-4f);
        off += !(fabsf(sqrtf(dot3(a.x, a.x)) - 1) < 1e-4f && fabsf(dot3(a.x, a.y)) < 1e-4f);
        int turn = (int)lroundf(atan2f(a.x.z, a.x.x) * 180 / 3.14159250f) + 180;
        if (turn >= 0 && turn <= 360 && !turns[turn]) {
            turns[turn] = true;
            distinct_turns++;
        }
    }
    CHECK(off == 0, "Shapes' slots are the library's frames from the same skeleton");
    CHECK(distinct_turns >= 12, "the pile reads as loose food, not parallel units (%d turns)", distinct_turns);
    sc_v3f from = sc_v3f_make(4, 1.9f, -6);
    int rolled = 0, jumped = 0;
    for (int i = 0; i < SC_DELIVERY_PIECES; i++) {
        sc_frame slot = sc_figure_slot(i, &d);
        sc_frame rest = sc_delivery_rest(from, &slot, i / 4, i % 4);
        bool has_last = false;
        sc_frame last;
        for (int tick = 0; tick < SC_DELIVERY_TRAVEL; tick++) {
            float k = (float)tick / (float)SC_DELIVERY_TRAVEL;
            sc_frame path = sc_delivery_travel(from, rest.origin, i / 4, i % 4, k);
            sc_frame placed = sc_delivery_settle(&path, &rest, k);
            if (k < 0.75f) {
                off += !(dist3(placed.x, path.x) < 1e-5f && dist3(placed.origin, path.origin) < 1e-6f);
            }
            if (has_last) {
                jumped += !(dot3(last.x, placed.x) > cosf(3.14159250f / 6));
            }
            last = placed;
            has_last = true;
        }
        rolled += !(dot3(last.x, rest.x) > cosf(3.14159250f / 18));
    }
    CHECK(off == 0 && jumped == 0 && rolled == 0, "each unit follows its path, turns into its rest without a jump, and lands without a roll");
}

static void the_delivered_item_rests_on_the_receiving_palm(void) {
    for (int which = 0; which < 2; which++) {
        const sc_cast_package *pkg = test_cast_package(which);
        if (!pkg) {
            continue;
        }
        int off = 0, checked = 0;
        for (int role = SC_ROLE_CHILD; role <= SC_ROLE_OLDER_ADULT; role++) {
            for (int i = 0; i < pkg->count[role]; i++) {
                const sc_person *v = &pkg->people[role][i];
                sc_depiction d;
                seated(&d, v, FC_POSE_RECEIVING);
                fc_part parts[SC_DEPICTION_PARTS];
                int n = sc_depiction_parts(&d, parts, SC_DEPICTION_PARTS, NULL);
                const fc_part *palm = NULL, *thumb = NULL;
                for (int k = 0; k < n; k++) {
                    palm = !palm && strcmp(parts[k].name, "hand") == 0 ? &parts[k] : palm;
                    thumb = !thumb && strcmp(parts[k].name, "thumb") == 0 ? &parts[k] : thumb;
                }
                sc_frame g = sc_figure_grip(&d, parts, n);
                checked++;
                if (!palm) {
                    off++;
                    continue;
                }
                if (v->stacked) {
                    // Shapes keeps its grip across the palm.
                    sc_v3f point = sc_v3f_make(palm->centre[0] + palm->ay[0] * (0.4f * palm->radii[1]), palm->centre[1] + palm->ay[1] * (0.4f * palm->radii[1]),
                                               palm->centre[2] + palm->ay[2] * (0.4f * palm->radii[1]));
                    off += !(dist3(g.origin, point) < 1e-6f);
                    continue;
                }
                // The item's centre stands off the palm's face by FC_GRIP_LIFT, inside the palm's outline across it.
                sc_v3f o = sub3(g.origin, v3(palm->centre));
                off += !(fabsf(fabsf(dot3(o, v3(palm->az))) - (palm->radii[2] + FC_GRIP_LIFT)) < 1e-4f);
                float u = dot3(o, v3(palm->ax)) / palm->radii[0], w = dot3(o, v3(palm->ay)) / palm->radii[1];
                off += !(sqrtf(u * u + w * w) <= 1);
                // The thumb lies in the palm's plane, beyond the hot dog's 56 mm half depth from the item's centre.
                off += !thumb || !(fabsf(dot3(sub3(v3(thumb->centre), g.origin), g.z)) > 0.056f);
                // And it is the library's grip (fc_figure_grip), an independent port of the same Swift.
                fc_placement lib;
                fc_figure_grip(parts, n, &d.skeleton, &lib);
                off += !(dist3(g.origin, v3(lib.centre)) < 1e-5f && dist3(g.x, v3(lib.ax)) < 1e-5f && dist3(g.y, v3(lib.ay)) < 1e-5f &&
                         dist3(g.z, v3(lib.az)) < 1e-5f);
            }
        }
        CHECK(off == 0 && checked > 0, "%s: the delivered item rests on the receiving palm, the thumb beside it (%d of %d off)", which ? "shapes" : "field",
              off, checked);
    }
}

/// The ports held to the library where it has the same functions: the lob, and Field's marks.
static void the_ports_are_the_librarys(void) {
    float worst = 0;
    for (int i = 0; i < 64; i++) {
        float a[3] = {(float)(i % 7) - 3, 1.5f + (float)(i % 3) * 0.3f, (float)(i % 5) - 9};
        float b[3] = {a[0] + 20 - (float)i, a[1] + 6 + (float)(i % 4), a[2] - 30 + (float)(i % 9)};
        for (int t = 0; t <= 30; t++) {
            float k = (float)t / 30;
            sc_frame f = sc_delivery_travel(v3(a), v3(b), i % 4, (i / 4) % 4, k);
            fc_placement lib;
            fc_delivery_travel(a, b, i % 4, (i / 4) % 4, k, &lib);
            float d = dist3(f.origin, v3(lib.centre)) + dist3(f.x, v3(lib.ax)) + dist3(f.y, v3(lib.ay));
            worst = d > worst ? d : worst;
        }
    }
    // The library's pi is the double's rounded to float, the Swift's Float.pi one ulp below it.
    CHECK(worst < 1e-5f, "DeliveryArt.travel is the library's lob to within 10 micrometres (%g)", worst);
    const sc_cast_package *field = test_cast_package(0);
    if (!field) {
        return;
    }
    int off = 0, checked = 0;
    sc_stadium_parameters p = stadium();
    for (int role = SC_ROLE_CHILD; role <= SC_ROLE_OLDER_ADULT; role++) {
        for (int i = 0; i < field->count[role]; i++) {
            static const int poses[3] = {FC_POSE_SEATED, FC_POSE_RECEIVING, FC_POSE_STRUCK};
            for (int k = 0; k < 3; k++) {
                sc_depiction d;
                seated(&d, &field->people[role][i], poses[k]);
                fc_part parts[SC_DEPICTION_PARTS];
                int n = sc_depiction_parts(&d, parts, SC_DEPICTION_PARTS, NULL);
                for (int h = 0; h < 6; h++) {
                    sc_delivery_id id = {0, 200 + 13 * h + i, 0};
                    sc_mark marks[SC_RESIDUE_MARKS_PER_SET];
                    sc_residue_layout(p.seed, 40 + h + i, h, id, marks);
                    for (int m = 0; m < SC_RESIDUE_MARKS_PER_SET; m++) {
                        sc_frame ours;
                        fc_placement lib;
                        bool a = sc_figure_mark(&marks[m], &d, parts, n, &ours);
                        bool b = fc_figure_mark(marks[m].region, marks[m].u, marks[m].v, marks[m].angle, parts, n, &d.person->build, &d.skeleton, &lib) != 0;
                        checked++;
                        off += a != b || (a && !(dist3(ours.origin, v3(lib.centre)) < 1e-5f && dist3(ours.x, v3(lib.ax)) < 1e-5f &&
                                                 dist3(ours.y, v3(lib.ay)) < 1e-5f && dist3(ours.z, v3(lib.az)) < 1e-5f));
                    }
                }
            }
        }
    }
    CHECK(off == 0 && checked > 0, "FigureAnchoring.mark is the library's on every Field spectator (%d of %d differ)", off, checked);
}

static bool inside(sc_v2f q, const sc_v2f *region, int n) {
    for (int i = 0; i < n; i++) {
        sc_v2f a = region[i], b = region[(i + 1) % n];
        if (!((b.x - a.x) * (q.y - a.y) - (b.y - a.y) * (q.x - a.x) >= -1e-5f)) {
            return false;
        }
    }
    return true;
}

static void thought_symbols_stay_inside_the_cloud(void) {
    sc_thought_palette palette = {sc_thought_paper, sc_thought_ink};
    int keys = 0, off = 0;
    sc_thought_key seen[4 * 4 * 12 + 1];
    for (int style = SC_STYLE_ROUNDED; style <= SC_STYLE_STACKED; style++) {
        sc_thought_layout l = sc_thought_layout_make(0);
        sc_v2f region[24];
        int rn = sc_thought_interior(&l, style, region);
        for (int symbol = 0; symbol < 4; symbol++) {
            sc_fan_thought thought = sc_fan_thought_make(0, 300, 390, 300, symbol);
            for (int tick = 0; tick <= 300; tick++) {
                sc_thought_frame frame;
                if (!sc_fan_thought_frame(&thought, tick, &frame)) {
                    off++;
                    continue;
                }
                sc_thought_key key = sc_thought_key_of(&frame);
                bool known = false;
                for (int k = 0; k < keys && !known; k++) {
                    known = sc_thought_key_equal(seen[k], key);
                }
                if (!known && keys < 4 * 4 * 12 + 1) {
                    seen[keys++] = key;
                }
                sc_thought_shape shapes[SC_THOUGHT_SHAPES];
                int n = sc_thought_shapes(key, style, &palette, 0, shapes);
                bool bubble = false;
                for (int s = 0; s < n; s++) {
                    bubble = bubble || shapes[s].layer == SC_THOUGHT_BUBBLE;
                    if (shapes[s].layer != SC_THOUGHT_SYMBOL) {
                        continue;
                    }
                    off += shapes[s].count < 3;
                    for (int q = 0; q < shapes[s].count; q++) {
                        off += !inside(shapes[s].points[q], region, rn);
                    }
                }
                off += !bubble;
            }
        }
    }
    CHECK(off == 0, "every symbol stays inside the cloud through every transition (%d off)", off);
    CHECK(keys <= 4 * 4 * 12, "the mesh cache is bounded independently of the run's length (%d keys)", keys);
}

static void the_cloud_is_one_continuous_fill(void) {
    sc_thought_palette palette = {sc_paint_make(1, 1, 1), sc_paint_make(0, 0, 0)};
    for (int style = SC_STYLE_ROUNDED; style <= SC_STYLE_STACKED; style++) {
        sc_thought_layout l = sc_thought_layout_make(0);
        sc_thought_shape shapes[SC_THOUGHT_SHAPES];
        int n = sc_thought_shapes(sc_thought_key_make(SC_SYMBOL_MUSTARD, SC_SYMBOL_MUSTARD, 0), style, &palette, 0, shapes);
        int backdrops = 0, outside = 0, body = 0, fills = 0;
        const int trail = (int)(sizeof l.trail / sizeof l.trail[0]);
        for (int s = 0; s < n; s++) {
            if (shapes[s].layer != SC_THOUGHT_BUBBLE) {
                continue;
            }
            if (shapes[s].count == 4) {
                float xs[4], ys[4];
                int nx = 0, ny = 0;
                for (int q = 0; q < 4; q++) {
                    bool sx = false, sy = false;
                    for (int k = 0; k < nx; k++) {
                        sx = sx || xs[k] == shapes[s].points[q].x;
                    }
                    for (int k = 0; k < ny; k++) {
                        sy = sy || ys[k] == shapes[s].points[q].y;
                    }
                    if (!sx) {
                        xs[nx++] = shapes[s].points[q].x;
                    }
                    if (!sy) {
                        ys[ny++] = shapes[s].points[q].y;
                    }
                }
                backdrops += nx == 2 && ny == 2;
            }
            if (!sc_paint_equal(shapes[s].paint, palette.fill)) {
                continue;
            }
            fills++;
            sc_v2f c = {0, 0};
            for (int q = 0; q < shapes[s].count; q++) {
                c.x += shapes[s].points[q].x, c.y += shapes[s].points[q].y;
            }
            c.x /= (float)shapes[s].count, c.y /= (float)shapes[s].count;
            bool on_trail = false;
            for (int t = 0; t < trail; t++) {
                on_trail = on_trail || (fabsf(l.trail[t].x - c.x) < 1e-4f && fabsf(l.trail[t].y - c.y) < 1e-4f);
            }
            if (on_trail) {
                continue;
            }
            float ux = (c.x - l.centre.x) / l.radii.x, uy = (c.y - l.centre.y) / l.radii.y;
            outside += !(ux * ux + uy * uy < 1);
            body++;
        }
        CHECK(backdrops == 0, "%s: no axis-aligned backdrop", style ? "stacked" : "rounded");
        CHECK(outside == 0 && body >= 1 && fills == body + trail, "%s: every part of the cloud body overlaps one fill, beside the trail's (%d, %d, %d)",
              style ? "stacked" : "rounded", outside, body, fills);
    }
    sc_thought_layout l = sc_thought_layout_make(0);
    CHECK(l.trail[0].x == 0 && fabsf(l.trail[0].y - l.trail[0].z) < 1e-6f, "the trail's first element sits on the origin");
}

/// FigureAnchoring.top, computed here from the parts for the check.
static float part_top(const fc_part *p) {
    float ex = p->ax[1] * p->radii[0], ey = p->ay[1] * p->radii[1], ez = p->az[1] * p->radii[2];
    return p->shape == 1 ? p->centre[1] + fabsf(ex) + fabsf(ey) + fabsf(ez) : p->centre[1] + sqrtf(ex * ex + ey * ey + ez * ez);
}

static void the_thought_origin_follows_the_visible_crown(void) {
    const sc_cast_package *field = test_cast_package(0);
    if (!field) {
        return;
    }
    static const char *const headwear[] = {"head", "hair", "hair-back", "hair-bun", "hair-side", "hair-top",
                                           "cap",  "cap-band", "cap-brim", "hat", "hat-brim", "headband"};
    static const int poses[5] = {FC_POSE_SEATED, FC_POSE_REQUEST, FC_POSE_RECEIVING, FC_POSE_STRUCK, FC_POSE_PHONE};
    int off = 0, checked = 0, below = 0, below_with_hair = 0;
    float crowns[256];
    int crown_count = 0;
    for (int role = SC_ROLE_CHILD; role <= SC_ROLE_OLDER_ADULT; role++) {
        const sc_person *base = first_of(field, role);
        for (int hair = FC_HAIR_CROP; base && hair <= FC_HAIR_BALD; hair++) {
            for (int accessory = FC_ACCESSORY_NONE; accessory <= FC_ACCESSORY_SCARF; accessory++) {
                sc_person v = *base;
                v.look.hair = hair;
                v.look.accessory = accessory;
                for (int k = 0; k < 5; k++) {
                    sc_depiction d;
                    seated(&d, &v, poses[k]);
                    fc_part parts[SC_DEPICTION_PARTS];
                    int n = sc_depiction_parts(&d, parts, SC_DEPICTION_PARTS, NULL);
                    float top = -9;
                    for (int i = 0; i < n; i++) {
                        for (size_t w = 0; w < sizeof headwear / sizeof headwear[0]; w++) {
                            if (strcmp(parts[i].name, headwear[w]) == 0) {
                                float t = part_top(&parts[i]);
                                top = t > top ? t : top;
                            }
                        }
                    }
                    sc_anchors a;
                    sc_anchors_from_parts(&d, parts, n, &a);
                    // FigureAnchoring.anchors floors the crown at the bare head's top, as RevisionThreePeopleTests has it.
                    float bare = d.skeleton.head[1] + d.person->build.head / 2;
                    checked++;
                    off += !(fabsf(a.crown.y - fmaxf(bare, top)) < 1e-5f) || !(fabsf(a.thought.y - a.crown.y - 0.05f) < 1e-5f);
                    below += top < bare - 1e-5f;
                    below_with_hair += top < bare - 1e-5f && hair != FC_HAIR_BALD;
                    if (poses[k] == FC_POSE_SEATED && crown_count < 256) {
                        bool seen = false;
                        for (int c = 0; c < crown_count; c++) {
                            seen = seen || crowns[c] == a.crown.y;
                        }
                        if (!seen) {
                            crowns[crown_count++] = a.crown.y;
                        }
                    }
                }
            }
        }
    }
    CHECK(off == 0 && checked > 0, "the thought's origin sits 5 cm above the top of every visible head, hair and headwear part (%d of %d off)", off,
          checked);
    // PersonTests expects the crown at the parts' top alone. Only a bald head with no cap or hat, tipped by its pose's nod
    // (lean * 0.4, more when struck or on the phone), has its top below the floor, where that expectation cannot hold.
    CHECK(below_with_hair == 0, "only a bald, tipped head lies below the bare crown (%d of %d cases)", below, checked);
    CHECK(crown_count > 4, "hair and headwear change the visible crown (%d)", crown_count);
}

static bool target_locked(const sc_session *s) {
    const sc_incident *inc = sc_ride_live(&s->snapshot);
    return inc && inc->locked >= 0;
}

static sc_frame aimed_barrel(const sc_session *s, sc_v3f target, bool reduced_motion) {
    sc_cart_look look = {.constructed = true, .reduced_motion = reduced_motion};
    sc_cart_placement placed[SC_CART_PLACEMENTS];
    int n = sc_cart_scene(&s->snapshot, &s->parameters, &look, s->presenter.wheels.roll, s->game.figures, s->game.figure_count, &s->last_flight, placed);
    sc_frame pieces[SC_CART_PIECES] = {0};
    for (int i = 0; i < n; i++) {
        pieces[placed[i].piece] = placed[i].frame;
    }
    sc_frame barrel = pieces[SC_PIECE_BARREL], turret = pieces[SC_PIECE_TURRET];
    sc_v3f delta = sub3(target, barrel.origin);
    CHECK(-dot3(delta, barrel.z) > 0.999999f * sqrtf(dot3(delta, delta)), "the barrel points at the fan in yaw and pitch");
    sc_v3f seat = sub3(pieces[SC_PIECE_WHALEY].origin, turret.origin);
    CHECK(fabsf(dot3(seat, turret.x)) < 1e-5f && fabsf(dot3(seat, turret.z) - 0.6f) < 1e-5f, "Whaley stays in the turning cradle");
    return barrel;
}

static void each_wave_leaves_the_moving_barrel(void) {
    const sc_cast_package *field = test_cast_package(0);
    if (!field) {
        return;
    }
    sc_stadium_parameters p = stadium();
    sc_session s;
    sc_session_init(&s, &p);
    sc_hand h;
    sc_hand_init(&h, SC_HAND_RIGHT);
    play(&s, &h, 3000, target_locked);
    CHECK(target_locked(&s), "the right hand locks onto a fan");
    if (target_locked(&s)) {
        aimed_barrel(&s, sc_scene(sc_figure_head(&s.game.figures[s.snapshot.ride.incident.figure])), false);
    }
    play(&s, &h, 3000, has_result);
    CHECK(s.presenter.delivery_count == 1 && s.last_flight.item == SC_ITEM_HOT_DOG, "one hot dog volley");
    sc_people people;
    sc_people_make(&people, field, &s.parameters, s.game.figures, s.game.figure_count);
    sc_v3f tips[SC_DELIVERY_WAVES];
    for (int age = 0; age < sc_delivery_start(SC_DELIVERY_WAVES) && s.presenter.delivery_count == 1; age++) {
        const sc_delivery *d = &s.presenter.deliveries[0];
        int wave = age / SC_DELIVERY_WAVE_DELAY, phase = age % SC_DELIVERY_WAVE_DELAY;
        CHECK(sc_cannon_pulse_age(&s.last_flight, s.snapshot.tick) == phase, "one impulse for each wave");
        sc_frame barrel = aimed_barrel(&s, d->away, false), steady = aimed_barrel(&s, d->away, true);
        float kick = dot3(sub3(barrel.origin, steady.origin), steady.z);
        if (phase == 0) {
            CHECK(kick == 0, "the barrel is back at full extension at launch");
            tips[wave] = sc_frame_point(&barrel, sc_v3f_make(0, 0, -0.5f));
            CHECK(wave == 0 || dist3(tips[wave], tips[wave - 1]) > 0.01f, "the cart moves between waves");
            sc_piece_placement pieces[SC_DELIVERY_PIECES];
            int count = sc_people_deliveries(&people, &s.presenter, &s.snapshot, false, pieces, SC_DELIVERY_PIECES);
            int at_tip = 0;
            for (int i = 0; i < count; i++) {
                at_tip += pieces[i].id.wave == wave && dist3(pieces[i].frame.origin, tips[wave]) < 1e-5f;
            }
            CHECK(at_tip == SC_DELIVERY_PER_WAVE, "wave %d starts at the drawn lip", wave);
        } else {
            CHECK(kick > 0, "the barrel recoils along its axis unless motion is reduced");
        }
        for (int w = 0; w <= wave; w++) {
            CHECK(dist3(d->launch[w], tips[w]) < 1e-5f, "wave %d keeps its own world origin", w);
        }
        advance(&s, 1);
    }
    CHECK(sc_cannon_pulse_age(&s.last_flight, s.snapshot.tick) == -1, "the cannon stops while the volley is still in flight");
    sc_flight single = s.last_flight;
    single.item = SC_ITEM_BUN;
    CHECK(sc_cannon_pulse_age(&single, single.tick) == 0 && sc_cannon_pulse_age(&single, single.tick + SC_DELIVERY_WAVE_DELAY) == -1,
          "a standalone item gives one pulse");
    sc_people_free(&people);
    sc_session_free(&s);
}

static void reduced_motion_stills_the_loose_pieces_but_keeps_every_arrival(void) {
    const sc_cast_package *field = test_cast_package(0);
    if (!field) {
        return;
    }
    sc_stadium_parameters p = stadium();
    sc_session s;
    sc_session_init(&s, &p);
    sc_hand h;
    sc_hand_init(&h, SC_HAND_RIGHT);
    play(&s, &h, 3000, has_result);
    CHECK(s.presenter.delivery_count > 0, "the served request's delivery is under way");
    sc_people people;
    sc_people_make(&people, field, &s.parameters, s.game.figures, s.game.figure_count);
    int compared = 0, spun = 0, off = 0;
    for (int t = 0; t < SC_DELIVERY_CLEANUP_AGE + 4; t++) {
        sc_piece_placement a[SC_PEOPLE_PIECES], b[SC_PEOPLE_PIECES];
        int na = sc_people_deliveries(&people, &s.presenter, &s.snapshot, false, a, SC_PEOPLE_PIECES);
        int nb = sc_people_deliveries(&people, &s.presenter, &s.snapshot, true, b, SC_PEOPLE_PIECES);
        off += na != nb;
        for (int i = 0; i < na && i < nb; i++) {
            off += !(sc_delivery_id_equal(a[i].id.delivery, b[i].id.delivery) && a[i].id.wave == b[i].id.wave && a[i].id.position == b[i].id.position);
            off += !(dist3(a[i].frame.origin, b[i].frame.origin) < 1e-5f);
            spun += dist3(a[i].frame.x, b[i].frame.x) > 1e-4f;
        }
        compared += na;
        advance(&s, 1);
    }
    CHECK(off == 0 && compared > 0, "the same pieces in the same order, places and phases (%d off of %d)", off, compared);
    CHECK(spun > 0, "only the falling pieces' spin differs");
    sc_people_free(&people);
    sc_session_free(&s);
}

static void the_delivery_owns_whaleys_gaze_until_its_final_arrival(void) {
    sc_stadium_parameters p = stadium();
    sc_game g;
    sc_game_init(&g, &p);
    sc_input none = sc_input_none();
    sc_snapshot s = sc_game_step(&g, &none);
    s.ride.has_last_throw = false;
    s.ride.pitcher.has_throw = false;
    sc_v3f from = sc_camera_muzzle(&s.car, &p), to = sc_v3f_make(from.x + 20, from.y + 6, from.z - 30);
    static const int items[2] = {SC_ITEM_HOT_DOG, SC_ITEM_BUN};
    static const int spans[2] = {SC_CANNON_DURATION, SC_DELIVERY_SINGLE_TRAVEL};
    int off = 0;
    for (int k = 0; k < 2; k++) {
        sc_flight flight = {true, 400, from, to, items[k]};
        int ticks[3] = {400, 400 + spans[k] / 2, 400 + spans[k] - 1};
        for (int i = 0; i < 3; i++) {
            s.tick = ticks[i];
            sc_v3f aim;
            off += !(sc_ride_whaley_aim(&s, &p, NULL, 0, &flight, &aim) && aim.x == to.x && aim.y == to.y && aim.z == to.z);
            sc_snapshot phone = s;
            phone.ride.interlude.has_on = true;
            memset(&phone.ride.interlude.on, 0, sizeof phone.ride.interlude.on);
            phone.ride.interlude.on.number = 1, phone.ride.interlude.on.phase = SC_INTERLUDE_BROWSING, phone.ride.interlude.on.k = 1;
            phone.ride.interlude.on.shot = -1, phone.ride.interlude.on.zoom = sc_fixed_from_double(1);
            off += !(sc_ride_whaley_aim(&phone, &p, NULL, 0, &flight, &aim) && aim.x == to.x && aim.y == to.y && aim.z == to.z);
        }
        s.tick = 400 + spans[k];
        sc_v3f aim;
        off += sc_ride_whaley_aim(&s, &p, NULL, 0, &flight, &aim);
    }
    CHECK(off == 0, "the current destination wins until the last arrival, a phone visit included; then the gaze is released (%d off)", off);
    sc_game_free(&g);
}

static bool same_food(const sc_piece_placement *a, int na, const sc_piece_placement *b, int nb) {
    if (na != nb) {
        return false;
    }
    for (int i = 0; i < na; i++) {
        if (!(sc_delivery_id_equal(a[i].id.delivery, b[i].id.delivery) && a[i].id.wave == b[i].id.wave && a[i].id.position == b[i].id.position &&
              a[i].item == b[i].item)) {
            return false;
        }
    }
    return true;
}

// MARK: The presentation's own formulas, written again from the Swift

static sc_frame o_world(const sc_frame *p, const sc_frame *f) {
    sc_frame axes = *f;
    axes.origin = sc_v3f_make(0, 0, 0);
    sc_frame out = {sc_frame_point(f, p->origin), sc_frame_point(&axes, p->x), sc_frame_point(&axes, p->y), sc_frame_point(&axes, p->z)};
    return out;
}

static sc_frame o_slot(const sc_delivery *d, sc_piece_id id, int index, const sc_depiction *r, const sc_frame *f) {
    sc_frame local = sc_figure_slot(index, r);
    sc_frame place = o_world(&local, f);
    return sc_delivery_hot_dogs(d) ? sc_delivery_rest(d->from, &place, id.wave, id.position) : place;
}

static sc_frame o_grip(const sc_delivery *d, sc_piece_id id, const sc_depiction *r, const sc_frame *f) {
    fc_part parts[SC_DEPICTION_PARTS];
    int n = sc_depiction_parts(r, parts, SC_DEPICTION_PARTS, NULL);
    sc_frame local = sc_figure_grip(r, parts, n);
    sc_frame place = o_world(&local, f);
    return sc_delivery_rest(d->from, &place, id.wave, id.position);
}

static sc_frame o_rest(const sc_delivery *d, sc_piece_id id, const sc_depiction *r, const sc_frame *f) {
    if (id.wave == 0 && id.position == d->grip_position && r->state.pose == FC_POSE_RECEIVING) {
        return o_grip(d, id, r, f);
    }
    return o_slot(d, id, sc_piece_index(&id), r, f);
}

/// DeliveryArt.placements written again from the Swift.
static int o_placements(const sc_delivery *d, const sc_piece_view *views, int count, const sc_depiction *r, const sc_frame *f, bool reduced,
                        sc_piece_placement *out) {
    int n = 0;
    bool hot = sc_delivery_hot_dogs(d);
    for (int i = 0; i < count; i++) {
        const sc_piece_view *v = &views[i];
        sc_frame place;
        if (v->kind == SC_PIECE_TRAVELLING) {
            if (!r) {
                place = sc_delivery_travel(d->from, d->away, v->id.wave, v->id.position, v->progress);
            } else {
                sc_frame resting = hot ? o_rest(d, v->id, r, f) : o_slot(d, v->id, sc_piece_index(&v->id), r, f);
                sc_frame path = sc_delivery_travel(d->from, resting.origin, v->id.wave, v->id.position, v->progress);
                place = hot ? sc_delivery_settle(&path, &resting, v->progress) : path;
            }
        } else if (v->kind == SC_PIECE_ATTACHED && r) {
            place = o_slot(d, v->id, v->slot, r, f);
        } else if (v->kind == SC_PIECE_HELD && r) {
            place = o_grip(d, v->id, r, f);
        } else if (v->kind == SC_PIECE_FALLING && r) {
            place = o_slot(d, v->id, v->slot, r, f);
            float t = v->progress * (float)(SC_DELIVERY_CLEANUP_AGE - SC_DELIVERY_MARK_AGE) / 60;
            float drop = 0.5f * SC_DELIVERY_GRAVITY * t * t;
            place.origin.y -= drop < 1.6f ? drop : 1.6f;
            float spin = reduced ? 0 : v->progress * 3.14159250f * 0.8f;
            sc_v3f ax = sc_v3f_make(place.x.x * cosf(spin) + place.y.x * sinf(spin), place.x.y * cosf(spin) + place.y.y * sinf(spin),
                                    place.x.z * cosf(spin) + place.y.z * sinf(spin));
            sc_v3f ay = sc_v3f_make(place.y.x * cosf(spin) - place.x.x * sinf(spin), place.y.y * cosf(spin) - place.x.y * sinf(spin),
                                    place.y.z * cosf(spin) - place.x.z * sinf(spin));
            place.x = ax, place.y = ay;
        } else {
            continue;
        }
        out[n].id = v->id, out[n].item = d->item, out[n].frame = place;
        n++;
    }
    return n;
}

static float frame_gap(const sc_frame *a, const sc_frame *b) {
    return dist3(a->origin, b->origin) + dist3(a->x, b->x) + dist3(a->y, b->y) + dist3(a->z, b->z);
}

static void the_placements_are_the_swifts_composition(void) {
    sc_stadium_parameters p = stadium();
    sc_game g;
    sc_game_init(&g, &p);
    int compared = 0, off = 0, kinds[SC_PIECE_CLEARED + 1] = {0};
    for (int which = 0; which < 2; which++) {
        const sc_cast_package *pkg = test_cast_package(which);
        if (!pkg) {
            continue;
        }
        sc_people people;
        sc_people_make(&people, pkg, &p, g.figures, g.figure_count);
        const sc_cast_member *member = sc_crowd_cast_member(&people.cast, 40);
        sc_frame frame;
        bool framed = member && sc_spectator_frame(&people, 40, &frame);
        CHECK(framed, "fan 40 has a seat to stand the oracle's pieces on");
        for (int item = SC_ITEM_HOT_DOG; framed && item <= SC_ITEM_MUSTARD; item++) {
            sc_delivery d;
            memset(&d, 0, sizeof d);
            d.id.tick = 500, d.item = item, d.recipient = 40, d.part = 0, d.requester = -1, d.grip_position = 2;
            d.from = sc_v3f_make(1, 3, 2), d.away = sc_v3f_make(5, 4, -20);
            static const int poses[2] = {FC_POSE_SEATED, FC_POSE_RECEIVING};
            for (int k = 0; k < 3; k++) {
                sc_depiction r;
                bool known = k < 2;
                if (known) {
                    sc_person_key key;
                    memset(&key, 0, sizeof key);
                    key.role = member->role, key.variant = member->variant, key.wheelchair = member->wheelchair;
                    key.state.pose = poses[k], key.state.signal = FC_SIGNAL_HAPPY;
                    known = sc_spectator_depiction(&people, 40, &key, &r);
                    off += !known;
                }
                for (int age = -1; age <= SC_DELIVERY_CLEANUP_AGE + 1; age++) {
                    for (int holds = 0; holds < 2; holds++) {
                        for (int reduced = 0; reduced < 2; reduced++) {
                            sc_piece_view views[SC_DELIVERY_PIECES];
                            int n = sc_delivery_pieces(&d, d.id.tick + age, holds, views);
                            sc_piece_placement a[SC_DELIVERY_PIECES], b[SC_DELIVERY_PIECES];
                            int na = sc_delivery_placements(&d, views, n, known ? &r : NULL, known ? &frame : NULL, reduced, a, SC_DELIVERY_PIECES);
                            int nb = o_placements(&d, views, n, known ? &r : NULL, known ? &frame : NULL, reduced, b);
                            off += na != nb;
                            for (int i = 0; i < na && i < nb; i++) {
                                off += !(sc_delivery_id_equal(a[i].id.delivery, b[i].id.delivery) && a[i].id.wave == b[i].id.wave &&
                                         a[i].id.position == b[i].id.position && a[i].item == b[i].item && frame_gap(&a[i].frame, &b[i].frame) < 1e-6f);
                            }
                            for (int i = 0; i < n; i++) {
                                kinds[views[i].kind]++;
                            }
                            compared += nb;
                        }
                    }
                }
            }
        }
        sc_people_free(&people);
    }
    CHECK(off == 0 && compared > 0, "every piece, seated or receiving, held or falling, stilled or not, is where DeliveryArt puts it (%d off of %d)", off,
          compared);
    CHECK(kinds[SC_PIECE_TRAVELLING] && kinds[SC_PIECE_ATTACHED] && kinds[SC_PIECE_HELD] && kinds[SC_PIECE_FALLING] && kinds[SC_PIECE_WAITING],
          "the sample holds every kind of piece");
    sc_game_free(&g);
}

static void the_thought_key_is_the_swifts_quantization(void) {
    int off = 0, spinning = 0, steps[12] = {0};
    for (int symbol = 0; symbol < 4; symbol++) {
        sc_fan_thought thought = sc_fan_thought_make(0, 300, 390, 300, symbol);
        for (int tick = 0; tick <= 400; tick++) {
            sc_thought_frame f;
            if (!sc_fan_thought_frame(&thought, tick, &f)) {
                continue;
            }
            sc_thought_key k = sc_thought_key_of(&f);
            int step = (int)(f.progress * 12);
            step = f.spinning ? (11 < (step > 0 ? step : 0) ? 11 : (step > 0 ? step : 0)) : 0;
            off += k.symbol != f.symbol || k.next != (f.spinning ? f.next_symbol : f.symbol) || k.step != step;
            spinning += f.spinning;
            steps[k.step]++;
        }
    }
    for (int step = -3; step <= 15; step++) {
        sc_thought_key k = sc_thought_key_make(1, 2, step);
        off += k.step != (step < 0 ? 0 : step > 11 ? 11 : step) || k.symbol != 1 || k.next != 2;
    }
    int every = 1;
    for (int s = 0; s < 12; s++) {
        every = every && steps[s] > 0;
    }
    CHECK(off == 0 && spinning > 0 && every, "the key is ThoughtArtwork.Key's twelve steps of the reel (%d off)", off);
}

static void the_symbols_ride_the_reel_inside_the_cloud(void) {
    sc_thought_palette palette = {sc_thought_paper, sc_thought_ink};
    int off = 0, outlines = 0, compared = 0;
    for (int style = SC_STYLE_ROUNDED; style <= SC_STYLE_STACKED; style++) {
        sc_thought_layout l = sc_thought_layout_make(0);
        sc_v2f region[24];
        int rn = sc_thought_interior(&l, style, region);
        outlines += rn != (style == SC_STYLE_ROUNDED ? 24 : 8);
        for (int symbol = 0; symbol < 4; symbol++) {
            for (int next = 0; next < 4; next++) {
                for (int step = 0; step < 12; step++) {
                    sc_thought_key key = sc_thought_key_make(symbol, next, step);
                    sc_thought_shape shapes[SC_THOUGHT_SHAPES];
                    int n = sc_thought_shapes(key, style, &palette, 0, shapes);
                    int bubbles = 0;
                    while (bubbles < n && shapes[bubbles].layer == SC_THOUGHT_BUBBLE) {
                        bubbles++;
                    }
                    // Field: the body, six puffs and the two trail puffs, rims first; Shapes: an octagon and two diamonds.
                    static const int field_sizes[9] = {32, 20, 20, 20, 20, 20, 20, 16, 16}, shapes_sizes[3] = {8, 4, 4};
                    const int *sizes = style == SC_STYLE_ROUNDED ? field_sizes : shapes_sizes;
                    int fills = style == SC_STYLE_ROUNDED ? 9 : 3;
                    outlines += bubbles != 2 * fills;
                    for (int b = 0; b < bubbles && b < 2 * fills; b++) {
                        outlines += shapes[b].count != sizes[b % fills];
                    }
                    float progress = (float)step / 12;
                    int slots = step == 0 ? 1 : 2;
                    const int symbols[2] = {symbol, next};
                    const float offsets[2] = {step == 0 ? 0.0f : -progress * SC_THOUGHT_REEL_TRAVEL, (1 - progress) * SC_THOUGHT_REEL_TRAVEL};
                    int at = bubbles;
                    for (int s = 0; s < slots; s++) {
                        sc_thought_shape glyphs[32];
                        int gn = sc_thought_glyph(symbols[s], style, glyphs, 32);
                        for (int q = 0; q < gn; q++) {
                            sc_v2f moved[SC_THOUGHT_POINTS], clipped[SC_THOUGHT_POINTS];
                            for (int k = 0; k < glyphs[q].count; k++) {
                                sc_v2f pt = glyphs[q].points[k];
                                moved[k].x = l.centre.x + pt.x * SC_THOUGHT_SYMBOL_SCALE;
                                moved[k].y = l.centre.y + (pt.y * SC_THOUGHT_SYMBOL_SCALE + offsets[s]);
                            }
                            int kept = sc_thought_clip(moved, glyphs[q].count, region, rn, clipped, SC_THOUGHT_POINTS);
                            if (kept < 3) {
                                continue;
                            }
                            if (at >= n || shapes[at].count != kept || !sc_paint_equal(shapes[at].paint, glyphs[q].paint)) {
                                off++;
                                at++;
                                continue;
                            }
                            for (int k = 0; k < kept; k++) {
                                off += shapes[at].points[k].x != clipped[k].x || shapes[at].points[k].y != clipped[k].y;
                            }
                            at++;
                            compared++;
                        }
                    }
                    off += at != n;
                }
            }
        }
    }
    CHECK(outlines == 0, "the cloud's outlines have the Swift's segments");
    CHECK(off == 0 && compared > 0, "the symbols ride the reel by ThoughtCloud's offsets and are clipped to its interior (%d off of %d)", off, compared);
}

// The fourth symbol is specific to raylib. Keep checking every literal in the three shared glyphs.
static void shared_glyphs(const literal_pair *pair) {
    char *swift = swift_declaration(pair->swift, pair->swift_start);
    char *port = swift_declaration(pair->port, pair->port_start);
    char *star = swift ? strstr(swift, "case .star:") : NULL;
    char *bottle = port ? strstr(port, "case SC_SYMBOL_MUSTARD:") : NULL;
    bool same = false;
    if (star && bottle) {
        *star = *bottle = 0;
        float a[200], b[200];
        int n = swift_decimals(swift, a, 200);
        same = n > 0 && n < 200 && n == swift_decimals(port, b, 200) && !memcmp(a, b, (size_t)n * sizeof(float));
    }
    CHECK(same, "%s: hot dog, baseball and music match the Swift artwork", pair->port_start);
    free(swift);
    free(port);
}

static void mustard_is_a_yellow_squeeze_bottle(void) {
    for (int style = SC_STYLE_ROUNDED; style <= SC_STYLE_STACKED; style++) {
        sc_thought_shape parts[33];
        int n = sc_thought_glyph(SC_SYMBOL_MUSTARD, style, parts, 33);
        bool spout = false, body = false, band = false;
        for (int i = 0; i < n; i++) {
            sc_paint paint = parts[i].paint;
            bool yellow = paint.r > 0.9 && paint.g > 0.7 && paint.b < 0.1;
            for (int k = 0; k < parts[i].count; k++) {
                sc_v2f v = parts[i].points[k];
                spout |= yellow && v.y > 0.8f && fabsf(v.x) < 0.1f;
                body |= yellow && v.y < -0.6f && fabsf(v.x) > 0.3f;
                band |= paint.r > 0.7 && paint.g < 0.2 && v.y < 0 && fabsf(v.x) > 0.35f;
            }
        }
        CHECK(n <= 32 && spout && body && band, "style %d: yellow nozzle, wide base and red band fit the glyph buffer", style);
    }
}

static void the_ports_literals_are_the_swifts(void) {
    const char *cloud = "Sources/StadiumKit/Figures/ThoughtCloud.swift", *thought = "Engine/presentation/src/thought.c";
    const char *anchors = "Sources/StadiumKit/Figures/FigureAnchors.swift", *art = "Sources/StadiumKit/Figures/DeliveryArt.swift";
    const char *fans = "Engine/presentation/src/fans.c";
    const literal_pair glyphs[] = {
        {"Sources/StadiumKit/Model/ThoughtArtwork.swift", "    static func glyph(_ symbol: ThoughtSymbol) -> [Shape] {", thought,
         "static void rounded_glyph(shape_list *l, int symbol) {"},
        {cloud, "    static func glyph(_ symbol: ThoughtSymbol, style: SkinStyle) -> [ThoughtArtwork.Shape] {", thought,
         "static void stacked_glyph(shape_list *l, int symbol) {"},
    };
    shared_glyphs(&glyphs[0]);
    shared_glyphs(&glyphs[1]);
    const literal_pair pairs[] = {
        {cloud, "    static func layout(shift: Float = 0) -> Layout {", thought, "sc_thought_layout sc_thought_layout_make(float shift) {"},
        {cloud, "    static func octagon(_ c: SIMD2<Float>, _ r: SIMD2<Float>) -> [SIMD2<Float>] {", thought, "static int octagon(sc_v2f c, sc_v2f r, sc_v2f *out) {"},
        {cloud, "    static func interior(_ layout: Layout, style: SkinStyle) -> [SIMD2<Float>] {", thought,
         "int sc_thought_interior(const sc_thought_layout *l, int style, sc_v2f out[24]) {"},
        {cloud, "    static func shapes(for key: ThoughtArtwork.Key, style: SkinStyle, palette: ThoughtPalette, shift: Float = 0) -> [ThoughtArtwork.Shape] {",
         thought, "int sc_thought_shapes(sc_thought_key key, int style, const sc_thought_palette *palette, float shift, sc_thought_shape out[SC_THOUGHT_SHAPES]) {"},
        {anchors, "    static func slot(_ index: Int, recipe: FigureRecipe, skeleton s: FigureSkeleton) -> Placement {", fans,
         "sc_frame sc_figure_slot(int index, const sc_depiction *d) {"},
        {anchors, "    static func grip(_ model: FigureModel, skeleton s: FigureSkeleton, style: SkinStyle = .stacked) -> Placement {", fans,
         "sc_frame sc_figure_grip(const sc_depiction *d, const fc_part *parts, int count) {"},
        {anchors, "    static func mark(_ m: Mark, model: FigureModel, recipe: FigureRecipe, skeleton s: FigureSkeleton) -> Placement? {", fans,
         "bool sc_figure_mark(const sc_mark *m, const sc_depiction *d, const fc_part *parts, int count, sc_frame *out) {"},
        {anchors, "    static func surface(_ part: FigurePart, toward dir: SIMD3<Float>) -> (point: SIMD3<Float>, normal: SIMD3<Float>) {", fans,
         "void sc_figure_surface(const fc_part *part, sc_v3f dir, sc_v3f *point, sc_v3f *normal) {"},
        {anchors, "    private static func facing(_ p: SIMD3<Float>, normal n: SIMD3<Float>, angle: Float) -> Placement {", fans,
         "static sc_frame facing(sc_v3f p, sc_v3f n, float angle) {"},
        {art, "    static func travel(from a: SIMD3<Float>, to b: SIMD3<Float>, wave: Int, position: Int, k: Float) -> Placement {", fans,
         "sc_frame sc_delivery_travel(sc_v3f a, sc_v3f b, int wave, int position, float k) {"},
        {art, "    static func placements(_ d: Delivery, pieces: [PieceView], recipient: PersonDepiction?, frame: PersonFrame?,", fans,
         "int sc_delivery_placements(const sc_delivery *d, const sc_piece_view *pieces, int count, const sc_depiction *recipient,"},
        {"Sources/StadiumKit/Figures/PortraitDrawing.swift", "    func arranged(_ marks: [Mark]) -> [Mark] {", "Engine/presentation/src/deliveries.c",
         "int sc_mark_arranged(const sc_mark_style *s, const sc_mark *marks, int count, sc_mark *out, int cap) {"},
        {"Sources/StadiumKit/Figures/PortraitDrawing.swift", "    func outline(_ m: Mark) -> [SIMD2<Float>] {", "Engine/presentation/src/deliveries.c",
         "int sc_mark_outline(const sc_mark_style *s, const sc_mark *m, sc_v2f out[SC_MARK_OUTLINE]) {"},
    };
    swift_literal_parity(pairs, (int)(sizeof pairs / sizeof pairs[0]));
}

/// MarkStyle.arranged written again from the Swift.
static int o_arranged(const sc_mark_style *s, const sc_mark *marks, int count, sc_mark *out) {
    if (!s->streak_and_drops) {
        memcpy(out, marks, sizeof(sc_mark) * (size_t)count);
        return count;
    }
    int n = 0;
    for (int start = 0; start + 2 <= count; start += SC_RESIDUE_MARKS_PER_SET) {
        const sc_mark *face = &marks[start], *chest = &marks[start + 1];
        bool on_face = face->condiment == SC_CONDIMENT_KETCHUP;
        const sc_mark *streak = on_face ? face : chest, *drops = on_face ? chest : face;
        bool streak_face = sc_mark_on_face(streak->region), drops_face = sc_mark_on_face(drops->region);
        sc_mark m = *streak;
        m.condiment = SC_CONDIMENT_KETCHUP, m.streak = true;
        m.size = streak_face ? streak->size * 0.7f : streak->size * 1.1f;
        m.angle = streak_face ? 3.14159250f / 2 + (streak->angle / 3.14159250f - 0.5f) * 3.14159250f / 3 : streak->angle;
        out[n++] = m;
        float spread = drops_face ? 0.12f : 0.2f;
        for (int k = -1; k <= 1; k += 2) {
            sc_mark d = *drops;
            d.condiment = SC_CONDIMENT_MUSTARD, d.streak = false;
            d.u = drops->u + (float)k * spread * cosf(drops->angle);
            d.v = drops->v + (float)k * spread * sinf(drops->angle);
            d.size = drops->size * (drops_face ? 0.5f : 0.4f);
            d.angle = drops->angle + (float)k * 0.5f;
            out[n++] = d;
        }
    }
    return n;
}

/// MarkStyle.outline written again from the Swift.
static int o_outline(const sc_mark_style *s, const sc_mark *m, sc_v2f *out) {
    float along = m->streak ? m->size * 1.6f : m->size, across = m->streak ? m->size * 0.45f : m->size * 0.8f;
    if (s->streak_and_drops && !m->streak && s->style == SC_STYLE_ROUNDED) {
        for (int n = 0; n < 14; n++) {
            float a = (float)n * 2 * 3.14159250f / 14, c = cosf(a) > 0 ? cosf(a) : 0, tail = 1 + 0.75f * c * c * c * c;
            out[n].x = cosf(a) * m->size * tail, out[n].y = sinf(a) * m->size * 0.82f;
        }
        return 14;
    }
    if (s->style == SC_STYLE_ROUNDED) {
        for (int n = 0; n < 12; n++) {
            float a = (float)n * 2 * 3.14159250f / 12, wobble = 1 + 0.12f * sinf(a * 3 + m->u * 5);
            out[n].x = cosf(a) * along * wobble, out[n].y = sinf(a) * across * wobble;
        }
        return 12;
    }
    out[0].x = -along, out[0].y = -across, out[1].x = along, out[1].y = -across;
    out[2].x = along, out[2].y = across, out[3].x = -along, out[3].y = across;
    return 4;
}

/// PeopleScene.mirrorMarks: each arranged mark's outline laid on the body where FigureAnchoring.mark puts it.
static void the_marks_are_drawn_where_the_swift_lays_them(void) {
    sc_stadium_parameters p = stadium();
    sc_game g;
    sc_game_init(&g, &p);
    int off = 0, drawn = 0, styles = 0;
    for (int which = 0; which < 2; which++) {
        const sc_cast_package *pkg = test_cast_package(which);
        if (!pkg) {
            continue;
        }
        sc_people people;
        sc_people_make(&people, pkg, &p, g.figures, g.figure_count);
        for (int plain = 0; plain < 2; plain++) {
            sc_mark_style style = pkg->marks;
            style.streak_and_drops = plain ? false : style.streak_and_drops;
            styles += style.streak_and_drops;
            for (int figure = 30; figure < 46; figure++) {
                const sc_cast_member *member = sc_crowd_cast_member(&people.cast, figure);
                if (!member) {
                    continue;
                }
                sc_presenter pr;
                sc_presenter_init(&pr, 0, p.seed, g.figure_count);
                sc_delivery d;
                memset(&d, 0, sizeof d);
                d.id.tick = 200 + figure, d.item = SC_ITEM_HOT_DOG, d.recipient = figure, d.requester = -1;
                sc_residue_commit(&pr.residue, &d, p.seed);
                sc_mark marks[SC_RESIDUE_MAX_MARKS];
                int count = sc_residue_marks(&pr.residue, figure, marks);
                sc_person_key key;
                memset(&key, 0, sizeof key);
                key.role = member->role, key.variant = member->variant, key.wheelchair = member->wheelchair;
                key.state.pose = figure % 2 ? FC_POSE_STRUCK : FC_POSE_SEATED, key.state.signal = FC_SIGNAL_EXASPERATED;
                sc_depiction dep;
                if (!sc_spectator_depiction(&people, figure, &key, &dep)) {
                    off++;
                    sc_presenter_free(&pr);
                    continue;
                }
                fc_part parts[SC_DEPICTION_PARTS];
                int pn = sc_depiction_parts(&dep, parts, SC_DEPICTION_PARTS, NULL);
                sc_mark arranged[8], ours[8];
                int na = o_arranged(&style, marks, count, arranged), no = sc_mark_arranged(&style, marks, count, ours, 8);
                off += !same_marks(arranged, na, ours, no);
                // The drawing: an outline on each mark's placement, its normal the placement's z.
                sc_cast_package swapped = *pkg;
                swapped.marks = style;
                sc_people with = people;
                with.package = &swapped;
                sc_mark_polygon polygons[SC_PEOPLE_MARKS];
                int np = sc_people_mark_polygons(&with, &pr, figure, &key, polygons, SC_PEOPLE_MARKS);
                int at = 0;
                for (int i = 0; i < na; i++) {
                    sc_frame place;
                    if (!sc_figure_mark(&arranged[i], &dep, parts, pn, &place)) {
                        continue;
                    }
                    sc_v2f outline[SC_MARK_OUTLINE];
                    int k = o_outline(&style, &arranged[i], outline);
                    sc_v2f theirs[SC_MARK_OUTLINE];
                    off += sc_mark_outline(&style, &arranged[i], theirs) != k;
                    for (int j = 0; j < k; j++) {
                        off += theirs[j].x != outline[j].x || theirs[j].y != outline[j].y;
                    }
                    if (at >= np) {
                        off++;
                        continue;
                    }
                    const sc_mark_polygon *q = &polygons[at++];
                    off += q->count != k || q->condiment != arranged[i].condiment || dist3(q->normal, place.z) > 1e-6f;
                    for (int j = 0; j < k && j < q->count; j++) {
                        sc_v3f e = sc_v3f_make(place.origin.x + place.x.x * outline[j].x + place.y.x * outline[j].y,
                                               place.origin.y + place.x.y * outline[j].x + place.y.y * outline[j].y,
                                               place.origin.z + place.x.z * outline[j].x + place.y.z * outline[j].y);
                        off += dist3(q->points[j], e) > 1e-6f;
                    }
                    drawn++;
                }
                off += at != np;
                sc_presenter_free(&pr);
            }
        }
        sc_people_free(&people);
    }
    CHECK(off == 0 && drawn > 0 && styles > 0, "each arranged mark's outline lies where the Swift lays it, in both packages (%d off of %d)", off, drawn);
    sc_game_free(&g);
}

/// PeopleScene.mirrorThought: the crew doll's thought, keyed by its frame, at its thought anchor in the stands.
static void the_thought_shows_over_the_crew_doll(void) {
    const sc_cast_package *field = test_cast_package(0);
    if (!field) {
        return;
    }
    sc_stadium_parameters p = stadium();
    sc_session s;
    sc_session_init(&s, &p);
    sc_people people;
    sc_people_make(&people, field, &s.parameters, s.game.figures, s.game.figure_count);
    int shown = 0, off = 0, figures[4] = {-1, -1, -1, -1}, distinct = 0;
    while (s.snapshot.tick < 2400) {
        advance(&s, 1);
        sc_thought_shown t;
        const sc_incident *inc = sc_ride_crew_doll(&s.snapshot);
        sc_thought_frame frame;
        bool expected = inc && sc_incident_thought(inc, s.snapshot.tick, &frame);
        bool got = sc_people_thought(&people, &s.snapshot, &t);
        off += got != expected;
        if (!got || !expected) {
            continue;
        }
        shown++;
        sc_person_key key;
        sc_depiction d;
        sc_frame placed;
        sc_anchors a;
        bool known = sc_spectator_key(&people, &s.snapshot, inc->figure, &key) && sc_spectator_depiction(&people, inc->figure, &key, &d) &&
                     sc_spectator_frame(&people, inc->figure, &placed);
        if (known) {
            sc_depiction_anchors(&d, &a);
        }
        off += !known || t.figure != inc->figure || !sc_thought_key_equal(t.key, sc_thought_key_of(&frame)) ||
               dist3(t.anchor, sc_frame_point(&placed, a.thought)) > 1e-6f;
        bool seen = false;
        for (int i = 0; i < distinct; i++) {
            seen = seen || figures[i] == t.figure;
        }
        if (!seen && distinct < 4) {
            figures[distinct++] = t.figure;
        }
    }
    CHECK(off == 0 && shown > 0 && distinct >= 2, "the thought shows over each crew doll, as its frame keys it (%d off, %d shown, %d fans)", off, shown,
          distinct);
    // RideRig.billboard: right is level, up leans to the eye's side, and the three are a frame.
    sc_v3f anchor = sc_v3f_make(3, 12, -40), eyes[3] = {sc_v3f_make(0, 2, 0), sc_v3f_make(-30, 20, -10), sc_v3f_make(10, 1, -80)};
    int bad = 0;
    for (int i = 0; i < 3; i++) {
        sc_v3f right, up, toward = sub3(eyes[i], anchor);
        sc_ride_billboard(anchor, eyes[i], &right, &up);
        float n = sqrtf(dot3(toward, toward));
        toward = sc_v3f_make(toward.x / n, toward.y / n, toward.z / n);
        bad += !(fabsf(right.y) < 1e-6f && fabsf(dot3(right, right) - 1) < 1e-5f && fabsf(dot3(up, up) - 1) < 1e-5f && fabsf(dot3(right, up)) < 1e-5f &&
                 fabsf(dot3(right, toward)) < 1e-5f && fabsf(dot3(up, toward)) < 1e-5f && up.y > 0);
        // right = up x toward... the frame turns the cloud's x to the viewer's right.
        sc_v3f c = sc_v3f_make(up.y * toward.z - up.z * toward.y, up.z * toward.x - up.x * toward.z, up.x * toward.y - up.y * toward.x);
        bad += dist3(c, right) > 1e-5f;
    }
    CHECK(bad == 0, "the cloud faces the eye, upright");
    sc_people_free(&people);
    sc_session_free(&s);
}

/// Shapes' stacked torsos: FigureAnchoring.mark puts the chest's marks on the upper band and the belly's on the lower,
/// 4 mm off the face of the box that best faces the mark.
static void stacked_marks_sit_on_their_bands(void) {
    const sc_cast_package *shapes = test_cast_package(1);
    if (!shapes) {
        return;
    }
    static const int regions[3] = {SC_MARK_CHEST_LEFT, SC_MARK_CHEST_RIGHT, SC_MARK_BELLY};
    int off = 0, checked = 0;
    for (int role = SC_ROLE_CHILD; role <= SC_ROLE_OLDER_ADULT; role++) {
        for (int i = 0; i < shapes->count[role]; i++) {
            sc_depiction d;
            seated(&d, &shapes->people[role][i], FC_POSE_SEATED);
            fc_part parts[SC_DEPICTION_PARTS];
            int n = sc_depiction_parts(&d, parts, SC_DEPICTION_PARTS, NULL);
            const fc_part *bands[8];
            int nb = 0;
            for (int k = 0; k < n && nb < 8; k++) {
                if (strcmp(parts[k].name, "band") == 0) {
                    bands[nb++] = &parts[k];
                }
            }
            if (nb < 2) {
                off++;
                continue;
            }
            for (int r = 0; r < 3; r++) {
                for (int j = 0; j < 4; j++) {
                    sc_mark m = {regions[r], SC_CONDIMENT_KETCHUP, 0.2f * (float)j - 0.3f, 0.15f * (float)j - 0.2f, 0.06f, 0.5f * (float)j, false};
                    sc_frame place;
                    if (!sc_figure_mark(&m, &d, parts, n, &place)) {
                        off++;
                        continue;
                    }
                    const fc_part *band = regions[r] == SC_MARK_BELLY ? bands[0] : bands[nb - 1];
                    sc_v3f o = sub3(place.origin, v3(band->centre));
                    float along[3] = {dot3(o, v3(band->ax)), dot3(o, v3(band->ay)), dot3(o, v3(band->az))};
                    // On the box's face, 4 mm out along the normal, inside the face's other two extents.
                    int face = -1;
                    for (int a = 0; a < 3; a++) {
                        face = fabsf(fabsf(along[a]) - band->radii[a] - 0.004f) < 1e-4f ? a : face;
                    }
                    bool inside = face >= 0;
                    for (int a = 0; a < 3 && inside; a++) {
                        inside = a == face || fabsf(along[a]) <= band->radii[a] + 1e-4f;
                    }
                    off += !inside;
                    checked++;
                }
            }
        }
    }
    CHECK(off == 0 && checked > 0, "Shapes' chest marks sit on the upper band and the belly's on the lower, off its face (%d of %d off)", off, checked);
}

/// ThoughtCloud.clip written again from the Swift: Sutherland–Hodgman against a convex, counterclockwise region.
static int o_clip(const sc_v2f *subject, int count, const sc_v2f *region, int rn, sc_v2f *out) {
    sc_v2f a_buf[256], b_buf[256];
    memcpy(a_buf, subject, sizeof(sc_v2f) * (size_t)count);
    sc_v2f *points = a_buf, *next = b_buf;
    int n = count;
    for (int i = 0; rn >= 3 && i < rn; i++) {
        if (n == 0) {
            return 0;
        }
        sc_v2f a = region[i], b = region[(i + 1) % rn];
        int m = 0;
        sc_v2f previous = points[n - 1];
        for (int k = 0; k < n; k++) {
            sc_v2f current = points[k];
            float sp = (b.x - a.x) * (previous.y - a.y) - (b.y - a.y) * (previous.x - a.x);
            float sc = (b.x - a.x) * (current.y - a.y) - (b.y - a.y) * (current.x - a.x);
            if ((sc >= 0) != (sp >= 0)) {
                float t = sp / (sp - sc);
                next[m].x = previous.x + (current.x - previous.x) * t, next[m].y = previous.y + (current.y - previous.y) * t;
                m++;
            }
            if (sc >= 0) {
                next[m++] = current;
            }
            previous = current;
        }
        sc_v2f *swap = points;
        points = next, next = swap, n = m;
    }
    memcpy(out, points, sizeof(sc_v2f) * (size_t)n);
    return n;
}

static void the_clip_is_the_swifts(void) {
    int off = 0, cases = 0, ties = 0;
    for (int style = SC_STYLE_ROUNDED; style <= SC_STYLE_STACKED; style++) {
        sc_thought_layout l = sc_thought_layout_make(0);
        sc_v2f region[24];
        int rn = sc_thought_interior(&l, style, region);
        sc_v2f subjects[40][SC_THOUGHT_POINTS];
        int sizes[40], count = 0;
        // The region itself: every vertex on its own edges, where a tie decides.
        memcpy(subjects[count], region, sizeof(sc_v2f) * (size_t)rn);
        sizes[count++] = rn;
        // Squares straddling the region, sharing its vertices and spanning it.
        for (int k = 0; k < rn && count < 20; k += 3) {
            sc_v2f c = region[k];
            float d = 0.05f + 0.01f * (float)k;
            sc_v2f sq[4] = {{c.x - d, c.y - d}, {c.x + d, c.y - d}, {c.x + d, c.y + d}, {c.x - d, c.y + d}};
            memcpy(subjects[count], sq, sizeof sq);
            sizes[count++] = 4;
            sc_v2f tri[3] = {c, region[(k + 1) % rn], l.centre};
            memcpy(subjects[count], tri, sizeof tri);
            sizes[count++] = 3;
        }
        // Every glyph, moved up and down through the reel.
        for (int symbol = 0; symbol < 4 && count < 40; symbol++) {
            sc_thought_shape glyphs[32];
            int gn = sc_thought_glyph(symbol, style, glyphs, 32);
            for (int g = 0; g < gn && count < 40; g += 3) {
                float offset = 0.14f * (float)(g % 5) - 0.28f;
                for (int k = 0; k < glyphs[g].count; k++) {
                    subjects[count][k].x = l.centre.x + glyphs[g].points[k].x * SC_THOUGHT_SYMBOL_SCALE;
                    subjects[count][k].y = l.centre.y + (glyphs[g].points[k].y * SC_THOUGHT_SYMBOL_SCALE + offset);
                }
                sizes[count++] = glyphs[g].count;
            }
        }
        for (int i = 0; i < count; i++) {
            sc_v2f a[SC_THOUGHT_POINTS * 2], b[256];
            int na = sc_thought_clip(subjects[i], sizes[i], region, rn, a, SC_THOUGHT_POINTS * 2);
            int nb = o_clip(subjects[i], sizes[i], region, rn, b);
            off += na != nb;
            for (int k = 0; k < na && k < nb; k++) {
                off += a[k].x != b[k].x || a[k].y != b[k].y;
            }
            ties += i == 0 && nb == rn;
            cases++;
        }
    }
    CHECK(off == 0 && cases > 0 && ties == 2, "every clip is ThoughtCloud.clip's, ties on the region's edges kept (%d off of %d)", off, cases);
}

/// FigureAnchoring.surface written again from the Swift.
static void o_surface(const fc_part *part, sc_v3f dir, sc_v3f *point, sc_v3f *normal) {
    sc_v3f n = sc_v3f_make(dot3(dir, v3(part->ax)), dot3(dir, v3(part->ay)), dot3(dir, v3(part->az)));
    float r[3] = {part->radii[0], part->radii[1], part->radii[2]}, local[3];
    const float *axes[3] = {part->ax, part->ay, part->az};
    float nn[3] = {n.x, n.y, n.z};
    if (part->shape != 1) {
        float k = sqrtf(r[0] * r[0] * nn[0] * nn[0] + r[1] * r[1] * nn[1] * nn[1] + r[2] * r[2] * nn[2] * nn[2]);
        float kk = k > 1e-6f ? k : 1e-6f;
        for (int i = 0; i < 3; i++) {
            local[i] = r[i] * r[i] * nn[i] / kk;
        }
        float len = sqrtf(dot3(dir, dir));
        *normal = sc_v3f_make(dir.x / len, dir.y / len, dir.z / len);
    } else {
        float a[3] = {fabsf(nn[0]), fabsf(nn[1]), fabsf(nn[2])};
        for (int i = 0; i < 3; i++) {
            local[i] = nn[i] * r[i] * 0.5f;
        }
        int face = a[0] >= a[1] && a[0] >= a[2] ? 0 : a[1] >= a[2] ? 1 : 2;
        local[face] = nn[face] < 0 ? -r[face] : r[face];
        float sign = nn[face] < 0 ? -1.0f : 1.0f;
        *normal = sc_v3f_make(axes[face][0] * sign, axes[face][1] * sign, axes[face][2] * sign);
    }
    *point = sc_v3f_make(part->centre[0] + part->ax[0] * local[0] + part->ay[0] * local[1] + part->az[0] * local[2],
                         part->centre[1] + part->ax[1] * local[0] + part->ay[1] * local[1] + part->az[1] * local[2],
                         part->centre[2] + part->ax[2] * local[0] + part->ay[2] * local[1] + part->az[2] * local[2]);
}

static void surfaces_are_the_swifts(void) {
    fc_part parts[2];
    memset(parts, 0, sizeof parts);
    for (int k = 0; k < 2; k++) {
        parts[k].shape = k; // 0 ellipsoid, 1 box
        parts[k].centre[0] = 0.1f, parts[k].centre[1] = 1.2f, parts[k].centre[2] = -0.05f;
        parts[k].ax[0] = 1, parts[k].ay[1] = 1, parts[k].az[2] = 1;
        parts[k].radii[0] = 0.18f, parts[k].radii[1] = 0.12f, parts[k].radii[2] = 0.09f;
    }
    // Directions with ties between the box's faces, and others between them.
    static const float dirs[][3] = {{1, 1, 0}, {0, 1, 1}, {1, 0, 1}, {1, 1, 1}, {-1, 1, 0}, {0, -1, -1}, {-1, -1, -1}, {1, 0, 0},
                                    {0, 0, -1}, {0.3f, -0.8f, 0.2f}, {-0.5f, 0.1f, -0.9f}, {0.7f, 0.7f, 0.1f}};
    int off = 0;
    for (int k = 0; k < 2; k++) {
        for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; i++) {
            sc_v3f d = sc_v3f_make(dirs[i][0], dirs[i][1], dirs[i][2]), p, n, q, m;
            sc_figure_surface(&parts[k], d, &p, &n);
            o_surface(&parts[k], d, &q, &m);
            off += dist3(p, q) > 1e-7f || dist3(n, m) > 1e-7f;
        }
    }
    CHECK(off == 0, "the surface under a mark is FigureAnchoring.surface's on ellipsoids and boxes, ties between faces included (%d off)", off);
}

/// RevisionThreeReleaseTests N09's food: both packages place the same pieces by identity on the same recording.
static void both_packages_place_the_same_food(void) {
    const sc_cast_package *field = test_cast_package(0), *shapes = test_cast_package(1);
    if (!field || !shapes) {
        return;
    }
    sc_stadium_parameters p = stadium();
    sc_session s;
    sc_session_init(&s, &p);
    sc_people a, b;
    sc_people_make(&a, field, &s.parameters, s.game.figures, s.game.figure_count);
    sc_people_make(&b, shapes, &s.parameters, s.game.figures, s.game.figure_count);
    static const int checkpoints[7] = {3906, 3995, 4415, 4445, 4463, 4565, 4655};
    int compared = 0, fed = 0, off = 0;
    sc_input none = sc_input_none();
    while (s.snapshot.tick < 4999) {
        if (s.snapshot.tick == 4414) {
            sc_session_done(&s);
            sc_session_advance(&s);
        } else {
            sc_session_advance_with(&s, &none);
        }
        int t = s.snapshot.tick;
        bool checkpoint = t % 30 == 0;
        for (int i = 0; i < 7; i++) {
            checkpoint = checkpoint || checkpoints[i] == t;
        }
        if (!checkpoint) {
            continue;
        }
        sc_piece_placement fa[SC_PEOPLE_PIECES], fb[SC_PEOPLE_PIECES];
        int na = sc_people_deliveries(&a, &s.presenter, &s.snapshot, false, fa, SC_PEOPLE_PIECES);
        int nb = sc_people_deliveries(&b, &s.presenter, &s.snapshot, false, fb, SC_PEOPLE_PIECES);
        off += !same_food(fa, na, fb, nb);
        fed += na > 0;
        compared++;
    }
    CHECK(off == 0 && compared > 150 && fed > 0, "both packages place the same food by identity (compared %d, with food %d, %d differ)", compared, fed,
          off);
    sc_people_free(&b);
    sc_people_free(&a);
    sc_session_free(&s);
}

/// Mark anchors stay on the original construction volumes. The drawn centre and rim must clear the
/// actual shirt in both detail bands, even as the torso tips forward.
static void jersey_marks_follow_the_cloth(void) {
    const int regions[] = {SC_MARK_CHEST_LEFT, SC_MARK_CHEST_RIGHT, SC_MARK_BELLY, SC_MARK_LEFT_CHEEK};
    for (int which = 0; which < 2; which++) {
        const sc_cast_package *pkg = test_cast_package(which);
        const sc_person *person = pkg ? first_of(pkg, SC_ROLE_ADULT) : NULL;
        if (!person) {
            continue;
        }
        sc_depiction d;
        seated(&d, person, FC_POSE_STRUCK);
        sc_v3f hip = v3(d.skeleton.hip), axes[3];
        sc_figure_along(hip, v3(d.skeleton.neck), axes);
        fc_part parts[SC_DEPICTION_PARTS];
        int n = sc_depiction_parts(&d, parts, SC_DEPICTION_PARTS, NULL);
        for (int r = 0; r < 4; r++) {
            sc_mark mark = {.region = regions[r], .size = 0.035f};
            sc_frame f;
            if (!sc_figure_mark(&mark, &d, parts, n, &f)) {
                CHECK(false, "missing mark anchor %d", mark.region);
                continue;
            }
            for (int coarse = 0; coarse < 2; coarse++) {
                sc_v3f outline[] = {sc_frame_point(&f, sc_v3f_make(-0.03f, 0, 0)), sc_frame_point(&f, sc_v3f_make(0.03f, 0, 0)),
                                     sc_frame_point(&f, sc_v3f_make(0, 0.03f, 0))};
                sc_v3f saved[3], normal = f.z;
                memcpy(saved, outline, sizeof saved);
                sc_v3f centre = sc_drape_mark(&d, mark.region, outline, 3, &normal, coarse);
                if (person->stacked || sc_mark_on_face(mark.region)) {
                    CHECK(!memcmp(saved, outline, sizeof saved) && dist3(normal, f.z) == 0, "other marks keep their original placements");
                    continue;
                }
                sc_shirt shirt = sc_shirt_make(&person->build, coarse);
                bool clear = dot3(normal, axes[2]) < 0;
                for (int j = -1; j < 3; j++) {
                    sc_v3f p = sub3(j < 0 ? centre : outline[j], hip);
                    float z, local[3];
                    clear = clear && sc_shirt_surface(&shirt, dot3(p, axes[0]), dot3(p, axes[1]), false, &z, local) &&
                            fabsf(dot3(p, axes[2]) - (z - 0.004f)) < 1e-5f;
                }
                CHECK(clear, "mark %d clears the %s shirt", mark.region, coarse ? "distant" : "near");
            }
        }
    }
}

void test_fans_world(void) {
    jersey_marks_follow_the_cloth();
    arrivals_lie_at_varied_angles_and_turn_into_them_without_a_roll();
    the_delivered_item_rests_on_the_receiving_palm();
    the_ports_are_the_librarys();
    thought_symbols_stay_inside_the_cloud();
    mustard_is_a_yellow_squeeze_bottle();
    the_cloud_is_one_continuous_fill();
    the_thought_origin_follows_the_visible_crown();
    each_wave_leaves_the_moving_barrel();
    reduced_motion_stills_the_loose_pieces_but_keeps_every_arrival();
    the_delivery_owns_whaleys_gaze_until_its_final_arrival();
    both_packages_place_the_same_food();
    the_placements_are_the_swifts_composition();
    the_thought_key_is_the_swifts_quantization();
    the_symbols_ride_the_reel_inside_the_cloud();
    the_ports_literals_are_the_swifts();
    the_marks_are_drawn_where_the_swift_lays_them();
    the_thought_shows_over_the_crew_doll();
    stacked_marks_sit_on_their_bands();
    the_clip_is_the_swifts();
    surfaces_are_the_swifts();
}

// MARK: The Swift they follow

void test_fans_pins(void) {
    static const swift_pin pins[] = {
        {"Sources/StadiumKit/Presentation/Deliveries.swift", "struct DeliveryID: Hashable, Comparable, Sendable, CustomStringConvertible {",
         "3da983c6cbb63347363e45e2f10073037b653dfbce436b02c9a6e427c8e32d31"},
        {"Sources/StadiumKit/Presentation/Deliveries.swift", "struct PieceID: Hashable, Sendable {",
         "33f697295f40afff8485db426fa047daa06baab2e2697a7a5d628e3a94868334"},
        {"Sources/StadiumKit/Presentation/Deliveries.swift", "enum DeliveryTiming {",
         "59ddc1596e99469117a8376928c7f935e37043abcce4092972b40275f37551d2"},
        {"Sources/StadiumKit/Presentation/Deliveries.swift", "struct Delivery: Equatable, Sendable {",
         "c6abcbd5318c1d4afba17f60b96b2fb59b27cec684648c4c4ce70c757df1c08d"},
        {"Sources/StadiumKit/Presentation/Deliveries.swift", "enum PieceState: Equatable, Sendable {",
         "def09d3b2da44250461c346f772d9d0877a101f1d7f1eb646f8be5d59fd909fa"},
        {"Sources/StadiumKit/Presentation/Deliveries.swift", "extension Delivery {",
         "952882dd2848cffb257fbb807eeceb317826f30f0d81f50ead914931aef0d210"},
        {"Sources/StadiumKit/Presentation/Residue.swift", "enum MarkRegion: String, CaseIterable, Sendable {",
         "5a6c0dd39b76914a26d1e9f133bed5dbe9b1a43d8b1c0a14846c51e04df2e8da"},
        {"Sources/StadiumKit/Presentation/Residue.swift", "enum Condiment: String, CaseIterable, Sendable { case ketchup, mustard }",
         "b172b9119f4ef80d30e2f05d02efa2d4974df76c60b0200d8d0fac026e78d29b"},
        {"Sources/StadiumKit/Presentation/Residue.swift", "struct Mark: Equatable, Sendable {",
         "ae1817883ecc540d72767ee1dcd78556b4ecbe8635893f0d3c24ce7a238b84cc"},
        {"Sources/StadiumKit/Presentation/Residue.swift", "struct ResidueBook: Equatable, Sendable {",
         "8023a188b8e31157a7ffece7a63e4acb06d4546891d6aa5becd739e7f5fc4134"},
        {"Sources/StadiumKit/Presentation/Presenter.swift", "struct StadiumPresenter: Equatable, Sendable {",
         "0d6fc45a3fecf6288b903f74715fb5fd67d3ffe3430be68790bee4e9e805070f"},
        {"Sources/StadiumKit/Figures/DeliveryArt.swift", "enum DeliveryArt {",
         "a8225066d8d77e26f6392cc763b426617f8f242baf9ac54930c4bb01f6cccb23"},
        {"Sources/StadiumKit/Figures/FigureAnchors.swift", "    static func slot(_ index: Int, recipe: FigureRecipe",
         "104a02f93820e9717654ecde1322bf7dd41549d6dfcfd678dc7c2efcb6a1b172"},
        {"Sources/StadiumKit/Figures/FigureAnchors.swift", "    static func grip(_ model: FigureModel",
         "e007037cd6644336ee10f53406bad0ff32c44e51755df4c56347453bbdccbd4e"},
        {"Sources/StadiumKit/Figures/FigureAnchors.swift", "    static func support(_ p: FigurePart",
         "b35c5b7a84ae48f301efb4f4ea7ce2855001edbec73d3952001edf7ed94b1685"},
        {"Sources/StadiumKit/Figures/FigureAnchors.swift", "    static func mark(_ m: Mark",
         "f0d4707f4513a20fc46df7129218b5ade1b4cf5a7a3e81319e4fe7e378a08a2f"},
        {"Sources/StadiumKit/Figures/FigureAnchors.swift", "    static func surface(_ part: FigurePart",
         "7ae89c148693f1c5334844a80754b35fea7f7ea0bd51c1ed326dbc796774aafc"},
        {"Sources/StadiumKit/Figures/FigureAnchors.swift", "    private static func facing(_ p",
         "72c9acc9326b64d939b26cc5d689bfdb3a45bb43c0c162debb555f6d5913cb9a"},
        {"Sources/StadiumKit/Figures/FieldFigures.swift", "    static func slot(_ index: Int, build",
         "2244805621b5b86c895579921f3a0387b65d9f58aa456c4856d1ee8d30043095"},
        {"Sources/StadiumKit/Figures/FieldFigures.swift", "    static func rest(from",
         "4aea15cba6dddf3bfb639d52b5715c3e6ae32df092082269e33dbbe3e667d512"},
        {"Sources/StadiumKit/Figures/FieldFigures.swift", "    static func settle(_ flight",
         "8be6f0e7239cd033aa4e4e889867c0f5c4ddb1b0f963fcbe4e79f510e7a59473"},
        {"Sources/StadiumKit/Figures/PortraitDrawing.swift", "struct MarkStyle: Equatable, Sendable {",
         "9bbdac6fd30f393f86add1963811dae04bbfe6a444387830464b9046ce2100ef"},
        {"Sources/StadiumKit/Model/ThoughtArtwork.swift", "enum ThoughtArtwork {",
         "4df9dc4b967cfeb973111d70e4bee5765c7034572b6ea64319a00a0279fa0209"},
        {"Sources/StadiumKit/Figures/ThoughtCloud.swift", "struct ThoughtPalette: Equatable, Sendable {",
         "6552c3094ed0abb18159c7d3a369b1e58391178b45fd7f29e8ffa4190b653248"},
        {"Sources/StadiumKit/Figures/ThoughtCloud.swift", "enum ThoughtCloud {",
         "0705a0f6bf7b989cca98e0d0d5cac57176eae4a25b65ce4b274771ed59589cd3"},
        {"Sources/StadiumKit/Figures/MeshBuilder.swift", "    static func append(polygon points",
         "e4dd23cedee5dc76376d76acce776e3f0f208b2137e694575e08b0eba25c3090"},
        {"Sources/StadiumKit/Views/PeopleScene.swift", "    private func mirrorMarks(",
         "578597a9f14288b30c726bd184def8d58be79b83c63268d80c320bc5b79a963c"},
        {"Sources/StadiumKit/Views/PeopleScene.swift", "    private func mirrorThought(",
         "25aac64a278b62cb22d5afe8b35a988d0f9f196853d4332fb6f500c7869b2ec3"},
        {"Sources/StadiumKit/Views/PeopleScene.swift", "    private func unlit(",
         "6091446cd8e2ac9f803c1b234abb24488701f98681c29bb7a8a7c9c2173f10a7"},
        {"Sources/StadiumKit/Views/PeopleScene.swift", "    private func itemModel(",
         "02ff614124d98314e0a4f3eca61b5290ea422702853bb0ae955b7734423fa4d6"},
        {"Sources/StadiumKit/Views/PeopleScene.swift", "    private func mirrorDeliveries(",
         "3359a2425729cf4346ffed0e8550c9fe458e0371ab5267b52512c2197c7d8bb1"},
        {"Sources/StadiumKit/Model/CannonArtwork.swift", "enum CannonArtwork {",
         "fde408048095f740d6c563747865518954e075af23a01234ae7409489695bc65"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func itemFlight(",
         "8bdce9874fc5e1406ba09dbccbba8c8f3525a61d54ae9cdfe28d0a189b0398d3"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    var markStyle: MarkStyle {",
         "e96ef11a81f23eca2defdece491ba2da201d83857bc05a169b94111fadb5d36e"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    var thoughtPalette: ThoughtPalette {",
         "91cb45d2bcdd75bd20d7ddb29155ef374803dc6b0c07f4bfbf434efc0ecfb417"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    var thoughtStyle: SkinStyle",
         "1fd5badd83dee7c0f367d478b9e0f76edeed76e0a8d5f8716c410ebc1faed221"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    static func billboard(",
         "903cb800ff53512d92f58a1794f5b17a6b50505cf82443524485312490e5fe82"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    private func refresh(_ view",
         "8be2696f5f686e23a8df8d91bc55461d8df69a317070caad8697b5b6040b5bc9"},
        {"Sources/StadiumKit/Skin/SkinRecipe.swift", "    func color(_ key",
         "737050775c95b73023d4a9e6e37168b1627a0a0ffa27be9ff21573b59e22d5d5"},
        {"Sources/StadiumKit/Skin/SkinRecipe.swift", "    static func paint(_ value",
         "2ff661392743ffd55d8635d750ee96b6c358dc902d69de0a72d566348efac243"},
    };
    swift_check_pins(pins, (int)(sizeof pins / sizeof pins[0]));
    const char *deliveries = "Sources/StadiumKit/Presentation/Deliveries.swift", *residue = "Sources/StadiumKit/Presentation/Residue.swift";
    const char *cloud = "Sources/StadiumKit/Figures/ThoughtCloud.swift", *artwork = "Sources/StadiumKit/Model/ThoughtArtwork.swift";
    const char *art = "Sources/StadiumKit/Figures/DeliveryArt.swift", *anchors = "Sources/StadiumKit/Figures/FigureAnchors.swift";
    const sc_mark_style marks = sc_mark_style_default();
    const swift_value values[] = {
        {deliveries, "static let waves = %d", {SC_DELIVERY_WAVES}},
        {deliveries, "static let perWave = %d", {SC_DELIVERY_PER_WAVE}},
        {deliveries, "static let waveDelay = %d", {SC_DELIVERY_WAVE_DELAY}},
        {deliveries, "static let travel = %d", {SC_DELIVERY_TRAVEL}},
        {deliveries, "static let markAge = (waves - 1) * waveDelay + travel", {0}},
        {deliveries, "static let cleanupAge = %d", {SC_DELIVERY_CLEANUP_AGE}},
        {deliveries, "static let singleTravel = %d", {SC_DELIVERY_SINGLE_TRAVEL}},
        {deliveries, "let grip = Variation.pick(DeliveryTiming.perWave, seed: seed, role: SkinRole.propHotDog.rawValue,", {0}},
        {deliveries, "index: s.tick &* %d &+ ordinal, channel: \"grip\")", {8}},
        {"Sources/StadiumKit/Presentation/Presenter.swift", "static let maximumDeliveries = %d", {SC_PRESENTER_DELIVERIES}},
        {residue, "static let setsPerFigure = %d", {SC_RESIDUE_SETS_PER_FIGURE}},
        {residue, "static let marksPerSet = %d", {SC_RESIDUE_MARKS_PER_SET}},
        {residue, "let index = figure &* %d &+ (delivery.tick %% %d)", {1024, 1000}},
        {residue, "let first: Condiment = u(\"condiment\") < %g ? .ketchup : .mustard", {0.5}},
        {"Sources/StadiumKit/Figures/DeliveryArt.swift", "static let spread: Float = %g", {SC_DELIVERY_SPREAD}},
        {"Sources/StadiumKit/Figures/DeliveryArt.swift", "static let gravity: Float = %g", {SC_DELIVERY_GRAVITY}},
        {cloud, "static let radii = SIMD2<Float>(%g, %g)", {SC_THOUGHT_RADII_X, SC_THOUGHT_RADII_Y}},
        {cloud, "static let lift: Float = %g", {SC_THOUGHT_LIFT}},
        {cloud, "static let symbolScale: Float = %g", {SC_THOUGHT_SYMBOL_SCALE}},
        {cloud, "static let reelTravel: Float = %g", {SC_THOUGHT_REEL_TRAVEL}},
        {artwork, "static let ink = Paint(%g, %g, %g)", {sc_thought_ink.r, sc_thought_ink.g, sc_thought_ink.b}},
        {artwork, "static let paper = Paint(%g, %g, %g)", {sc_thought_paper.r, sc_thought_paper.g, sc_thought_paper.b}},
        {"Sources/StadiumKit/Model/Portraits.swift", "ketchup: r?.color(\"ketchup\", Paint(%g, %g, %g))", {marks.ketchup.r, marks.ketchup.g, marks.ketchup.b}},
        {"Sources/StadiumKit/Model/Portraits.swift", "mustard: r?.color(\"mustard\", Paint(%g, %g, %g))", {marks.mustard.r, marks.mustard.g, marks.mustard.b}},
        {"Sources/StadiumKit/Model/Portraits.swift", "streakAndDrops: r?.string(\"pattern\", \"\") == \"streak and drops\")", {0}},
        {deliveries, "let departure = s.ride.interlude.on?.shot == s.tick", {0}},
        {deliveries, "let live = s.ride.incident.flatMap { $0.shot == s.tick || $0.isLive ? $0 : nil }", {0}},
        {deliveries, "part: recipient == nil ? -1 : part, requester: departure ? nil : live?.figure, departure: departure,", {0}},
        {"Sources/StadiumKit/Presentation/Presenter.swift",
         "if deliveries.count > Self.maximumDeliveries { deliveries.removeFirst(deliveries.count - Self.maximumDeliveries) }", {0}},
        {art, "let t: Float = progress * Float(DeliveryTiming.cleanupAge - DeliveryTiming.markAge) / %d", {60}},
        {art, "place.centre.y -= min(%g, 0.5 * gravity * t * t)", {1.6}},
        {art, "let spin: Float = reducedMotion ? 0 : progress * .pi * %g", {0.8}},
        {art, "if piece.wave == 0 && piece.position == d.gripPosition && r.state.pose == .receiving {", {0}},
        {art, "let resting: Placement = d.hotDogs ? rest(d, piece: piece.id, recipient: r, frame: f)", {0}},
        {art, "out.append((piece.id, d.hotDogs ? FieldFigures.settle(path, toward: resting, k: k) : path))", {0}},
        {artwork, "next = frame.isSpinning ? frame.nextSymbol : frame.symbol", {0}},
        {artwork, "step = frame.isSpinning ? min(%d, max(0, Int(frame.progress * %d))) : 0", {11, 12}},
        {artwork, "self.step = min(%d, max(0, step))", {11}},
        {cloud, "let progress: Float = Float(key.step) / %d", {12}},
        {cloud, "slots = [(key.symbol, -progress * reelTravel), (key.next, (1 - progress) * reelTravel)]", {0}},
        {cloud, "let moved: [SIMD2<Float>] = shape.points.map { p in l.centre + SIMD2<Float>(p.x * symbolScale, p.y * symbolScale + offset) }", {0}},
        {cloud, "if shape.points.count >= 3 { shapes.append(shape) }", {0}},
        {cloud, "static func ellipse(_ c: SIMD2<Float>, _ r: SIMD2<Float>, segments: Int = %d) -> [SIMD2<Float>] {", {32}},
        {cloud, "for p in puffs { fills.append(ellipse(l.centre + SIMD2<Float>(p.x, p.y), SIMD2<Float>(repeating: p.z), segments: %d)) }", {20}},
        {cloud, "for t in l.trail { fills.append(ellipse(SIMD2<Float>(t.x, t.y), SIMD2<Float>(repeating: t.z), segments: %d)) }", {16}},
        {cloud, "return style == .rounded ? ellipse(layout.centre, r, segments: %d) : octagon(layout.centre, r)", {24}},
        {cloud, "if sc >= 0 { output.append(current) }", {0}},
        {cloud, "if (sc >= 0) != (sp >= 0) {", {0}},
        {anchors, "if a.x >= a.y && a.x >= a.z {", {0}},
        {anchors, "} else if a.y >= a.z {", {0}},
    };
    swift_check_values(values, (int)(sizeof values / sizeof values[0]));
}
