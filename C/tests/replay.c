/*
 * Trace replay test.
 *
 * A trace (Recordings/traces/ *.trace) is a recording of the ORIGINAL game: the
 * harness in Objective-C/Harness runs the original Objective-C
 * sources with their cocos2d engine and writes down every input it feeds
 * them, every sound request they make and their complete observable state
 * after every frame and every touch.
 *
 * This program feeds the same inputs to the portable core and fails at the
 * first difference: a frame drawn or skipped at the wrong refresh, a frame
 * time, a sound event, or any single item of state.
 *
 *     replay [--stop-after FRAME] [--pictures FILE] trace...
 *
 * What is drawn is not in a trace: the original was recorded without a
 * screen.  The core's draw list and today's look of it
 * (presentation/whaley_look.h) are held to a record of their own instead,
 * Recordings/pictures.txt: for each trace the number of frames and a digest of
 * either list over all of them.  A port of the core to another language has
 * to arrive at the same two numbers (fold_list() says how).  A port of the
 * original that has none of the core's numbers in its list, for textures and
 * levels and what things are, is held to a third one, which is about nothing
 * but what there is to see (fold_things()).  A change here that means to
 * draw something else records them anew, with --record-pictures FILE.
 * --frames FILE writes the digests as they stand after every single frame,
 * to find the first that differs.
 *
 * Trace lines:
 *     M key value...       recording conditions (screen size, entry point)
 *     M save n, D text     the saved game the app launches with: n lines
 *     B                    the app launches (and draws its first frame)
 *     V n timestamp        display refresh number n
 *     I b|m|e|c x y        touch began / moved / ended / cancelled (view points)
 *     A what               iOS tells the app: resign, activate, background,
 *                          foreground, timechange, memwarn
 *     O text               something the game asked for (sound, music, save);
 *                          a save comes with the length and FNV-1a digest of
 *                          the file the original wrote
 *     F index dt           the game drew frame `index` with frame time dt
 *     S key=value, S -key  state that changed / disappeared since the last record
 *     END ...
 */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "whaley.h"
#include "whaley_look.h"

/* ---- expected state: a string map ------------------------------------- */

typedef struct {
	char *key, *val;
	unsigned long seen;
	int live;
} entry;

static entry *entries;
static size_t nentries, capentries, nlive;
static int *buckets;
static size_t nbuckets;

static char *xstrdup(const char *s)
{
	size_t n = strlen(s) + 1;
	char *d = malloc(n);
	if (!d) abort();
	memcpy(d, s, n);
	return d;
}

static unsigned long hash_str(const char *s)
{
	unsigned long long h = 1469598103934665603ULL;
	while (*s) { h ^= (unsigned char)*s++; h *= 1099511628211ULL; }
	return (unsigned long)(h ^ (h >> 32));
}

static void rehash(void)
{
	nbuckets = nbuckets ? nbuckets * 2 : 4096;
	free(buckets);
	buckets = malloc(nbuckets * sizeof *buckets);
	for (size_t i = 0; i < nbuckets; i++) buckets[i] = -1;
	for (size_t i = 0; i < nentries; i++) {
		size_t b = hash_str(entries[i].key) & (nbuckets - 1);
		while (buckets[b] >= 0) b = (b + 1) & (nbuckets - 1);
		buckets[b] = (int)i;
	}
}

static entry *find(const char *key)
{
	if (!nbuckets) return NULL;
	size_t b = hash_str(key) & (nbuckets - 1);
	while (buckets[b] >= 0) {
		entry *e = &entries[buckets[b]];
		if (!strcmp(e->key, key)) return e;
		b = (b + 1) & (nbuckets - 1);
	}
	return NULL;
}

