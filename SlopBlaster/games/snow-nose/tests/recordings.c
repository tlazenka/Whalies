/*
 * Holds the rules of Snow Nose to the recordings of the kit: a game is played with what went into each frame of a
 * recording, and after every frame its numbers have to be those of the recording, and its sounds as well.
 *
 *     recordings [--all] [--copies N] RECORDING.json ...
 *
 * A recording is two files: NAME.json, and beside it NAME.bin.gz, which gzip unpacks.  Chapter 10 of the kit says what
 * is in them.  With --all it goes on after a recording that differs.  With --copies N the game is copied after every
 * N frames, and goes on as its copy.
 */
#define _POSIX_C_SOURCE 200809L
#include "rules.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { GIVEN = 40, RECORD = 311 };                 /* bytes: what went in, and all of a record */

/* ---- a record ---- */

typedef struct { uint8_t at[RECORD]; int n; const char *names[200]; int begins[200]; int fields; } packed;

static void put(packed *p, const char *name, uint64_t value, int bytes)
{
	p->names[p->fields] = name;
	p->begins[p->fields++] = p->n;
	for (int i = 0; i < bytes; i++) p->at[p->n++] = (uint8_t)(value >> 8 * i);
}

static void put_single(packed *p, const char *name, float value)
{
	uint32_t bits;
	memcpy(&bits, &value, 4);
	put(p, name, bits, 4);
}

static void put_double(packed *p, const char *name, double value)
{
	uint64_t bits;
	memcpy(&bits, &value, 8);
	put(p, name, bits, 8);
}

#define WISH(name, w) put(p, name "_what", (w).what, 1), put(p, name "_x", (w).x, 2), put(p, name "_y", (w).y, 2), put(p, name "_z", (w).z, 2)
#define PLACE(name, w) put(p, name "_x", (w).x, 2), put(p, name "_y", (w).y, 2), put(p, name "_z", (w).z, 2)

