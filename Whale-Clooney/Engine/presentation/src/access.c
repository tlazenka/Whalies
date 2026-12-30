// The ride's accessibility element (see stadium/access.h), ported from Views/Overlays.swift's refreshAccessibility.

#include "stadium/access.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "stadium/presentation.h"

const char *const sc_access_action_names[SC_ACTIONS] = {"Fire a hot dog at this fan", "Carry a bubble onto the Jumbotron and lift Whaley",
                                                        "Bounce the left wheel, steering right", "Bounce the right wheel, steering left"};

void sc_access_init(sc_access *a) { memset(a, 0, sizeof *a); }

static void say(char *out, size_t size, const char *text) {
    if (out && size) {
        snprintf(out, size, "%s", text);
    }
}

bool sc_access_refresh(sc_access *a, const sc_snapshot *s, bool voiceover_running, char *announcement, size_t size) {
    say(announcement, size, "");
    const sc_incident *live = sc_ride_live(s);
    const sc_incident *shown = live ? live : sc_ride_crew_doll(s);
    bool spinning = shown ? s->tick < shown->start : false;
    bool whaley = s->ride.whaley.shown;
    int interlude = s->ride.interlude.has_on ? s->ride.interlude.on.number : 0;
    if (!shown || spinning) {
        a->has_announced = false;
    }
    char key[96];
    snprintf(key, sizeof key, "%d %s %s %d %s %d", shown ? shown->beep : -1, live ? "true" : "false", spinning ? "true" : "false",
             shown ? shown->result : -1, whaley ? "true" : "false", interlude);
    if (a->has_key && strcmp(key, a->key) == 0) {
        return false;
    }
    a->has_key = true;
    snprintf(a->key, sizeof a->key, "%s", key);
    if (s->ride.interlude.has_on) {
        snprintf(a->label, sizeof a->label, "The interlude: the ride waits while a fan looks at the game's stats on his phone; its Done goes back to the ride");
        a->action_count = 0;
        return true;
    }
    const char *ride = whaley ? "Bullpen Car on the track. Whaley on the Jumbotron" : "Bullpen Car on the track";
    if (shown) {
        char words[96];
        if (shown->result >= 0) {
            snprintf(words, sizeof words, "%s", sc_shot_headline(shown->result));
            for (char *c = words; *c; c++) {
                *c = (char)tolower((unsigned char)*c);
            }
        } else if (spinning) {
            snprintf(words, sizeof words, "Waiting for thought bubble to settle");
        } else if (shown->symbol == SC_SYMBOL_HOT_DOG) {
            snprintf(words, sizeof words, "Hot dog");
        } else {
            snprintf(words, sizeof words, "%s. Not hot dog", sc_symbol_label(shown->symbol));
        }
        snprintf(a->label, sizeof a->label, "%s. Fan %d. %s", ride, shown->figure, words);
        if (!spinning && live && (!a->has_announced || a->announced_reveal != shown->beep) && voiceover_running) {
            a->has_announced = true;
            a->announced_reveal = shown->beep;
            say(announcement, size, words);
        }
    } else {
        snprintf(a->label, sizeof a->label, "%s", ride);
    }
    a->action_count = 0;
    if (live && !spinning) {
        a->actions[a->action_count++] = SC_ACTION_SHOT;
    }
    if (whaley) {
        a->actions[a->action_count++] = SC_ACTION_WHALEY;
    }
    a->actions[a->action_count++] = SC_ACTION_BOUNCE_LEFT;
    a->actions[a->action_count++] = SC_ACTION_BOUNCE_RIGHT;
    return true;
}

void sc_access_perform(sc_session *s, int action) {
    switch (action) {
    case SC_ACTION_SHOT:
        sc_session_accessible_shot(s);
        break;
    case SC_ACTION_WHALEY:
        sc_session_accessible_whaley(s);
        break;
    case SC_ACTION_BOUNCE_LEFT:
        sc_session_accessible_bounce(s, true);
        break;
    case SC_ACTION_BOUNCE_RIGHT:
        sc_session_accessible_bounce(s, false);
        break;
    default:
        break;
    }
}
