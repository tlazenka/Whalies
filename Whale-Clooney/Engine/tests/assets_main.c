// The asset tests: the .glb writer, the bake of the Field package checked against FieldConstruction and the committed
// assets, the parts the runtime places, and the Shapes package's art against the Swift it ports.
//
//   stadium_assets_tests [path/to/Whale-Clooney [scratch folder [filter]]]

#include <stdlib.h>
#include <string.h>

#include "check.h"

int check_failures = 0, check_count = 0;
const char *fixtures_root = STADIUM_ROOT_DIR "/Tests";
/// Whale-Clooney, and a folder the tests may write in.
const char *stadium_root = STADIUM_ROOT_DIR, *scratch_root = STADIUM_SCRATCH_DIR;

void test_glb(void);
void test_bake(void);
void test_people(void);
void test_places(void);
void test_shapes(void);

typedef struct suite {
    const char *name;
    void (*run)(void);
} suite;

int main(int argc, char **argv) {
    stadium_root = argc > 1 ? argv[1] : stadium_root;
    scratch_root = argc > 2 ? argv[2] : scratch_root;
    const char *filter = argc > 3 ? argv[3] : NULL;
    suite suites[] = {{"glb", test_glb}, {"bake", test_bake}, {"people", test_people}, {"places", test_places}, {"shapes", test_shapes}};
    for (size_t i = 0; i < sizeof suites / sizeof suites[0]; i++) {
        if (filter && !strstr(suites[i].name, filter)) {
            continue;
        }
        int before_failures = check_failures, before_count = check_count;
        suites[i].run();
        printf("%-9s %6d checks, %d failed\n", suites[i].name, check_count - before_count, check_failures - before_failures);
    }
    printf("%d checks, %d failed\n", check_count, check_failures);
    return check_failures == 0 ? 0 : 1;
}
