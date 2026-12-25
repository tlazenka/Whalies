/*
 * Whaley portable core -- the saved game.
 *
 * The original keeps its progress by archiving the GameState object with
 * NSKeyedArchiver (GameState.m, Level.m and Score.m say which fields, in
 * which order and as which type).  Apple's archive is a binary property
 * list whose layout the sources do not define, so the port writes the same
 * fields in a plain text form of its own -- the one the reference harness's
 * stand-in for NSKeyedArchiver writes, which lets the trace test compare
 * every save the two make byte for byte:
 *
 *     obj <class> <number of keys>      an object, followed by its keys
 *     key <name>                        ... each followed by its value:
 *     int <decimal>                     -encodeInt:  (a 32-bit int)
 *     bool <0|1>                        -encodeBool:
 *     float <8 hex digits>              -encodeFloat: (the IEEE bits)
 *     str <length>                      a string: its bytes are the next line
 *     null                              NSNull
 *
 * Arrays and dictionaries are objects with the keys NS.count, NS.object.<i>
 * and NS.key.<i>; a number inside one is an NSNumber object with the key v.
 *
 * What the coders lose is lost here as well: integers are stored as int,
 * and times and angles as float, so a best time that was never set (the
 * largest double) comes back from a save as infinity.
 *
 * Reading is strict.  The game only ever reads what it wrote, so anything
 * else -- another key, another order, a truncated file -- is not a saved
 * game, and the game starts as it does on a fresh install.
 */
#include "wy_game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- writing ------------------------------------------------------------ */

typedef struct {
	char *p;
	size_t n, cap;
} sbuf;

static void sb_put(sbuf *b, const char *s)
{
	size_t len = strlen(s);
	if (b->n + len + 1 > b->cap) {
		b->cap = (b->cap + len + 1) * 2;
		b->p = realloc(b->p, b->cap);
		if (!b->p) abort();
	}
	memcpy(b->p + b->n, s, len + 1);
	b->n += len;
}

static void sb_key(sbuf *b, const char *key)
{
	sb_put(b, "key ");
	sb_put(b, key);
	sb_put(b, "\n");
}

static void sb_keyi(sbuf *b, const char *stem, long i)
{
	char t[48];
	snprintf(t, sizeof t, "key %s%ld\n", stem, i);
	sb_put(b, t);
}

/* -encodeInt:forKey: takes an int: an NSInteger is cut to its low 32 bits */
static void sb_int(sbuf *b, long v)
{
	char t[32];
	snprintf(t, sizeof t, "int %ld\n", (long)(int32_t)(uint32_t)(unsigned long)v);
	sb_put(b, t);
}

static void sb_count(sbuf *b, long v)     /* -encodeInteger:forKey: */
{
	char t[32];
	snprintf(t, sizeof t, "int %ld\n", v);
	sb_put(b, t);
}

static void sb_bool(sbuf *b, bool v)
{
	sb_put(b, v ? "bool 1\n" : "bool 0\n");
}

/* -encodeFloat:forKey: takes a float: a CGFloat is rounded to single precision */
static void sb_float(sbuf *b, cgf v)
{
	char t[32];
	float f = (float)v;
	uint32_t bits;
	memcpy(&bits, &f, 4);
	snprintf(t, sizeof t, "float %08lx\n", (unsigned long)bits);
	sb_put(b, t);
}

static void sb_obj(sbuf *b, const char *cls, long keys)
{
	char t[64];
	snprintf(t, sizeof t, "obj %s %ld\n", cls, keys);
	sb_put(b, t);
}

static void sb_number(sbuf *b, long v)    /* an NSNumber made with +numberWithInt: */
{
	sb_obj(b, "NSNumber", 1);
	sb_key(b, "v");
	sb_int(b, v);
}

/* -[Score encodeWithCoder:] */
static void write_score(sbuf *b, const wy_score *s)
{
	sb_obj(b, "Score", 4);
	sb_key(b, "bestCollectiblesCaptured");
	sb_int(b, s->bestCollectiblesCaptured);
	sb_key(b, "bestBubblesUsed");
	sb_int(b, s->bestBubblesUsed);
	sb_key(b, "highScore");
	sb_int(b, s->highScore);
	sb_key(b, "bestTime");
	sb_float(b, s->bestTime);
}

