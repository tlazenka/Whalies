// Field landmarks shared by the grounds mesh and the press box's picture.
#ifndef STADIUM_DIAMOND_H
#define STADIUM_DIAMOND_H

// Stadium metres, matching the venue in fc_venue.c. The diamond uses |x| + |z - centre|.
#define SC_DIAMOND_Z 19.4f
#define SC_DIAMOND_GRASS 12.7279f
#define SC_DIAMOND_CLAY 21.2132f
#define SC_DIAMOND_EDGE (SC_DIAMOND_CLAY + 0.6f)
#define SC_DIAMOND_BAG_HALF 0.2f
#define SC_DIAMOND_FOUL_REACH (66 * 0.7071f)
#define SC_DIAMOND_FOUL_OFFSET (0.05f * 0.70710678f)

typedef struct sc_diamond_mark {
    float corners[4][3];
} sc_diamond_mark;

enum { SC_DIAMOND_RUBBER = 8, SC_DIAMOND_MARKS };

static inline sc_diamond_mark sc_diamond_rect(float x0, float x1, float z0, float z1, float y) {
    sc_diamond_mark mark = {{{x0, y, -z0}, {x1, y, -z0}, {x1, y, -z1}, {x0, y, -z1}}};
    return mark;
}

// Pass the mound's stadium z and height. Return the two box outlines and the rubber in scene coordinates.
static inline void sc_diamond_marks(float mound_z, float mound_y, sc_diamond_mark marks[SC_DIAMOND_MARKS]) {
    // Fit the batter's stance at (-0.90, -0.40) between the clay edge and the two foul lines.
    const float back = -1.04f, front = 0.30f, width = 0.065f, chalk = 0.031f;
    for (int i = 0; i < 2; i++) {
        float left = i ? 0.40f : -1.36f, right = i ? 1.36f : -0.40f;
        marks[4 * i] = sc_diamond_rect(left, right, back, back + width, chalk);
        marks[4 * i + 1] = sc_diamond_rect(left, right, front - width, front, chalk);
        marks[4 * i + 2] = sc_diamond_rect(left, left + width, back + width, front - width, chalk);
        marks[4 * i + 3] = sc_diamond_rect(right - width, right, back + width, front - width, chalk);
    }
    marks[SC_DIAMOND_RUBBER] = sc_diamond_rect(-0.305f, 0.305f, mound_z - 0.076f, mound_z + 0.076f, mound_y + 0.004f);
}

#endif
