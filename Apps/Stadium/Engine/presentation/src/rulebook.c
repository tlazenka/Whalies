// Optional rulebook visit from the score board. Its own clock keeps the play, result and recording paused.
#include "stadium/session.h"

#include <math.h>

sc_phone_frame sc_phone_frame_for(const sc_session *s) {
    if (!s->reader.active) {
        return sc_phone_frame_make(s->view_w, s->view_h);
    }
    // On short landscape screens keep the type legible by showing fewer lines.
    double w = fmax(140, fmin(s->view_w - 56, SC_RULE_WIDTH));
    double h = fmax(100, fmin(w * 568 / SC_RULE_WIDTH, s->view_h - 74));
    double y = fmin(s->view_h * 0.57, s->view_h - 30 - h / 2);
    return (sc_phone_frame){{s->view_w / 2, y}, w, h, y - h / 2 - 15};
}

int sc_rule_fan(const sc_session *s) {
    const sc_snapshot *snap = &s->snapshot;
    bool has;
    sc_alarm_result result;
    int shows = sc_ride_jumbotron(snap, &s->parameters, &has, &result);
    if (shows == SC_BOARD_CREW || !sc_board_split_call(snap, &s->parameters, shows)) {
        return -1;
    }
    // Stay with one seated spectator for the call without consuming the game's random draws.
    int n = snap->crowd_count < s->game.figure_count ? snap->crowd_count : s->game.figure_count;
    for (int i = 0; i < n; i++) {
        int fan = (int)(((unsigned)snap->ride.last_throw_tick + (unsigned)i) % (unsigned)n);
        if (!sc_game_is_in_garden(&s->game, fan) && snap->crowd[fan] != SC_CROWD_CATCHING) {
            return fan;
        }
    }
    return n > 0 ? (int)((unsigned)snap->ride.last_throw_tick % (unsigned)n) : -1;
}

bool sc_rule_hit(const sc_session *s, double x, double y) {
    if (sc_rule_fan(s) < 0 || !sc_session_accepts_stroke(s) || x < 0 || y < 0 || x >= s->view_w || y >= s->view_h) {
        return false;
    }
    // The game already intersects a ray with the plane of the board. Its local horizontal axis starts at the centre.
    sc_picture_map map = sc_session_map(s);
    sc_fixed px, py, u, v, depth;
    sc_picture_map_picture(&map, x, y, &px, &py);
    sc_turret_camera cam = sc_game_camera(&s->game);
    return sc_game_screen_cast(&s->game, &cam, px, py, &u, &v, &depth) && u < 0;
}

bool sc_rule_open(sc_session *s) {
    int fan = sc_rule_fan(s);
    if (fan < 0 || !sc_session_accepts_stroke(s)) {
        return false;
    }
    // Only the rendering snapshot visits the fan. The core keeps its own scheduled visits.
    sc_interlude_snapshot *visit = &s->snapshot.ride.interlude;
    s->reader = (sc_rule_reader){.active = true, .previous = *visit};
    visit->has_on = true;
    visit->on = (sc_interlude){.fan = fan, .phase = SC_INTERLUDE_TURNING_IN, .shot = -1};
    sc_phone_hand_init(&s->phone_hand);
    return true;
}

void sc_rule_advance(sc_session *s) {
    if (!s->reader.active) {
        return;
    }
    sc_interlude_snapshot *visit = &s->snapshot.ride.interlude;
    sc_interlude *i = &visit->on;
    const sc_interlude_parameters *p = &s->parameters.ride.interlude;
    s->reader.tick++;
    switch (i->phase) {
    case SC_INTERLUDE_TURNING_IN:
        if (++i->k >= p->turn_ticks || s->reader.reduced_motion) {
            i->phase = SC_INTERLUDE_BROWSING;
        }
        return;
    case SC_INTERLUDE_CATCH_WATCHED:
        if (--i->left <= 0) {
            i->phase = SC_INTERLUDE_TURNING_BACK;
            i->k = p->turn_ticks;
        }
        if (!s->reader.reduced_motion) {
            return;
        }
        break;
    case SC_INTERLUDE_TURNING_BACK:
        if (--i->k > 0 && !s->reader.reduced_motion) {
            return;
        }
        break;
    default: return;
    }
    *visit = s->reader.previous;
    s->reader = (sc_rule_reader){0};
    sc_phone_hand_init(&s->phone_hand);
}