static void state_set(const char *key, const char *val)
{
	entry *e = find(key);
	if (!e) {
		if ((nentries + 1) * 2 > nbuckets) rehash();
		if (nentries == capentries) {
			capentries = capentries ? capentries * 2 : 2048;
			entries = realloc(entries, capentries * sizeof *entries);
		}
		e = &entries[nentries];
		e->key = xstrdup(key);
		e->val = NULL;
		e->seen = 0;
		e->live = 0;
		size_t b = hash_str(key) & (nbuckets - 1);
		while (buckets[b] >= 0) b = (b + 1) & (nbuckets - 1);
		buckets[b] = (int)nentries;
		nentries++;
	}
	free(e->val);
	e->val = xstrdup(val);
	if (!e->live) { e->live = 1; nlive++; }
}

static void state_del(const char *key)
{
	entry *e = find(key);
	if (e && e->live) { e->live = 0; nlive--; }
}

static void state_reset(void)
{
	for (size_t i = 0; i < nentries; i++) { free(entries[i].key); free(entries[i].val); }
	nentries = 0;
	nlive = 0;
	free(buckets);
	buckets = NULL;
	nbuckets = 0;
}

/* ---- comparing --------------------------------------------------------- */

static const char *trace_name;
static long lineno, step_line;
static char step_text[160];
static long mismatches;
static unsigned long stamp;
static size_t seen_count;
#define MAX_REPORT 25

static void report(const char *fmt, const char *a, const char *b, const char *c)
{
	if (mismatches == 0)
		fprintf(stderr, "%s: MISMATCH at line %ld (%s)\n", trace_name, step_line, step_text);
	if (mismatches < MAX_REPORT) {
		fprintf(stderr, "    ");
		fprintf(stderr, fmt, a, b, c);
		fprintf(stderr, "\n");
	}
	mismatches++;
}

static void put_cb(void *ctx, const char *key, const char *value)
{
	(void)ctx;
	entry *e = find(key);
	if (!e || !e->live) {
		report("%s: the port has %s, the original has no such item%s", key, value, "");
		return;
	}
	if (e->seen == stamp) {
		report("%s: reported twice by the port%s%s", key, "", "");
		return;
	}
	e->seen = stamp;
	seen_count++;
	if (strcmp(e->val, value)) report("%s: original %s, port %s", key, e->val, value);
}

static void compare_state(whaley *g)
{
	stamp++;
	seen_count = 0;
	whaley_dump_state(g, put_cb, NULL);
	if (seen_count != nlive) {
		for (size_t i = 0; i < nentries; i++)
			if (entries[i].live && entries[i].seen != stamp)
				report("%s: original %s, missing from the port%s", entries[i].key, entries[i].val, "");
	}
}

/* ---- events ------------------------------------------------------------ */

#define MAX_EV 512
static char got_ev[MAX_EV][96], want_ev[MAX_EV][96];
static int ngot, nwant;

static unsigned long long fnv1a64(const unsigned char *p, size_t n)
{
	unsigned long long h = 14695981039346656037ULL;
	for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 1099511628211ULL; }
	return h;
}

/* After a save event: the bytes the core hands a front end must be the ones
 * the event announced. */
static void check_save_bytes(whaley *g, const whaley_event *ev)
{
	size_t n = whaley_save_size(g);
	unsigned char *buf = malloc(n + 1);
	if (!buf) abort();
	size_t got = whaley_save_data(g, buf, n);
	if (got != n || n != ev->size || fnv1a64(buf, n) != ev->digest)
		report("the saved bytes are not the ones the save event announced%s%s%s", "", "", "");
	free(buf);
}

