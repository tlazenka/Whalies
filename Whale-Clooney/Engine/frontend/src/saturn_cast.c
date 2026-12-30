// The Field crowd and players in the smaller drawing list. An interactive spectator takes one
// sprite at the actual game's head target. Players keep their moving hands, glove and bat.
// Build the frames once from the same cast palettes that the board uses in its close-ups.

#include "saturn_board.h"
#include "stadium/canvas.h"
#include "stadium/fans.h"

#include <stdlib.h>

enum {
    CELL_W = 24, CELL_H = 32, COLUMNS = 10, ROWS = 8, CLOUD_W = 96, CLOUD_H = 72,
};
enum {
    FIRST_PERSON = FE_END_PROPS, FIRST_DIGIT = COLUMNS * ROWS, MAX_SPRITES = SC_DRAW_CAST
};

typedef struct sprite {
    int tile, priority, order;
    float depth;
    sc_v3f centre, right, up;
    Color tint;
} sprite;

struct fe_roster {
    Texture2D atlas, thought;
    Image cells; // Retain the same sprites for the CPU Jumbotron, without texture readback.
    sc_canvas bubble;
    sc_v2f lower, upper;
    sc_thought_key reel;
    const sc_cast_package *package;
    int tile[SC_CAST_ROLES][SC_CAST_VARIANTS];
    sprite list[MAX_SPRITES];
    int count, limit, sequence, missed;
};

static Color paint(const sc_person *person, int slot, float brightness) {
    const float *c = person->colours[slot];
    return (Color){(unsigned char)(255 * c[0] * brightness), (unsigned char)(255 * c[1] * brightness),
                   (unsigned char)(255 * c[2] * brightness), 255};
}

static Rectangle cell(int tile) {
    if (tile >= FIRST_DIGIT) {
        int d = tile - FIRST_DIGIT;
        return (Rectangle){(FE_NUMBERS % COLUMNS) * CELL_W + (d % 3) * 8, (FE_NUMBERS / COLUMNS) * CELL_H + (d / 3) * 8, 8, 8};
    }
    return (Rectangle){tile % COLUMNS * CELL_W, tile / COLUMNS * CELL_H, CELL_W, CELL_H};
}

static const Color ink = {23, 30, 49, 255}, cream = {255, 246, 218, 255};

// Local pixel coordinates, with a one-pixel gutter for the nearest-neighbour sampler.
static void box(Image *image, int tile, int x, int y, int w, int h, Color color) {
    Rectangle rect = cell(tile);
    ImageDrawRectangle(image, (int)rect.x + x, (int)rect.y + y, w, h, color);
}

