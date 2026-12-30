// Field's Jumbotron is one indexed image. Compose the close-ups at the display
// resolution using the same pose, costume and reel that the audience sees.
#include "saturn_board.h"
#include "stadium/fans.h"
#include "stadium/jumbotron.h"

#include <stdlib.h>
#include <string.h>

typedef struct broadcast {
    uint64_t serial;
    int tick, shows, fan;
    bool reader, reduced, question, settled, playing;
    const char *call;
    sc_board_overlays overlays;
} broadcast;

struct fe_screen {
    Texture2D texture;
    RenderTexture2D game;
    broadcast last;
    // Index zero stays clear. Other entries are RGB555. The host copy is also
    // the scratch space used to compose a new programme before packing it.
    uint8_t pixels[SC_BOARD_WIDTH * SC_BOARD_HEIGHT], lookup[1 << 15];
    uint16_t palette[SC_BOARD_COLORS];
    int colors;
    Image image;
};

fe_screen *fe_screen_load(void) {
    fe_screen *b = calloc(1, sizeof *b);
    if (!b) return NULL;
    b->image = GenImageColor(SC_BOARD_WIDTH, SC_BOARD_HEIGHT, BLACK);
    if (b->image.data) b->texture = LoadTextureFromImage(b->image);
    b->game = LoadRenderTexture(SC_BOARD_WIDTH, SC_BOARD_HEIGHT);
    if (!b->texture.id || !b->game.id) {
        fe_screen_unload(b);
        return NULL;
    }
    SetTextureFilter(b->texture, TEXTURE_FILTER_POINT);
    return b;
}

void fe_screen_unload(fe_screen *b) {
    if (!b) return;
    if (b->image.data) UnloadImage(b->image);
    if (b->texture.id) UnloadTexture(b->texture);
    if (b->game.id) UnloadRenderTexture(b->game);
    free(b);
}

Image fe_screen_face(const fe_screen *b) { return ImageCopy(b->image); }
Texture2D fe_screen_texture(const fe_screen *b) { return b->texture; }

void fe_screen_stats(const fe_screen *b, sc_draw_stats *stats) {
    stats->board_tick = b->last.tick;
    stats->board_colors = b->colors;
}

static uint8_t palette_entry(fe_screen *b, int rgb) {
    if (b->colors < SC_BOARD_COLORS) {
        b->palette[b->colors] = (uint16_t)rgb;
        return (uint8_t)(b->colors++);
    }
    // Cache the nearest match once the painting fills the palette.
    int best = 1, min = 3 * 32 * 32;
    for (int i = 1; i < SC_BOARD_COLORS; ++i) {
        int c = b->palette[i];
        int r = (c & 31) - (rgb & 31), g = ((c >> 5) & 31) - ((rgb >> 5) & 31), blue = (c >> 10) - (rgb >> 10);
        int distance = r*r + g*g + blue*blue;
        if (distance < min) {
            min = distance;
            best = i;
        }
    }
    return (uint8_t)best;
}

static void upload(fe_screen *b, bool playing_whaley) {
    Color *out = b->image.data;
    memset(b->lookup, 0, sizeof b->lookup);
    b->colors = 1;
    if (playing_whaley) {
        // Whaley's photographic backdrops can use every slot in the top few
        // rows. Reserve one actual color per occupied RGB bin across the whole
        // image first, including the small sprites. 6 * 7 * 6 fits in 255.
        bool sampled[6][7][6] = {0};
        for (size_t i = 0; i < sizeof b->pixels; i++) {
            Color c = out[i];
            int r = c.r >> 3, g = c.g >> 3, blue = c.b >> 3;
            bool *seen = &sampled[r * 6 / 32][g * 7 / 32][blue * 6 / 32];
            if (*seen) continue;
            *seen = true;
            int rgb = r | (g << 5) | (blue << 10);
            b->lookup[rgb] = palette_entry(b, rgb);
        }
    }
    for (size_t i = 0; i < sizeof b->pixels; i++) {
        Color c = out[i];
        int rgb = (c.r >> 3) | ((c.g >> 3) << 5) | ((c.b >> 3) << 10);
        if (!b->lookup[rgb]) b->lookup[rgb] = palette_entry(b, rgb);
        b->pixels[i] = b->lookup[rgb];
    }
    // raylib has no portable indexed texture format. Expand only the palette's
    // actual entries for this upload. The screenshot path reads this same image.
    Color colors[SC_BOARD_COLORS];
    for (int i = 0; i < b->colors; i++) {
        int c = b->palette[i];
        colors[i] = (Color){(c & 31) * 255 / 31, ((c >> 5) & 31) * 255 / 31, (c >> 10) * 255 / 31, 255};
    }
    for (size_t i = 0; i < sizeof b->pixels; i++) out[i] = colors[b->pixels[i]];
    UpdateTexture(b->texture, out);
}

static Color pigment(sc_paint p) { return (Color){255 * p.r, 255 * p.g, 255 * p.b, 255}; }

