/*
 * Whaley -- a game played again, at any moment of it (see again.h).
 */
#include "again.h"

#include <stdlib.h>
#include <string.h>

enum { KEPT = 40, APART = 60 };              /* so many moments are kept, and one in a second at most */

typedef struct {
	session s;
	int given;
	void *memory;
	size_t size;
} moment;

struct again {
	whaley_region *region;               /* all of the game is in it */
	session s;
	again_input *list;                   /* what it gets, */
	int n, room, given;                  /* and how much of that it has had */
	long played;
	moment kept[KEPT];                   /* in order. The first is the beginning. */
	int nkept;
};

/* ---- the moments that are kept ---- */

static void drop(again *a, int i)
{
	free(a->kept[i].memory);
	memmove(&a->kept[i], &a->kept[i + 1], sizeof *a->kept * (size_t)(--a->nkept - i));
}

/* The one that is missed least: without it there is the smallest gap, for how far it is from here. */
static int spare(const again *a)
{
	double least = 0;
	int which = 1;
	for (int i = 1; i < a->nkept; i++) {
		const long at = a->kept[i].s.refreshes, next = i + 1 < a->nkept ? a->kept[i + 1].s.refreshes : a->s.refreshes > at ? a->s.refreshes : at + APART;
		const long far = a->s.refreshes > at ? a->s.refreshes - at : at - a->s.refreshes;
		const double gap = (double)(next - a->kept[i - 1].s.refreshes) / (double)(far + APART);
		if (i == 1 || gap < least) {
			least = gap;
			which = i;
		}
	}
	return which;
}

/* The last one that is kept from before a refresh, or at it */
static int before(const again *a, long refresh)
{
	int i = a->nkept - 1;
	while (i > 0 && a->kept[i].s.refreshes > refresh) i--;
	return i;
}

static void keep(again *a)
{
	moment m = { a->s, a->given, NULL, 0 };
	const void *memory = whaley_region_memory(a->region, &m.size);
	int i;
	if (a->nkept && a->kept[before(a, a->s.refreshes)].s.refreshes == a->s.refreshes) return;
	m.s.noted = NULL;
	m.s.story = NULL;
	if (a->nkept == KEPT) drop(a, spare(a));
	m.memory = malloc(m.size);
	if (!m.memory) return;                                /* It takes longer to come back here, then. */
	memcpy(m.memory, memory, m.size);
	i = a->nkept ? before(a, a->s.refreshes) + 1 : 0;
	memmove(&a->kept[i + 1], &a->kept[i], sizeof *a->kept * (size_t)(a->nkept++ - i));
	a->kept[i] = m;
}

static void go_back(again *a, const moment *m)
{
	whaley_story_destroy(a->s.story);
	whaley_region_put_back(a->region, m->memory, m->size);
	a->s = m->s;
	a->given = m->given;
}

/* ---- the game ---- */

again *again_start(const whaley_config *cfg, bool look)
{
	again *a = calloc(1, sizeof *a);
	if (!a) return NULL;
	a->region = whaley_region_create(WHALEY_REGION);
	if (!a->region) {
		free(a);
		return NULL;
	}
	whaley_region_use(a->region);
	session_start(&a->s, cfg, look, false);
	a->s.asked(&a->s);
	whaley_region_use(NULL);
	keep(a);
	if (a->nkept) return a;
	again_end(a);
	return NULL;
}

void again_end(again *a)
{
	if (!a) return;
	whaley_story_destroy(a->s.story);
	for (int i = 0; i < a->nkept; i++) free(a->kept[i].memory);
	whaley_region_destroy(a->region);
	free(a->list);
	free(a);
}

void again_give(again *a, const again_input *list, int n)
{
	if (a->n + n > a->room) {
		a->room = (a->n + n) * 2;
		a->list = realloc(a->list, sizeof *a->list * (size_t)a->room);
		if (!a->list) abort();
	}
	if (n > 0) memcpy(a->list + a->n, list, sizeof *list * (size_t)n);
	a->n += n > 0 ? n : 0;
}

bool again_go(again *a, long refresh, long most)
{
	const moment *m = &a->kept[before(a, refresh)];
	if (refresh < 0) refresh = 0;
	if (refresh < a->s.refreshes || m->s.refreshes > a->s.refreshes) go_back(a, m);
	whaley_region_use(a->region);
	for (long i = 0; a->s.refreshes < refresh && (!most || i < most); i++) {
		for (; a->given < a->n && a->list[a->given].refresh <= a->s.refreshes; a->given++) {
			const again_input *in = &a->list[a->given];
			session_again(&a->s, in->kind, in->x, in->y);
			a->s.asked(&a->s);
		}
		session_refresh(&a->s);
		a->s.asked(&a->s);
		a->played++;
		if (a->s.refreshes % APART == 0) keep(a);
	}
	whaley_region_use(NULL);
	return a->s.refreshes == refresh;
}

long again_at(const again *a) { return a->s.refreshes; }
long again_played(const again *a) { return a->played; }

/* ---- somebody plays it on ---- */

void again_leave(again *a)
{
	a->n = a->given;
	while (a->nkept > 1 && a->kept[a->nkept - 1].s.refreshes > a->s.refreshes) drop(a, a->nkept - 1);
}

void again_tell(again *a, void (*noted)(session *s, const session_note *note))
{
	whaley_happening h;
	whaley_story_destroy(a->s.story);
	a->s.story = NULL;
	a->s.noted = noted;
	if (!noted) return;
	/* What there is by now is where the story begins, and nothing that has happened. */
	a->s.story = whaley_story_create();
	whaley_region_use(a->region);
	whaley_story_watch(a->s.story, a->s.game);
	whaley_region_use(NULL);
	while (whaley_story_next(a->s.story, &h)) { }
}

bool again_told(const again *a) { return a->s.noted != NULL; }

void again_touch(again *a, char what, double x, double y)
{
	again_input in = { a->s.refreshes, "", x, y };
	snprintf(in.kind, sizeof in.kind, "%s", what == 'b' ? "began" : what == 'm' ? "moved" : what == 'e' ? "ended" : "cancelled");
	again_give(a, &in, 1);
}

bool again_waits(const again *a) { return a->given < a->n && a->list[a->given].refresh <= a->s.refreshes; }

bool again_held(const again *a)
{
	int i = a->given;
	while (i < a->n && a->list[i].refresh <= a->s.refreshes) i++;
	while (i-- > 0) {
		const char *kind = a->list[i].kind;
		if (!strcmp(kind, "began") || !strcmp(kind, "moved")) return true;
		if (!strcmp(kind, "ended") || !strcmp(kind, "cancelled")) return false;
	}
	return false;
}

void again_look(again *a, void (*see)(void *context, whaley *g, whaley_look *look), void *context)
{
	whaley_region_use(a->region);
	see(context, a->s.game, a->s.look);
	whaley_region_use(NULL);
}