/* -[Level encodeWithCoder:] */
static void write_level(sbuf *b, const wy_level *l)
{
	sb_obj(b, "Level", 9);
	sb_key(b, "num");
	sb_int(b, l->num);
	sb_key(b, "collectiblesCaptured");
	sb_obj(b, "NSMutableArray", l->ncaptured + 1);
	sb_key(b, "NS.count");
	sb_count(b, l->ncaptured);
	for (int i = 0; i < l->ncaptured; i++) {
		sb_keyi(b, "NS.object.", i);
		sb_number(b, l->captured[i]);
	}
	sb_key(b, "checkpointIndex");
	sb_int(b, l->checkpointIndex);
	sb_key(b, "bubblesUsed");
	sb_int(b, l->bubblesUsed);
	sb_key(b, "totalTime");
	sb_float(b, l->totalTime);
	sb_key(b, "levelImageRotation");
	sb_float(b, l->levelImageRotation);
	sb_key(b, "totalCollectibles");
	sb_int(b, l->totalCollectibles);
	sb_key(b, "gameMode");
	sb_int(b, l->gameMode);
	sb_key(b, "scores");
	sb_obj(b, "NSMutableDictionary", 7);
	sb_key(b, "NS.count");
	sb_count(b, 3);
	for (int m = 0; m < 3; m++) {
		char t[32];
		sb_keyi(b, "NS.key.", m);
		snprintf(t, sizeof t, "str 1\n%d\n", m);
		sb_put(b, t);
		sb_keyi(b, "NS.object.", m);
		write_score(b, &l->scores[m]);
	}
}

/* -[GameState encodeWithCoder:] */
static void write_gamestate(sbuf *b, const wy_gamestate *gs)
{
	sb_obj(b, "GameState", 5);
	sb_key(b, "levelsAchieved");
	sb_int(b, gs->levelsAchieved);
	sb_key(b, "hasExtraBounce");
	sb_bool(b, gs->hasExtraBounce);
	sb_key(b, "levels");
	sb_obj(b, "NSMutableArray", WY_MAX_NUM_LEVELS + 1);
	sb_key(b, "NS.count");
	sb_count(b, WY_MAX_NUM_LEVELS);
	for (int i = 0; i < WY_MAX_NUM_LEVELS; i++) {
		sb_keyi(b, "NS.object.", i);
		write_level(b, &gs->levels[i]);
	}
	sb_key(b, "transparentGameTitleCharacters");
	sb_obj(b, "NSMutableArray", 10 + 1);
	sb_key(b, "NS.count");
	sb_count(b, 10);
	for (int i = 0; i < 10; i++) {
		sb_keyi(b, "NS.object.", i);
		if (gs->titleTransparent[i]) sb_number(b, 1);
		else sb_put(b, "null\n");
	}
	sb_key(b, "transparentCredits");
	sb_bool(b, gs->transparentCredits);
}

static uint64_t fnv1a64(const char *p, size_t n)
{
	uint64_t h = 14695981039346656037ULL;
	for (size_t i = 0; i < n; i++) {
		h ^= (unsigned char)p[i];
		h *= 1099511628211ULL;
	}
	return h;
}

/* +[GameState saveGameStateToFile] */
void wy_gamestate_save(whaley *g)
{
	sbuf b = { g->saveData, 0, g->saveCap };
	if (b.p) b.p[0] = 0;
	write_gamestate(&b, &g->gs);
	g->saveData = b.p;
	g->saveCap = b.cap;
	g->saveSize = b.n;
	wy_emit(g, WHALEY_EV_SAVE, 0, 0, 0);
	whaley_event *e = &g->events[g->nevents - 1];
	e->size = b.n;
	e->digest = fnv1a64(b.p, b.n);
}

/* ---- reading ------------------------------------------------------------ */

