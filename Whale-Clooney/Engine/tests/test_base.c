// StadiumCoreTests: expected values from python/whaley_tools/stadium/math.py.

#include <string.h>

#include "check.h"

#define F(v) sc_fixed_from_double(v)

void test_base(void) {
    CHECK(F(1.0) == 65536, "Fixed(1.0)");
    CHECK(sc_div(F(1), F(3)) == 21845, "1 / 3");
    CHECK(sc_div(F(-1), F(3)) == -21845, "-1 / 3");
    CHECK(sc_mul(F(-1.5), F(0.1)) == -9831, "-1.5 * 0.1");
    CHECK(sc_sqrt(F(2.0)) == 92681, "sqrt 2");
    int64_t squares[] = {0, 1, 2, 15, 16, 17, 1000000000000LL, (int64_t)1 << 62};
    int64_t roots[] = {0, 1, 1, 3, 4, 4, 1000000, 2147483648LL};
    for (int i = 0; i < 8; i++) {
        CHECK(sc_isqrt(squares[i]) == roots[i], "isqrt %lld", (long long)squares[i]);
    }
    int64_t divisions[4][3] = {{7, 2, 3}, {-7, 2, -4}, {7, -2, -4}, {-7, -2, 3}};
    for (int i = 0; i < 4; i++) {
        CHECK(sc_floor_div(divisions[i][0], divisions[i][1]) == divisions[i][2], "floorDiv %d", i);
    }
    int64_t modulos[4][3] = {{7, 5, 2}, {-7, 5, 3}, {-65536, 65536, 0}, {-1, 65536, 65535}};
    for (int i = 0; i < 4; i++) {
        CHECK(sc_floor_mod(modulos[i][0], modulos[i][1]) == modulos[i][2], "floorMod %d", i);
    }

    int64_t raws[] = {0, 1, 63, 64, 65, SC_TURN / 8, SC_QUARTER, SC_TURN / 2, 3 * SC_QUARTER, -SC_TURN / 8, SC_TURN + 5, 12345, -12345};
    int64_t sines[] = {0, 6, 395, 402, 408, 46341, 65536, 0, -65536, -46341, 31, 60683, -60684};
    for (int i = 0; i < 13; i++) {
        CHECK(sc_sin(raws[i]) == sines[i], "sin %lld", (long long)raws[i]);
    }
    int64_t cos_in[] = {0, SC_QUARTER, SC_TURN / 2, 12345}, cos_out[] = {65536, 0, -65536, 24748};
    for (int i = 0; i < 4; i++) {
        CHECK(sc_cos(cos_in[i]) == cos_out[i], "cos %lld", (long long)cos_in[i]);
    }

    sc_fixed h = 12345;
    CHECK(sc_v3_equal(sc_forward(h), sc_v3(60683, 0, 24748)), "forward");
    CHECK(sc_v3_equal(sc_right(h), sc_v3(24748, 0, -60683)), "right");
    CHECK(sc_v3_equal(sc_forward(0), sc_v3(0, 0, SC_ONE)) && sc_v3_equal(sc_right(0), sc_v3(SC_ONE, 0, 0)), "zero heading");
    CHECK(sc_v3_equal(sc_direction(h, -2345), sc_v3(59155, -14611, 24124)), "direction");
    CHECK(sc_v3_equal(sc_up(h, -2345), sc_v3(13530, 63886, 5518)), "up");

    sc_digest d = SC_DIGEST_INIT;
    int64_t mixed[] = {1, -2, 3, (int64_t)1 << 62, -((int64_t)1 << 62)};
    for (int i = 0; i < 5; i++) {
        sc_digest_mix(&d, mixed[i]);
    }
    char hex[17];
    sc_digest_hex(&d, hex);
    CHECK(strcmp(hex, "dc0b47a8afed18fe") == 0, "digest %s", hex);

    char clock[32];
    int ticks[] = {0, 60, 90, 3000, 60 * 61};
    const char *clocks[] = {"00:00.00", "00:01.00", "00:01.50", "00:50.00", "01:01.00"};
    for (int i = 0; i < 5; i++) {
        sc_text_clock(ticks[i], clock, sizeof clock);
        CHECK(strcmp(clock, clocks[i]) == 0, "clock %s", clock);
    }

    double bearings[9][2] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}, {1, 1}, {3, -4}, {-20, 50}, {-0.5, -0.25}, {12.25, 0.001}};
    int64_t expected[] = {0, 16384, 32768, 49152, 8192, 26056, 61567, 44316, 16384};
    for (int i = 0; i < 9; i++) {
        CHECK(sc_bearing(F(bearings[i][0]), F(bearings[i][1])) == expected[i], "bearing %d", i);
    }
    double pitches[4][2] = {{2.2, 50}, {-1, 10}, {0, 5}, {3, 0}};
    int64_t elevations[] = {459, -1040, 0, 16384};
    for (int i = 0; i < 4; i++) {
        CHECK(sc_elevation(F(pitches[i][0]), F(pitches[i][1])) == elevations[i], "elevation %d", i);
    }
    CHECK(sc_bearing(0, 0) == 0, "bearing of nothing");
    int64_t worst = 0;
    for (int64_t k = 0; k < SC_TURN; k += 97) {
        sc_vec3 f = sc_forward(k);
        int64_t b = sc_bearing(sc_mul(f.x, F(40.0)), sc_mul(f.z, F(40.0)));
        int64_t e = b - k < 0 ? k - b : b - k;
        int64_t wrap = SC_TURN - e;
        int64_t miss = e < wrap ? e : wrap;
        worst = miss > worst ? miss : worst;
    }
    CHECK(worst <= 2, "bearing round trip %lld", (long long)worst);

    char text[64];
    sc_text_fmt(1.25, 1, text, sizeof text);
    CHECK(strcmp(text, "+1.3") == 0, "fmt %s", text);
    sc_text_fmt(-0.004, 2, text, sizeof text);
    CHECK(strcmp(text, "-0.00") == 0 || strcmp(text, "0.00") == 0, "fmt %s", text);
    sc_text_fmt(0.001, 2, text, sizeof text);
    CHECK(strcmp(text, "+0.00") == 0, "fmt %s", text);
    sc_text_fmt(-12.5, 0, text, sizeof text);
    CHECK(strcmp(text, "-13") == 0, "fmt %s", text);

    double doubles[] = {0.25, 1.0, 9.75, 0.1, 1e16, 1.5e-05, 123456789.125, -2.0, 1e-4};
    const char *texts[] = {"0.25", "1.0", "9.75", "0.1", "1e+16", "1.5e-05", "123456789.125", "-2.0", "0.0001"};
    for (int i = 0; i < 9; i++) {
        sc_json_format_double(doubles[i], text, sizeof text);
        CHECK(strcmp(text, texts[i]) == 0, "double %s", text);
    }
}
