// Field's raylib exterior. The sky stays in field coordinates, behind the 820 m ridge.
// The header ribbons share the housing's frame and leave its active rectangle and centre badge clear.

#include "stadium/daylight.h"

#include <math.h>

static int paint(const sc_package *pkg, sc_art *a, sc_roles *roles, const char *role, const char *name, const double fallback[3]) {
    double rgb[3];
    bool supplied = sc_recipe_colour(pkg, role, name, fallback, rgb, roles);
    return sc_art_unlit(a, name, rgb, supplied);
}

typedef struct bank {
    float bearing, distance, height, width, rise;
} bank;

/// A low bank in cross section. The lit and shaded edges follow different contours.
/// Width can be signed to reverse the silhouette. Dimensions in metres, bearings in degrees from centre field.
void sc_field_clouds(const sc_package *pkg, sc_art *a, sc_roles *roles) {
    static const bank banks[] = {
        {-18, 1460, 282, 465, 60}, {4, 1350, 352, -370, 78}, {16, 1630, 244, 330, 26},
        {28, 1500, 486, 510, 92}, {36, 1250, 250, -242, 38}, {49, 1490, 331, 406, 90},
        {60, 1310, 485, -222, 30}, {68, 1540, 263, -292, 39}, {87, 1320, 342, 410, 80},
        {115, 1440, 432, -506, 62}, {142, 1380, 329, 520, 115}, {178, 1300, 388, -335, 65},
        {211, 1580, 287, -650, 67}, {246, 1410, 406, 450, 124}, {284, 1500, 378, -545, 78},
        {323, 1320, 290, 448, 86},
    };
    // Across, underside, shadow edge and two crests (single and double).
    // Both silhouettes have long flat bases to distinguish them from the round request cloud.
    static const float sections[][5] = {
        {-0.50f, 0.00f, 0.00f, 0.00f, 0.00f}, {-0.46f, -0.02f, 0.07f, 0.11f, 0.12f}, {-0.40f, -0.04f, 0.08f, 0.14f, 0.14f},
        {-0.37f, -0.04f, 0.12f, 0.31f, 0.23f}, {-0.31f, -0.05f, 0.15f, 0.42f, 0.37f}, {-0.25f, -0.05f, 0.10f, 0.40f, 0.36f},
        {-0.22f, -0.05f, 0.14f, 0.67f, 0.55f}, {-0.18f, -0.06f, 0.22f, 0.85f, 0.69f}, {-0.12f, -0.06f, 0.27f, 0.98f, 0.78f},
        {-0.05f, -0.06f, 0.32f, 1.00f, 0.70f}, {0.01f, -0.06f, 0.35f, 0.91f, 0.49f}, {0.06f, -0.06f, 0.30f, 0.68f, 0.62f},
        {0.08f, -0.06f, 0.22f, 0.48f, 0.79f}, {0.15f, -0.05f, 0.17f, 0.52f, 0.92f}, {0.21f, -0.05f, 0.09f, 0.43f, 0.85f},
        {0.26f, -0.04f, 0.08f, 0.22f, 0.62f}, {0.32f, -0.04f, 0.05f, 0.25f, 0.25f}, {0.37f, -0.03f, 0.05f, 0.16f, 0.27f},
        {0.39f, -0.02f, 0.04f, 0.09f, 0.13f}, {0.46f, -0.01f, 0.02f, 0.07f, 0.08f}, {0.50f, 0.00f, 0.00f, 0.00f, 0.00f},
    };
    int colours[2];
    colours[0] = paint(pkg, a, roles, "venue.shell", "cloudShade", (double[]){0.73, 0.88, 0.94});
    colours[1] = paint(pkg, a, roles, "venue.shell", "cloudLight", (double[]){0.96, 0.98, 0.96});
    sc_ground centre = sc_field_centre();
    for (size_t i = 0; i < sizeof banks / sizeof banks[0]; i++) {
        const bank *b = banks + i;
        float angle = b->bearing * 0.01745329252f;
        float dx = sinf(angle), dz = cosf(angle);
        float x = (float)sc_fixed_to_double(centre.x) + dx * b->distance;
        float z = -(float)sc_fixed_to_double(centre.z) - dz * b->distance;
        float normal[3] = {-dx, 0, dz};
        int crest = fabsf(b->width) > 420 ? 4 : 3;
        for (size_t j = 1; j < sizeof sections / sizeof sections[0]; j++) {
            const float *left = sections[j - 1], *right = sections[j];
            float u0 = left[0] * b->width, u1 = right[0] * b->width;
            float x0 = x + dz * u0, x1 = x + dz * u1, z0 = z + dx * u0, z1 = z + dx * u1;
            for (int k = 0; k < 2; k++) {
                int upper = k == 0 ? 2 : crest;
                const float quad[][3] = {
                    {x0, b->height + left[k + 1] * b->rise, z0}, {x1, b->height + right[k + 1] * b->rise, z1},
                    {x1, b->height + right[upper] * b->rise, z1}, {x0, b->height + left[upper] * b->rise, z0},
                };
                sc_art_polygon(a, colours[k], quad, 4, normal);
            }
        }
    }
}

void sc_field_board_trim(const sc_package *pkg, sc_art *a, sc_roles *roles) {
    fc_params *p = sc_bake_venue_parameters(pkg);
    float h = (float)fc_params_get(p, "board.height", 13.5), w = (float)fc_params_get(p, "board.width", 24);
    float band = h * (float)fc_params_get(p, "board.band", 0.025);
    float rise = h * (float)fc_params_get(p, "board.header", 0.14) - band;
    fc_params_destroy(p);
    sc_roles_use(roles, "venue.board");
    int paper = paint(pkg, a, roles, "team.home", "homeAccent", (double[]){0.965, 0.937, 0.843});
    int fold = paint(pkg, a, roles, "venue.shell", "steel", (double[]){0.333, 0.439, 0.478});
    // Follow fc_build_board's header plate. The ends turn back toward the case, under the shallow canopy.
    float inner = 0.5f * fminf(0.30f * w, 3.2f * rise) + 0.34f * rise, outer = 0.49f * w;
    float y = 0.5f * h + band + 0.5f * rise, dy = 0.18f * rise;
    const float face[3] = {0, 0, 1};
    for (int s = -1; s <= 1; s += 2) {
        float x0 = s * inner, x1 = s * (outer - rise), x2 = s * outer, cut = s * dy * 2;
        const float ribbon[][3] = {{x0, y + dy, 0.155f}, {x1, y + dy, 0.155f},
                                   {x1 + cut, y - dy, 0.155f}, {x0 + cut, y - dy, 0.155f}};
        const float end[][3] = {{x1, y + dy, 0.155f}, {x2, y + dy, 0.04f},
                                {x2 - cut, y - dy, 0.04f}, {x1 + cut, y - dy, 0.155f}};
        sc_art_polygon(a, paper, ribbon, 4, face);
        sc_art_polygon(a, fold, end, 4, face);
    }
}
