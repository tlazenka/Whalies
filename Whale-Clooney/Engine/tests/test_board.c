// The board's programmes and overlays (milestone 5a), against StadiumKit's own expectations.
//
// coverage: the ball's and the pitcher's coverage as SessionTests holds them
// (.theFanKeepsTheJumbotronWhileBaseballAndTheDrivingViewContinue, .fanPriorityDoesNotReshowExpiredBalksOrInventPickoffHeadlines,
// .aDollsResultIsMarkedACheckForEveryRightCallAndAnXForTheRest), the display's half of
// RevisionThreeFieldTests.theScriptedPlaysShowOneBallAndTheSameFielderInBothViews, and the parts, written again from
// the Swift's lines: the press box's cameras, the detail switches, the kit and the marks, the stands' rows, the fans'
// reach, the seams and the worn turf.
// cuts: the infield's (SessionTests.theJumbotronCutsAboutTheInfieldWhileNothingElseIsOn,
// RevisionThreeDisplayTests.theInfieldCycleKeepsItsClockUnderEveryInterruption, .theBadgesCornerStaysClearOfEveryCoverageSubject).
// overlays: the call's clock, the overlay table and the badge (RevisionThreeDisplayTests.theResultStandsAloneAndTheBadgeReturnsBesideACurrentCall,
// .theLongestCallFitsBesideEitherPackagesBadge, ViewTests.aCallKeepsItsOwnClockThroughCutawaysAndResults,
// .theOverlayTableHoldsForEveryProgram, .theHomeBadgeComesFromThePackageAndNeverStandsForAResult), and the badge and the
// caption as the canvas paints them.
// framed: RevisionThreeReleaseTests.bothPackagesPlayAndPresentTheSameRecordingAtTheSameTicks's board, both packages,
// every field shot on the way drawn again (the kit, the marks where legible, the worn turf).
// broadcast: the Swift they follow, by digest, value and literal (named so that no other suite's name holds it).

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "swift_source.h"
#include "stadium/art.h"
#include "stadium/board.h"
#include "stadium/coverage.h"
#include "stadium/script.h"
#include "stadium/session.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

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
static bool same_v3(sc_v3f a, sc_v3f b) { return a.x == b.x && a.y == b.y && a.z == b.z; }
static bool same_camera(sc_pinhole a, sc_pinhole b) { return same_v3(a.position, b.position) && same_v3(a.target, b.target) && a.fov_degrees == b.fov_degrees; }

static bool same_result(const sc_alarm_result *a, const sc_alarm_result *b) {
    return a->beep == b->beep && a->figure == b->figure && a->garden == b->garden && a->symbol == b->symbol && a->item == b->item &&
           a->result == b->result && a->end_tick == b->end_tick && a->shot == b->shot;
}

// MARK: Sessions

/// A session, the people and the field cast for it, and the board's detail switches: StadiumSession with its
/// portraitContext.
typedef struct board {
    sc_session s;
    sc_people people;
    sc_field_cast field;
    sc_feed_detail feed;
    sc_coverage_context c;
    const sc_cast_package *package;
} board;

static bool board_open_with(board *b, int which, const sc_stadium_parameters *p) {
    b->package = test_cast_package(which);
    if (!b->package) {
        return false;
    }
    sc_session_init(&b->s, p);
    sc_people_make(&b->people, b->package, &b->s.parameters, b->s.game.figures, b->s.game.figure_count);
    sc_field_cast_make(&b->field, b->package, b->s.parameters.seed, &b->s.parameters);
    sc_feed_detail_init(&b->feed);
    b->c.shot.people = &b->people;
    b->c.shot.presenter = &b->s.presenter;
    b->c.shot.parameters = &b->s.parameters;
    b->c.shot.reduced_motion = false;
    b->c.field = &b->field;
    b->c.feed_detail = &b->feed;
    return true;
}

