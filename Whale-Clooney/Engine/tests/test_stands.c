// Seating, applause and daylight in the raylib stands. No window or game is needed.
#include <stdlib.h>
#include <string.h>

#include "../frontend/src/internal.h"
#include "check.h"

int check_failures = 0, check_count = 0;

static void check_pairs(void) {
    // Four usable runs (0–3, 5–11, 18–21, 23–26). Two short runs meet across
    // a row boundary at 15, with an aisle on each side of the six chairs.
    enum { count = 27 };
    fc_chair chairs[count] = {0}, original[count];
    for (int i = 0; i < count; i++) {
        chairs[i].row = i >= 15;
        chairs[i].arc = (i + (i >= 12 ? 3 : 0) + (i >= 18 ? 3 : 0)) * SC_VENUE_SEAT_PITCH;
        chairs[i].occupied = i == 4 || i == 22;
    }
    memcpy(original, chairs, sizeof chairs);
    int starts[count] = {0};
    CHECK(fe_stand_pairs(chairs, 0, 0, starts, count) == 0, "an empty stand has no pairs");
    CHECK(fe_stand_pairs(chairs, count, 0, starts, 0) == 0 && starts[0] == 0, "a zero budget writes nothing");
    bool reached_first = false, reached_last = false;
    for (int seed = 0; seed < 32; seed++) {
        int n = fe_stand_pairs(chairs, count, seed, starts, count);
        CHECK(n == 4 && starts[0] == 1 && starts[1] >= 6 && starts[1] <= 9 && starts[2] == 19 && starts[3] == 24,
              "seed %d keeps a spare chair on both sides within each usable run", seed);
        int limited[count] = {0}, again[count] = {0};
        CHECK(fe_stand_pairs(chairs, count, seed, limited, 2) == 2 && limited[2] == 0, "seed %d respects the pair budget", seed);
        CHECK(fe_stand_pairs(chairs, count, seed, again, 2) == 2 && memcmp(limited, again, sizeof limited) == 0,
              "seed %d repeats its selection", seed);
        int chosen = 0;
        for (int i = 0; i < 4 && chosen < 2; i++) {
            if (starts[i] == limited[chosen]) {
                chosen++;
            }
        }
        CHECK(chosen == 2, "seed %d keeps a subset of eligible pairs in chair order", seed);
        reached_first |= limited[0] == 1;
        reached_last |= limited[1] == 24;
    }
    CHECK(reached_first && reached_last, "a limited budget can reach either end of the stands");
    CHECK(memcmp(original, chairs, sizeof chairs) == 0, "the seating plan is unchanged");
}

static void check_applause(void) {
    for (int group = 0; group <= 9; group += 3) {
        int position = group % 2;
        bool rest = false, clap = false;
        for (int64_t phase = 0; phase < 8 * SC_ONE; phase += SC_ONE / 32) {
            int frame = fe_applause(phase, group, position, false);
            CHECK(frame >= 0 && frame <= 12 && frame == fe_applause(phase, group, position, false),
                  "group %d has a repeatable applause frame in range", group);
            CHECK(fe_applause(phase, group, position, true) == 0, "group %d rests with reduced motion", group);
            rest |= frame == 0;
            clap |= frame > 0;
        }
        CHECK(rest && clap, "group %d claps and rests within eight beats", group);
    }
}

static void check_daylight(void) {
    // A 4 m square canopy, 8 m above centre field. The sun shifts its shadow four metres west
    // at ground level and two metres at a height of four metres.
    float roof[] = {-2, 8, -47, 2, 8, -47, 2, 8, -43, -2, 8, -43};
    unsigned short triangles[] = {0, 1, 2, 0, 2, 3};
    fe_mesh panel = {.mesh = {.vertexCount = 4, .triangleCount = 2, .vertices = roof, .indices = triangles}, .alpha = 1};
    fe_art canopy = {.mesh_count = 1, .meshes = &panel}, empty = {0};
    sc_v3f sun = sc_v3f_make(1, 2, 0);
    fe_daylight *day = fe_daylight_make(sun, &canopy, &empty);
    CHECK(fe_shade_at(day, (float[]){-4, 0, -45}) == 1, "both halves meet in shade");
    CHECK(fe_shade_at(day, (float[]){0, 0, -45}) == 0, "sun passes under the canopy");
    CHECK(fe_shade_at(day, (float[]){-1, 4, -45}) == 1, "higher seats receive the displaced shadow");
    CHECK(fe_shade_at(day, (float[]){0, 8, -45}) == 0, "the roof does not shadow itself");
    CHECK(fe_shade_at(day, (float[]){-4, 0, -900}) == 0, "distant art stays in daylight");
    float edge = fe_shade_at(day, (float[]){-2, 0, -45});
    CHECK(edge > 0 && edge < 1, "the edge receives partial sunlight");
    free(day);
    panel.alpha = 0.42f;
    day = fe_daylight_make(sun, &empty, &canopy);
    CHECK(day && fe_shade_at(day, (float[]){-4, 0, -45}) == 0, "concourse glass passes light");
    free(day);
}

int main(void) {
    check_pairs();
    check_applause();
    check_daylight();
    return check_failures ? 1 : 0;
}
