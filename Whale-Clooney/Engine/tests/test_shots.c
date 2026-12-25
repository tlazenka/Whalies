// The board's coverage of the fans (milestone 3d), against StadiumKit's own expectations.
//
// shots: the close-ups as StadiumKit's tests hold them (SessionTests.theCrewsShotHoldsTheDollsFanAloneFromEverySeat,
// .theJumbotronDrawsTheFansThoughtFromTheFirstReelTick, .thoughtBubblesFitTheCrewPictureAtEverySeatAndFocus,
// .theCrewsPictureAndTheResultsWhile, .theJumbotronHoldsTheRevealedThoughtAndDeliveryResult's result on the board,
// PersonTests' crew shot with the marks, ViewTests' reduced-motion arrivals and the result's while, PhoneTests' fan
// shot, RevisionThreeReleaseTests' phone and marks on the board), in both packages where the Swift runs both.
// portraits: what the close-ups are built from, held to its geometry: the projector's outlines against the surfaces
// they bound, the box's faces, the hull, the portrait camera's widening, the parts, the collectible against the baked
// one, the pieces' order, the board's looks.
// canvas: the face's painter against exact areas, the non-zero rule, the strokes' widths and joins and the gradients,
// and the strip's drawing.
// jumbotron: the Swift they follow, by digest, value and literal (named so that no other suite's name holds it).

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "swift_source.h"
#include "stadium/collectible.h"
#include "stadium/script.h"
#include "stadium/session.h"
#include "stadium/shirt.h"
#include "stadium/shots.h"

extern const char *stadium_root;
const sc_cast_package *test_cast_package(int which);

static const char *const package_ids[2] = {"field", "shapes"};

static sc_stadium_parameters stadium(void) {
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    return p;
}

