/*
 * Whaley -- a game that is being played (see session.h).
 */
#include "session.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static void show_nothing(session *s, int drew) { (void)s; (void)drew; }
static void play_nothing(session *s) { whaley_event ev; while (whaley_poll_event(s->game, &ev)) { } }
static bool never_closed(session *s) { (void)s; return false; }

/* ---- what happens, for whoever wants to know ---- */

static void clock_line(session *s, const char *by, const char *words)
{
	char line[256];
	whaley_level_view v;
	unsigned long tick = whaley_level_views(s->game, &v, 1) ? v.updates : 0;
	int n = snprintf(line, sizeof line, "%lu:%02lu %s%s", tick / 3600, tick / 60 % 60, by, *by ? ": " : "");
	snprintf(line + n, sizeof line - (size_t)n, "%c%s", *by ? tolower((unsigned char)*words) : *words, words + 1);
	s->told(s, line);
}

static void note(session *s, session_note n)
{
	if (n.what != NOTED_WISH) {
		n.refresh = s->refreshes;
		if (*s->by) n.who = s->by;
	}
	if (s->noted) s->noted(s, &n);
}

/* What has happened by now, and shows from that refresh on */
static void tell_story(session *s, long shows)
{
	whaley_happening h;
	char words[200];
	if (!s->story) return;
	whaley_story_watch(s->story, s->game);
	while (whaley_story_next(s->story, &h)) {
		/* what a finger does, is done by somebody */
		bool finger = h.kind == WHALEY_BUBBLE_CREATED || h.kind == WHALEY_BUBBLE_EXPANDED || h.kind == WHALEY_BUBBLE_RELEASED;
		if (s->told) clock_line(s, finger ? s->by : "", whaley_happening_sentence(&h, words, sizeof words));
		session_note n = { .what = NOTED_HAPPENING, .refresh = shows, .happening = &h, .who = finger && *s->by ? s->by : NULL };
		if (s->noted) s->noted(s, &n);
	}
}

void session_tell(session *s)
{
	if (!s->story) s->story = whaley_story_create();
	tell_story(s, s->refreshes);
	if (!s->refreshes) note(s, (session_note){ .what = NOTED_REFRESH, .drew = 1 });      /* the first frame is there from the start */
}

/* ---- the game ---- */

void session_start(session *s, const whaley_config *cfg, bool look, bool reduced_motion)
{
	if (!s->refreshed) s->refreshed = show_nothing;
	if (!s->asked) s->asked = play_nothing;
	if (!s->closed) s->closed = never_closed;
	s->game = whaley_create(cfg);
	if (look) {
		s->look = whaley_look_create();
		whaley_look_set_reduced_motion(s->look, reduced_motion);
		whaley_look_watch(s->look, s->game);
	}
}

void session_end(session *s)
{
	if (s->script && s->script != stdin) fclose(s->script);
	whaley_story_destroy(s->story);
	whaley_look_destroy(s->look);
	whaley_destroy(s->game);
}

static int refresh_at(session *s, double timestamp)
{
	int drew = whaley_vsync(s->game, timestamp);
	if (s->look) whaley_look_watch(s->look, s->game);
	tell_story(s, s->refreshes);
	note(s, (session_note){ .what = NOTED_REFRESH, .drew = drew });
	return drew;
}

int session_refresh(session *s)
{
	return refresh_at(s, (double)++s->refreshes * WHALEY_FRAME_TIME);
}

static const char *phase(char what) { return what == 'b' ? "began" : what == 'm' ? "moved" : what == 'e' ? "ended" : "cancelled"; }

void session_touch(session *s, char what, double x, double y)
{
	note(s, (session_note){ .what = NOTED_INPUT, .kind = phase(what), .x = x, .y = y });
	switch (what) {
	case 'b': whaley_touch_began(s->game, x, y); break;
	case 'm': whaley_touch_moved(s->game, x, y); break;
	case 'e': whaley_touch_ended(s->game); break;
	default: whaley_touch_cancelled(s->game); break;
	}
	tell_story(s, s->refreshes + 1);
}

/* what a player would like to do, where somebody else decides */
static void wish(session *s, char what, double x, double y, long ago)
{
	long then = s->refreshes > ago ? s->refreshes - ago : 0;
	if (*s->guard) note(s, (session_note){ .what = NOTED_WISH, .refresh = then, .kind = phase(what), .x = x, .y = y });
}

