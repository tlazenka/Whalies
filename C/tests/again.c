/*
 * A game played again (frontends/common/again.h) is the same at every moment, in whatever order somebody looks at them: everything that
 * there is of it, and all that is drawn. And somebody can play it on from any of them. With what the recording has it goes as the recording
 * does, and with anything else it is a game of its own, which can be played again just as well.
 *
 * With --sizes, those in the game's world change now and then while the recording is played. So it is another game, which is the same again, too.
 *
 *     whaley_again [--sizes] TRACE...
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "again.h"

enum { JUMPS = 80, EACH = 7 };           /* Every so many refreshes it is noted how the game is, and there it can be compared. */
enum { LEAVES = 2, ON = 700, OWN = 434 };             /* So often it is left, and played on for so many refreshes at most, as it was or in another way. */

typedef struct { uint64_t state, picture; } digest;

typedef struct { again_input *list; int n, room; } inputs;
static inputs given, heard;                      /* what the recording has, and what was noted of a game that somebody has played on */
static digest *was;                              /* after 0 refreshes, after 7, after 14 and so on */
static long most;
static bool sizes;

static uint64_t more(uint64_t h, const void *p, size_t n)
{
	const unsigned char *c = p;
	while (n--) h = (h ^ *c++) * 1099511628211ULL;
	return h;
}

/* The scenes are numbered as somebody asks for them. So what is called s0, s1 and so on is s here, and so is one that nobody has asked for
 * while it was running: it is detached. */
static uint64_t words(uint64_t h, const char *s)
{
	static const char none[] = "detached";
	for (const char *p = s; *p;) {
		const bool begins = p == s || strchr(" (,>", p[-1]);
		h = more(h, begins && !strncmp(p, none, sizeof none - 1) ? "s" : p, 1);
		if (begins && !strncmp(p, none, sizeof none - 1)) p += sizeof none - 1;
		else if (*p++ == 's' && begins)
			while (*p >= '0' && *p <= '9') p++;
	}
	return more(h, "", 1);
}

static void add_item(void *sum, const char *key, const char *value)
{
	const uint64_t h = words(words(14695981039346656037ULL, key), value);
	*(uint64_t *)sum += (h ^ h >> 33) * 0xff51afd7ed558ccdULL;
}

static void see(void *to, whaley *g, whaley_look *look)
{
	digest *now = to;
	int n;
	const whaley_draw *d = look ? whaley_look_draw_list(look, g, &n) : whaley_draw_list(g, &n);
	uint64_t h = 14695981039346656037ULL;
	for (int i = 0; i < n; i++) {
		h = more(h, &d[i].type, sizeof d[i].type);
		h = more(h, &d[i].texture, sizeof d[i].texture);
		h = more(h, &d[i].src_x, 4 * sizeof(float));
		h = more(h, &d[i].a, 6 * sizeof(double));
		h = more(h, &d[i].red, 4);
		if (d[i].grid_on) h = more(h, d[i].grid_on, (size_t)(d[i].grid_cols * d[i].grid_rows));
	}
	now->state = 0;
	now->picture = h;
	whaley_dump_state(g, add_item, &now->state);
}

static void add(inputs *to, const session_note *n)
{
	if (n->what != NOTED_INPUT) return;
	if (to->n == to->room) to->list = realloc(to->list, sizeof *to->list * (size_t)(to->room = to->room * 2 + 64));
	if (!to->list) abort();
	to->list[to->n] = (again_input){ .refresh = n->refresh, .x = n->x, .y = n->y };
	snprintf(to->list[to->n++].kind, sizeof to->list->kind, "%s", n->kind);
}

static void note(session *s, const session_note *n) { (void)s; add(&given, n); }

static long hears_from, hears_to;                /* the first and the last refresh that were noted since it was left */
static void hear(session *s, const session_note *n)
{
	(void)s;
	add(&heard, n);
	if (n->what != NOTED_REFRESH) return;
	if (!hears_from) hears_from = n->refresh;
	hears_to = n->refresh;
}

static void look_at(session *s, int drew)
{
	const long i = s->refreshes / EACH;
	(void)drew;
	if (s->refreshes % EACH == 0) {
		if (i >= most) {
			most = most ? most * 2 : 4096;
			was = realloc(was, sizeof *was * (size_t)most);
			if (!was) abort();
		}
		see(&was[i], s->game, s->look);
	}
	if (sizes && s->refreshes % 97 == 11) {
		const int which = rand() % WHALEY_WORLD_COUNT;
		const whaley_world_size *size = whaley_world_info(which);
		session_set_world(s, which, rand() % 4 ? size->least + rand() % (size->most - size->least + 1) : size->original);
	}
}

static int same(again *a, long i, const char *path)
{
	digest now;
	again_look(a, see, &now);
	if (now.state == was[i].state && now.picture == was[i].picture) return 0;
	printf("%s: refresh %ld is not the same:%s%s\n", path, i * EACH, now.state == was[i].state ? "" : " the game", now.picture == was[i].picture ? "" : " the picture");
	return 1;
}

/* With the rest of what the recording has it is the recording once more. Some of that comes from the system, and not from a finger, so
 * somebody can only play on until then. */
