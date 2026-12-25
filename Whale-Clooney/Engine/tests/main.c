// Replays every Stadium fixture through the C core. The fixtures are the Swift suite's own: Python reference goldens
// for StadiumCore, WhaleKartCore, CrowdCore and BallgameCore, and recordings measured on the accepted Swift StadiumGame.
//
//   stadium_core_tests [path/to/Whale-Clooney/Tests] [filter]

#include <stdlib.h>
#include <string.h>

#include "check.h"

int check_failures = 0, check_count = 0;
const char *fixtures_root = STADIUM_TESTS_DIR;

sc_json *load_fixture(const char *relative) {
    char path[1024], error[512];
    snprintf(path, sizeof path, "%s/%s", fixtures_root, relative);
    sc_json *j = sc_json_read_file(path, error, sizeof error);
    if (!j) {
        fprintf(stderr, "FAIL cannot load %s: %s\n", path, error);
        exit(1);
    }
    return j;
}

int64_t fixture_int(const sc_json *array, int i) { return array->items[i]->integer; }

typedef struct suite {
    const char *name;
    void (*run)(void);
} suite;

int main(int argc, char **argv) {
    if (argc > 1) {
        fixtures_root = argv[1];
    }
    const char *filter = argc > 2 ? argv[2] : NULL;
    suite suites[] = {{"base", test_base}, {"kart", test_kart}, {"crowd", test_crowd}, {"ballgame", test_ballgame}, {"record", test_record}, {"game", test_game}, {"controls", test_controls}, {"rules", test_rules}};
    for (size_t i = 0; i < sizeof suites / sizeof suites[0]; i++) {
        if (filter && !strstr(suites[i].name, filter)) {
            continue;
        }
        int before_failures = check_failures, before_count = check_count;
        suites[i].run();
        printf("%-9s %6d checks, %d failed\n", suites[i].name, check_count - before_count, check_failures - before_failures);
        fflush(stdout);
    }
    printf("%d checks, %d failed\n", check_count, check_failures);
    return check_failures == 0 ? 0 : 1;
}