// Draw the same clipped wheel and cloud as the world, with solid pixel edges.
// Even-odd scan conversion also covers concave parts of the musical note.
static void reel(Image *frame, const sc_cast_package *pkg, sc_thought_key key, int centre) {
    sc_thought_shape shapes[SC_THOUGHT_SHAPES];
    int count = sc_thought_shapes(key, pkg->thought_style, &pkg->thought, 0, shapes);
    for (int k = 0; k < count; k++) {
        sc_thought_shape *part = &shapes[k];
        Color color = pigment(part->paint);
        sc_v2f *v = part->points;
        float top = frame->height, bottom = 0;
        for (int i = 0; i < part->count; i++) {
            v[i].x = centre - 3 + v[i].x * 48;
            v[i].y = 43 - v[i].y * 48;
            top = fminf(top, v[i].y);
            bottom = fmaxf(bottom, v[i].y);
        }
        for (int y = (int)top; y < bottom; y++) {
            float edges[SC_THOUGHT_POINTS], scan = y + .5f;
            int n = 0;
            for (int i = 0, j = part->count - 1; i < part->count; j = i++) {
                if ((v[i].y > scan) == (v[j].y > scan)) continue;
                float x = v[i].x + (scan - v[i].y) * (v[j].x - v[i].x) / (v[j].y - v[i].y);
                int z = n++;
                while (z && edges[z-1] > x) {
                    edges[z] = edges[z-1];
                    --z;
                }
                edges[z] = x;
            }
            for (int i = 1; i < n; i += 2) {
                int a = (int)roundf(edges[i-1]), b = (int)roundf(edges[i]);
                if (a < b) ImageDrawRectangle(frame, a, y, b - a, 1, color);
            }
        }
    }
}

// Project the real trajectories around the featured fan. Use the same camera
// as the delivery, then align its target with the head in the sprite close-up.
static void snacks(Image *im, const fe_roster *p, const sc_session *s, const sc_people *people, const broadcast *shot,
                   int x, int head, float focus, bool thought) {
    const sc_presenter *pr = &s->presenter;
    if (pr->delivery_count == 0) return;
    sc_pinhole camera = sc_camera_crew_on(&people->figures[shot->fan], focus);
    if (thought) camera.fov_degrees = 16;
    for (int i = 0; i < pr->delivery_count; ++i) {
        const sc_delivery *d = &pr->deliveries[i];
        if (d->recipient != shot->fan) continue;
        sc_piece_placement pieces[SC_DELIVERY_PIECES];
        int n = sc_people_delivery(people, pr, &s->snapshot, d, shot->reduced, pieces, SC_DELIVERY_PIECES);
        int item = d->item == SC_ITEM_HOT_DOG ? FE_DOG : d->item == SC_ITEM_MUSTARD ? FE_BOTTLE : FE_BREAD;
        for (int j = 0; j < n; ++j) {
            const sc_frame *f = &pieces[j].frame;
            float u, v;
            if (!sc_pinhole_project(&camera, f->origin, im->width, im->height, &u, &v)) continue;
            int px = x + (int)roundf(u - .5f * im->width), py = head + (int)roundf(v - .5f * im->height);
            if (px < -10 || px > im->width + 10 || py < -10 || py > im->height + 10) continue;
            int w = thought ? 13 : 18, h = thought ? 7 : 10;
            if (fabsf(f->x.y) > .65f) {
                int temp = w;
                w = h;
                h = temp;
            }
            fe_board_tile(im, p, item, px - w / 2, py - h / 2, w, h);
        }
    }
}

