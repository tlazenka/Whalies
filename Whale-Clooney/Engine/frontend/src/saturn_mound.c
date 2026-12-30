// The press-box feed shares the field's camera, player cells and hand targets. Project
// straight onto the board so a split needs only the right half of the same picture.
#include "saturn_board.h"
#include "stadium/diamond.h"

typedef struct press_box {
    sc_v3f origin, front, right, up;
    float focal;
    int left, cx, cy;
} press_box;

static const Color chalk = {255, 246, 218, 255}, ink = {23, 30, 49, 255};

static float dot(sc_v3f a, sc_v3f b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// Return pixels per metre at this depth, or zero behind the camera.
static float project(const press_box *p, sc_v3f at, Vector2 *out) {
    sc_v3f v = {at.x - p->origin.x, at.y - p->origin.y, at.z - p->origin.z};
    float z = dot(v, p->front);
    if (z < 1) return 0;
    float k = p->focal / z;
    *out = (Vector2){p->cx + dot(v, p->right) * k, p->cy - dot(v, p->up) * k};
    return k;
}

// Sample the diamond at the pixel centres. The press box has no roll, so each
// horizontal span of turf takes one ground-plane intersection and a fixed step.
static void diamond(Image *img, const press_box *p, sc_v3f rubber) {
    const Color turf[] = {{53, 126, 82, 255}, {65, 145, 94, 255}};
    const Color earth = {189, 110, 65, 255}, edge = {147, 79, 55, 255}, sand = {220, 143, 82, 255};
    for (int y = 0; y < img->height; ++y) {
        float dy = p->cy - y - .5f;
        float down = -p->focal * p->front.y - dy * p->up.y;
        float step = p->origin.y / fmaxf(.01f, down);
        float dx = p->left + .5f - p->cx;
        float world_x = p->origin.x + step * (p->focal * p->front.x + dx * p->right.x + dy * p->up.x);
        float world_z = p->origin.z + step * (p->focal * p->front.z + dx * p->right.z + dy * p->up.z);
        Color *row = (Color *)img->data + y * img->width;
        for (int x = p->left; x < img->width; ++x, world_x += step * p->right.x, world_z += step * p->right.z) {
            float u = fabsf(world_x), v = fabsf(world_z + SC_DIAMOND_Z), d = u + v;
            float mound = world_x * world_x + (world_z - rubber.z) * (world_z - rubber.z);
            Color c = turf[(int)floorf(world_x / 4.6f) & 1];
            if (mound < 2.7f * 2.7f) c = mound < 2.25f * 2.25f ? earth : edge;
            if (d >= SC_DIAMOND_GRASS && d <= SC_DIAMOND_EDGE) c = d < SC_DIAMOND_CLAY ? earth : sand;
            if ((u < SC_DIAMOND_FOUL_REACH && fabsf(u + world_z) < .085f) ||
                fabsf(u - SC_DIAMOND_Z) + v < .32f || u + fabsf(world_z + 2 * SC_DIAMOND_Z) < .32f ||
                (u < .22f && world_z < 0 && u - world_z < .43f)) c = chalk;
            row[x] = c;
        }
    }
    Vector2 q;
    float k = project(p, rubber, &q);
    if (k > 0 && q.x > p->left - k && q.x < img->width + k && q.y > -k && q.y < img->height + k) {
        int x = (int)q.x, y = (int)q.y;
        int radius = (int)(.75f * k);
        for (int j = -3; j <= 3; ++j) {
            int span = radius - radius * j * j / 14;
            ImageDrawRectangle(img, x - span, y + j, span * 2, 1, sand);
        }
        ImageDrawRectangle(img, x - (int)(.31f * k), y, (int)(.62f * k), 2, chalk);
    }
}

static Vector2 joint(const press_box *p, const sc_frame *body, const float xyz[3]) {
    Vector2 q = {0};
    project(p, sc_frame_point(body, sc_v3f_make(xyz[0], xyz[1], xyz[2])), &q);
    return q;
}

static void athlete(Image *img, const press_box *p, const sc_field_cast *field, fe_roster *roster,
                    const sc_snapshot *snap, int i) {
    const sc_athlete *a = &field->athletes[i];
    sc_athlete_state state = sc_field_state(field, i, snap);
    sc_frame body = sc_field_frame(field, i, &state);
    Vector2 foot;
    float k = project(p, body.origin, &foot);
    if (!k || foot.x < p->left - k || foot.x > img->width + k || foot.y < -k || foot.y > img->height + 3 * k) return;

    sc_depiction d;
    sc_field_depiction(field, i, &state, &d);
    Vector2 head = joint(p, &body, d.skeleton.head);
    int h = (int)roundf(1.25f * (foot.y - head.y)), w = (int)roundf(k * 1.15f);
    if (w < 2 || h < 3) return;
    int pose = dot(body.z, p->front) < 0 ? FE_BACK : FE_REST;
    int tile = fe_board_person(roster, a->role, a->variant, pose);
    int x = (int)roundf(foot.x), y = (int)roundf(foot.y);
    ImageDrawRectangle(img, x - w / 3, y + (int)roundf(k * state.offset.y), 2 * w / 3, 2, (Color){55, 54, 45, 255});
    fe_board_tile(img, roster, tile, x - w / 2, y - h + 1, w, h);

    const float *skin = d.person->colours[FC_PAINT_SKIN];
    Color tone = {(unsigned char)(skin[0] * 255), (unsigned char)(skin[1] * 255), (unsigned char)(skin[2] * 255), 255};
    int thick = (int)fmaxf(1, roundf(.12f * k));
    Vector2 hands[2];
    for (int j = 0; j < 2; ++j) {
        Vector2 shoulder = joint(p, &body, d.skeleton.shoulders[j]);
        Vector2 elbow = joint(p, &body, d.skeleton.elbows[j]);
        hands[j] = joint(p, &body, d.skeleton.hands[j]);
        for (int pass = 0; pass < 2; ++pass) {
            int width = pass ? thick : thick + 2;
            Color color = pass ? tone : ink;
            ImageDrawLineEx(img, shoulder, elbow, width, color);
            ImageDrawLineEx(img, elbow, hands[j], width, color);
            ImageDrawCircleV(img, hands[j], width / 2, color);
        }
    }
    if (sc_field_carries_glove(field, i)) {
        int size = (int)roundf(.42f * k);
        fe_board_tile(img, roster, FE_MITT, (int)hands[0].x - size / 2, (int)hands[0].y - size / 2, size, size);
    } else if (a->role == SC_ROLE_BATTER) {
        Vector2 grip = {(hands[0].x + hands[1].x) / 2, (hands[0].y + hands[1].y) / 2};
        Vector2 tip = {grip.x - .36f * k, grip.y - .76f * k};
        ImageDrawLineEx(img, grip, tip, thick, (Color){250, 182, 75, 255});
    }
}

static void stands(Image *img, const press_box *p, const sc_people *people, fe_roster *roster, const sc_snapshot *snap) {
    ImageClearBackground(img, (Color){27, 61, 80, 255});
    for (int i = 0; people && i < people->figure_count; ++i) {
        sc_v3f at = sc_scene(sc_figure_seat(&people->figures[i]));
        Vector2 q;
        float k = project(p, at, &q);
        if (!k || q.x < -k || q.x > img->width + k || q.y < 0 || q.y > img->height + 2 * k) continue;
        sc_person_key key;
        if (!sc_spectator_key(people, snap, i, &key)) continue;
        int tile = fe_board_person(roster, key.role, key.variant, fe_board_pose(key.state.pose));
        int h = (int)roundf(k * people->head_height * (32.f / 24));
        fe_board_tile(img, roster, tile, (int)q.x - (int)k / 2, (int)q.y - h, (int)k, h);
    }
}

void fe_mound_picture(Image *frame, const sc_session *s, const sc_people *people, const sc_field_cast *field, fe_roster *roster,
                      int shows, bool split) {
    const sc_snapshot *snap = &s->snapshot;
    bool follow = !split && shows == SC_BOARD_BALL;
    sc_pinhole cam = split || shows == SC_BOARD_PITCHER ? sc_camera_crew_pitcher(&s->parameters) :
                     follow ? sc_camera_crew_ball(snap) : sc_camera_crew_infield(sc_infield_cut_at(snap->tick), &s->parameters);
    Image img = *frame;
    if (split) {
        // Keep the title and call bands free while preserving the original field of view.
        img.data = (Color *)img.data + 10 * img.width;
        img.height -= 20;
    }
    int left = split ? img.width / 2 : 0;
    press_box p = {.origin = cam.position, .left = left, .cx = (left + img.width) / 2, .cy = img.height / 2,
                   .focal = .5f * frame->height / tanf(.5f * cam.fov_degrees * DEG2RAD)};
    sc_pinhole_basis(&cam, &p.front, &p.right, &p.up);
    int row;
    if (follow && sc_stands_row(snap->ride.pitcher.ball.pos, &s->parameters, &row)) {
        stands(&img, &p, people, roster, snap);
    } else {
        diamond(&img, &p, sc_scene(s->parameters.ride.pitcher.rubber));
        for (int i = 0; field && i < field->count; ++i) {
            if (split && field->athletes[i].role != SC_ROLE_PITCHER) continue;
            if (sc_field_is_visible(field, i, snap)) athlete(&img, &p, field, roster, snap, i);
        }
    }
    sc_v3f ball = field ? sc_field_ball_position(field, snap) : sc_scene(snap->ride.pitcher.ball.pos);
    Vector2 q;
    float k = project(&p, ball, &q);
    if (!k) return;
    int r = (int)fmaxf(3, roundf(SC_LOOK_BASEBALL * k));
    if (q.x < p.left + (split ? r + 1 : -r) || q.x >= img.width + r || q.y < -r || q.y >= img.height + r) return;
    ImageDrawCircleV(&img, q, r + 1, ink);
    fe_board_tile(&img, roster, FE_BALL, (int)q.x - r, (int)q.y - r, 2 * r + 1, 2 * r + 1);
}