static void pack(packed *p, const sn_game *g)
{
	static const sn_way none;
	const sn_course *s = &g->s;
	const sn_body *b = &g->b;
	const sn_finger *f = &g->f;
	const sn_way *w = f->under_way ? &g->w : &none, *y = f->have ? &g->y : &none;
	const sn_sought d = sn_search_numbers(g);
	const sn_time *m = &g->m;
	const sn_keeps *k = &g->k;
	uint32_t pads = 0, moments = 0;
	p->n = GIVEN;
	p->fields = 0;
	put(p, "stage", s->stage, 1), put(p, "stage_t", s->stage_t, 2), put(p, "followed", s->followed, 1), put(p, "age", s->age, 4);
	put(p, "games", s->games, 2), put(p, "frames", b->frames, 4);
	for (int i = 0; i < 4; i++) put(p, "snd", b->snd[i], 1);
	put(p, "stroke", b->stroke, 1), put(p, "act_lock", b->act_lock, 1), put(p, "jump_lock", b->jump_lock, 1);
	put(p, "wet", b->wet, 1), put(p, "to_x", b->to_x, 1), put(p, "to_y", b->to_y, 1), put(p, "drop", b->drop, 1);
	put(p, "from_face", b->from_face, 1), put(p, "from_x", b->from_x, 2), put(p, "from_y", b->from_y, 2), put(p, "from_z", b->from_z, 2);
	put(p, "last_pad", s->last_pad, 1), put(p, "was_x", s->was_x, 2), put(p, "was_y", s->was_y, 2);
	put(p, "mark", s->mark, 1), put(p, "marks", s->marks, 1), put(p, "mark_x", s->mark_x, 2), put(p, "mark_y", s->mark_y, 2);
	put(p, "called", s->called, 1), put(p, "wading", s->wading, 1), put(p, "dried", s->dried, 4), put(p, "fetched", s->fetched, 4);
	put(p, "handled", s->handled, 1), put(p, "idle", s->idle, 2);
	put(p, "p.x", b->p.x, 2), put(p, "p.y", b->p.y, 2), put(p, "p.z", b->p.z, 2), put(p, "p.face", b->p.face, 1), put(p, "p.fall", b->p.fall, 1);
	put(p, "p.jump", b->p.jump, 1), put(p, "p.act", b->p.act, 2), put(p, "p.pact", b->p.pact, 2), put(p, "p.under", b->p.under, 1);
	put(p, "p.floor", b->p.floor, 1), put(p, "p.moved", b->p.moved, 1), put(p, "p.frame", b->p.frame, 1), put(p, "p.cyc", b->p.cyc, 1);
	put(p, "t.aboard", b->t.aboard, 1), put(p, "t.x", b->t.x, 2), put(p, "t.y", b->t.y, 2), put(p, "t.z", b->t.z, 2), put(p, "t.ghost", b->t.ghost, 1);
	put(p, "f.down", f->down, 1), put(p, "f.x", (uint16_t)f->x, 2), put(p, "f.y", (uint16_t)f->y, 2);
	put(p, "f.from_x", (uint16_t)f->from_x, 2), put(p, "f.from_y", (uint16_t)f->from_y, 2), put(p, "f.held", f->held, 2);
	put(p, "f.press", f->press, 1), put(p, "f.seen", f->seen, 1), put(p, "f.ring", f->ring, 1);
	put_single(p, "f.ring_x", f->ring_x), put_single(p, "f.ring_y", f->ring_y);
	put(p, "f.option", f->option, 1), put(p, "f.on_sign", f->on_sign, 1), put(p, "f.cross", f->cross, 1);
	WISH("f.aim", f->aim);
	put(p, "f.answer", f->answer, 1), put(p, "f.have", f->have, 1), put(p, "f.lit", f->lit, 2);
	PLACE("f.lit_end", f->lit_end);
	put(p, "f.refused", f->refused, 1), put(p, "f.denied", f->denied, 2), put(p, "f.sought", f->sought, 1);
	WISH("f.order", f->order);
	put(p, "f.tries", f->tries, 2), put(p, "f.since", f->since, 2), put(p, "f.bound", f->bound, 1), put(p, "f.fine", f->fine, 4);
	put(p, "f.under_way", f->under_way, 1), put(p, "f.cut", f->cut, 1);
	WISH("w.wish", w->wish);
	put(p, "w.at", w->at, 2), put(p, "w.n", w->n, 2);
	WISH("y.wish", y->wish);
	put(p, "y.at", y->at, 2), put(p, "y.n", y->n, 2);
	PLACE("y.end", y->end);
	for (int i = 0; i < y->n; i++) pads = 31 * pads + y->pads[i] + 1;
	put(p, "y.sum", pads, 4);
	put(p, "d.n", d.n, 2), put(p, "d.looked", d.looked, 2), put(p, "d.spent", d.spent, 4), put(p, "d.since", d.since, 4);
	put(p, "d.best", d.best, 2), put(p, "d.nearest", d.nearest, 2), put(p, "d.most", d.most, 4), put(p, "d.mapped", d.mapped, 1);
	WISH("d.wish", d.wish);
	put(p, "d.begun", d.begun, 4), put(p, "d.before", d.before, 2);
	put(p, "m.active", m->active, 1), put(p, "m.dragging", m->dragging, 1), put(p, "m.clock", m->clock, 1), put(p, "m.cancel", m->cancel, 1);
	put(p, "m.down", m->down, 1), put(p, "m.n", m->n, 4), put(p, "m.index", m->index, 4), put_double(p, "m.elapsed", m->elapsed);
	put_double(p, "m.cursor", m->cursor), put_single(p, "m.last", m->last), put_single(p, "m.grab", m->grab);
	put_double(p, "m.at", sn_moment_time(g, m->index));
	for (uint32_t i = 0; i < m->n; i++) moments = 31 * moments + (uint32_t)(sn_moment_time(g, i) * 60 + 0.5);
	put(p, "m.sum", moments, 4);
	put(p, "k.what", k->what, 1), put(p, "k.cx", k->cx, 1), put(p, "k.cy", k->cy, 1), put(p, "k.face", k->face, 1);
	put(p, "k.here", k->here, 1), put(p, "k.reached", k->reached, 1), put(p, "k.saved", k->saved, 4);
}