static void person_tile(Image *image, int tile, const sc_person *p, int pose) {
    bool player = p->standing, back = player && pose == 1;
    bool raised = !player && pose == FE_WAVE, folded = pose == FE_CLAP || pose == FE_LOOK_DOWN;
    Color face = paint(p, FC_PAINT_SKIN, 1), neck = paint(p, FC_PAINT_SKIN, .75f), hair = paint(p, FC_PAINT_HAIR, 1);
    Color top = paint(p, FC_PAINT_SHIRT, 1), seam = paint(p, FC_PAINT_SHIRT, .69f), accent = paint(p, FC_PAINT_ACCENT, 1);
    Color leg = paint(p, FC_PAINT_LOWER, 1), cuff = paint(p, FC_PAINT_LOWER, .68f), boot = paint(p, FC_PAINT_SHOES, 1);
    int hip = player ? 18 : 19;
    if (player) {
        for (int i = 0; i < 2; ++i) {
            int x = i ? 13 : 8, step = i ? 1 : -1;
            box(image, tile, x, hip, 3, 5, i ? cuff : leg);
            box(image, tile, x + step, hip + 3, 3, 6, i ? cuff : leg);
            box(image, tile, x + step, 26, 3, 2, accent);
            box(image, tile, x + step - !i, 28, 4, 2, boot);
            box(image, tile, x + step - !i, 30, 4, 1, ink);
        }
        box(image, tile, 8, hip, 8, 2, cuff);
    } else {
        // A folded seat in three-quarter view, the knees projecting over the edge.
        Color chair = {32, 69, 84, 255}, edge = {70, 116, 126, 255};
        box(image, tile, 8, 15, 11, 8, chair);
        box(image, tile, 9, 14, 9, 1, edge);
        box(image, tile, 16, 21, 2, 9, chair);
        box(image, tile, 7, 22, 11, 2, edge);
        box(image, tile, 7, 29, 12, 2, ink);
        for (int i = 0; i < 2; ++i) {
            int x = 5 + i * 6;
            box(image, tile, x, 19, 5, 3, i ? leg : cuff);
            box(image, tile, x - 1, 20, 3, 4, i ? leg : cuff);
            box(image, tile, x - 2, 23, 3, 5, p->look.legwear == FC_LEGWEAR_SHORTS ? neck : cuff);
            box(image, tile, x - 3, 28, 4, 2, boot);
            box(image, tile, x - 4, 29, 5, 1, ink);
        }
    }
    box(image, tile, 8, 11, 8, hip - 11, seam);
    box(image, tile, 8, 11, 6, hip - 12, top);
    box(image, tile, 10, 10, 4, 2, neck);
    box(image, tile, 7, 12, 10, 2, top);
    box(image, tile, 8, hip - 1, 8, 1, accent);
    if (p->look.pattern == FC_PATTERN_STRIPE) {
        box(image, tile, 9, 12, 2, hip - 13, accent);
    } else if (p->look.pattern != FC_PATTERN_PLAIN || player) {
        box(image, tile, 8, 13, 8, 1, accent);
        if (p->look.pattern == FC_PATTERN_BANDS) box(image, tile, 8, 16, 8, 1, accent);
    }
    if (player) {
        box(image, tile, 7, 12, 2, 4, seam);
        box(image, tile, 15, 12, 2, 4, seam);
        if (back) box(image, tile, 9, 12, 6, 4, top);
    }
    // The fielding arms have their own targets. A spectator's arms travel inside the cell.
    if (!player) {
        for (int i = 0; i < 2; ++i) {
            int x = i ? 16 : 6;
            if (raised || folded) {
                int end = i ? 19 : 3;
                box(image, tile, x, 12, 2, 4, seam);
                if (raised) {
                    box(image, tile, x - (i ? 0 : 1), 10, 3, 4, top);
                    box(image, tile, end + i, 7, 2, 5, neck);
                    box(image, tile, end, 5, 3, 4, face);
                    box(image, tile, end + (i ? -1 : 3), 7, 1, 2, face);
                } else {
                    box(image, tile, x - (i ? 1 : 0), 14, 3, 2, top);
                    box(image, tile, x - (i ? 3 : 0), 16, 5, 2, neck);
                    box(image, tile, i ? 12 : 9, 14, 3, 3, face);
                }
            } else {
                box(image, tile, x, 12, 2, 5, seam);
                box(image, tile, x, 17, 2, 3, p->look.sleeves == FC_SLEEVES_LONG ? seam : neck);
                box(image, tile, x + (i ? -2 : 1), 19, 3, 2, face);
            }
        }
    }
    int h = pose == FE_LOOK_DOWN ? 1 : 0;
    Color locks = p->look.hair == FC_HAIR_BALD ? face : hair;
    box(image, tile, 8, 4 + h, 8, 6, back ? hair : neck);
    box(image, tile, 9, 3 + h, 6, 8, back ? hair : face);
    box(image, tile, 8, 2 + h, 8, 4, locks);
    box(image, tile, 9, 1 + h, 5, 2, locks);
    box(image, tile, 15, 7 + h, 2, 2, face);
    if (!back) {
        box(image, tile, 8, 5 + h, 6, 4, face);
        box(image, tile, 8, 6 + 2 * h, 1, 2, ink);
        box(image, tile, 12, 6 + 2 * h, 1, 2, ink);
        box(image, tile, 10, 9 + h, 2, raised ? 2 : 1, ink);
        if (!raised && !h) box(image, tile, 12, 8, 1, 1, ink);
        if (p->look.hair == FC_HAIR_LONG) box(image, tile, 15, 9 + h, 2, 4, hair);
    }
    if (player || p->look.accessory == FC_ACCESSORY_CAP || p->look.accessory == FC_ACCESSORY_SUNHAT) {
        Color cap = p->look.accessory == FC_ACCESSORY_SUNHAT ? cream : accent;
        box(image, tile, 9, 1 + h, 6, 2, cap);
        box(image, tile, 8, 2 + h, 8, 2, cap);
        box(image, tile, back ? 8 : 5, 4 + h, back ? 8 : 11, 1, seam);
        box(image, tile, 11, 2 + h, 2, 2, top);
    } else if (p->look.accessory == FC_ACCESSORY_GLASSES) {
        box(image, tile, 8, 6 + h, 8, 1, ink);
        box(image, tile, 9, 7 + h, 2, 1, cream);
        box(image, tile, 13, 7 + h, 2, 1, cream);
    } else if (p->look.accessory == FC_ACCESSORY_HEADBAND) {
        box(image, tile, 8, 4 + h, 8, 1, accent);
    } else if (p->look.accessory == FC_ACCESSORY_SCARF) {
        box(image, tile, 8, 11 + h, 8, 2, accent);
        box(image, tile, 14, 12 + h, 2, 6, accent);
    } else if (p->look.hair == FC_HAIR_BUN) {
        box(image, tile, 9, 1 + h, 4, 2, hair);
    }
}