// Official Baseball Rules 6.02(a). The play description follows the simulation, which groups some actions together.
sc_rule_page sc_rule_page_make(const sc_session *s) {
    const sc_throw_status *play = &s->snapshot.ride.last_throw;
    sc_rule_page page = {.reference = sc_outcome_rule(play->outcome), .heading = {"THIS PLAY", "THE RULE", "THE RUNNERS"}};
    switch (play->outcome) {
    case SC_OUTCOME_UNOCCUPIED_BASE:
        page.title = "Unoccupied base";
        page.text[0] = "A fielder caught the throw\nat a base with no runner\nto tag.";
        page.text[1] = "With a runner on base, a\npitcher on the rubber may\nonly throw or fake a throw\nto an empty base to make\na play. For example, a\nrunner might be trying\nto steal that base.";
        break;
    case SC_OUTCOME_ILLEGAL_PITCH:
        page.title = "Illegal pitch";
        page.text[0] = "The pitcher delivered the\nball to home plate from\noff the rubber.";
        page.text[1] = "With a runner on base, an\nillegal pitch is a balk. The\npitcher must touch the\nrubber to start a pitching\nmotion. A quick pitch to\nan unready batter is also\nan illegal pitch.";
        break;
    case SC_OUTCOME_NO_BALL:
        page.title = "No ball on the rubber";
        if (play->how == SC_RELEASE_HELD) {
            page.text[0] = "The pitcher held the ball\ntoo long. The game called\na delay.";
        } else if (play->who == SC_CATCHER_FAN) {
            page.text[0] = "A fan caught the throw.\nThe game counts this as\nlosing the ball.";
        } else {
            page.text[0] = "Nobody fielded the throw.\nThe game counts this as\nlosing the ball.";
        }
        page.text[1] = "With a runner on base, the\npitcher may not delay play\nwithout a reason. Without\nthe ball, the pitcher may\nnot stand on or straddle\nthe rubber, or fake a pitch\nfrom off the rubber.";
        break;
    case SC_OUTCOME_DROPPED:
        page.title = "Dropped ball";
        page.text[0] = "The pitcher lost the ball\nbefore making a throw.\nThe game called a drop.";
        page.text[1] = "With a runner on base, the\npitcher must keep control\nof the ball while touching\nthe rubber. A drop from\neither hand or glove is a\nbalk, even if the pitcher\ndid it by accident.";
        break;
    default: return (sc_rule_page){0};
    }
    page.text[2] = "Each runner usually moves\nup one base. If the batter\nreaches first and every\nrunner advances at least\none base, the play stands.";
    page.height = 90;
    for (int i = 0; i < SC_RULE_SECTIONS; i++) {
        page.top[i] = page.height;
        page.height += 52 + SC_RULE_LINE;
        for (const char *c = page.text[i]; *c; c++) {
            if (*c == '\n') {
                page.height += SC_RULE_LINE;
            }
        }
    }
    return page;
}

double sc_rule_scroll_limit(const sc_session *s) {
    sc_phone_frame f = sc_phone_frame_for(s);
    return fmax(0, sc_rule_page_make(s).height * f.screen_w / SC_RULE_WIDTH - (f.screen_h - SC_PHONE_BAR));
}

void sc_rule_scroll(sc_session *s, double dy) {
    if (s->reader.active && sc_interlude_is_browsing(&s->snapshot.ride.interlude.on)) {
        s->reader.scroll = fmax(0, fmin(s->reader.scroll + dy, sc_rule_scroll_limit(s)));
    }
}
