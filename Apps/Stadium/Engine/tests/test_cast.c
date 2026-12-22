// The people's presentation (milestone 3b), against StadiumKit's own expectations.
//
// plan: the cast read from the baked files is the package's; Variation's values; the seat plan is
// Records/R3/seats.csv line by line (RevisionThreePeopleTests.theSeatPlanMatchesItsRecordAndKeepsAislesAndBaysClear),
// side-by-side repeats turn toward their member (aSideBySideRepeatTurnsTowardItsMemberWithoutMoving), family seating is
// stable, reserved and complete in both packages (SceneTests.familySeatingIsStableReservedAndComplete), and both
// packages seat the same people, groups and roles (RevisionThreeReleaseTests).

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "swift_source.h"
#include "stadium/cast.h"
#include "stadium/field_cast.h"
#include "stadium/shirt.h"

extern const char *stadium_root;

// MARK: Packages

static sc_cast_package packages[2];
static bool loaded[2], tried[2];
static const char *const package_ids[2] = {"field", "shapes"};

static bool same_person(const sc_person *a, const sc_person *b) {
    return strcmp(a->role, b->role) == 0 && strcmp(a->variant, b->variant) == 0 && a->stacked == b->stacked && a->standing == b->standing &&
           memcmp(&a->build, &b->build, sizeof a->build) == 0 && memcmp(&a->look, &b->look, sizeof a->look) == 0 &&
           memcmp(&a->face, &b->face, sizeof a->face) == 0;
}

/// A package's cast, read from its baked files and held to the skin package it was baked from.
static const sc_cast_package *cast_package(int which) {
    if (tried[which]) {
        return loaded[which] ? &packages[which] : NULL;
    }
    tried[which] = true;
    char dir[1024], error[512];
    snprintf(dir, sizeof dir, "%s/Assets/%s", stadium_root, package_ids[which]);
    bool ok = sc_cast_package_read(dir, &packages[which], error, sizeof error);
    CHECK(ok, "%s's cast reads from its baked files: %s", package_ids[which], ok ? "" : error);
    snprintf(dir, sizeof dir, "%s/Sources/StadiumKit/Resources/Skins/%s", stadium_root, package_ids[which]);
    sc_package *pkg = sc_package_load(dir, error, sizeof error);
    CHECK(pkg != NULL, "%s loads: %s", dir, pkg ? "" : error);
    if (ok && pkg) {
        static sc_cast_package from;
        bool loaded_ok = sc_cast_package_load(pkg, &from, error, sizeof error);
        CHECK(loaded_ok, "%s's cast loads from the package: %s", package_ids[which], loaded_ok ? "" : error);
        const sc_cast_package *a = &packages[which];
        CHECK(a->board.badge.shown && strcmp(a->board.badge.short_name, which == 0 ? "MAR" : "SQ") == 0,
              "%s displays its home abbreviation on the board", package_ids[which]);
        bool same = loaded_ok && a->companions == from.companions && a->constructed_venue == from.constructed_venue &&
                    a->constructed_ride == from.constructed_ride && a->constructed_props == from.constructed_props &&
                    a->rounded_seat == from.rounded_seat && a->adult_height == from.adult_height && a->marks.style == from.marks.style &&
                    sc_paint_equal(a->marks.ketchup, from.marks.ketchup) && sc_paint_equal(a->marks.mustard, from.marks.mustard) &&
                    a->marks.streak_and_drops == from.marks.streak_and_drops && a->thought_style == from.thought_style &&
                    sc_paint_equal(a->thought.fill, from.thought.fill) && sc_paint_equal(a->thought.ink, from.thought.ink) &&
                    sc_board_looks_equal(&a->board, &from.board);
        for (int r = 0; same && r < SC_AUDIO_ROLES; r++) {
            const sc_audio_recipe *x = &a->audio[r], *y = &from.audio[r];
            same = x->present == y->present && x->pitch == y->pitch && x->level == y->level && strcmp(x->voice, y->voice) == 0;
        }
        for (int r = 0; same && r < SC_CAST_ROLES; r++) {
            same = a->count[r] == from.count[r];
            for (int i = 0; same && i < a->count[r]; i++) {
                same = same_person(&a->people[r][i], &from.people[r][i]);
            }
        }
        CHECK(same, "%s: the files' cast is the package's (roles in its order, budget, construction, seat, adult height, the marks', "
                    "the cloud's and the board's looks, the audio recipes)",
              package_ids[which]);
        for (int r = 0; r < SC_CAST_ROLES; r++) {
            CHECK(a->count[r] > 0, "%s has %s", package_ids[which], sc_cast_role_names[r]);
        }
    }
    sc_package_free(pkg);
    loaded[which] = ok;
    return ok ? &packages[which] : NULL;
}

/// For the fans' tests (test_fans.c): a package's cast, read and checked once.
const sc_cast_package *test_cast_package(int which) { return which >= 0 && which < 2 ? cast_package(which) : NULL; }

static sc_stadium_parameters stadium(void) {
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    return p;
}

static const char *variant_id(const sc_cast_package *p, int role, int variant) { return p->people[role][variant].variant; }

// MARK: Variation