static void props(Image *image) {
    Color wheat = {238, 163, 64, 255}, crust = {136, 65, 33, 255}, ketchup = {215, 46, 22, 255}, mustard = {255, 219, 44, 255};
    for (int i = FE_DOG; i <= FE_BREAD; ++i) {
        box(image, i, 2, 5, 20, 22, crust);
        box(image, i, 3, 3, 18, 21, wheat);
        box(image, i, 5, 5, 11, 3, cream);
    }
    box(image, FE_DOG, 1, 11, 22, 9, ketchup);
    for (int i = 0; i < 9; ++i) box(image, FE_DOG, 3 + i * 2, i % 2 ? 15 : 12, 2, 5, mustard);
    box(image, FE_BOTTLE, 2, 3, 15, 26, wheat);
    box(image, FE_BOTTLE, 3, 4, 12, 22, mustard);
    box(image, FE_BOTTLE, 7, 5, 5, 21, cream);
    box(image, FE_BOTTLE, 16, 9, 3, 14, ketchup);
    box(image, FE_BOTTLE, 19, 14, 4, 4, ketchup);
    for (int i = 0; i < 20; ++i) {
        int y = (int)(14 * sqrtf(1 - (i - 9.5f) * (i - 9.5f) / 100));
        box(image, FE_BALL, i + 2, 16 - y, 1, 2 * y, cream);
        box(image, FE_SHADE, i + 2, 16 - y, 1, 2 * y, ink);
    }
    for (int i = 0; i < 5; ++i) {
        box(image, FE_BALL, i % 2 + 7, i * 4 + 7, 2, 2, ketchup);
        box(image, FE_BALL, 16 - i % 2, i * 4 + 7, 2, 2, ketchup);
        box(image, FE_MITT, 2 + 4 * i, 3 + (i - 2) * (i - 2), 3, 17, crust);
        box(image, FE_MARKS, 3 + i * 3, (i * 9) % 20 + 4, 4, 7, i % 2 ? ketchup : mustard);
    }
    box(image, FE_MITT, 5, 11, 15, 16, crust);
    box(image, FE_MITT, 7, 12, 10, 8, wheat);
    box(image, FE_BAT, 4, 1, 16, 16, wheat);
    box(image, FE_BAT, 7, 13, 10, 17, crust);
    box(image, FE_BAT, 8, 2, 4, 19, cream);
    box(image, FE_ARM, 4, 1, 16, 24, WHITE);
    box(image, FE_ARM, 6, 22, 12, 9, cream);
    for (int i = FE_DOLL; i <= FE_DOLL_LIT; ++i) {
        box(image, i, 5, 16, 14, 14, i == FE_DOLL_LIT ? mustard : ketchup);
        box(image, i, 4, 4, 16, 14, cream);
        box(image, i, 3, 2, 18, 5, ketchup);
        box(image, i, 7, 9, 3, 4, ink);
        box(image, i, 14, 9, 3, 4, ink);
    }
    box(image, FE_PHONE, 2, 1, 20, 30, ink);
    box(image, FE_PHONE, 4, 4, 16, 22, cream);
    box(image, FE_PHONE, 10, 27, 4, 2, WHITE);
    box(image, FE_PHONE, 4, 4, 16, 4, (Color){30, 131, 160, 255});
    for (int i = 0; i < 4; ++i) box(image, FE_PHONE, 6, 10 + i * 3, 12 - i, 1, ink);
    box(image, FE_WHEEL, 3, 8, 18, 6, ink);
    box(image, FE_WHEEL, 1, 4, 4, 24, ink);
    box(image, FE_WHEEL, 19, 4, 4, 24, ink);
    box(image, FE_WHEEL, 3, 28, 18, 2, ink);
    // Ten 3 by 5 back numerals packed in a single cell. The source strips are 8 pixels wide.
    static const char digits[10][16] = {"111101101101111", "010110010010111", "111001111100111", "111001111001111", "101101111001001",
                                        "111100111001111", "111100111101111", "111001010010010", "111101111101111", "111101111001111"};
    for (int i = 0; i < 10; ++i) {
        for (int j = 0; j < 15; ++j) {
            if (digits[i][j] == '1') box(image, FIRST_DIGIT + i, 2 + j % 3, 1 + j / 3, 1, 1, WHITE);
        }
    }
}

