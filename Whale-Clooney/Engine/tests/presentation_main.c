// The presentation tests (milestone 3a): the ride's cameras, picture, bubbles, cart and mascots against the core and
// against StadiumKit's own expectations, the play session, the mascots' bake, and the pins on the Swift they port; and
// milestone 4b's: the turf's wear in play.
//
//   stadium_presentation_tests [path/to/Whale-Clooney [filter]]

#include <stdlib.h>
#include <string.h>

#include "check.h"

int check_failures = 0, check_count = 0;
const char *fixtures_root = STADIUM_ROOT_DIR "/Tests";
const char *stadium_root = STADIUM_ROOT_DIR;

void test_presentation_cameras(void);
void test_presentation_rig(void);
void test_presentation_cart(void);
void test_presentation_mascots(void);
void test_presentation_session(void);
void test_presentation_pins(void);
void test_play_turf(void);
void test_play_footprints(void);
void test_play_assists(void);
void test_play_menus(void);
void test_play_captions(void);
void test_play_views(void);
void test_play_touches(void);
void test_play_sources(void);
void test_play_billboard(void);

typedef struct suite {
    const char *name;
    void (*run)(void);
} suite;

int main(int argc, char **argv) {
    stadium_root = argc > 1 ? argv[1] : stadium_root;
    const char *filter = argc > 2 ? argv[2] : NULL;
    suite suites[] = {{"cameras", test_presentation_cameras}, {"rig", test_presentation_rig},         {"cart", test_presentation_cart},
                      {"mascots", test_presentation_mascots}, {"session", test_presentation_session}, {"pins", test_presentation_pins},
                      {"turf", test_play_turf},               {"footprints", test_play_footprints},   {"assists", test_play_assists},
                      {"menus", test_play_menus},             {"captions", test_play_captions},       {"views", test_play_views},
                      {"touches", test_play_touches},         {"sources", test_play_sources},         {"billboard", test_play_billboard}};
    for (size_t i = 0; i < sizeof suites / sizeof suites[0]; i++) {
        if (filter && !strstr(suites[i].name, filter)) {
            continue;
        }
        int before_failures = check_failures, before_count = check_count;
        suites[i].run();
        printf("%-11s %6d checks, %d failed\n", suites[i].name, check_count - before_count, check_failures - before_failures);
    }
    printf("%d checks, %d failed\n", check_count, check_failures);
    return check_failures == 0 ? 0 : 1;
}