static void audience(Image *im, const fe_roster *p, const sc_session *s, const sc_people *people,
                     const broadcast *shot, const sc_person_key *person, const sc_thought_frame *thought) {
    int fan = shot->fan, x = im->width / (shot->call ? 4 : 2);
    Color backdrop = pigment(sc_shot_backdrop(&s->parameters, fan));
    ImageClearBackground(im, backdrop);
    Color rim = {21, 48, 67, 255}, edge = {66, 112, 125, 255};
    int scale = thought ? 2 : 4, top = thought ? 43 : 11;
    bool zooming = thought && !shot->question && !shot->reduced;
    float focus = zooming ? (float)sc_camera_crew_focus(&s->snapshot) : 1;
    int w = 24 * scale - (int)roundf(9 * (1 - focus));
    int h = 32 * w / 24;
    // Seats continue behind the actual members of the selected fan's group.
    for (int seat = x - 120; seat <= x + 120; seat += 40) {
        ImageDrawRectangle(im, seat - 18, 53, 36, 37, rim);
        ImageDrawRectangle(im, seat - 16, 51, 32, 3, edge);
        ImageDrawRectangle(im, seat - 14, 55, 28, 34, (Color){31, 75, 91, 255});
    }
    const sc_seating_group *group = sc_venue_group(&people->venue, fan);
    int left = 0, right = 0;
    for (int j = 0; group && j < group->companion_count; ++j) {
        const sc_companion *c = &group->companions[j];
        int side = c->offset < 0 ? ++right : -(++left);
        int cx = x + side * (thought ? 34 : 49);
        int clap = fe_applause(s->snapshot.ride.beat_phase, c->group, c->position, shot->reduced);
        int pose = clap > 8 ? FE_CLAP : clap > 3 ? FE_WAVE : FE_REST;
        int width = (thought ? 40 : 64) - (c->role == SC_ROLE_CHILD ? 7 : 0);
        int tile = fe_board_person(p, c->role, c->variant, pose);
        fe_board_tile(im, p, tile, cx - width / 2, 75 - width * 2 / 3, width, width * 4 / 3);
    }
    int tile = fe_board_person(p, person->role, person->variant, fe_board_pose(person->state.pose));
    fe_board_tile(im, p, tile, x - w / 2, top, w, h);
    if (person->wheelchair) fe_board_tile(im, p, FE_WHEEL, x - w / 3, top + h / 2, w * 2 / 3, h / 2);
    if (person->state.pose == FC_POSE_PHONE) fe_board_tile(im, p, FE_PHONE, x - 9, top + h * 3 / 8, 18, 23);
    if (person->holding) {
        bool lit = s->snapshot.ride.lit || (shot->reduced && sc_ride_live(&s->snapshot));
        fe_board_tile(im, p, lit ? FE_DOLL_LIT : FE_DOLL, x + w / 6, top + h / 4, 14, 17);
    }
    if (sc_residue_hits(&s->presenter.residue, fan) > 0) fe_board_tile(im, p, FE_MARKS, x - w / 6, top + h / 4, w / 3, h / 4);
    snacks(im, p, s, people, shot, x, top + h * 6 / 32, focus, thought != NULL);
    if (thought) reel(im, people->package, sc_thought_key_of(thought), x);
}

static bool reuse(const broadcast *a, const broadcast *b) {
    // Critical switches must agree with input on the exact tick. A held picture
    // must never retain a clickable question after the split has closed.
    if (a->serial != b->serial || a->shows != b->shows || a->reader != b->reader ||
        a->fan != b->fan || a->reduced != b->reduced || a->question != b->question ||
        a->settled != b->settled || a->call != b->call || b->tick < a->tick ||
        !sc_board_overlays_equal(&a->overlays, &b->overlays)) return false;
    // While somebody plays Whaley the camera is on the board, and he has to be seen where he is.
    return b->tick - a->tick < (b->playing ? 1 : SC_BOARD_INTERVAL);
}

void fe_screen_prepare(fe_screen *b, fe_roster *roster, fe_people *people, const sc_session *s, whaley_painter *painter, bool reduced_motion) {
    const sc_snapshot *snap = &s->snapshot;
    bool result;
    sc_alarm_result alarm;
    int shows = sc_ride_jumbotron(snap, &s->parameters, &result, &alarm);
    const char *call = sc_board_split_call(snap, &s->parameters, shows);
    broadcast now = {.serial = s->serial, .tick = s->reader.active ? s->reader.tick : snap->tick, .shows = shows,
                     .fan = -1, .reader = s->reader.active, .reduced = reduced_motion, .call = call,
                     .playing = shows == SC_BOARD_WHALEY && snap->ride.jumbo.has_zoom,
                     .overlays = sc_ride_board_overlays(snap, &s->parameters)};
    sc_thought_frame thought;
    bool cloud = false;
    if (now.reader || (shows == SC_BOARD_FAN && !call)) {
        if (snap->ride.interlude.has_on) now.fan = snap->ride.interlude.on.fan;
    } else if (shows == SC_BOARD_CREW) {
        const sc_incident *inc = sc_ride_crew_doll(snap);
        now.fan = inc->figure;
        cloud = sc_incident_thought(inc, snap->tick, &thought);
        now.settled = cloud && !thought.spinning;
    } else if (call) {
        now.fan = sc_rule_fan(s);
        now.question = cloud = now.fan >= 0;
        thought = (sc_thought_frame){SC_THOUGHT_QUESTION, SC_THOUGHT_QUESTION, 1, false};
    }
    if (b->colors && reuse(&b->last, &now)) return;
    const sc_people *cast = fe_people_cast_for(people, s);
    if (!cast || !fe_roster_ready(roster, cast->package)) return;
    sc_person_key person;
    bool playing_whaley = shows == SC_BOARD_WHALEY && !call && !now.reader;
    if (playing_whaley) {
        whaley_painter_render(painter, b->game, s->jumbotron->game, s->jumbotron->look);
        Image game = fe_target_image(b->game);
        UnloadImage(b->image);
        b->image = game;
    } else if (now.fan >= 0 && sc_spectator_key(cast, snap, now.fan, &person)) {
        audience(&b->image, roster, s, cast, &now, &person, cloud ? &thought : NULL);
    } else {
        fe_mound_picture(&b->image, s, cast, fe_people_field(people), roster, shows, false);
    }
    if (call) fe_mound_picture(&b->image, s, cast, fe_people_field(people), roster, shows, true);
    fe_board_titles(&b->image, &now.overlays, shows, &cast->package->board, call, now.reader);
    upload(b, playing_whaley);
    b->last = now;
}
