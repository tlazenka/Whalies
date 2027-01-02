/*
 * What the whale does for a script (see whaley_unit.h)
 */
#include "whaley_unit.h"

static int64_t touch(void *w, demandada_script *s, const int64_t *given) { (void)s; whale_touch(w, (int)given[0]); return 0; }
static int64_t lift(void *w, demandada_script *s, const int64_t *given) { (void)s; (void)given; whale_lift(w); return 0; }
static int64_t across(void *w, demandada_script *s, const int64_t *given) { (void)s; (void)given; return ((whale *)w)->across; }
static int64_t height(void *w, demandada_script *s, const int64_t *given) { (void)s; (void)given; return ((whale *)w)->height; }
static int64_t coins(void *w, demandada_script *s, const int64_t *given) { (void)s; (void)given; return ((whale *)w)->coins; }
static int64_t burnt(void *w, demandada_script *s, const int64_t *given) { (void)s; (void)given; return ((whale *)w)->dead; }

const demandada_thing whaley_unit[] = {
	{ "touch", touch }, { "lift", lift }, { "wait", demandada_wait }, { "across", across }, { "height", height }, { "coins", coins }, { "burnt", burnt }, { NULL, NULL },
};