static void collect_events(whaley *g)
{
	whaley_event ev, last_save;
	int saved = 0;
	memset(&last_save, 0, sizeof last_save);
	while (whaley_poll_event(g, &ev)) {
		if (ev.type == WHALEY_EV_SAVE) { last_save = ev; saved = 1; }
		if (ngot >= MAX_EV - 2) continue;
		switch (ev.type) {
		case WHALEY_EV_SOURCE_NEW: snprintf(got_ev[ngot++], 96, "snd.source %d %s", ev.id, whaley_sound_file(ev.arg)); break;
		case WHALEY_EV_SOURCE_GAIN: snprintf(got_ev[ngot++], 96, "snd.gain %d %.9g", ev.id, ev.value); break;
		case WHALEY_EV_SOURCE_PLAY: snprintf(got_ev[ngot++], 96, "snd.play %d", ev.id); break;
		case WHALEY_EV_SOURCE_PLAY_IF_IDLE:
			/* the harness answers "not playing" to every query, so a play always follows */
			snprintf(got_ev[ngot++], 96, "snd.isplaying %d", ev.id);
			snprintf(got_ev[ngot++], 96, "snd.play %d", ev.id);
			break;
		case WHALEY_EV_SOURCE_STOP: snprintf(got_ev[ngot++], 96, "snd.stop %d", ev.id); break;
		case WHALEY_EV_SOURCE_FREE: snprintf(got_ev[ngot++], 96, "snd.free %d", ev.id); break;
		case WHALEY_EV_EFFECT: snprintf(got_ev[ngot++], 96, "snd.effect %s", whaley_sound_file(ev.arg)); break;
		case WHALEY_EV_MUSIC_PLAY: snprintf(got_ev[ngot++], 96, "music.play %s %d", whaley_sound_file(ev.arg), ev.value != 0); break;
		case WHALEY_EV_MUSIC_PAUSE: snprintf(got_ev[ngot++], 96, "music.pause"); break;
		case WHALEY_EV_MUSIC_RESUME: snprintf(got_ev[ngot++], 96, "music.resume"); break;
		case WHALEY_EV_SAVE: snprintf(got_ev[ngot++], 96, "save %lu %016llx", (unsigned long)ev.size, ev.digest); break;
		default: snprintf(got_ev[ngot++], 96, "unknown event %d", ev.type); break;
		}
	}
	if (saved) check_save_bytes(g, &last_save);
}

static void compare_events(void)
{
	int n = ngot > nwant ? ngot : nwant;
	for (int i = 0; i < n; i++) {
		const char *a = i < nwant ? want_ev[i] : "(nothing)";
		const char *b = i < ngot ? got_ev[i] : "(nothing)";
		if (strcmp(a, b)) report("event: original \"%s\", port \"%s\"%s", a, b, "");
	}
	ngot = nwant = 0;
}

/* ---- pictures ----------------------------------------------------------- */

typedef struct {
	char name[96];
	long frames;
	unsigned long long core, look, things;
} picture_record;

static picture_record *pictures;
static int npictures;
static FILE *pictures_out, *frames_out;

static unsigned long long fold(unsigned long long h, unsigned long long word)
{
	h = (h ^ word) * 1099511628211ULL;
	return h ^ (h >> 32);
}

static unsigned long long ints(int high, int low)
{
	return (unsigned long long)(unsigned)high << 32 | (unsigned)low;
}

static unsigned long long floats(float high, float low)
{
	unsigned h, l;
	memcpy(&h, &high, 4);
	memcpy(&l, &low, 4);
	return (unsigned long long)h << 32 | l;
}

static unsigned long long fold_double(unsigned long long h, double v)
{
	unsigned long long bits;
	memcpy(&bits, &v, 8);
	return fold(h, bits);
}

static unsigned long long fold_list(unsigned long long h, const whaley_draw *list, int n)
{
	for (int i = 0; i < n; i++) {
		const whaley_draw *d = &list[i];
		h = fold(h, ints(d->type, d->texture));
		h = fold(h, floats(d->src_x, d->src_y));
		h = fold(h, floats(d->src_w, d->src_h));
		h = fold(h, floats(d->x, d->y));
		h = fold(h, floats(d->w, d->h));
		h = fold_double(h, d->a);
		h = fold_double(h, d->b);
		h = fold_double(h, d->c);
		h = fold_double(h, d->d);
		h = fold_double(h, d->tx);
		h = fold_double(h, d->ty);
		h = fold(h, ints((int)((unsigned)d->red << 24 | (unsigned)d->green << 16 | (unsigned)d->blue << 8 | d->alpha),
		                 (d->flip_x ? 1 : 0) | (d->flip_y ? 2 : 0) | (d->additive ? 4 : 0) | d->role << 8 | d->role_index << 16));
		h = fold(h, ints(d->level, d->scene));
		if (d->type == WHALEY_DRAW_GRID_BEGIN) {
			h = fold(h, ints(d->grid_cols, d->grid_rows));
			for (int k = 0; k < d->grid_cols * d->grid_rows; k++) h = fold(h, d->grid_on[k]);
		}
	}
	return fold(h, (unsigned long long)n);
}