static sc_v3f V(float x, float y, float z) { return sc_v3f_make(x, y, z); }
static sc_v3f sub3(sc_v3f a, sc_v3f b) { return V(a.x - b.x, a.y - b.y, a.z - b.z); }
static sc_v3f add3(sc_v3f a, sc_v3f b) { return V(a.x + b.x, a.y + b.y, a.z + b.z); }
static sc_v3f mul3(sc_v3f a, float k) { return V(a.x * k, a.y * k, a.z * k); }
static float dot3(sc_v3f a, sc_v3f b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static float len3(sc_v3f a) { return sqrtf(dot3(a, a)); }
static sc_v3f cross3(sc_v3f a, sc_v3f b) { return V(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static sc_v3f unit3(sc_v3f a) { return mul3(a, 1 / len3(a)); }

/// A repeatable pseudo-random sequence for the property checks.
static double uniform(uint64_t *state) {
    *state = *state * 6364136223846793005ULL + 1442695040888963407ULL;
    return (double)(*state >> 11) / 9007199254740992.0;
}

static float between(uint64_t *state, float lo, float hi) { return lo + (hi - lo) * (float)uniform(state); }

// MARK: Sessions

/// A session and the people cast for it: StadiumSession with its portraitContext.
typedef struct board {
    sc_session s;
    sc_people people;
    sc_shot_context context;
    const sc_cast_package *package;
} board;

static bool board_open(board *b, int which) {
    b->package = test_cast_package(which);
    if (!b->package) {
        return false;
    }
    sc_stadium_parameters p = stadium();
    sc_session_init(&b->s, &p);
    sc_people_make(&b->people, b->package, &b->s.parameters, b->s.game.figures, b->s.game.figure_count);
    b->context.people = &b->people;
    b->context.presenter = &b->s.presenter;
    b->context.parameters = &b->s.parameters;
    b->context.reduced_motion = false;
    return true;
}

static void board_close(board *b) {
    sc_people_free(&b->people);
    sc_session_free(&b->s);
}

static void ticks(sc_session *s, int n) {
    for (int i = 0; i < n; i++) {
        sc_session_advance(s);
    }
}

/// StadiumScript.Hand through the session's finger, as the Swift tests play it (at the game's tick, the one it steps
/// next); stops when `until` holds.
static void play(sc_session *s, sc_hand *h, int most, bool (*until)(const sc_session *)) {
    for (int i = 0; i < most; i++) {
        sc_input in = sc_hand_input(h, &s->game, s->game.tick);
        double x = sc_fixed_to_double(in.finger.x), y = sc_fixed_to_double(in.finger.y);
        switch (in.finger.phase) {
        case SC_TOUCH_BEGAN: sc_session_finger_began(s, x, y); break;
        case SC_TOUCH_MOVED: sc_session_finger_moved(s, x, y); break;
        case SC_TOUCH_ENDED: sc_session_finger_ended(s, x, y); break;
        case SC_TOUCH_CANCELLED: sc_session_finger_cancelled(s); break;
        default: break;
        }
        sc_input_free(&in);
        sc_session_advance(s);
        if (until(s)) {
            return;
        }
    }
}

static bool has_result(const sc_session *s) { return s->snapshot.ride.has_last_result; }

static bool has_result_event(const sc_session *s) {
    for (int e = 0; e < s->snapshot.ride.event_count; e++) {
        if (s->snapshot.ride.events[e].kind == SC_EVENT_RESULT) {
            return true;
        }
    }
    return false;
}

// MARK: Pieces

static int count_of(const sc_shot *shot, int part) { return sc_shot_count(shot, part); }

/// Two pictures' pieces of one part, compared as the Swift compares [Piece]: every field, in order.
static bool same_parts(const sc_shot *a, const sc_shot *b, int part) {
    int i = 0, j = 0;
    for (;;) {
        while (i < a->count && a->pieces[i].part != part) {
            i++;
        }
        while (j < b->count && b->pieces[j].part != part) {
            j++;
        }
        if (i == a->count || j == b->count) {
            return i == a->count && j == b->count;
        }
        const sc_shot_piece *p = &a->pieces[i++], *q = &b->pieces[j++];
        if (p->count != q->count || p->radius != q->radius || !sc_paint_equal(p->paint, q->paint) || p->light != q->light || p->depth != q->depth ||
            p->athlete != q->athlete) {
            return false;
        }
        for (int k = 0; k < p->count; k++) {
            if (p->points[k].x != q->points[k].x || p->points[k].y != q->points[k].y) {
                return false;
            }
        }
    }
}

/// The box round a part's points: false when it has none.
static bool box_of(const sc_shot *shot, const int *parts, int part_count, float box[4]) {
    box[0] = box[2] = INFINITY, box[1] = box[3] = -INFINITY;
    bool any = false;
    for (int i = 0; i < shot->count; i++) {
        bool wanted = false;
        for (int k = 0; k < part_count; k++) {
            wanted |= shot->pieces[i].part == parts[k];
        }
        for (int k = 0; wanted && k < shot->pieces[i].count; k++) {
            sc_v2f q = shot->pieces[i].points[k];
            box[0] = fminf(box[0], q.x), box[1] = fmaxf(box[1], q.x), box[2] = fminf(box[2], q.y), box[3] = fmaxf(box[3], q.y);
            any = true;
        }
    }
    return any;
}

static bool same_result(const sc_alarm_result *a, const sc_alarm_result *b) {
    return a->beep == b->beep && a->figure == b->figure && a->garden == b->garden && a->symbol == b->symbol && a->item == b->item &&
           a->result == b->result && a->end_tick == b->end_tick && a->shot == b->shot;
}

static sc_incident incident(int beep, int figure, bool garden, int symbol, int start, int end) {
    sc_incident i;
    memset(&i, 0, sizeof i);
    i.beep = beep, i.figure = figure, i.garden = garden, i.symbol = symbol, i.start = start, i.end = end;
    i.aim = 0, i.locked = -1, i.lock_tick = -1, i.item = SC_ITEM_HOT_DOG, i.shot = -1, i.ended = -1, i.result = -1;
    return i;
}

// MARK: SessionTests.theCrewsShotHoldsTheDollsFanAloneFromEverySeat

/// The Swift test's body(_:): the head, six points a quarter metre round it, and the torso's eight corners.
static int body_points(const sc_figure *f, sc_v3f out[15]) {
    sc_ground c = sc_field_centre();
    sc_v3f fwd = unit3(V((float)(sc_fixed_to_double(c.x) - sc_fixed_to_double(f->x)), 0, -(float)(sc_fixed_to_double(c.z) - sc_fixed_to_double(f->z))));
    sc_v3f up = V(0, 1, 0), side = cross3(fwd, up);
    sc_v3f head = sc_scene(sc_figure_head(f)), torso = sc_scene(sc_figure_torso(f));
    int n = 0;
    out[n++] = head;
    const sc_v3f around[6] = {fwd, mul3(fwd, -1), up, mul3(up, -1), side, mul3(side, -1)};
    for (int k = 0; k < 6; k++) {
        out[n++] = add3(head, mul3(around[k], 0.25f));
    }
    for (int a = -1; a <= 1; a += 2) {
        for (int b = -1; b <= 1; b += 2) {
            for (int d = -1; d <= 1; d += 2) {
                out[n++] = add3(add3(add3(torso, mul3(side, 0.25f * (float)a)), mul3(up, 0.45f * (float)b)), mul3(fwd, 0.175f * (float)d));
            }
        }
    }
    return n;
}

static void the_crews_shot_holds_the_fan_alone_from_every_seat(void) {
    sc_session s;
    sc_stadium_parameters p = stadium();
    sc_session_init(&s, &p);
    const sc_figure *figures = s.game.figures;
    int count = s.game.figure_count, off_middle = 0, others = 0, first_fan = -1, first_other = -1;
    double first_focus = 0;
    sc_v3f *bodies = malloc(sizeof(sc_v3f) * 15 * (size_t)count);
    for (int j = 0; j < count; j++) {
        body_points(&figures[j], bodies + 15 * j);
    }
    for (int i = 0; i < count; i++) {
        for (int step = 0; step <= 8; step++) {
            double focus = 0.125 * step;
            sc_pinhole cam = sc_camera_crew_on(&figures[i], focus);
            float x, y;
            if (!sc_pinhole_project(&cam, sc_scene(sc_figure_head(&figures[i])), 480, 270, &x, &y) || fabsf(x - 240) > 0.01f || fabsf(y - 135) > 0.01f) {
                off_middle++;
            }
            for (int j = 0; j < count; j++) {
                if (j == i) {
                    continue;
                }
                bool inside = false;
                for (int k = 0; k < 15 && !inside; k++) {
                    inside = sc_pinhole_project(&cam, bodies[15 * j + k], 480, 270, &x, &y) && x >= 0 && x <= 480 && y >= 0 && y <= 270;
                }
                if (inside && others++ == 0) {
                    first_fan = i, first_other = j, first_focus = focus;
                }
            }
        }
    }
    CHECK(off_middle == 0, "every fan's head is in the middle of his close-up at every focus (%d off)", off_middle);
    CHECK(others == 0, "no other fan enters a close-up (%d; the first fan %d in fan %d's at %g)", others, first_other, first_fan, first_focus);
    sc_pinhole close = sc_camera_crew_on(&figures[85], 1);
    float x, y;
    bool risen = sc_pinhole_project(&close, add3(sc_scene(sc_figure_head(&figures[85])), V(0, 0.25f, 0)), 480, 270, &x, &y) && y > 10;
    CHECK(risen, "the room above fan 85's head at the closest focus (y %g)", y);
    free(bodies);
    sc_session_free(&s);
}

// MARK: SessionTests.theJumbotronDrawsTheFansThoughtFromTheFirstReelTick

static void the_board_draws_the_fans_thought_from_the_first_reel_tick(void) {
    board b;
    if (!board_open(&b, 0)) {
        return;
    }
    sc_shot first, shifted, early, before, revealed;
    sc_shot_init(&first), sc_shot_init(&shifted), sc_shot_init(&early), sc_shot_init(&before), sc_shot_init(&revealed);
    CHECK(!sc_crew_shot(&b.context, &b.s.snapshot, &first), "no close-up before a fan is featured");
    while (!sc_ride_live(&b.s.snapshot) && b.s.snapshot.tick < 3000) {
        sc_session_advance(&b.s);
    }
    const sc_incident *live = sc_ride_live(&b.s.snapshot);
    CHECK(live != NULL, "a live request before tick 3000");
    if (!live) {
        board_close(&b);
        return;
    }
    sc_incident inc = *live;
    CHECK(sc_crew_shot(&b.context, &b.s.snapshot, &first), "the close-up from the first live tick (%d)", b.s.snapshot.tick);
    // The close-up draws the fan's own variant: shirt and accent panels from that person's recipe.
    const sc_cast_member *member = sc_crowd_cast_member(&b.people.cast, inc.figure);
    const sc_person *person = member ? sc_cast_person(b.package, member->role, member->variant) : NULL;
    int torsos = 0, own = 0;
    for (int i = 0; person && i < first.count; i++) {
        if (first.pieces[i].part != SC_SHOT_PART_TORSO) {
            continue;
        }
        const float *shirt = person->colours[FC_PAINT_SHIRT], *accent = person->colours[FC_PAINT_ACCENT];
        torsos++;
        own += sc_paint_equal(first.pieces[i].paint, sc_paint_make(shirt[0], shirt[1], shirt[2])) ||
               sc_paint_equal(first.pieces[i].paint, sc_paint_make(accent[0], accent[1], accent[2]));
    }
    CHECK(torsos > 0 && own == torsos, "the torso in the fan's own shirt and accent (%d of %d pieces)", own, torsos);
    // His face in his own colours over his head (the collectible's eyes are its own ink), the thought over his head and
    // torso, every piece farthest first.
    int head_at = -1, last_body = -1, first_thought = -1, eyes = 0, unpainted = 0, over = 0, order = 0;
    const sc_paint doll_ink = sc_paint_make(0.06, 0.06, 0.08);
    for (int i = 0; person && i < first.count; i++) {
        const sc_shot_piece *q = &first.pieces[i];
        const float *ink = person->colours[FC_PAINT_INK], *skin = person->colours[FC_PAINT_SKIN];
        bool his_eye = q->part == SC_SHOT_PART_PUPIL && sc_paint_equal(q->paint, sc_paint_make(ink[0], ink[1], ink[2]));
        head_at = q->part == SC_SHOT_PART_HEAD ? i : head_at;
        eyes += his_eye;
        unpainted += (q->part == SC_SHOT_PART_PUPIL && !his_eye && !sc_paint_equal(q->paint, doll_ink)) ||
                     (q->part == SC_SHOT_PART_HEAD && !sc_paint_equal(q->paint, sc_paint_make(skin[0], skin[1], skin[2])));
        over += (his_eye || q->part == SC_SHOT_PART_MOUTH) && head_at < 0;
        last_body = q->part == SC_SHOT_PART_HEAD || q->part == SC_SHOT_PART_TORSO ? i : last_body;
        first_thought = first_thought < 0 && (q->part == SC_SHOT_PART_THOUGHT_BUBBLE || q->part == SC_SHOT_PART_THOUGHT_SYMBOL) ? i : first_thought;
        order += i > 0 && first.pieces[i - 1].depth < q->depth;
    }
    CHECK(eyes == 2 && unpainted == 0 && over == 0 && head_at >= 0, "his pupils in his ink, his head in his skin, the face drawn over the head (%d eyes)", eyes);
    CHECK(first_thought > last_body, "the thought over his head and torso");
    CHECK(order == 0, "the pieces farthest first");
    CHECK(count_of(&first, SC_SHOT_PART_DOLL) > 0 && count_of(&first, SC_SHOT_PART_DOLL_HEAD) > 0, "the collectible in his hand");
    bool lit = b.s.snapshot.ride.lit;
    CHECK((count_of(&first, SC_SHOT_PART_GLOW) > 0) == lit, "the collectible's glow while the ride lights it (%d)", lit);
    const sc_seating_group *group = sc_venue_group(&b.people.venue, inc.figure);
    CHECK((group && group->companion_count > 0) == (count_of(&first, SC_SHOT_PART_NEIGHBOUR) > 0), "his companions behind him");
    // The head is one contour round the jaw with the nose inside it (chapter 21): its outline's box is centred.
    float box[4];
    const int head[1] = {SC_SHOT_PART_HEAD};
    bool any = box_of(&first, head, 1, box);
    float mx = (box[0] + box[1]) / 2, my = (box[2] + box[3]) / 2;
    CHECK(any && fabsf(mx - 240) < 1.5f && my > 135, "the head's box centred across the picture, below its middle (%g, %g)", mx, my);
    CHECK(count_of(&first, SC_SHOT_PART_THOUGHT_BUBBLE) > 0 && count_of(&first, SC_SHOT_PART_THOUGHT_SYMBOL) > 0, "the cloud and its symbols");
    ticks(&b.s, 3);
    CHECK(sc_crew_shot(&b.context, &b.s.snapshot, &shifted) && !same_parts(&first, &shifted, SC_SHOT_PART_THOUGHT_SYMBOL), "the symbols move with the reel");
    // Both samples are after camera focus settles, isolating the reel's motion.
    ticks(&b.s, inc.beep + 100 - b.s.snapshot.tick);
    bool e = sc_crew_shot(&b.context, &b.s.snapshot, &early);
    ticks(&b.s, inc.start - 1 - b.s.snapshot.tick);
    bool f = sc_crew_shot(&b.context, &b.s.snapshot, &before);
    CHECK(e && f && same_parts(&early, &before, SC_SHOT_PART_HEAD) && same_parts(&early, &before, SC_SHOT_PART_TORSO),
          "the head and torso stay still through the spin");
    ticks(&b.s, 1);
    bool r = sc_crew_shot(&b.context, &b.s.snapshot, &revealed);
    CHECK(r && same_parts(&revealed, &before, SC_SHOT_PART_HEAD), "the head stays at the reveal");
    CHECK(r && same_parts(&revealed, &before, SC_SHOT_PART_TORSO), "the request gesture stays in the arm");
    sc_thought_frame frame;
    bool shown = sc_incident_thought(&inc, b.s.snapshot.tick, &frame);
    CHECK(shown && !frame.spinning && frame.symbol == inc.symbol, "the reel stopped on the request at its start");
    sc_thought_shape shapes[SC_THOUGHT_SHAPES];
    int n = shown ? sc_thought_shapes(sc_thought_key_of(&frame), b.package->thought_style, &b.package->thought, 0, shapes) : 0, symbols = 0;
    for (int i = 0; i < n; i++) {
        symbols += shapes[i].layer == SC_THOUGHT_SYMBOL;
    }
    CHECK(count_of(&revealed, SC_SHOT_PART_THOUGHT_SYMBOL) == symbols, "every symbol shape the cloud's artwork has (%d of %d)",
          count_of(&revealed, SC_SHOT_PART_THOUGHT_SYMBOL), symbols);
    board_close(&b);

    // The collectible's tilt after the lift, stilled with reduced motion (the beep's fourth tick: seven degrees).
    board lift;
    board_open(&lift, 0);
    while (!sc_ride_live(&lift.s.snapshot) && lift.s.snapshot.tick < 3000) {
        sc_session_advance(&lift.s);
    }
    ticks(&lift.s, lift.s.snapshot.ride.incident.beep + 4 - lift.s.snapshot.tick);
    sc_shot moving, still;
    sc_shot_init(&moving), sc_shot_init(&still);
    lift.context.reduced_motion = false;
    bool m1 = sc_crew_shot(&lift.context, &lift.s.snapshot, &moving);
    lift.context.reduced_motion = true;
    bool m2 = sc_crew_shot(&lift.context, &lift.s.snapshot, &still);
    CHECK(m1 && m2 && !same_parts(&moving, &still, SC_SHOT_PART_DOLL_HEAD), "the head tilts four ticks after the lift, still with reduced motion");
    ticks(&lift.s, 30);
    lift.context.reduced_motion = false;
    m1 = sc_crew_shot(&lift.context, &lift.s.snapshot, &moving);
    lift.context.reduced_motion = true;
    m2 = sc_crew_shot(&lift.context, &lift.s.snapshot, &still);
    CHECK(m1 && m2 && same_parts(&moving, &still, SC_SHOT_PART_DOLL_HEAD), "at rest once the tilt is over");
    sc_shot_free(&moving), sc_shot_free(&still);
    board_close(&lift);

    board c;
    board_open(&c, 0);
    sc_hand hand;
    sc_hand_init(&hand, SC_HAND_RIGHT);
    play(&c.s, &hand, 3000, has_result);
    CHECK(c.s.snapshot.ride.has_last_result && c.s.snapshot.ride.last_result.result == SC_SHOT_SERVED, "the right hand serves the request");
    ticks(&c.s, 19);
    sc_shot caught, landed;
    sc_shot_init(&caught), sc_shot_init(&landed);
    bool k = sc_crew_shot(&c.context, &c.s.snapshot, &caught);
    CHECK(k && count_of(&caught, SC_SHOT_PART_HAND) > 0 && count_of(&caught, SC_SHOT_PART_DOLL) == 0 && count_of(&caught, SC_SHOT_PART_DOLL_HEAD) == 0,
          "the catching hands, the collectible put away");
    CHECK(k && count_of(&caught, SC_SHOT_PART_THOUGHT_SYMBOL) > 0, "the thought over the catch");
    // Four waves of four are in the air and nothing has landed. The Swift test also has the food drawn at this tick, but
    // the crew's camera stands 6 m out from the fan toward the field and the cannon fires from the field, so at 19 of
    // the flight's 30 ticks every piece is still behind the camera (the camera and the paths as the Swift has them);
    // the food reaches the picture before it lands.
    sc_piece_view views[SC_DELIVERY_PIECES];
    int pieces = c.s.presenter.delivery_count ? sc_presenter_pieces(&c.s.presenter, &c.s.presenter.deliveries[0], views) : 0, flying = 0;
    for (int i = 0; i < pieces; i++) {
        flying += views[i].kind == SC_PIECE_TRAVELLING;
    }
    CHECK(k && flying == 16 && count_of(&caught, SC_SHOT_PART_MARK) == 0, "four waves of four in the air, no marks yet (%d flying)", flying);
    int traces_before = count_of(&caught, SC_SHOT_PART_TRACE);
    int seen = -1;
    for (int t = 19; t < SC_DELIVERY_MARK_AGE && seen < 0; t++) {
        if (sc_crew_shot(&c.context, &c.s.snapshot, &caught) && count_of(&caught, SC_SHOT_PART_HOT_DOG) > 0 && count_of(&caught, SC_SHOT_PART_MARK) == 0) {
            seen = t;
        }
        if (seen < 0) {
            ticks(&c.s, 1);
        }
    }
    CHECK(seen >= 0, "the food on the board before it lands (from %d ticks)", seen);
    ticks(&c.s, SC_DELIVERY_MARK_AGE - (seen >= 0 ? seen : SC_DELIVERY_MARK_AGE));
    bool l = sc_crew_shot(&c.context, &c.s.snapshot, &landed);
    CHECK(l && count_of(&landed, SC_SHOT_PART_MARK) > 0 && count_of(&landed, SC_SHOT_PART_HOT_DOG) > 0, "his marks and the food on him once the last wave lands");
    // Field's constructed sausages and ribbons are chains: their links draw as traces, without outlines.
    CHECK(l && count_of(&landed, SC_SHOT_PART_TRACE) > traces_before + 16, "the food's chain links as traces (%d, %d before)",
          count_of(&landed, SC_SHOT_PART_TRACE), traces_before);
    board_close(&c);
    sc_shot *all[] = {&first, &shifted, &early, &before, &revealed, &caught, &landed};
    for (size_t i = 0; i < sizeof all / sizeof all[0]; i++) {
        sc_shot_free(all[i]);
    }
}

// MARK: SessionTests.thoughtBubblesFitTheCrewPictureAtEverySeatAndFocus

static void thought_bubbles_fit_the_crew_picture_at_every_seat_and_focus(void) {
    static const int at[5] = {0, 45, 90, 299, 300};
    for (int which = 0; which < 2; which++) {
        board b;
        if (!board_open(&b, which)) {
            continue;
        }
        sc_snapshot snapshot = b.s.snapshot;
        sc_shot shot;
        sc_shot_init(&shot);
        int bad = 0, fan = -1, tick = -1, drawn = 0, seats = b.s.parameters.stands.seats;
        const char *why = "";
        for (int i = 0; i < b.s.game.figure_count; i++) {
            snapshot.ride.has_incident = true;
            snapshot.ride.incident = incident(0, i, sc_garden_contains(&b.s.parameters.ride.garden, i, seats), SC_SYMBOL_HOT_DOG, 300, 360);
            for (int k = 0; k < 5; k++) {
                snapshot.tick = at[k];
                const char *wrong = NULL;
                if (!sc_crew_shot(&b.context, &snapshot, &shot)) {
                    wrong = "no close-up";
                } else {
                    drawn++;
                    float box[4];
                    const int cloud[2] = {SC_SHOT_PART_THOUGHT_BUBBLE, SC_SHOT_PART_THOUGHT_SYMBOL};
                    const int face[3] = {SC_SHOT_PART_HEAD, SC_SHOT_PART_PUPIL, SC_SHOT_PART_MOUTH};
                    if (!box_of(&shot, cloud, 2, box) || !(box[0] > 2 && box[1] < 478 && box[2] > 2 && box[3] < 268)) {
                        wrong = "the cloud leaves the picture";
                    } else if (!box_of(&shot, face, 3, box) || !(box[0] > 0 && box[1] < 480 && box[2] > 0 && box[3] < 270)) {
                        wrong = "the face leaves the picture";
                    } else {
                        bool torso = false;
                        for (int p = 0; p < shot.count && !torso; p++) {
                            for (int q = 0; shot.pieces[p].part == SC_SHOT_PART_TORSO && q < shot.pieces[p].count && !torso; q++) {
                                torso = shot.pieces[p].points[q].y > 0 && shot.pieces[p].points[q].y < 270;
                            }
                        }
                        wrong = torso ? NULL : "no torso in the picture";
                    }
                }
                if (wrong && bad++ == 0) {
                    fan = i, tick = at[k], why = wrong;
                }
            }
        }
        CHECK(bad == 0 && drawn == 5 * b.s.game.figure_count, "%s: the cloud, the face and the torso fit every seat's close-up at every focus (%d bad, "
                                                              "the first fan %d at %d: %s)",
              package_ids[which], bad, fan, tick, why);
        sc_shot_free(&shot);
        board_close(&b);
    }
}

static void question_fits_the_fan_half(int which) {
    board b;
    if (!board_open(&b, which)) {
        return;
    }
    sc_shot shot;
    sc_shot_init(&shot);
    const sc_snapshot *s = &b.s.snapshot;
    int fit = 0;
    for (int fan = 0; fan < b.people.figure_count; fan++) {
        const int parts[] = {SC_SHOT_PART_THOUGHT_BUBBLE, SC_SHOT_PART_THOUGHT_SYMBOL, SC_SHOT_PART_HEAD};
        float box[4];
        if (sc_question_fan_shot(&b.context, s, fan, &shot) && count_of(&shot, SC_SHOT_PART_HEAD) > 0 &&
            count_of(&shot, SC_SHOT_PART_THOUGHT_BUBBLE) > 0 && count_of(&shot, SC_SHOT_PART_THOUGHT_SYMBOL) == 2 &&
            box_of(&shot, parts, 3, box) && box[0] > 123 && box[1] < 357 && box[2] > 0 && box[3] < SC_CREW_H) {
            fit++;
        }
    }
    CHECK(fit == b.people.figure_count && fit > 0, "%s: the question and face clear the split-screen divider at every seat (%d of %d)",
          package_ids[which], fit, b.people.figure_count);
    CHECK(!s->ride.has_incident && !sc_crew_shot(&b.context, s, &shot), "a question does not start a request");
    CHECK(!sc_question_fan_shot(&b.context, s, -1, &shot) && !sc_question_fan_shot(&b.context, s, b.people.figure_count, &shot) && shot.count == 0,
          "an unknown questioner leaves no picture");
    sc_shot_free(&shot);
    board_close(&b);
}

// Check real pose changes as well as the framing sweep above. A request used to drop the left hand
// to the lap, taking the pedestal below the bottom edge while the right arm waved.
static void the_collectible_stays_in_the_request_picture(int which) {
    board b;
    if (!board_open(&b, which)) {
        return;
    }
    sc_snapshot s = b.s.snapshot;
    int *crowd = calloc((size_t)s.crowd_count, sizeof *crowd);
    s.crowd = crowd;
    s.ride.has_incident = true;
    sc_shot spin, reveal;
    sc_shot_init(&spin);
    sc_shot_init(&reveal);
    const int doll[] = {SC_SHOT_PART_DOLL, SC_SHOT_PART_DOLL_HEAD};
    const int hands[] = {SC_SHOT_PART_HAND}, head[] = {SC_SHOT_PART_HEAD};
    int checked = 0, stable = 0, framed = 0, clear = 0, beside = 0;
    for (int i = 0; crowd && i < s.crowd_count; i++) {
        s.ride.incident = incident(0, i, sc_garden_contains(&b.s.parameters.ride.garden, i, b.s.parameters.stands.seats), SC_SYMBOL_HOT_DOG, 300, 360);
        s.tick = 299;
        crowd[i] = SC_CROWD_THINKING;
        bool before = sc_crew_shot(&b.context, &s, &spin);
        s.tick++;
        crowd[i] = SC_CROWD_WANTING_HOT_DOG;
        bool after = sc_crew_shot(&b.context, &s, &reveal);
        crowd[i] = SC_CROWD_SEATED;
        float toy[4], grip[4], face[4];
        if (!before || !after || !count_of(&reveal, SC_SHOT_PART_DOLL) || !count_of(&reveal, SC_SHOT_PART_DOLL_HEAD) ||
            count_of(&reveal, SC_SHOT_PART_HAND) < 2 || !box_of(&reveal, doll, 2, toy) || !box_of(&reveal, hands, 1, grip) ||
            !box_of(&reveal, head, 1, face)) {
            continue;
        }
        checked++;
        stable += same_parts(&spin, &reveal, SC_SHOT_PART_DOLL) && same_parts(&spin, &reveal, SC_SHOT_PART_DOLL_HEAD) &&
                  same_parts(&spin, &reveal, SC_SHOT_PART_HEAD) && same_parts(&spin, &reveal, SC_SHOT_PART_TORSO) &&
                  !same_parts(&spin, &reveal, SC_SHOT_PART_HAND);
        framed += toy[0] > 0 && toy[1] < SC_CREW_W && toy[2] > 0 && toy[3] < SC_CREW_H &&
                  grip[0] > 0 && grip[1] < SC_CREW_W && grip[2] > 0 && grip[3] < SC_CREW_H;
        beside += face[1] < toy[0];
        // Both the fan and the miniature whistle. The fan's mouth should be wholly above or beside the miniature.
        for (int j = 0; j < reveal.count; j++) {
            const sc_shot_piece *piece = &reveal.pieces[j];
            if (piece->part != SC_SHOT_PART_MOUTH || !piece->count) {
                continue;
            }
            bool outside = true;
            for (int k = 0; k < piece->count; k++) {
                outside = outside && (piece->points[k].y < toy[2] || piece->points[k].x < toy[0]);
            }
            if (outside) {
                clear++;
                break;
            }
        }
    }
    CHECK(checked == b.people.figure_count && stable == checked, "%s: the hand signals while the collectible stays put (%d/%d)",
          package_ids[which], stable, checked);
    CHECK(framed == checked && clear == checked, "%s: both hands and the miniature fit (%d/%d) with the fan's mouth clear (%d)",
          package_ids[which], framed, checked, clear);
    if (which == 1) {
        CHECK(beside == checked, "shapes: the square miniature sits beside the fan's face (%d/%d)", beside, checked);
    }
    sc_shot_free(&spin);
    sc_shot_free(&reveal);
    free(crowd);
    board_close(&b);
}

// MARK: The marks, the arrivals and the phone on the board

static int fired_hot_dog_recipient(const sc_snapshot *s) {
    for (int e = 0; e < s->ride.event_count; e++) {
        const sc_ride_event *ev = &s->ride.events[e];
        if (ev->kind == SC_EVENT_FIRED && ev->item == SC_ITEM_HOT_DOG && ev->figure >= 0) {
            return ev->figure;
        }
    }
    return -1;
}

/// PersonTests.marksFollowOneIndividualThroughEveryViewAndPlayAgainClearsThem: the crew shows the recipient's marks.
static void the_crew_shot_shows_the_recipients_marks(void) {
    board b;
    if (!board_open(&b, 0)) {
        return;
    }
    sc_hand hand;
    sc_hand_init(&hand, SC_HAND_RIGHT);
    play(&b.s, &hand, 3000, has_result);
    int recipient = fired_hot_dog_recipient(&b.s.snapshot);
    ticks(&b.s, SC_DELIVERY_MARK_AGE);
    sc_mark marks[SC_RESIDUE_MAX_MARKS];
    sc_shot shot;
    sc_shot_init(&shot);
    bool drawn = sc_crew_shot(&b.context, &b.s.snapshot, &shot);
    CHECK(recipient >= 0 && sc_residue_marks(&b.s.presenter.residue, recipient, marks) > 0 && drawn && count_of(&shot, SC_SHOT_PART_MARK) > 0,
          "the recipient's marks on the board (fan %d)", recipient);
    sc_shot_free(&shot);
    board_close(&b);
}

/// Hot dog pieces drawn as outlines: the parts' contours, without the boxes' faces.
static int outlined_food(const sc_shot *shot) {
    int n = 0;
    for (int i = 0; i < shot->count; i++) {
        n += shot->pieces[i].part == SC_SHOT_PART_HOT_DOG && shot->pieces[i].count != 4;
    }
    return n;
}

/// ViewTests.presentationRebuildsTheSameFromAnyTickAndRewindsCleanly: reduced motion keeps every arrival on the board.
/// The Swift compares every hot dog piece; a falling box that spins can turn a face edge-on to the crew's camera, which
/// the still box does not (Field's constructed bun has one), so the pieces compared are the parts' outlines, and the
/// boxes' faces are only held to be drawn.
static void reduced_motion_keeps_every_arrival_on_the_board(void) {
    board b;
    if (!board_open(&b, 0)) {
        return;
    }
    sc_hand hand;
    sc_hand_init(&hand, SC_HAND_RIGHT);
    play(&b.s, &hand, 3000, has_result);
    sc_shot moving, still;
    sc_shot_init(&moving), sc_shot_init(&still);
    int drawn = 0, apart = 0, unequal = 0, t0 = b.s.snapshot.tick;
    for (int k = 0; k < SC_DELIVERY_CLEANUP_AGE + 4; k++) {
        sc_shot_context c = b.context;
        bool m = sc_crew_shot(&c, &b.s.snapshot, &moving);
        c.reduced_motion = true;
        bool r = sc_crew_shot(&c, &b.s.snapshot, &still);
        apart += m != r;
        if (m && r) {
            int faces_moving = count_of(&moving, SC_SHOT_PART_HOT_DOG) - outlined_food(&moving);
            int faces_still = count_of(&still, SC_SHOT_PART_HOT_DOG) - outlined_food(&still);
            unequal += outlined_food(&moving) != outlined_food(&still) || (faces_moving > 0) != (faces_still > 0);
            drawn++;
        }
        ticks(&b.s, 1);
    }
    CHECK(apart == 0 && unequal == 0 && drawn > 0 && b.s.snapshot.tick > t0,
          "every arrival is drawn on the board with reduced motion (%d apart, %d unequal, %d drawn)",
          apart, unequal, drawn);
    sc_shot_free(&moving), sc_shot_free(&still);
    board_close(&b);
}

/// PhoneTests: the same person as in the stands, one head, both hands on the phone. Each Field hand is drawn as its palm,
/// the fingers in the palm's contour, and its own thumb (chapter 23).
static void the_fan_shot_holds_the_phone_in_both_hands(void) {
    board b;
    if (!board_open(&b, 0)) {
        return;
    }
    // Cameras.crewFan: from 10 m turning in on the visitor, 6 m once he is on his phone.
    ticks(&b.s, 3906 - b.s.snapshot.tick);
    sc_pinhole cam;
    const sc_figure *fan = &b.s.game.figures[153];
    double fx = sc_fixed_to_double(fan->x), fz = sc_fixed_to_double(fan->z), away[2] = {0, 0};
    for (int k = 0; k < 2; k++) {
        bool on = sc_camera_crew_fan(&b.s.snapshot, b.s.game.figures, b.s.game.figure_count, &b.s.parameters, &cam);
        double dx = (double)cam.position.x - fx, dz = -(double)cam.position.z - fz;
        away[k] = on ? sqrt(dx * dx + dz * dz) : -1;
        ticks(&b.s, k == 0 ? 3995 - b.s.snapshot.tick : 0);
    }
    const sc_interlude_snapshot *in = &b.s.snapshot.ride.interlude;
    double focus = (double)sc_smoothstep(1.0 / (double)b.s.parameters.ride.interlude.turn_ticks);
    CHECK(fabs(away[0] - (10 - 4 * focus)) < 1e-3 && fabs(away[1] - 6) < 1e-3, "the crew turns in from 10 m to 6 m (%g, %g)", away[0], away[1]);
    (void)in;
    ticks(&b.s, 4055 - b.s.snapshot.tick);
    sc_shot shot;
    sc_shot_init(&shot);
    bool drawn = sc_live_fan_shot(&b.context, &b.s.snapshot, &shot);
    // The fan's coverage only while the crew covers him (RideRig.liveShot).
    sc_snapshot elsewhere = b.s.snapshot;
    elsewhere.ride.pitcher.crew = SC_CREW_PITCHER;
    sc_shot none;
    sc_shot_init(&none);
    CHECK(!sc_live_fan_shot(&b.context, &elsewhere, &none) && sc_fan_shot(&b.context, &elsewhere, &none), "no fan coverage while the crew is on the pitcher");
    sc_shot_free(&none);
    CHECK(b.s.snapshot.ride.interlude.has_on && sc_interlude_is_browsing(&b.s.snapshot.ride.interlude.on), "fan 153 browsing at 4055");
    CHECK(drawn && count_of(&shot, SC_SHOT_PART_PHONE) >= 1 && count_of(&shot, SC_SHOT_PART_HEAD) == 1 && count_of(&shot, SC_SHOT_PART_TORSO) > 0 &&
              count_of(&shot, SC_SHOT_PART_HAND) == 4,
          "the phone, one head, the torso and four hand pieces (%d, %d, %d, %d)", count_of(&shot, SC_SHOT_PART_PHONE), count_of(&shot, SC_SHOT_PART_HEAD),
          count_of(&shot, SC_SHOT_PART_TORSO), count_of(&shot, SC_SHOT_PART_HAND));
    sc_shot_free(&shot);
    board_close(&b);
}

/// RevisionThreeReleaseTests.theWorkedControlReadsTheSameWithEitherPackage: the phone, then his marks, on the board.
static void the_phone_and_the_marks_reach_the_board_in_either_package(void) {
    for (int which = 0; which < 2; which++) {
        board b;
        if (!board_open(&b, which)) {
            continue;
        }
        sc_shot shot;
        sc_shot_init(&shot);
        bool phone = false, marks = false, fan = false;
        while (b.s.snapshot.tick < 4463) {
            if (b.s.snapshot.tick == 4414) {
                sc_session_done(&b.s);
            }
            sc_session_advance(&b.s);
            if (b.s.snapshot.tick == 3995) {
                phone = sc_live_fan_shot(&b.context, &b.s.snapshot, &shot) && count_of(&shot, SC_SHOT_PART_PHONE) > 0;
                // Shapes' phone is Look.phoneBox: the crew, in front of him, sees its case, his screen toward his face.
                int screens = 0;
                for (int i = 0; i < shot.count; i++) {
                    screens += shot.pieces[i].part == SC_SHOT_PART_PHONE && sc_paint_equal(shot.pieces[i].paint, b.package->board.phone_screen);
                }
                CHECK(b.package->constructed_props || screens == 0, "%s: the phone's case toward the crew", package_ids[which]);
            } else if (b.s.snapshot.tick == 4463) {
                bool has;
                sc_alarm_result r;
                fan = b.s.snapshot.ride.interlude.has_on && b.s.snapshot.ride.interlude.on.fan == 153 &&
                      sc_ride_jumbotron(&b.s.snapshot, &b.s.parameters, &has, &r) == SC_BOARD_FAN;
                marks = sc_live_fan_shot(&b.context, &b.s.snapshot, &shot) && count_of(&shot, SC_SHOT_PART_MARK) > 0;
            }
        }
        CHECK(phone, "%s: the phone on the board at 3995", package_ids[which]);
        CHECK(fan && marks, "%s: his marks on the board at 4463, the crew on him", package_ids[which]);
        sc_shot_free(&shot);
        board_close(&b);
    }
}

// MARK: The result on the board

static void the_board_holds_the_result_for_its_while(void) {
    // SessionTests.theJumbotronHoldsTheRevealedThoughtAndDeliveryResult.
    sc_stadium_parameters p = stadium();
    sc_session s;
    sc_session_init(&s, &p);
    sc_hand hand;
    sc_hand_init(&hand, SC_HAND_RIGHT);
    play(&s, &hand, 3000, has_result);
    sc_incident inc = s.snapshot.ride.incident;
    sc_alarm_result result = s.snapshot.ride.last_result, on;
    bool has;
    sc_alarm_result carried;
    CHECK(result.result == SC_SHOT_SERVED && s.snapshot.tick == inc.start + 20, "served at the reveal's 20th tick (%d at %d, the reveal at %d)", result.result,
          s.snapshot.tick, inc.start);
    int shows = sc_ride_jumbotron(&s.snapshot, &s.parameters, &has, &carried);
    CHECK(shows == SC_BOARD_CREW && has && same_result(&carried, &result), "the crew's programme carries the result");
    CHECK(sc_ride_result_on_jumbotron(&s.snapshot, &s.parameters, &on) && same_result(&on, &result) && sc_shot_success(result.result),
          "the result on the board, a check");
    ticks(&s, SC_INCIDENT_CREW_CATCH - 1);
    shows = sc_ride_jumbotron(&s.snapshot, &s.parameters, &has, &carried);
    CHECK(shows == SC_BOARD_CREW && has && same_result(&carried, &result), "the crew's programme for the catch's while");
    ticks(&s, 1);
    shows = sc_ride_jumbotron(&s.snapshot, &s.parameters, &has, &carried);
    CHECK(shows == SC_BOARD_RESULT && has && same_result(&carried, &result), "then the result's programme");
    ticks(&s, s.parameters.ride.alarm.result_shown - SC_INCIDENT_CREW_CATCH - 1);
    CHECK(sc_ride_result_on_jumbotron(&s.snapshot, &s.parameters, &on) && same_result(&on, &result), "the result on the board to the last tick of its while");
    ticks(&s, 1);
    CHECK(!sc_ride_result_on_jumbotron(&s.snapshot, &s.parameters, &on), "and gone after it");
    sc_session_free(&s);

    // SessionTests.theCrewsPictureAndTheResultsWhile.
    sc_session_init(&s, &p);
    while (!sc_ride_live(&s.snapshot) && s.snapshot.tick < 3000) {
        sc_session_advance(&s);
    }
    const sc_incident *live = sc_ride_live(&s.snapshot);
    if (live) {
        const sc_figure *fan = &s.game.figures[live->figure];
        sc_ground c = sc_field_centre();
        double to_x = sc_fixed_to_double(c.x) - sc_fixed_to_double(fan->x), to_z = sc_fixed_to_double(c.z) - sc_fixed_to_double(fan->z);
        sc_pinhole wide;
        bool w = sc_camera_crew(&s.snapshot, s.game.figures, s.game.figure_count, &wide);
        sc_v3f head = sc_scene(sc_figure_head(fan));
        // SceneMapping.stadium: (x, y, -z).
        double cx = (double)wide.position.x - sc_fixed_to_double(fan->x), cz = -(double)wide.position.z - sc_fixed_to_double(fan->z);
        CHECK(w && wide.target.x == head.x && wide.target.y == head.y + 0.27f && wide.target.z == head.z &&
                  fabsf(wide.position.y - (float)(sc_fixed_to_double(fan->head_y) + 0.2)) < 1e-4f,
              "the crew's target above his head, its eye 0.2 m above it");
        CHECK(w && to_x * cx + to_z * cz > 0 && fabs(sqrt(cx * cx + cz * cz) - 10) < 1e-3 && wide.fov_degrees == 16, "10 m out toward the field, 16 degrees");
        ticks(&s, 90);
        sc_pinhole close;
        bool k = sc_camera_crew(&s.snapshot, s.game.figures, s.game.figure_count, &close);
        cx = (double)close.position.x - sc_fixed_to_double(fan->x), cz = -(double)close.position.z - sc_fixed_to_double(fan->z);
        CHECK(k && fabs(sqrt(cx * cx + cz * cz) - 6) < 1e-3 && close.fov_degrees == 16, "moved in on his head and shoulders");
    }
    while (!has_result_event(&s) && s.snapshot.tick < 3000) {
        sc_session_advance(&s);
    }
    sc_alarm_result captured = s.snapshot.ride.last_result;
    shows = sc_ride_jumbotron(&s.snapshot, &s.parameters, &has, &carried);
    CHECK(live && s.snapshot.tick == 996 && captured.result == SC_SHOT_MISSED_REQUEST && shows == SC_BOARD_CREW && has && same_result(&carried, &captured),
          "the missed request at 996 on the crew's programme");
    CHECK(sc_ride_showing_result(&s.snapshot, &s.parameters) && sc_ride_result_on_jumbotron(&s.snapshot, &s.parameters, &on) && same_result(&on, &captured) &&
              !sc_shot_success(captured.result),
          "the result on the board, a cross");
    ticks(&s, s.parameters.ride.alarm.result_shown - 1);
    CHECK(sc_ride_result_on_jumbotron(&s.snapshot, &s.parameters, &on) && same_result(&on, &captured), "the last tick of its while");
    ticks(&s, 1);
    CHECK(!sc_ride_showing_result(&s.snapshot, &s.parameters) && !sc_ride_result_on_jumbotron(&s.snapshot, &s.parameters, &on), "gone after it");

    // ViewTests.aCallKeepsItsOwnClockThroughCutawaysAndResults: a result decided at 200 shows through 439.
    sc_snapshot base = s.snapshot;
    base.ride.pitcher.crew = SC_CREW_PITCHER;
    base.ride.whaley.shown = false;
    base.ride.has_incident = false;
    base.ride.jumbo.has_zoom = false;
    base.ride.interlude.has_on = false;
    base.ride.has_last_result = true;
    base.ride.last_result = (sc_alarm_result){0, 12, false, SC_SYMBOL_HOT_DOG, SC_ITEM_HOT_DOG, SC_SHOT_MISSED_REQUEST, 200, -1};
    base.ride.last_result_tick = 200;
    base.tick = 439;
    bool at_439 = sc_ride_result_on_jumbotron(&base, &s.parameters, &on);
    base.tick = 440;
    CHECK(s.parameters.ride.alarm.result_shown == 240 && at_439 && !sc_ride_result_on_jumbotron(&base, &s.parameters, &on),
          "a result decided at 200 shows through 439 and not at 440");
    sc_session_free(&s);
}

void test_shots_close_ups(void) {
    the_crews_shot_holds_the_fan_alone_from_every_seat();
    the_board_draws_the_fans_thought_from_the_first_reel_tick();
    thought_bubbles_fit_the_crew_picture_at_every_seat_and_focus();
    for (int which = 0; which < 2; which++) {
        question_fits_the_fan_half(which);
        the_collectible_stays_in_the_request_picture(which);
    }
    the_crew_shot_shows_the_recipients_marks();
    reduced_motion_keeps_every_arrival_on_the_board();
    the_fan_shot_holds_the_phone_in_both_hands();
    the_phone_and_the_marks_reach_the_board_in_either_package();
    the_board_holds_the_result_for_its_while();
}

// MARK: The projector

/// Whether q lies inside a convex polygon, or within `tol` of it.
static bool within(sc_v2f q, const sc_v2f *poly, int n, float tol) {
    float area = 0;
    for (int i = 0; i < n; i++) {
        area += poly[i].x * poly[(i + 1) % n].y - poly[(i + 1) % n].x * poly[i].y;
    }
    float sign = area >= 0 ? 1.0f : -1.0f;
    for (int i = 0; i < n; i++) {
        sc_v2f a = poly[i], b = poly[(i + 1) % n];
        float len = sqrtf((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
        if (len > 0 && sign * ((b.x - a.x) * (q.y - a.y) - (b.y - a.y) * (q.x - a.x)) / len < -tol) {
            return false;
        }
    }
    return true;
}

static float polygon_area(const sc_v2f *poly, int n) {
    float area = 0;
    for (int i = 0; i < n; i++) {
        area += poly[i].x * poly[(i + 1) % n].y - poly[(i + 1) % n].x * poly[i].y;
    }
    return fabsf(area) / 2;
}

/// A random camera looking at a point near the origin, and an orthonormal frame.
static sc_pinhole random_camera(uint64_t *seed) {
    sc_pinhole c;
    c.position = V(between(seed, -6, 6), between(seed, 0.5f, 8), between(seed, -6, 6));
    c.target = V(between(seed, -0.5f, 0.5f), between(seed, 0, 1), between(seed, -0.5f, 0.5f));
    c.fov_degrees = between(seed, 8, 60);
    return c;
}

static void random_axes(uint64_t *seed, sc_v3f *ax, sc_v3f *ay, sc_v3f *az) {
    *ax = unit3(V(between(seed, -1, 1), between(seed, -1, 1), between(seed, -1, 1)));
    sc_v3f other = V(between(seed, -1, 1), between(seed, -1, 1), between(seed, -1, 1));
    *ay = unit3(cross3(*ax, other));
    *az = cross3(*ax, *ay);
}

/// Projector.ellipsoid: the outline is the silhouette, every point of the surface inside it and its area the area the
/// surface covers, from any camera, at any size and turn.
static void the_projector_outlines_the_ellipsoid_it_sees(void) {
    uint64_t seed = 17;
    int cases = 0, outside = 0, areas = 0;
    float worst_ratio = 1;
    for (int k = 0; k < 400; k++) {
        sc_pinhole cam = random_camera(&seed);
        sc_projector p = sc_projector_make(&cam);
        sc_v3f along = sub3(cam.target, cam.position);
        sc_v3f centre = add3(add3(cam.position, mul3(along, between(&seed, 0.4f, 1.2f))), V(between(&seed, -0.2f, 0.2f), between(&seed, -0.2f, 0.2f), 0));
        sc_v3f ax, ay, az;
        random_axes(&seed, &ax, &ay, &az);
        sc_v3f radii = V(between(&seed, 0.03f, 0.6f), between(&seed, 0.03f, 0.6f), between(&seed, 0.03f, 0.6f));
        sc_v2f outline[18];
        int n = sc_projector_ellipsoid(&p, centre, ax, ay, az, radii, 18, outline);
        if (n != 18) {
            continue;
        }
        cases++;
        sc_v2f mid = {0, 0};
        for (int i = 0; i < n; i++) {
            mid.x += outline[i].x / 18, mid.y += outline[i].y / 18;
        }
        float reach = 0;
        for (int i = 0; i < n; i++) {
            reach = fmaxf(reach, hypotf(outline[i].x - mid.x, outline[i].y - mid.y));
        }
        float tol = 0.03f * reach + 0.05f;
        // The surface sampled evenly (a Fibonacci sphere), its projections hulled.
        enum { SAMPLES = 900 };
        sc_v2f seen[SAMPLES], hull[SAMPLES];
        int m = 0;
        bool out = false;
        for (int i = 0; i < SAMPLES; i++) {
            float y = 1 - 2 * ((float)i + 0.5f) / SAMPLES, r = sqrtf(fmaxf(0, 1 - y * y)), a = (float)i * 2.39996323f;
            sc_v3f u = V(r * cosf(a), y, r * sinf(a));
            sc_v3f w = add3(add3(add3(centre, mul3(ax, u.x * radii.x)), mul3(ay, u.y * radii.y)), mul3(az, u.z * radii.z));
            if (sc_projector_point(&p, w, &seen[m])) {
                out |= !within(seen[m], outline, n, tol);
                m++;
            }
        }
        outside += out;
        int h = sc_portrait_hull(seen, m, hull);
        float ratio = polygon_area(outline, n) / fmaxf(1e-6f, polygon_area(hull, h));
        // An inscribed 18-gon covers (18 / 2π) sin(2π / 18) ≈ 0.98 of its ellipse; the samples' hull a little less than all.
        areas += !(ratio > 0.96f && ratio < 1.005f);
        worst_ratio = fabsf(ratio - 0.98f) > fabsf(worst_ratio - 0.98f) ? ratio : worst_ratio;
    }
    CHECK(cases > 250 && outside == 0 && areas == 0, "the outline is the silhouette (%d cases, %d with surface outside, %d areas off, the worst ratio %g)", cases,
          outside, areas, worst_ratio);
    // From inside, or on, the surface there is no outline.
    sc_pinhole cam = {V(0, 0, 0), V(0, 0, 1), 30};
    sc_projector p = sc_projector_make(&cam);
    sc_v2f outline[18];
    CHECK(sc_projector_ellipsoid(&p, V(0, 0, 0.1f), V(1, 0, 0), V(0, 1, 0), V(0, 0, 1), V(0.5f, 0.5f, 0.5f), 18, outline) == 0, "no outline from inside");
}

/// Projector.box: the faces turned to the camera, each a convex quadrilateral round its own middle.
static void the_box_shows_the_faces_turned_to_the_camera(void) {
    uint64_t seed = 29;
    int cases = 0, wrong = 0;
    for (int k = 0; k < 400; k++) {
        sc_pinhole cam = random_camera(&seed);
        sc_projector p = sc_projector_make(&cam);
        sc_v3f centre = add3(cam.position, mul3(sub3(cam.target, cam.position), between(&seed, 0.4f, 1.2f)));
        sc_v3f ax, ay, az;
        random_axes(&seed, &ax, &ay, &az);
        sc_v3f radii = V(between(&seed, 0.03f, 0.5f), between(&seed, 0.03f, 0.5f), between(&seed, 0.03f, 0.5f));
        sc_box_face faces[6];
        int n = sc_projector_box(&p, centre, ax, ay, az, radii, faces);
        const sc_v3f out[6] = {mul3(ax, radii.x), mul3(ax, -radii.x), mul3(ay, radii.y), mul3(ay, -radii.y), mul3(az, radii.z), mul3(az, -radii.z)};
        int facing = 0;
        for (int f = 0; f < 6; f++) {
            facing += dot3(unit3(out[f]), sub3(cam.position, add3(centre, out[f]))) > 0;
        }
        bool ok = n == facing && n >= 1 && n <= 3;
        for (int f = 0; ok && f < n; f++) {
            ok = dot3(faces[f].normal, sub3(cam.position, faces[f].mid)) > 0 && fabsf(len3(faces[f].normal) - 1) < 1e-5f;
            // Convex: every corner turns the same way (a face nearly edge-on turns by next to nothing).
            const sc_v2f *q = faces[f].points;
            int left = 0, right = 0;
            for (int c = 0; c < 4; c++) {
                sc_v2f a = q[c], b = q[(c + 1) % 4], d = q[(c + 2) % 4];
                float t = (b.x - a.x) * (d.y - b.y) - (b.y - a.y) * (d.x - b.x);
                float scale = hypotf(b.x - a.x, b.y - a.y) * hypotf(d.x - b.x, d.y - b.y);
                left += t > 1e-4f * scale, right += t < -1e-4f * scale;
            }
            // Its middle projects inside it, as a point of the face does whatever the perspective.
            sc_v2f m;
            float span = fmaxf(hypotf(q[0].x - q[2].x, q[0].y - q[2].y), hypotf(q[1].x - q[3].x, q[1].y - q[3].y));
            ok = ok && !(left && right) && sc_projector_point(&p, faces[f].mid, &m) && within(m, q, 4, 1e-4f * span + 1e-4f);
        }
        cases++;
        wrong += !ok;
    }
    CHECK(wrong == 0, "every face turned to the camera, and only those, each a convex quadrilateral round its middle (%d of %d wrong)", wrong, cases);
    for (int k = 0; k < 200; k++) {
        sc_v3f n = unit3(V(between(&seed, -1, 1), between(&seed, -1, 1), between(&seed, -1, 1)));
        double facing = sc_look_light(n, n), away = sc_look_light(n, mul3(n, -between(&seed, 0.1f, 5)));
        CHECK(fabs(facing - 1) < 1e-6 && away == 0.78, "Look.light: full toward the eye, the fill alone away from it");
    }
}

/// PortraitDrawing.hull: convex, counterclockwise, holding every point, made of them.
static void the_hull_holds_its_points(void) {
    uint64_t seed = 31;
    int wrong = 0;
    for (int k = 0; k < 300; k++) {
        sc_v2f points[60], hull[60];
        int n = 3 + (int)(uniform(&seed) * 57);
        for (int i = 0; i < n; i++) {
            points[i].x = roundf(between(&seed, 0, 40)) / 2, points[i].y = roundf(between(&seed, 0, 40)) / 2;
        }
        int h = sc_portrait_hull(points, n, hull);
        bool ok = h >= 1 && h <= n;
        for (int i = 0; ok && i < h; i++) {
            sc_v2f a = hull[i], b = hull[(i + 1) % h], c = hull[(i + 2) % h];
            ok = h < 3 || (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x) > 0;
            bool member = false;
            for (int j = 0; j < n && !member; j++) {
                member = points[j].x == a.x && points[j].y == a.y;
            }
            ok = ok && member;
        }
        for (int j = 0; ok && h >= 3 && j < n; j++) {
            for (int i = 0; ok && i < h; i++) {
                sc_v2f a = hull[i], b = hull[(i + 1) % h];
                ok = (b.x - a.x) * (points[j].y - a.y) - (b.y - a.y) * (points[j].x - a.x) >= 0;
            }
        }
        wrong += !ok;
    }
    CHECK(wrong == 0, "the hull is convex, counterclockwise and holds its points (%d wrong)", wrong);
    sc_v2f two[2] = {{3, 1}, {1, 2}}, out[2];
    CHECK(sc_portrait_hull(two, 2, out) == 2 && out[0].x == 1 && out[1].x == 3, "two points come back sorted");
}

/// Cameras.portrait: the field of view widens about the same target until the points fit inside the margin, by at
/// most three times, and not at all when they already fit.
static void the_portrait_widens_until_its_points_fit(void) {
    uint64_t seed = 37;
    int wrong = 0, widened = 0;
    for (int k = 0; k < 400; k++) {
        sc_pinhole base = random_camera(&seed);
        base.fov_degrees = between(&seed, 8, 40);
        sc_v3f along = sub3(base.target, base.position), points[5];
        for (int i = 0; i < 5; i++) {
            points[i] = add3(add3(base.position, mul3(along, between(&seed, 0.6f, 1.2f))),
                             V(between(&seed, -1.5f, 1.5f), between(&seed, -1.5f, 1.5f), between(&seed, -1.5f, 1.5f)));
        }
        sc_pinhole wide = sc_camera_portrait(&base, points, 5, 6);
        bool fit = true;
        float x, y;
        for (int i = 0; i < 5; i++) {
            fit = fit && (!sc_pinhole_project(&base, points[i], 480, 270, &x, &y) || (fabsf(x - 240) <= 234 && fabsf(y - 135) <= 129));
        }
        bool same = wide.position.x == base.position.x && wide.target.x == base.target.x && wide.target.y == base.target.y;
        if (fit) {
            wrong += !(same && wide.fov_degrees == base.fov_degrees);
            continue;
        }
        widened++;
        double factor = tan((double)wide.fov_degrees * 3.141592653589793 / 360) / tan((double)base.fov_degrees * 3.141592653589793 / 360);
        bool ok = same && factor > 1 && factor <= 3.0001;
        for (int i = 0; ok && factor < 2.999 && i < 5; i++) {
            ok = !sc_pinhole_project(&wide, points[i], 480, 270, &x, &y) || (fabsf(x - 240) <= 234.01f && fabsf(y - 135) <= 129.01f);
        }
        wrong += !ok;
    }
    CHECK(wrong == 0 && widened > 50, "the portrait keeps its points inside the margin (%d wrong of %d widened)", wrong, widened);
}

// MARK: The parts

/// SupportArt.constructedChair: a pan at the standard 0.50 m or the seat, its back, side brackets to the row floor, and a
/// booster up to the seat with a foot step for a higher one.
static void the_constructed_chair_fits_its_occupant(void) {
    const sc_cast_package *pkg = test_cast_package(0);
    if (!pkg) {
        return;
    }
    const sc_person *person = &pkg->people[0][0];
    int wrong = 0;
    for (int k = 0; k <= 30; k++) {
        sc_depiction d;
        memset(&d, 0, sizeof d);
        d.person = person;
        d.skeleton = person->rest;
        d.skeleton.seatHeight = 0.3f + 0.02f * (float)k;
        sc_figure_part parts[8];
        int n = sc_constructed_chair(&d, &pkg->board.seat, parts, 8);
        float floor = -d.skeleton.seatHeight, pan_top = fminf(0, floor + 0.5f);
        bool booster = pan_top < -0.02f, step = booster && d.skeleton.seatHeight > 0.56f;
        bool ok = n == 4 + booster + step && strcmp(parts[0].name, "seat-pan") == 0 && strcmp(parts[1].name, "seat-back") == 0 &&
                  strcmp(parts[2].name, "seat-bracket") == 0 && strcmp(parts[3].name, "seat-bracket") == 0 && parts[0].shape == 0 && parts[1].shape == 0;
        ok = ok && fabsf(parts[0].centre.y + parts[0].radii.y - pan_top) < 1e-6f && parts[2].centre.x == -parts[3].centre.x;
        for (int b = 2; ok && b < 4; b++) {
            ok = parts[b].shape == 1 && fabsf(parts[b].centre.y - parts[b].radii.y - floor) < 1e-5f && sc_paint_equal(parts[b].paint, pkg->board.seat.frame);
        }
        if (ok && booster) {
            ok = strcmp(parts[4].name, "seat-booster") == 0 && fabsf(parts[4].centre.y + parts[4].radii.y) < 1e-6f &&
                 fabsf(parts[4].centre.y - parts[4].radii.y - pan_top) < 1e-6f && sc_paint_equal(parts[4].paint, pkg->board.seat.cushion);
        }
        if (ok && step) {
            ok = strcmp(parts[5].name, "seat-step") == 0 && fabsf(parts[5].centre.y - parts[5].radii.y - floor) < 1e-6f &&
                 fabsf(parts[5].centre.y + parts[5].radii.y - (floor + d.skeleton.seatHeight - 0.46f)) < 1e-6f;
        }
        wrong += !ok;
    }
    CHECK(wrong == 0, "the constructed chair's pan, back, brackets, booster and step fit every seat height (%d wrong)", wrong);
}

/// ItemArt.parts: the hot dog's two bun halves, filling and stripe, the bun, the mustard's bottle and cap, in the
/// package's style and paints; the library's parts where the props are constructed.
static void the_items_are_the_packages(void) {
    for (int which = 0; which < 2; which++) {
        const sc_cast_package *pkg = test_cast_package(which);
        if (!pkg) {
            continue;
        }
        const sc_board_looks *l = &pkg->board;
        static const int items[3] = {SC_ITEM_HOT_DOG, SC_ITEM_BUN, SC_ITEM_MUSTARD};
        for (int i = 0; i < 3; i++) {
            sc_figure_part parts[96];
            int n = sc_item_parts(pkg, items[i], parts, 96);
            if (pkg->constructed_props) {
                fc_part library[96];
                int prop = i == 0 ? SC_BOARD_HOT_DOG : i == 1 ? SC_BOARD_BUN : SC_BOARD_MUSTARD;
                int m = sc_board_prop_parts(prop, false, library, 96);
                bool same = n == m && n > 0;
                for (int k = 0; same && k < n; k++) {
                    same = strcmp(parts[k].name, library[k].name) == 0 && sc_paint_equal(parts[k].paint, sc_prop_paint(l, prop, library[k].slot));
                }
                CHECK(same, "%s: the constructed %s is the library's, painted by slot", package_ids[which], sc_board_prop_names[prop]);
                continue;
            }
            int shape = l->item_style == SC_STYLE_ROUNDED ? 0 : 1, want = i == 0 ? 4 : i == 1 ? 1 : 2;
            bool ok = n == want;
            for (int k = 0; ok && k < n; k++) {
                ok = parts[k].shape == shape;
            }
            if (ok && i == 0) {
                ok = sc_paint_equal(parts[0].paint, l->bun) && sc_paint_equal(parts[1].paint, l->bun) && sc_paint_equal(parts[2].paint, l->filling) &&
                     sc_paint_equal(parts[3].paint, l->stripe) && parts[0].centre.z == -parts[1].centre.z && parts[3].centre.y > parts[2].centre.y;
            } else if (ok && i == 2) {
                ok = sc_paint_equal(parts[0].paint, l->stripe) && sc_paint_equal(parts[1].paint, l->filling) && parts[1].centre.y > parts[0].radii.y;
            }
            CHECK(ok, "%s: item %d's parts in its style and paints", package_ids[which], i);
        }
    }
}

static bool same_part(const sc_figure_part *a, const fc_part *b) {
    const float *c = b->centre, *r = b->radii;
    return strcmp(a->name, b->name) == 0 && a->shape == b->shape && a->centre.x == c[0] && a->centre.y == c[1] && a->centre.z == c[2] &&
           a->radii.x == r[0] && a->radii.y == r[1] && a->radii.z == r[2];
}

static bool same_strip(const fc_face_strip *a, const fc_face_strip *b) {
    return strcmp(a->name, b->name) == 0 && a->paint == b->paint && a->upperCount == b->upperCount && a->lowerCount == b->lowerCount &&
           memcmp(a->upper, b->upper, sizeof(float) * 3 * (size_t)a->upperCount) == 0 && memcmp(a->lower, b->lower, sizeof(float) * 3 * (size_t)a->lowerCount) == 0;
}

/// CollectibleArt on the board: at rest the world's (the baked collectible's body, head, eyes and mouth); lit, a glow;
/// tilted, the head turning about its pivot with the body still.
static void the_boards_collectible_is_the_worlds(void) {
    for (int which = 0; which < 2; which++) {
        const sc_cast_package *pkg = test_cast_package(which);
        if (!pkg) {
            continue;
        }
        bool constructed = pkg->constructed_props, rounded = pkg->board.collectible_style == SC_STYLE_ROUNDED;
        sc_collectible_model *m = malloc(sizeof *m), *tilted = malloc(sizeof *tilted);
        int mouths_off = 0;
        for (int signal = 0; signal < 6; signal++) {
            sc_collectible_model_make(pkg, signal, 0, false, m);
            fc_face_strip want[2];
            int n = sc_collectible_mouth(constructed, rounded, signal, want);
            bool same = n == m->strip_count;
            for (int k = 0; same && k < n; k++) {
                same = same_strip(&m->strips[k], &want[k]);
            }
            mouths_off += !same;
        }
        CHECK(mouths_off == 0, "%s: the board's collectible wears the world's mouth for every signal (%d off)", package_ids[which], mouths_off);
        sc_collectible_model_make(pkg, FC_SIGNAL_HAPPY, 0, false, m);
        fc_part pupils[2];
        sc_collectible_pupils(constructed, rounded, pupils);
        int seen = 0, glow = 0;
        bool pupils_same = true;
        for (int i = 0; i < m->count; i++) {
            if (strcmp(m->parts[i].name, "pupil") == 0) {
                pupils_same = pupils_same && seen < 2 && same_part(&m->parts[i], &pupils[seen]);
                seen++;
            }
            glow += strcmp(m->parts[i].name, "doll-glow") == 0;
        }
        CHECK(pupils_same && seen == 2 && glow == 0, "%s: the world's pupils, and no glow unlit", package_ids[which]);
        if (constructed) {
            fc_part body[64], head[64];
            int nb = sc_collectible_body_parts(false, body, 64), nh = sc_collectible_head_parts(head, 64), b = 0, h = 0;
            bool same = true;
            for (int i = 0; i < m->count; i++) {
                const char *name = m->parts[i].name;
                bool heads = strcmp(name, "doll-head") == 0 || strcmp(name, "doll-cap") == 0 || strcmp(name, "doll-jaw") == 0 ||
                             strcmp(name, "doll-hair") == 0 || strcmp(name, "doll-brim") == 0 || strcmp(name, "doll-neck") == 0 ||
                             strcmp(name, "doll-ear") == 0 || strcmp(name, "doll-nose") == 0;
                if (heads) {
                    same = same && h < nh && same_part(&m->parts[i], &head[h++]);
                } else if (strncmp(name, "doll-", 5) == 0) {
                    same = same && b < nb && same_part(&m->parts[i], &body[b++]);
                }
            }
            CHECK(same && b == nb && h == nh, "the constructed scorekeeper's body and head are the baked ones (%d of %d, %d of %d)", b, nb, h, nh);
        } else {
            // The Revision 1 miniature: its head 0.085 across at (0, 0.25, 0), the cap above it, the pedestal under the body.
            const sc_figure_part *head = NULL, *cap = NULL, *base = NULL;
            for (int i = 0; i < m->count; i++) {
                head = strcmp(m->parts[i].name, "doll-head") == 0 ? &m->parts[i] : head;
                cap = strcmp(m->parts[i].name, "doll-cap") == 0 ? &m->parts[i] : cap;
                base = strcmp(m->parts[i].name, "doll-base") == 0 ? &m->parts[i] : base;
            }
            CHECK(head && cap && base && head->centre.y == 0.25f && head->radii.x == 0.085f && cap->centre.y > head->centre.y && base->centre.y < head->centre.y &&
                      sc_paint_equal(head->paint, pkg->board.collectible_head) && head->shape == (rounded ? 0 : 1),
                  "%s: the Revision 1 miniature's head, cap and pedestal", package_ids[which]);
        }
        // Lit: the glow, in the package's lit colour; the Revision 1 head lit too.
        sc_collectible_model_make(pkg, FC_SIGNAL_HAPPY, 0, true, m);
        const sc_figure_part *glow_part = NULL, *head = NULL;
        for (int i = 0; i < m->count; i++) {
            glow_part = strcmp(m->parts[i].name, "doll-glow") == 0 ? &m->parts[i] : glow_part;
            head = strcmp(m->parts[i].name, "doll-head") == 0 ? &m->parts[i] : head;
        }
        CHECK(glow_part && head && sc_paint_equal(glow_part->paint, pkg->board.collectible_lit) && glow_part->shape == 0 &&
                  glow_part->radii.x == head->radii.y * 1.7f && sc_paint_equal(head->paint, constructed ? head->paint : pkg->board.collectible_lit),
              "%s: lit, the glow round the head", package_ids[which]);
        // Tilted: the head's parts keep their distance from the pivot; the body's parts stay.
        sc_collectible_model_make(pkg, FC_SIGNAL_HAPPY, 0, false, m);
        sc_collectible_model_make(pkg, FC_SIGNAL_HAPPY, sc_collectible_tilt(4), false, tilted);
        sc_figure_part body_parts[SC_COLLECTIBLE_PARTS];
        int nb = 0;
        if (constructed) {
            fc_part library[SC_COLLECTIBLE_PARTS];
            int n = sc_board_prop_parts(SC_BOARD_COLLECTIBLE_BODY, false, library, SC_COLLECTIBLE_PARTS);
            for (int i = 0; i < n; i++) {
                body_parts[nb++] = sc_figure_part_from(&library[i], sc_paint_make(0, 0, 0));
            }
        }
        float pivot_y = 0.15f;
        for (int i = 0; i < nb; i++) {
            pivot_y = strcmp(body_parts[i].name, "doll-collar") == 0 ? body_parts[i].centre.y + body_parts[i].radii.y : pivot_y;
        }
        sc_v3f pivot = V(0, pivot_y, 0);
        bool turned = m->count == tilted->count, moved = false;
        for (int i = 0; turned && i < m->count; i++) {
            const char *name = m->parts[i].name;
            bool still = strcmp(name, "doll-base") == 0 || strcmp(name, "doll-body") == 0 || (constructed && i < nb && strcmp(name, "doll-neck") != 0);
            float before = len3(sub3(m->parts[i].centre, pivot)), after = len3(sub3(tilted->parts[i].centre, pivot));
            turned = still ? (m->parts[i].centre.x == tilted->parts[i].centre.x && m->parts[i].centre.y == tilted->parts[i].centre.y)
                           : fabsf(before - after) < 1e-5f;
            moved |= !still && m->parts[i].centre.x != tilted->parts[i].centre.x;
        }
        CHECK(turned && moved, "%s: the head turns about the pivot, the body stays", package_ids[which]);
        bool neck = false;
        for (int i = 0; i < m->count; i++) {
            neck |= strcmp(m->parts[i].name, "doll-neck") == 0 && m->parts[i].centre.x != tilted->parts[i].centre.x;
        }
        CHECK(neck, "%s: the neck turns with the head", package_ids[which]);
        free(m), free(tilted);
    }
}

// MARK: The picture

/// RideRig.CrewShot's painter's order: farthest first, pieces at the same depth in the order they were made.
static void the_pieces_are_drawn_farthest_first(void) {
    sc_shot shot;
    sc_shot_init(&shot);
    const float depths[7] = {1, 3, 2, 3, 1, 5, 2};
    for (int i = 0; i < 7; i++) {
        sc_shot_piece *p = sc_shot_add(&shot, SC_SHOT_PART_LIMB, sc_paint_make(0, 0, 0), 1, depths[i]);
        p->athlete = i;
    }
    sc_shot_sort(&shot);
    static const int order[7] = {5, 1, 3, 2, 6, 0, 4};
    bool ok = shot.count == 7;
    for (int i = 0; ok && i < 7; i++) {
        ok = shot.pieces[i].athlete == order[i];
    }
    CHECK(ok, "farthest first, ties in the order made");
    CHECK(sc_paint_equal(sc_paint_lit(sc_paint_make(0.5, 0.9, 0.1), 1.2), sc_paint_make(0.5 * 1.2, 1, 0.1 * 1.2)), "Paint.lit stops at 1");
    sc_shot_free(&shot);
    for (int flat = 0; flat < SC_SHOT_PARTS; flat++) {
        bool want = flat == SC_SHOT_PART_THOUGHT_BUBBLE || flat == SC_SHOT_PART_THOUGHT_SYMBOL || flat == SC_SHOT_PART_PUPIL || flat == SC_SHOT_PART_MOUTH ||
                    flat == SC_SHOT_PART_MARK || flat == SC_SHOT_PART_BADGE || flat == SC_SHOT_PART_NEIGHBOUR_FACE || flat == SC_SHOT_PART_WEAR;
        CHECK(sc_shot_part_flat(flat) == want, "Part.isFlat for %s", sc_shot_part_names[flat]);
    }
}

/// RideRig.backdrop: the tier behind the fan, the garden's seats, the wall above the stands, at 0.8.
static void the_backdrop_is_the_fans_tier(void) {
    sc_stadium_parameters p = stadium();
    const sc_paint tiers[3] = {sc_paint_make(0.15, 0.35, 0.55), sc_paint_make(0.2, 0.42, 0.62), sc_paint_make(0.25, 0.5, 0.7)};
    int wrong = 0, gardens = 0, walls = 0;
    for (int i = 0; i < 3 * p.stands.seats; i++) {
        int row = i / p.stands.seats;
        bool garden = sc_garden_contains(&p.ride.garden, i, p.stands.seats);
        sc_paint want = row + 1 < 3 ? (garden ? sc_paint_make(0.95, 0.55, 0.1) : tiers[row + 1]) : sc_paint_make(0.35, 0.35, 0.35);
        gardens += garden && row + 1 < 3, walls += row + 1 >= 3;
        wrong += !sc_paint_equal(sc_shot_backdrop(&p, i), sc_paint_lit(want, 0.8));
    }
    CHECK(wrong == 0 && gardens > 0 && walls > 0, "each fan's backdrop (%d wrong)", wrong);
}

/// The board's looks as each package states them (display.portrait's outline, the supports, the food, the phone, the
/// collectible and the marks' colours).
static void the_board_looks_are_the_packages(void) {
    const sc_cast_package *field = test_cast_package(0), *shapes = test_cast_package(1);
    if (!field || !shapes) {
        return;
    }
    CHECK(field->board.outline == 1 && shapes->board.outline == 2, "the close-up's outline weight: 1 for Field, 2 for Shapes");
    CHECK(sc_paint_equal(field->board.correct, sc_paint_make(0.2, 0.7, 0.3)) && sc_paint_equal(field->board.incorrect, sc_paint_make(0.86, 0.2, 0.18)) &&
              sc_paint_equal(shapes->board.correct, sc_paint_make(0.58, 0.82, 0.22)),
          "the result marks' colours from signal.correct and signal.incorrect");
    sc_board_looks none = sc_board_looks_default();
    CHECK(sc_paint_equal(none.correct, sc_paint_make(0.204, 0.78, 0.349)) && sc_paint_equal(none.incorrect, sc_paint_make(1, 0.231, 0.188)) &&
              none.outline == 1 && sc_paint_equal(none.phone_back, sc_paint_make(0.1, 0.1, 0.12)),
          "without a package: SwiftUI's green and red, outline 1, Look.phone");
    CHECK(field->board.seat.style == SC_STYLE_ROUNDED && shapes->board.seat.style == SC_STYLE_STACKED && shapes->board.collectible_style == SC_STYLE_STACKED,
          "the supports' and the collectible's styles");
    int slots = 0;
    for (int b = 0; b < SC_BOARD_PROPS; b++) {
        slots += field->board.props[b].count;
        CHECK(shapes->board.props[b].count == 0, "Shapes has no constructed %s", sc_board_prop_names[b]);
    }
    CHECK(field->constructed_props && slots > 0, "Field's constructed props carry their slots' paints (%d)", slots);
}

/// The outline starts where the Swift starts it: for a ball straight ahead of a level camera, beside its middle.
static void the_outline_starts_where_the_swift_starts_it(void) {
    sc_pinhole cam = {V(0, 1, 0), V(0, 1, 10), 30};
    sc_projector p = sc_projector_make(&cam);
    sc_v2f outline[18], middle;
    int n = sc_projector_ellipsoid(&p, V(0, 1, 5), V(1, 0, 0), V(0, 1, 0), V(0, 0, 1), V(0.5f, 0.5f, 0.5f), 18, outline);
    bool seen = sc_projector_point(&p, V(0, 1, 5), &middle);
    CHECK(n == 18 && seen && fabsf(outline[0].y - middle.y) < 0.01f && fabsf(outline[0].x - middle.x) > 10, "the first point level with the middle (%g, %g)",
          outline[0].x - middle.x, outline[0].y - middle.y);
    CHECK(n == 18 && fabsf(outline[9].y - middle.y) < 0.01f && (outline[0].x - middle.x) * (outline[9].x - middle.x) < 0, "half way round, the other side");
}

/// The first Field child's plain shirt has one outline and a contrasting collar at the same depth.
/// Check the contours against the actual 3D body in this pose, independently of the portrait's hull builder.
static bool plain_shirt_matches(const sc_depiction *d, const sc_projector *p, const sc_figure_part *chest, const sc_shot_piece *piece) {
    const sc_shot_piece *collar = piece + 1;
    const float *accent = d->person->colours[FC_PAINT_ACCENT];
    float depth = sc_projector_depth(p, chest->centre) - 0.6f * fmaxf(chest->radii.x, chest->radii.z);
    if (d->person->look.pattern != FC_PATTERN_PLAIN || piece->part != SC_SHOT_PART_TORSO || collar->part != SC_SHOT_PART_TRACE ||
        piece->depth != depth || collar->depth != depth || piece->light != 1 || collar->light != 1 || !sc_paint_equal(piece->paint, chest->paint) ||
        !sc_paint_equal(collar->paint, sc_paint_make(accent[0], accent[1], accent[2])) || piece->count < 3 || collar->count < 3) {
        return false;
    }
    fc_part parts[SC_DEPICTION_PARTS];
    int joints[SC_DEPICTION_PARTS];
    int n = sc_depiction_parts(d, parts, SC_DEPICTION_PARTS, joints);
    sc_person_batches body = {0};
    sc_person_body(d->person, parts, n, joints, false, &body);
    bool matched[2][SC_SHOT_POINTS] = {{false}}, ok = true;
    int front = 0;
    for (int i = 0; i < body.count; i++) {
        const sc_person_batch *b = &body.batch[i];
        for (uint32_t j = 0; j < b->vertex_count; j++) {
            if (b->joints[j] != SC_JOINT_SPINE) {
                continue;
            }
            const float *v = b->positions + 3 * j;
            sc_v3f at = V(v[0], v[1], v[2]), delta = sub3(at, chest->centre);
            sc_v2f q;
            if (!sc_projector_point(p, at, &q) || !within(q, piece->points, piece->count, 0.001f)) {
                ok = false;
                continue;
            }
            // The front of both collar rings is visible from the test camera. The far edge may be hidden.
            if (b->paint == FC_PAINT_ACCENT && fabsf(dot3(delta, chest->ax)) < 1e-5f && dot3(delta, chest->az) < -0.01f) {
                front++;
                bool found = false;
                for (int k = 0; k < collar->count; k++) {
                    sc_v2f a = collar->points[k];
                    found |= fabsf(q.x - a.x) < 0.001f && fabsf(q.y - a.y) < 0.001f;
                }
                ok = ok && found;
            }
            for (int layer = 0; layer <= (b->paint == FC_PAINT_ACCENT); layer++) {
                for (int k = 0; k < piece[layer].count; k++) {
                    sc_v2f a = piece[layer].points[k];
                    matched[layer][k] |= fabsf(q.x - a.x) < 0.001f && fabsf(q.y - a.y) < 0.001f;
                }
            }
        }
    }
    sc_person_batches_free(&body);
    for (int layer = 0; layer < 2; layer++) {
        for (int k = 0; k < piece[layer].count; k++) {
            ok = ok && matched[layer][k];
        }
    }
    return ok && front >= 2 && polygon_area(collar->points, collar->count) > 0;
}

/// A curved stripe can be concave. Count the edges crossing a ray from the sample to the right.
static bool inside_stripe(sc_v2f q, const sc_shot_piece *piece) {
    bool inside = false;
    for (int i = 0; i < piece->count; i++) {
        sc_v2f a = piece->points[i], b = piece->points[(i + 1) % piece->count];
        if ((a.y > q.y) != (b.y > q.y) && q.x < a.x + (q.y - a.y) * (b.x - a.x) / (b.y - a.y)) {
            inside = !inside;
        }
    }
    return inside;
}

/// On the board, a single hull over both ends of the home stripe would paint across the player's number.
static void the_home_band_stops_before_the_number(void) {
    const sc_cast_package *pkg = test_cast_package(0);
    if (!pkg) {
        return;
    }
    const sc_person *player = &pkg->people[SC_ROLE_PITCHER][0];
    sc_depiction d = {.person = player, .skeleton = player->rest};
    sc_frame frame = {V(0, 0, 0), V(1, 0, 0), V(0, 1, 0), V(0, 0, 1)};
    sc_v3f hip = V(d.skeleton.hip[0], d.skeleton.hip[1], d.skeleton.hip[2]);
    sc_v3f neck = V(d.skeleton.neck[0], d.skeleton.neck[1], d.skeleton.neck[2]);
    sc_v3f centre = add3(hip, mul3(sub3(neck, hip), 0.65f));
    for (int rear = 0; rear <= 1; rear++) {
        sc_pinhole cam = {add3(centre, V(0, 0, rear ? 4 : -4)), centre, 30};
        sc_projector p = sc_projector_make(&cam);
        sc_shot shot;
        sc_shot_init(&shot);
        sc_portrait_person(&d, &frame, &p, NULL, 0, SC_SUBJECT_ATHLETE, &shot);
        sc_v2f q;
        bool projected = sc_projector_point(&p, centre, &q), painted = false;
        int patches = 0;
        for (int i = 0; projected && i < shot.count; i++) {
            const sc_shot_piece *piece = shot.pieces + i;
            if (piece->part == SC_SHOT_PART_TRACE) {
                painted |= inside_stripe(q, piece);
                patches++;
            }
        }
        CHECK(projected && patches > 1 && painted == !rear, "home stripe seen from the %s (%d patches, centre %d)",
              rear ? "back" : "front", patches, painted);
        sc_shot_free(&shot);
    }
}

/// PortraitDrawing.person, piece by piece: each ellipsoid at its centre's distance less 0.6 of its reach (and 0.02 more for
/// a pupil), each box face at its middle's, the jaw in the head's contour and the fingers in the hand's, the mouth 0.03
/// nearer than its first upper point.
static void the_person_is_drawn_as_portrait_drawing_draws_one(void) {
    for (int which = 0; which < 2; which++) {
        const sc_cast_package *pkg = test_cast_package(which);
        if (!pkg) {
            continue;
        }
        const sc_person *person = &pkg->people[0][0];
        sc_depiction d;
        memset(&d, 0, sizeof d);
        d.person = person;
        d.skeleton = person->rest;
        d.state.pose = FC_POSE_SEATED, d.state.signal = FC_SIGNAL_TONGUE_OUT;
        sc_frame frame;
        frame.origin = V(0, 0, 0), frame.x = V(1, 0, 0), frame.y = V(0, 1, 0), frame.z = V(0, 0, 1);
        sc_pinhole cam = {V(0.3f, 0.9f, -2.5f), V(0, 0.6f, 0), 30};
        sc_projector p = sc_projector_make(&cam);
        sc_shot shot;
        sc_shot_init(&shot);
        sc_portrait_person(&d, &frame, &p, NULL, 0, SC_SUBJECT_SPECTATOR, &shot);
        sc_figure_part parts[SC_DEPICTION_PARTS];
        int n = sc_person_figure_parts(&d, parts, SC_DEPICTION_PARTS), at = 0, wrong = 0, merged = 0;
        for (int i = 0; i < n; i++) {
            const sc_figure_part *q = &parts[i];
            if (!person->stacked && sc_shirt_part(q->name)) {
                if (strcmp(q->name, "chest") == 0) {
                    wrong += at + 1 >= shot.count || !plain_shirt_matches(&d, &p, q, &shot.pieces[at]);
                    at += 2;
                }
                continue;
            }
            bool joins = q->shape == 0 && (strcmp(q->name, "jaw") == 0 || strcmp(q->name, "fingers") == 0);
            bool owned = false;
            for (int j = 0; joins && j < i; j++) {
                owned |= parts[j].shape == 0 && strcmp(parts[j].name, strcmp(q->name, "jaw") == 0 ? "head" : "hand") == 0;
            }
            if (joins && owned) {
                merged++;
                continue;
            }
            int kind = sc_portrait_part(q->name, SC_SUBJECT_SPECTATOR);
            float bias = kind == SC_SHOT_PART_PUPIL ? 0.02f : 0;
            if (q->shape == 0) {
                float reach = fmaxf(q->radii.x, fmaxf(q->radii.y, q->radii.z));
                sc_v2f outline[18];
                if (sc_projector_ellipsoid(&p, q->centre, q->ax, q->ay, q->az, q->radii, 18, outline) == 0) {
                    continue;
                }
                wrong += at >= shot.count || shot.pieces[at].part != kind || shot.pieces[at].depth != sc_projector_depth(&p, q->centre) - reach * 0.6f - bias ||
                         !sc_paint_equal(shot.pieces[at].paint, q->paint);
                at++;
            } else {
                sc_box_face faces[6];
                int nf = sc_projector_box(&p, q->centre, q->ax, q->ay, q->az, q->radii, faces);
                for (int f = 0; f < nf; f++, at++) {
                    wrong += at >= shot.count || shot.pieces[at].part != kind || shot.pieces[at].depth != sc_projector_depth(&p, faces[f].mid) - bias ||
                             shot.pieces[at].light != sc_look_light(faces[f].normal, sub3(cam.position, faces[f].mid));
                }
            }
        }
        fc_face_strip strips[4];
        int ns = sc_person_mouth(person, &d.skeleton, d.state.signal, strips, 4);
        for (int i = 0; i < ns; i++, at++) {
            const float *u = strips[i].upper[0], *colour = person->colours[strips[i].paint];
            wrong += at >= shot.count || shot.pieces[at].part != SC_SHOT_PART_MOUTH || shot.pieces[at].count != strips[i].upperCount + strips[i].lowerCount ||
                     shot.pieces[at].depth != sc_projector_depth(&p, V(u[0], u[1], u[2])) - 0.03f ||
                     !sc_paint_equal(shot.pieces[at].paint, sc_paint_make(colour[0], colour[1], colour[2]));
        }
        // Field's rounded people merge their jaws and fingers; Shapes' blocks have none to merge.
        CHECK(wrong == 0 && at == shot.count && (person->stacked || merged > 0) && ns == 2,
              "%s: every piece where PortraitDrawing puts it (%d wrong, %d of %d, %d merged, %d strips)",
              package_ids[which], wrong, at, shot.count, merged, ns);
        sc_shot_free(&shot);
    }
}

/// PortraitContext.outline: the package's number, 1 without one, bounded to 0.5...3.
static void the_outline_weight_is_bounded(void) {
    sc_json *big = sc_json_double(5), *small = sc_json_double(0.1), *two = sc_json_double(2), *word = sc_json_string("thick");
    CHECK(sc_portrait_outline(big) == 3 && sc_portrait_outline(small) == 0.5f && sc_portrait_outline(two) == 2 && sc_portrait_outline(NULL) == 1 &&
              sc_portrait_outline(word) == 1,
          "the outline weight from 0.5 to 3, 1 by default");
    sc_json_free(big), sc_json_free(small), sc_json_free(two), sc_json_free(word);
}

/// PortraitContext.support: the constructed venue's chair for a seated person where the venue is constructed (Field
/// r2), the package's chair otherwise, and the wheelchair for its occupant either way.
static void the_support_is_the_packages(void) {
    for (int which = 0; which < 2; which++) {
        const sc_cast_package *pkg = test_cast_package(which);
        if (!pkg) {
            continue;
        }
        const sc_person *person = &pkg->people[0][0];
        for (int wheelchair = 0; wheelchair < 2; wheelchair++) {
            sc_depiction d;
            memset(&d, 0, sizeof d);
            d.person = person;
            d.skeleton = person->rest;
            d.wheelchair = wheelchair;
            sc_figure_part parts[64];
            int n = sc_portrait_support(pkg, &d, parts, 64), brackets = 0, wheels = 0, sides = 0;
            for (int i = 0; i < n; i++) {
                brackets += strcmp(parts[i].name, "seat-bracket") == 0;
                wheels += strcmp(parts[i].name, "wheel") == 0;
                sides += strcmp(parts[i].name, "seat-side") == 0 || strcmp(parts[i].name, "seat-pedestal") == 0;
            }
            bool want_constructed = !wheelchair && pkg->constructed_venue;
            CHECK(n > 0 && (brackets > 0) == want_constructed && (wheels > 0) == (bool)wheelchair && (sides > 0) == (!wheelchair && !want_constructed),
                  "%s: the %s's support (%d parts)", package_ids[which], wheelchair ? "wheelchair" : "seat", n);
        }
    }
}

/// The cloud's bubbles' sides in the picture: drawn by sc_cloud_pieces (`moved`), or projected where they are.
static void cloud_sides(const sc_cast_package *pkg, const sc_projector *p, sc_v3f anchor, bool moved, float *lo, float *hi) {
    sc_thought_frame frame = {SC_SYMBOL_HOT_DOG, SC_SYMBOL_HOT_DOG, 1, false};
    *lo = INFINITY, *hi = -INFINITY;
    if (moved) {
        sc_shot shot;
        sc_shot_init(&shot);
        sc_cloud_pieces(&frame, anchor, pkg, p, &shot);
        for (int i = 0; i < shot.count; i++) {
            for (int k = 0; shot.pieces[i].part == SC_SHOT_PART_THOUGHT_BUBBLE && k < shot.pieces[i].count; k++) {
                *lo = fminf(*lo, shot.pieces[i].points[k].x), *hi = fmaxf(*hi, shot.pieces[i].points[k].x);
            }
        }
        sc_shot_free(&shot);
        return;
    }
    sc_v3f right, up;
    sc_ride_billboard(anchor, p->camera.position, &right, &up);
    sc_thought_shape shapes[SC_THOUGHT_SHAPES];
    int n = sc_thought_shapes(sc_thought_key_of(&frame), pkg->thought_style, &pkg->thought, 0, shapes);
    for (int i = 0; i < n; i++) {
        for (int k = 0; shapes[i].layer == SC_THOUGHT_BUBBLE && k < shapes[i].count; k++) {
            sc_v2f q;
            if (sc_projector_point(p, add3(add3(anchor, mul3(right, shapes[i].points[k].x)), mul3(up, shapes[i].points[k].y)), &q)) {
                *lo = fminf(*lo, q.x), *hi = fmaxf(*hi, q.x);
            }
        }
    }
}

/// RideRig.cloudPieces: a cloud that would leave the picture sideways moves inward to 4 points from that side (the move
/// measured at the anchor, the trail kept at it); one inside the picture stays where it is.
static void the_cloud_moves_inward_at_the_sides(void) {
    const sc_cast_package *pkg = test_cast_package(0);
    if (!pkg) {
        return;
    }
    sc_pinhole cam = {V(0, 1, 0), V(0, 1, 10), 16};
    sc_projector p = sc_projector_make(&cam);
    for (int side = -1; side <= 1; side += 2) {
        // The anchor whose unmoved cloud reaches the given point from that side, found by halving (the camera's right is
        // -x, so the anchor moves the cloud left as x grows).
        const float reach[3] = {-30, 2, 7};
        for (int r = 0; r < 3; r++) {
            float target = side < 0 ? reach[r] : SC_CREW_W - reach[r], a = -2, b = 2;
            for (int k = 0; k < 60; k++) {
                float x = (a + b) / 2, lo, hi;
                cloud_sides(pkg, &p, V(x, 1, 6), false, &lo, &hi);
                float edge = side < 0 ? lo : hi;
                if (edge > target) {
                    a = x;
                } else {
                    b = x;
                }
            }
            sc_v3f anchor = V((a + b) / 2, 1, 6);
            float lo0, hi0, lo, hi;
            cloud_sides(pkg, &p, anchor, false, &lo0, &hi0);
            cloud_sides(pkg, &p, anchor, true, &lo, &hi);
            float edge = side < 0 ? lo : hi, want = side < 0 ? 4 : SC_CREW_W - 4;
            bool ok = r == 2 ? (lo == lo0 && hi == hi0) : r == 1 ? fabsf(edge - want) < 0.5f : fabsf(edge - want) < 4;
            CHECK(ok, "the cloud reaching %g points %s: drawn from %g to %g (unmoved %g to %g)", reach[r], side < 0 ? "from the left" : "from the right", lo,
                  hi, lo0, hi0);
        }
    }
}

void test_shots_portraits(void) {
    the_person_is_drawn_as_portrait_drawing_draws_one();
    the_home_band_stops_before_the_number();
    the_outline_starts_where_the_swift_starts_it();
    the_outline_weight_is_bounded();
    the_support_is_the_packages();
    the_cloud_moves_inward_at_the_sides();
    the_projector_outlines_the_ellipsoid_it_sees();
    the_box_shows_the_faces_turned_to_the_camera();
    the_hull_holds_its_points();
    the_portrait_widens_until_its_points_fit();
    the_constructed_chair_fits_its_occupant();
    the_items_are_the_packages();
    the_boards_collectible_is_the_worlds();
    the_pieces_are_drawn_farthest_first();
    the_backdrop_is_the_fans_tier();
    the_board_looks_are_the_packages();
}

// MARK: The canvas

static float alpha_at(const sc_canvas *c, int x, int y) { return c->pixels[((size_t)y * (size_t)c->w + (size_t)x) * 4 + 3]; }

static const float *pixel_at(const sc_canvas *c, int x, int y) { return &c->pixels[((size_t)y * (size_t)c->w + (size_t)x) * 4]; }

static double alpha_sum(const sc_canvas *c) {
    double sum = 0;
    for (int y = 0; y < c->h; y++) {
        for (int x = 0; x < c->w; x++) {
            sum += alpha_at(c, x, y);
        }
    }
    return sum;
}

static void fill_white(sc_canvas *c, const sc_v2f *points, int n) {
    sc_canvas_paint white = sc_canvas_solid(sc_rgba_make(1, 1, 1, 1));
    sc_canvas_fill(c, points, &n, 1, &white);
}

static void rectangle(float x0, float y0, float x1, float y1, sc_v2f out[4]) {
    out[0] = (sc_v2f){x0, y0}, out[1] = (sc_v2f){x1, y0}, out[2] = (sc_v2f){x1, y1}, out[3] = (sc_v2f){x0, y1};
}

static void the_canvas_covers_exact_areas(void) {
    sc_canvas c;
    CHECK(sc_canvas_init(&c, 64, 48), "a canvas");
    const sc_rgba none = sc_rgba_make(0, 0, 0, 0);
    sc_v2f r[4];
    sc_canvas_clear(&c, none);
    rectangle(10, 8, 30, 20, r);
    fill_white(&c, r, 4);
    int wrong = 0;
    for (int y = 0; y < 48; y++) {
        for (int x = 0; x < 64; x++) {
            float want = x >= 10 && x < 30 && y >= 8 && y < 20 ? 1 : 0;
            wrong += fabsf(alpha_at(&c, x, y) - want) > 1e-6f;
        }
    }
    CHECK(wrong == 0, "a rectangle on pixel edges covers its pixels and no others (%d wrong)", wrong);
    // On fractions: each edge pixel covered by its share, a corner by the product.
    sc_canvas_clear(&c, none);
    rectangle(10.25f, 8.5f, 30.75f, 20.125f, r);
    fill_white(&c, r, 4);
    CHECK(fabsf(alpha_at(&c, 10, 12) - 0.75f) < 1e-5f && fabsf(alpha_at(&c, 30, 12) - 0.75f) < 1e-5f && fabsf(alpha_at(&c, 20, 8) - 0.5f) < 1e-5f &&
              fabsf(alpha_at(&c, 20, 20) - 0.125f) < 1e-5f && fabsf(alpha_at(&c, 10, 8) - 0.375f) < 1e-5f && alpha_at(&c, 20, 12) == 1,
          "edge pixels covered by their share (%g %g %g %g %g)", alpha_at(&c, 10, 12), alpha_at(&c, 30, 12), alpha_at(&c, 20, 8), alpha_at(&c, 20, 20),
          alpha_at(&c, 10, 8));
    // Triangles: the coverage adds up to the area, whichever way round.
    uint64_t seed = 41;
    int off = 0;
    double worst = 0;
    for (int k = 0; k < 300; k++) {
        sc_v2f t[3];
        for (int i = 0; i < 3; i++) {
            t[i].x = between(&seed, 1, 63), t[i].y = between(&seed, 1, 47);
        }
        sc_canvas_clear(&c, none);
        fill_white(&c, t, 3);
        double area = fabs((double)(t[1].x - t[0].x) * (t[2].y - t[0].y) - (double)(t[2].x - t[0].x) * (t[1].y - t[0].y)) / 2;
        double gap = fabs(alpha_sum(&c) - area);
        worst = gap > worst ? gap : worst;
        off += gap > 2e-3 * area + 2e-3;
    }
    CHECK(off == 0, "a triangle's coverage is its area (%d off, the worst by %g)", off, worst);
    // Off the canvas: a shape across an edge covers the canvas's part of it, and one beyond it nothing.
    const float across[4][4] = {{-10, 5, 10, 15}, {54, 5, 74, 15}, {5, -10, 15, 10}, {5, 40, 15, 60}};
    for (int k = 0; k < 4; k++) {
        sc_canvas_clear(&c, none);
        rectangle(across[k][0], across[k][1], across[k][2], across[k][3], r);
        fill_white(&c, r, 4);
        double want = k < 2 ? 100 : k == 2 ? 100 : 80;
        CHECK(fabs(alpha_sum(&c) - want) < 1e-3, "across the canvas's edge, its part covered (%g of %g)", alpha_sum(&c), want);
    }
    sc_canvas_clear(&c, none);
    rectangle(-30, -30, -1, 50, r);
    fill_white(&c, r, 4);
    rectangle(70, -30, 90, 50, r);
    fill_white(&c, r, 4);
    CHECK(alpha_sum(&c) == 0, "beyond the canvas, nothing");
    // A long sliver across the whole canvas from beyond both sides.
    sc_canvas_clear(&c, none);
    sc_v2f sliver[4] = {{-100, 10}, {200, 14}, {200, 16}, {-100, 12}};
    fill_white(&c, sliver, 4);
    CHECK(fabs(alpha_sum(&c) - 2 * 64) < 1e-2, "a sliver across the canvas covers its height times the width (%g)", alpha_sum(&c));
    sc_canvas_free(&c);
}

static void the_canvas_fills_by_the_nonzero_rule(void) {
    sc_canvas c;
    sc_canvas_init(&c, 64, 64);
    const sc_rgba none = sc_rgba_make(0, 0, 0, 0);
    sc_v2f two[8];
    int counts[2] = {4, 4};
    sc_canvas_paint white = sc_canvas_solid(sc_rgba_make(1, 1, 1, 1));
    // The inner square the other way round is a hole; the same way round, filled (the winding is two).
    rectangle(4, 4, 44, 44, two);
    sc_v2f inner[4];
    rectangle(14, 14, 34, 34, inner);
    for (int i = 0; i < 4; i++) {
        two[4 + i] = inner[3 - i];
    }
    sc_canvas_clear(&c, none);
    sc_canvas_fill(&c, two, counts, 2, &white);
    CHECK(alpha_at(&c, 24, 24) == 0 && alpha_at(&c, 8, 8) == 1 && fabs(alpha_sum(&c) - (1600 - 400)) < 1e-3, "an opposite inner contour is a hole");
    for (int i = 0; i < 4; i++) {
        two[4 + i] = inner[i];
    }
    sc_canvas_clear(&c, none);
    sc_canvas_fill(&c, two, counts, 2, &white);
    CHECK(alpha_at(&c, 24, 24) == 1 && fabs(alpha_sum(&c) - 1600) < 1e-3, "a same-way inner contour is filled once");
    // A pentagram: its centre wound twice, filled as the non-zero rule fills it (the even-odd rule would leave it empty).
    sc_v2f star[5];
    for (int i = 0; i < 5; i++) {
        float a = -1.5707963f + (float)i * 2 * 2.5132741f;
        star[i].x = 32 + 28 * cosf(a), star[i].y = 32 + 28 * sinf(a);
    }
    sc_canvas_clear(&c, none);
    fill_white(&c, star, 5);
    CHECK(alpha_at(&c, 32, 32) == 1 && alpha_at(&c, 32, 8) == 1, "the pentagram's centre and tips");
    // A contour with a point that is not finite is left out; the others are drawn.
    two[1].x = NAN;
    sc_canvas_clear(&c, none);
    sc_canvas_fill(&c, two, counts, 2, &white);
    CHECK(alpha_at(&c, 24, 24) == 1 && alpha_at(&c, 8, 8) == 0, "a contour that is not finite is left out");
    sc_canvas_free(&c);
}

static void the_canvas_strokes_with_miters_and_round_ends(void) {
    sc_canvas c;
    sc_canvas_init(&c, 160, 160);
    const sc_rgba none = sc_rgba_make(0, 0, 0, 0);
    sc_canvas_paint white = sc_canvas_solid(sc_rgba_make(1, 1, 1, 1));
    // An open line with butt ends: its length times its width.
    sc_v2f line[2] = {{20, 50}, {120, 50}};
    sc_canvas_clear(&c, none);
    sc_canvas_stroke(&c, line, 2, false, 2, false, &white);
    CHECK(fabs(alpha_sum(&c) - 200) < 1e-3 && alpha_at(&c, 19, 50) == 0 && alpha_at(&c, 120, 50) == 0, "butt ends: 100 by 2 (%g)", alpha_sum(&c));
    // Round ends add a disc.
    sc_canvas_clear(&c, none);
    sc_canvas_stroke(&c, line, 2, false, 2, true, &white);
    CHECK(alpha_sum(&c) > 200 + 3.0 && alpha_sum(&c) < 200 + 3.15 && alpha_at(&c, 19, 50) > 0.5f, "round ends: a disc's area more (%g)", alpha_sum(&c));
    // A closed square with miter joins fills its corners: (100 + 4)² - (100 - 4)².
    sc_v2f square[4];
    rectangle(30, 30, 130, 130, square);
    sc_canvas_clear(&c, none);
    sc_canvas_stroke(&c, square, 4, true, 8, false, &white);
    CHECK(fabs(alpha_sum(&c) - (108.0 * 108 - 92.0 * 92)) < 0.05 && alpha_at(&c, 26, 26) == 1, "mitred corners (%g)", alpha_sum(&c));
    // Round joins leave the outer corners round.
    sc_canvas_clear(&c, none);
    sc_canvas_stroke(&c, square, 4, true, 8, true, &white);
    double band = 108.0 * 108 - 92.0 * 92, corners = 4 * (16 - 3.14159265 * 16 / 4);
    CHECK(fabs(alpha_sum(&c) - (band - corners)) < 1.5 && alpha_at(&c, 26, 26) < 0.05f, "round corners (%g of %g)", alpha_sum(&c), band - corners);
    // Past the miter limit of 10 a sharp corner is bevelled: nothing beyond the bevel.
    sc_v2f spike[3] = {{20, 140}, {140, 130}, {20, 120}};
    sc_canvas_clear(&c, none);
    sc_canvas_stroke(&c, spike, 3, false, 4, false, &white);
    CHECK(alpha_at(&c, 145, 130) == 0 && alpha_at(&c, 150, 130) == 0 && alpha_at(&c, 139, 130) == 1, "a sharp corner bevelled past the limit");
    // Within the limit the miter's tip is drawn.
    sc_v2f elbow[3] = {{20, 20}, {60, 20}, {60, 60}};
    sc_canvas_clear(&c, none);
    sc_canvas_stroke(&c, elbow, 3, false, 4, false, &white);
    CHECK(alpha_at(&c, 61, 18) == 1 && fabs(alpha_sum(&c) - (40.0 * 4 + 40.0 * 4)) < 1e-3, "a right angle's miter (%g)", alpha_sum(&c));
    sc_canvas_free(&c);
}

static void the_canvas_paints_gradients_and_bytes(void) {
    sc_canvas c;
    sc_canvas_init(&c, 80, 80);
    sc_canvas_clear(&c, sc_rgba_make(0, 0, 0, 0));
    sc_v2f ring[256];
    int n = sc_canvas_ellipse(10, 10, 60, 60, ring, 256);
    CHECK(n >= 16 && fabs(polygon_area(ring, n) - 3.14159265 * 900) < 0.005 * 3.14159265 * 900, "Path(ellipseIn:)'s area (%d points)", n);
    sc_rgba stops[2] = {sc_rgba_make(1, 0, 0, 1), sc_rgba_make(0, 0, 1, 1)};
    sc_canvas_paint g = sc_canvas_radial(40, 40, 20, stops, 2);
    sc_canvas_fill(&c, ring, &n, 1, &g);
    const float *centre = pixel_at(&c, 40, 40), *mid = pixel_at(&c, 50, 40), *outer = pixel_at(&c, 65, 40);
    CHECK(centre[0] > 0.95f && centre[2] < 0.05f && fabsf(mid[0] - 0.475f) < 0.03f && outer[0] == 0 && outer[2] == 1,
          "a radial gradient from its centre to its radius");
    sc_canvas_clear(&c, sc_rgba_make(0, 0, 0, 0));
    sc_rgba fade[2] = {sc_rgba_make(1, 0.5f, 0, 0.75f), sc_rgba_make(1, 0.5f, 0, 0)};
    n = sc_canvas_ellipse(20, 20, 40, 40, ring, 256);
    sc_canvas_paint glow = sc_canvas_radial(40, 40, 20, fade, 2);
    sc_canvas_fill(&c, ring, &n, 1, &glow);
    CHECK(fabsf(alpha_at(&c, 40, 40) - 0.75f) < 0.03f && alpha_at(&c, 59, 40) < 0.05f && fabsf(pixel_at(&c, 40, 40)[1] / alpha_at(&c, 40, 40) - 0.5f) < 1e-4f,
          "a glow fades its colour's opacity, the colour kept");
    // Over a translucent canvas the opacity adds as source-over does: a half over a half is three quarters.
    sc_canvas_clear(&c, sc_rgba_make(0, 0, 1, 0.5f));
    sc_v2f all[4];
    rectangle(0, 0, 80, 80, all);
    int four = 4;
    sc_canvas_paint half = sc_canvas_solid(sc_rgba_make(1, 0, 0, 0.5f));
    sc_canvas_fill(&c, all, &four, 1, &half);
    const float *over = pixel_at(&c, 10, 10);
    CHECK(fabsf(over[3] - 0.75f) < 1e-6f && fabsf(over[0] - 0.5f) < 1e-6f && fabsf(over[2] - 0.25f) < 1e-6f, "source-over on a translucent canvas");
    // Bytes: premultiplied for the front end's blend, or straight.
    sc_canvas_clear(&c, sc_rgba_make(1, 0.5f, 0, 0.5f));
    unsigned char *bytes = malloc(80 * 80 * 4);
    sc_canvas_bytes(&c, true, bytes);
    bool pre = bytes[0] == 128 && bytes[1] == 64 && bytes[2] == 0 && bytes[3] == 128;
    sc_canvas_bytes(&c, false, bytes);
    CHECK(pre && bytes[0] == 255 && bytes[1] == 128 && bytes[2] == 0 && bytes[3] == 128, "premultiplied and straight bytes");
    free(bytes);
    sc_canvas_free(&c);
}

/// ShotDrawing.draw: the backdrop, a lit polygon outlined in its paint at 0.45, a flat one in its paint alone, a trace
/// unoutlined, and a glow's fade.
static void the_shot_draws_as_shot_drawing_does(void) {
    sc_shot shot;
    sc_shot_init(&shot);
    shot.backdrop = sc_paint_make(0.2, 0.3, 0.4);
    shot.outline = 2;
    const sc_paint paint = sc_paint_make(0.8, 0.6, 0.4);
    const float corners[4][2] = {{40, 40}, {140, 40}, {140, 140}, {40, 140}};
    const int parts[3] = {SC_SHOT_PART_TORSO, SC_SHOT_PART_MARK, SC_SHOT_PART_TRACE};
    for (int k = 0; k < 3; k++) {
        sc_shot_piece *p = sc_shot_add(&shot, parts[k], paint, 0.9, 1);
        p->count = 4;
        for (int i = 0; i < 4; i++) {
            p->points[i].x = corners[i][0] + 150 * (float)k, p->points[i].y = corners[i][1];
        }
    }
    sc_shot_piece *g = sc_shot_add(&shot, SC_SHOT_PART_GLOW, sc_paint_make(1, 0.2, 0.1), 1, 1);
    g->count = 1, g->points[0].x = 240, g->points[0].y = 220, g->radius = 30;
    sc_canvas c;
    sc_canvas_init(&c, 480, 270);
    sc_shot_draw(&shot, &c);
    sc_paint lit = sc_paint_lit(paint, 0.9), rim = sc_paint_lit(paint, 0.45);
    const float *back = pixel_at(&c, 5, 5), *inside = pixel_at(&c, 90, 90), *flat = pixel_at(&c, 240, 90), *edge = pixel_at(&c, 40, 90);
    const float *flat_edge = pixel_at(&c, 190, 90), *trace_edge = pixel_at(&c, 340, 90), *glow = pixel_at(&c, 240, 220);
    CHECK(back[0] == 0.2f && back[1] == 0.3f && back[2] == 0.4f && back[3] == 1, "the backdrop");
    CHECK(inside[0] == (float)lit.r && inside[1] == (float)lit.g && inside[2] == (float)lit.b, "a shaded piece in its paint lit by its light");
    CHECK(flat[0] == (float)paint.r && flat[1] == (float)paint.g, "a flat piece in its paint");
    // The outline is 1.5 × 2 = 3 points wide, centred on the edge: the pixel just inside the edge is all outline.
    CHECK(fabsf(edge[0] - (float)rim.r) < 1e-5f && fabsf(edge[1] - (float)rim.g) < 1e-5f, "the outline in the paint lit by 0.45, the outline weight wide");
    CHECK(flat_edge[0] == (float)paint.r && trace_edge[0] == (float)lit.r, "no outline on a flat piece or a trace");
    CHECK(glow[0] > 0.2f + 0.7f * 0.75f && glow[1] < 0.3f, "the glow over the backdrop at 0.75");
    sc_canvas_free(&c);
    sc_shot_free(&shot);
}

/// ResultStrip: the band in the mark's colour at 0.85 along the bottom, the white disc 0.8 of its height across, and the
/// mark in its colour; 57 points high, 48 over Whaley.
static void the_strip_draws_the_mark(void) {
    sc_canvas c;
    sc_canvas_init(&c, 480, 270);
    const sc_paint right = sc_paint_make(0.2, 0.7, 0.3), wrong = sc_paint_make(0.86, 0.2, 0.18);
    for (int k = 0; k < 3; k++) {
        float height = k == 2 ? SC_RESULT_STRIP_HEIGHT_WHALEY : SC_RESULT_STRIP_HEIGHT;
        sc_canvas_clear(&c, sc_rgba_make(0.5f, 0.5f, 0.5f, 1));
        int result = k == 1 ? SC_SHOT_MISSED_REQUEST : SC_SHOT_SERVED;
        sc_result_strip_draw(&c, result, height, right, wrong);
        sc_paint mark = k == 1 ? wrong : right;
        const float *band = pixel_at(&c, 4, 268), *above = pixel_at(&c, 4, (int)(270 - height) - 1);
        const float *disc = pixel_at(&c, (int)(240 - height * 0.4f + 3), (int)(270 - height / 2));
        float want = (float)mark.r * 0.85f + 0.5f * 0.15f;
        CHECK(fabsf(band[0] - want) < 1e-5f && above[0] == 0.5f && disc[0] == 1 && disc[1] == 1, "the band at 0.85 and the white disc (%d)", k);
        float s = height * 0.44f, cx = 240, cy = 270 - height / 2;
        const float *stroke = k == 1 ? pixel_at(&c, (int)cx, (int)cy) : pixel_at(&c, (int)(cx - 0.12f * s), (int)(cy + 0.32f * s) - 1);
        CHECK(fabsf(stroke[0] - (float)mark.r) < 0.02f && fabsf(stroke[1] - (float)mark.g) < 0.02f, "the %s in the mark's colour", k == 1 ? "cross" : "check");
    }
    sc_canvas_free(&c);
}

void test_shots_canvas(void) {
    the_canvas_covers_exact_areas();
    the_canvas_fills_by_the_nonzero_rule();
    the_canvas_strokes_with_miters_and_round_ends();
    the_canvas_paints_gradients_and_bytes();
    the_shot_draws_as_shot_drawing_does();
    the_strip_draws_the_mark();
}

// MARK: The Swift they follow

/// The names of RideRig.CrewShot.Part's cases in their order, read from the Swift.
static int swift_parts(char names[SC_SHOT_PARTS + 4][24]) {
    char *text = swift_declaration("Sources/StadiumKit/Model/CrewShot.swift", "    struct CrewShot: Equatable {");
    int n = 0;
    for (const char *line = text; line && *line && n < SC_SHOT_PARTS + 4;) {
        const char *end = strchr(line, '\n');
        size_t len = end ? (size_t)(end - line) : strlen(line);
        const char *c = line;
        while (*c == ' ' && c < line + len) {
            c++;
        }
        if (strncmp(c, "case ", 5) == 0 && memchr(c, ':', len - (size_t)(c - line)) == NULL) {
            for (c += 5; c < line + len && n < SC_SHOT_PARTS + 4;) {
                while (c < line + len && (*c == ' ' || *c == ',')) {
                    c++;
                }
                int k = 0;
                while (c < line + len && *c != ',' && *c != ' ' && k < 23) {
                    names[n][k++] = *c++;
                }
                names[n][k] = 0;
                n += k > 0;
            }
        }
        line = end ? end + 1 : line + len;
    }
    free(text);
    return n;
}

void test_shots_pins(void) {
    const char *drawing = "Sources/StadiumKit/Figures/PortraitDrawing.swift", *portraits = "Sources/StadiumKit/Model/Portraits.swift";
    const char *crew = "Sources/StadiumKit/Model/CrewShot.swift", *cameras = "Sources/StadiumKit/Model/Cameras.swift";
    const char *support = "Sources/StadiumKit/Figures/SupportArt.swift", *items = "Sources/StadiumKit/Figures/DeliveryArt.swift";
    const char *rig = "Sources/StadiumKit/Model/RideRig.swift", *views = "Sources/StadiumKit/Views/StadiumViews.swift";
    const swift_pin pins[] = {
        {drawing, "struct Projector {",
         "62eba63d87f11d6e9581e94d05d8b94208feb1d9aba4954c07e8405a8a17d5dc"},
        {drawing, "enum PortraitDrawing {",
         "a8d6ade742930531c5181b051b32c5f833d358e56de98ee55eb1fd67ce62b877"},
        {portraits, "    var items: ItemArt {",
         "6e46888b15cc06f63c9e1d4b595ad6485f1168dd61325fccd5d0169e32e080da"},
        {portraits, "    var outline: Float",
         "beb12099fc98561e9d9f242e12bb93e6f5658430a2dc204520bbc74002136c60"},
        {portraits, "    func group(of member: Int)",
         "c647ccb4d881c9aca0b081cf935627845e579cf36a802a823c2f77092a198e4d"},
        {portraits, "enum CollectibleArt {",
         "a84226adcefd156e4d7842147ecc57c0fd49eb67ed78ad708dedc59d19fe0f94"},
        {portraits, "    static func portrait(_ base: PinholeCamera",
         "e30670021ad3defdd85903edbb832c20ae538a58c190e782b4b6efcdbd01973d"},
        {portraits, "    static func cloudPieces(",
         "346ccadb22ad1c5ef5da59129532a6ebca43abe9f9d56bf90001367c0833351b"},
        {portraits, "    static func itemPieces(",
         "93a9adac4f12bd9de9b9b3829d36e51eb7e1e25dd899bc4711c81c8abf46f899"},
        {portraits, "    static func deliveryPieces(",
         "1241c5d504c2fa93cbd9b1db8c6e3bb2ab1a69c38694106b17e77e55dedab70b"},
        {portraits, "    static func collectiblePieces(",
         "25d478cb9b8a559aa1001dab6dc972261d64265c6ffed3d7ac1441734843cd01"},
        {portraits, "    static func backdrop(",
         "5637ef7117a3e10395dd255689edec867adea67969014756542af4829c085383"},
        {portraits, "    static func portraitBounds(",
         "e176c71d40ac7877d79611d41938e5b92d7231ce1a16fb3ae7716bff88a1c820"},
        {portraits, "    static func neighbourPieces(",
         "2c1507fa3f3a94953f9d2d44f705b85efeaa3cfcd610f6b2f3e400547ef71e12"},
        {portraits, "    static func crewShot(",
         "c4dc802b239aea1dac375a91290a34006eedaedf25c1c31634de5d44ff42e805"},
        {portraits, "    static func fanShot(",
         "35ff75c8b5d5c71b5bf7a8dac13869f6bdaf77a31885c415ebe321c61937480d"},
        {portraits, "    static func liveShot(",
         "3be30296dc0b31567903fad59b547a4980593f72d676a1de71538abaafa6c192"},
        {crew, "struct Paint: Equatable {",
         "8c2003a9311af7ca613547f25828cd57634af9896502b40ab8abc2aadb718604"},
        {crew, "    struct CrewShot: Equatable {",
         "f06da340276c61964e0fcf8ffb7ef4b10dc344490ddb03f606e860653f3622b0"},
        {crew, "    static let crewSize",
         "7030b292560e2d10cfee98c7b1d92dc5ba45ddb5b3c3b90de7a81c8e883f0a24"},
        {cameras, "    static func crewFocus(",
         "00f85022f42b66834d3928a7aaa317407f75dd5f05db761d4911e6930821553c"},
        {cameras, "    static func crew(_ s: StadiumSnapshot, figures: [Figure])",
         "08f39d7566ae05106a2422b744f962b1356d8f63892cbc70f3e4ec23b03e8fdc"},
        {cameras, "    static func crew(on f: Figure, focus: Double)",
         "36a381b88426ee1280d2ef211495b8797c757641e28147099db76438cb8276b5"},
        {cameras, "    static func crewFan(",
         "ce5ef6799304bc80998e2df89dc5cf72c6e8e40b5d9474381390b5cb50a17f25"},
        {support, "    static func constructedChair(",
         "79f8b5639decd41e78f84134bde3e1b886e0f202fb53fec8455b64e9c3e53ef2"},
        {items, "struct ItemArt: Equatable, Sendable {",
         "a17c0a324844dd770c3e14b81cbaa022dffcb9c8a4b85bb773bcd7d456cd0b61"},
        {rig, "    static func resultOnJumbotron(",
         "a381769813d79593b95f76546b93ad5f8d6e4b7cd66597248b49fd20a6233913"},
        {rig, "    enum ResultMark: Equatable {",
         "25c036545e307d4beaef8c086454e26012c69589b94469b8c0612ab5a63326a4"},
        {rig, "    static func overlays(_ s",
         "1c5661982a53e91aef910a66d85e0a00c0f400067ce27accd17c2fe494c485f0"},
        {views, "struct JumbotronFace: View {",
         "60a402955d7928856707c3e54b3b22a3f8897df75ee925bbe23b75a7f271fe6e"},
        {views, "struct CrewPicture: View {",
         "473ae3367fe6c14d0be90eb5bc008762909bb26a73f19c66aa471b4619fb7acf"},
        {views, "struct ResultStrip: View {",
         "6b03b5c4ea50b26462a76a45dc1ca70d71b8b70f3958b2a38e57ce7bbce59b2f"},
        {views, "struct CrewShotView: View {",
         "8f6efb3dc7cf7210c5279e6c2f2081464c7c6c2e600f20770a6a975e91a1595a"},
        {views, "enum ShotDrawing {",
         "0b46a42072088e6e5a5e1bcf2687e2b38b37f5d4d3cc57df8803f066ad29ed34"},
        {views, "struct LivePicture: View {",
         "3189c15080fd8fff96984e22337ea5df93b418b9479072de8c38044bb8aaa7b3"},
        {"Sources/StadiumKit/Figures/FieldFigures.swift", "    static func model(_ recipe: FigureRecipe",
         "071792e4663bc6510ed2f7841ddeec125225aab11a68689e3513d28a21ef98b6"},
    };
    swift_check_pins(pins, (int)(sizeof pins / sizeof pins[0]));

    const char *shots = "Engine/presentation/src/shots.c";
    const literal_pair pairs[] = {
        {drawing, "    func ellipsoid(", shots, "int sc_projector_ellipsoid("},
        {drawing, "    static func hull(", shots, "int sc_portrait_hull("},
        {drawing, "    static func person(_ d: PersonDepiction", shots, "void sc_portrait_person("},
        {drawing, "    static func marks(_ marks", shots, "void sc_portrait_marks("},
        {crew, "    static func light(_ normal", shots, "double sc_look_light("},
        {portraits, "    static func portrait(_ base: PinholeCamera", shots, "sc_pinhole sc_camera_portrait("},
        {portraits, "    static func pivot(_ built", shots, "static sc_v3f collectible_pivot("},
        {portraits, "    static func model(style: SkinStyle", shots, "static void collectible_model("},
        {portraits, "    static func constructedModel(_ built", shots, "static void constructed_model("},
        {portraits, "    static func cloudPieces(", shots, "void sc_cloud_pieces("},
        {portraits, "    static func itemPieces(", shots, "static void item_pieces("},
        {portraits, "    static func collectiblePieces(", shots, "static void collectible_pieces("},
        {portraits, "    static func backdrop(", shots, "sc_paint sc_shot_backdrop("},
        {portraits, "    static func portraitBounds(", shots, "static int portrait_bounds("},
        {cameras, "    static func crew(on f: Figure, focus: Double)", shots, "sc_pinhole sc_camera_crew_on("},
        {cameras, "    static func crew(_ s: StadiumSnapshot, figures: [Figure])", shots, "static sc_pinhole thought_camera("},
        {support, "    static func constructedChair(", shots, "int sc_constructed_chair("},
        {items, "    func parts(_ item: ItemKind)", shots, "int sc_item_parts("},
        {views, "enum ShotDrawing {", shots, "void sc_shot_draw("},
    };
    swift_literal_parity(pairs, (int)(sizeof pairs / sizeof pairs[0]));

    // RideRig.CrewShot.Part, in its order, and which parts are flat.
    char names[SC_SHOT_PARTS + 4][24];
    int n = swift_parts(names);
    bool same = n == SC_SHOT_PARTS;
    for (int i = 0; same && i < n; i++) {
        same = strcmp(names[i], sc_shot_part_names[i]) == 0;
    }
    CHECK(same, "the shot's parts are CrewShot.Part's cases in order (%d of %d)", n, SC_SHOT_PARTS);

    const sc_board_looks d = sc_board_looks_default();
    const sc_support_look *field = &sc_support_look_field;
    const swift_value values[] = {
        {crew, "static let crewSize = SIMD2<Float>(%d, %d)", {SC_CREW_W, SC_CREW_H}},
        {crew, "static let tiers: [Paint] = [Paint(%g, %g, %g), Paint(%g, %g, %g),",
         {sc_look_tiers[0].r, sc_look_tiers[0].g, sc_look_tiers[0].b, sc_look_tiers[1].r, sc_look_tiers[1].g, sc_look_tiers[1].b}},
        {crew, "Paint(%g, %g, %g)]", {sc_look_tiers[2].r, sc_look_tiers[2].g, sc_look_tiers[2].b}},
        {crew, "static let gardenSeat = Paint(%g, %g, %g)", {sc_look_garden_seat.r, sc_look_garden_seat.g, sc_look_garden_seat.b}},
        {crew, "static let wall = Paint(%g, %g, %g)", {sc_look_wall.r, sc_look_wall.g, sc_look_wall.b}},
        {crew, "static let dollLit = Paint(%g, %g, %g)", {d.collectible_lit.r, d.collectible_lit.g, d.collectible_lit.b}},
        {crew, "static let phone = Paint(%g, %g, %g)", {d.phone_back.r, d.phone_back.g, d.phone_back.b}},
        {crew, "static let phoneBox = SIMD3<Float>(%g, %g, %g)", {sc_look_phone_box[0], sc_look_phone_box[1], sc_look_phone_box[2]}},
        {crew, "case .thoughtBubble, .thoughtSymbol, .pupil, .mouth, .mark, .badge, .neighbourFace, .wear: true", {0}},
        {crew, "func lit(_ k: Double) -> Paint { Paint(min(1, r * k), min(1, g * k), min(1, b * k)) }", {0}},
        {drawing, "segments: Int = %d) -> [SIMD2<Float>]? {", {18}},
        {drawing, "guard squared.isFinite, squared > %g else { return nil }", {1.0001}},
        {drawing, "static let mergedForms: [String: String] = [\"jaw\": \"head\", \"fingers\": \"hand\"]", {0}},
        {portraits, "var outline: Float { min(%g, max(%g, skin?.recipe(.displayPortrait)?.number(\"outline\", %g) ?? %g)) }", {3, 0.5, 1, 1}},
        {portraits, "if d.accommodation == .seat, ConstructedStyle(skin).venue { return SupportArt.constructedChair(d, look: supportLook(.seat)) }", {0}},
        {portraits, "var art = ItemArt(style: r?.style ?? .rounded, bun: r?.color(\"bun\", Paint(%g, %g, %g)) ?? Paint(%g, %g, %g),",
         {d.bun.r, d.bun.g, d.bun.b, d.bun.r, d.bun.g, d.bun.b}},
        {portraits, "filling: r?.color(\"filling\", Paint(%g, %g, %g)) ?? Paint(%g, %g, %g),",
         {d.filling.r, d.filling.g, d.filling.b, d.filling.r, d.filling.g, d.filling.b}},
        {portraits, "stripe: r?.color(\"stripe\", Paint(%g, %g, %g)) ?? Paint(%g, %g, %g))",
         {d.stripe.r, d.stripe.g, d.stripe.b, d.stripe.r, d.stripe.g, d.stripe.b}},
        {portraits, "return (r?.style ?? .rounded, r?.color(\"body\", Paint(%g, %g, %g)) ?? Paint(%g, %g, %g),",
         {d.collectible_body.r, d.collectible_body.g, d.collectible_body.b, d.collectible_body.r, d.collectible_body.g, d.collectible_body.b}},
        {portraits, "r?.color(\"head\", Paint(%g, %g, %g)) ?? Paint(%g, %g, %g),",
         {d.collectible_head.r, d.collectible_head.g, d.collectible_head.b, d.collectible_head.r, d.collectible_head.g, d.collectible_head.b}},
        {portraits, "r?.color(\"cap\", Paint(%g, %g, %g)) ?? Paint(%g, %g, %g),",
         {d.collectible_cap.r, d.collectible_cap.g, d.collectible_cap.b, d.collectible_cap.r, d.collectible_cap.g, d.collectible_cap.b}},
        {portraits, "let screen = phone?.color(\"screen\", Paint(%g, %g, %g)) ?? Paint(%g, %g, %g)",
         {d.phone_screen.r, d.phone_screen.g, d.phone_screen.b, d.phone_screen.r, d.phone_screen.g, d.phone_screen.b}},
        {portraits, "let front = simd_dot(face.normal, tilted.z) > %g", {0.9}},
        {portraits, "for face in p.box(at, tilted.x, tilted.y, tilted.z, Look.phoneBox / %d) {", {2}},
        {portraits, "guard let outline = p.ellipsoid(centre, turn(part.ax), turn(part.ay), turn(part.az), part.radii, segments: %d) else { continue }", {10}},
        {portraits, "guard let outline = p.ellipsoid(c, ax, ay, az, part.radii, segments: %d) else { continue }", {14}},
        {portraits, "guard let outline = p.ellipsoid(world, ax, ay, az, part.radii, segments: %d) else { continue }", {14}},
        {portraits, "static func portrait(_ base: PinholeCamera, keeping points: [SIMD3<Float>], margin: Float = %d) -> PinholeCamera {", {6}},
        {portraits, "if hi > size.x - %d { shift = -(hi - (size.x - %d)) * metresPerPoint }", {4, 4}},
        {portraits, "if lo < %d { shift = (%d - lo) * metresPerPoint }", {4, 4}},
        {portraits, "let lit = s.ride.lit || (c.reducedMotion && RideRig.live(s) != nil)", {0}},
        {portraits, "let lift: Int = RideRig.crewDoll(s)?.beep ?? s.tick", {0}},
        {portraits, "let p = Projector(Cameras.portrait(base, keeping: portraitBounds(inc, person: person, frame: frame, holds: holds, context: c, at: s.tick)))",
         {0}},
        {cameras, "return Double(smoothstep(Double(s.tick - inc.beep) / %d))", {90}},
        {cameras, "camera.target += SIMD3(0, %g, 0)", {0.27}},
        {cameras, "camera.fieldOfViewDegrees = %d", {16}},
        {cameras, "let away = %d - %d * min(1, max(0, focus))", {10, 4}},
        {cameras, "return PinholeCamera(position: position, target: SceneMapping.scene(f.head), fieldOfViewDegrees: %d)", {12}},
        {support, "frame: Paint(%g, %g, %g), cushion: Paint(%g, %g, %g)",
         {field->frame.r, field->frame.g, field->frame.b, field->cushion.r, field->cushion.g, field->cushion.b}},
        {support, "tyre: Paint(%g, %g, %g))", {field->tyre.r, field->tyre.g, field->tyre.b}},
        {views, "ResultStrip(result: result.result, height: shows.isWhaley ? %g : %g, skin: session.skin)",
         {SC_RESULT_STRIP_HEIGHT_WHALEY, SC_RESULT_STRIP_HEIGHT}},
        {views, "let check = skin?.recipe(.signalCorrect)?.color(\"mark\", Paint(%g, %g, %g))", {0.2, 0.7, 0.3}},
        {views, "let cross = skin?.recipe(.signalIncorrect)?.color(\"mark\", Paint(%g, %g, %g))", {0.86, 0.2, 0.18}},
        {views, "let colour = mark == .check ? (check?.color ?? Color.green) : (cross?.color ?? Color.red)", {0}},
        {views, "colour.opacity(%g)", {0.85}},
        {views, ".frame(width: height * %g, height: height * %g)", {0.8, 0.8}},
        {views, ".font(.system(size: height * %g, weight: .black))", {0.44}},
        {views, "context.stroke(face, with: .color(piece.paint.lit(%g).color), lineWidth: %g * sx * CGFloat(shot.outline))", {0.45, 1.5}},
        {views, "CrewPicture(session: session).opacity(shows.isCrew ? %d : %d)", {1, 0}},
        {views, "case .ball, .pitcher, .fan: LivePicture(session: session)", {0}},
        {rig, "init(_ result: ShotResult) { self = result.success ? .check : .cross }", {0}},
        {rig, "static let catchShown = Incident.crewCatch", {0}},
    };
    swift_check_values(values, (int)(sizeof values / sizeof values[0]));
}