static int leave_as_it_was(again *a, long from, long last, const char *path)
{
	int next = 0, wrong = 0;
	const long to = from + ON < last ? from + ON : last;
	while (next < given.n && given.list[next].refresh < from) next++;
	while (!again_go(a, from, 0)) continue;
	heard.n = 0;
	hears_from = hears_to = 0;
	again_leave(a);
	again_tell(a, hear);
	for (long at = from; at < to && !wrong; at++) {
		for (; next < given.n && given.list[next].refresh == at; next++) {
			const again_input *in = &given.list[next];
			const char what = !strcmp(in->kind, "began") ? 'b' : !strcmp(in->kind, "moved") ? 'm' : !strcmp(in->kind, "ended") ? 'e' : !strcmp(in->kind, "cancelled") ? 'c' : 0;
			if (what) again_touch(a, what, in->x, in->y);
			else again_give(a, in, 1);
		}
		if (!again_go(a, at + 1, 1)) wrong++;
		if ((at + 1) % EACH == 0) wrong += same(a, (at + 1) / EACH, path);
	}
	for (int i = 0; i < heard.n && !wrong; i++) wrong += strcmp(heard.list[i].kind, given.list[next - heard.n + i].kind) || heard.list[i].refresh != given.list[next - heard.n + i].refresh;
	if (to > from && (hears_from != from + 1 || hears_to != to)) wrong++;
	if (wrong) printf("%s: played on from refresh %ld it is not the same\n", path, from);
	return wrong;
}

/* Somebody taps here and there, and holds the finger for a while. Then it is played again from what was noted of that. */
static int leave_for_good(again *a, const whaley_config *start, bool look, long from, const char *path)
{
	static digest own[OWN / EACH + 2];
	int before = 0, wrong = 0;
	again *other;
	digest now;
	while (before < given.n && given.list[before].refresh < from) before++;
	while (!again_go(a, from, 0)) continue;
	heard.n = 0;
	again_leave(a);
	again_tell(a, hear);
	if (again_held(a)) again_touch(a, 'c', 0, 0);
	for (long at = 0; at < OWN; at++) {
		if (at % EACH == 0) again_look(a, see, &own[at / EACH]);
		if (at % 40 == 5) again_touch(a, 'b', rand() % 320, rand() % 480);
		if (at % 40 == 12 && again_held(a)) again_touch(a, 'm', rand() % 320, rand() % 480);
		if (at % 40 == 25) again_touch(a, 'e', 0, 0);
		again_go(a, from + at + 1, 0);
	}
	if (again_held(a)) wrong++;
	/* It can be gone back in, and nobody hears of that. */
	const int n = heard.n;
	for (int k = 0; k < 12; k++) {
		const long to = rand() % (OWN / EACH);
		again_go(a, from + to * EACH, 0);
		again_look(a, see, &now);
		wrong += now.state != own[to].state || now.picture != own[to].picture;
	}
	again_go(a, from + OWN, 0);
	if (heard.n != n) wrong++;
	/* The same from the beginning, with what it was given */
	other = again_start(start, look);
	if (!other) return 1;
	again_give(other, given.list, before);
	again_give(other, heard.list, heard.n);
	for (long to = 0; to < OWN / EACH; to += 9) {
		again_go(other, from + to * EACH, 0);
		again_look(other, see, &now);
		wrong += now.state != own[to].state || now.picture != own[to].picture;
	}
	again_end(other);
	if (wrong) printf("%s: a game of its own from refresh %ld is not the same again\n", path, from);
	return wrong;
}

int main(int argc, char **argv)
{
	int wrong = 0;
	long all = 0, jumps = 0, left = 0;
	srand(7);
	if (argc > 1 && !strcmp(argv[1], "--sizes")) {
		sizes = true;
		argv++;
		argc--;
	}
	for (int i = 1; i < argc; i++) {
		whaley_config cfg, start;
		session s;
		again *a;
		memset(&cfg, 0, sizeof cfg);
		memset(&s, 0, sizeof s);
		given.n = 0;
		s.noted = note;
		s.refreshed = look_at;
		if (!session_open_recording(&s, argv[i], &cfg)) return 1;
		start = cfg;
		session_start(&s, &cfg, i % 2, false);
		look_at(&s, 1);
		a = again_start(&start, i % 2);
		if (!a || session_play_recording(&s, argv[i])) return 1;
		again_give(a, given.list, given.n);
		/* It says how much it has played: the whole game, and less than a second more for one step back. */
		while (!again_go(a, s.refreshes, 100)) continue;
		wrong += again_played(a) != s.refreshes;
		again_go(a, s.refreshes - 1, 0);
		wrong += again_played(a) >= s.refreshes + 60;
		/* First anywhere, and then back from the end a few refreshes at a time, as somebody does with a wheel */
		for (int k = 0; k < JUMPS && wrong < 10; k++, jumps++) {
			const long last = s.refreshes / EACH, to = k < JUMPS / 2 ? rand() % (last + 1) : last - (k - JUMPS / 2);
			if (to < 0) break;
			while (!again_go(a, to * EACH, k % 3 ? 0 : 100)) continue;
			wrong += same(a, to, argv[i]) + (again_at(a) != to * EACH);
		}
		for (int k = 0; k < LEAVES && wrong < 10 && s.refreshes > 1; k++, left += 2) {
			wrong += leave_as_it_was(a, rand() % s.refreshes, s.refreshes, argv[i]);
			again_end(a);
			a = again_start(&start, i % 2);
			again_give(a, given.list, given.n);
			wrong += leave_for_good(a, &start, i % 2, rand() % s.refreshes, argv[i]);
			again_end(a);
			a = again_start(&start, i % 2);
			again_give(a, given.list, given.n);
		}
		all += s.refreshes;
		again_end(a);
		session_end(&s);
	}
	printf("%d games of %ld refreshes, %ld moments of them, and %ld games that go on from one: %s\n", argc - 1, all, jumps, left,
	       wrong ? "NOT ALL OF THEM ARE THE SAME" : "all are the same");
	free(given.list);
	free(heard.list);
	free(was);
	return wrong != 0;
}