/* The core's list for ports that share nothing with it: a texture is the
 * name of its file, a layer of tiles is its tiles, and nothing is said about
 * what a thing is or which level it is in. */
static unsigned long long fold_things(unsigned long long h, const whaley_draw *list, int n)
{
	for (int i = 0; i < n; i++) {
		const whaley_draw *d = &list[i];
		h = fold(h, (unsigned long long)d->type);
		if (d->texture >= 0)
			for (const char *c = whaley_texture_file(d->texture); *c; c++) h = fold(h, (unsigned char)*c);
		h = fold(h, floats(d->src_x, d->src_y));
		h = fold(h, floats(d->src_w, d->src_h));
		h = fold(h, floats(d->x, d->y));
		h = fold(h, floats(d->w, d->h));
		h = fold_double(h, d->a);
		h = fold_double(h, d->b);
		h = fold_double(h, d->c);
		h = fold_double(h, d->d);
		h = fold_double(h, d->tx);
		h = fold_double(h, d->ty);
		h = fold(h, ints((int)((unsigned)d->red << 24 | (unsigned)d->green << 16 | (unsigned)d->blue << 8 | d->alpha),
		                 (d->flip_x ? 1 : 0) | (d->flip_y ? 2 : 0) | (d->additive ? 4 : 0)));
		if (d->type == WHALEY_DRAW_TILEMAP) {
			whaley_tilemap map;
			whaley_level_tilemap(d->level, &map);
			h = fold(h, ints(map.map_w, map.map_h));
			for (int k = 0; k < map.map_w * map.map_h; k++) h = fold(h, map.tiles[k]);
		}
		if (d->type == WHALEY_DRAW_GRID_BEGIN) {
			h = fold(h, ints(d->grid_cols, d->grid_rows));
			for (int k = 0; k < d->grid_cols * d->grid_rows; k++) h = fold(h, d->grid_on[k]);
		}
	}
	return fold(h, (unsigned long long)n);
}

static bool read_pictures(const char *path)
{
	FILE *f = fopen(path, "r");
	char line[256];
	if (!f) { perror(path); return false; }
	while (fgets(line, sizeof line, f)) {
		picture_record r;
		if (line[0] == '#' || sscanf(line, "%95s %ld %llx %llx %llx", r.name, &r.frames, &r.core, &r.look, &r.things) != 5) continue;
		pictures = realloc(pictures, sizeof *pictures * (size_t)(npictures + 1));
		if (!pictures) abort();
		pictures[npictures++] = r;
	}
	fclose(f);
	return true;
}

static void compare_pictures(const picture_record *got)
{
	char a[64], b[64];
	for (int i = 0; i < npictures; i++) {
		const picture_record *want = &pictures[i];
		if (strcmp(want->name, got->name)) continue;
		snprintf(a, sizeof a, "%ld frames, %016llx", want->frames, want->core);
		snprintf(b, sizeof b, "%ld frames, %016llx", got->frames, got->core);
		if (strcmp(a, b)) report("the core's pictures: on record %s, drawn %s%s", a, b, "");
		snprintf(a, sizeof a, "%016llx", want->look);
		snprintf(b, sizeof b, "%016llx", got->look);
		if (strcmp(a, b)) report("the pictures in the look of 2026: on record %s, drawn %s%s", a, b, "");
		snprintf(a, sizeof a, "%016llx", want->things);
		snprintf(b, sizeof b, "%016llx", got->things);
		if (strcmp(a, b)) report("the core's pictures without its numbers: on record %s, drawn %s%s", a, b, "");
		return;
	}
	report("no pictures on record for %s%s%s", got->name, "", "");
}