static uint64_t number(const uint8_t *at, int bytes)
{
	uint64_t v = 0;
	for (int i = 0; i < bytes; i++) v |= (uint64_t)at[i] << 8 * i;
	return v;
}

static float single_at(const uint8_t *at)
{
	const uint32_t bits = (uint32_t)number(at, 4);
	float v;
	memcpy(&v, &bits, 4);
	return v;
}

/* ---- what went into a frame, and the eye, which says what the recording has ---- */

typedef struct { const uint8_t *record; int asked; } eye;

static bool on_him(void *context, const sn_game *g)
{
	eye *e = context;
	(void)g;
	e->asked |= 1;
	return e->record[12];
}

static sn_seen under_finger(void *context, const sn_game *g)
{
	eye *e = context;
	const uint8_t *r = e->record;
	(void)g;
	e->asked |= 2;
	return (sn_seen){ .thing = r[13], .place = r[14], .wall = r[15], .cx = r[16], .cy = r[17], .x = (int)number(r + 18, 2), .y = (int)number(r + 20, 2),
	                  .plant = r[22], .door = r[23], .out = r[24] };
}

static bool toy_near(void *context, const sn_game *g)
{
	(void)g;
	return ((eye *)context)->record[25];
}

static sn_given given_of(const uint8_t *r, int wide, int high, eye *e)
{
	sn_given in = { .pad = r[0], .press = r[1], .finger = r[2], .u = (int16_t)number(r + 3, 2), .v = (int16_t)number(r + 5, 2),
	                .wide = wide, .high = high, .size = single_at(r + 7) };
	in.glass = (sn_glass){ .keys = (int)number(r + 26, 2), .down = r[28] & 1, .fresh = r[28] & 2, .held = r[28] & 1, .y = single_at(r + 29),
	                       .h = (int)number(r + 38, 2), .clock = r[33] & 1, .cancel = r[33] & 2, .busy = r[33] & 4, .grip = r[33] & 8,
	                       .full = r[33] & 16, .grab = single_at(r + 34) };
	e->record = r;
	e->asked = 0;
	in.eye = (sn_eye){ on_him, under_finger, toy_near, e };
	return in;
}

/* ---- the two files ---- */

static char *all_of(FILE *f, size_t *size)
{
	size_t n = 0, cap = 1 << 16;
	char *s = f ? malloc(cap + 1) : NULL;
	while (s) {
		const size_t got = fread(s + n, 1, cap - n, f);
		n += got;
		if (!got) break;
		if (n == cap) s = realloc(s, (cap *= 2) + 1);
	}
	if (s) s[n] = 0;
	if (size) *size = n;
	return s;
}

/* What follows a key of the header: a number, or what a bracket begins */
static const char *after(const char *text, const char *key)
{
	char quoted[40];
	const char *at;
	snprintf(quoted, sizeof quoted, "\"%s\"", key);
	at = text ? strstr(text, quoted) : NULL;
	if (at) at += strlen(quoted);
	while (at && (*at == ':' || *at == ' ' || *at == '\n')) at++;
	return at;
}

static long value_of(const char *text, const char *key)
{
	const char *at = after(text, key);
	return at ? strtol(at, NULL, 10) : 0;
}

static const char *const SOUNDS[] = { "", "jump", "land", "stroke", "clang", "pick", "ring", "chosen", "refused" };

/* The next sound of the header, [FRAME, "NAME"]: whether it is this one, in this frame */
static bool sounds_as(const char **at, long frame, const char *name)
{
	const char *s = *at + strcspn(*at, "[]");
	char *end;
	const size_t n = strlen(name);
	if (*s != '[' || strtol(s + 1, &end, 10) != frame) return false;
	s = end + strspn(end, ", \"");
	if (strncmp(s, name, n) || s[n] != '"') return false;
	*at = s + n + 2;
	return true;
}