void session_finger(session *s, char what, double x, double y)
{
	if (!s->live) { session_touch(s, what, x, y); return; }
	wish(s, what, x, y, 0);
	if (s->telling) printf("P %c %g %g\n", what, x, y);
}

void session_set_invincible(session *s, bool on)
{
	if (on == (whaley_invincible(s->game) != 0)) return;
	note(s, (session_note){ .what = NOTED_INPUT, .kind = on ? "invincible" : "mortal" });
	whaley_set_invincible(s->game, on);
}

void session_set_world(session *s, int which, int points)
{
	const whaley_world_size *size = whaley_world_info(which);
	if (!size) return;
	points = points < size->least ? size->least : points > size->most ? size->most : points;
	if (points == whaley_world(s->game, which)) return;
	note(s, (session_note){ .what = NOTED_INPUT, .kind = size->name, .x = points });
	whaley_set_world(s->game, which, points);
}

bool session_app(session *s, const char *what)
{
	static const char *const known[] = { "resign", "activate", "background", "foreground", "timechange" };
	for (int i = 0; i < 5; i++) if (!strcmp(what, known[i])) note(s, (session_note){ .what = NOTED_INPUT, .kind = known[i] });
	if (!strcmp(what, "resign")) whaley_app_will_resign_active(s->game);
	else if (!strcmp(what, "activate")) whaley_app_did_become_active(s->game);
	else if (!strcmp(what, "background")) whaley_app_did_enter_background(s->game);
	else if (!strcmp(what, "foreground")) whaley_app_will_enter_foreground(s->game);
	else if (!strcmp(what, "timechange")) whaley_app_significant_time_change(s->game);
	else return false;
	tell_story(s, s->refreshes + 1);
	return true;
}

/* ---- a program at the controls -----------------------------------------------
 * The script may come from another program that wants to see what becomes of a
 * step before it says the next.  "ask" tells it, on standard output: what has
 * changed in the state of the game since the last time, as the S lines of a
 * trace, and then a line with a question mark.  Objective-C/Harness does the same
 * with the original.
 *
 * With `live` somebody may be sitting there.  What that player's finger does
 * goes to the other program and not to the game: "P b x y" when it comes down,
 * "P m x y" when it moves and "P e x y" when it goes up, like the I lines of a
 * trace. */

typedef struct { char *key, *value; long told; } item;
static item *items;                     /* what the other program knows, by a hash of the key */
static size_t nitems, capitems;

static char *copied(const char *s)
{
	size_t n = strlen(s) + 1;
	char *c = malloc(n);
	if (!c) abort();
	return memcpy(c, s, n);
}

static item *item_for(const char *key)
{
	size_t h = 5381;
	for (const char *c = key; *c; c++) h = h * 33 + (unsigned char)*c;
	while (items[h % capitems].key && strcmp(items[h % capitems].key, key)) h++;
	return &items[h % capitems];
}

static void tell_item(void *ctx, const char *key, const char *value)
{
	const session *s = ctx;
	if (nitems * 2 >= capitems) {
		item *old = items;
		size_t n = capitems;
		capitems = n ? n * 2 : 4096;
		items = calloc(capitems, sizeof *items);
		if (!items) abort();
		for (size_t i = 0; i < n; i++) if (old[i].key) *item_for(old[i].key) = old[i];
		free(old);
	}
	item *it = item_for(key);
	if (!it->key) { it->key = copied(key); nitems++; }
	if (!it->value || strcmp(it->value, value)) {
		free(it->value);
		it->value = copied(value);
		printf("S %s=%s\n", key, value);
	}
	it->told = s->telling;
}

static void answer(session *s)
{
	s->telling++;
	whaley_dump_state(s->game, tell_item, s);
	for (size_t i = 0; i < capitems; i++) {
		if (!items[i].value || items[i].told == s->telling) continue;
		free(items[i].value);
		items[i].value = NULL;
		printf("S -%s\n", items[i].key);
	}
	printf("?\n");
	fflush(stdout);
}

/* ---- scripts ---- */

static char line[4096];

static void pass(session *s, int refreshes)
{
	for (int i = 0; i < refreshes; i++) s->refreshed(s, session_refresh(s));
}