/* ---- one trace --------------------------------------------------------- */

static void add_pictures(picture_record *r, whaley_look *look, const whaley *g)
{
	int n;
	const whaley_draw *list = whaley_draw_list(g, &n);
	r->core = fold_list(r->core, list, n);
	r->things = fold_things(r->things, list, n);
	list = whaley_look_draw_list(look, g, &n);
	r->look = fold_list(r->look, list, n);
	if (frames_out) fprintf(frames_out, "%s %ld %016llx %016llx %016llx\n", r->name, r->frames, r->core, r->look, r->things);
	r->frames++;
}

typedef struct {
	int active;            /* a step is waiting for its records */
	int drew;              /* the port drew a frame in this step */
	int vsync;             /* the step is a display refresh */
	int have_frame;        /* the trace has an F record for this step */
	int dumped;            /* the original recorded state for this step */
} step;

static void finish_step(whaley *g, step *st)
{
	if (!st->active) return;
	compare_events();
	if (st->vsync && st->drew != st->have_frame)
		report("the original %s a frame for this refresh, the port %s", st->have_frame ? "drew" : "skipped",
		       st->drew ? "drew one" : "did not", "");
	if (st->dumped) compare_state(g);
	st->active = 0;
}

static int run_trace(const char *path, long stop_after)
{
	FILE *f = fopen(path, "r");
	if (!f) { perror(path); return 2; }
	const char *slash = strrchr(path, '/');
	const char *name = slash ? slash + 1 : path;
	trace_name = name;
	lineno = 0;
	mismatches = 0;
	ngot = nwant = 0;
	state_reset();

	whaley_config cfg;
	memset(&cfg, 0, sizeof cfg);
	char *save = NULL;
	size_t save_len = 0, save_cap = 0;
	long save_lines = -1;
	whaley *g = NULL;
	whaley_look *look = NULL;
	picture_record drawn;
	memset(&drawn, 0, sizeof drawn);
	snprintf(drawn.name, sizeof drawn.name, "%.*s", (int)(strlen(name) > 6 && !strcmp(name + strlen(name) - 6, ".trace") ? strlen(name) - 6 : strlen(name)), name);
	step st;
	memset(&st, 0, sizeof st);
	long frames = 0, inputs = 0, refreshes = 0, app_events = 0;
	int ended = 0;
	static char line[4096];

	while (fgets(line, sizeof line, f)) {
		lineno++;
		size_t len = strlen(line);
		while (len && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = 0;
		if (!len) continue;
		if (lineno == 1) {
			if (strcmp(line, "whaley-trace 1")) { fprintf(stderr, "%s: not a whaley trace\n", path); fclose(f); return 2; }
			continue;
		}
		char kind = line[0];
		const char *arg = len > 2 ? line + 2 : "";

		if (kind == 'B' || kind == 'V' || kind == 'I' || kind == 'A' || kind == 'E') {
			if (g) finish_step(g, &st);
			if (mismatches) break;
			if (stop_after >= 0 && frames > stop_after) break;
		}

		switch (kind) {
		case 'M': {
			double w, h;
			int level, mode;
			if (sscanf(arg, "screen %lfx%lf", &w, &h) == 2) {
				cfg.screen_width = (int)w;
				cfg.screen_height = (int)h;
			} else if (sscanf(arg, "entry level %d %d", &level, &mode) == 2) {
				cfg.start_level = level;
				cfg.start_mode = mode;
			} else if (!strcmp(arg, "entry app")) {
				cfg.start_level = 0;
			} else if (sscanf(arg, "save %ld", &save_lines) == 1) {
				save_len = 0;
			}
			break;
		}
		case 'D':
			/* one line of the saved game */
			if (save_len + len + 1 > save_cap) {
				save_cap = (save_cap + len + 1) * 2;
				save = realloc(save, save_cap);
				if (!save) abort();
			}
			memcpy(save + save_len, arg, len > 2 ? len - 2 : 0);
			save_len += len > 2 ? len - 2 : 0;
			save[save_len++] = '\n';
			save_lines--;
			break;
		case 'B':
			step_line = lineno;
			snprintf(step_text, sizeof step_text, "launch");
			if (save_lines > 0) { fprintf(stderr, "%s:%ld: the saved game is cut short\n", path, lineno); goto bad; }
			if (save) {
				cfg.save_data = save;
				cfg.save_size = save_len;
			}
			g = whaley_create(&cfg);
			look = whaley_look_create();
			whaley_look_watch(look, g);
			add_pictures(&drawn, look, g);
			collect_events(g);
			memset(&st, 0, sizeof st);
			st.active = 1;
			st.drew = 1;
			break;
		case 'V': {
			long n;
			double ts;
			if (!g || sscanf(arg, "%ld %lf", &n, &ts) != 2) { fprintf(stderr, "%s:%ld: bad V record\n", path, lineno); goto bad; }
			step_line = lineno;
			snprintf(step_text, sizeof step_text, "display refresh %ld, after frame %ld", n, frames - 1);
			memset(&st, 0, sizeof st);
			st.active = 1;
			st.vsync = 1;
			st.drew = whaley_vsync(g, ts);
			whaley_look_watch(look, g);
			if (st.drew) add_pictures(&drawn, look, g);
			collect_events(g);
			refreshes++;
			break;
		}
		case 'I': {
			char k;
			double x, y;
			if (!g || sscanf(arg, "%c %lf %lf", &k, &x, &y) != 3) { fprintf(stderr, "%s:%ld: bad I record\n", path, lineno); goto bad; }
			step_line = lineno;
			snprintf(step_text, sizeof step_text, "touch %s at (%g, %g), after frame %ld",
			         k == 'b' ? "began" : k == 'm' ? "moved" : k == 'e' ? "ended" : "cancelled", x, y, frames - 1);
			memset(&st, 0, sizeof st);
			st.active = 1;
			st.dumped = 1;
			if (k == 'b') whaley_touch_began(g, x, y);
			else if (k == 'm') whaley_touch_moved(g, x, y);
			else if (k == 'e') whaley_touch_ended(g);
			else whaley_touch_cancelled(g);
			collect_events(g);
			inputs++;
			break;
		}
		case 'A':
			if (!g) { fprintf(stderr, "%s:%ld: bad A record\n", path, lineno); goto bad; }
			step_line = lineno;
			snprintf(step_text, sizeof step_text, "the app is told: %.40s, after frame %ld", arg, frames - 1);
			memset(&st, 0, sizeof st);
			st.active = 1;
			st.dumped = 1;
			if (!strcmp(arg, "resign")) whaley_app_will_resign_active(g);
			else if (!strcmp(arg, "activate")) whaley_app_did_become_active(g);
			else if (!strcmp(arg, "background")) whaley_app_did_enter_background(g);
			else if (!strcmp(arg, "foreground")) whaley_app_will_enter_foreground(g);
			else if (!strcmp(arg, "timechange")) whaley_app_significant_time_change(g);
			else if (strcmp(arg, "memwarn")) { fprintf(stderr, "%s:%ld: unknown app event\n", path, lineno); goto bad; }
			/* (a memory warning makes the original drop caches; nothing of
			 * the game depends on them, so the core has no call for it and
			 * the state must simply be unchanged) */
			collect_events(g);
			app_events++;
			break;
		case 'O':
			if (nwant < MAX_EV) snprintf(want_ev[nwant++], 96, "%.95s", arg);
			break;
		case 'F': {
			long idx;
			char dt[64], mine[64];
			if (!g || sscanf(arg, "%ld %63s", &idx, dt) != 2) { fprintf(stderr, "%s:%ld: bad F record\n", path, lineno); goto bad; }
			st.have_frame = 1;
			st.dumped = 1;
			if (st.drew) {
				snprintf(mine, sizeof mine, "%.17g", whaley_last_dt(g));
				if (strcmp(mine, dt)) report("frame time: original %s, port %s%s", dt, mine, "");
				if ((long)whaley_frame_count(g) - 1 != idx) report("frame index: original %s, port differs%s%s", arg, "", "");
			}
			frames++;
			break;
		}
		case 'S':
			if (arg[0] == '-') {
				state_del(arg + 1);
			} else {
				char *eq = strchr(line + 2, '=');
				if (!eq) { fprintf(stderr, "%s:%ld: bad S record\n", path, lineno); goto bad; }
				*eq = 0;
				state_set(line + 2, eq + 1);
			}
			break;
		case 'E':
			ended = 1;
			break;
		default:
			fprintf(stderr, "%s:%ld: unknown record '%c'\n", path, lineno, kind);
			goto bad;
		}
		if (ended) break;
	}
	fclose(f);
	free(save);
	if (g) {
		if (!mismatches && !ended && stop_after < 0) {
			fprintf(stderr, "%s: truncated (no END record)\n", path);
			mismatches++;
		}
		if (!mismatches && ended && npictures) compare_pictures(&drawn);
		if (!mismatches && ended && pictures_out)
			fprintf(pictures_out, "%-34s %6ld %016llx %016llx %016llx\n", drawn.name, drawn.frames, drawn.core, drawn.look, drawn.things);
		whaley_look_destroy(look);
		whaley_destroy(g);
	}
	if (mismatches) {
		if (mismatches > MAX_REPORT) fprintf(stderr, "    ... and %ld more\n", mismatches - MAX_REPORT);
		printf("FAIL  %s\n", name);
		return 1;
	}
	printf("ok    %-34s %6ld frames, %6ld refreshes, %5ld touch events", name, frames, refreshes, inputs);
	if (app_events) printf(", %ld app events", app_events);
	printf("\n");
	return 0;

bad:
	fclose(f);
	free(save);
	whaley_look_destroy(look);
	if (g) whaley_destroy(g);
	printf("FAIL  %s\n", path);
	return 2;
}

int main(int argc, char **argv)
{
	int failed = 0, ran = 0;
	long stop_after = -1;
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--stop-after") && i + 1 < argc) { stop_after = atol(argv[++i]); continue; }
		if (!strcmp(argv[i], "--pictures") && i + 1 < argc) { if (!read_pictures(argv[++i])) return 2; continue; }
		if ((!strcmp(argv[i], "--record-pictures") || !strcmp(argv[i], "--frames")) && i + 1 < argc) {
			FILE *f = fopen(argv[i + 1], "w");
			if (!f) { perror(argv[i + 1]); return 2; }
			if (!strcmp(argv[i], "--frames")) frames_out = f;
			else {
				pictures_out = f;
				fprintf(f, "# What is drawn in each trace: its name, the frames drawn, and a digest over all of them of the core's\n"
				           "# draw list, of the look of 2026, and of the draw list without the core's own numbers for things, for ports\n"
				           "# that have others (written by whaley_replay --record-pictures).\n");
			}
			i++;
			continue;
		}
		ran++;
		if (run_trace(argv[i], stop_after)) failed++;
	}
	if (!ran) {
		fprintf(stderr, "usage: replay [--stop-after FRAME] [--pictures FILE | --record-pictures FILE] [--frames FILE] trace...\n");
		return 2;
	}
	state_reset();
	free(entries);
	free(pictures);
	if (pictures_out) fclose(pictures_out);
	if (frames_out) fclose(frames_out);
	printf("%d of %d traces match the original frame for frame\n", ran - failed, ran);
	return failed ? 1 : 0;
}