fe_roster *fe_roster_load(void) {
    fe_roster *p = calloc(1, sizeof *p);
    if (p && !sc_canvas_init(&p->bubble, CLOUD_W, CLOUD_H)) {
        free(p);
        return NULL;
    }
    return p;
}

int fe_roster_texels(void) { return CELL_W * COLUMNS * CELL_H * ROWS + CLOUD_W * CLOUD_H; }

void fe_roster_unload(fe_roster *p) {
    if (!p) return;
    if (p->atlas.id) UnloadTexture(p->atlas);
    if (p->thought.id) UnloadTexture(p->thought);
    if (p->cells.data) UnloadImage(p->cells);
    sc_canvas_free(&p->bubble);
    free(p);
}

bool fe_roster_ready(fe_roster *p, const sc_cast_package *pkg) {
    if (p->package == pkg) return true;
    Image image = GenImageColor(CELL_W * COLUMNS, CELL_H * ROWS, BLANK);
    if (!image.data) return false;
    props(&image);
    int next = FIRST_PERSON;
    // Give every role its first variant before adding alternatives. A larger future
    // manifest can reuse that variant without increasing the texture reservation.
    for (int j = 0; j < SC_CAST_VARIANTS; ++j) {
        for (int i = 0; i < SC_CAST_ROLES; ++i) {
            if (j >= pkg->count[i]) continue;
            int poses = i >= SC_ROLE_PITCHER ? 2 : 4;
            if (next + poses > COLUMNS * ROWS) {
                p->tile[i][j] = p->tile[i][0];
                continue;
            }
            p->tile[i][j] = next;
            for (int k = 0; k < poses; ++k) person_tile(&image, next++, &pkg->people[i][j], k);
        }
    }
    Texture2D atlas = LoadTextureFromImage(image);
    if (!atlas.id) {
        UnloadImage(image);
        return false;
    }
    if (p->atlas.id) UnloadTexture(p->atlas);
    if (p->cells.data) UnloadImage(p->cells);
    p->atlas = atlas;
    p->cells = image;
    SetTextureFilter(p->atlas, TEXTURE_FILTER_POINT);
    sc_thought_bounds(pkg->thought_style, 0, &p->lower, &p->upper);
    p->package = pkg;
    return true;
}

int fe_board_pose(int pose) {
    if (pose == FC_POSE_PHONE) return FE_LOOK_DOWN;
    if (pose == FC_POSE_STRUCK) return FE_CLAP;
    return pose == FC_POSE_REQUEST || pose == FC_POSE_RECEIVING ? FE_WAVE : FE_REST;
}