static bool play(const char *path, long copies, long *frames)
{
	char name[1024], command[1200];
	FILE *f = fopen(path, "rb");
	char *header = all_of(f, NULL);
	const size_t length = strlen(path);
	size_t size;
	uint8_t *data;
	long n = 0;
	bool fine = true;
	sn_game *g = calloc(1, sizeof *g);
	if (f) fclose(f);
	if (!header || !g || length < 5 || length > sizeof name - 10) {
		printf("%s: cannot be read\n", path);
		free(header), free(g);
		return false;
	}
	snprintf(name, sizeof name, "%.*s.bin.gz", (int)length - 5, path);
	snprintf(command, sizeof command, "gzip -dc '%s'", name);
	f = popen(command, "r");
	data = (uint8_t *)all_of(f, &size);
	if (f) pclose(f);
	n = (long)(size / RECORD);
	if (!data || size % RECORD || n != value_of(header, "records")) {
		printf("%s: cannot be unpacked\n", name);
		fine = false;
	} else {
		const char *picture = after(header, "picture"), *kept = after(header, "kept"), *sounds = after(header, "sounds") + 1;
		const int wide = (int)strtol(picture + 1, NULL, 10), high = (int)strtol(strchr(picture, ',') + 1, NULL, 10);
		sn_keeps k = { 0 };
		eye e;
		packed mine;
		uint8_t *record = malloc((size_t)n * RECORD);
		for (long j = 0; j < RECORD; j++) {
			uint8_t v = 0;
			for (long i = 0; i < n; i++) record[i * RECORD + j] = v ^= data[j * n + i];
		}
		if (kept) {
			k.what = (uint8_t)value_of(kept, "what");
			k.cx = (uint8_t)value_of(kept, "cx");
			k.cy = (uint8_t)value_of(kept, "cy");
			k.face = (uint8_t)value_of(kept, "face");
			k.reached = (uint8_t)value_of(kept, "reached");
		}
		if (!sn_start(g, &sn_island, kept ? &k : NULL)) abort();
		for (long i = 0; i < n && fine; i++) {
			const uint8_t *r = record + i * RECORD;
			if (i) {
				const sn_given in = given_of(r, wide, high, &e);
				sn_frame(g, &in);
				if (e.asked != r[11]) {
					printf("%s: in frame %ld the eye was asked %d, and not %d\n", path, i - 1, e.asked, r[11]);
					fine = false;
				}
				for (int s = 0; s < g->sounds_n && fine; s++) {
					if (sounds_as(&sounds, i - 1, SOUNDS[g->sounds[s]])) continue;
					printf("%s: in frame %ld there is %s, and not %.24s\n", path, i - 1, SOUNDS[g->sounds[s]], sounds);
					fine = false;
				}
			}
			if (copies && i % copies == copies - 1) {
				sn_game *copy = calloc(1, sizeof *copy);
				if (!copy || !sn_copy(copy, g)) abort();
				sn_end(g);
				free(g);
				g = copy;
			}
			pack(&mine, g);
			for (int s = 0; s < mine.fields; s++) {
				const int at = mine.begins[s], bytes = (s + 1 < mine.fields ? mine.begins[s + 1] : RECORD) - at;
				if (!memcmp(mine.at + at, r + at, (size_t)bytes)) continue;
				printf("%s: after frame %ld %s is %llu, and not %llu\n", path, i - 1, mine.names[s],
				       (unsigned long long)number(mine.at + at, bytes), (unsigned long long)number(r + at, bytes));
				fine = false;
				break;
			}
		}
		sounds += strcspn(sounds, "[]");
		if (fine && *sounds != ']') {
			printf("%s: there is no %.24s\n", path, sounds);
			fine = false;
		}
		sn_end(g);
		free(record);
		*frames += n - 1;
	}
	free(data), free(header), free(g);
	return fine;
}

int main(int argc, char **argv)
{
	long frames = 0, copies = 0;
	int fine = 0, n = 0;
	bool all = false;
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--all")) {
			all = true;
			continue;
		}
		if (!strcmp(argv[i], "--copies") && i + 1 < argc) {
			copies = strtol(argv[++i], NULL, 10);
			continue;
		}
		n++;
		if (play(argv[i], copies, &frames)) fine++;
		else if (!all) return 1;
	}
	printf("%d of %d recordings are the same, in %ld frames\n", fine, n, frames);
	return fine == n && n ? 0 : 1;
}
