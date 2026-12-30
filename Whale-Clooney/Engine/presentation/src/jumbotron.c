#include "stadium/jumbotron.h"

#include <stdlib.h>
#include "stadium/presentation.h"
#include "wy_data.h"

sc_jumbotron *sc_jumbotron_create(const sc_whaley_parameters *p) {
    sc_jumbotron *j = calloc(1, sizeof *j);
    if (!j) abort();
    whaley_config cfg = {.screen_width = p->screen_width, .screen_height = p->screen_height, .start_level = 1};
    j->game = whaley_create_embedded(&cfg);
    j->look = whaley_look_create();
    j->frame.session_id = "whaley-raylib";
    j->tick = 1;
    whaley_vsync(j->game, WHALEY_FRAME_TIME);
    whaley_look_watch(j->look, j->game);
    return j;
}

void sc_jumbotron_free(sc_jumbotron *j) {
    whaley_destroy(j->game);
    whaley_look_destroy(j->look);
    free(j->frame.events);
    free(j->bubbles);
    free(j);
}

static void project(sc_jumbotron *j, const sc_whaley_snapshot *w) {
    if (w->over_count > j->capacity) {
        j->capacity = w->over_count;
        j->bubbles = realloc(j->bubbles, (size_t)j->capacity * sizeof *j->bubbles);
        if (!j->bubbles) abort();
    }
    for (int i = 0; i < w->over_count; ++i) {
        const sc_whaley_over *b = &w->over[i];
        j->bubbles[i] = (whaley_external_bubble){b->id, sc_fixed_to_double(b->screen_x), sc_fixed_to_double(b->screen_y),
                                                sc_fixed_to_double(b->size), b->uses, b->moved, b->fixed};
    }
    whaley_set_external_bubbles(j->game, j->bubbles, w->over_count);
}

static void outcomes(sc_jumbotron *j, const whaley_level_view *v) {
    sc_jumbotron_frame *f = &j->frame;
    // Whaley stops updating on a win. The last update's contacts and coins stay in its view.
    if (j->next_level_in) return;
    int count = v->ncontacts + v->coins_taken + (v->dead && !j->dead) + v->won;
    if (count) {
        f->events = realloc(f->events, (size_t)count * sizeof *f->events);
        if (!f->events) abort();
    }
    for (int i = 0; i < v->ncontacts; i++) {
        const whaley_contact *c = &v->contacts[i];
        if (c->external) {
            f->events[f->event_count++] = (sc_whaley_event){SC_WHALEY_BUBBLE_CONTACT, c->bubble, c->remaining_uses, c->popped, c->jumped};
        }
    }
    for (int i = 0; i < v->coins_taken; i++) {
        f->events[f->event_count++] = (sc_whaley_event){.kind = SC_WHALEY_COIN};
    }
    if (v->dead && !j->dead) f->events[f->event_count++] = (sc_whaley_event){.kind = SC_WHALEY_DIED};
    j->dead = v->dead;
    if (v->won) {
        f->events[f->event_count++] = (sc_whaley_event){.kind = SC_WHALEY_GOAL};
        j->next_level_in = 120; // Leave the spout on the board for two seconds.
    }
}

sc_jumbotron_frame *sc_jumbotron_step(sc_jumbotron *j, const sc_snapshot *s, const sc_stadium_parameters *p) {
    const sc_whaley_snapshot *w = &s->ride.whaley;
    if (!w->shown || sc_board_split_call(s, p, SC_BOARD_WHALEY)) return NULL;
    sc_jumbotron_frame *f = &j->frame;
    if (j->next_level_in && --j->next_level_in == 0) {
        whaley_start_level(j->game, f->observation.number % WY_NUM_LEVELS + 1);
    }
    project(j, w);
    whaley_vsync(j->game, ++j->tick * WHALEY_FRAME_TIME);
    whaley_look_watch(j->look, j->game);
    // Stadium owns sound and persistence. Its mixer receives the accepted events once.
    whaley_event ev;
    while (whaley_poll_event(j->game, &ev)) {}
    whaley_level_view v;
    if (whaley_level_views(j->game, &v, 1) != 1) return NULL;
    f->sequence++;
    f->observation = (sc_whaley_observation){
        .ready = true, .number = v.number, .game_time = v.game_time,
        .x = sc_fixed_from_double(v.x - 16), .y = sc_fixed_from_double(v.y - 16),
        .width = sc_fixed_from_double(32), .height = sc_fixed_from_double(32),
        .layer = {sc_fixed_from_double(v.layer_x), sc_fixed_from_double(v.layer_y)},
        .dead = v.dead, .won = v.won
    };
    f->event_count = 0;
    outcomes(j, &v);
    return f;
}