int fe_board_person(const fe_roster *p, int role, int variant, int pose) {
    return p->tile[role][variant] + pose;
}

// Point sample opaque sprite pixels. ImageDraw's resize filter would soften the seams.
void fe_board_tile(Image *dst, const fe_roster *p, int tile, int x, int y, int w, int h) {
    Rectangle src = cell(tile);
    const Color *cells = p->cells.data;
    Color *out = dst->data;
    for (int j = y < 0 ? -y : 0; j < h && y + j < dst->height; ++j) {
        int row = (int)src.y + (2 * j + 1) * (int)src.height / (2 * h);
        for (int i = x < 0 ? -x : 0; i < w && x + i < dst->width; ++i) {
            int col = (int)src.x + (2 * i + 1) * (int)src.width / (2 * w);
            int index = row * p->cells.width + col;
            if (tile == FE_DOG && h > w) {
                // A tumbling hot dog keeps the mustard running along its length.
                int u = (int)src.x + (2 * j + 1) * CELL_W / (2 * h);
                int v = (int)src.y + CELL_H - 1 - (2 * i + 1) * CELL_H / (2 * w);
                index = v * p->cells.width + u;
            }
            Color c = cells[index];
            if (c.a) out[(y + j) * dst->width + x + i] = c;
        }
    }
}

static sc_v3f plus(sc_v3f v, sc_v3f axis, float size) {
    return sc_v3f_make(v.x + axis.x * size, v.y + axis.y * size, v.z + axis.z * size);
}