static bool board_open(board *b, int which) {
    sc_stadium_parameters p = stadium();
    return board_open_with(b, which, &p);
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

static bool has_event(const sc_session *s, int kind) {
    for (int i = 0; i < s->snapshot.ride.event_count; i++) {
        if ((int)s->snapshot.ride.events[i].kind == kind) {
            return true;
        }
    }
    return false;
}

/// SessionTests.playPitcher: the pitcher hand's finger through the session's own touch calls, a tick at a time.
static void play_pitcher(board *b, sc_pitcher_hand *hand, int most, bool (*done)(board *b)) {
    sc_session *s = &b->s;
    for (int i = 0; i < most; i++) {
        sc_input in = sc_pitcher_hand_input(hand, &s->game, s->game.tick);
        double x = sc_fixed_to_double(in.finger.x), y = sc_fixed_to_double(in.finger.y);
        switch (in.finger.phase) {
        case SC_TOUCH_BEGAN: sc_session_finger_began(s, x, y); break;
        case SC_TOUCH_MOVED: sc_session_finger_moved(s, x, y); break;
        case SC_TOUCH_ENDED: sc_session_finger_ended(s, x, y); break;
        case SC_TOUCH_CANCELLED: sc_session_finger_cancelled(s); break;
        default: break;
        }
        sc_session_advance(s);
        if (done(b)) {
            return;
        }
    }
}

static bool on_picture(const sc_shot_piece *piece) {
    for (int i = 0; i < piece->count; i++) {
        if (piece->points[i].x >= 0 && piece->points[i].x <= 480 && piece->points[i].y >= 0 && piece->points[i].y <= 270) {
            return true;
        }
    }
    return false;
}

/// The athlete's side by team and role (chapter 33): defense is the home side, offense the visitor.
static const char *team_of(int role) {
    return role == SC_ROLE_BATTER || role == SC_ROLE_RUNNER ? "visitor" : role == SC_ROLE_OFFICIAL ? "official" : "home";
}

/// SessionTests.players: whether a picture's player pieces (on the picture, centred within x) show anyone of a team.
static bool shows_team(const sc_shot *shot, const sc_field_cast *field, const char *team, float x0, float x1) {
    for (int i = 0; i < shot->count; i++) {
        const sc_shot_piece *piece = &shot->pieces[i];
        if (piece->part != SC_SHOT_PART_PLAYER || piece->athlete < 0 || piece->athlete >= field->count || !on_picture(piece)) {
            continue;
        }
        float centre = 0;
        for (int k = 0; k < piece->count; k++) {
            centre += piece->points[k].x;
        }
        centre /= (float)(piece->count > 0 ? piece->count : 1);
        if (centre >= x0 && centre <= x1 && strcmp(team_of(field->athletes[piece->athlete].role), team) == 0) {
            return true;
        }
    }
    return false;
}

static const sc_shot_piece *first_part(const sc_shot *shot, int part) {
    for (int i = 0; i < shot->count; i++) {
        if (shot->pieces[i].part == part) {
            return &shot->pieces[i];
        }
    }
    return NULL;
}

/// A call as the core would record it (RevisionThreeDisplayTests.call): released, fielded and called at `tick`.
static sc_throw_status call_at(int outcome, int tick) {
    sc_throw_status st = {tick - 30, tick - 20, -1, 0, 1, -1, outcome, 100, tick};
    return st;
}

static sc_alarm_result result_at(int shot, int tick) {
    sc_alarm_result r = {0, 12, false, SC_SYMBOL_HOT_DOG, SC_ITEM_HOT_DOG, shot, tick, -1};
    return r;
}

/// Incident(beep:figure:garden:symbol:start:end:), its other fields at their defaults.
static sc_incident incident(int start, int end) {
    sc_incident i;
    memset(&i, 0, sizeof i);
    i.beep = 0, i.figure = 12, i.garden = false, i.symbol = SC_SYMBOL_HOT_DOG, i.start = start, i.end = end;
    i.aim = 0, i.locked = -1, i.lock_tick = -1, i.item = SC_ITEM_HOT_DOG, i.shot = -1, i.ended = -1, i.result = -1;
    return i;
}

/// One constructed tick: a programme, an optional result decided at `result_tick` (-1 for none), and whatever call is
/// on the snapshot (RevisionThreeDisplayTests.constructed, ViewTests.constructed).
static sc_snapshot constructed(const sc_snapshot *base, int t, int crew, bool native, const sc_incident *featured, int result_tick) {
    sc_snapshot s = *base;
    s.tick = t;
    s.ride.pitcher.crew = crew;
    s.ride.whaley.shown = native;
    s.ride.has_incident = featured != NULL;
    if (featured) {
        s.ride.incident = *featured;
    }
    s.ride.has_last_result = result_tick >= 0;
    if (result_tick >= 0) {
        s.ride.last_result = result_at(SC_SHOT_MISSED_REQUEST, result_tick);
        s.ride.last_result_tick = result_tick;
    }
    return s;
}

static int shows_at(const sc_snapshot *s, const sc_stadium_parameters *p, bool *has, sc_alarm_result *r) { return sc_ride_jumbotron(s, p, has, r); }

// MARK: The ball's and the pitcher's coverage

static bool captured_now(board *b) { return has_event(&b->s, SC_EVENT_CAPTURED); }
static bool settled_now(board *b) { return b->s.snapshot.ride.pitcher.ball.state == SC_BALL_SETTLED; }
static bool fielded_now(board *b) { return has_event(&b->s, SC_EVENT_FIELDED); }
static bool called_now(board *b) { return b->s.snapshot.ride.has_last_throw; }

static int crew_event_subject(const sc_session *s) {
    for (int i = 0; i < s->snapshot.ride.event_count; i++) {
        if (s->snapshot.ride.events[i].kind == SC_EVENT_CREW) {
            return s->snapshot.ride.events[i].value;
        }
    }
    return -1;
}

static int dolls_first[200], doll_count, game_count;
static int thrown_at[8], thrown_count;
static bool keeps_screen, press_box_on_ball, view_in;

static bool watch_capture(board *b) {
    const sc_session *s = &b->s;
    if (sc_ride_crew_doll(&s->snapshot)) {
        bool has;
        sc_alarm_result r;
        int shows = sc_ride_jumbotron(&s->snapshot, &s->parameters, &has, &r);
        if (shows == SC_BOARD_CREW && !has && doll_count < 200) {
            dolls_first[doll_count++] = s->snapshot.tick;
        } else if (shows == SC_BOARD_WHALEY) {
            game_count++;
        }
    }
    return captured_now(b);
}

static bool watch_flight(board *b) {
    const sc_session *s = &b->s;
    for (int i = 0; i < s->snapshot.ride.event_count; i++) {
        const sc_ride_event *e = &s->snapshot.ride.events[i];
        if (e->kind == SC_EVENT_THROWN && e->how == SC_RELEASE_THROWN && thrown_count < 8) {
            thrown_at[thrown_count++] = s->snapshot.tick;
        }
    }
    bool has;
    sc_alarm_result r;
    keeps_screen = keeps_screen && sc_ride_jumbotron(&s->snapshot, &s->parameters, &has, &r) == SC_BOARD_CREW && !has;
    sc_pinhole live;
    press_box_on_ball = press_box_on_ball && sc_crew_live(&s->snapshot, s->game.figures, s->game.figure_count, &s->parameters, &live) &&
                        same_v3(live.target, sc_scene(s->snapshot.ride.pitcher.ball.pos));
    view_in = view_in && s->snapshot.ride.zoom < SC_ONE && s->snapshot.ride.pitcher.fade == SC_ONE;
    return settled_now(b);
}

static void the_fan_keeps_the_board_while_baseball_continues(void) {
    // SessionTests.theFanKeepsTheJumbotronWhileBaseballAndTheDrivingViewContinue
    board b;
    if (!board_open(&b, 0)) {
        return;
    }
    sc_session *s = &b.s;
    const sc_stadium_parameters *p = &s->parameters;
    ticks(s, 3100);
    CHECK(sc_ride_cart_opacity(&s->snapshot) == 1 && !s->snapshot.ride.pitcher.in_view, "the Bullpen Cart as it is with him off the picture");
    CHECK(same_camera(sc_session_camera(s), sc_camera_turret(&s->snapshot.car, p, SC_ONE, 0, NULL)) && s->snapshot.ride.zoom == SC_ONE,
          "the cannon's view with him off");
    sc_pitcher_hand hand;
    sc_pitcher_hand_init(&hand, SC_PITCH_PLATE);
    doll_count = game_count = 0;
    play_pitcher(&b, &hand, 3700, watch_capture);
    bool has;
    sc_alarm_result carried;
    CHECK(s->snapshot.tick == 3249 && sc_ride_jumbotron(&s->snapshot, p, &has, &carried) == SC_BOARD_CREW && !has, "captured at 3249, the fan's reel on");
    CHECK(doll_count == 113 && dolls_first[0] == 3137 && dolls_first[doll_count - 1] == 3249 && game_count == 0,
          "the fan first from 3137 through 3249 (%d ticks), never the native game", doll_count);
    CHECK(s->snapshot.ride.pitcher.in_view && fabs(sc_ride_cart_opacity(&s->snapshot) - SC_CART_DIMMED) < 1e-9, "the Bullpen Cart dimmed with him on the picture");
    sc_pinhole cannon = sc_camera_turret(&s->snapshot.car, p, SC_ONE, 0, NULL), camera = sc_session_camera(s);
    CHECK(s->snapshot.ride.zoom < sc_fixed_from_double(0.85), "zoomed in");
    double view_scale = tan((double)camera.fov_degrees * M_PI / 360) / tan((double)cannon.fov_degrees * M_PI / 360);
    CHECK(fabs(view_scale - sc_fixed_to_double(s->snapshot.ride.zoom)) < 1e-6, "perspective zoom scales tan(fieldOfView / 2): %g", view_scale);
    sc_v3f kart = sc_camera_muzzle(&s->snapshot.car, p);
    CHECK(len3(sub3(camera.position, kart)) < len3(sub3(cannon.position, kart)) * 0.5f, "the eye over the gunner's shoulder");
    CHECK(fabsf(dot3(sc_pinhole_forward(&camera), sc_pinhole_forward(&cannon)) - 1) < 0.01f, "pointed about as the cannon turret is");
    CHECK(crew_event_subject(s) == SC_CREW_BALL, "the crew on the ball");
    // Field coverage draws the package's own athletes: the home side defends, the visitor bats.
    sc_shot capture;
    sc_shot_init(&capture);
    sc_ball_shot(&b.c, &s->snapshot, &capture);
    const sc_shot_piece *ball = first_part(&capture, SC_SHOT_PART_BALL);
    CHECK(ball && fabsf(ball->points[0].x - 240) < 0.5f && fabsf(ball->points[0].y - 135) < 0.5f && ball->radius > 4 &&
              sc_paint_equal(ball->paint, b.package->board.ball),
          "the ball in the middle of the picture, enlarged, in the package's paint");
    CHECK(sc_shot_count(&capture, SC_SHOT_PART_GLOW) == 1 && sc_paint_equal(capture.backdrop, sc_look_dirt), "one glow, over the dirt");
    {
        // Shot.ball, written again: r * 270 / 2 / (ahead * tanHalf), the glow 1 mm behind the ball and drawn first.
        sc_pinhole on_ball = sc_camera_crew_ball(&s->snapshot);
        sc_v3f at = sc_field_ball_position(&b.field, &s->snapshot);
        float tan_half = (float)tan((double)on_ball.fov_degrees * M_PI / 360);
        float ahead = dot3(sub3(at, on_ball.position), sc_pinhole_forward(&on_ball));
        const sc_shot_piece *glow = first_part(&capture, SC_SHOT_PART_GLOW);
        float depth = len3(sub3(at, on_ball.position)) - SC_LOOK_BASEBALL;
        CHECK(ball && glow && ball->radius == SC_LOOK_BASEBALL * SC_CREW_H / 2 / (ahead * tan_half) &&
                  glow->radius == SC_LOOK_BALL_GLOW * SC_CREW_H / 2 / (ahead * tan_half) && ball->depth == depth && glow->depth == depth + 0.001f &&
                  glow < ball && ball->light == 1 && glow->light == 1,
              "the ball and its glow as Shot.ball draws them");
    }
    CHECK(shows_team(&capture, &b.field, "home", 0, 480), "the pitcher's side in the picture");
    bool head_on = false;
    for (int i = 0; i < capture.count; i++) {
        head_on = head_on || (capture.pieces[i].part == SC_SHOT_PART_PLAYER_HEAD && on_picture(&capture.pieces[i]));
    }
    CHECK(head_on, "a player's head on the picture");
    sc_pinhole live;
    CHECK(sc_crew_live(&s->snapshot, s->game.figures, s->game.figure_count, p, &live) && same_v3(live.target, sc_scene(s->snapshot.ride.pitcher.ball.pos)) &&
              same_v3(live.position, sc_camera_press_box()),
          "the press box camera on the ball");
    thrown_count = 0;
    keeps_screen = press_box_on_ball = view_in = true;
    play_pitcher(&b, &hand, 200, watch_flight);
    CHECK(keeps_screen && press_box_on_ball && view_in, "the fan keeps the screen, the press box follows the ball, the view stays in");
    CHECK(thrown_count == 1 && thrown_at[0] == 3265, "the scripted flick releases the captured ball at 3265");
    CHECK(s->snapshot.tick == 3324 && s->snapshot.ride.pitcher.ball.state == SC_BALL_SETTLED, "settled at 3324");
    // The elevated ball meets the batter before reaching the crouched catcher.
    bool at_plate = false;
    for (int i = 0; i < s->snapshot.ride.event_count; i++) {
        const sc_ride_event *e = &s->snapshot.ride.events[i];
        at_plate = at_plate || (e->kind == SC_EVENT_FIELDED && e->who == SC_CATCHER_AT_PLATE && strcmp(sc_fielders()[e->by].name, "batter") == 0 && e->base < 0 &&
                                e->outcome == SC_OUTCOME_ILLEGAL_PITCH);
    }
    CHECK(at_plate, "the batter fields it at the plate: an illegal pitch");
    sc_shot plate;
    sc_shot_init(&plate);
    sc_ball_shot(&b.c, &s->snapshot, &plate);
    CHECK(shows_team(&plate, &b.field, "visitor", 0, 480), "the batter's side in the picture");
    // The crouched catcher's trunk sits below the picture of the ball at the batter.
    int catcher = -1;
    for (int i = 0; i < b.field.count && catcher < 0; i++) {
        catcher = b.field.athletes[i].role == SC_ROLE_CATCHER ? i : -1;
    }
    if (catcher >= 0) {
        sc_athlete_state crouched = sc_field_state(&b.field, catcher, &s->snapshot);
        sc_depiction d;
        sc_field_depiction(&b.field, catcher, &crouched, &d);
        sc_anchors a;
        sc_depiction_anchors(&d, &a);
        sc_frame frame = sc_field_frame(&b.field, catcher, &crouched);
        sc_pinhole on_ball = sc_camera_crew_ball(&s->snapshot);
        float x, y;
        bool seen = sc_pinhole_project(&on_ball, sc_frame_point(&frame, a.torso), SC_CREW_W, SC_CREW_H, &x, &y);
        CHECK(!seen || y > SC_CREW_H, "the catcher's trunk below the picture");
    }
    const sc_shot_piece *plate_ball = first_part(&plate, SC_SHOT_PART_BALL);
    CHECK(plate_ball && fabsf(plate_ball->points[0].x - 240) < 0.5f && fabsf(plate_ball->points[0].y - 135) < 0.5f, "the ball in the middle at the plate");
    CHECK(sc_paint_equal(plate.backdrop, sc_look_dirt) && sc_shot_count(&plate, SC_SHOT_PART_BALL) == 1, "one ball over the dirt");
    ticks(s, 15);
    CHECK(s->snapshot.tick == 3339 && sc_ride_jumbotron(&s->snapshot, p, &has, &carried) == SC_BOARD_CREW && !has, "the fan's reel still at 3339");
    CHECK(crew_event_subject(s) == SC_CREW_PITCHER, "the crew turns to the pitcher");
    sc_shot him;
    sc_shot_init(&him);
    sc_pitcher_shot(&b.c, &s->snapshot, &him);
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    int head_points = 0;
    bool legs_below = false;
    for (int i = 0; i < him.count; i++) {
        const sc_shot_piece *piece = &him.pieces[i];
        if (piece->part == SC_SHOT_PART_PLAYER_HEAD && on_picture(piece)) {
            for (int k = 0; k < piece->count; k++, head_points++) {
                x0 = fminf(x0, piece->points[k].x), x1 = fmaxf(x1, piece->points[k].x), y0 = fminf(y0, piece->points[k].y), y1 = fmaxf(y1, piece->points[k].y);
            }
        }
        if (piece->part == SC_SHOT_PART_LEGS) {
            bool below = piece->count > 0;
            for (int k = 0; k < piece->count; k++) {
                below = below && piece->points[k].y > 135;
            }
            legs_below = legs_below || below;
        }
    }
    float mx = (x0 + x1) / 2, my = (y0 + y1) / 2;
    CHECK(head_points > 0 && fabsf(mx - 240) < 3 && my < 135 && my > 0, "the pitcher's head in the middle, above the picture's middle (%g, %g)", mx, my);
    CHECK(legs_below && sc_paint_equal(him.backdrop, sc_look_dirt), "his legs below it, over the dirt");
    CHECK(s->snapshot.ride.has_last_throw && s->snapshot.ride.last_throw.outcome == SC_OUTCOME_ILLEGAL_PITCH && s->snapshot.ride.last_throw.points == 100,
          "an illegal pitch, 100 points");
    const sc_pitcher_parameters *pz = &p->ride.pitcher;
    CHECK(sc_crew_live(&s->snapshot, s->game.figures, s->game.figure_count, p, &live) && same_v3(live.target, sc_scene(sc_pitcher_point(pz, pz->middle))),
          "the press box camera on the pitcher's middle");
    CHECK(s->snapshot.ride.last_throw_tick == 3339 && sc_ride_balk_name(&s->snapshot, p) == NULL, "called at 3339, no caption across the reel");
    const char *split = sc_board_split_call(&s->snapshot, p, sc_ride_jumbotron(&s->snapshot, p, &has, &carried));
    CHECK(split && strcmp(split, "ILLEGAL PITCH") == 0, "the ruling has its own panel while the reel spins");
    ticks(s, 3437 - s->snapshot.tick);
    sc_incident revealed = s->snapshot.ride.incident;
    sc_thought_frame thought;
    CHECK(s->snapshot.ride.has_incident && revealed.start == 3437 && revealed.end == 3497, "his request revealed at 3437, until 3497");
    CHECK(sc_incident_thought(&revealed, s->snapshot.tick, &thought) && !thought.spinning && thought.symbol == SC_SYMBOL_HOT_DOG, "a hot dog, settled");
    CHECK(sc_ride_jumbotron(&s->snapshot, p, &has, &carried) == SC_BOARD_CREW && !has && sc_ride_balk_name(&s->snapshot, p) == NULL &&
              !s->snapshot.ride.whaley.shown,
          "the crew's programme, no caption, no native game");
    ticks(s, revealed.end - s->snapshot.tick);
    sc_alarm_result unanswered = s->snapshot.ride.last_result;
    CHECK(s->snapshot.ride.has_last_result && unanswered.result == SC_SHOT_MISSED_REQUEST && !sc_shot_success(unanswered.result), "missed: a cross");
    CHECK(sc_ride_jumbotron(&s->snapshot, p, &has, &carried) == SC_BOARD_CREW && has && same_result(&carried, &unanswered) &&
              sc_ride_balk_name(&s->snapshot, p) == NULL,
          "the crew's programme carries it");
    ticks(s, 3518 - s->snapshot.tick);
    split = sc_board_split_call(&s->snapshot, p, SC_BOARD_CREW);
    CHECK(s->snapshot.tick == 3518 && split && strcmp(split, "ILLEGAL PITCH") == 0 && sc_ride_balk_name(&s->snapshot, p) == NULL,
          "the cross and the ruling share the last split frame");
    ticks(s, 1);
    CHECK(s->snapshot.tick == 3519 && !sc_ride_balk_call(&s->snapshot, p) && !sc_board_split_call(&s->snapshot, p, SC_BOARD_CREW),
          "the split expires exactly three seconds after tick 3339");
    ticks(s, sc_incident_crew_end(&revealed) - 1 - s->snapshot.tick);
    CHECK(s->snapshot.tick == 3526 && sc_ride_jumbotron(&s->snapshot, p, &has, &carried) == SC_BOARD_CREW && has && same_result(&carried, &unanswered) &&
              !sc_ride_balk_name(&s->snapshot, p) && !sc_board_split_call(&s->snapshot, p, SC_BOARD_CREW),
          "the fan keeps the cross alone through 3526");
    ticks(s, 1);
    sc_board_overlays o = sc_ride_board_overlays(&s->snapshot, p);
    CHECK(s->snapshot.tick == 3527 && sc_ride_jumbotron(&s->snapshot, p, &has, &carried) == SC_BOARD_PITCHER, "the pitcher's programme at 3527");
    CHECK(!sc_board_split_call(&s->snapshot, p, SC_BOARD_PITCHER), "the pitcher returns to full width when fan coverage ends");
    CHECK(o.has_result && same_result(&o.result, &unanswered) && !sc_ride_balk_name(&s->snapshot, p), "the cross outlasts the call");
    CHECK(!o.badge, "and the badge: the cross alone (chapter 30)");
    // A later call still gets its own panel after the crew leaves, while the cross masks the standalone caption.
    sc_snapshot sooner = s->snapshot;
    sooner.ride.last_throw = call_at(SC_OUTCOME_ILLEGAL_PITCH, 3399);
    sooner.ride.last_throw_tick = 3399;
    split = sc_board_split_call(&sooner, p, SC_BOARD_PITCHER);
    CHECK(split && strcmp(split, "ILLEGAL PITCH") == 0 && !sc_ride_balk_name(&sooner, p), "a lingering cross cannot hide the split");
    // If the cross clears sooner, the standalone caption returns for the remaining 39 ticks.
    sooner.ride.last_result_tick = 3300;
    int first = -1, last = -1, count = 0;
    for (int t = 3527; t < 3640; t++) {
        sooner.tick = t;
        const char *name = sc_ride_balk_name(&sooner, p);
        if (name && strcmp(name, "ILLEGAL PITCH") == 0) {
            first = first < 0 ? t : first, last = t, count++;
        }
    }
    CHECK(first == 3540 && last == 3578 && count == 39, "clear from 3540, gone at 3579 (%d to %d)", first, last);
    // Revision 3, chapter 30: once clear, the home badge returns beside the call, and stays when the call expires.
    sooner.tick = 3539;
    CHECK(!sc_ride_board_overlays(&sooner, p).badge, "no badge under the result");
    sooner.tick = 3540;
    sc_board_overlays want = {false, {0}, "ILLEGAL PITCH", true}, got = sc_ride_board_overlays(&sooner, p);
    CHECK(sc_board_overlays_equal(&got, &want), "the call beside the badge at 3540");
    sooner.tick = 3579;
    sc_board_overlays want_later = {false, {0}, NULL, true};
    got = sc_ride_board_overlays(&sooner, p);
    CHECK(sc_board_overlays_equal(&got, &want_later), "the badge alone once the call expires");
    ticks(s, 3608 - s->snapshot.tick);
    CHECK(sc_ride_jumbotron(&s->snapshot, p, &has, &carried) == SC_BOARD_PITCHER, "the pitcher's programme to 3608");
    ticks(s, 1);
    CHECK(s->snapshot.tick == 3609 && s->snapshot.ride.pitcher.crew == SC_CREW_FREE &&
              !sc_crew_live(&s->snapshot, s->game.figures, s->game.figure_count, p, &live),
          "the crew free at 3609");
    CHECK(!s->snapshot.ride.pitcher.in_view && sc_ride_cart_opacity(&s->snapshot) == 1, "him off the picture, the Bullpen Cart as it is");
    CHECK(same_camera(sc_session_camera(s), sc_camera_turret(&s->snapshot.car, p, SC_ONE, 0, NULL)) && s->snapshot.ride.zoom == SC_ONE, "the cannon's view again");
    CHECK(sc_ride_jumbotron(&s->snapshot, p, &has, &carried) == SC_BOARD_WHALEY && has && same_result(&carried, &unanswered), "the native game with the cross");
    sc_shot_free(&capture);
    sc_shot_free(&plate);
    sc_shot_free(&him);
    board_close(&b);

    board w;
    if (!board_open(&w, 0)) {
        return;
    }
    sc_pitcher_hand wild;
    sc_pitcher_hand_init(&wild, SC_PITCH_WILD);
    play_pitcher(&w, &wild, 3700, fielded_now);
    sc_shot settled;
    sc_shot_init(&settled);
    sc_ball_shot(&w.c, &w.s.snapshot, &settled);
    CHECK(sc_shot_count(&settled, SC_SHOT_PART_BALL) == 1 && sc_ride_jumbotron(&w.s.snapshot, &w.s.parameters, &has, &carried) == SC_BOARD_BALL,
          "the wild pitch's ball on the board, once");
    int row;
    if (sc_stands_row(w.s.snapshot.ride.pitcher.ball.pos, &w.s.parameters, &row)) {
        CHECK(sc_shot_count(&settled, SC_SHOT_PART_TORSO) > 0 && !sc_paint_equal(settled.backdrop, sc_look_field) &&
                  !sc_paint_equal(settled.backdrop, sc_look_dirt),
              "in the stands, the fans round it over their tier");
    } else {
        CHECK(sc_paint_equal(settled.backdrop, sc_look_field), "in center field, the grass behind it");
    }
    sc_shot_free(&settled);
    board_close(&w);
}

static void fan_priority_keeps_expired_balks_away(void) {
    // SessionTests.fanPriorityDoesNotReshowExpiredBalksOrInventPickoffHeadlines
    board d;
    if (!board_open(&d, 0)) {
        return;
    }
    sc_pitcher_hand drop;
    sc_pitcher_hand_init(&drop, SC_PITCH_DROP);
    play_pitcher(&d, &drop, 3700, called_now);
    const sc_snapshot *s = &d.s.snapshot;
    bool has;
    sc_alarm_result r;
    CHECK(s->ride.has_last_throw && s->ride.last_throw.outcome == SC_OUTCOME_DROPPED && s->ride.last_throw.points == 50 && s->ride.last_throw_tick == s->tick,
          "a dropped ball, 50 points, called now");
    CHECK(sc_ride_jumbotron(s, &d.s.parameters, &has, &r) == SC_BOARD_CREW, "the fan's reel on");
    CHECK(sc_ride_balk_name(s, &d.s.parameters) == NULL, "a balk cannot cover the fan reel");
    const char *split = sc_board_split_call(s, &d.s.parameters, SC_BOARD_CREW);
    CHECK(split && strcmp(split, "DROPPED BALL") == 0, "the dropped ball beside the reel");
    sc_incident fan = s->ride.incident;
    CHECK(s->ride.has_incident, "his request");
    // Move just the call earlier to exercise expiry during the request.
    sc_snapshot earlier = *s;
    earlier.ride.last_throw_tick = s->tick - SC_BALK_DISPLAY_TICKS;
    CHECK(sc_ride_jumbotron(&earlier, &d.s.parameters, &has, &r) == SC_BOARD_CREW && !sc_board_split_call(&earlier, &d.s.parameters, SC_BOARD_CREW),
          "the fan returns to full width on the call's expiry tick");
    ticks(&d.s, sc_incident_crew_end(&fan) - d.s.snapshot.tick);
    CHECK(sc_ride_jumbotron(s, &d.s.parameters, &has, &r) != SC_BOARD_CREW, "the reel over");
    CHECK(s->tick >= s->ride.last_throw_tick + SC_BALK_DISPLAY_TICKS, "the call's clock run out");
    CHECK(sc_ride_balk_name(s, &d.s.parameters) == NULL, "an expired call does not return after the fan");
    board_close(&d);
    board k;
    if (!board_open(&k, 0)) {
        return;
    }
    sc_pitcher_hand pickoff;
    sc_pitcher_hand_init(&pickoff, SC_PITCH_PICKOFF);
    play_pitcher(&k, &pickoff, 3700, called_now);
    s = &k.s.snapshot;
    CHECK(s->ride.has_last_throw && s->ride.last_throw.outcome == SC_OUTCOME_PICKOFF && s->ride.last_throw.points == 0 && s->ride.last_throw_tick == s->tick,
          "a pickoff, no points, called now");
    CHECK(sc_ride_balk_name(s, &k.s.parameters) == NULL, "no headline for a pickoff");
    CHECK(!sc_board_split_call(s, &k.s.parameters, SC_BOARD_CREW), "a pickoff cannot split the fan picture");
    board_close(&k);
}

static void every_result_marks_a_check_or_a_cross(void) {
    // SessionTests.aDollsResultIsMarkedACheckForEveryRightCallAndAnXForTheRest
    const int checks[2] = {SC_SHOT_SERVED, SC_SHOT_HELD_FIRE};
    const int crosses[6] = {SC_SHOT_TOO_SOON, SC_SHOT_UNWANTED, SC_SHOT_WRONG_ITEM, SC_SHOT_WRONG_FAN, SC_SHOT_MISS, SC_SHOT_MISSED_REQUEST};
    for (int i = 0; i < 2; i++) {
        CHECK(sc_shot_success(checks[i]), "result %d: a check", checks[i]);
    }
    for (int i = 0; i < 6; i++) {
        CHECK(!sc_shot_success(crosses[i]), "result %d: a cross", crosses[i]);
    }
}

/// The display's half of RevisionThreeFieldTests.theScriptedPlaysShowOneBallAndTheSameFielderInBothViews.
static board *one_ball_board;
static int one_ball_checked, one_ball_wrong;

static bool one_ball_in_both_views(board *b) {
    const sc_snapshot *snap = &b->s.snapshot;
    const sc_pitcher_snapshot *pz = &snap->ride.pitcher;
    if ((pz->in_view || pz->has_throw) && snap->tick % 3 == 0) {
        sc_shot shot;
        sc_shot_init(&shot);
        sc_ball_shot(&one_ball_board->c, snap, &shot);
        const sc_shot_piece *drawn = first_part(&shot, SC_SHOT_PART_BALL);
        bool ok = sc_shot_count(&shot, SC_SHOT_PART_BALL) == 1;
        sc_v3f world = sc_field_ball_position(&b->field, snap);
        sc_pinhole cam = sc_camera_crew_ball(snap);
        float x, y;
        if (drawn && sc_pinhole_project(&cam, world, SC_CREW_W, SC_CREW_H, &x, &y)) {
            ok = ok && hypotf(drawn->points[0].x - x, drawn->points[0].y - y) < 0.01f;
        }
        one_ball_checked++;
        one_ball_wrong += !ok;
        sc_shot_free(&shot);
    }
    return snap->ride.has_last_throw && snap->tick >= snap->ride.last_throw_tick + 150;
}

static void the_scripted_plays_show_one_ball(void) {
    const int kinds[5] = {SC_PITCH_BASE, SC_PITCH_PICKOFF, SC_PITCH_DROP, SC_PITCH_OWN, SC_PITCH_PLATE};
    for (int k = 0; k < 5; k++) {
        board b;
        if (!board_open(&b, 0)) {
            return;
        }
        one_ball_board = &b;
        one_ball_checked = one_ball_wrong = 0;
        sc_pitcher_hand hand;
        sc_pitcher_hand_init(&hand, kinds[k]);
        play_pitcher(&b, &hand, 3700, one_ball_in_both_views);
        CHECK(one_ball_checked > 20 && one_ball_wrong == 0, "kind %d: one ball on the board, where the world draws it (%d of %d wrong)", kinds[k], one_ball_wrong,
              one_ball_checked);
        board_close(&b);
    }
}

// MARK: The parts, written again from the Swift's lines

static void the_press_box_cameras(void) {
    sc_stadium_parameters p = stadium();
    // Cameras.pressBox = SceneMapping.scene(x: 0, y: 14, z: -30); fromPressBox's distance at least 1 m.
    sc_v3f box = sc_camera_press_box();
    CHECK(box.x == 0 && box.y == 14 && box.z == 30, "the press box at the scene's (0, 14, 30)");
    const sc_v3f targets[4] = {V(0, 1, 0), V(3, 0.5f, -20), V(0, 14, 30.5f), V(0, 14, 30)};
    for (int i = 0; i < 4; i++) {
        float heights[2] = {6, 3.5f};
        for (int h = 0; h < 2; h++) {
            sc_pinhole c = sc_camera_from_press_box(targets[i], heights[h]);
            float distance = len3(sub3(targets[i], box));
            distance = distance >= 1 ? distance : 1;
            float fov = (float)(2 * atan((double)(heights[h] / 2 / distance)) * 180 / M_PI);
            CHECK(same_v3(c.position, box) && same_v3(c.target, targets[i]) && c.fov_degrees == fov, "fromPressBox %d at %g m", i, heights[h]);
        }
    }
    const sc_pitcher_parameters *pz = &p.ride.pitcher;
    sc_pinhole pitcher = sc_camera_crew_pitcher(&p);
    CHECK(same_camera(pitcher, sc_camera_from_press_box(sc_scene(sc_pitcher_point(pz, pz->middle)), 3.5f)), "crewPitcher: his middle, 3.5 m");
    CHECK(same_camera(sc_camera_crew_infield(SC_CUT_MOUND, &p), pitcher), "the mound is the pitcher's camera");
    // InfieldCut.target and .pictureHeight.
    const double places[4][3] = {{-0.3, 0.85, -0.3}, {18.45, 1.0, 19.7}, {0, 1.0, 35.0}, {-18.4, 1.0, 18.3}};
    const float heights[5] = {3.5f, 3.5f, 4.5f, 8, 4.5f};
    for (int cut = 0; cut < SC_INFIELD_CUTS; cut++) {
        sc_v3f t = cut == SC_CUT_MOUND ? sc_scene(sc_pitcher_point(pz, pz->middle)) : sc_scene_xyz(places[cut - 1][0], places[cut - 1][1], places[cut - 1][2]);
        CHECK(same_v3(sc_infield_cut_target(cut, &p), t) && sc_infield_cut_picture_height(cut) == heights[cut], "the %s cut's place and height",
              sc_infield_cut_names[cut]);
        if (cut != SC_CUT_MOUND) {
            CHECK(same_camera(sc_camera_crew_infield(cut, &p), sc_camera_from_press_box(t, heights[cut])), "the %s cut from the press box", sc_infield_cut_names[cut]);
        }
    }
    for (int t = -500; t < 3000; t += 7) {
        int at = t > 0 ? t : 0;
        CHECK(sc_infield_cut_at(t) == (at / 240) % 5, "the cut at %d", t);
    }
}

static void the_feed_detail(void) {
    // FeedDetail: a key's first frame decides by its cutoff; within one programme each switch holds inside its band;
    // a cut to another programme starts every switch afresh.
    sc_feed_detail f;
    sc_feed_detail_init(&f);
    sc_feed_detail_begin(&f, 0);
    CHECK(sc_feed_detail_update(&f, 3, 96, SC_DETAIL_FINE) && !sc_feed_detail_update(&f, 4, 95.9f, SC_DETAIL_FINE), "first frames decide by the cutoff");
    CHECK(sc_feed_detail_update(&f, 3, 92, SC_DETAIL_FINE) && !sc_feed_detail_update(&f, 4, 100, SC_DETAIL_FINE), "each holds within its band");
    CHECK(!sc_feed_detail_update(&f, 3, 90, SC_DETAIL_FINE) && sc_feed_detail_update(&f, 4, 102, SC_DETAIL_FINE), "and switches beyond it");
    sc_feed_detail_begin(&f, 0);
    CHECK(!sc_feed_detail_update(&f, 3, 92, SC_DETAIL_FINE), "the same programme keeps its switches");
    sc_feed_detail_begin(&f, 1);
    CHECK(sc_feed_detail_update(&f, 3, 96, SC_DETAIL_FINE) && f.count == 1, "another programme starts afresh");
    CHECK(sc_feed_detail_update(&f, SC_FEED_BALL_SEAMS, 24, SC_DETAIL_COARSE) && !sc_feed_detail_update(&f, -2, 23.9f, SC_DETAIL_COARSE),
          "the seams' switch at the coarse band");
    CHECK(SC_DETAIL_COARSE == 24 && SC_DETAIL_FEED_SCALE == 0.835f && SC_FEED_BALL_SEAMS == -1, "DetailBands.coarse, .feedScale and FeedDetail.ballSeams");
}

static void the_stands_rows_and_the_turf(void) {
    sc_stadium_parameters p = stadium();
    // RideRig.standsRow: none inside the wall, else the last row whose ring the point has reached.
    double cx = sc_fixed_to_double(p.stands.centre.x), cz = sc_fixed_to_double(p.stands.centre.z);
    double wall = sc_fixed_to_double(p.ride.pitcher.wall_radius);
    for (double r = 0; r < 200; r += 0.73) {
        sc_vec3 at = sc_v3(sc_fixed_from_double(cx + r * 0.6), 0, sc_fixed_from_double(cz + r * 0.8));
        double dx = sc_fixed_to_double(at.x) - cx, dz = sc_fixed_to_double(at.z) - cz, radius = sqrt(dx * dx + dz * dz);
        int row = -7, want = 0;
        for (int k = 0; k < p.stands.row_count; k++) {
            want = radius >= sc_fixed_to_double(p.stands.rows[k].radius) ? k : want;
        }
        bool in = sc_stands_row(at, &p, &row);
        CHECK(in == (radius >= wall) && (!in || row == want), "the row at %g m: %d", radius, row);
    }
    // RideRig.wearPieces: the worn cells within 14 m of the target, a cell square each at 0.012 m, behind the rest.
    sc_turf_wear wear;
    sc_turf_wear_initial(&wear, p.seed);
    // The press box's camera on the seeded older wear: on the first worn cell.
    sc_turf_level first_worn = {0, 0, 0};
    int all = sc_turf_levels(&wear, NULL, NULL, 0);
    sc_turf_level *every = malloc(sizeof(sc_turf_level) * (size_t)(all > 0 ? all : 1));
    sc_turf_levels(&wear, NULL, every, all);
    for (int i = 0; i < all && first_worn.level == 0; i++) {
        first_worn = every[i].level > 80 ? every[i] : first_worn;
    }
    free(every);
    sc_pinhole cam = sc_camera_from_press_box(sc_scene_xyz(((double)first_worn.x + 0.5) * 0.2, 0, ((double)first_worn.z + 0.5) * 0.2), SC_BALL_PICTURE_HEIGHT);
    sc_projector pr = sc_projector_make(&cam);
    sc_shot shot;
    sc_shot_init(&shot);
    sc_paint worn = sc_paint_make(0.45, 0.4, 0.22);
    sc_wear_pieces(&wear, cam.target, 14, worn, &pr, &shot);
    int n = sc_turf_levels(&wear, NULL, NULL, 0);
    sc_turf_level *levels = malloc(sizeof(sc_turf_level) * (size_t)(n > 0 ? n : 1));
    sc_turf_levels(&wear, NULL, levels, n);
    int expected = 0, k = 0;
    bool same = true;
    double tx = (double)cam.target.x, tz = -(double)cam.target.z;
    for (int i = 0; i < n; i++) {
        double x = ((double)levels[i].x + 0.5) * 0.2, z = ((double)levels[i].z + 0.5) * 0.2;
        int stage = levels[i].level == 0 ? 0 : levels[i].level <= 80 ? 1 : levels[i].level <= 180 ? 2 : 3;
        if (!(fabs(x - tx) < 14 && fabs(z - tz) < 14) || stage == 0) {
            continue;
        }
        sc_v3f mid = V((float)x, (float)0.012, -(float)z);
        float h = (float)(0.2 / 2);
        const sc_v3f corners[4] = {V(-h, 0, -h), V(h, 0, -h), V(h, 0, h), V(-h, 0, h)};
        sc_v2f q[4];
        int m = 0;
        for (int c = 0; c < 4; c++) {
            m += sc_projector_point(&pr, add3(mid, corners[c]), &q[m]);
        }
        if (m != 4) {
            continue;
        }
        expected++;
        const sc_shot_piece *piece = k < shot.count ? &shot.pieces[k++] : NULL;
        const sc_paint paints[4] = {{0, 0, 0}, {0.2, 0.42, 0.18}, worn, {0.16, 0.15, 0.14}};
        same = same && piece && piece->part == SC_SHOT_PART_WEAR && piece->count == 4 && sc_paint_equal(piece->paint, paints[stage]) &&
               piece->depth == len3(sub3(mid, cam.position)) + 50 && piece->light == 1;
        for (int c = 0; same && c < 4; c++) {
            same = piece->points[c].x == q[c].x && piece->points[c].y == q[c].y;
        }
    }
    CHECK(same && expected == shot.count && expected > 20, "the worn turf round a worn cell, cell by cell (%d pieces)", shot.count);
    free(levels);
    sc_shot_free(&shot);
    sc_turf_wear_free(&wear);
}

static void the_kit_on_the_board(void) {
    sc_stadium_parameters p = stadium();
    for (int which = 0; which < 2; which++) {
        const sc_cast_package *pkg = test_cast_package(which);
        if (!pkg) {
            continue;
        }
        sc_field_cast cast;
        sc_field_cast_make(&cast, pkg, p.seed, &p);
        sc_game game;
        sc_game_init(&game, &p);
        sc_input none = sc_input_none();
        sc_snapshot s = sc_game_step(&game, &none);
        int kits[3] = {0};
        for (int i = 0; i < cast.count; i++) {
            sc_athlete_state st = sc_field_state(&cast, i, &s);
            sc_depiction d;
            sc_field_depiction(&cast, i, &st, &d);
            sc_figure_part parts[160];
            int n = sc_field_equipment_parts(&cast, i, &d, parts, 160);
            int role = cast.athletes[i].role;
            if (role == SC_ROLE_OFFICIAL || role == SC_ROLE_RUNNER) {
                CHECK(n == 0, "%s: no kit for the %s", package_ids[which], cast.athletes[i].name);
                continue;
            }
            fc_part body[SC_DEPICTION_PARTS];
            int nb = sc_depiction_parts(&d, body, SC_DEPICTION_PARTS, NULL);
            sc_anchors a;
            sc_anchors_from_parts(&d, body, nb, &a);
            const fc_part *hand = NULL;
            for (int k = 0; k < nb && !hand; k++) {
                hand = strcmp(body[k].name, "hand") == 0 ? &body[k] : NULL;
            }
            float h = d.person->build.head;
            if (pkg->constructed_props && !d.person->stacked) {
                // Field r2: the library's bat or glove, placed and painted from the package by slot.
                fc_part raw[96];
                int board_prop = role == SC_ROLE_BATTER ? SC_BOARD_BAT : SC_BOARD_GLOVE;
                double unit = role == SC_ROLE_BATTER ? (double)(0.84f / 181.5f) : (double)(0.4f * h / 43);
                int m = sc_board_prop_parts_at(board_prop, unit, 0, false, raw, 96);
                bool same = n == m && n > 0;
                for (int k = 0; same && k < n; k++) {
                    same = sc_paint_equal(parts[k].paint, sc_prop_paint(&pkg->board, board_prop, raw[k].slot)) && parts[k].radii.x == raw[k].radii[0];
                }
                CHECK(same, "%s: the %s's constructed %s", package_ids[which], cast.athletes[i].name, role == SC_ROLE_BATTER ? "bat" : "glove");
                kits[role == SC_ROLE_BATTER ? 1 : 0]++;
                if (role != SC_ROLE_BATTER && hand && n > 0) {
                    // The heel at the wrist: the frame's origin, the hand's axes turned when its z faces forward.
                    sc_v3f f[3];
                    sc_field_glove_frame(V(hand->ax[0], hand->ax[1], hand->ax[2]), V(hand->ay[0], hand->ay[1], hand->ay[2]), V(hand->az[0], hand->az[1], hand->az[2]), f);
                    sc_v3f wrist = V(d.skeleton.hands[0][0], d.skeleton.hands[0][1], d.skeleton.hands[0][2]);
                    sc_v3f c = add3(wrist, add3(add3(mul3(f[0], raw[0].centre[0]), mul3(f[1], raw[0].centre[1])), mul3(f[2], raw[0].centre[2])));
                    CHECK(same_v3(parts[0].centre, c), "%s: the glove's first part placed at the wrist", package_ids[which]);
                }
                continue;
            }
            CHECK(n == 1, "%s: one piece of kit for the %s", package_ids[which], cast.athletes[i].name);
            if (n != 1) {
                continue;
            }
            if (role == SC_ROLE_BATTER) {
                // FigureConstruction.segment("bat", grip, tip, radius: 0.028, depth: 0.028, overlap: 0).
                sc_v3f grip = V((a.left_grip.x + a.right_grip.x) / 2, (a.left_grip.y + a.right_grip.y) / 2, (a.left_grip.z + a.right_grip.z) / 2);
                sc_v3f along = V(0.25f, 0.9f, 0.45f);
                along = mul3(along, 1 / len3(along));
                sc_v3f tip = add3(grip, mul3(along, 0.84f));
                CHECK(strcmp(parts[0].name, "bat") == 0 && parts[0].shape == 0 && parts[0].radii.x == 0.028f && parts[0].radii.z == 0.028f &&
                          parts[0].radii.y == len3(sub3(tip, grip)) / 2 && sc_paint_equal(parts[0].paint, pkg->board.bat_wood),
                      "%s: the bat, 0.84 m along the accepted direction, in the package's wood", package_ids[which]);
                kits[1]++;
            } else {
                CHECK(strcmp(parts[0].name, "glove") == 0 && parts[0].shape == (d.person->stacked ? 1 : 0) && same_v3(parts[0].centre, a.left_grip) &&
                          parts[0].radii.x == 0.2f * h && parts[0].radii.y == 0.27f * h && parts[0].radii.z == 0.12f * h &&
                          sc_paint_equal(parts[0].paint, pkg->board.glove_leather),
                      "%s: the glove on the left grip, in the package's leather", package_ids[which]);
                kits[0]++;
            }
        }
        CHECK(kits[0] >= 9 && kits[1] == 1, "%s: nine gloves and a bat (%d, %d)", package_ids[which], kits[0], kits[1]);
        // FieldCast.marks as the board draws them: the numeral in the look's accent, then the cap device in the shirt's
        // colour on a band (the home side's folded tab) or the accent (the visitors' panels).
        int numbered = 0, devices = 0;
        for (int i = 0; i < cast.count; i++) {
            sc_athlete_state st = sc_field_state(&cast, i, &s);
            sc_depiction d;
            sc_field_depiction(&cast, i, &st, &d);
            sc_figure_part parts[160];
            int n = sc_field_marks_parts(&cast, i, &d, parts, 160);
            const float *accent = d.person->colours[FC_PAINT_ACCENT], *shirt = d.person->colours[FC_PAINT_SHIRT];
            const float *device = d.person->look.pattern == FC_PATTERN_BAND ? shirt : accent;
            bool ordered = true, painted = true;
            int k = 0;
            for (; k < n && strcmp(parts[k].name, "numeral") == 0; k++) {
                painted = painted && sc_paint_equal(parts[k].paint, sc_paint_make(accent[0], accent[1], accent[2]));
                numbered += k == 0;
            }
            for (int first = k; k < n; k++) {
                ordered = ordered && strcmp(parts[k].name, "cap-device") == 0;
                painted = painted && sc_paint_equal(parts[k].paint, sc_paint_make(device[0], device[1], device[2]));
                devices += k == first;
            }
            CHECK(ordered && painted && (n > 0) == sc_field_has_marks(&cast, i), "%s: the %s's marks", package_ids[which], cast.athletes[i].name);
        }
        CHECK(which == 1 ? numbered == 0 && devices == 0 : numbered >= 9 && devices >= 9, "%s: %d numbers and %d cap devices", package_ids[which], numbered,
              devices);
        sc_game_free(&game);
    }
}

static void the_ball_in_the_stands_and_its_seams(void) {
    board b;
    if (!board_open(&b, 0)) {
        return;
    }
    sc_session *s = &b.s;
    const sc_stadium_parameters *p = &s->parameters;
    ticks(s, 100);
    // RideRig.ballShot with the ball among the fans: the tier's paint lit 0.8 behind it, and every fan within 4 m drawn.
    sc_snapshot in_stands = s->snapshot;
    // Between the two nearest fans.
    int one = 0, two = 1;
    float nearest = 1e9f;
    for (int k = 0; k < b.people.figure_count; k++) {
        for (int j = k + 1; j < b.people.figure_count; j++) {
            float d = len3(sub3(sc_scene(sc_figure_torso(&b.people.figures[j])), sc_scene(sc_figure_torso(&b.people.figures[k]))));
            if (d < nearest) {
                nearest = d, one = k, two = j;
            }
        }
    }
    const sc_figure *f1 = &s->game.figures[one], *f2 = &s->game.figures[two];
    in_stands.ride.pitcher.ball.pos = sc_v3((f1->x + f2->x) / 2, (f1->torso_y + f2->torso_y) / 2, (f1->z + f2->z) / 2);
    sc_shot shot;
    sc_shot_init(&shot);
    sc_ball_shot(&b.c, &in_stands, &shot);
    int row = -1;
    bool stands = sc_stands_row(in_stands.ride.pitcher.ball.pos, p, &row);
    CHECK(stands && sc_paint_equal(shot.backdrop, sc_paint_lit(sc_look_tiers[row < 2 ? row : 2], 0.8)), "the ball in row %d: its tier behind it", row);
    CHECK(!shot.infield.camera.fov_degrees && !shot.infield.count, "no diamond behind a ball in the stands");
    sc_shot fans;
    sc_shot_init(&fans);
    sc_pinhole cam = sc_camera_crew_ball(&in_stands);
    sc_projector pr = sc_projector_make(&cam);
    sc_v3f ball = sc_scene(in_stands.ride.pitcher.ball.pos);
    int near = 0;
    for (int k = 0; k < b.people.figure_count && k < in_stands.crowd_count; k++) {
        if (!(len3(sub3(sc_scene(sc_figure_torso(&b.people.figures[k])), ball)) < 4)) {
            continue;
        }
        sc_person_key key;
        sc_depiction d;
        sc_frame frame;
        if (sc_spectator_key(&b.people, &in_stands, k, &key) && sc_spectator_depiction(&b.people, k, &key, &d) && sc_spectator_frame(&b.people, k, &frame)) {
            sc_figure_part support[64];
            int ns = sc_portrait_support(b.package, &d, support, 64);
            sc_portrait_person(&d, &frame, &pr, support, ns, SC_SUBJECT_SPECTATOR, &fans);
            near++;
        }
    }
    // Every piece that is no athlete's, the turf's or the ball's (its glow, the ball and its seams) is a fan's.
    float ball_depth = len3(sub3(sc_field_ball_position(&b.field, &in_stands), cam.position)) - SC_LOOK_BASEBALL;
    int spectators = 0;
    for (int i = 0; i < shot.count; i++) {
        const sc_shot_piece *piece = &shot.pieces[i];
        bool ball_piece = piece->part == SC_SHOT_PART_GLOW || piece->part == SC_SHOT_PART_BALL || (piece->part == SC_SHOT_PART_TRACE && piece->depth == ball_depth - 0.002f);
        spectators += piece->athlete < 0 && piece->part != SC_SHOT_PART_WEAR && !ball_piece;
    }
    CHECK(near >= 2 && spectators == fans.count, "the %d fans within 4 m of it, as PortraitDrawing draws them (%d of %d pieces)", near, spectators, fans.count);
    // The ball half a metre over each fan in turn: the fans within 4 m drawn, and none farther, where some stand 4 to 6 m
    // off.
    int placed = 0, matched = 0, beyond = 0;
    for (int anchor = 0; anchor < b.people.figure_count && anchor < in_stands.crowd_count; anchor++) {
        const sc_figure *f = &s->game.figures[anchor];
        sc_snapshot over = in_stands;
        over.ride.pitcher.ball.pos = sc_v3(f->x, f->torso_y + sc_fixed_from_double(0.5), f->z);
        sc_v3f at = sc_scene(over.ride.pitcher.ball.pos);
        if (!sc_stands_row(over.ride.pitcher.ball.pos, p, &row)) {
            continue;
        }
        sc_pinhole over_cam = sc_camera_crew_ball(&over);
        sc_projector over_pr = sc_projector_make(&over_cam);
        sc_shot_clear(&fans);
        bool depicted_all = true;
        for (int k = 0; k < b.people.figure_count && k < over.crowd_count; k++) {
            float d = len3(sub3(sc_scene(sc_figure_torso(&b.people.figures[k])), at));
            beyond += d >= 4 && d < 6;
            if (!(d < 4)) {
                continue;
            }
            sc_person_key key;
            sc_depiction dep;
            sc_frame frame;
            if (!(sc_spectator_key(&b.people, &over, k, &key) && sc_spectator_depiction(&b.people, k, &key, &dep) && sc_spectator_frame(&b.people, k, &frame))) {
                depicted_all = false;
                continue;
            }
            sc_figure_part support[64];
            int ns = sc_portrait_support(b.package, &dep, support, 64);
            sc_portrait_person(&dep, &frame, &over_pr, support, ns, SC_SUBJECT_SPECTATOR, &fans);
        }
        if (!depicted_all) {
            continue;
        }
        sc_ball_shot(&b.c, &over, &shot);
        float over_depth = len3(sub3(sc_field_ball_position(&b.field, &over), over_cam.position)) - SC_LOOK_BASEBALL;
        int theirs = 0;
        for (int i = 0; i < shot.count; i++) {
            const sc_shot_piece *piece = &shot.pieces[i];
            bool ball_piece = piece->part == SC_SHOT_PART_GLOW || piece->part == SC_SHOT_PART_BALL || (piece->part == SC_SHOT_PART_TRACE && piece->depth == over_depth - 0.002f);
            theirs += piece->athlete < 0 && piece->part != SC_SHOT_PART_WEAR && !ball_piece;
        }
        placed++;
        matched += theirs == fans.count;
    }
    CHECK(placed > 20 && matched == placed && beyond > 0, "over each of %d fans, those within 4 m drawn (%d), with %d fans 4 to 6 m off", placed, matched, beyond);
    sc_shot_free(&fans);
    // The seams on the ball (Field r2's, from the middle band): the library's chain links whose middles face the camera
    // by more than 0.2, each an eight-point outline 2 mm before the ball in the seam's paint, in the library's order, at
    // the mound's and the plate's cuts with the ball at 50 places about each target, some links on either side of the
    // cutoff; drawn with no switches and through the feed's own, which the first frame of each cut sets.
    sc_coverage_context direct = b.c, switched = b.c;
    direct.feed_detail = NULL;
    sc_feed_detail feed;
    sc_feed_detail_init(&feed);
    switched.feed_detail = &feed;
    sc_snapshot loose = s->snapshot;
    int fielder, since;
    for (int k = 0; k < 2000 && sc_field_fielding(&b.field, &loose, &fielder, &since); k++) {
        sc_session_advance(s);
        loose = s->snapshot;
    }
    fc_part links[96];
    int n = sc_board_prop_parts_at(SC_BOARD_BASEBALL, (double)0.2f / 11.5, 1, false, links, 96), placements = 0, outlines = 0, wrong = 0;
    int short_of = 0, past = 0;
    float least = 1e9f;
    const int cuts[2] = {SC_CUT_MOUND, SC_CUT_PLATE};
    for (int which = 0; which < 2; which++) {
        sc_pinhole cut_cam = sc_camera_crew_infield(cuts[which], p);
        sc_projector cp = sc_projector_make(&cut_cam);
        sc_v3f look = sub3(cut_cam.target, cut_cam.position);
        look = mul3(look, 1 / len3(look));
        sc_v3f right = V(-look.z, 0, look.x);
        right = mul3(right, 1 / len3(right));
        sc_v3f up = V(right.y * look.z - right.z * look.y, right.z * look.x - right.x * look.z, right.x * look.y - right.y * look.x);
        for (int u = -2; u <= 2; u++) {
            for (int v = -2; v <= 2; v++) {
                for (int w = 0; w < 2; w++) {
                    sc_v3f want_at = add3(add3(cut_cam.target, mul3(right, 1.5f * (float)u)), add3(mul3(up, 1.5f * (float)v), mul3(look, -6.0f * (float)w)));
                    sc_snapshot moved = loose;
                    moved.tick = cuts[which] * 240 + (loose.tick % 240);
                    moved.ride.pitcher.ball.pos = sc_v3(sc_fixed_from_double(want_at.x), sc_fixed_from_double(want_at.y), sc_fixed_from_double(-want_at.z));
                    if (sc_field_fielding(&b.field, &moved, &fielder, &since)) {
                        continue;
                    }
                    sc_v3f at = sc_field_ball_position(&b.field, &moved);
                    float depth = len3(sub3(at, cut_cam.position)) - SC_LOOK_BASEBALL;
                    float size = sc_detail_pixels(2 * SC_LOOK_BASEBALL, len3(sub3(at, cut_cam.position)), cut_cam.fov_degrees, SC_CREW_H * SC_DETAIL_FEED_SCALE);
                    least = size < least ? size : least;
                    for (int via = 0; via < 2; via++) {
                        sc_infield_shot(via == 0 ? &direct : &switched, &moved, &shot);
                        sc_v3f toward = sub3(cut_cam.position, at);
                        toward = mul3(toward, 1 / len3(toward));
                        int k = 0;
                        while (k < shot.count && !(shot.pieces[k].part == SC_SHOT_PART_TRACE && shot.pieces[k].depth == depth - 0.002f)) {
                            k++;
                        }
                        bool same = true;
                        for (int i = 0; i < n && i < 96; i++) {
                            size_t len = strlen(links[i].name);
                            if (len == 0 || links[i].name[len - 1] != '~') {
                                continue;
                            }
                            sc_v3f c = V(links[i].centre[0], links[i].centre[1], links[i].centre[2]);
                            float facing = dot3(mul3(c, 1 / len3(c)), toward);
                            sc_v2f outline[8];
                            int m = sc_projector_ellipsoid(&cp, add3(at, c), V(links[i].ax[0], links[i].ax[1], links[i].ax[2]), V(links[i].ay[0], links[i].ay[1], links[i].ay[2]),
                                                           V(links[i].az[0], links[i].az[1], links[i].az[2]), V(links[i].radii[0], links[i].radii[1], links[i].radii[2]), 8, outline);
                            short_of += m > 0 && facing > 0.1f && !(facing > 0.2f);
                            past += m > 0 && facing > 0.2f && facing <= 0.3f;
                            if (!(facing > 0.2f) || m == 0) {
                                continue;
                            }
                            const sc_shot_piece *piece = k < shot.count ? &shot.pieces[k++] : NULL;
                            same = same && piece && piece->part == SC_SHOT_PART_TRACE && piece->depth == depth - 0.002f && piece->count == m && piece->light == 1 &&
                                   sc_paint_equal(piece->paint, sc_prop_paint(&b.package->board, SC_BOARD_BASEBALL, links[i].slot));
                            for (int q = 0; same && q < m; q++) {
                                same = piece->points[q].x == outline[q].x && piece->points[q].y == outline[q].y;
                            }
                            outlines += same;
                        }
                        same = same && !(k < shot.count && shot.pieces[k].part == SC_SHOT_PART_TRACE && shot.pieces[k].depth == depth - 0.002f);
                        placements += via == 0;
                        wrong += !same;
                    }
                }
            }
        }
    }
    CHECK(placements == 100 && wrong == 0 && least >= SC_DETAIL_COARSE && outlines > 600,
          "the seams at %d places, %d outlines as the library's links project (%d wrong; the smallest ball %g px)", placements, outlines, wrong, least);
    CHECK(short_of > 0 && past > 0, "links facing 0.1 to 0.2 (%d, left off) and 0.2 to 0.3 (%d, drawn)", short_of, past);
    sc_infield_shot(&b.c, &s->snapshot, &shot);
    int cut = sc_infield_cut_at(s->snapshot.tick);
    sc_pinhole infield = sc_camera_crew_infield(cut, p);
    sc_projector ip = sc_projector_make(&infield);
    // RideRig.field's turf: the worn cells within 14 m of what the camera looks at, as wearPieces draws them.
    sc_shot turf;
    sc_shot_init(&turf);
    sc_wear_pieces(&s->presenter.wear, infield.target, 14, b.package->board.worn, &ip, &turf);
    CHECK(sc_shot_count(&shot, SC_SHOT_PART_WEAR) == turf.count, "the %s cut's worn turf (%d cells)", sc_infield_cut_names[cut], turf.count);
    sc_shot_free(&turf);
    sc_shot_free(&shot);
    board_close(&b);
}

void test_board_coverage(void) {
    the_ball_in_the_stands_and_its_seams();
    the_fan_keeps_the_board_while_baseball_continues();
    fan_priority_keeps_expired_balks_away();
    every_result_marks_a_check_or_a_cross();
    the_scripted_plays_show_one_ball();
    the_press_box_cameras();
    the_feed_detail();
    the_stands_rows_and_the_turf();
    the_kit_on_the_board();
}

// MARK: The infield's cuts

static void the_board_cuts_about_the_infield(void) {
    // SessionTests.theJumbotronCutsAboutTheInfieldWhileNothingElseIsOn
    const int order[6] = {SC_CUT_MOUND, SC_CUT_PLATE, SC_CUT_FIRST, SC_CUT_SECOND, SC_CUT_THIRD, SC_CUT_MOUND};
    bool cycle = true;
    for (int i = 0; i < 6; i++) {
        cycle = cycle && sc_infield_cut_at(i * SC_INFIELD_CUT_TICKS) == order[i];
    }
    CHECK(cycle && sc_infield_cut_at(239) == SC_CUT_MOUND && sc_infield_cut_at(240) == SC_CUT_PLATE && SC_INFIELD_CUT_TICKS == 240, "the cuts' cycle");
    board b;
    if (!board_open(&b, 0)) {
        return;
    }
    const sc_stadium_parameters *p = &b.s.parameters;
    for (int cut = 0; cut < SC_INFIELD_CUTS; cut++) {
        sc_pinhole cam = sc_camera_crew_infield(cut, p);
        float x, y;
        bool seen = sc_pinhole_project(&cam, sc_infield_cut_target(cut, p), SC_CREW_W, SC_CREW_H, &x, &y);
        CHECK(seen && same_v3(cam.position, sc_camera_press_box()) && fabsf(x - 240) < 0.5f && fabsf(y - 135) < 0.5f, "%s on its place", sc_infield_cut_names[cut]);
    }
    CHECK(same_camera(sc_camera_crew_infield(SC_CUT_MOUND, p), sc_camera_crew_pitcher(p)), "the pitcher framed as while every camera is on him");
    sc_session *s = &b.s;
    sc_shot shot;
    sc_shot_init(&shot);
    ticks(s, 100 - s->snapshot.tick);
    const sc_pitcher_snapshot *pz = &s->snapshot.ride.pitcher;
    bool on[3] = {false};
    for (int i = 0; i < pz->runner_count; i++) {
        on[pz->runners[i]] = true;
    }
    CHECK(on[SC_BASE_FIRST] && !on[SC_BASE_SECOND] && on[SC_BASE_THIRD], "runners on first and third");
    sc_infield_shot(&b.c, &s->snapshot, &shot);
    bool middle = false;
    for (int i = 0; i < shot.count; i++) {
        const sc_shot_piece *head = &shot.pieces[i];
        float sum = 0;
        for (int k = 0; k < head->count; k++) {
            sum += head->points[k].x;
        }
        middle = middle || (head->part == SC_SHOT_PART_PLAYER_HEAD && on_picture(head) && fabsf(sum / (float)(head->count > 0 ? head->count : 1) - 240) < 10);
    }
    CHECK(sc_infield_cut_at(100) == SC_CUT_MOUND && sc_paint_equal(shot.backdrop, sc_look_dirt) && shows_team(&shot, &b.field, "home", 0, 480) && middle,
          "the pitcher in the middle, over the dirt");
    ticks(s, 300 - s->snapshot.tick);
    sc_infield_shot(&b.c, &s->snapshot, &shot);
    CHECK(sc_infield_cut_at(300) == SC_CUT_PLATE && shows_team(&shot, &b.field, "home", 0, 480) && shows_team(&shot, &b.field, "visitor", 0, 480),
          "the catcher and the batter");
    ticks(s, 600 - s->snapshot.tick);
    bool has;
    sc_alarm_result r;
    CHECK(sc_ride_jumbotron(&s->snapshot, p, &has, &r) == SC_BOARD_BOARD && sc_infield_cut_at(600) == SC_CUT_FIRST, "the board's own programme at 600, first");
    sc_infield_shot(&b.c, &s->snapshot, &shot);
    CHECK(shows_team(&shot, &b.field, "home", 0, 480) && shows_team(&shot, &b.field, "visitor", 0, 480) && sc_paint_equal(shot.backdrop, sc_look_dirt),
          "the first baseman and the runner");
    ticks(s, 800 - s->snapshot.tick);
    sc_infield_shot(&b.c, &s->snapshot, &shot);
    CHECK(sc_infield_cut_at(800) == SC_CUT_SECOND && shows_team(&shot, &b.field, "home", 0, 120) && shows_team(&shot, &b.field, "home", 360, 480),
          "the middle infielders either side");
    CHECK(!shows_team(&shot, &b.field, "visitor", 0, 480), "nobody on second");
    ticks(s, 1100 - s->snapshot.tick);
    CHECK(sc_ride_jumbotron(&s->snapshot, p, &has, &r) == SC_BOARD_RESULT, "the result's while at 1,100");
    sc_infield_shot(&b.c, &s->snapshot, &shot);
    CHECK(sc_infield_cut_at(1100) == SC_CUT_THIRD && shows_team(&shot, &b.field, "home", 0, 480) && shows_team(&shot, &b.field, "visitor", 0, 480),
          "the third baseman and the runner");
    sc_shot_free(&shot);
    board_close(&b);
}

static void the_cycle_keeps_its_clock(void) {
    // RevisionThreeDisplayTests.theInfieldCycleKeepsItsClockUnderEveryInterruption
    board b;
    if (!board_open(&b, 0)) {
        return;
    }
    const sc_stadium_parameters *p = &b.s.parameters;
    sc_snapshot base = b.s.snapshot;
    base.ride.has_last_throw = false;
    base.ride.jumbo.has_zoom = false;
    base.ride.interlude.has_on = false;
    CHECK(sc_infield_cut_at(239) == SC_CUT_MOUND && sc_infield_cut_at(240) == SC_CUT_PLATE && sc_infield_cut_at(480) == SC_CUT_FIRST, "the cuts at 239, 240, 480");
    // Each interruption covers the 239 to 240 cut and ends inside the plate's interval: the plate follows, not the mound.
    sc_incident featured = incident(220, 300);
    const char *names[4] = {"the ball", "the native game", "the phone", "a featured fan"};
    const int shows[4] = {SC_BOARD_BALL, SC_BOARD_WHALEY, SC_BOARD_FAN, SC_BOARD_CREW};
    for (int k = 0; k < 4; k++) {
        bool holds = true;
        for (int t = 230; t <= 300; t++) {
            sc_snapshot c = constructed(&base, t, k == 0 ? SC_CREW_BALL : k == 2 ? SC_CREW_FAN : SC_CREW_FREE, k == 1, k == 3 ? &featured : NULL, -1);
            bool has;
            sc_alarm_result r;
            holds = holds && shows_at(&c, p, &has, &r) == shows[k] && !has;
        }
        CHECK(holds, "%s holds the picture", names[k]);
        sc_snapshot back = constructed(&base, 301, SC_CREW_FREE, false, NULL, -1);
        bool has;
        sc_alarm_result r;
        CHECK(shows_at(&back, p, &has, &r) == SC_BOARD_BOARD && sc_infield_cut_at(back.tick) == SC_CUT_PLATE, "after %s, the plate", names[k]);
    }
    bool clock = true;
    for (int t = 0; t < 1200; t++) {
        clock = clock && sc_infield_cut_at(t) == (t / 240) % 5;
    }
    CHECK(clock, "the cycle reads the simulation tick alone");
    board_close(&b);
}

static void the_badges_corner_stays_clear(void) {
    // RevisionThreeDisplayTests.theBadgesCornerStaysClearOfEveryCoverageSubject
    sc_stadium_parameters p = stadium();
    double corner_w = SC_BOARD_BADGE_REACH, corner_h = 2 * SC_BOARD_MARGIN + SC_BOARD_BADGE_DEVICE_H;
    sc_pinhole cams[12];
    sc_v3f points[12];
    int n = 0;
    for (int cut = 0; cut < SC_INFIELD_CUTS; cut++, n++) {
        cams[n] = sc_camera_crew_infield(cut, &p);
        points[n] = sc_infield_cut_target(cut, &p);
    }
    const double balls[7][2] = {{0.0, 0.0}, {0.0, 18.44}, {18.45, 19.7}, {-18.4, 18.3}, {0.0, 60.0}, {40.0, 90.0}, {-70.0, 50.0}};
    for (int i = 0; i < 7; i++, n++) {
        points[n] = sc_scene_xyz(balls[i][0], 1.0, balls[i][1]);
        cams[n] = sc_camera_from_press_box(points[n], SC_BALL_PICTURE_HEIGHT);
    }
    for (int i = 0; i < n; i++) {
        float x, y;
        bool seen = sc_pinhole_project(&cams[i], points[i], SC_CREW_W, SC_CREW_H, &x, &y);
        bool in_corner = x >= 0 && x < corner_w && y >= 0 && y < corner_h;
        CHECK(seen && !in_corner && fabsf(x - 240) < 1, "subject %d mid-picture, clear of the badge's corner (%g, %g)", i, x, y);
    }
}

// Look at the background alone. A runner or the catcher's gear can hide part of a base in the finished picture.
static void the_diamond_tracks_the_camera(void) {
    static const sc_v3f landmark[SC_INFIELD_CUTS] = {
        {0, 0.254f, -18.44f}, {0, 0.034f, -0.12f}, {19.4f, 0.09f, -19.4f}, {0, 0.09f, -38.8f}, {-19.4f, 0.09f, -19.4f}
    };
    sc_canvas canvas;
    if (!sc_canvas_init(&canvas, 480, 270)) {
        CHECK(false, "allocate the board's canvas");
        return;
    }
    sc_shot shot;
    sc_shot_init(&shot);
    for (int which = 0; which < 2; which++) {
        board b;
        if (!board_open(&b, which)) {
            continue;
        }
        const sc_stadium_parameters *p = &b.s.parameters;
        sc_snapshot snap = b.s.snapshot;
        for (int i = 0; i < SC_INFIELD_CUTS; i++) {
            snap.tick = i * SC_INFIELD_CUT_TICKS;
            sc_infield_shot(&b.c, &snap, &shot);
            if (which == 1) {
                CHECK(!shot.infield.camera.fov_degrees && !shot.infield.count, "Shapes keeps its plain %s background", sc_infield_cut_names[i]);
                continue;
            }
            sc_pinhole cam = sc_camera_crew_infield(i, p);
            int visible = 0;
            for (int j = 0; j < b.field.count; j++) {
                visible += sc_field_is_visible(&b.field, j, &snap);
            }
            CHECK(same_camera(shot.infield.camera, cam) && shot.infield.count == visible,
                  "%s uses the crew camera and casts one shadow per visible athlete", sc_infield_cut_names[i]);
            sc_infield_draw(&shot.infield, &canvas);
            float x, y;
            bool seen = sc_pinhole_project(&cam, landmark[i], SC_CREW_W, SC_CREW_H, &x, &y) &&
                        x >= 0 && x < SC_CREW_W && y >= 0 && y < SC_CREW_H;
            const float *pixel = seen ? canvas.pixels + 4 * ((int)y * canvas.w + (int)x) : NULL;
            CHECK(pixel && pixel[0] > 0.65f && pixel[1] > 0.60f && pixel[2] > 0.53f && pixel[3] == 1,
                  "white mark at the %s landmark under the players", sc_infield_cut_names[i]);
        }
        if (which == 0) {
            sc_pitcher_shot(&b.c, &snap, &shot);
            CHECK(same_camera(shot.infield.camera, sc_camera_crew_pitcher(p)), "rubber and pitcher share a camera");
            sc_ball_shot(&b.c, &snap, &shot);
            CHECK(same_camera(shot.infield.camera, sc_camera_crew_ball(&snap)), "the background follows the ball");
            sc_shot_clear(&shot);
            CHECK(!shot.infield.camera.fov_degrees && !shot.infield.count, "a new portrait starts with a clear background");
        }
        board_close(&b);
    }
    sc_shot_free(&shot);
    sc_canvas_free(&canvas);
}

void test_board_cuts(void) {
    the_diamond_tracks_the_camera();
    the_board_cuts_about_the_infield();
    the_cycle_keeps_its_clock();
    the_badges_corner_stays_clear();
}

// MARK: The overlays

static void the_result_stands_alone(void) {
    // RevisionThreeDisplayTests.theResultStandsAloneAndTheBadgeReturnsBesideACurrentCall
    board b;
    if (!board_open(&b, 0)) {
        return;
    }
    const sc_stadium_parameters *p = &b.s.parameters;
    sc_snapshot base = b.s.snapshot;
    base.ride.has_last_throw = true;
    base.ride.last_throw = call_at(SC_OUTCOME_ILLEGAL_PITCH, 100);
    base.ride.last_throw_tick = 100;
    base.ride.jumbo.has_zoom = false;
    base.ride.interlude.has_on = false;
    const int crews[3] = {SC_CREW_BALL, SC_CREW_PITCHER, SC_CREW_FREE};
    for (int k = 0; k < 3; k++) {
        sc_snapshot c = constructed(&base, 150, crews[k], false, NULL, 140);
        sc_board_overlays covered = sc_ride_board_overlays(&c, p);
        CHECK(covered.has_result && !covered.caption && !covered.badge, "crew %d: the mark alone", crews[k]);
        // The obstruction ends early (a result from tick 0 clears at 240): the call returns for its remaining ticks, the
        // badge beside it, and the badge stays when the call expires at 280.
        c = constructed(&base, 240, crews[k], false, NULL, 0);
        sc_board_overlays back = sc_ride_board_overlays(&c, p), want = {false, {0}, "ILLEGAL PITCH", true};
        CHECK(sc_board_overlays_equal(&back, &want), "crew %d: the call returns beside the badge", crews[k]);
        bool all = true;
        for (int t = 240; t <= 279; t++) {
            c = constructed(&base, t, crews[k], false, NULL, 0);
            all = all && sc_ride_board_overlays(&c, p).caption != NULL;
        }
        CHECK(all, "crew %d: through 279", crews[k]);
        c = constructed(&base, 280, crews[k], false, NULL, 0);
        sc_board_overlays after = sc_ride_board_overlays(&c, p), later = {false, {0}, NULL, true};
        CHECK(sc_board_overlays_equal(&after, &later), "crew %d: the badge alone at 280", crews[k]);
    }
    // A featured fan or the phone: neither the caption nor the badge, with or without a result.
    sc_incident featured = incident(120, 160);
    const int at[2] = {150, 200};
    for (int i = 0; i < 2; i++) {
        sc_snapshot a = constructed(&base, at[i], SC_CREW_FREE, false, &featured, -1), f = constructed(&base, at[i], SC_CREW_FAN, false, NULL, -1);
        sc_board_overlays oa = sc_ride_board_overlays(&a, p), of = sc_ride_board_overlays(&f, p);
        CHECK(!oa.caption && !oa.badge && !of.caption && !of.badge, "at %d: no caption or badge over a fan", at[i]);
    }
    // The native game keeps the accepted eligibility for the call and never shows the badge.
    sc_snapshot native = constructed(&base, 150, SC_CREW_FREE, true, NULL, -1);
    sc_board_overlays on = sc_ride_board_overlays(&native, p);
    CHECK(on.caption && strcmp(on.caption, "ILLEGAL PITCH") == 0 && !on.badge, "the native game: the call, no badge");
    board_close(&b);
}

static void the_longest_call_fits_beside_either_badge(void) {
    // RevisionThreeDisplayTests.theLongestCallFitsBesideEitherPackagesBadge, measured in the venue's alphabet.
    for (int which = 0; which < 2; which++) {
        const sc_cast_package *pkg = test_cast_package(which);
        if (!pkg) {
            continue;
        }
        const sc_board_badge *look = &pkg->board.badge;
        double reach = SC_BOARD_MARGIN + (look->folded_tab ? SC_BOARD_BADGE_DEVICE_W + SC_BOARD_BADGE_SPACING : 0) +
                       ceil(sc_board_text_width(look->short_name, SC_BOARD_BADGE_FONT)) + 2 * SC_BOARD_BADGE_PADDING_H;
        CHECK(look->shown && reach <= SC_BOARD_BADGE_REACH, "%s's badge reaches %g of %g points", package_ids[which], reach, SC_BOARD_BADGE_REACH);
        CHECK(fabs(sc_board_badge_reach(look) - (reach - ceil(sc_board_text_width(look->short_name, SC_BOARD_BADGE_FONT)) +
                                                  sc_board_text_width(look->short_name, SC_BOARD_BADGE_FONT))) < 1e-9,
              "%s: the badge drawn reaches what was measured", package_ids[which]);
        printf("%s: the badge reaches %g points from the face's left edge\n", package_ids[which], reach);
    }
    // Every call's headline at full size, against the room the badge leaves; the text may scale down to half.
    double room = sc_board_caption_width(true) - 2 * SC_BOARD_CAPTION_PADDING_H;
    for (int outcome = 0; outcome < SC_OUTCOME_PICKOFF; outcome++) {
        const char *headline = sc_outcome_headline(outcome);
        double width = ceil(sc_board_text_width(headline, SC_BOARD_CAPTION_FONT));
        double scale = room / width < 1 ? room / width : 1;
        CHECK(scale >= SC_BOARD_CAPTION_MINIMUM_SCALE, "%s needs %g", headline, scale);
        printf("%s: %g points at full size, drawn at %.2f beside the badge\n", headline, width, scale);
        for (const char *c = headline; *c; c++) {
            CHECK(*c == ' ' || sc_art_has_glyph((uint32_t)(unsigned char)*c), "the venue's alphabet letters %c", *c);
        }
    }
    CHECK(sc_board_caption_width(false) == SC_CREW_W - 2 * SC_BOARD_MARGIN, "the caption's room without the badge");
    CHECK(sc_board_caption_width(true) == 480 - 2 * (112 + 6), "BoardLayout.captionWidth beside the badge: 244 points");
}

static void a_call_keeps_its_own_clock(void) {
    // ViewTests.aCallKeepsItsOwnClockThroughCutawaysAndResults (whose constructed ticks show the pitcher by default)
    board b;
    if (!board_open(&b, 0)) {
        return;
    }
    const sc_stadium_parameters *p = &b.s.parameters;
    CHECK(p->ride.alarm.result_shown == 240 && SC_BALK_DISPLAY_TICKS == 180, "fan results last four seconds and balks last three");
    sc_snapshot base = b.s.snapshot;
    base.ride.has_last_throw = true;
    base.ride.last_throw = call_at(SC_OUTCOME_ILLEGAL_PITCH, 100);
    base.ride.last_throw_tick = 100;
    base.ride.jumbo.has_zoom = false;
    base.ride.interlude.has_on = false;
    sc_snapshot c = constructed(&base, 99, SC_CREW_PITCHER, false, NULL, -1);
    CHECK(sc_ride_balk_call(&c, p) == NULL, "none at 99");
    c = constructed(&base, 100, SC_CREW_PITCHER, false, NULL, -1);
    CHECK(sc_ride_balk_call(&c, p) && strcmp(sc_ride_balk_call(&c, p), "ILLEGAL PITCH") == 0, "from 100");
    c = constructed(&base, 279, SC_CREW_FAN, false, NULL, -1);
    CHECK(sc_ride_balk_call(&c, p) && strcmp(sc_ride_balk_call(&c, p), "ILLEGAL PITCH") == 0, "through 279, shown or not");
    c = constructed(&base, 280, SC_CREW_PITCHER, false, NULL, -1);
    CHECK(sc_ride_balk_call(&c, p) == NULL, "none at 280");
    // A cutaway suppresses the standalone caption from 120 through 199. It returns for the remaining 80 ticks.
    int shown = 0;
    bool right = true;
    for (int t = 90; t < 460; t++) {
        int crew = t >= 120 && t <= 199 ? SC_CREW_FAN : SC_CREW_PITCHER;
        c = constructed(&base, t, crew, false, NULL, -1);
        bool on = sc_ride_balk_name(&c, p) != NULL;
        bool want = (t >= 100 && t <= 119) || (t >= 200 && t <= 279);
        right = right && on == want;
        shown += on;
    }
    CHECK(right && shown - 20 == 80, "shown 100 to 119 and 200 to 279 (%d)", shown);
    // A fan result covering the rest of the caption window cannot revive the caption on expiry.
    bool never = true;
    for (int t = 200; t < 460; t++) {
        int crew = t >= 120 && t <= 199 ? SC_CREW_FAN : SC_CREW_PITCHER;
        sc_snapshot a = constructed(&base, t, crew, false, NULL, 100), d = constructed(&base, t, crew, false, NULL, 200);
        never = never && sc_ride_balk_name(&a, p) == NULL && sc_ride_balk_name(&d, p) == NULL;
    }
    CHECK(never, "a covering result hides it for good");
    // No timer extension: the call's clock is the same with or without the suppression.
    bool clock = true;
    for (int t = 90; t < 460; t++) {
        c = constructed(&base, t, SC_CREW_PITCHER, false, NULL, -1);
        clock = clock && (sc_ride_balk_call(&c, p) != NULL) == (t >= 100 && t <= 279);
    }
    CHECK(clock, "the call's own clock, 100 through 279");
    board_close(&b);
}

static void every_balk_gets_three_seconds_of_split_screen(void) {
    sc_stadium_parameters p;
    sc_session_base(390, 844, 20261101, &p);
    sc_snapshot base = {0};
    base.ride.has_last_throw = true;
    base.ride.last_throw_tick = 100;
    sc_incident live = incident(90, 310);
    const char *const titles[] = {"UNOCCUPIED BASE", "ILLEGAL PITCH", "NO BALL ON RUBBER", "DROPPED BALL", NULL, NULL};
    for (int outcome = SC_OUTCOME_UNOCCUPIED_BASE; outcome <= SC_OUTCOME_HIS_OWN; outcome++) {
        base.ride.last_throw = call_at(outcome, 100);
        for (int feed = SC_BOARD_CREW; feed <= SC_BOARD_BOARD; feed++) {
            sc_snapshot c = constructed(&base, 99, SC_CREW_FREE, feed == SC_BOARD_WHALEY, feed == SC_BOARD_CREW ? &live : NULL,
                                        feed == SC_BOARD_RESULT ? 95 : -1);
            c.ride.jumbo.has_zoom = feed == SC_BOARD_WHALEY;
            for (; c.tick <= 280; c.tick++) {
                const char *want = c.tick >= 100 && c.tick < 280 ? titles[outcome] : NULL;
                const char *split = sc_board_split_call(&c, &p, feed);
                if (want ? !split || strcmp(split, want) != 0 : split != NULL) {
                    break;
                }
            }
            CHECK(c.tick == 281, "outcome %d on %s: split mismatch at tick %d", outcome, sc_board_shows_name(feed), c.tick);
        }
    }
}

static void the_overlay_table_holds(void) {
    // ViewTests.theOverlayTableHoldsForEveryProgram (constructed ticks show the pitcher by default)
    board b;
    if (!board_open(&b, 0)) {
        return;
    }
    const sc_stadium_parameters *p = &b.s.parameters;
    sc_snapshot base = b.s.snapshot;
    base.ride.has_last_throw = true;
    base.ride.last_throw = call_at(SC_OUTCOME_ILLEGAL_PITCH, 100);
    base.ride.last_throw_tick = 100;
    base.ride.jumbo.has_zoom = false;
    base.ride.interlude.has_on = false;
    const int crews[3] = {SC_CREW_BALL, SC_CREW_PITCHER, SC_CREW_FREE};
    for (int k = 0; k < 3; k++) {
        sc_snapshot c = constructed(&base, 150, crews[k], false, NULL, -1);
        sc_board_overlays clear = sc_ride_board_overlays(&c, p);
        CHECK(clear.caption && strcmp(clear.caption, "ILLEGAL PITCH") == 0 && !clear.has_result && clear.badge, "crew %d: the call beside the badge", crews[k]);
        c = constructed(&base, 150, crews[k], false, NULL, 140);
        sc_board_overlays covered = sc_ride_board_overlays(&c, p);
        CHECK(!covered.caption && covered.has_result && covered.result.result == SC_SHOT_MISSED_REQUEST && !covered.badge, "crew %d: the result alone", crews[k]);
        c = constructed(&base, 400, crews[k], false, NULL, -1);
        sc_board_overlays quiet = sc_ride_board_overlays(&c, p);
        CHECK(!quiet.caption && !quiet.has_result && quiet.badge, "crew %d: the badge alone", crews[k]);
    }
    // The phone spectator: the result on the board, never the caption or the badge.
    sc_snapshot c = constructed(&base, 150, SC_CREW_FAN, false, NULL, 140);
    sc_board_overlays phone = sc_ride_board_overlays(&c, p);
    CHECK(!phone.caption && phone.has_result && !phone.badge, "the phone: the result");
    c = constructed(&base, 150, SC_CREW_FAN, false, NULL, -1);
    sc_board_overlays phone_call = sc_ride_board_overlays(&c, p);
    CHECK(sc_board_split_call(&c, p, SC_BOARD_FAN), "a fan feed alone cannot interrupt the split");
    c.ride.interlude.has_on = true;
    CHECK(sc_ride_balk_call(&c, p) && !sc_board_split_call(&c, p, SC_BOARD_FAN), "a current call leaves the phone visit full width");
    c = constructed(&base, 400, SC_CREW_FAN, false, NULL, -1);
    CHECK(!phone_call.caption && !sc_ride_board_overlays(&c, p).badge, "the phone: no caption, no badge");
    // A featured request hides the caption and the badge, live or in its post-decision hold.
    sc_incident live = incident(120, 160);
    c = constructed(&base, 150, SC_CREW_FREE, false, &live, -1);
    bool has;
    sc_alarm_result r;
    sc_board_overlays request = sc_ride_board_overlays(&c, p);
    CHECK(shows_at(&c, p, &has, &r) == SC_BOARD_CREW && !has && !request.caption && !request.has_result && !request.badge, "a live request: nothing over it");
    sc_incident decided = live;
    decided.ended = 160;
    decided.result = SC_SHOT_MISSED_REQUEST;
    c = constructed(&base, 180, SC_CREW_PITCHER, false, &decided, 160);
    sc_board_overlays hold = sc_ride_board_overlays(&c, p);
    CHECK(hold.has_result && hold.result.result == SC_SHOT_MISSED_REQUEST && !hold.caption && !hold.badge, "the reaction shows its result");
    // The native game keeps baseline eligibility only with no visible result, and never shows the badge.
    c = constructed(&base, 150, SC_CREW_FREE, true, NULL, -1);
    sc_board_overlays native = sc_ride_board_overlays(&c, p);
    CHECK(native.caption && strcmp(native.caption, "ILLEGAL PITCH") == 0 && !native.badge, "the native game: the call");
    c = constructed(&base, 150, SC_CREW_FREE, true, NULL, 140);
    sc_board_overlays native_result = sc_ride_board_overlays(&c, p);
    CHECK(!native_result.caption && native_result.has_result && !native_result.badge, "the native game: a result hides the call");
    // A pickoff or a catch by the pitcher himself makes no caption; a dropped ball is still a balk call.
    const int others[2] = {SC_OUTCOME_PICKOFF, SC_OUTCOME_HIS_OWN};
    for (int k = 0; k < 2; k++) {
        sc_snapshot other = constructed(&base, 150, SC_CREW_PITCHER, false, NULL, -1);
        other.ride.last_throw = call_at(others[k], 100);
        sc_board_overlays o = sc_ride_board_overlays(&other, p);
        CHECK(sc_ride_balk_call(&other, p) == NULL && !o.caption && o.badge, "outcome %d: no caption, the field picture clear", others[k]);
    }
    sc_snapshot wild = constructed(&base, 150, SC_CREW_PITCHER, false, NULL, -1);
    wild.ride.last_throw = call_at(SC_OUTCOME_NO_BALL, 100);
    const char *call = sc_ride_balk_name(&wild, p);
    const char *split = sc_board_split_call(&wild, p, SC_BOARD_PITCHER);
    CHECK(call && split && strcmp(split, call) == 0 && strcmp(call, "NO BALL ON RUBBER") == 0 && sc_board_caption_scale(call, true) == 1,
          "the no-ball caption moves to the split beside the question fan");
    sc_snapshot dropped = constructed(&base, 150, SC_CREW_PITCHER, false, NULL, -1);
    dropped.ride.last_throw = call_at(SC_OUTCOME_DROPPED, 100);
    CHECK(sc_ride_balk_name(&dropped, p) && strcmp(sc_ride_balk_name(&dropped, p), sc_outcome_headline(SC_OUTCOME_DROPPED)) == 0, "a dropped ball's call");
    board_close(&b);
}

static void the_home_badge_comes_from_the_package(void) {
    // ViewTests.theHomeBadgeComesFromThePackageAndNeverStandsForAResult
    for (int which = 0; which < 2; which++) {
        const sc_cast_package *pkg = test_cast_package(which);
        if (!pkg) {
            continue;
        }
        const sc_board_badge *badge = &pkg->board.badge;
        size_t letters = 0;
        for (const unsigned char *c = (const unsigned char *)badge->short_name; *c; c++) {
            letters += (*c & 0xC0) != 0x80;
        }
        CHECK(badge->shown, "%s names its fictional home side", package_ids[which]);
        CHECK(letters > 0 && letters <= 4, "%s: a short name of 1 to 4 characters", package_ids[which]);
        CHECK(!sc_paint_equal(badge->primary, badge->secondary), "%s: the badge reads against itself", package_ids[which]);
        CHECK(badge->folded_tab == (which == 0), "%s: only Field r2 draws the club's device beside the short name", package_ids[which]);
        for (const char *c = badge->short_name; *c; c++) {
            CHECK(sc_art_has_glyph((uint32_t)(unsigned char)*c), "the venue's alphabet letters %s's %c", package_ids[which], *c);
        }
    }
    CHECK(!sc_board_looks_default().badge.shown, "no package, no badge");
    sc_board_looks none = sc_board_looks_default();
    CHECK(sc_paint_equal(none.ball, sc_paint_make(1, 1, 1)) && sc_paint_equal(none.bat_wood, sc_paint_make(0.82, 0.66, 0.42)) &&
              sc_paint_equal(none.glove_leather, sc_paint_make(0.55, 0.32, 0.16)) && sc_paint_equal(none.worn, sc_paint_make(0.45, 0.4, 0.22)),
          "without a recipe: Look.white, FieldCast's wood and leather, the worn turf's colour");
}

/// A canvas pixel's straight colour.
static sc_rgba pixel(const sc_canvas *c, int x, int y) {
    const float *p = &c->pixels[(y * c->w + x) * 4];
    float a = p[3];
    return a > 0 ? sc_rgba_make(p[0] / a, p[1] / a, p[2] / a, a) : sc_rgba_make(0, 0, 0, 0);
}

static bool near_paint(sc_rgba c, sc_paint p, float alpha, float tol) {
    return fabsf(c.r - (float)p.r) < tol && fabsf(c.g - (float)p.g) < tol && fabsf(c.b - (float)p.b) < tol && fabsf(c.a - alpha) < tol;
}

static void the_badge_and_the_caption_on_the_face(void) {
    const sc_cast_package *field = test_cast_package(0), *shapes = test_cast_package(1);
    if (!field || !shapes) {
        return;
    }
    // HomeMarkShape.path(in:), written again: the mark's units in a box, s = min(w / 1.08, h / 0.76).
    const double tab[5][2] = {{-0.5, -0.31}, {0.5, -0.31}, {0.5, 0.12}, {0.31, 0.31}, {-0.5, 0.31}};
    const double stripe[4][2] = {{-0.5, -0.06}, {0.5, -0.06}, {0.5, 0.07}, {-0.5, 0.07}};
    const double back[4][2] = {{-0.5, -0.31}, {0.5, -0.31}, {0.42, -0.45}, {-0.58, -0.45}};
    const double rects[3][4] = {{8, 8.75, 32, 22.5}, {0, 0, 108, 76}, {3, 5, 50, 20}};
    for (int r = 0; r < 3; r++) {
        double x = rects[r][0], y = rects[r][1], w = rects[r][2], h = rects[r][3];
        double s = w / 1.08 < h / 0.76 ? w / 1.08 : h / 0.76;
        sc_v2f got[5];
        const double(*layers[3])[2] = {tab, stripe, back};
        const int counts[3] = {5, 4, 4};
        for (int l = 0; l < 3; l++) {
            int n = sc_home_mark(l, x, y, w, h, got);
            bool same = n == counts[l];
            for (int i = 0; same && i < n; i++) {
                same = got[i].x == (float)(x + (layers[l][i][0] + 0.58) * s) && got[i].y == (float)(y + (0.31 - layers[l][i][1]) * s);
            }
            CHECK(same, "the home mark's layer %d in box %d", l, r);
        }
    }
    // The badge on a clear face: the device's layers, the capsule in the primary with the secondary rim and lettering.
    sc_canvas c;
    sc_canvas_init(&c, 480, 270);
    sc_canvas_clear(&c, sc_rgba_make(0, 0, 0, 0));
    const sc_board_badge *badge = &field->board.badge;
    sc_board_badge_draw(&c, badge);
    double line = SC_BOARD_BADGE_FONT * SC_LETTERING_LINE + 2 * SC_BOARD_BADGE_PADDING_V;
    double device_y = SC_BOARD_MARGIN + (line - SC_BOARD_BADGE_DEVICE_H) / 2;
    double s = SC_BOARD_BADGE_DEVICE_W / 1.08 < SC_BOARD_BADGE_DEVICE_H / 0.76 ? SC_BOARD_BADGE_DEVICE_W / 1.08 : SC_BOARD_BADGE_DEVICE_H / 0.76;
#define MARK_X(u) ((int)(SC_BOARD_MARGIN + ((u) + 0.58) * s))
#define MARK_Y(v) ((int)(device_y + (0.31 - (v)) * s))
    CHECK(near_paint(pixel(&c, MARK_X(-0.3), MARK_Y(0.2)), badge->secondary, 1, 0.01f), "the tab in the secondary");
    CHECK(near_paint(pixel(&c, MARK_X(0.0), MARK_Y(0.005)), badge->primary, 1, 0.01f), "the stripe across it in the primary");
    CHECK(near_paint(pixel(&c, MARK_X(-0.2), MARK_Y(-0.38)), badge->primary, 1, 0.01f), "the return below in the primary");
    double cx = SC_BOARD_MARGIN + SC_BOARD_BADGE_DEVICE_W + SC_BOARD_BADGE_SPACING;
    double w = sc_board_text_width(badge->short_name, SC_BOARD_BADGE_FONT) + 2 * SC_BOARD_BADGE_PADDING_H;
    CHECK(near_paint(pixel(&c, (int)(cx + 4), (int)(SC_BOARD_MARGIN + line / 2)), badge->primary, 1, 0.01f), "the capsule's inside in the primary");
    CHECK(near_paint(pixel(&c, (int)(cx + w / 2), (int)(SC_BOARD_MARGIN)), badge->secondary, 1, 0.05f), "its rim in the secondary");
    int lettered = 0, outside = 0;
    for (int y = 0; y < 270; y++) {
        for (int x = 0; x < 480; x++) {
            sc_rgba q = pixel(&c, x, y);
            if (q.a > 0 && (x > (int)(cx + w + 2) || y > (int)(SC_BOARD_MARGIN + line + 2))) {
                outside++;
            }
            // A lettered pixel: nearer the secondary than the capsule's primary.
            float to_secondary = fabsf(q.r - (float)badge->secondary.r) + fabsf(q.g - (float)badge->secondary.g) + fabsf(q.b - (float)badge->secondary.b);
            float to_primary = fabsf(q.r - (float)badge->primary.r) + fabsf(q.g - (float)badge->primary.g) + fabsf(q.b - (float)badge->primary.b);
            if (x > cx + SC_BOARD_BADGE_PADDING_H - 1 && x < cx + w - SC_BOARD_BADGE_PADDING_H + 1 && y > SC_BOARD_MARGIN + 3 && y < SC_BOARD_MARGIN + line - 3 &&
                q.a > 0.99f && to_secondary < to_primary) {
                lettered++;
            }
        }
    }
    CHECK(outside == 0, "nothing beyond the badge (%d pixels)", outside);
    CHECK(lettered > 40, "the short name lettered in the secondary (%d pixels)", lettered);
    // The caption beside the badge: centred, the call in yellow on black at 0.7, scaled to its room.
    sc_canvas_clear(&c, sc_rgba_make(0, 0, 0, 0));
    // Retain the longer rule wording as a stress case for fitting a caption beside the badge.
    const char *call = sc_outcome_headline(SC_OUTCOME_NO_BALL);
    sc_board_caption_draw(&c, call, true);
    double scale = sc_board_caption_scale(call, true);
    double size = SC_BOARD_CAPTION_FONT * scale, cw = sc_board_text_width(call, size) + 2 * SC_BOARD_CAPTION_PADDING_H;
    double ch = size * SC_LETTERING_LINE + 2 * SC_BOARD_CAPTION_PADDING_V, mid = SC_BOARD_CAPTION_TOP + ch / 2;
    int left = 480, right = -1, yellow = 0;
    for (int x = 0; x < 480; x++) {
        if (pixel(&c, x, (int)mid).a > 0.5f) {
            left = x < left ? x : left, right = x > right ? x : right;
        }
    }
    for (int y = 0; y < 270; y++) {
        for (int x = 0; x < 480; x++) {
            yellow += near_paint(pixel(&c, x, y), sc_paint_make(1, 0.8, 0), 1, 0.01f);
        }
    }
    CHECK(scale < 1 && scale >= SC_BOARD_CAPTION_MINIMUM_SCALE && fabs(cw - (sc_board_caption_width(true))) < 1e-9, "the longest call scaled to its room (%g)", scale);
    CHECK(abs(left - (int)((480 - cw) / 2)) <= 1 && abs(right - (int)((480 + cw) / 2)) <= 1, "centred along the top (%d to %d)", left, right);
    CHECK(near_paint(pixel(&c, (int)((480 - cw) / 2 + 4), (int)mid), sc_paint_make(0, 0, 0), 0.7f, 0.01f), "black at 0.7");
    CHECK(yellow > 200, "lettered in yellow (%d pixels)", yellow);
    {
        // The capitals 0.7 of the scaled size, centred on the line inside the padding, from the padding's edge to the
        // text's width.
        int top = 270, bottom = -1, first_x = 480, last_x = -1;
        for (int y = 0; y < 270; y++) {
            for (int x = 0; x < 480; x++) {
                sc_rgba q = pixel(&c, x, y);
                if (q.a > 0.99f && q.r > 0.5f && q.b < 0.3f) {
                    top = y < top ? y : top, bottom = y > bottom ? y : bottom, first_x = x < first_x ? x : first_x, last_x = x > last_x ? x : last_x;
                }
            }
        }
        double cap = size * SC_LETTERING_CAP, want_top = SC_BOARD_CAPTION_TOP + SC_BOARD_CAPTION_PADDING_V + (size * SC_LETTERING_LINE - cap) / 2;
        double x0 = (480 - cw) / 2 + SC_BOARD_CAPTION_PADDING_H, x1 = x0 + sc_board_text_width(call, size);
        CHECK(fabs(top - want_top) <= 1 && fabs(bottom + 1 - (want_top + cap)) <= 1, "capitals %g tall from %g (rows %d to %d)", cap, want_top, top, bottom);
        CHECK(fabs(first_x - x0) <= 1 && fabs(last_x + 1 - x1) <= 1, "the text from %g to %g (%d to %d)", x0, x1, first_x, last_x);
    }
    {
        // The metrics in stadium/board.h: an E at 100 points, its line's top at 10, inked 70 rows from row 35 (its
        // 120-point line's middle 70), 44 columns wide (its four units less the stroke's round).
        sc_canvas_clear(&c, sc_rgba_make(0, 0, 0, 0));
        sc_board_text_draw(&c, "E", 10, 10, 100, sc_rgba_make(1, 1, 1, 1));
        int top = 270, bottom = -1, first_x = 480, last_x = -1;
        for (int y = 0; y < 270; y++) {
            for (int x = 0; x < 480; x++) {
                if (pixel(&c, x, y).a > 0.5f) {
                    top = y < top ? y : top, bottom = y > bottom ? y : bottom, first_x = x < first_x ? x : first_x, last_x = x > last_x ? x : last_x;
                }
            }
        }
        CHECK(SC_LETTERING_CAP == 0.7 && SC_LETTERING_LINE == 1.2 && top == 35 && bottom == 104 && first_x == 10 && last_x == 53,
              "an E at 100 points: rows %d to %d, columns %d to %d", top, bottom, first_x, last_x);
    }
    CHECK(sc_board_caption_scale(call, false) == 1, "full size without the badge");
    // The canvas paints the same face at twice the size.
    sc_canvas big;
    sc_canvas_init(&big, 960, 540);
    sc_canvas_clear(&big, sc_rgba_make(0, 0, 0, 0));
    sc_board_caption_draw(&big, call, true);
    CHECK(near_paint(pixel(&big, (int)((480 - cw) + 8), (int)(2 * mid)), sc_paint_make(0, 0, 0), 0.7f, 0.01f), "the caption twice the size on a canvas twice the size");
    // The overlays in JumbotronFace's order: no badge where the package has none, and the caption then has the face's room.
    sc_canvas_clear(&c, sc_rgba_make(0, 0, 0, 0));
    sc_board_looks none = sc_board_looks_default();
    sc_board_overlays o = {false, {0}, call, true};
    sc_board_overlays_draw(&c, &o, SC_BOARD_PITCHER, &none);
    double full = sc_board_text_width(call, SC_BOARD_CAPTION_FONT) + 2 * SC_BOARD_CAPTION_PADDING_H;
    left = 480;
    for (int x = 0; x < 480; x++) {
        left = pixel(&c, x, (int)(SC_BOARD_CAPTION_TOP + (SC_BOARD_CAPTION_FONT * SC_LETTERING_LINE + 8) / 2)).a > 0.5f && x < left ? x : left;
    }
    CHECK(abs(left - (int)((480 - full) / 2)) <= 1 && pixel(&c, 20, 20).a == 0, "no badge, the caption at full size");
    // The strip over Whaley's programme is 48 points tall, over the others 57.
    sc_board_overlays result = {true, result_at(SC_SHOT_SERVED, 0), NULL, false};
    const int programmes[2] = {SC_BOARD_WHALEY, SC_BOARD_RESULT};
    const float heights[2] = {48, 57};
    for (int k = 0; k < 2; k++) {
        sc_canvas_clear(&c, sc_rgba_make(0, 0, 0, 0));
        sc_board_overlays_draw(&c, &result, programmes[k], &field->board);
        int top = 270;
        for (int y = 269; y >= 0 && pixel(&c, 5, y).a > 0.5f; y--) {
            top = y;
        }
        CHECK(top == 270 - (int)heights[k], "the strip %g points tall over programme %d (from row %d)", heights[k], programmes[k], top);
    }
    // Split a checked fan and a clear mound. Even the longest reason must fit entirely in its panel.
    sc_canvas mound;
    sc_canvas_init(&mound, c.w, c.h);
    sc_canvas_clear(&mound, sc_rgba_make(0, 0, 0, 0));
    sc_board_split_draw(&c, &mound, "NO BALL ON RUBBER");
    CHECK(pixel(&c, 120, 240).a > 0.99f && pixel(&c, 360, 217).a == 0, "the check is centred under the fan and stays off the pitcher");
    int first = c.w, last = -1;
    for (int y = 225; y < c.h; y++) {
        for (int x = 243; x < c.w; x++) {
            if (pixel(&c, x, y).r < 0.5f) {
                first = x < first ? x : first;
                last = x > last ? x : last;
            }
        }
    }
    CHECK(first >= 246 && last < 475 && last - first > 200, "the long ruling leaves margins on both sides (%d to %d)", first, last);
    sc_canvas_free(&mound);
    // The venue's L, as its glyph table has it: a stem and a foot of 0.8 units in a 4 by 6 cell.
    float quads[8][8];
    int nq = sc_art_lettering_quads("L", 6, quads, 8);
    const float stem[8] = {0, 0, 0.8f, 0, 0.8f, 6, 0, 6}, foot[8] = {0.8f, 0, 3.8f, 0, 3.8f, 0.8f, 0.8f, 0.8f};
    CHECK(nq == 2 && memcmp(quads[0], stem, sizeof stem) == 0 && memcmp(quads[1], foot, sizeof foot) == 0, "the venue's L");
    nq = sc_art_lettering_quads("LL", 6, quads, 8);
    CHECK(nq == 4 && quads[2][0] == 5.2f, "the next letter 4 units on and 1.2 apart");
    sc_canvas_free(&big);
    sc_canvas_free(&c);
#undef MARK_X
#undef MARK_Y
}

void test_board_overlays(void) {
    the_result_stands_alone();
    the_longest_call_fits_beside_either_badge();
    a_call_keeps_its_own_clock();
    every_balk_gets_three_seconds_of_split_screen();
    the_overlay_table_holds();
    the_home_badge_comes_from_the_package();
    the_badge_and_the_caption_on_the_face();
}

// MARK: Both packages on the same recording

/// RevisionThreeReleaseTests.boardPicture: the picture the board shows now, as the face draws it; false for Whaley's.
static bool board_picture(board *b, sc_shot *out) {
    const sc_snapshot *s = &b->s.snapshot;
    bool has;
    sc_alarm_result r;
    switch (sc_ride_jumbotron(s, &b->s.parameters, &has, &r)) {
    case SC_BOARD_CREW: return sc_crew_shot(&b->c.shot, s, out);
    case SC_BOARD_BALL:
    case SC_BOARD_PITCHER:
    case SC_BOARD_FAN: return sc_live_shot(&b->c, s, out);
    case SC_BOARD_RESULT:
    case SC_BOARD_BOARD: sc_infield_shot(&b->c, s, out); return true;
    default: return false;
    }
}

/// RevisionThreeReleaseTests.players: each athlete a picture shows on its face, by team and role.
static void drawn_players(const sc_shot *shot, const sc_field_cast *field, int counts[SC_CAST_ROLES]) {
    bool shown[SC_FIELD_ATHLETES] = {false};
    for (int i = 0; i < shot->count; i++) {
        const sc_shot_piece *piece = &shot->pieces[i];
        if ((piece->part == SC_SHOT_PART_PLAYER || piece->part == SC_SHOT_PART_PLAYER_HEAD) && piece->athlete >= 0 && piece->athlete < field->count &&
            on_picture(piece)) {
            shown[piece->athlete] = true;
        }
    }
    memset(counts, 0, sizeof(int) * SC_CAST_ROLES);
    for (int i = 0; i < field->count; i++) {
        counts[field->athletes[i].role] += shown[i];
    }
}

/// RevisionThreeReleaseTests.framed: the players field coverage frames well inside its face from their places alone.
static void framed_players(board *b, const bool *stepping, int counts[SC_CAST_ROLES]) {
    memset(counts, 0, sizeof(int) * SC_CAST_ROLES);
    const sc_snapshot *s = &b->s.snapshot;
    bool has;
    sc_alarm_result r;
    sc_pinhole cam;
    switch (sc_ride_jumbotron(s, &b->s.parameters, &has, &r)) {
    case SC_BOARD_BALL:
    case SC_BOARD_PITCHER:
        if (!sc_crew_live(s, b->s.game.figures, b->s.game.figure_count, &b->s.parameters, &cam)) {
            return;
        }
        break;
    case SC_BOARD_RESULT:
    case SC_BOARD_BOARD: cam = sc_camera_crew_infield(sc_infield_cut_at(s->tick), &b->s.parameters); break;
    default: return;
    }
    for (int i = 0; i < b->field.count; i++) {
        if (!sc_field_is_visible(&b->field, i, s) || stepping[i]) {
            continue;
        }
        sc_v3f g = b->field.athletes[i].ground, points[2] = {g, add3(g, V(0, 1.2f, 0))};
        bool inside = true;
        for (int k = 0; k < 2 && inside; k++) {
            float x, y;
            inside = sc_pinhole_project(&cam, points[k], SC_CREW_W, SC_CREW_H, &x, &y) && x >= 20 && x <= 460 && y >= 20 && y <= 250;
        }
        counts[b->field.athletes[i].role] += inside;
    }
}

/// What RideRig.field drew, drawn again for one camera: each visible athlete in as many pieces as PortraitDrawing draws
/// for the kit, the equipment and, where the athlete stands at least 96 pixels tall on the display's smaller rendition
/// (270 at 0.835), the marks; nothing for the rest; the worn turf within 14 m of what the camera looks at.
typedef struct drawn_again {
    int shots, wrong, unmarked, unmarked_near, turf_wrong, turf_near;
} drawn_again;

static void field_drawn_again(board *b, const sc_shot *shot, const sc_pinhole *cam, drawn_again *t) {
    const sc_snapshot *s = &b->s.snapshot;
    sc_projector pr = sc_projector_make(cam);
    sc_shot scratch;
    sc_shot_init(&scratch);
    float display = 270 * 0.835f, height = b->package->adult_height;
    int counts[SC_FIELD_ATHLETES] = {0};
    for (int i = 0; i < shot->count; i++) {
        int a = shot->pieces[i].athlete;
        counts[a >= 0 && a < SC_FIELD_ATHLETES ? a : 0] += a >= 0 && a < SC_FIELD_ATHLETES;
    }
    bool same = true;
    for (int i = 0; i < b->field.count; i++) {
        if (!sc_field_is_visible(&b->field, i, s)) {
            same = same && counts[i] == 0;
            continue;
        }
        sc_athlete_state st = sc_field_state(&b->field, i, s);
        sc_depiction d;
        sc_field_depiction(&b->field, i, &st, &d);
        sc_frame frame = sc_field_frame(&b->field, i, &st);
        float size = sc_detail_pixels(height, len3(sub3(frame.origin, cam->position)), cam->fov_degrees, display);
        sc_figure_part kit[160];
        int nk = sc_field_equipment_parts(&b->field, i, &d, kit, 160);
        int marks = sc_field_marks_parts(&b->field, i, &d, kit + nk, 160 - nk);
        if (size >= 96) {
            nk += marks;
        } else if (marks > 0) {
            t->unmarked++;
            t->unmarked_near += size >= 96 * 0.835f;
        }
        sc_shot_clear(&scratch);
        sc_portrait_person(&d, &frame, &pr, kit, nk, SC_SUBJECT_ATHLETE, &scratch);
        same = same && counts[i] == scratch.count;
    }
    sc_shot_clear(&scratch);
    sc_wear_pieces(&b->s.presenter.wear, cam->target, 14, b->package->board.worn, &pr, &scratch);
    int turf = scratch.count;
    sc_shot_clear(&scratch);
    sc_wear_pieces(&b->s.presenter.wear, cam->target, 12, b->package->board.worn, &pr, &scratch);
    t->turf_near += scratch.count != turf;
    t->turf_wrong += sc_shot_count(shot, SC_SHOT_PART_WEAR) != turf;
    t->shots++;
    t->wrong += !same;
    sc_shot_free(&scratch);
}

/// The ball's, the pitcher's and this tick's cut's coverage, each drawn again.
static void every_field_shot_drawn_again(board *b, sc_shot *shot, drawn_again *t) {
    sc_coverage_context direct = b->c;
    direct.feed_detail = NULL;
    const sc_snapshot *s = &b->s.snapshot;
    sc_pinhole cams[3] = {sc_camera_crew_ball(s), sc_camera_crew_pitcher(&b->s.parameters), sc_camera_crew_infield(sc_infield_cut_at(s->tick), &b->s.parameters)};
    for (int k = 0; k < 3; k++) {
        if (k == 0) {
            sc_ball_shot(&direct, s, shot);
        } else if (k == 1) {
            sc_pitcher_shot(&direct, s, shot);
        } else {
            sc_infield_shot(&direct, s, shot);
        }
        field_drawn_again(b, shot, &cams[k], t);
    }
}

void test_board_framed(void) {
    board field, shapes;
    if (!board_open(&field, 0)) {
        return;
    }
    if (!board_open(&shapes, 1)) {
        board_close(&field);
        return;
    }
    const int checkpoints[7] = {3906, 3995, 4415, 4445, 4463, 4565, 4655};
    sc_shot a, b;
    sc_shot_init(&a);
    sc_shot_init(&b);
    int compared = 0, pictured = 0;
    drawn_again again = {0, 0, 0, 0, 0, 0};
    bool games = true, programmes = true, overlays = true, both = true, same_framing = true, covered_field = true, covered_shapes = true;
    while (field.s.snapshot.tick < 4999) {
        if (field.s.snapshot.tick == 4414) {
            sc_session_done(&field.s);
            sc_session_done(&shapes.s);
        }
        sc_session_advance(&field.s);
        sc_session_advance(&shapes.s);
        int t = field.s.snapshot.tick;
        games = games && shapes.s.snapshot.tick == t;
        bool ha, hb;
        sc_alarm_result ra, rb;
        int sa = sc_ride_jumbotron(&field.s.snapshot, &field.s.parameters, &ha, &ra), sb = sc_ride_jumbotron(&shapes.s.snapshot, &shapes.s.parameters, &hb, &rb);
        programmes = programmes && sa == sb && ha == hb && (!ha || same_result(&ra, &rb));
        sc_board_overlays oa = sc_ride_board_overlays(&field.s.snapshot, &field.s.parameters), ob = sc_ride_board_overlays(&shapes.s.snapshot, &shapes.s.parameters);
        overlays = overlays && sc_board_overlays_equal(&oa, &ob);
        bool checkpoint = t % 30 == 0;
        for (int k = 0; k < 7; k++) {
            checkpoint = checkpoint || t == checkpoints[k];
        }
        if (!checkpoint) {
            continue;
        }
        compared++;
        every_field_shot_drawn_again(&field, &a, &again);
        every_field_shot_drawn_again(&shapes, &b, &again);
        bool stepping[SC_FIELD_ATHLETES] = {false};
        for (int i = 0; i < field.field.count; i++) {
            sc_athlete_state x = sc_field_state(&field.field, i, &field.s.snapshot), y = sc_field_state(&shapes.field, i, &shapes.s.snapshot);
            stepping[i] = x.offset.x != 0 || x.offset.y != 0 || x.offset.z != 0 || y.offset.x != 0 || y.offset.y != 0 || y.offset.z != 0;
        }
        bool pa = board_picture(&field, &a), pb = board_picture(&shapes, &b);
        both = both && pa == pb && (sa == SC_BOARD_WHALEY || (pa && pb));
        int framed_a[SC_CAST_ROLES], framed_b[SC_CAST_ROLES], drawn_a[SC_CAST_ROLES], drawn_b[SC_CAST_ROLES];
        framed_players(&field, stepping, framed_a);
        framed_players(&shapes, stepping, framed_b);
        same_framing = same_framing && memcmp(framed_a, framed_b, sizeof framed_a) == 0;
        drawn_players(&a, &field.field, drawn_a);
        drawn_players(&b, &shapes.field, drawn_b);
        int any = 0;
        for (int r = 0; r < SC_CAST_ROLES; r++) {
            covered_field = covered_field && (!pa ? framed_a[r] == 0 : drawn_a[r] >= framed_a[r]);
            covered_shapes = covered_shapes && (!pb ? framed_a[r] == 0 : drawn_b[r] >= framed_a[r]);
            any += framed_a[r];
        }
        pictured += any > 0;
    }
    CHECK(games, "the same ticks");
    CHECK(programmes, "the same programme on the board at every tick");
    CHECK(overlays, "the same overlay eligibility at every tick");
    CHECK(both, "a picture in both, for every programme but Whaley's");
    CHECK(same_framing, "the same players framed");
    CHECK(covered_field && covered_shapes, "each package's drawing shows the players its camera frames");
    CHECK(field.s.game.digest.value == shapes.s.game.digest.value, "the same game");
    CHECK(again.shots > 900 && again.wrong == 0, "every athlete in %d shots drawn again (%d wrong)", again.shots, again.wrong);
    CHECK(again.unmarked > 0 && again.unmarked_near > 0, "marks left off %d athletes under 96 pixels, %d of them from 80.16", again.unmarked, again.unmarked_near);
    CHECK(again.turf_wrong == 0 && again.turf_near > 0, "the worn turf within 14 m (%d wrong), with cells 12 to 14 m out in %d shots", again.turf_wrong,
          again.turf_near);
    CHECK(compared > 150 && pictured > 0, "compared %d, with players %d", compared, pictured);
    sc_shot_free(&a);
    sc_shot_free(&b);
    board_close(&field);
    board_close(&shapes);
}

// MARK: The Swift they follow

#define BALL_FILE "Sources/StadiumKit/Model/BallShot.swift"
#define CAMERAS_FILE "Sources/StadiumKit/Model/Cameras.swift"
#define RIG_FILE "Sources/StadiumKit/Model/RideRig.swift"
#define VIEWS_FILE "Sources/StadiumKit/Views/StadiumViews.swift"
#define CAST_FILE "Sources/StadiumKit/Presentation/FieldCast.swift"
#define GEOMETRY_FILE "Sources/StadiumKit/Model/FieldGeometry.swift"

void test_board_pins(void) {
    static const swift_pin pins[] = {
        {BALL_FILE, "extension Look {", "2f101bf81c1a08f7ed5bed8b34c05cc70abeee507f9c9c7c42a81979af5cfa35"},
        {BALL_FILE, "    private struct Shot {", "ed14984c68f3edd434bc0a08e854c1b4eb17f6ec8edfdaed7f04719e92818f0c"},
        {BALL_FILE, "    private static func field(_ s", "84c7d5b82715947ec2ea23662b67b43579bc25920f481ab98062e86cd99c65dd"},
        {BALL_FILE, "    private static func seamPieces(", "245cac25927a22f3ae3001efa2b7974d1f82d09ee5ffe2e237b37683ef810891"},
        {BALL_FILE, "    static func wearPieces(", "0a23e5ebfd0b772ab78fd5ccc892754be033ca63b467a93421e8eb7a115e9648"},
        {BALL_FILE, "    static func standsRow(", "b8bbb90af64305d350f6052cc1883c91204faa3415c2dcdea41f2a4a5639a5dc"},
        {BALL_FILE, "    static func ballShot(", "cea214ea6bb9bbcb07a95f7a51aaf555e6cbc18a5bfd8896d82e5ea348d3944c"},
        {BALL_FILE, "    static func pitcherShot(", "e327f9c5712be3d629475a4bde12514237b6cd6d3bb0dfc37e141d74782313f5"},
        {BALL_FILE, "    enum InfieldCut: Int, CaseIterable, Equatable {", "486244eeaf44fe583c536d78b04f14a18ebb377a569128dc108dd3be73315bd9"},
        {BALL_FILE, "    static func infieldCut(at tick: Int) -> InfieldCut {", "d61886ce4973d9d08c20d0e9fc4a9bc59fdace0a5f69850be37576b9a79cd0ae"},
        {BALL_FILE, "    static func infieldShot(", "bd3beaabb639e5c74bf96cc5f02b39a5da3c73b1838c384bca03716a15f9d712"},
        {CAMERAS_FILE, "    static func fromPressBox(", "4e283b36310b7e34b8303f3d4b986c71e113155e5b5d63f12018a0c8cbbf6b43"},
        {CAMERAS_FILE, "    static func crewBall(", "a6ad13dc039b5925de36e1f46ff7062e3cb8a4df451744734ca9c515e52fc5dc"},
        {CAMERAS_FILE, "    static func crewPitcher(", "42ddcc318fd63666c7e7968c9d43e9e7d85f1d1910d7481ec4ca1caa96502dc8"},
        {CAMERAS_FILE, "    static func crewInfield(", "cfda1d1ced15f30887d70b46eead64a8a80fcc4a1dc07974cbff1ba7960f5ec4"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    static func liveShot(", "3be30296dc0b31567903fad59b547a4980593f72d676a1de71538abaafa6c192"},
        {"Sources/StadiumKit/Model/StadiumSession.swift", "    var crewLive: PinholeCamera? {", "e7904962e65ee5023c715438fcc5ca7eced58814db97db3d8a150bab610c3c2a"},
        {GEOMETRY_FILE, "final class FeedDetail: @unchecked Sendable {", "1cd3ef72117230d1bd65588a423a88d5064f9ac9c33f1c7ec04c4c08536e67ea"},
        {CAST_FILE, "    func equipment(_ i: Int, _ d: PersonDepiction, skin: ResolvedSkin?) -> [FigurePart] {", "48dd44a2ea8062574fce2ecb4a70c25b3164b6e2eb5a621b6a601356536e703a"},
        {CAST_FILE, "    static func placed(_ part", "687142bd55fac045ce59690e566fa0ae599c781fde1ee36030fe93e4c8d347f8"},
        {RIG_FILE, "    static func balkCall(", "75a18a94fd08c0d89b5d14de301e777ef9325aa1da6119dcbf6ce9b61463838d"},
        {RIG_FILE, "    static func balkName(", "be5c121e303861a5cb41f68c62cc945e74e74f892eda7b69c2b62feee0a3a39b"},
        {RIG_FILE, "    struct BoardOverlays: Equatable {", "46cb2c39d3bb1251eeb08c292d27a47ab505704f6e3a2cb1a789c1ceec511b80"},
        {RIG_FILE, "    enum BoardLayout {", "3ede71520c5afb2cacaba36dceaf831930d106936b7ee5d9c129be5a5861b007"},
        {RIG_FILE, "    struct BoardBadge: Equatable {", "34de352283e88144672c5d29879c915d938ba884b6cc85b314cccb3096045ec0"},
        {VIEWS_FILE, "struct HomeBadge: View {", "d9d5c3d9fffa4fedfc1138f2739ce48368067d357d477147f596678f1fa4a2c9"},
        {VIEWS_FILE, "struct HomeMarkShape: Shape {", "a55594394bceddca8c73f22a42ca6fd675beeee6a5071605d2d35550b90dec5f"},
        {VIEWS_FILE, "struct InfieldPicture: View {", "067bcec49007434be7fabcce109269cc9c20b421c8acf40795a2f2e454fd2812"},
    };
    swift_check_pins(pins, (int)(sizeof pins / sizeof pins[0]));
    const literal_pair pairs[] = {
        {BALL_FILE, "    static func ballShot(", "Engine/presentation/src/coverage.c", "void sc_ball_shot("},
        {BALL_FILE, "        func target(parameters p: StadiumParameters) -> SIMD3<Float> {", "Engine/presentation/src/coverage.c", "sc_v3f sc_infield_cut_target("},
        {BALL_FILE, "        var pictureHeight: Float {", "Engine/presentation/src/coverage.c", "float sc_infield_cut_picture_height("},
        {CAST_FILE, "    static func bat(through d", "Engine/presentation/src/coverage.c", "static int bat_parts("},
        {CAST_FILE, "    static func glove(on d", "Engine/presentation/src/coverage.c", "static int glove_parts("},
        {VIEWS_FILE, "struct HomeMarkShape: Shape {", "Engine/presentation/src/board.c", "int sc_home_mark("},
    };
    swift_literal_parity(pairs, (int)(sizeof pairs / sizeof pairs[0]));
    const swift_value values[] = {
        {BALL_FILE, "    static let field = Paint(%g, %g, %g)", {sc_look_field.r, sc_look_field.g, sc_look_field.b}},
        {BALL_FILE, "    static let dirt = Paint(%g, %g, %g)", {sc_look_dirt.r, sc_look_dirt.g, sc_look_dirt.b}},
        {BALL_FILE, "    static let baseball: Float = %g", {SC_LOOK_BASEBALL}},
        {BALL_FILE, "    static let ballGlow: Float = %g", {SC_LOOK_BALL_GLOW}},
        {BALL_FILE, "    static let dirtReach: Float = %g", {SC_LOOK_DIRT_REACH}},
        {BALL_FILE, "    static let infieldCutTicks = %d", {SC_INFIELD_CUT_TICKS}},
        {BALL_FILE, "    static func wearPieces(_ wear: TurfWear, near target: SIMD3<Float>, radius: Float = %g, context c: PortraitContext,", {14}},
        {BALL_FILE, "let worn = c.skin?.recipe(.effectWear)?.color(\"worn\", Paint(%g, %g, %g)) ?? Paint(%g, %g, %g)", {0.45, 0.4, 0.22, 0.45, 0.4, 0.22}},
        {BALL_FILE, "let mid = SceneMapping.scene(x: x, y: %g, z: z)", {0.012}},
        {BALL_FILE, "depth: p.depth(mid) + %g))", {50}},
        {BALL_FILE, "for part in FieldGeometry.propParts(.ball, skin: c.skin, unit: Double(Look.baseball) / %g, detail: 1) where part.name.hasSuffix(\"~\") {", {11.5}},
        {BALL_FILE, "where k < s.crowd.states.count && simd_length(SceneMapping.scene(f.torso) - ball) < %d {", {4}},
        {BALL_FILE, "backdrop = Look.tiers[min(row, Look.tiers.count - 1)].lit(%g)", {0.8}},
        {BALL_FILE, "let shot = field(s, context: c, through: Cameras.crewInfield(cut, parameters: c.parameters), program: %d + cut.rawValue)", {2}},
        {BALL_FILE, "let shot = field(s, context: c, through: Cameras.crewPitcher(parameters: c.parameters), program: %d)", {1}},
        {BALL_FILE, "var shot = field(s, context: c, through: cam, program: %d)", {0}},
        {CAMERAS_FILE, "    static let pressBox = SceneMapping.scene(x: %d, y: %d, z: %d)", {0, 14, -30}},
        {CAMERAS_FILE, "    static let ballPictureHeight: Float = %g", {SC_BALL_PICTURE_HEIGHT}},
        {CAMERAS_FILE, "    static let pitcherPictureHeight: Float = %g", {SC_PITCHER_PICTURE_HEIGHT}},
        {GEOMETRY_FILE, "    static let coarse: Float = %d", {SC_DETAIL_COARSE}},
        {GEOMETRY_FILE, "    static let feedScale: Float = %g", {SC_DETAIL_FEED_SCALE}},
        {GEOMETRY_FILE, "    static let ballSeams = %d", {SC_FEED_BALL_SEAMS}},
        {RIG_FILE, "        static let margin: CGFloat = %g", {SC_BOARD_MARGIN}},
        {RIG_FILE, "        static let badgeReach: CGFloat = %g", {SC_BOARD_BADGE_REACH}},
        {RIG_FILE, "        static let gap: CGFloat = %g", {SC_BOARD_GAP}},
        {RIG_FILE, "        static let badgeDevice = CGSize(width: %g, height: %g)", {SC_BOARD_BADGE_DEVICE_W, SC_BOARD_BADGE_DEVICE_H}},
        {RIG_FILE, "        static let badgeSpacing: CGFloat = %g", {SC_BOARD_BADGE_SPACING}},
        {RIG_FILE, "        static let badgeFont: CGFloat = %g", {SC_BOARD_BADGE_FONT}},
        {RIG_FILE, "        static let badgePadding = (horizontal: CGFloat(%g), vertical: CGFloat(%g))", {SC_BOARD_BADGE_PADDING_H, SC_BOARD_BADGE_PADDING_V}},
        {RIG_FILE, "        static let captionFont: CGFloat = %g", {SC_BOARD_CAPTION_FONT}},
        {RIG_FILE, "        static let captionPadding = (horizontal: CGFloat(%g), vertical: CGFloat(%g))", {SC_BOARD_CAPTION_PADDING_H, SC_BOARD_CAPTION_PADDING_V}},
        {RIG_FILE, "        static let captionMinimumScale: CGFloat = %g", {SC_BOARD_CAPTION_MINIMUM_SCALE}},
        {RIG_FILE, "        static let captionTop: CGFloat = %g", {SC_BOARD_CAPTION_TOP}},
        {RIG_FILE, "            primary = home.color(\"primary\", Paint(%d, %d, %d))", {1, 1, 1}},
        {RIG_FILE, "            secondary = home.color(\"secondary\", Paint(%d, %d, %d))", {0, 0, 0}},
        {VIEWS_FILE, "            let badge = overlays.badge ? HomeBadge(skin: session.skin) : nil", {0}},
        {VIEWS_FILE, "                        .background(.black.opacity(%g), in: Capsule())", {0.7}},
        {VIEWS_FILE, ".shadow(color: .black.opacity(%g), radius: 1)", {0.35}},
        {VIEWS_FILE, "                    .overlay(Capsule().stroke(secondary.color, lineWidth: %d))", {2}},
        {VIEWS_FILE, "        let s: CGFloat = min(r.width / %g, r.height / %g)", {1.08, 0.76}},
        {VIEWS_FILE, "        func pt(_ u: CGFloat, _ v: CGFloat) -> CGPoint { CGPoint(x: r.minX + (u + %g) * s, y: r.minY + (%g - v) * s) }", {0.58, 0.31}},
        {VIEWS_FILE, "            case .result, .board: InfieldPicture(session: session)", {0}},
        {VIEWS_FILE, "                    Text(name).font(.system(size: layout.captionFont, weight: .black, design: .rounded))", {0}},
        {VIEWS_FILE, "                        .foregroundStyle(Color.yellow)", {0}},
        {VIEWS_FILE, "                        .lineLimit(%d).minimumScaleFactor(layout.captionMinimumScale)", {1}},
        {CAST_FILE, "            let tip: SIMD3<Float> = grip + FigureRig.unit(SIMD3<Float>(%g, %g, %g)) * %g", {0.25, 0.9, 0.45, 0.84}},
        {CAST_FILE, "return [FigureConstruction.segment(\"bat\", grip, tip, radius: %g, depth: %g, overlap: 0, paint: wood, shape: .ellipsoid)]", {0.028, 0.028}},
        {CAST_FILE, "radii: SIMD3<Float>(%g * h, %g * h, %g * h), paint: leather)]", {0.2, 0.27, 0.12}},
        {CAST_FILE, "            let wood = skin?.recipe(.propBat)?.color(\"wood\", Paint(%g, %g, %g)) ?? Paint(%g, %g, %g)", {0.82, 0.66, 0.42, 0.82, 0.66, 0.42}},
        {CAST_FILE, "            let leather = skin?.recipe(.propGlove)?.color(\"leather\", Paint(%g, %g, %g)) ?? Paint(%g, %g, %g)", {0.55, 0.32, 0.16, 0.55, 0.32, 0.16}},
        {"Sources/StadiumKit/Model/Portraits.swift", "    var ballPaint: Paint { skin?.recipe(.propBall)?.color(\"leather\", Look.white) ?? Look.white }", {0}},
        {"Sources/StadiumKit/Model/CrewShot.swift", "    static let torso = SIMD3<Float>(%g, %g, %g)", {0.5, 0.9, 0.35}},
        {"Sources/StadiumKit/Model/CrewShot.swift", "    static let head: Float = %g", {0.25}},
        {"Sources/StadiumKit/Model/CrewShot.swift", "    static let hand: Float = %g", {0.08}},
    };
    swift_check_values(values, (int)(sizeof values / sizeof values[0]));
    CHECK(swift_occurrences(CAST_FILE, "    func marks(_ i: Int, _ d: PersonDepiction) -> [FigurePart] { numeral(i, d) + capDevice(i, d) }") == 1,
          "FieldCast.marks: the numeral, then the cap device");
    CHECK(swift_occurrences(BALL_FILE, "let kit = c.field.equipment(i, person, skin: c.skin) + (legible ? c.field.marks(i, person) : [])") == 1,
          "the kit: the equipment, then the marks where legible");
    CHECK(swift_occurrences(BALL_FILE, "let display = RideRig.crewSize.y * DetailBands.feedScale") == 1, "sizes judged on the display's smaller rendition");
    CHECK(swift_occurrences("Sources/StadiumKit/Model/StadiumSession.swift", "    let feedDetail = FeedDetail()") == 1,
          "the session keeps the board's switches, never renewed");
    CHECK(swift_occurrences(RIG_FILE, "            foldedTab = home.string(\"pattern\", \"\") == \"folded tab\"") == 1, "the folded tab from the home recipe's pattern");
    CHECK(swift_occurrences("Sources/StadiumKit/Model/FieldGeometry.swift", "        guard let adult = adults.first(where: { $0.id.contains(\"adult-cap\") }) ?? adults.first else { return 1.832 }") ==
              1,
          "FieldGeometry.adultHeight's 1.832 m without a package");
    CHECK(swift_occurrences("Sources/StadiumKit/Model/Cameras.swift", "    static let mound = (x: 0.0, y: 0.25, z: 18.44)") == 1, "SceneMapping.mound");
}
