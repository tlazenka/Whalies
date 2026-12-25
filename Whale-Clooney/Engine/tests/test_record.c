// The JSON layer: parsing, writing sorted keys, numbers and strings, and parameters written the way Swift reads them.

#include <stdlib.h>
#include <string.h>

#include "check.h"

void test_record(void) {
    char error[256];
    const char *text = "{\"b\": [1, -2, 3.5, true, false, null], \"a\": \"x\\u00e9\\ud83d\\ude00\\n\", \"c\": {}}";
    sc_json *j = sc_json_parse(text, strlen(text), error, sizeof error);
    CHECK(j != NULL, "parse: %s", error);
    if (j) {
        const sc_json *b = sc_json_get(j, "b");
        CHECK(b->count == 6 && b->items[0]->is_integer && b->items[0]->integer == 1 && b->items[1]->integer == -2 && !b->items[2]->is_integer
                  && b->items[2]->number == 3.5 && b->items[3]->boolean && !b->items[4]->boolean && b->items[5]->type == SC_JSON_NULL,
              "array values");
        CHECK(strcmp(sc_json_get(j, "a")->string, "x\xc3\xa9\xf0\x9f\x98\x80\n") == 0, "escapes decode to UTF-8");
        char *out = sc_json_write(j);
        CHECK(strcmp(out, "{\"a\":\"x\xc3\xa9\xf0\x9f\x98\x80\\n\",\"b\":[1,-2,3.5,true,false,null],\"c\":{}}") == 0, "sorted compact output: %s", out);
        free(out);
        sc_json_free(j);
    }
    const char *bad[] = {"", "{", "[1,]", "{\"a\" 1}", "tru", "\"unterminated", "[1] 2", "{\"a\":01x}"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        sc_json *x = sc_json_parse(bad[i], strlen(bad[i]), error, sizeof error);
        CHECK(x == NULL, "'%s' is refused", bad[i]);
        sc_json_free(x);
    }

    // The default parameters survive JSON, and unknown keys are ignored like Swift's synthesized Codable.
    sc_stadium_parameters p, back;
    sc_stadium_parameters_default(&p);
    sc_json *encoded = sc_stadium_parameters_encode(&p);
    sc_json_set(encoded, "retired", sc_json_int(7));
    CHECK(sc_stadium_parameters_decode(encoded, &back, error, sizeof error) && sc_stadium_parameters_equal(&p, &back), "parameters round trip: %s",
          error);
    sc_json_free(encoded);
    encoded = sc_stadium_parameters_encode(&p);
    for (int i = 0; i < encoded->count; i++) {
        if (strcmp(encoded->keys[i], "seed") == 0) {
            encoded->keys[i][0] = 'S';
        }
    }
    CHECK(!sc_stadium_parameters_decode(encoded, &back, error, sizeof error) && strstr(error, "seed"), "a missing key is an error: %s", error);
    sc_json_free(encoded);

    // A sparse input keeps only what is present.
    sc_input in = sc_input_finger(SC_TOUCH_MOVED, 3 << 16, -(5 << 16));
    in.repeat = SC_REPEAT_PITCHER;
    in.done = true;
    sc_json *ij = sc_input_encode(&in);
    char *it = sc_json_write(ij);
    CHECK(strcmp(it, "{\"done\":true,\"finger\":{\"phase\":2,\"x\":196608,\"y\":-327680},\"repeat\":3}") == 0, "a sparse input: %s", it);
    sc_input none = sc_input_none();
    sc_json *nj = sc_input_encode(&none);
    char *nt = sc_json_write(nj);
    CHECK(strcmp(nt, "{}") == 0, "an empty input: %s", nt);
    free(it);
    free(nt);
    sc_json_free(ij);
    sc_json_free(nj);
}