static bool next_line(session *s)
{
	if (s->line_held) { s->line_held = false; return true; }
	return !s->closed(s) && fgets(line, sizeof line, s->script);
}

/* a line that says who somebody is */
static bool introduced(session *s)
{
	return sscanf(line, " player %63[^\r\n]", s->player) == 1 || sscanf(line, " guard %31[^\r\n]", s->guard) == 1;
}

int session_play_script(session *s, const char *path)
{
	while (next_line(s)) {
		char cmd[32];
		double a = 0, b = 0, c = 0, d = 0, e = 0;
		char *hash = strchr(line, '#');
		if (hash) *hash = 0;
		int n = sscanf(line, "%31s %lf %lf %lf %lf %lf", cmd, &a, &b, &c, &d, &e);
		if (n < 1 || !strcmp(cmd, "level") || introduced(s)) continue;
		if (!strcmp(cmd, "wait")) {
			pass(s, (int)a);
		} else if (!strcmp(cmd, "down")) {
			session_touch(s, 'b', a, b);
		} else if (!strcmp(cmd, "move")) {
			session_touch(s, 'm', a, b);
		} else if (!strcmp(cmd, "up")) {
			session_touch(s, 'e', 0, 0);
		} else if (!strcmp(cmd, "cancel")) {
			session_touch(s, 'c', 0, 0);
		} else if (!strcmp(cmd, "tap")) {
			session_touch(s, 'b', a, b);
			pass(s, n >= 4 ? (int)c : 3);
			session_touch(s, 'e', 0, 0);
		} else if (!strcmp(cmd, "drag")) {
			int steps = (int)e < 1 ? 1 : (int)e;
			session_touch(s, 'b', a, b);
			for (int i = 1; i <= steps; i++) {
				pass(s, 1);
				session_touch(s, 'm', a + (c - a) * i / steps, b + (d - b) * i / steps);
			}
			pass(s, 1);
			session_touch(s, 'e', 0, 0);
		} else if (!strcmp(cmd, "ask")) {
			answer(s);
		} else if (sscanf(line, " wish %lf %31s %lf %lf", &c, cmd, &a, &b) >= 2) {
			wish(s, !strcmp(cmd, "down") ? 'b' : !strcmp(cmd, "move") ? 'm' : !strcmp(cmd, "up") ? 'e' : 'c', a, b, (long)c);
		} else if (!strcmp(cmd, "by")) {
			sscanf(line, " by %31[^\r\n]", s->by);
			if (!strcmp(s->by, "player")) *s->by = 0;
		} else if (!session_app(s, cmd)
		           && strcmp(cmd, "period") && strcmp(cmd, "memwarn") && strcmp(cmd, "save") && strcmp(cmd, "screen")) {
			fprintf(stderr, "%s: unknown command '%s'\n", path, cmd);
			return 1;
		}
		s->asked(s);
	}
	return 0;
}

/* The scenario's own "screen W H" and "level N MODE" lines, which come before
 * all others, decide how a scripted run starts.  (Its "save" lines are the
 * harness's to turn into a saved game; replay the recorded trace to start
 * from one.) */
bool session_open_script(session *s, const char *path, whaley_config *cfg)
{
	FILE *script = strcmp(path, "-") ? fopen(path, "r") : stdin;
	if (!script) perror(path);
	return session_read_script(s, script, cfg);
}

bool session_read_script(session *s, FILE *script, whaley_config *cfg)
{
	s->script = script;
	if (!script) return false;
	while (fgets(line, sizeof line, s->script)) {
		char cmd[32];
		int level, mode, w, h;
		if (sscanf(line, " screen %d %d", &w, &h) == 2) {
			cfg->screen_width = w;
			cfg->screen_height = h;
		} else if (sscanf(line, " level %d %d", &level, &mode) == 2) {
			cfg->start_level = level;
			cfg->start_mode = mode;
			break;
		} else if (introduced(s)) {
			continue;
		} else if (sscanf(line, "%31s", cmd) == 1 && cmd[0] != '#' && strcmp(cmd, "save")) {
			s->line_held = true;
			break;
		}
	}
	return true;
}

/* ---- recordings ---- */

static char *recorded_save;              /* the saved game that a recording starts from; it stays until the game has it */
static size_t recorded_save_size;