static sc_v3f scale(sc_v3f v, float size) { return sc_v3f_make(v.x * size, v.y * size, v.z * size); }
static float dot3(sc_v3f a, sc_v3f b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static const sc_v3f vertical = {0, 1, 0};

static int compare_depth(const void *a, const void *b) {
    const sprite *u = a, *v = b;
    if (u->depth != v->depth) return u->depth > v->depth ? -1 : 1;
    return u->order - v->order;
}

// Only decorative neighbours and then the farthest idle fans yield slots to the play.
static bool yields(const sprite *a, const sprite *b) {
    return a->priority < b->priority || (a->priority == b->priority && a->depth > b->depth);
}

static void submit(fe_roster *p, const fe_saturn *r, int tile, int priority, sc_v3f at, sc_v3f x, sc_v3f y, float bias, Color tint) {
    if (!fe_visible(r, at, sqrtf(dot3(x, x) + dot3(y, y)))) return;
    sprite item = {tile, priority, p->sequence++, dot3(plus(at, r->pin.position, -1), r->forward) + bias, at, x, y, tint};
    if (p->count < p->limit) {
        p->list[p->count++] = item;
    } else if (p->limit > 0) {
        int last = 0;
        for (int i = 1; i < p->count; ++i) {
            if (yields(&p->list[i], &p->list[last])) last = i;
        }
        // Idle spectators can disappear into the seating texture. Losing a target,
        // athlete or delivery instead is a budget failure even before submission.
        if (yields(&p->list[last], &item)) {
            if (p->list[last].priority >= 3) ++p->missed;
            p->list[last] = item;
        } else if (item.priority >= 3) ++p->missed;
    }
}

static void icon(fe_roster *p, const fe_saturn *r, int tile, sc_v3f at, float w, float h, float bias) {
    submit(p, r, tile, 3, at, scale(r->right, .5f * w), scale(r->up, .5f * h), bias, WHITE);
}

static void chair_shadow(fe_roster *p, const fe_saturn *r, sc_v3f feet) {
    sc_v3f offset = plus(feet, r->pin.position, -1);
    if (dot3(offset, offset) > 16 * 16) return;
    feet.y += .025f;
    submit(p, r, FE_SHADE, 0, feet, sc_v3f_make(.44f, 0, 0), sc_v3f_make(0, 0, .36f), 1, (Color){255, 255, 255, 104});
}

static void crowd(fe_roster *p, const fe_saturn *r, const sc_session *s, const sc_people *people, bool reduced, int focus) {
    const sc_snapshot *snap = &s->snapshot;
    float h = people->head_height * (32.f / 24);
    for (int i = 0; i < people->figure_count; ++i) {
        sc_v3f at = plus(sc_scene(sc_figure_seat(&people->figures[i])), vertical, .5f * h);
        if (!fe_visible(r, at, 1.2f)) continue;
        sc_person_key key;
        if (!sc_spectator_key(people, snap, i, &key)) continue;
        chair_shadow(p, r, sc_scene(sc_figure_seat(&people->figures[i])));
        int frame = fe_board_pose(key.state.pose);
        int priority = i == focus || key.holding || frame != FE_REST ? 3 : 1;
        sc_v3f x = scale(r->right, key.role == SC_ROLE_CHILD ? .46f : .54f);
        sc_v3f y = scale(vertical, .5f * h);
        int tile = p->tile[key.role][key.variant] + frame;
        submit(p, r, tile, priority, at, x, y, 0, WHITE);
        if (key.wheelchair) {
            submit(p, r, FE_WHEEL, priority, plus(at, vertical, -.52f), scale(r->right, .42f), scale(vertical, .45f), .1f, WHITE);
        }
        if (sc_residue_hits(&s->presenter.residue, i) > 0) {
            submit(p, r, FE_MARKS, priority, plus(at, vertical, .15f), scale(x, .55f), scale(y, .72f), -.08f, WHITE);
        }
    }
    for (int i = 0; i < people->venue.group_count; ++i) {
        const sc_seating_group *g = &people->venue.groups[i];
        for (int j = 0; j < g->companion_count; ++j) {
            const sc_companion *c = &g->companions[j];
            sc_v3f at = plus(sc_scene(sc_figure_seat(&c->seat)), vertical, .5f * h);
            if (!fe_visible(r, at, 1.1f)) continue;
            chair_shadow(p, r, sc_scene(sc_figure_seat(&c->seat)));
            int clap = fe_applause(snap->ride.beat_phase, c->group, c->position, reduced);
            int tile = p->tile[c->role][c->variant] + (clap > 8 ? FE_CLAP : clap > 3 ? FE_WAVE : FE_REST);
            submit(p, r, tile, 0, at, scale(r->right, c->role == SC_ROLE_CHILD ? .45f : .52f), scale(vertical, .5f * h), 0, WHITE);
        }
    }
}

static sc_v3f at_joint(const sc_frame *frame, const float xyz[3]) {
    return sc_frame_point(frame, sc_v3f_make(xyz[0], xyz[1], xyz[2]));
}

static void stick(fe_roster *p, const fe_saturn *r, int tile, sc_v3f from, sc_v3f to, float width, Color color) {
    sc_v3f axis = plus(from, to, -1);
    float x = dot3(axis, r->right), y = dot3(axis, r->up);
    sc_v3f side = plus(scale(r->right, y), r->up, -x);
    float len = hypotf(x, y);
    if (len > .01f) submit(p, r, tile, 3, plus(to, axis, .5f), scale(side, width / (2 * len)), scale(axis, .55f), -.01f, color);
}

static void athletes(fe_roster *p, const fe_saturn *r, const sc_snapshot *s, const sc_field_cast *field) {
    for (int i = 0; i < field->count; ++i) {
        if (!sc_field_is_visible(field, i, s)) continue;
        sc_athlete_state state = sc_field_state(field, i, s);
        sc_frame f = sc_field_frame(field, i, &state);
        if (!fe_visible(r, plus(f.origin, vertical, 1), 1.7f)) continue;
        const sc_athlete *a = &field->athletes[i];
        sc_depiction d;
        sc_field_depiction(field, i, &state, &d);
        sc_v3f head = at_joint(&f, d.skeleton.head);
        sc_v3f axis = plus(head, f.origin, -1);
        sc_v3f foot = sc_field_on_ground(f.origin);
        foot.y = sc_field_ground_height(foot) + .035f;
        submit(p, r, FE_SHADE, 2, foot, sc_v3f_make(.45f, 0, 0), sc_v3f_make(0, 0, .30f), 2, (Color){255, 255, 255, 136});
        bool back = dot3(f.z, plus(f.origin, r->pin.position, -1)) < 0;
        int tile = p->tile[a->role][a->variant] + back;
        submit(p, r, tile, 3, plus(f.origin, axis, .60f), scale(r->right, .53f), scale(axis, .64f), 0, WHITE);
        if (back && sc_field_has_marks(field, i)) {
            int number = sc_field_number(field, i);
            sc_v3f shirt = plus(f.origin, axis, .70f);
            Color accent = paint(d.person, FC_PAINT_ACCENT, 1);
            for (int digit = 0; digit <= (number >= 10); ++digit) {
                float x = .02f + (number >= 10 ? (digit ? -.07f : .07f) : 0);
                int value = digit ? number / 10 : number % 10;
                submit(p, r, FIRST_DIGIT + value, 2, plus(shirt, r->right, x), scale(r->right, .14f), scale(axis, .115f), -.08f, accent);
            }
        }
        sc_v3f hands[2];
        for (int j = 0; j < 2; ++j) {
            hands[j] = at_joint(&f, d.skeleton.hands[j]);
            stick(p, r, FE_ARM, at_joint(&f, d.skeleton.shoulders[j]), hands[j], .21f, paint(d.person, FC_PAINT_SHIRT, 1));
        }
        if (sc_field_carries_glove(field, i)) icon(p, r, FE_MITT, hands[0], .35f, .36f, -.1f);
        if (a->role == SC_ROLE_BATTER) {
            sc_v3f grip = scale(plus(hands[0], hands[1], 1), .5f);
            sc_v3f bat = sc_v3f_make(SC_FIELD_BAT_X, SC_FIELD_BAT_Y, SC_FIELD_BAT_Z);
            f.origin = grip;
            stick(p, r, FE_BAT, sc_frame_point(&f, scale(bat, SC_FIELD_BAT_LENGTH / sqrtf(dot3(bat, bat)))), grip, .14f, WHITE);
        }
    }
    icon(p, r, FE_BALL, sc_field_ball_position(field, s), .30f, .30f, -.22f);
}

// The reel occupies one sprite even during a spin. Composite the game's own glyphs
// when the quantized step changes so the symbol and its clipping agree with the board.
static void cloud(fe_roster *p, const fe_saturn *r, const sc_thought_shown *t) {
    float width = p->upper.x - p->lower.x, height = p->upper.y - p->lower.y;
    if (!p->thought.id || !sc_thought_key_equal(p->reel, t->key)) {
        sc_thought_shape shapes[SC_THOUGHT_SHAPES];
        int count = sc_thought_shapes(t->key, p->package->thought_style, &p->package->thought, 0, shapes);
        sc_canvas_clear(&p->bubble, sc_rgba_make(0, 0, 0, 0));
        for (int i = 0; i < count; ++i) {
            sc_thought_shape *shape = &shapes[i];
            for (int j = 0; j < shape->count; ++j) {
                shape->points[j].x = (shape->points[j].x - p->lower.x) * CLOUD_W / width;
                shape->points[j].y = (p->upper.y - shape->points[j].y) * CLOUD_H / height;
            }
            sc_paint c = shape->paint;
            sc_canvas_paint fill = sc_canvas_solid(sc_rgba_make((float)c.r, (float)c.g, (float)c.b, 1));
            sc_canvas_fill(&p->bubble, shape->points, &shape->count, 1, &fill);
        }
        unsigned char pixels[CLOUD_H * CLOUD_W * 4];
        sc_canvas_bytes(&p->bubble, false, pixels);
        if (p->thought.id) {
            UpdateTexture(p->thought, pixels);
        } else {
            Image image = {pixels, CLOUD_W, CLOUD_H, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
            p->thought = LoadTextureFromImage(image);
            if (!p->thought.id) return;
            SetTextureFilter(p->thought, TEXTURE_FILTER_POINT);
        }
        p->reel = t->key;
    }
    sc_v3f right, up;
    sc_ride_billboard(t->anchor, r->pin.position, &right, &up);
    sc_v3f centre = plus(plus(t->anchor, right, p->lower.x + .5f * width), up, p->lower.y + .5f * height);
    submit(p, r, -1, 4, centre, scale(right, .5f * width), scale(up, .5f * height), -.75f, WHITE);
}

static void delivery(fe_roster *p, const fe_saturn *r, const sc_session *s, const sc_people *people, bool reduced) {
    sc_collectible_shown doll;
    if (sc_people_collectible(people, &s->snapshot, reduced, &doll)) {
        sc_v3f x = plus(scale(r->right, doll.head.x.x), r->up, doll.head.x.y);
        sc_v3f y = plus(scale(r->right, doll.head.y.x), r->up, doll.head.y.y);
        submit(p, r, doll.lit ? FE_DOLL_LIT : FE_DOLL, 3, plus(doll.body.origin, y, .17f), scale(x, .14f), scale(y, .17f), -.1f, WHITE);
    }
    sc_frame phone;
    if (sc_people_phone(people, &s->snapshot, &phone)) {
        sc_v3f hand = plus(phone.origin, r->right, .065f);
        const sc_figure *fan = &people->figures[s->snapshot.ride.interlude.on.fan];
        sc_v3f elbow = plus(sc_scene(sc_figure_torso(fan)), r->right, .13f);
        const sc_cast_member *member = sc_crowd_cast_member(&people->cast, s->snapshot.ride.interlude.on.fan);
        if (member) {
            const sc_person *person = sc_cast_person(people->package, member->role, member->variant);
            stick(p, r, FE_ARM, elbow, hand, .16f, paint(person, FC_PAINT_SKIN, 1));
        }
        icon(p, r, FE_PHONE, phone.origin, .18f, .29f, -.15f);
    }
    sc_piece_placement pieces[SC_PEOPLE_PIECES];
    int n = sc_people_deliveries(people, &s->presenter, &s->snapshot, reduced, pieces, SC_PEOPLE_PIECES);
    for (int i = 0; i < n; ++i) {
        const sc_frame *f = &pieces[i].frame;
        float angle = atan2f(dot3(f->x, r->up), dot3(f->x, r->right));
        sc_v3f x = plus(scale(r->right, cosf(angle)), r->up, sinf(angle));
        sc_v3f y = plus(scale(r->up, cosf(angle)), r->right, -sinf(angle));
        int tile = pieces[i].item == SC_ITEM_HOT_DOG ? FE_DOG : pieces[i].item == SC_ITEM_MUSTARD ? FE_BOTTLE : FE_BREAD;
        submit(p, r, tile, 3, f->origin, scale(x, .22f), scale(y, .10f), -.15f, WHITE);
    }
}

void fe_roster_draw(fe_roster *p, fe_saturn *r, const sc_session *s, const sc_people *people, const sc_field_cast *field, bool reduced_motion) {
    if (!p || !people || !field || !fe_roster_ready(p, people->package)) {
        r->refused++;
        return;
    }
    p->count = p->sequence = p->missed = 0;
    p->limit = r->left < MAX_SPRITES ? r->left : MAX_SPRITES;
    sc_thought_shown thought;
    bool show = sc_people_thought(people, &s->snapshot, &thought);
    if (show) cloud(p, r, &thought);
    crowd(p, r, s, people, reduced_motion, show ? thought.figure : -1);
    athletes(p, r, &s->snapshot, field);
    delivery(p, r, s, people, reduced_motion);
    r->refused += p->missed;
    qsort(p->list, (size_t)p->count, sizeof p->list[0], compare_depth);
    for (int i = 0; i < p->count; ++i) {
        const sprite *item = &p->list[i];
        bool reel = item->tile == -1;
        Rectangle uv = reel ? (Rectangle){0, 0, CLOUD_W, CLOUD_H} : cell(item->tile);
        sc_v3f l = plus(item->centre, item->right, -1), h = plus(item->centre, item->right, 1);
        fe_tex(r, reel ? p->thought : p->atlas, uv, plus(l, item->up, 1), plus(h, item->up, 1), plus(h, item->up, -1), plus(l, item->up, -1), item->tint);
    }
}