typedef struct {
	const char *p, *end;
	bool ok;
} reader;

/* the next line, without its newline */
static bool rd_line(reader *r, const char **line, size_t *len)
{
	if (!r->ok) return false;
	const char *nl = r->p < r->end ? memchr(r->p, '\n', (size_t)(r->end - r->p)) : NULL;
	if (!nl) { r->ok = false; return false; }
	*line = r->p;
	*len = (size_t)(nl - r->p);
	r->p = nl + 1;
	return true;
}

static void rd_expect(reader *r, const char *text)
{
	const char *line;
	size_t len;
	if (!rd_line(r, &line, &len)) return;
	if (len != strlen(text) || memcmp(line, text, len)) r->ok = false;
}

static void rd_key(reader *r, const char *key)
{
	char t[64];
	snprintf(t, sizeof t, "key %s", key);
	rd_expect(r, t);
}

static void rd_keyi(reader *r, const char *stem, long i)
{
	char t[64];
	snprintf(t, sizeof t, "key %s%ld", stem, i);
	rd_expect(r, t);
}

static void rd_obj(reader *r, const char *cls, long keys)
{
	char t[64];
	snprintf(t, sizeof t, "obj %s %ld", cls, keys);
	rd_expect(r, t);
}

/* "<word> <decimal>": a number that fits an int, written the one way the
 * writer writes it */
static long rd_number(reader *r, const char *word)
{
	const char *line;
	size_t len, w = strlen(word);
	if (!rd_line(r, &line, &len)) return 0;
	if (len < w + 2 || memcmp(line, word, w) || line[w] != ' ') { r->ok = false; return 0; }
	const char *q = line + w + 1, *e = line + len;
	bool neg = false;
	if (*q == '-') { neg = true; q++; }
	if (q == e || e - q > 10 || (*q == '0' && (e - q > 1 || neg))) { r->ok = false; return 0; }
	long v = 0;
	for (; q < e; q++) {
		if (*q < '0' || *q > '9') { r->ok = false; return 0; }
		v = v * 10 + (*q - '0');
	}
	if (neg) v = -v;
	if (v < -2147483647L - 1 || v > 2147483647L) { r->ok = false; return 0; }
	return v;
}

static long rd_int(reader *r) { return rd_number(r, "int"); }

static bool rd_bool(reader *r)
{
	long v = rd_number(r, "bool");
	if (v != 0 && v != 1) r->ok = false;
	return v == 1;
}

static cgf rd_float(reader *r)
{
	const char *line;
	size_t len;
	if (!rd_line(r, &line, &len)) return 0;
	if (len != 14 || memcmp(line, "float ", 6)) { r->ok = false; return 0; }
	uint32_t bits = 0;
	for (int i = 6; i < 14; i++) {
		char c = line[i];
		uint32_t d;
		if (c >= '0' && c <= '9') d = (uint32_t)(c - '0');
		else if (c >= 'a' && c <= 'f') d = (uint32_t)(c - 'a' + 10);
		else { r->ok = false; return 0; }
		bits = (bits << 4) | d;
	}
	float f;
	memcpy(&f, &bits, 4);
	return f;                             /* -decodeFloatForKey:, widened to CGFloat */
}

/* an NSNumber as the writer writes it */
static long rd_nsnumber(reader *r)
{
	rd_obj(r, "NSNumber", 1);
	rd_key(r, "v");
	return rd_int(r);
}

/* -[Score initWithCoder:] */
static void read_score(reader *r, wy_score *s)
{
	rd_obj(r, "Score", 4);
	rd_key(r, "bestCollectiblesCaptured");
	s->bestCollectiblesCaptured = rd_int(r);
	rd_key(r, "bestBubblesUsed");
	s->bestBubblesUsed = rd_int(r);
	rd_key(r, "highScore");
	s->highScore = rd_int(r);
	rd_key(r, "bestTime");
	s->bestTime = rd_float(r);
}