/* the launch conditions a trace records before its B line */
bool session_open_recording(session *s, const char *path, whaley_config *cfg)
{
	size_t room = 0;
	s->script = fopen(path, "r");
	if (!s->script) { perror(path); return false; }
	recorded_save_size = 0;
	while (fgets(line, sizeof line, s->script)) {
		size_t len = strcspn(line, "\r\n");
		double w, h;
		int level, mode;
		line[len] = 0;
		if (line[0] == 'B') break;
		if (sscanf(line, "M screen %lfx%lf", &w, &h) == 2) {
			cfg->screen_width = (int)w;
			cfg->screen_height = (int)h;
		} else if (sscanf(line, "M entry level %d %d", &level, &mode) == 2) {
			cfg->start_level = level;
			cfg->start_mode = mode;
		} else if (!strcmp(line, "M entry app")) {
			cfg->start_level = 0;
		} else if (line[0] == 'D') {
			size_t n = len > 2 ? len - 2 : 0;
			if (recorded_save_size + n + 1 > room) {
				room = (room + n + 1) * 2;
				recorded_save = realloc(recorded_save, room);
				if (!recorded_save) abort();
			}
			memcpy(recorded_save + recorded_save_size, line + 2, n);
			recorded_save_size += n;
			recorded_save[recorded_save_size++] = '\n';
		}
	}
	cfg->save_data = recorded_save;
	cfg->save_size = recorded_save_size;
	return true;
}

int session_play_recording(session *s, const char *path)
{
	(void)path;
	while (!s->closed(s) && fgets(line, sizeof line, s->script)) {
		long n;
		double timestamp, x = 0, y = 0;
		char k, what[32];
		if (sscanf(line, "V %ld %lf", &n, &timestamp) == 2) {
			s->refreshes++;
			s->refreshed(s, refresh_at(s, timestamp));
			continue;
		}
		if (sscanf(line, "I %c %lf %lf", &k, &x, &y) >= 1) session_touch(s, k, x, y);
		else if (sscanf(line, "A %31s", what) == 1) session_app(s, what);
		else continue;
		s->asked(s);
	}
	return 0;
}

bool session_again(session *s, const char *kind, double x, double y)
{
	if (!strcmp(kind, "began")) session_touch(s, 'b', x, y);
	else if (!strcmp(kind, "moved")) session_touch(s, 'm', x, y);
	else if (!strcmp(kind, "ended")) session_touch(s, 'e', 0, 0);
	else if (!strcmp(kind, "cancelled")) session_touch(s, 'c', 0, 0);
	else if (!strcmp(kind, "invincible") || !strcmp(kind, "mortal")) session_set_invincible(s, *kind == 'i');
	else if (whaley_world_find(kind) >= 0) session_set_world(s, whaley_world_find(kind), (int)x);
	else return session_app(s, kind);
	return true;
}

/* ---- the saved game --------------------------------------------------------
 * The core says when the original writes its save file and hands over the
 * bytes; here they are kept in a file. */

char *session_read_save(const char *path, size_t *size)
{
	FILE *f = fopen(path, "rb");
	char *data = NULL;
	long n = 0;
	if (!f) return NULL;
	if (fseek(f, 0, SEEK_END) == 0 && (n = ftell(f)) > 0 && fseek(f, 0, SEEK_SET) == 0) data = malloc((size_t)n);
	if (data && fread(data, 1, (size_t)n, f) != (size_t)n) { free(data); data = NULL; }
	fclose(f);
	*size = data ? (size_t)n : 0;
	return data;
}

/* It is written beside the old file and moved over it, so that a crash in between leaves one of the two whole. */
bool session_write_save(session *s, const char *path)
{
	size_t size = whaley_save_size(s->game);
	char *data = malloc(size + 1), *beside = malloc(strlen(path) + 5);
	bool ok = false;
	if (!data || !beside) abort();
	whaley_save_data(s->game, data, size);
	sprintf(beside, "%s.new", path);
	FILE *f = fopen(beside, "wb");
	if (f) {
		ok = fwrite(data, 1, size, f) == size;
		ok = fclose(f) == 0 && ok;
#if defined(_WIN32)
		if (ok) remove(path);             /* rename() does not replace an existing file there */
#endif
		ok = ok && rename(beside, path) == 0;
	}
	free(data);
	free(beside);
	return ok;
}
