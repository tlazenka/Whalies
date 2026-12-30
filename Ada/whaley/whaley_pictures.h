/*
 * What there is to see of Whaley at Ada's desk, in its own colours: the paintings that hang in its levels today, each with the name that it
 * has in the table painting, and what the levels are built of, for whoever draws one as a map. They are play_pictures() and play_map() in
 * lovelace/frontend/raylib/play.h.
 */
#ifndef WHALEY_PICTURES_H
#define WHALEY_PICTURES_H

#include "play.h"

enum { WHALEY_PICTURES = 6, WHALEY_TILES = 12 };
extern const picture whaley_pictures[WHALEY_PICTURES];
extern const map_tile whaley_tiles[WHALEY_TILES];

#endif
