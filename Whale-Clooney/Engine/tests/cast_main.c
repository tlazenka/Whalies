// The people's presentation tests (milestones 3b, 3c and 3d): the cast and the seat plan against the recorded plan, the
// spectators and the field against StadiumKit's own expectations, the fans' deliveries, marks and thoughts, the board's
// close-ups of them and the face's painter, and the pins on the Swift they port. The skin contract (milestone 4a), whose
// variants the cast picks. The board's other programmes and its overlays (milestone 5a), the fan's phone over the ride
// (milestone 5b), the sound (milestone 5d), and the package a ride shows and the next game will (milestone 6a).
//
//   stadium_cast_tests [path/to/Whale-Clooney [filter [scratch folder]]]

#include <stdlib.h>
#include <string.h>

#include "check.h"

int check_failures = 0, check_count = 0;
const char *fixtures_root = STADIUM_ROOT_DIR "/Tests";
const char *stadium_root = STADIUM_ROOT_DIR, *scratch_root = STADIUM_SCRATCH_DIR;

void test_cast_plan(void);
void test_cast_spectators(void);
void test_cast_field(void);
void test_cast_pins(void);
void test_fans_deliveries(void);
void test_fans_world(void);
void test_fans_pins(void);
void test_shots_close_ups(void);
void test_shots_portraits(void);
void test_shots_canvas(void);
void test_shots_pins(void);
void test_skin_roles(void);
void test_skin_recipes(void);
void test_skin_json(void);
void test_skin_validator(void);
void test_skin_library(void);
void test_board_coverage(void);
void test_board_cuts(void);
void test_board_overlays(void);
void test_board_framed(void);
void test_board_pins(void);
void test_phone_geometry(void);
void test_phone_painted(void);
void test_phone_pins(void);
void test_sound_cues(void);
void test_sound_tones(void);
void test_sound_mixer(void);
void test_sound_pins(void);
void test_appearance_staging(void);
void test_appearance_session(void);
void test_appearance_preference(void);
void test_appearance_pins(void);

typedef struct suite {
    const char *name;
    void (*run)(void);
} suite;

int main(int argc, char **argv) {
    stadium_root = argc > 1 ? argv[1] : stadium_root;
    const char *filter = argc > 2 ? argv[2] : NULL;
    scratch_root = argc > 3 ? argv[3] : scratch_root;
    suite suites[] = {{"plan", test_cast_plan},           {"spectators", test_cast_spectators}, {"field", test_cast_field},
                      {"pins", test_cast_pins},           {"deliveries", test_fans_deliveries}, {"fans", test_fans_world},
                      {"swift", test_fans_pins},          {"shots", test_shots_close_ups},      {"portraits", test_shots_portraits},
                      {"canvas", test_shots_canvas},      {"jumbotron", test_shots_pins},       {"skin-roles", test_skin_roles},
                      {"skin-recipes", test_skin_recipes}, {"skin-json", test_skin_json},         {"skin-validator", test_skin_validator},
                      {"skin-library", test_skin_library}, {"coverage", test_board_coverage},     {"cuts", test_board_cuts},
                      {"overlays", test_board_overlays},   {"framed", test_board_framed},        {"broadcast", test_board_pins},
                      {"phone", test_phone_geometry},      {"handset", test_phone_painted},      {"dialling", test_phone_pins},
                      {"cues", test_sound_cues},           {"tones", test_sound_tones},          {"mixer", test_sound_mixer},
                      {"soundtrack", test_sound_pins},     {"staging", test_appearance_staging}, {"wardrobe", test_appearance_session},
                      {"preference", test_appearance_preference}, {"changing-room", test_appearance_pins}};
    for (size_t i = 0; i < sizeof suites / sizeof suites[0]; i++) {
        if (filter && !strstr(suites[i].name, filter)) {
            continue;
        }
        int before_failures = check_failures, before_count = check_count;
        suites[i].run();
        printf("%-14s %6d checks, %d failed\n", suites[i].name, check_count - before_count, check_failures - before_failures);
    }
    printf("%d checks, %d failed\n", check_count, check_failures);
    return check_failures == 0 ? 0 : 1;
}