/* -[Level initWithCoder:] */
static void read_level(reader *r, wy_level *l, long index)
{
	memset(l, 0, sizeof *l);
	rd_obj(r, "Level", 9);
	rd_key(r, "num");
	l->num = rd_int(r);
	/* The game numbers its levels once and never renumbers them. */
	if (l->num != index + 1) r->ok = false;
	rd_key(r, "collectiblesCaptured");
	if (!r->ok) return;
	/* the array's own line carries its key count, which is one more than its length */
	long keys = rd_number(r, "obj NSMutableArray");
	long capacity = (long)(sizeof l->captured / sizeof l->captured[0]);
	if (!r->ok || keys < 1 || keys - 1 > capacity) { r->ok = false; return; }
	rd_key(r, "NS.count");
	long count = rd_number(r, "int");
	if (count != keys - 1) { r->ok = false; return; }
	for (long i = 0; i < count && r->ok; i++) {
		rd_keyi(r, "NS.object.", i);
		l->captured[i] = (int)rd_nsnumber(r);
	}
	l->ncaptured = (int)count;
	rd_key(r, "checkpointIndex");
	l->checkpointIndex = rd_int(r);
	rd_key(r, "bubblesUsed");
	l->bubblesUsed = rd_int(r);
	rd_key(r, "totalTime");
	l->totalTime = rd_float(r);
	rd_key(r, "levelImageRotation");
	l->levelImageRotation = rd_float(r);
	rd_key(r, "totalCollectibles");
	l->totalCollectibles = rd_int(r);
	rd_key(r, "gameMode");
	l->gameMode = rd_int(r);
	rd_key(r, "scores");
	rd_obj(r, "NSMutableDictionary", 7);
	rd_key(r, "NS.count");
	rd_expect(r, "int 3");
	for (int m = 0; m < 3 && r->ok; m++) {
		char t[16];
		rd_keyi(r, "NS.key.", m);
		rd_expect(r, "str 1");
		snprintf(t, sizeof t, "%d", m);
		rd_expect(r, t);
		rd_keyi(r, "NS.object.", m);
		read_score(r, &l->scores[m]);
	}
}

/* -[GameState initWithCoder:].  Returns false, leaving *gs in an unspecified
 * state, unless the bytes are a save as the game writes it. */
bool wy_gamestate_load(wy_gamestate *gs, const void *data, size_t size)
{
	reader r = { data, (const char *)data + size, data != NULL && size > 0 };
	memset(gs, 0, sizeof *gs);
	rd_obj(&r, "GameState", 5);
	rd_key(&r, "levelsAchieved");
	gs->levelsAchieved = rd_int(&r);
	rd_key(&r, "hasExtraBounce");
	gs->hasExtraBounce = rd_bool(&r);
	rd_key(&r, "levels");
	rd_obj(&r, "NSMutableArray", WY_MAX_NUM_LEVELS + 1);
	rd_key(&r, "NS.count");
	rd_expect(&r, "int 101");
	for (long i = 0; i < WY_MAX_NUM_LEVELS && r.ok; i++) {
		rd_keyi(&r, "NS.object.", i);
		read_level(&r, &gs->levels[i], i);
	}
	rd_key(&r, "transparentGameTitleCharacters");
	rd_obj(&r, "NSMutableArray", 10 + 1);
	rd_key(&r, "NS.count");
	rd_expect(&r, "int 10");
	for (long i = 0; i < 10 && r.ok; i++) {
		rd_keyi(&r, "NS.object.", i);
		/* NSNull, or the number 1 the menu puts there */
		const char *line;
		size_t len;
		const char *save = r.p;
		if (!rd_line(&r, &line, &len)) break;
		if (len == 4 && !memcmp(line, "null", 4)) {
			gs->titleTransparent[i] = false;
		} else {
			r.p = save;
			if (rd_nsnumber(&r) != 1) r.ok = false;
			gs->titleTransparent[i] = true;
		}
	}
	rd_key(&r, "transparentCredits");
	gs->transparentCredits = rd_bool(&r);
	if (r.p != r.end) r.ok = false;       /* nothing may follow */
	return r.ok;
}
