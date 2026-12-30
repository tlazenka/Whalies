// The board's game belongs to the play session. The renderer only reads its latest picture.
#ifndef STADIUM_JUMBOTRON_H
#define STADIUM_JUMBOTRON_H

#include "stadium/game.h"
#include "whaley_look.h"

typedef struct sc_jumbotron {
    whaley *game;
    whaley_look *look;
    whaley_external_bubble *bubbles;
    int capacity;
    int tick, next_level_in;
    bool dead;
    sc_jumbotron_frame frame;
} sc_jumbotron;

sc_jumbotron *sc_jumbotron_create(const sc_whaley_parameters *p);
void sc_jumbotron_free(sc_jumbotron *j);
/// Advance from the last displayed projection. The returned frame is borrowed until the next tick.
sc_jumbotron_frame *sc_jumbotron_step(sc_jumbotron *j, const sc_snapshot *s, const sc_stadium_parameters *p);

#endif