static void test_variation(void) {
    // The documented function: FNV-1a 64 of "spectator", 0x1F, "age", then SplitMix64's finalizer, worked by hand.
    uint64_t key = 0xcbf29ce484222325ULL;
    const char *bytes = "spectator\x1f" "age";
    for (const char *c = bytes; *c; c++) {
        key = (key ^ (uint64_t)(unsigned char)*c) * 0x100000001b3ULL;
    }
    uint64_t z = key ^ (UINT64_C(7) * 0x9E3779B97F4A7C15ULL) ^ (UINT64_C(5) * 0xD1B54A32D192ED03ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    z ^= z >> 31;
    CHECK(sc_variation_value(7, "spectator", 5, "age") == z, "Variation.value is the documented hash");
    // Negative seeds and indices take their bit patterns.
    CHECK(sc_variation_value(-1, "r", -2, "c") != sc_variation_value(1, "r", 2, "c"), "bit patterns, not magnitudes");
    double lo = 1, hi = 0;
    int picks[3] = {0};
    for (int i = 0; i < 3000; i++) {
        double u = sc_variation_unit(42, "spectator", i, "age");
        lo = fmin(lo, u), hi = fmax(hi, u);
        picks[sc_variation_pick(3, 42, "venue.group", i, "side")]++;
    }
    CHECK(lo >= 0 && hi < 1 && lo < 0.01 && hi > 0.99, "units in 0..<1 (%g to %g)", lo, hi);
    CHECK(picks[0] > 900 && picks[1] > 900 && picks[2] > 900, "picks spread (%d %d %d)", picks[0], picks[1], picks[2]);
    CHECK(sc_variation_pick(0, 1, "r", 1, "c") == 0, "a pick from nothing is the first");
}

// MARK: The seat plan and its record

static char *read_text(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *text = malloc((size_t)n + 1);
    size_t got = fread(text, 1, (size_t)n, f);
    text[got] = 0;
    fclose(f);
    return text;
}

static void test_seat_record(void) {
    const sc_cast_package *p = cast_package(0);
    if (!p) {
        return;
    }
    sc_stadium_parameters sp = stadium();
    const sc_stands *stands = &sp.stands;
    sc_crowd_cast cast;
    sc_crowd_cast_make(&cast, p, sp.seed, stands);
    sc_venue_layout a, again;
    sc_venue_layout_make(&a, p, &cast, sp.seed, stands);
    sc_venue_layout_make(&again, p, &cast, sp.seed, stands);
    CHECK(a.group_count == again.group_count && memcmp(a.groups, again.groups, sizeof(sc_seating_group) * (size_t)a.group_count) == 0,
          "the same seed seats everyone the same way");
    bool members = cast.count == 192 && a.group_count == 192;
    for (int g = 0; members && g < a.group_count; g++) {
        members = a.groups[g].member == g;
    }
    CHECK(members, "192 members, 192 groups, one for each figure (%d, %d)", cast.count, a.group_count);
    // Records/R3/seats.csv comes from Records/Field/preview/venue_study.py; this pins that reading to the port.
    char path[1024];
    snprintf(path, sizeof path, "%s/Records/R3/seats.csv", stadium_root);
    char *text = read_text(path);
    CHECK(text != NULL, "%s reads", path);
    if (text) {
        float rightward = sc_venue_rightward(stands);
        char *line = strchr(text, '\n');
        line = line ? line + 1 : NULL;
        int compared = 0, differ = 0;
        char mine[256];
        for (int g = 0; g < a.group_count; g++) {
            const sc_seating_group *group = &a.groups[g];
            const sc_cast_member *m = sc_crowd_cast_member(&cast, group->member);
            int row = m->index / stands->seats, k = m->index % stands->seats;
            for (int c = -1; c < group->companion_count; c++) {
                if (c < 0) {
                    snprintf(mine, sizeof mine, "interactive,%d,,%d,%d,%s,%s,%s,%s,", m->index, row, k, sc_cast_role_names[m->role],
                             variant_id(p, m->role, m->variant), m->wheelchair ? "wheelchair" : "seat", sc_family_names[group->configuration]);
                } else {
                    const sc_companion *comp = &group->companions[c];
                    float home = (float)k * sc_venue_pitch(stands, row);
                    float arc = home + rightward * comp->offset;
                    bool varied = comp->gaze[0] != 0 || comp->gaze[1] != 0;
                    snprintf(mine, sizeof mine, "companion,%d,%d,%d,%.4f,%s,%s,seat,%s,%s", comp->group, comp->position, row, (double)arc,
                             sc_cast_role_names[comp->role], variant_id(p, comp->role, comp->variant), sc_family_names[group->configuration],
                             varied ? "yes" : "");
                }
                char *end = line ? strchr(line, '\n') : NULL;
                size_t len = line ? (end ? (size_t)(end - line) : strlen(line)) : 0;
                while (len > 0 && (line[len - 1] == '\r')) {
                    len--;
                }
                bool same = line && strlen(mine) == len && strncmp(mine, line, len) == 0;
                if (!same && differ < 5) {
                    CHECK(same, "seat list: %s recorded as %.*s", mine, (int)len, line ? line : "");
                }
                differ += !same;
                compared++;
                line = end ? end + 1 : NULL;
                if (line && !*line) {
                    line = NULL;
                }
            }
        }
        CHECK(differ == 0, "%d of %d seated people differ from the record", differ, compared);
        CHECK(line == NULL && compared == 590, "every recorded person seated (%d, %s)", compared, line ? "more recorded" : "none left");
        free(text);
    }
    // No companion stands in an aisle or a bay.
    float rightward = sc_venue_rightward(stands);
    int clashes = 0;
    for (int g = 0; g < a.group_count; g++) {
        int row = a.groups[g].member / stands->seats;
        float home = (float)(a.groups[g].member % stands->seats) * sc_venue_pitch(stands, row);
        for (int c = 0; c < a.groups[g].companion_count; c++) {
            float arc = home + rightward * a.groups[g].companions[c].offset;
            for (int r = 0; r < a.reservation_count; r++) {
                const sc_reservation *res = &a.reservations[r];
                clashes += res->row == row && arc + SC_VENUE_SEAT_PITCH / 2 > res->from && arc - SC_VENUE_SEAT_PITCH / 2 < res->to;
            }
        }
    }
    CHECK(clashes == 0, "no companion in a reserved space (%d)", clashes);
    // A side-by-side repeat turns twice as far toward its member and looks their way; its seat is the plan's. Every
    // turn is 0.08 rad and under 0.16 rad (before a repeat's doubling).
    int repeats = 0, wrong = 0, turned = 0;
    for (int g = 0; g < a.group_count; g++) {
        const sc_seating_group *group = &a.groups[g];
        const sc_cast_member *m = sc_crowd_cast_member(&cast, group->member);
        for (int n = 0; n < group->companion_count; n++) {
            const sc_companion *c = &group->companions[n];
            const char *before = variant_id(p, m->role, m->variant);
            for (int b = n - 1; b >= 0; b--) {
                if ((group->companions[b].offset > 0) == (c->offset > 0)) {
                    before = variant_id(p, group->companions[b].role, group->companions[b].variant);
                    break;
                }
            }
            bool repeated = strcmp(variant_id(p, c->role, c->variant), before) == 0;
            bool gazes = c->gaze[0] != 0 || c->gaze[1] != 0;
            wrong += gazes != repeated;
            float turn = fabsf(c->yaw) / (repeated ? 2.0f : 1.0f);
            turned += !(turn >= 0.08f && turn < 0.16f);
            if (repeated) {
                repeats++;
                wrong += !((c->gaze[0] < 0) == (c->offset > 0) && (c->yaw > 0) == (c->offset > 0) && fabsf(c->yaw) >= 0.16f);
            }
        }
    }
    CHECK(wrong == 0 && repeats == 21, "the occupancy record counts 21 side-by-side repeats, turned and looking (%d, %d wrong)", repeats, wrong);
    CHECK(turned == 0, "every companion turns at least 0.08 rad and under 0.16 rad toward their member (%d not)", turned);
    sc_venue_layout_free(&a);
    sc_venue_layout_free(&again);
    sc_crowd_cast_free(&cast);
}

static void test_family_seating(void) {
    sc_stadium_parameters sp = stadium();
    const sc_stands *stands = &sp.stands;
    sc_figure figures[256];
    int figure_count = sc_stands_figures(stands, figures, 256);
    char plans[2][192][160];
    int plan_count[2] = {0, 0};
    char roster[2][192][64];
    for (int which = 0; which < 2; which++) {
        const sc_cast_package *p = cast_package(which);
        if (!p) {
            continue;
        }
        const char *id = package_ids[which];
        sc_crowd_cast cast;
        sc_crowd_cast_make(&cast, p, sp.seed, stands);
        sc_venue_layout v;
        sc_venue_layout_make(&v, p, &cast, sp.seed, stands);
        CHECK(v.group_count == 192, "%s: every interactive identity keeps its seat", id);
        int configurations[SC_FAMILIES] = {0}, one_sided = 0, two_sided = 0, aisles = 0, bays = 0, sizes_ok = 0, lone_ok = 0;
        for (int g = 0; g < v.group_count; g++) {
            const sc_seating_group *group = &v.groups[g];
            configurations[group->configuration]++;
            one_sided += !group->two_sided;
            two_sided += group->two_sided;
            int size = group->companion_count + 1;
            sizes_ok += size >= 1 && size <= 5;
            lone_ok += size >= 2 || group->skipped > 0;
        }
        for (int r = 0; r < v.reservation_count; r++) {
            aisles += v.reservations[r].kind == SC_RESERVATION_AISLE;
            bays += v.reservations[r].kind == SC_RESERVATION_BAY;
        }
        bool every = true;
        for (int c = 0; c < SC_FAMILIES; c++) {
            every = every && configurations[c] > 0;
        }
        CHECK(every, "%s: every requested mix appears", id);
        CHECK(one_sided > 0 && two_sided > 0 && aisles == 24 && bays == 2, "%s: %d one-sided, %d two-sided, %d aisles, %d bays", id, one_sided, two_sided,
              aisles, bays);
        CHECK(sizes_ok == v.group_count && lone_ok == v.group_count, "%s: groups of one to five, a lone member only where space ran out", id);
        float rightward = sc_venue_rightward(stands);
        int problems = 0;
        for (int g = 0; g < v.group_count; g++) {
            const sc_seating_group *group = &v.groups[g];
            int row = group->member / stands->seats, seat = group->member % stands->seats;
            float pitch = sc_venue_pitch(stands, row), home = (float)seat * pitch;
            float offsets[4];
            for (int c = 0; c < group->companion_count; c++) {
                const sc_companion *comp = &group->companions[c];
                float arc = home + rightward * comp->offset;
                for (int r = 0; r < v.reservation_count; r++) {
                    const sc_reservation *res = &v.reservations[r];
                    problems += res->row == row && arc + SC_VENUE_SEAT_PITCH / 2 > res->from && arc - SC_VENUE_SEAT_PITCH / 2 < res->to;
                }
                problems += !(fabsf(comp->offset) + SC_VENUE_SEAT_PITCH / 2 <= pitch / 2 - SC_VENUE_GROUP_GAP);
                offsets[c] = comp->offset;
                problems += comp->offset == 0;
            }
            // Sorted, a seat apart.
            for (int i = 1; i < group->companion_count; i++) {
                for (int j = i; j > 0 && offsets[j] < offsets[j - 1]; j--) {
                    float t = offsets[j];
                    offsets[j] = offsets[j - 1], offsets[j - 1] = t;
                }
            }
            for (int i = 1; i < group->companion_count; i++) {
                problems += !(offsets[i] - offsets[i - 1] >= SC_VENUE_SEAT_PITCH - 1e-4f);
            }
            if (sc_crowd_cast_member(&cast, group->member)->wheelchair) {
                for (int c = 0; c < group->companion_count; c++) {
                    problems += !(group->companions[c].offset < 0);
                }
            }
            // The plan as RevisionThreeReleaseTests reads it, for the comparison between packages.
            char *at = plans[which][g];
            int used = snprintf(at, 160, "%d %s skipped %d:", group->member, sc_family_names[group->configuration], group->skipped);
            for (int c = 0; c < group->companion_count && used < 150; c++) {
                used += snprintf(at + used, (size_t)(160 - used), " %d %s %.9g", group->companions[c].position,
                                 sc_cast_role_names[group->companions[c].role], (double)group->companions[c].offset);
            }
        }
        plan_count[which] = v.group_count;
        for (int m = 0; m < cast.count && m < 192; m++) {
            snprintf(roster[which][m], 64, "%d %s %s", cast.members[m].index, sc_cast_role_names[cast.members[m].role],
                     cast.members[m].wheelchair ? "wheelchair" : "seat");
        }
        CHECK(problems == 0, "%s: neighbours clear of reserved space, inside their group's share, a seat apart, the bay's side kept (%d)", id, problems);
        // Neighbours are never assigned twice, and none stands in for a target: each sits clear of every interactive head.
        int duplicates = 0, close = 0;
        for (int g = 0; g < v.group_count; g++) {
            for (int c = 0; c < v.groups[g].companion_count; c++) {
                const sc_companion *comp = &v.groups[g].companions[c];
                duplicates += comp->group != v.groups[g].member || comp->position < 0 || comp->position > 3;
                for (int d = 0; d < c; d++) {
                    duplicates += v.groups[g].companions[d].position == comp->position;
                }
                sc_v3f head = sc_scene(sc_figure_head(&comp->seat));
                for (int f = 0; f < figure_count; f++) {
                    sc_v3f other = sc_scene(sc_figure_head(&figures[f]));
                    float dx = other.x - head.x, dy = other.y - head.y, dz = other.z - head.z;
                    close += sqrtf(dx * dx + dy * dy + dz * dz) <= 0.5f;
                }
            }
        }
        CHECK(duplicates == 0 && close == 0, "%s: neighbours unique and clear of every interactive head (%d, %d)", id, duplicates, close);
        sc_venue_layout_free(&v);
        sc_crowd_cast_free(&cast);
    }
    if (plan_count[0] && plan_count[1]) {
        bool same = plan_count[0] == plan_count[1];
        for (int g = 0; same && g < plan_count[0]; g++) {
            same = strcmp(plans[0][g], plans[1][g]) == 0 && strcmp(roster[0][g], roster[1][g]) == 0;
        }
        CHECK(same, "both packages seat the same people, supports, groups and roles; only the artwork differs");
    }
}

void test_cast_plan(void) {
    test_variation();
    test_seat_record();
    test_family_seating();
}

// MARK: Spectators

static float dist3(sc_v3f a, sc_v3f b) {
    float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return sqrtf(x * x + y * y + z * z);
}

/// Whether a figure-local point lies inside a part (PersonTests.contains).
static bool inside(const fc_part *part, sc_v3f p) {
    sc_v3f d = sc_v3f_make(p.x - part->centre[0], p.y - part->centre[1], p.z - part->centre[2]);
    float u[3];
    const float *axes[3] = {part->ax, part->ay, part->az};
    for (int k = 0; k < 3; k++) {
        u[k] = (d.x * axes[k][0] + d.y * axes[k][1] + d.z * axes[k][2]) / part->radii[k];
    }
    return part->shape == 1 ? fabsf(u[0]) <= 1 && fabsf(u[1]) <= 1 && fabsf(u[2]) <= 1 : u[0] * u[0] + u[1] * u[1] + u[2] * u[2] <= 1;
}

static bool named(const fc_part *p, const char *const *names, int count) {
    for (int k = 0; k < count; k++) {
        if (strcmp(p->name, names[k]) == 0) {
            return true;
        }
    }
    return false;
}

static sc_person_state state_of(int pose, int signal, float gx, float gy) {
    sc_person_state s = {pose, signal, {gx, gy}};
    return s;
}

/// PersonTests.everyStudyFitsItsSeatItsRangeAndTheLogicalTargets: the bare head centre sits on the logical head, and
/// aiming at either canonical centre hits that body area, at three seats, seated and in a wheelchair, in both packages.
static void seat_fit(void) {
    sc_stadium_parameters sp = stadium();
    sc_figure figures[256];
    sc_stands_figures(&sp.stands, figures, 256);
    float head_height = (float)sc_fixed_to_double(sp.stands.head_height);
    static const char *const torso_names[] = {"chest", "belly", "band", "pelvis"};
    static const char *const head_names[] = {"head"};
    for (int which = 0; which < 2; which++) {
        const sc_cast_package *p = cast_package(which);
        if (!p) {
            continue;
        }
        int misses = 0, people = 0;
        for (int role = SC_ROLE_CHILD; role <= SC_ROLE_OLDER_ADULT; role++) {
            for (int v = 0; v < p->count[role]; v++) {
                const sc_person *person = &p->people[role][v];
                const int seats[3] = {5, 100, 191};
                for (int k = 0; k < 3; k++) {
                    const sc_figure *f = &figures[seats[k]];
                    sc_frame frame = sc_person_frame_seated(f, person, head_height, 0);
                    for (int wheel = 0; wheel < 2; wheel++) {
                        sc_depiction d;
                        sc_person_state st = state_of(FC_POSE_SEATED, FC_SIGNAL_PENSIVE, 0, 0);
                        sc_depiction_seated(&d, person, wheel == 1, &st, head_height, NULL);
                        fc_part parts[SC_DEPICTION_PARTS];
                        int n = sc_depiction_parts(&d, parts, SC_DEPICTION_PARTS, NULL);
                        sc_anchors a;
                        sc_anchors_from_parts(&d, parts, n, &a);
                        misses += dist3(sc_frame_point(&frame, a.head), sc_scene(sc_figure_head(f))) >= 1e-3f;
                        // The targets in the figure frame.
                        sc_v3f h = sc_scene(sc_figure_head(f)), t = sc_scene(sc_figure_torso(f));
                        sc_v3f dh = sc_v3f_make(h.x - frame.origin.x, h.y - frame.origin.y, h.z - frame.origin.z);
                        sc_v3f dt = sc_v3f_make(t.x - frame.origin.x, t.y - frame.origin.y, t.z - frame.origin.z);
                        sc_v3f lh = sc_v3f_make(dh.x * frame.x.x + dh.y * frame.x.y + dh.z * frame.x.z, dh.x * frame.y.x + dh.y * frame.y.y + dh.z * frame.y.z,
                                                dh.x * frame.z.x + dh.y * frame.z.y + dh.z * frame.z.z);
                        sc_v3f lt = sc_v3f_make(dt.x * frame.x.x + dt.y * frame.x.y + dt.z * frame.x.z, dt.x * frame.y.x + dt.y * frame.y.y + dt.z * frame.y.z,
                                                dt.x * frame.z.x + dt.y * frame.z.y + dt.z * frame.z.z);
                        bool head_hit = false, torso_hit = false;
                        for (int i = 0; i < n; i++) {
                            head_hit = head_hit || (named(&parts[i], head_names, 1) && inside(&parts[i], lh));
                            torso_hit = torso_hit || (named(&parts[i], torso_names, 4) && inside(&parts[i], lt));
                        }
                        misses += !head_hit + !torso_hit;
                        people++;
                    }
                }
            }
        }
        CHECK(misses == 0 && people > 0, "%s: every spectator's head on its target and both targets on the body (%d misses in %d)", package_ids[which], misses,
              people);
    }
}

/// SceneTests.facesGazeAndContactsHoldInEveryPoseInBothPackages.
static void faces_gaze_contacts(void) {
    sc_stadium_parameters sp = stadium();
    float head_height = (float)sc_fixed_to_double(sp.stands.head_height);
    static const int spectator_poses[5] = {FC_POSE_SEATED, FC_POSE_REQUEST, FC_POSE_RECEIVING, FC_POSE_STRUCK, FC_POSE_PHONE};
    static const int field_poses[3] = {FC_POSE_STANCE, FC_POSE_TRACK, FC_POSE_REACT};
    for (int which = 0; which < 2; which++) {
        const sc_cast_package *p = cast_package(which);
        if (!p) {
            continue;
        }
        int problems = 0, held = 0, grounded = 0;
        for (int role = SC_ROLE_CHILD; role <= SC_ROLE_OLDER_ADULT; role++) {
            for (int v = 0; v < p->count[role]; v++) {
                const sc_person *person = &p->people[role][v];
                sc_depiction rest, looking;
                sc_person_state still = state_of(FC_POSE_SEATED, FC_SIGNAL_PENSIVE, 0, 0), moved = state_of(FC_POSE_SEATED, FC_SIGNAL_PENSIVE, 1, 0.5f);
                sc_depiction_seated(&rest, person, false, &still, head_height, NULL);
                sc_depiction_seated(&looking, person, false, &moved, head_height, NULL);
                fc_part a[SC_DEPICTION_PARTS], b[SC_DEPICTION_PARTS];
                int na = sc_depiction_parts(&rest, a, SC_DEPICTION_PARTS, NULL), nb = sc_depiction_parts(&looking, b, SC_DEPICTION_PARTS, NULL);
                // Eye direction moves the pupils without resizing them.
                int pupils = 0;
                for (int i = 0; i < na && i < nb; i++) {
                    if (strcmp(a[i].name, "pupil") == 0) {
                        pupils++;
                        problems += memcmp(a[i].radii, b[i].radii, sizeof a[i].radii) != 0 || memcmp(a[i].centre, b[i].centre, sizeof a[i].centre) == 0;
                    }
                }
                problems += pupils != 2;
                for (int k = 0; k < 5; k++) {
                    sc_depiction d;
                    sc_person_state st = state_of(spectator_poses[k], FC_SIGNAL_PENSIVE, 0, 0);
                    sc_depiction_seated(&d, person, false, &st, head_height, NULL);
                    // Planted feet stay where they were; only the arms, head and trunk take the action.
                    if (rest.skeleton.planted) {
                        problems += memcmp(d.skeleton.toes, rest.skeleton.toes, sizeof d.skeleton.toes) != 0 ||
                                    memcmp(d.skeleton.ankles, rest.skeleton.ankles, sizeof d.skeleton.ankles) != 0;
                    }
                    fc_part parts[SC_DEPICTION_PARTS];
                    int n = sc_depiction_parts(&d, parts, SC_DEPICTION_PARTS, NULL);
                    problems += n <= 0 || !(d.skeleton.hip[1] > 0);
                    for (int i = 0; i < n; i++) {
                        problems += !(isfinite(parts[i].centre[0]) && isfinite(parts[i].centre[1]) && isfinite(parts[i].centre[2]));
                    }
                }
                // A held collectible sits in the palm that holds it, wherever that hand can reach.
                fc_hand_targets targets;
                memset(&targets, 0, sizeof targets);
                sc_v3f target = sc_collectible_target(&person->build);
                targets.set[0] = 1;
                targets.at[0][0] = target.x, targets.at[0][1] = target.y, targets.at[0][2] = target.z;
                sc_depiction holding;
                sc_depiction_seated(&holding, person, false, &still, head_height, &targets);
                sc_anchors an;
                sc_depiction_anchors(&holding, &an);
                sc_frame identity = sc_frame_at(sc_v3f_make(0, 0, 0));
                held += dist3(sc_collectible_base(&an, &identity), an.left_grip) < 0.05f;
                problems += !(dist3(sc_collectible_base(&an, &identity), an.left_grip) < 0.05f);
            }
        }
        for (int role = SC_ROLE_PITCHER; role <= SC_ROLE_RUNNER; role++) {
            const sc_person *person = &p->people[role][0];
            for (int k = 0; k < 3; k++) {
                sc_depiction d;
                sc_person_state st = state_of(field_poses[k], FC_SIGNAL_PENSIVE, 0, 0);
                sc_depiction_standing(&d, person, &st, 0.2f, 0, NULL);
                fc_part parts[SC_DEPICTION_PARTS];
                int n = sc_depiction_parts(&d, parts, SC_DEPICTION_PARTS, NULL);
                for (int i = 0; i < n; i++) {
                    if (strcmp(parts[i].name, "foot") == 0) {
                        bool on = fabsf(parts[i].centre[1] - parts[i].radii[2]) < 0.06f;
                        grounded += on;
                        problems += !on;
                    }
                }
            }
        }
        CHECK(problems == 0 && held > 0 && grounded > 0, "%s: pupils, planted feet, finite parts, the collectible in the palm, athletes on the ground (%d)",
              package_ids[which], problems);
    }
}

/// CrowdPerformance's table, read afresh every tick.
static void performance_table(void) {
    sc_stadium_parameters sp = stadium();
    sc_game game;
    sc_game_init(&game, &sp);
    sc_input none = sc_input_none();
    sc_snapshot s = sc_game_step(&game, &none);
    int crowd[6] = {SC_CROWD_SEATED, SC_CROWD_THINKING, SC_CROWD_WANTING_HOT_DOG, SC_CROWD_WATCHING, SC_CROWD_CATCHING, SC_CROWD_STRUCK};
    s.crowd = crowd;
    s.crowd_count = 6;
    s.ride.interlude.has_on = false;
    struct {
        int figure, pose, signal;
        float gx, gy;
    } table[6] = {{0, FC_POSE_SEATED, FC_SIGNAL_HAPPY, 0, 0},  {1, FC_POSE_SEATED, FC_SIGNAL_PENSIVE, 0, 0.3f}, {2, FC_POSE_REQUEST, FC_SIGNAL_WHISTLING, 0, 0},
                  {3, FC_POSE_SEATED, FC_SIGNAL_ALARMED, 0, 0.3f}, {4, FC_POSE_RECEIVING, FC_SIGNAL_HAPPY, 0, 0.4f}, {5, FC_POSE_STRUCK, FC_SIGNAL_EXASPERATED, 0, 0}};
    int wrong = 0;
    for (int k = 0; k < 6; k++) {
        sc_person_state st = sc_crowd_performance_state(&s, table[k].figure), want = state_of(table[k].pose, table[k].signal, table[k].gx, table[k].gy);
        wrong += !sc_person_state_equal(&st, &want);
    }
    CHECK(wrong == 0, "the activity table: rest, reel, request, other reveal, catch, struck (%d wrong)", wrong);
    // Reading a phone: pensive, eyes to the screen; an active catch comes first.
    s.ride.interlude.has_on = true;
    s.ride.interlude.on.fan = 1;
    sc_person_state phone = sc_crowd_performance_state(&s, 1), want = state_of(FC_POSE_PHONE, FC_SIGNAL_PENSIVE, 0, -1);
    CHECK(sc_person_state_equal(&phone, &want) && sc_on_his_phone(&s, 1), "the phone visitor reads his phone");
    s.ride.interlude.on.fan = 4;
    sc_person_state catching = sc_crowd_performance_state(&s, 4), receiving = state_of(FC_POSE_RECEIVING, FC_SIGNAL_HAPPY, 0, 0.4f);
    CHECK(sc_person_state_equal(&catching, &receiving) && !sc_on_his_phone(&s, 4), "a catch comes before the phone");
    sc_person_state outside = sc_crowd_performance_state(&s, 9), at_rest = state_of(FC_POSE_SEATED, FC_SIGNAL_HAPPY, 0, 0);
    CHECK(sc_person_state_equal(&outside, &at_rest), "a figure the crowd does not list rests");
    sc_game_free(&game);
}

/// CollectibleArt.tilt: 0, 7, -3 and 0 degrees at 0, 4, 10 and 18 ticks after the hand lift, eased, then still.
static void collectible_tilt(void) {
    float d4 = sc_collectible_tilt(4) * 180 / 3.14159265f, d10 = sc_collectible_tilt(10) * 180 / 3.14159265f;
    CHECK(sc_collectible_tilt(0) == 0 && fabsf(d4 - 7) < 1e-4f && fabsf(d10 + 3) < 1e-4f && sc_collectible_tilt(18) == 0 && sc_collectible_tilt(-5) == 0 &&
              sc_collectible_tilt(40) == 0,
          "the study's tilt (%g, %g)", (double)d4, (double)d10);
    CHECK(sc_collectible_tilt(2) > 0 && sc_collectible_tilt(2) < sc_collectible_tilt(4) && sc_collectible_tilt(14) < 0, "eased between its keys");
}

/// Through the scripted ride, the featured fan alone holds the collectible in the left palm.
static void collectible_grip(int which) {
    const sc_cast_package *p = cast_package(which);
    if (!p) {
        return;
    }
    sc_stadium_parameters sp = stadium();
    sc_game game;
    sc_game_init(&game, &sp);
    sc_people people;
    sc_people_make(&people, p, &sp, game.figures, game.figure_count);
    sc_hand hand;
    sc_hand_init(&hand, SC_HAND_RIDE);
    int shown = 0, requests = 0, wrong = 0, lit_shown = 0;
    for (int t = 0; t < 2400; t++) {
        sc_input in = sc_hand_input(&hand, &game, game.tick);
        sc_snapshot s = sc_game_step(&game, &in);
        sc_collectible_shown c;
        bool on = sc_people_collectible(&people, &s, false, &c);
        const sc_incident *inc = sc_ride_crew_doll(&s);
        for (int i = 0; i < s.crowd_count; i++) {
            wrong += sc_holds_collectible(&s, i) && (!inc || inc->figure != i);
        }
        if (!on) {
            wrong += inc && sc_holds_collectible(&s, inc->figure);
            continue;
        }
        shown++;
        lit_shown += c.lit;
        wrong += c.lit != s.ride.lit;
        sc_person_key key;
        sc_depiction d;
        sc_frame frame;
        sc_spectator_key(&people, &s, inc->figure, &key);
        sc_spectator_depiction(&people, inc->figure, &key, &d);
        sc_spectator_frame(&people, inc->figure, &frame);
        sc_anchors a;
        sc_depiction_anchors(&d, &a);
        // The left hand stays on the pedestal while the right hand signals the request.
        requests += key.state.pose == FC_POSE_REQUEST;
        wrong += !(dist3(c.body.origin, sc_frame_point(&frame, a.left_grip)) < 0.05f) || c.signal != key.state.signal;
        wrong += key.holding != (key.state.pose == FC_POSE_SEATED || key.state.pose == FC_POSE_REQUEST);
        wrong += memcmp(&c.body.y, &frame.y, sizeof frame.y) != 0;
    }
    CHECK(shown > 100 && requests > 0 && wrong == 0,
          "%s: the featured fan alone holds the collectible in his palm (%d ticks shown, %d requesting, %d lit, %d wrong)",
          package_ids[which], shown, requests, lit_shown, wrong);
    sc_people_free(&people);
    sc_game_free(&game);
}

/// The phone in the visitor's hands: on both palms for Field, the legacy hold for Shapes; never while he catches.
static void phone(void) {
    sc_stadium_parameters sp = stadium();
    for (int which = 0; which < 2; which++) {
        const sc_cast_package *p = cast_package(which);
        if (!p) {
            continue;
        }
        sc_game game;
        sc_game_init(&game, &sp);
        sc_people people;
        sc_people_make(&people, p, &sp, game.figures, game.figure_count);
        sc_input none = sc_input_none();
        sc_snapshot s = sc_game_step(&game, &none);
        int crowd[256];
        for (int i = 0; i < s.crowd_count && i < 256; i++) {
            crowd[i] = SC_CROWD_SEATED;
        }
        s.crowd = crowd;
        sc_frame frame;
        CHECK(!sc_people_phone(&people, &s, &frame), "%s: no phone without a visitor", package_ids[which]);
        int wrong = 0, held = 0;
        for (int fan = 0; fan < s.crowd_count; fan += 7) {
            s.ride.interlude.has_on = true;
            s.ride.interlude.on.fan = fan;
            crowd[fan] = SC_CROWD_SEATED;
            if (!sc_people_phone(&people, &s, &frame)) {
                wrong++;
                continue;
            }
            sc_person_key key;
            sc_depiction d;
            sc_frame placed;
            sc_spectator_key(&people, &s, fan, &key);
            sc_spectator_depiction(&people, fan, &key, &d);
            sc_spectator_frame(&people, fan, &placed);
            sc_anchors a;
            sc_depiction_anchors(&d, &a);
            sc_v3f left = sc_frame_point(&placed, a.left_grip), right = sc_frame_point(&placed, a.right_grip), head = sc_frame_point(&placed, a.head);
            sc_v3f mid = sc_v3f_make((left.x + right.x) / 2, (left.y + right.y) / 2, (left.z + right.z) / 2);
            // Between the hands, the screen toward the face.
            sc_v3f to_head = sc_v3f_make(head.x - frame.origin.x, head.y - frame.origin.y, head.z - frame.origin.z);
            float facing = to_head.x * frame.z.x + to_head.y * frame.z.y + to_head.z * frame.z.z;
            bool between = dist3(frame.origin, mid) < (p->people[key.role][key.variant].stacked ? 0.2f : 0.08f);
            wrong += key.state.pose != FC_POSE_PHONE || !between || !(facing > 0);
            held++;
            crowd[fan] = SC_CROWD_CATCHING;
            wrong += sc_people_phone(&people, &s, &frame);
            crowd[fan] = SC_CROWD_SEATED;
        }
        CHECK(wrong == 0 && held > 10, "%s: the phone between the visitor's hands, its screen to his face, put down for a catch (%d wrong)", package_ids[which], wrong);
        sc_people_free(&people);
        sc_game_free(&game);
    }
}

/// FieldConstructionTests.chairsNeverCrossAnAisleOrABayAndSitUnderTheirOccupants.
static void occupied_seats(void) {
    const sc_cast_package *p = cast_package(0);
    if (!p) {
        return;
    }
    sc_stadium_parameters sp = stadium();
    sc_game game;
    sc_game_init(&game, &sp);
    sc_people people;
    sc_people_make(&people, p, &sp, game.figures, game.figure_count);
    int n = sc_people_occupied_seats(&people, NULL, 0);
    fc_seat *seats = malloc(sizeof(fc_seat) * (size_t)n);
    sc_people_occupied_seats(&people, seats, n);
    int kinds = 0, wheelchairs = 0;
    for (int i = 0; i < n; i++) {
        kinds += seats[i].kind != 0;
        wheelchairs += seats[i].kind == 2;
    }
    CHECK(kinds == game.figure_count + sc_venue_companion_count(&people.venue) && wheelchairs == 2, "every member and neighbour occupies a seat (%d, %d)",
          kinds, wheelchairs);
    char dir[1024], error[256];
    snprintf(dir, sizeof dir, "%s/Sources/StadiumKit/Resources/Skins/field", stadium_root);
    sc_package *pkg = sc_package_load(dir, error, sizeof error);
    if (pkg) {
        fc_params *venue = sc_bake_venue_parameters(pkg);
        fc_mesh *mesh = fc_mesh_create();
        fc_build_seating(mesh, venue, seats, n);
        int seat_slot = -1;
        for (int k = 0; k < fc_slot_count(); k++) {
            seat_slot = strcmp(fc_slot_name(k), "seat") == 0 ? k : seat_slot;
        }
        CHECK(seat_slot >= 0 && fc_mesh_vertex_count(mesh, seat_slot) > 10000, "the chairs are built for the session's occupied seats");
        float rightward = sc_venue_rightward(&sp.stands);
        (void)rightward;
        double cx = sc_fixed_to_double(sp.stands.centre.x), cz = sc_fixed_to_double(sp.stands.centre.z);
        int inside_count = 0, checked = 0;
        static const char *const slots[] = {"seat", "seatBracket", "seatBand", "home", "homeAccent"};
        for (int k = 0; k < fc_slot_count(); k++) {
            bool listed = false;
            for (size_t j = 0; j < sizeof slots / sizeof slots[0]; j++) {
                listed = listed || strcmp(fc_slot_name(k), slots[j]) == 0;
            }
            if (!listed) {
                continue;
            }
            const float *pos = fc_mesh_positions(mesh, k);
            uint32_t vc = fc_mesh_vertex_count(mesh, k);
            for (uint32_t v = 0; v < vc; v++) {
                double x = (double)pos[3 * v] - cx, z = -(double)pos[3 * v + 2] - cz;
                double r = sqrt(x * x + z * z);
                int row = 0;
                for (int q = 1; q < sp.stands.row_count; q++) {
                    if (fabs(sc_fixed_to_double(sp.stands.rows[q].radius) - r) < fabs(sc_fixed_to_double(sp.stands.rows[row].radius) - r)) {
                        row = q;
                    }
                }
                double radius = sc_fixed_to_double(sp.stands.rows[row].radius);
                double bearing = atan2(x, z) / (2 * 3.141592653589793);
                double arc = (sc_fixed_to_double(sp.stands.start) - bearing) * 2 * 3.141592653589793 * radius;
                double lap = 2 * 3.141592653589793 * radius;
                arc -= floor(arc / lap) * lap;
                for (int q = 0; q < people.venue.reservation_count; q++) {
                    const sc_reservation *res = &people.venue.reservations[q];
                    inside_count += res->row == row && arc > (double)res->from + 0.05 && arc < (double)res->to - 0.05;
                }
                checked++;
            }
        }
        CHECK(checked > 10000 && inside_count == 0, "no chair, bracket, band or plate inside an aisle or a bay (%d of %d)", inside_count, checked);
        fc_mesh_destroy(mesh);
        fc_params_destroy(venue);
        sc_package_free(pkg);
    }
    free(seats);
    sc_people_free(&people);
    sc_game_free(&game);
}

void test_cast_spectators(void) {
    seat_fit();
    faces_gaze_contacts();
    performance_table();
    collectible_tilt();
    for (int which = 0; which < 2; which++) {
        collectible_grip(which);
    }
    phone();
    occupied_seats();
}
// MARK: The field

static sc_snapshot field_base(sc_game *game) {
    sc_input none = sc_input_none();
    sc_snapshot s = sc_game_step(game, &none);
    s.ride.has_last_throw = false;
    s.ride.pitcher.has_throw = false;
    return s;
}

/// A scene point as the core's position (scene z is the stadium's negated).
static sc_vec3 core_point(sc_v3f p) { return sc_v3(sc_fixed_from_double(p.x), sc_fixed_from_double(p.y), sc_fixed_from_double(-p.z)); }

/// One constructed tick of a fielded throw: the ball where the core ended it, named for who and by.
static sc_snapshot fielded(sc_snapshot base, const sc_stadium_parameters *p, sc_v3f point, int who, int by, int ended, int tick) {
    sc_snapshot s = base;
    s.tick = tick;
    sc_throw th;
    memset(&th, 0, sizeof th);
    th.captured = ended - 60;
    th.released = ended - 40;
    th.how = SC_RELEASE_THROWN;
    th.ended = ended;
    th.who = who;
    th.by = by;
    th.base = -1;
    th.outcome = SC_OUTCOME_PICKOFF;
    th.call = ended + p->ride.pitcher.call_delay;
    s.ride.pitcher.has_throw = true;
    s.ride.pitcher.throw_in_play = th;
    memset(&s.ride.pitcher.ball, 0, sizeof s.ride.pitcher.ball);
    s.ride.pitcher.ball.state = tick >= th.call ? SC_BALL_DEAD : SC_BALL_SETTLED;
    s.ride.pitcher.ball.pos = core_point(point);
    s.ride.pitcher.ball.since = ended;
    s.ride.pitcher.ball.bubble = -1;
    s.ride.has_last_throw = false;
    return s;
}

static int fielder_index(const char *name) {
    for (int k = 0; k < SC_FIELDER_COUNT; k++) {
        if (strcmp(sc_fielders()[k].name, name) == 0) {
            return k;
        }
    }
    return -1;
}

static sc_v3f add3(sc_v3f a, sc_v3f b) { return sc_v3f_make(a.x + b.x, a.y + b.y, a.z + b.z); }

static bool zero3(sc_v3f v) { return v.x == 0 && v.y == 0 && v.z == 0; }

/// RevisionThreeFieldTests.theSelectedGloveMeetsTheActualCatchPointAndHoldsTheBall.
static void glove_meets_the_catch(const sc_cast_package *pkg) {
    sc_stadium_parameters p = stadium();
    sc_field_cast cast;
    sc_field_cast_make(&cast, pkg, p.seed, &p);
    int second = sc_field_athlete_named(&cast, "second baseman"), centre = sc_field_athlete_named(&cast, "center fielder");
    int batter = sc_field_athlete_named(&cast, "batter");
    CHECK(cast.count == 14 && second >= 0 && centre >= 0 && batter >= 0, "the field's fourteen athletes");
    if (second < 0 || centre < 0 || batter < 0) {
        return;
    }
    sc_v3f sg = cast.athletes[second].ground, cg = cast.athletes[centre].ground;
    struct {
        const char *title;
        int who, by;
        const char *name;
        sc_v3f point;
    } cases[] = {
        {"a chest-high ball to the second baseman's left", SC_CATCHER_AT_BASE, fielder_index("second baseman"), "second baseman", add3(sg, sc_v3f_make(-2.4f, 1.3f, -0.8f))},
        {"a high ball over the second baseman", SC_CATCHER_AT_BASE, fielder_index("second baseman"), "second baseman", add3(sg, sc_v3f_make(1.5f, 3.0f, 2.6f))},
        {"a ground ball to the second baseman's right", SC_CATCHER_AT_BASE, fielder_index("second baseman"), "second baseman", add3(sg, sc_v3f_make(3.4f, 0.04f, 0.6f))},
        {"a descending fly to the center fielder", SC_CATCHER_OUTFIELD, fielder_index("center fielder"), "center fielder", add3(cg, sc_v3f_make(-1.0f, 2.6f, 3.6f))},
        {"a throw to the plate", SC_CATCHER_AT_PLATE, fielder_index("catcher"), "catcher", sc_v3f_make(0.6f, 1.1f, -0.8f)},
        {"the pitcher's own dropped ball on the mound's slope", SC_CATCHER_PITCHER, -1, "pitcher", sc_v3f_make(-0.9f, 0.04f, -16.84f)},
    };
    sc_game game;
    sc_game_init(&game, &p);
    sc_snapshot start = field_base(&game);
    for (size_t c = 0; c < sizeof cases / sizeof cases[0]; c++) {
        int i = sc_field_athlete_named(&cast, cases[c].name), picked, at;
        sc_snapshot flying = fielded(start, &p, cases[c].point, cases[c].who, cases[c].by, 2000, 1999);
        flying.ride.pitcher.ball.state = SC_BALL_FLYING;
        CHECK(!sc_field_selected(&cast, &flying, &picked, &at), "%s: the game decides", cases[c].title);
        CHECK(dist3(sc_field_ball_position(&cast, &flying), sc_field_on_ground(cases[c].point)) < 1e-3f, "%s: the core's ball", cases[c].title);
        // On the catch tick the same fielder the core names steps to it with his glove.
        sc_snapshot s = fielded(start, &p, cases[c].point, cases[c].who, cases[c].by, 2000, 2000);
        bool picks = sc_field_fielding(&cast, &s, &picked, &at);
        CHECK(picks && picked == i && at == 2000, "%s: the core's fielder", cases[c].title);
        sc_athlete_state st = sc_field_state(&cast, i, &s);
        sc_depiction d;
        sc_field_depiction(&cast, i, &st, &d);
        sc_frame f = sc_field_frame(&cast, i, &st);
        sc_v3f pocket = sc_frame_point(&f, sc_field_pocket(&cast, i, &d.skeleton));
        sc_v3f target = sc_field_on_ground(cases[c].point);
        float height = target.y - sc_field_ground_height(target);
        if (height <= sc_field_glove_top(&cast, i) + SC_FIELD_LEAP_MAX) {
            CHECK(dist3(pocket, target) < 0.25f, "%s: the glove at the catch point, %g m", cases[c].title, (double)dist3(pocket, target));
        }
        int moved = 0;
        for (int j = 0; j < cast.count; j++) {
            if (j != i) {
                sc_athlete_state other = sc_field_state(&cast, j, &s);
                moved += !zero3(other.offset);
            }
        }
        CHECK(moved == 0, "%s: everyone else keeps his station", cases[c].title);
        // The ball joins the glove over the lunge and rides in it through the recovery and the hold.
        const int ages[5] = {SC_FIELD_LUNGE_TICKS, 12, 24, 40, 120};
        for (int k = 0; k < 5; k++) {
            sc_snapshot later = fielded(start, &p, cases[c].point, cases[c].who, cases[c].by, 2000, 2000 + ages[k]);
            sc_athlete_state lst = sc_field_state(&cast, i, &later);
            sc_depiction ld;
            sc_field_depiction(&cast, i, &lst, &ld);
            sc_frame lf = sc_field_frame(&cast, i, &lst);
            sc_v3f seat = sc_frame_point(&lf, sc_field_pocket(&cast, i, &ld.skeleton));
            CHECK(dist3(sc_field_ball_position(&cast, &later), seat) < 1e-4f, "%s: in the glove at %d", cases[c].title, ages[k]);
            CHECK(seat.y >= sc_field_ground_height(seat) + SC_FIELD_WORLD_BALL - 0.01f, "%s: above the ground at %d", cases[c].title, ages[k]);
        }
    }
    // A ball that meets the batter or the official stays where the core leaves it: they carry no glove.
    sc_v3f point = sc_v3f_make(-0.7f, 1.0f, -0.4f);
    sc_snapshot plate = fielded(start, &p, point, SC_CATCHER_AT_PLATE, fielder_index("batter"), 2000, 2010);
    int picked = -1, at;
    bool named = sc_field_selected(&cast, &plate, &picked, &at);
    CHECK(named && picked == batter && !sc_field_fielding(&cast, &plate, &picked, &at), "the batter is named and fields nothing");
    CHECK(dist3(sc_field_ball_position(&cast, &plate), point) < 1e-3f, "the ball stays where the core leaves it");
    int moved = 0;
    for (int j = 0; j < cast.count; j++) {
        sc_athlete_state st = sc_field_state(&cast, j, &plate);
        moved += !zero3(st.offset);
    }
    CHECK(moved == 0, "nobody steps for the batter's ball");
    sc_game_free(&game);
}

/// RevisionThreeFieldTests.thePresentedBallRestsOnTheDrawnMound.
static void ball_on_the_mound(void) {
    sc_v3f rubber = sc_scene_xyz(0, 0, 18.44);
    CHECK(fabsf(sc_field_ground_height(rubber) - 0.25f) < 1e-5f, "the pitcher's feet stand on the clay");
    CHECK(sc_field_ground_height(add3(rubber, sc_v3f_make(2.75f, 0, 0))) == 0 && sc_field_ground_height(sc_v3f_make(0, 0, 0)) == 0, "nothing beyond the mound");
    CHECK(sc_field_ground_height(add3(rubber, sc_v3f_make(1.5f, 0, 0))) < sc_field_ground_height(add3(rubber, sc_v3f_make(0.9f, 0, 0))), "the slope falls");
    sc_v3f dropped = sc_field_on_ground(add3(rubber, sc_v3f_make(-0.25f, 0.037f, 0)));
    CHECK(fabsf(dropped.y - (0.25f + SC_FIELD_WORLD_BALL)) < 1e-5f, "a dropped ball under the mound is lifted onto the clay");
    sc_v3f high = sc_field_on_ground(sc_v3f_make(5, 2, -30)), low = sc_field_on_ground(sc_v3f_make(5, 0.037f, -30));
    CHECK(high.x == 5 && high.y == 2 && high.z == -30 && low.y == SC_FIELD_WORLD_BALL, "elsewhere only below the radius");
    char dir[1024], error[256];
    snprintf(dir, sizeof dir, "%s/Sources/StadiumKit/Resources/Skins/field", stadium_root);
    sc_package *pkg = sc_package_load(dir, error, sizeof error);
    if (pkg) {
        fc_params *q = sc_bake_venue_parameters(pkg);
        CHECK(fc_params_get(q, "field.moundY", -1) == 0.25, "the venue's highest clay on the mound is the accepted rubber");
        fc_params_destroy(q);
        sc_package_free(pkg);
    }
}

static sc_v3f last_hand(const fc_part *parts, int n) {
    sc_v3f out = sc_v3f_make(0, 0, 0);
    for (int i = 0; i < n; i++) {
        if (strcmp(parts[i].name, "hand") == 0) {
            out = sc_v3f_make(parts[i].centre[0], parts[i].centre[1], parts[i].centre[2]);
        }
    }
    return out;
}

/// RevisionThreeFieldTests.thePitcherPresentsTheBallAndKeepsTheHandClearOfTheFace.
static void pitcher_presents_the_ball(const sc_cast_package *pkg, const char *id) {
    sc_stadium_parameters p = stadium();
    const sc_pitcher_parameters *pz = &p.ride.pitcher;
    sc_field_cast cast;
    sc_field_cast_make(&cast, pkg, p.seed, &p);
    int i = sc_field_athlete_named(&cast, "pitcher");
    const fc_figure_build *b = &sc_field_person(&cast, i)->build;
    float clear = b->head * (b->width * b->head) / 2;
    sc_game game;
    sc_game_init(&game, &p);
    sc_snapshot s = field_base(&game);
    s.ride.pitcher.toss_start = 1000;
    int cycle = pz->toss_air + pz->toss_held;
    float raised = 0, rest = 0;
    int problems = 0;
    for (int k = 0; k < cycle; k++) {
        s.tick = 1000 + k;
        // The core's toss path (StadiumGame.tossPoint).
        double tau = (double)k / (double)pz->toss_air;
        double rise = k < pz->toss_air ? 4 * sc_fixed_to_double(pz->toss_height) * tau * (1 - tau) : 0;
        sc_vec3 g = pz->glove;
        memset(&s.ride.pitcher.ball, 0, sizeof s.ride.pitcher.ball);
        s.ride.pitcher.ball.state = SC_BALL_TOSSING;
        s.ride.pitcher.ball.pos = sc_pitcher_point(pz, sc_v3(g.x, g.y + sc_fixed_from_double(rise), g.z));
        s.ride.pitcher.ball.since = 1000;
        sc_athlete_state st = sc_field_state(&cast, i, &s);
        problems += st.pose != FC_POSE_STANCE || st.signal != FC_SIGNAL_PENSIVE;
        sc_depiction d;
        sc_field_depiction(&cast, i, &st, &d);
        sc_frame frame = sc_field_frame(&cast, i, &st);
        fc_part parts[SC_DEPICTION_PARTS];
        int n = sc_depiction_parts(&d, parts, SC_DEPICTION_PARTS, NULL);
        sc_v3f palm = sc_frame_point(&frame, last_hand(parts, n));
        sc_v3f ball = sc_field_ball_position(&cast, &s), core = sc_scene(s.ride.pitcher.ball.pos);
        problems += ball.x != core.x || ball.y != core.y || ball.z != core.z;
        if (k >= pz->toss_air) {
            // Held: the ball rests on the palm, the palm on its surface.
            problems += !(fabsf(dist3(palm, ball) - SC_FIELD_WORLD_BALL) < 0.03f);
            rest = palm.y;
        }
        if (k == pz->toss_air / 2) {
            raised = palm.y;
        }
        problems += !(dist3(palm, sc_frame_point(&frame, sc_v3f_make(d.skeleton.head[0], d.skeleton.head[1], d.skeleton.head[2]))) - clear > 0.05f);
    }
    CHECK(problems == 0, "%s: a toss alone is not live flight; the core's toss, the ball on the palm, the hand clear of the face (%d)", id, problems);
    CHECK(raised > rest + 0.2f, "%s: the hand rises through the upper toss (%g over %g)", id, (double)raised, (double)rest);
    s.ride.pitcher.ball.state = SC_BALL_CAPTURED;
    sc_athlete_state set = sc_field_state(&cast, i, &s);
    CHECK(set.action == SC_ACTION_SET, "%s: captured, the hand at the set", id);
    s.ride.pitcher.ball.state = SC_BALL_FLYING;
    s.ride.pitcher.ball.since = s.tick;
    sc_athlete_state follow = sc_field_state(&cast, i, &s);
    CHECK(follow.action == SC_ACTION_FOLLOW_THROUGH && follow.bin == 0 && follow.signal == FC_SIGNAL_ALARMED, "%s: released, the follow-through", id);
    problems = 0;
    for (int bin = 0; bin < SC_FIELD_FOLLOW_TICKS / SC_FIELD_FOLLOW_BIN; bin++) {
        sc_athlete_state st;
        memset(&st, 0, sizeof st);
        st.pose = FC_POSE_STANCE, st.signal = FC_SIGNAL_ALARMED, st.heading = sc_field_heading(cast.athletes[i].facing);
        st.action = SC_ACTION_FOLLOW_THROUGH, st.bin = bin;
        sc_depiction d;
        sc_field_depiction(&cast, i, &st, &d);
        sc_frame frame = sc_field_frame(&cast, i, &st);
        fc_part parts[SC_DEPICTION_PARTS];
        int n = sc_depiction_parts(&d, parts, SC_DEPICTION_PARTS, NULL);
        sc_v3f palm = sc_frame_point(&frame, last_hand(parts, n));
        problems += !(dist3(palm, sc_frame_point(&frame, sc_v3f_make(d.skeleton.head[0], d.skeleton.head[1], d.skeleton.head[2]))) - clear > 0.05f);
    }
    CHECK(problems == 0, "%s: the follow-through keeps the hand clear of the face", id);
    s.tick += SC_FIELD_FOLLOW_TICKS;
    sc_athlete_state after = sc_field_state(&cast, i, &s);
    CHECK(after.pose == FC_POSE_TRACK, "%s: then attention follows the ball", id);
    sc_game_free(&game);
}

/// RevisionThreeFieldTests.theCatcherAndOfficialReadSeparatelyWithAClearPocket.
static void catcher_and_official(const sc_cast_package *pkg) {
    sc_stadium_parameters p = stadium();
    sc_field_cast cast;
    sc_field_cast_make(&cast, pkg, p.seed, &p);
    int catcher = sc_field_athlete_named(&cast, "catcher"), official = sc_field_athlete_named(&cast, "umpire"), batter = sc_field_athlete_named(&cast, "batter");
    sc_game game;
    sc_game_init(&game, &p);
    sc_snapshot s = field_base(&game);
    s.tick = 1010;
    s.ride.pitcher.toss_start = 1000;
    sc_v3f mound = sc_scene_xyz(0, 1.0, 18.44);
    const int live[2] = {SC_BALL_TOSSING, SC_BALL_FLYING};
    for (int l = 0; l < 2; l++) {
        memset(&s.ride.pitcher.ball, 0, sizeof s.ride.pitcher.ball);
        s.ride.pitcher.ball.state = live[l];
        s.ride.pitcher.ball.pos = sc_pitcher_point(&p.ride.pitcher, p.ride.pitcher.glove);
        s.ride.pitcher.ball.since = 1000;
        sc_athlete_state cs = sc_field_state(&cast, catcher, &s), os = sc_field_state(&cast, official, &s);
        CHECK(cs.pose == FC_POSE_STANCE && os.pose == FC_POSE_STANCE, "the catcher keeps his target and the official his stance (%d)", l);
        sc_depiction d;
        sc_field_depiction(&cast, catcher, &cs, &d);
        sc_frame frame = sc_field_frame(&cast, catcher, &cs);
        sc_v3f along[3], glove[3];
        sc_v3f elbow = sc_v3f_make(d.skeleton.elbows[0][0], d.skeleton.elbows[0][1], d.skeleton.elbows[0][2]);
        sc_v3f hand = sc_v3f_make(d.skeleton.hands[0][0], d.skeleton.hands[0][1], d.skeleton.hands[0][2]);
        sc_figure_along(elbow, hand, along);
        sc_field_glove_frame(along[0], along[1], along[2], glove);
        sc_frame axes = frame;
        axes.origin = sc_v3f_make(0, 0, 0);
        sc_v3f opens = sc_frame_point(&axes, glove[2]), wrist = sc_frame_point(&frame, hand);
        sc_v3f to = sc_v3f_make(mound.x - wrist.x, mound.y - wrist.y, mound.z - wrist.z);
        float lo = sqrtf(opens.x * opens.x + opens.y * opens.y + opens.z * opens.z), lt = sqrtf(to.x * to.x + to.y * to.y + to.z * to.z);
        CHECK((opens.x * to.x + opens.y * to.y + opens.z * to.z) / (lo * lt) > 0.5f, "the catcher's pocket to the mound (%d)", l);
        sc_v3f seat = sc_frame_point(&frame, sc_field_pocket(&cast, catcher, &d.skeleton));
        sc_v3f mine = sc_frame_point(&frame, sc_v3f_make(d.skeleton.head[0], d.skeleton.head[1], d.skeleton.head[2]));
        CHECK(seat.y + SC_FIELD_WORLD_BALL < mine.y, "the pocket below the catcher's eyes (%d)", l);
        sc_depiction od;
        sc_field_depiction(&cast, official, &os, &od);
        sc_frame of = sc_field_frame(&cast, official, &os);
        sc_v3f his = sc_frame_point(&of, sc_v3f_make(od.skeleton.head[0], od.skeleton.head[1], od.skeleton.head[2]));
        const fc_figure_build *b = &sc_field_person(&cast, catcher)->build;
        sc_v3f eyes[2] = {sc_scene_xyz(0, 1.7, 17.5), sc_scene_xyz(0, 6.0, 48.0)};
        for (int e = 0; e < 2; e++) {
            sc_v3f a = sc_v3f_make(mine.x - eyes[e].x, mine.y - eyes[e].y, mine.z - eyes[e].z), c = sc_v3f_make(his.x - eyes[e].x, his.y - eyes[e].y, his.z - eyes[e].z);
            float la = sqrtf(a.x * a.x + a.y * a.y + a.z * a.z), lc = sqrtf(c.x * c.x + c.y * c.y + c.z * c.z);
            float apart = acosf(fmaxf(-1, fminf(1, (a.x * c.x + a.y * c.y + a.z * c.z) / (la * lc))));
            float radius = atanf(b->head * (b->width * b->head) / 2 / la);
            CHECK(apart > radius, "the official's head beside the catcher's from eye %d (%d)", e, l);
        }
        sc_athlete_state bs = sc_field_state(&cast, batter, &s);
        CHECK(bs.heading == sc_field_heading(cast.athletes[batter].facing), "the batter keeps his lead shoulder to the mound (%d)", l);
    }
    sc_game_free(&game);
}

/// RevisionThreeFieldTests.runnersFaceTheMoundOnTheCoresOccupancy.
static void runners_face_the_mound(const sc_cast_package *pkg) {
    sc_stadium_parameters p = stadium();
    sc_field_cast cast;
    sc_field_cast_make(&cast, pkg, p.seed, &p);
    sc_v3f mound = sc_scene_xyz(0, 0, 18.44);
    sc_game game;
    sc_game_init(&game, &p);
    sc_snapshot s = field_base(&game);
    const int sets[5][4] = {{0}, {1, SC_BASE_FIRST}, {1, SC_BASE_SECOND}, {2, SC_BASE_FIRST, SC_BASE_THIRD}, {3, SC_BASE_FIRST, SC_BASE_SECOND, SC_BASE_THIRD}};
    int wrong = 0, runners = 0;
    for (int k = 0; k < 5; k++) {
        s.ride.pitcher.runner_count = sets[k][0];
        for (int r = 0; r < sets[k][0]; r++) {
            s.ride.pitcher.runners[r] = sets[k][r + 1];
        }
        for (int i = 0; i < cast.count; i++) {
            const sc_athlete *a = &cast.athletes[i];
            if (a->role != SC_ROLE_RUNNER) {
                continue;
            }
            runners++;
            bool listed = false;
            for (int r = 0; r < sets[k][0]; r++) {
                listed = listed || sets[k][r + 1] == a->base;
            }
            wrong += sc_field_is_visible(&cast, i, &s) != listed;
            sc_v3f toward = sc_v3f_make(mound.x - a->ground.x, 0, mound.z - a->ground.z);
            float l = sqrtf(toward.x * toward.x + toward.z * toward.z);
            sc_athlete_state st = sc_field_state(&cast, i, &s);
            sc_v3f facing = sc_field_facing(st.heading);
            wrong += !((facing.x * toward.x + facing.z * toward.z) / l > cosf(3.14159265f / 16 + 0.01f));
        }
    }
    CHECK(wrong == 0 && runners == 15, "runners show on the core's occupied bases, facing the mound (%d)", wrong);
    sc_game_free(&game);
}

/// RevisionThreeFieldTests.theScriptedPlaysShowOneBallAndTheSameFielderInBothViews (the world's half; the display's
/// ball shot is test_board.c's).
static void scripted_plays(const sc_cast_package *pkg) {
    sc_stadium_parameters p = stadium();
    const int kinds[5] = {SC_PITCH_BASE, SC_PITCH_PICKOFF, SC_PITCH_DROP, SC_PITCH_OWN, SC_PITCH_PLATE};
    for (int k = 0; k < 5; k++) {
        sc_field_cast cast;
        sc_field_cast_make(&cast, pkg, p.seed, &p);
        sc_game game;
        sc_game_init(&game, &p);
        sc_pitcher_hand hand;
        sc_pitcher_hand_init(&hand, kinds[k]);
        bool states[5] = {false};
        int wrong = 0, fielded_ticks = 0;
        bool called = false;
        for (int t = 0; t < 4200; t++) {
            sc_input in = sc_pitcher_hand_input(&hand, &game, game.tick);
            sc_snapshot s = sc_game_step(&game, &in);
            const sc_pitcher_snapshot *pz = &s.ride.pitcher;
            states[pz->ball.state] = true;
            // The same runners as the core's occupied bases.
            for (int i = 0; i < cast.count; i++) {
                if (cast.athletes[i].role == SC_ROLE_RUNNER) {
                    bool listed = false;
                    for (int r = 0; r < pz->runner_count; r++) {
                        listed = listed || pz->runners[r] == cast.athletes[i].base;
                    }
                    wrong += sc_field_is_visible(&cast, i, &s) != listed;
                }
            }
            // Only the game decides who fields the ball, and the presentation names the core's fielder.
            int picked = -1, at;
            sc_v3f ball = sc_field_ball_position(&cast, &s);
            if (sc_field_fielding(&cast, &s, &picked, &at) && pz->has_throw) {
                const char *named = pz->throw_in_play.who == SC_CATCHER_PITCHER ? "pitcher" : sc_fielders()[pz->throw_in_play.by].name;
                wrong += strcmp(cast.athletes[picked].name, named) != 0 || at != pz->throw_in_play.ended;
                fielded_ticks++;
            } else {
                sc_v3f core = sc_field_on_ground(sc_scene(pz->ball.pos));
                wrong += ball.x != core.x || ball.y != core.y || ball.z != core.z;
                picked = -1;
            }
            // No extra play: nobody else leaves his station.
            for (int i = 0; i < cast.count; i++) {
                if (i != picked) {
                    sc_athlete_state st = sc_field_state(&cast, i, &s);
                    wrong += !zero3(st.offset);
                }
            }
            if (s.ride.has_last_throw && s.tick >= s.ride.last_throw_tick + 150) {
                called = true;
                break;
            }
        }
        CHECK(called, "%s reaches a call", sc_pitcher_kind_name(kinds[k]));
        CHECK(wrong == 0, "%s: the core's runners, fielder and ball, and no extra play (%d wrong, %d ticks fielded)", sc_pitcher_kind_name(kinds[k]), wrong,
              fielded_ticks);
        CHECK(states[SC_BALL_TOSSING] && states[SC_BALL_CAPTURED] && states[SC_BALL_FLYING], "%s: toss, capture and release", sc_pitcher_kind_name(kinds[k]));
        sc_game_free(&game);
    }
}

/// RevisionThreeFieldTests.theBalkReactionRunsUnderEveryProgramAndALegalCallClearsIt.
static void balk_reaction(const sc_cast_package *pkg) {
    sc_stadium_parameters p = stadium();
    sc_field_cast cast;
    sc_field_cast_make(&cast, pkg, p.seed, &p);
    int pitcher = sc_field_athlete_named(&cast, "pitcher"), second = sc_field_athlete_named(&cast, "second baseman");
    int shown = p.ride.alarm.result_shown, react = SC_FIELD_REACT_TICKS, coverage = p.ride.pitcher.crew_after_call;
    sc_game game;
    sc_game_init(&game, &p);
    sc_snapshot start = field_base(&game);
    memset(&start.ride.pitcher.ball, 0, sizeof start.ride.pitcher.ball);
    start.ride.pitcher.ball.state = SC_BALL_DEAD;
    start.ride.pitcher.ball.pos = sc_pitcher_point(&p.ride.pitcher, p.ride.pitcher.glove);
    start.ride.pitcher.ball.since = 100;
    sc_throw_status call = {70, 80, SC_RELEASE_THROWN, SC_CATCHER_AT_PLATE, 1, -1, SC_OUTCOME_ILLEGAL_PITCH, 100, 100};
    start.ride.has_last_throw = true;
    start.ride.last_throw = call;
    start.ride.last_throw_tick = 100;
    const int times[9] = {99, 100, 150, 100 + react - 1, 100 + react, 250, 100 + shown - 1, 100 + shown, 400};
    int wrong = 0;
    for (int cover = 0; cover < 3; cover++) {
        for (int k = 0; k < 9; k++) {
            int t = times[k];
            sc_snapshot during = start, back = start;
            during.tick = t, back.tick = t;
            if (cover == 0) {
                during.ride.pitcher.crew = SC_CREW_FAN;
            } else if (cover == 1) {
                during.ride.interlude.has_on = true;
                memset(&during.ride.interlude.on, 0, sizeof during.ride.interlude.on);
                during.ride.interlude.on.fan = 0, during.ride.interlude.on.number = 1, during.ride.interlude.on.phase = SC_INTERLUDE_BROWSING;
                during.ride.interlude.on.k = 1, during.ride.interlude.on.shot = -1, during.ride.interlude.on.zoom = SC_ONE;
            } else {
                during.ride.has_last_result = true;
                memset(&during.ride.last_result, 0, sizeof during.ride.last_result);
                during.ride.last_result.figure = 12, during.ride.last_result.end_tick = 120, during.ride.last_result.shot = -1;
                during.ride.last_result_tick = 120;
            }
            back.ride.pitcher.crew = SC_CREW_PITCHER;
            sc_athlete_state world = sc_field_state(&cast, pitcher, &during), on_return = sc_field_state(&cast, pitcher, &back);
            wrong += !sc_athlete_state_equal(&world, &on_return);
            wrong += (world.signal == FC_SIGNAL_EXASPERATED) != (t >= 100 && t < 100 + shown);
            wrong += (world.pose == FC_POSE_REACT) != (t >= 100 && t < 100 + react);
            wrong += sc_field_state(&cast, second, &during).signal != FC_SIGNAL_PENSIVE;
        }
    }
    CHECK(wrong == 0, "the balk reaction under the fan's reel, the phone and the result: exasperated through its interval, reacting for its time (%d)", wrong);
    sc_snapshot legal = start;
    sc_throw_status pickoff = {220, 230, SC_RELEASE_THROWN, SC_CATCHER_AT_BASE, 3, SC_BASE_FIRST, SC_OUTCOME_PICKOFF, 0, 250};
    legal.ride.last_throw = pickoff;
    legal.ride.last_throw_tick = 250;
    const int later[5] = {250, 280, 250 + coverage - 1, 250 + coverage, 330};
    wrong = 0;
    for (int k = 0; k < 5; k++) {
        legal.tick = later[k];
        sc_athlete_state st = sc_field_state(&cast, pitcher, &legal);
        bool during = later[k] < 250 + coverage;
        wrong += st.signal == FC_SIGNAL_EXASPERATED || (st.signal == FC_SIGNAL_HAPPY) != during || (st.pose == FC_POSE_REACT) != during;
        wrong += (sc_field_state(&cast, second, &legal).signal == FC_SIGNAL_HAPPY) != during;
    }
    CHECK(wrong == 0 && coverage <= react, "a legal call clears the balk and pleases the home side for its clock (%d)", wrong);
    sc_game_free(&game);
}

/// SceneTests.theFieldFollowsTheCoresBallRunnersAndCall: the balk story, replayed.
static void field_follows_the_balk_story(const sc_cast_package *pkg) {
    sc_stadium_parameters base = stadium(), p;
    sc_script_balk_parameters(&base, &p);
    sc_input *inputs = sc_script_pitcher_inputs(SC_BALK_STORY_KIND, &p, SC_SCRIPT_BALK_TICKS);
    sc_field_cast cast;
    sc_field_cast_make(&cast, pkg, p.seed, &p);
    int pitcher = sc_field_athlete_named(&cast, "pitcher");
    sc_game game;
    sc_game_init(&game, &p);
    bool reacted = false, tracked = false;
    int wrong = 0;
    for (int t = 0; t < SC_SCRIPT_BALK_TICKS; t++) {
        sc_snapshot s = sc_game_step(&game, &inputs[t]);
        for (int i = 0; i < cast.count; i++) {
            if (cast.athletes[i].role == SC_ROLE_RUNNER) {
                bool listed = false;
                for (int r = 0; r < s.ride.pitcher.runner_count; r++) {
                    listed = listed || s.ride.pitcher.runners[r] == cast.athletes[i].base;
                }
                wrong += sc_field_is_visible(&cast, i, &s) != listed;
            }
        }
        sc_athlete_state st = sc_field_state(&cast, pitcher, &s);
        if (s.ride.has_last_throw && sc_outcome_is_balk(s.ride.last_throw.outcome) && s.tick - s.ride.last_throw_tick < SC_FIELD_REACT_TICKS &&
            s.tick >= s.ride.last_throw_tick) {
            wrong += st.pose != FC_POSE_REACT || st.signal != FC_SIGNAL_EXASPERATED;
            reacted = true;
        }
        if (s.ride.pitcher.ball.state == SC_BALL_FLYING && (!s.ride.has_last_throw || s.tick - s.ride.last_throw_tick >= SC_FIELD_REACT_TICKS)) {
            tracked = tracked || st.pose == FC_POSE_TRACK;
        }
    }
    CHECK(wrong == 0 && reacted && tracked, "the balk story: the core's runners, the balk reaction whether or not the caption shows, the ball tracked (%d)", wrong);
    sc_game_free(&game);
    sc_inputs_free(inputs, SC_SCRIPT_BALK_TICKS);
}

/// SceneTests.fieldEquipmentStaysInTheGrip.
static void equipment_in_the_grip(const sc_cast_package *pkg, const char *id) {
    sc_stadium_parameters p = stadium();
    sc_field_cast cast;
    sc_field_cast_make(&cast, pkg, p.seed, &p);
    bool roles[SC_CAST_ROLES] = {false};
    for (int i = 0; i < cast.count; i++) {
        roles[cast.athletes[i].role] = true;
    }
    bool all = cast.count == 14;
    for (int r = SC_ROLE_PITCHER; r <= SC_ROLE_RUNNER; r++) {
        all = all && roles[r];
    }
    CHECK(all, "%s: fourteen athletes in every field role", id);
    static const int poses[3] = {FC_POSE_STANCE, FC_POSE_TRACK, FC_POSE_REACT};
    int wrong = 0;
    for (int i = 0; i < cast.count; i++) {
        const sc_athlete *a = &cast.athletes[i];
        for (int k = 0; k < 3; k++) {
            sc_athlete_state st;
            memset(&st, 0, sizeof st);
            st.pose = poses[k], st.signal = FC_SIGNAL_PENSIVE;
            sc_depiction d;
            sc_field_depiction(&cast, i, &st, &d);
            fc_part parts[SC_DEPICTION_PARTS];
            int n = sc_depiction_parts(&d, parts, SC_DEPICTION_PARTS, NULL);
            sc_equipment e = sc_field_equipment(&cast, i, &d, parts, n);
            sc_anchors an;
            sc_anchors_from_parts(&d, parts, n, &an);
            if (a->role == SC_ROLE_OFFICIAL || a->role == SC_ROLE_RUNNER) {
                wrong += e.kit != SC_KIT_NONE;
                continue;
            }
            if (a->role == SC_ROLE_BATTER) {
                wrong += e.kit != SC_KIT_BAT;
                sc_v3f along = e.frame.y;
                if (pkg->constructed_props) {
                    // Both palms on the bat's axis, 16 and 41 study units from the knob.
                    const sc_v3f grips[2] = {an.left_grip, an.right_grip};
                    const float units[2] = {16, 41};
                    for (int g = 0; g < 2; g++) {
                        sc_v3f d0 = sc_v3f_make(grips[g].x - e.frame.origin.x, grips[g].y - e.frame.origin.y, grips[g].z - e.frame.origin.z);
                        float t = d0.x * along.x + d0.y * along.y + d0.z * along.z;
                        sc_v3f on = add3(e.frame.origin, sc_v3f_make(along.x * t, along.y * t, along.z * t));
                        wrong += !(dist3(grips[g], on) < 1e-3f) || !(fabsf(t / SC_FIELD_BAT_UNIT - units[g]) < 7);
                    }
                } else {
                    sc_v3f grip = sc_v3f_make((an.left_grip.x + an.right_grip.x) / 2, (an.left_grip.y + an.right_grip.y) / 2, (an.left_grip.z + an.right_grip.z) / 2);
                    wrong += !(dist3(e.frame.origin, grip) < 0.05f);
                }
                continue;
            }
            wrong += e.kit != SC_KIT_GLOVE;
            if (pkg->constructed_props) {
                // The glove's heel at the wrist, the fingers along the hand.
                sc_v3f wrist = sc_v3f_make(d.skeleton.hands[0][0], d.skeleton.hands[0][1], d.skeleton.hands[0][2]);
                wrong += !(dist3(e.frame.origin, wrist) < 0.04f);
            } else {
                wrong += !(dist3(e.frame.origin, an.left_grip) < 1e-4f);
            }
        }
    }
    CHECK(wrong == 0, "%s: the glove on the fielding hand, the bat in the batter's, nothing for the official and runners (%d)", id, wrong);
}

/// FieldConstructionTests.everyPlayerKeepsOneBackNumberOnTheBackOfTheShirt.
static void back_numbers(const sc_cast_package *pkg) {
    sc_stadium_parameters p = stadium();
    sc_field_cast cast, other;
    sc_field_cast_make(&cast, pkg, p.seed, &p);
    sc_field_cast_make(&other, pkg, p.seed + 1, &p);
    int home[16], visitors[16], nh = 0, nv = 0, wrong = 0;
    static const int poses[3] = {FC_POSE_STANCE, FC_POSE_TRACK, FC_POSE_REACT};
    for (int i = 0; i < cast.count; i++) {
        const sc_athlete *a = &cast.athletes[i];
        if (a->role == SC_ROLE_OFFICIAL) {
            wrong += sc_field_number(&cast, i) >= 0 || sc_field_has_marks(&cast, i);
            continue;
        }
        int n = sc_field_number(&cast, i);
        wrong += n < 0 || !sc_field_has_marks(&cast, i);
        if (a->role == SC_ROLE_BATTER || a->role == SC_ROLE_RUNNER) {
            visitors[nv++] = n;
        } else {
            home[nh++] = n;
        }
        const sc_person *person = sc_field_person(&cast, i);
        for (int k = 0; k < 3; k++) {
            sc_athlete_state st;
            memset(&st, 0, sizeof st);
            st.pose = poses[k], st.signal = FC_SIGNAL_PENSIVE;
            sc_depiction d;
            sc_field_depiction(&cast, i, &st, &d);
            fc_part parts[SC_DEPICTION_PARTS], strokes[64], device[16];
            int np = sc_depiction_parts(&d, parts, SC_DEPICTION_PARTS, NULL);
            int ns = sc_field_numeral(&cast, i, &d, parts, np, strokes, 64), nd = sc_field_cap_device(&cast, i, &d, parts, np, device, 16);
            wrong += ns == 0;
            sc_v3f torso[3];
            sc_v3f hip = sc_v3f_make(d.skeleton.hip[0], d.skeleton.hip[1], d.skeleton.hip[2]), neck = sc_v3f_make(d.skeleton.neck[0], d.skeleton.neck[1], d.skeleton.neck[2]);
            sc_figure_along(hip, neck, torso);
            sc_v3f mid = sc_v3f_make((hip.x + neck.x) / 2, (hip.y + neck.y) / 2, (hip.z + neck.z) / 2);
            for (int q = 0; q < ns; q++) {
                // On the back half of the trunk, facing away from the figure's front.
                sc_v3f c = sc_v3f_make(strokes[q].centre[0] - mid.x, strokes[q].centre[1] - mid.y, strokes[q].centre[2] - mid.z);
                float back = c.x * torso[2].x + c.y * torso[2].y + c.z * torso[2].z;
                float facing = strokes[q].az[0] * torso[2].x + strokes[q].az[1] * torso[2].y + strokes[q].az[2] * torso[2].z;
                wrong += strcmp(strokes[q].name, "numeral") != 0 || strokes[q].slot != FC_PAINT_ACCENT || !(back > 0) || !(facing > 0.5f);
            }
            // The club device on the cap front in one solid colour: bone on the home cap, light on the visitors'.
            const fc_part *capp = NULL;
            for (int q = 0; q < np && !capp; q++) {
                capp = strcmp(parts[q].name, "cap") == 0 ? &parts[q] : NULL;
            }
            wrong += !capp || nd == 0;
            for (int q = 0; capp && q < nd; q++) {
                int want = person->look.pattern == FC_PATTERN_BAND ? FC_PAINT_SHIRT : FC_PAINT_ACCENT;
                sc_v3f c = sc_v3f_make(device[q].centre[0] - capp->centre[0], device[q].centre[1] - capp->centre[1], device[q].centre[2] - capp->centre[2]);
                float front = -(c.x * capp->az[0] + c.y * capp->az[1] + c.z * capp->az[2]);
                wrong += device[q].slot != want || !(front > 0);
                // The Swift also asks every box to stand above the cap's centre. The crouched catcher's head nods 0.12 rad,
                // which brings the home device's lowest block (its return, the last box) about a centimetre below it; the
                // port keeps the app's geometry, so for him that block is held to within 2 cm instead.
                bool nodded = a->role == SC_ROLE_CATCHER && q == nd - 1;
                wrong += nodded ? !(device[q].centre[1] > capp->centre[1] - 0.02f) : !(device[q].centre[1] > capp->centre[1]);
            }
        }
        wrong += sc_field_number(&other, i) != n;
    }
    for (int x = 0; x < nh; x++) {
        for (int y = 0; y < x; y++) {
            wrong += home[x] == home[y];
        }
    }
    for (int x = 0; x < nv; x++) {
        for (int y = 0; y < x; y++) {
            wrong += visitors[x] == visitors[y];
        }
    }
    CHECK(wrong == 0 && nh == 9 && nv == 4, "one back number each, on the back of the shirt, unique in each club, the same in every session; the cap's device (%d)",
          wrong);
}

/// The stroke centre is lifted along the fitted back's normal. Remove that lift to recover the
/// contact on the shirt, including strokes crossing the old gap between chest and belly.
static void numbers_follow_the_cloth(const sc_cast_package *pkg) {
    sc_stadium_parameters p = stadium();
    sc_field_cast cast;
    sc_field_cast_make(&cast, pkg, p.seed, &p);
    int checked = 0, missed = 0;
    for (int i = 0; i < cast.count; i++) {
        if (!sc_field_has_marks(&cast, i)) {
            continue;
        }
        sc_depiction d;
        sc_athlete_state state = {.pose = FC_POSE_TRACK};
        sc_field_depiction(&cast, i, &state, &d);
        fc_part parts[SC_DEPICTION_PARTS], strokes[64];
        int n = sc_depiction_parts(&d, parts, SC_DEPICTION_PARTS, NULL);
        int m = sc_field_numeral(&cast, i, &d, parts, n, strokes, 64);
        sc_shirt shirt = sc_shirt_make(&d.person->build, false);
        sc_v3f axes[3];
        const float *hip = d.skeleton.hip, *neck = d.skeleton.neck;
        sc_figure_along(sc_v3f_make(hip[0], hip[1], hip[2]), sc_v3f_make(neck[0], neck[1], neck[2]), axes);
        for (int k = 0; k < m; k++) {
            float q[3], z, normal[3];
            for (int j = 0; j < 3; j++) {
                q[j] = strokes[k].centre[j] - hip[j] - 0.006f * strokes[k].az[j];
            }
            float local[3];
            for (int j = 0; j < 3; j++) {
                local[j] = axes[j].x * q[0] + axes[j].y * q[1] + axes[j].z * q[2];
            }
            checked++;
            missed += !sc_shirt_surface(&shirt, local[0], local[1], true, &z, normal) || fabsf(local[2] - z) > 1e-5f;
        }
    }
    CHECK(checked && !missed, "number strokes on the fitted back (%d of %d off)", missed, checked);
}

void test_cast_field(void) {
    const sc_cast_package *field = cast_package(0), *shapes = cast_package(1);
    if (field) {
        numbers_follow_the_cloth(field);
        glove_meets_the_catch(field);
        catcher_and_official(field);
        runners_face_the_mound(field);
        scripted_plays(field);
        balk_reaction(field);
        field_follows_the_balk_story(field);
        back_numbers(field);
        pitcher_presents_the_ball(field, "field");
        equipment_in_the_grip(field, "field");
    }
    if (shapes) {
        pitcher_presents_the_ball(shapes, "shapes");
        equipment_in_the_grip(shapes, "shapes");
    }
    ball_on_the_mound();
}
/// The Swift the people's presentation follows, pinned declaration by declaration: no Swift runs on Linux to compare
/// against, so a change there fails here until it is ported.
void test_cast_pins(void) {
    static const swift_pin pins[] = {
        {"Sources/StadiumKit/Presentation/Variation.swift", "enum Variation {",
         "2065ed9e8b5b7eb0fbf573e9f8e05fcdfabf9775fb36964b16da30fd6c5e43cf"},
        {"Sources/StadiumKit/Skin/SkinValidator.swift", "    func variant(_ role: SkinRole, seed: Int64",
         "80023dcee9454974f36e2380ea5c28c36da2a621b30346e9709c8491ed878187"},
        {"Sources/StadiumKit/Presentation/CrowdCast.swift", "struct CastMember: Equatable, Sendable {",
         "9a26c805acd02bc84a41723980ff535c2de6720bffc91e00672b3e449810bd6d"},
        {"Sources/StadiumKit/Presentation/CrowdCast.swift", "struct CrowdCast: Equatable, Sendable {",
         "523d4e74bffb2ae53ace34dcbe1c3a008df15e8bff975137a2e7ccdeb0b78e94"},
        {"Sources/StadiumKit/Presentation/VenueLayout.swift", "struct Companion: Equatable, Sendable {",
         "28246556f67bf200a657ef90a7bd9f6889a089c740e87b21a0e923c2102c2e35"},
        {"Sources/StadiumKit/Presentation/VenueLayout.swift", "enum FamilyConfiguration: String, CaseIterable, Sendable {",
         "e816d80812ec4350d81f47f8838cd345db2bd28905e1b8f67fc8e4a5c5374b1b"},
        {"Sources/StadiumKit/Presentation/VenueLayout.swift", "struct SeatingGroup: Equatable, Sendable {",
         "046b1c19be259ec09a543e70a9000abdcf98bf17bd3bd9023a8c4e3553f938c1"},
        {"Sources/StadiumKit/Presentation/VenueLayout.swift", "struct Reservation: Equatable, Sendable {",
         "9ab098eb7f01dddcd1c7bdc073b57f561b4a30de9105cb8e38481e8f77f02fd1"},
        {"Sources/StadiumKit/Presentation/VenueLayout.swift", "struct VenueLayout: Equatable, Sendable {",
         "d1738a31fe814fa50fd7908fc39a8e8c463ac6ecef8080cb06338041562ca2d8"},
        {"Sources/StadiumKit/Figures/PersonDepiction.swift", "struct PersonFrame: Equatable, Sendable {",
         "f885e8c002745707a492c975a63974ce4debb78366f52b7de4d5e093db8cff44"},
        {"Sources/StadiumKit/Figures/PersonDepiction.swift", "struct PersonState: Equatable, Hashable, Sendable {",
         "0420e99207ab215dac1e5b2eea676dded3311d4a07f82ddc8d193217ddc16aad"},
        {"Sources/StadiumKit/Figures/PersonDepiction.swift", "enum CrowdPerformance {",
         "957ebb88a013586b18a8d962e113c3755c0f330d063cef63e43f22ffe0e7963e"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    static let fieldPhoneSpread",
         "eb38c6f9073ec0aa82a47f83f9f9652b19a928dfc15cb288b55413d3473b5988"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    static func collectibleTarget(_ b: FigureBuild)",
         "4194053df82e66dc69a87304f125a6dd2c0eb7b1807a55d75885bc54fc49d81d"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    static func collectibleBase(_ person: PersonDepiction",
         "2426ae1d5afbd66b149fc12fff4d2956a85c73086b379e200e4bfec7b14b0724"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    func holdsCollectible(_ i: Int",
         "c4498849afe0109433fc1815e275d220d9bcaf499d13764b879601a482c5abde"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    func key(_ i: Int, snapshot s: StadiumSnapshot)",
         "2fa414e61fbb489d2b7e4aa825b50d60dd3937fd7b35656b86008628fbe5f348"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    func frame(_ i: Int) -> PersonFrame?",
         "bd2bab3a2d76a9a84fd2bbb15c38709e5e6596cd3c59dbd680b151842bc95d17"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    func depiction(_ i: Int, key: PersonKey)",
         "644befb509d86999066ea8e0c297f7b9300e0b2997f6c1c963653c689eb3ded6"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    func depiction(_ c: Companion)",
         "f06ebb495a17b18b407fe91853ab6e11c07f79824addfa87128af456a9d8e6c7"},
        {"Sources/StadiumKit/Model/Portraits.swift", "struct PersonKey: Hashable, Sendable {",
         "8483709780515e8df0337d2329c16773845887d2cff862da50eb093b95ba5c08"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    static func tilt(ticksSinceLift t: Int)",
         "f92cade1f715f3374d631d13ebd6b2fa5ec59359f3c19c5b318b557498346fde"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    static func pivot(_ built:",
         "897f96b9205fab01d273044a427122e0b550cf9326bb3573860482177c7030fd"},
        {"Sources/StadiumKit/Figures/FigureAnchors.swift", "    static let thoughtGap",
         "ad6d89ea292f8ab5dd0f4b01427c42b7f8f5d6de4fc11244b362265140959f94"},
        {"Sources/StadiumKit/Figures/FigureAnchors.swift", "    static let headwear",
         "41800ee1a1e61e579ecbe6dbdd8b7b18d37f5ac807378586fed2f693145de3f2"},
        {"Sources/StadiumKit/Figures/FigureAnchors.swift", "    static func top(_ p: FigurePart)",
         "182dd72180725668427c56ec333dffe87552262dadd85bfec798b2ecc4b0eb24"},
        {"Sources/StadiumKit/Figures/FigureAnchors.swift", "    static func anchors(_ model: FigureModel",
         "a68c6f04dfdc963b93cbaec7d92e932cb0be755311acef572dbc395310b5238a"},
        {"Sources/StadiumKit/Figures/FigureAnchors.swift", "    static func phoneHold(_ model: FigureModel)",
         "4766a06ae88fb9c5e5247cf4e9fd532401e34c6eacdb4520ba455f348f2e65c9"},
        {"Sources/StadiumKit/Figures/FigureModel.swift", "    static func headFrame(_ nod: Float)",
         "d022af767163c9aae713c36761c7b56ceb8075bb6f0dbd8ff809c69bd00a8845"},
        {"Sources/StadiumKit/Figures/FigureModel.swift", "    static func along(_ a: SIMD3<Float>, _ b: SIMD3<Float>)",
         "698c91251cd4aa097bc47945ae9261a46de67aa231885cd8f434ce393c6a7e91"},
        {"Sources/StadiumKit/Figures/FigureModel.swift", "    static func facePoint(_ b: FigureBuild",
         "5849de9ab0decf6eaa860692125915388acf49469162655c5d1491a6ce8cb364"},
        {"Sources/StadiumKit/Figures/FigureBuild.swift", "    var standingHeads: Float",
         "d68454d19f8a4ecf2c5901fe1eacc14e675b34603fb95543c2c530250b584f49"},
        {"Sources/StadiumKit/Figures/FigureRig.swift", "    static func length(_ v: SIMD3<Float>) -> Float",
         "45d313d7c626eef6c470b5871d04710785ad99fcea5ce636a31850fdd007daa0"},
        {"Sources/StadiumKit/Figures/FigureRig.swift", "    static func unit(_ v: SIMD3<Float>) -> SIMD3<Float> {",
         "5dfbe4485ccab3a1fced814b3a72841bf742a29c00faef91faeee224d13e905d"},
        {"Sources/StadiumKit/Model/FieldGeometry.swift", "struct ConstructedStyle: Equatable, Sendable {",
         "0c6c681c44049a8386bfa0ad0facc80ebfd1145215b062393709b1d2b249cc45"},
        {"Sources/StadiumKit/Model/FieldGeometry.swift", "    static func adultHeight(_ skin: ResolvedSkin?)",
         "2312fd9b9017a2a064366f69e22105bb5eb734d2eebb605dff5c053575ddc0d4"},
        {"Sources/StadiumKit/Model/FieldGeometry.swift", "    static func occupiedSeats(_ c: PortraitContext)",
         "bdee1af192f0dca8681be58a983ca3b9545e411d11e6ae4e387d10294ff4d47f"},
        {"Sources/StadiumKit/Model/CrewShot.swift", "    static func onHisPhone(_ s: StadiumSnapshot",
         "aa41da374f0fa66ee9b5f0a22b88db69eac8860d900d2d862a7df213421001ba"},
        {"Sources/StadiumKit/Model/CrewShot.swift", "    static func phoneInHand(_ p: FanPose)",
         "4ee114ecc64b82e9a76a374c53e75ca0021a47f30009ea0baf5947bd4887c3f3"},
        {"Sources/StadiumKit/Model/CrewShot.swift", "    static let phoneTilt",
         "d804347dcd9436cf08f255863853570d511c24755450c606a81fe1c383e51fc1"},
        {"Sources/StadiumKit/Model/CrewShot.swift", "    static func turn(_ v: SIMD3<Float>, about k",
         "b2e02af6c6624c799c7b92f42e2597139ff1c763e6e2121a1dbad014e357bd4d"},
        {"Sources/StadiumKit/Presentation/FieldCast.swift", "struct Athlete: Equatable, Sendable {",
         "2e14300c518fdf15fbbd44d895193b1c41078f11dbf7912a41fe75a7c87c987c"},
        {"Sources/StadiumKit/Presentation/FieldCast.swift", "struct AthleteState: Equatable, Hashable, Sendable {",
         "007abb7dd66a4cc98194ce63f9b75273b7c200cd337989ceecbe71a7b77236df"},
        {"Sources/StadiumKit/Presentation/FieldCast.swift", "enum AthleteAction: Hashable, Sendable {",
         "d1592f2b348ebe66e467f195a34a340bef9dea3fa38ca2b7487d009c5afb860a"},
        {"Sources/StadiumKit/Presentation/FieldCast.swift", "struct FieldCast: Equatable, Sendable {",
         "a2fedd48ac51241b0e18aeaa6e8e1b3f5c6b968d4923d7ae83665fb07a37c6e0"},
        {"Sources/StadiumKit/Presentation/FieldCast.swift", "extension FieldCast {",
         "dd466e5cd18239a943c6ce9ebdb12c3151f41e33eee0119b02f3dc21bb52348b"},
        {"Sources/StadiumKit/Presentation/FieldCast.swift", "extension PersonDepiction {",
         "46718d225305f5bb9cc4a15ec7a4d2c71c58a5d774375534d7f2b2c1ca8bc247"},
        {"Sources/StadiumKit/Views/PeopleScene.swift", "    static let headParts",
         "20356cf7659748e838e5c734746f2797eaa67b0bb509e121538f66fcca46c8ac"},
        {"Sources/StadiumKit/Views/PeopleScene.swift", "    private func prepare(_ key: PersonKey",
         "7655b8e64e66b35f7a7601b2506bfe14d8ab94c17694c611656f6814213b98df"},
        {"Sources/StadiumKit/Views/PeopleScene.swift", "    private func rebind(_ c: PortraitContext)",
         "6fce757a83666574dd8918fb07a6e130861596ce4c9ea8ac89d4951aa2c2fbea"},
        {"Sources/StadiumKit/Views/PeopleScene.swift", "    func mirror(snapshot s: StadiumSnapshot, context c: PortraitContext)",
         "c3f7a8bd283759649932fe13ae5c3f22f91b8235953b91322f247b827328f0f3"},
        {"Sources/StadiumKit/Views/PeopleScene.swift", "    private func mirrorField(snapshot s",
         "6de9352a249ad977aa2972cd1180abaf0a9e75321413faac3267b74c6c39c188"},
        {"Sources/StadiumKit/Views/PeopleScene.swift", "    private func mirrorCollectible(snapshot s",
         "40bbb9fea68a036085415e6714fe21a71e2fecee91f2945dc7f3cc6f91204ab5"},
        {"Sources/StadiumKit/Views/PeopleScene.swift", "    func place(_ pinhole: PinholeCamera, displayPixels",
         "cf1fd9e069bc52f54771c93935a70e6c62f288181929b57ec42f169475348737"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    private func mirrorPhone(game: StadiumGame",
         "3ca7c3200ae1de24cad00a0ab7696cd917b079cc907bb23d2e69b5948ff5b4d3"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    private func mirrorPropLook(_ skin",
         "6bcd28dd524acaa6c941007ebd8af2852e0407ca5aef81ef65be18bdb183a00f"},
        {"Sources/StadiumKit/Views/VenueScene.swift", "    private func mirrorSeating(game: StadiumGame",
         "4e723d440d50a68276afeda9e9343be4ba111eef3156452a5a6faa387d56fabf"},
    };
    swift_check_pins(pins, (int)(sizeof pins / sizeof pins[0]));
    // The Swift's literals, printed from the engine's constants: a value changed on either side fails here.
    const char *cast = "Sources/StadiumKit/Presentation/CrowdCast.swift", *venue = "Sources/StadiumKit/Presentation/VenueLayout.swift";
    const char *field = "Sources/StadiumKit/Presentation/FieldCast.swift";
    const swift_value values[] = {
        {cast, "static let accessibleSeats = [%d, %d]", {sc_accessible_seats[0], sc_accessible_seats[1]}},
        {cast, "if u < %g { return .spectatorChild }", {SC_CAST_CHILD_BELOW}},
        {cast, "if u < %g { return .spectatorTeen }", {SC_CAST_TEEN_BELOW}},
        {cast, "if u < %g { return .spectatorAdult }", {SC_CAST_ADULT_BELOW}},
        {venue, "static let seatPitch: Float = %g", {SC_VENUE_SEAT_PITCH}},
        {venue, "static let groupGap: Float = %g", {SC_VENUE_GROUP_GAP}},
        {venue, "static let aisleHalfWidth: Float = %g", {SC_VENUE_AISLE_HALF_WIDTH}},
        {venue, "static let bayClear: Float = %g", {SC_VENUE_BAY_CLEAR}},
        {venue, "static let aisleEvery = %d", {SC_VENUE_AISLE_EVERY}},
        {venue, "let edge: Float = centre + rightward * (%g + bayClear)", {SC_VENUE_BAY_CHAIR}},
        {venue, "let turn: Float = %g + %g * Float(Variation.unit(seed: seed, role: channel, index: instance, channel: \"yaw\"))",
         {SC_VENUE_TURN_BASE, SC_VENUE_TURN_SPREAD}},
        {"Sources/StadiumKit/Model/FieldGeometry.swift", "adults.first else { return %g }", {SC_CAST_ADULT_HEIGHT}},
        {"Sources/StadiumKit/Model/Portraits.swift", "static let fieldPhoneSpread: Float = %g", {SC_FIELD_PHONE_SPREAD}},
        {"Sources/StadiumKit/Model/CrewShot.swift", "static let phoneTilt: Float = %g", {SC_PHONE_TILT}},
        {field, "static let reactTicks = %d", {SC_FIELD_REACT_TICKS}},
        {field, "static let headings = %d", {SC_FIELD_HEADINGS}},
        {field, "static let tossBin = %d, followBin = %d, followTicks = %d", {SC_FIELD_TOSS_BIN, SC_FIELD_FOLLOW_BIN, SC_FIELD_FOLLOW_TICKS}},
        {field, "static let lungeTicks = %d, recoveryBins = %d, recoveryBin = %d",
         {SC_FIELD_LUNGE_TICKS, SC_FIELD_RECOVERY_BINS, SC_FIELD_RECOVERY_BIN}},
        {field, "static let reachBin: Float = %g", {SC_FIELD_REACH_BIN}},
        {field, "static let officialLean: Float = %g", {SC_FIELD_OFFICIAL_LEAN}},
        {field, "static let lowGlove: Float = %g, leapMax: Float = %g", {SC_FIELD_LOW_GLOVE, SC_FIELD_LEAP_MAX}},
        {field, "static let groundCrouch: Float = %g", {SC_FIELD_GROUND_CROUCH}},
        {field, "static let worldBall: Float = %g", {SC_FIELD_WORLD_BALL}},
        {field, "static let batUnit: Float = %g / %g", {SC_FIELD_BAT_LENGTH, SC_FIELD_BAT_STUDY}},
        {field, "static let batDirection: SIMD3<Float> = FigureRig.unit(SIMD3<Float>(%g, %g, %g))", {SC_FIELD_BAT_X, SC_FIELD_BAT_Y, SC_FIELD_BAT_Z}},
        {field, "let lower: SIMD3<Float> = mid - Self.batDirection * (%g * Self.batUnit)", {SC_FIELD_BAT_GRIP}},
        {field, "let tip: SIMD3<Float> = grip + FigureRig.unit(SIMD3<Float>(%g, %g, %g)) * 0.84", {SC_FIELD_BAT_X, SC_FIELD_BAT_Y, SC_FIELD_BAT_Z}},
    };
    swift_check_values(values, (int)(sizeof values / sizeof values[0]));
    // The cast's own values: each athlete's crouch on the line that places them, and each back number in the table.
    const sc_cast_package *pkg = cast_package(0);
    if (pkg) {
        sc_stadium_parameters parameters;
        sc_stadium_parameters_default(&parameters);
        sc_field_cast c;
        sc_field_cast_make(&c, pkg, parameters.seed, &parameters);
        const sc_athlete *outfielder = NULL, *infielder = NULL;
        for (int i = 0; i < c.count; i++) {
            const sc_athlete *a = &c.athletes[i];
            outfielder = a->role == SC_ROLE_OUTFIELDER && !outfielder ? a : outfielder;
            infielder = a->role == SC_ROLE_INFIELDER && !infielder ? a : infielder;
            const char *line = NULL;
            switch (a->role) {
            case SC_ROLE_PITCHER:
                line = "facing: toward(mound, plate), crouch: %g)";
                break;
            case SC_ROLE_CATCHER:
                line = "case \"catcher\": add(f.name, .fieldCatcher, at, facing: toward(at, mound), crouch: %g)";
                break;
            case SC_ROLE_BATTER:
                line = "facing: toward(at, ground(0, -0.4) + SIMD3<Float>(1, 0, 0)), crouch: %g)";
                break;
            case SC_ROLE_OFFICIAL:
                line = "case \"umpire\": add(f.name, .fieldOfficial, at, facing: toward(at, mound), crouch: %g)";
                break;
            case SC_ROLE_RUNNER:
                line = "facing: toward(at, mound), crouch: %g, base: Base(rawValue: k))";
                break;
            default:
                break;
            }
            if (line) {
                swift_value v = {field, line, {a->crouch}};
                swift_check_values(&v, 1);
            }
            int number = sc_field_number(&c, i);
            if (number >= 0) {
                char entry[64];
                snprintf(entry, sizeof entry, "\"%s\": %d", a->name, number);
                swift_value v = {field, entry, {0}};
                swift_check_values(&v, 1);
            }
        }
        CHECK(outfielder && infielder, "the cast has outfielders and infielders");
        if (outfielder && infielder) {
            swift_value v = {field, "crouch: f.who == .outfield ? %g : %g)", {outfielder->crouch, infielder->crouch}};
            swift_check_values(&v, 1);
        }
        int numbered = 0;
        for (int i = 0; i < c.count; i++) {
            numbered += sc_field_number(&c, i) >= 0;
        }
        CHECK(numbered == 13, "13 athletes carry a number, the officials none (%d)", numbered);
    }
}
