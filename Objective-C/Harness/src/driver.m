/*
 * Reference harness driver.
 *
 * Boots the original application delegate, feeds it a scripted sequence of
 * vsyncs and touches, and writes a trace: every input, every sound request
 * and the complete observable game state after every input and every frame
 * (as deltas against the previous record).
 *
 *   gray-whale-objc-headless [options] <scenario> <trace-out>
 *
 *     --resources DIR   the app's images, sounds and levels (default: Assets, which
 *                       is there at the top of the repository)
 *     --documents DIR   where the app keeps its save file (default: a temporary
 *                       directory, removed afterwards).  A save file found there
 *                       is the saved game the app launches with.
 *     --screen WxH      device size in points, portrait (default 320x568)
 *     --quiet           no progress output
 *
 * Scenario files are line oriented ('#' starts a comment):
 *
 *     wait N            let N vsyncs pass
 *     down X Y          finger down at view point (X, Y), origin top-left
 *     move X Y          finger moves
 *     up                finger lifts
 *     cancel            the system cancels the touch
 *     tap X Y [N]       down, N vsyncs (default 3), up
 *     drag X0 Y0 X1 Y1 N   down, N vsyncs moving linearly, up
 *     by NAME           whose finger it is from here on (the game does not care)
 *     player NAME, guard NAME   who plays, and who stands in between (likewise)
 *     wish N ...        what the player wanted there, N vsyncs ago (likewise)
 *     period USEC       host clock advance per vsync (default: 1/60 s as a float)
 *     resign, activate, background, foreground, timechange, memwarn
 *                       what iOS tells the app delegate: it is about to become
 *                       inactive / is active again / has gone to the background /
 *                       is coming back / the clock jumped / memory is short.
 *                       (Not after 'level': that start has no app delegate.)
 *     screen W H        (before anything else) the device's screen in points,
 *                       portrait: 320 568 (the default) or 320 480
 *     level N MODE      (before anything else) skip the menu: start level N directly
 *     save KEY=VALUE...  (before anything else, any number of lines) launch
 *                       with a saved game instead of as a fresh install.  The
 *                       save is the one a fresh install would write, with
 *                       every level picture straight, changed as listed:
 *                         levelsAchieved=N hasExtraBounce=0|1 transparentCredits=0|1
 *                         title=0010000000        (1: that title letter was popped)
 *                         lK.rot=F lK.chk=N lK.bub=N lK.time=F lK.tot=N lK.mode=N
 *                         lK.cap=A,B,C            (collectibles captured)
 *                         lK.sM.bb=N lK.sM.bc=N lK.sM.hs=N lK.sM.bt=F
 *                       (K: level 1..101; M: game mode 0..2).  The file is copied
 *                       into the trace so that a replay can start from it.
 */
#import "cocos2d.h"
#import "AppDelegate.h"
#import "GameState.h"
#import "MainMenu.h"
#import "WhaleyScene.h"
#import "WhaleyHud.h"
#import "SimpleAudioEngine.h"
#include <stdarg.h>
#include <unistd.h>
#include <dlfcn.h>

void _ref_fatal(const char *fmt, ...) __attribute__((noreturn));

/* ======================================================================
 * random() / rand()
 *
 * The game and cocos2d draw from the C library's random() without ever
 * seeding it.  The harness supplies the classic additive-feedback generator
 * (the BSD/glibc TYPE_3 algorithm that iOS's libc uses too) so that it can
 * count the draws; --selftest checks it against the host libc.  rand() is a
 * separate stream on iOS (on glibc the two share their state) and only
 * decides the order in which the tiles of a scene transition disappear.
 * ====================================================================== */

static int32_t rnd_state[31];
static int rnd_f, rnd_r;
static unsigned long rnd_calls;
static int rnd_ready;

static long rnd_next(void)
{
	rnd_state[rnd_f] = (int32_t)((uint32_t)rnd_state[rnd_f] + (uint32_t)rnd_state[rnd_r]);
	long result = (long)(((uint32_t)rnd_state[rnd_f]) >> 1);
	if (++rnd_f >= 31) { rnd_f = 0; ++rnd_r; }
	else if (++rnd_r >= 31) rnd_r = 0;
	return result;
}

static void rnd_seed(unsigned seed)
{
	if (seed == 0) seed = 1;
	rnd_state[0] = (int32_t)seed;
	int32_t word = (int32_t)seed;
	for (int i = 1; i < 31; i++) {
		long hi = word / 127773, lo = word % 127773;
		word = (int32_t)(16807 * lo - 2836 * hi);
		if (word < 0) word += 2147483647;
		rnd_state[i] = word;
	}
	rnd_f = 3;
	rnd_r = 0;
	for (int i = 0; i < 310; i++) rnd_next();
	rnd_ready = 1;
}

long random(void)
{
	if (!rnd_ready) rnd_seed(1);
	rnd_calls++;
	return rnd_next();
}

void srandom(unsigned seed) { rnd_seed(seed); }

/* rand() as in Apple's libc (FreeBSD's): the Park-Miller generator, with a
 * state of its own.  cocos2d reseeds it with 0 before shuffling the tiles
 * of a scene transition. */
static unsigned long rand_state = 1;

int rand(void)
{
	long hi, lo, x;
	if (rand_state == 0) rand_state = 123459876;
	hi = (long)(rand_state / 127773);
	lo = (long)(rand_state % 127773);
	x = 16807 * lo - 2836 * hi;
	if (x < 0) x += 0x7fffffff;
	rand_state = (unsigned long)x;
	return (int)(x % ((unsigned long)0x7fffffff + 1));
}

void srand(unsigned seed) { rand_state = seed; }

static int selftest(void)
{
	long (*libc_random)(void) = (long (*)(void))dlsym(RTLD_NEXT, "random");
	if (!libc_random) { fprintf(stderr, "selftest: cannot find libc random()\n"); return 1; }
	rnd_seed(1);
	for (int i = 0; i < 100000; i++) {
		long a = rnd_next(), b = libc_random();
		if (a != b) { fprintf(stderr, "selftest: random() differs from libc at draw %d (%ld vs %ld)\n", i, a, b); return 1; }
	}
	printf("selftest: random() matches the host libc for 100000 draws (first is 1804289383)\n");
	return 0;
}

/* ======================================================================
 * trace output
 * ====================================================================== */

static FILE *trace;

typedef struct { char *key; char *val; } kv;
static kv *cur, *prev;
static size_t ncur, capcur, nprev, capprev;

static char **events;
static size_t nevents, capevents;

void ref_event(const char *fmt, ...)
{
	char buf[512];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(buf, sizeof buf, fmt, ap);
	va_end(ap);
	if (nevents == capevents) {
		capevents = capevents ? capevents * 2 : 64;
		events = realloc(events, capevents * sizeof *events);
	}
	events[nevents++] = strdup(buf);
}

static void flush_events(void)
{
	for (size_t i = 0; i < nevents; i++) {
		fprintf(trace, "O %s\n", events[i]);
		free(events[i]);
	}
	nevents = 0;
}

static char prefix[64];

static void put(const char *key, const char *fmt, ...)
{
	char v[512], k[160];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(v, sizeof v, fmt, ap);
	va_end(ap);
	snprintf(k, sizeof k, "%s%s", prefix, key);
	if (ncur == capcur) {
		capcur = capcur ? capcur * 2 : 1024;
		cur = realloc(cur, capcur * sizeof *cur);
	}
	cur[ncur].key = strdup(k);
	cur[ncur].val = strdup(v);
	ncur++;
}

#define PI(key, v)  put(key, "%ld", (long)(v))
#define PD(key, v)  put(key, "%.17g", (double)(v))
#define PF(key, v)  put(key, "%.9g", (double)(float)(v))
#define PB(key, v)  put(key, "%d", (v) ? 1 : 0)
#define PS(key, v)  put(key, "%s", (v))
#define PC(key, c)  put(key, "%d,%d,%d", (int)(c).r, (int)(c).g, (int)(c).b)

static int kv_cmp(const void *a, const void *b) { return strcmp(((const kv *)a)->key, ((const kv *)b)->key); }

/* Write what changed since the previous record, then make this the previous record. */
static void emit_state(void)
{
	qsort(cur, ncur, sizeof *cur, kv_cmp);
	for (size_t i = 1; i < ncur; i++)
		if (!strcmp(cur[i].key, cur[i - 1].key)) _ref_fatal("duplicate state key %s", cur[i].key);
	size_t i = 0, j = 0;
	while (i < ncur || j < nprev) {
		int c = i >= ncur ? 1 : j >= nprev ? -1 : strcmp(cur[i].key, prev[j].key);
		if (c < 0) { fprintf(trace, "S %s=%s\n", cur[i].key, cur[i].val); i++; }
		else if (c > 0) { fprintf(trace, "S -%s\n", prev[j].key); j++; }
		else {
			if (strcmp(cur[i].val, prev[j].val)) fprintf(trace, "S %s=%s\n", cur[i].key, cur[i].val);
			i++; j++;
		}
	}
	for (j = 0; j < nprev; j++) { free(prev[j].key); free(prev[j].val); }
	kv *t = prev; size_t tc = capprev;
	prev = cur; nprev = ncur; capprev = capcur;
	cur = t; ncur = 0; capcur = tc;
}

/* ======================================================================
 * state dump
 * ====================================================================== */

static void *ivar_ptr(id obj, const char *name)
{
	Ivar iv = class_getInstanceVariable(object_getClass(obj), name);
	if (!iv) _ref_fatal("no instance variable %s in %s", name, class_getName(object_getClass(obj)));
	return (char *)obj + ivar_getOffset(iv);
}
#define IVAR(obj, type, name) (*(type *)ivar_ptr((obj), (name)))

/* Scenes are numbered in the order the dump first meets them. */
#define MAX_SCENES 4096
static id scene_objs[MAX_SCENES];
static int nscenes;

static int scene_id(id scene)
{
	for (int i = 0; i < nscenes; i++)
		if (scene_objs[i] == scene) return i;
	if (nscenes == MAX_SCENES) _ref_fatal("too many scenes");
	scene_objs[nscenes] = scene;
	return nscenes++;
}

static const char *frame_key(CCSprite *s)
{
	static char buf[64];
	CGRect r = [s textureRect];
	snprintf(buf, sizeof buf, "%g,%g,%g,%g", r.origin.x, r.origin.y, r.size.width, r.size.height);
	return buf;
}

static void dump_node(const char *name, CCNode *n)
{
	char k[96];
	snprintf(k, sizeof k, "%s.x", name); PD(k, n.position.x);
	snprintf(k, sizeof k, "%s.y", name); PD(k, n.position.y);
	snprintf(k, sizeof k, "%s.v", name); PB(k, n.visible);
}

static void dump_label(const char *name, CCLabelBMFont *l)
{
	char k[96];
	if (!l) return;
	dump_node(name, l);
	snprintf(k, sizeof k, "%s.s", name); PS(k, [[l string] UTF8String]);
	snprintf(k, sizeof k, "%s.w", name); PD(k, l.contentSize.width);
	snprintf(k, sizeof k, "%s.h", name); PD(k, l.contentSize.height);
	snprintf(k, sizeof k, "%s.ax", name); PD(k, l.anchorPoint.x);
	snprintf(k, sizeof k, "%s.ay", name); PD(k, l.anchorPoint.y);
}

static void dump_game_state(void)
{
	GameState *gs = [GameState gameState];
	strcpy(prefix, "gs.");
	PI("levelsAchieved", gs.levelsAchieved);
	PB("hasExtraBounce", gs.hasExtraBounce);
	PB("transparentCredits", gs.transparentCredits);
	char title[64];
	NSUInteger nt = [gs.transparentGameTitleCharacters count];
	for (NSUInteger i = 0; i < nt && i < sizeof title - 1; i++)
		title[i] = [[gs.transparentGameTitleCharacters objectAtIndex:i] isKindOfClass:[NSNull class]] ? '0' : '1';
	title[nt] = 0;
	PS("title", title);
	PI("levels", [gs.levels count]);
	for (NSInteger i = 0; i < NumLevels; i++) {
		Level *l = [gs.levels objectAtIndex:i];
		snprintf(prefix, sizeof prefix, "gs.l%ld.", (long)(i + 1));
		PI("num", l.num);
		PI("chk", l.checkpointIndex);
		PI("bub", l.bubblesUsed);
		PD("time", l.totalTime);
		PI("tot", l.totalCollectibles);
		PD("rot", l.levelImageRotation);
		PI("mode", l.gameMode);
		char cap[1024] = "";
		size_t o = 0;
		for (NSNumber *n in l.collectiblesCaptured) o += (size_t)snprintf(cap + o, sizeof cap - o, "%s%d", o ? "," : "", [n intValue]);
		PS("cap", cap);
		for (int m = 0; m < 3; m++) {
			Score *s = [l.scores objectForKey:[NSString stringWithFormat:@"%d", m]];
			char k[32];
			snprintf(k, sizeof k, "s%d.bb", m); PI(k, s.bestBubblesUsed);
			snprintf(k, sizeof k, "s%d.bc", m); PI(k, s.bestCollectiblesCaptured);
			snprintf(k, sizeof k, "s%d.bt", m); PD(k, s.bestTime);
			snprintf(k, sizeof k, "s%d.hs", m); PI(k, s.highScore);
		}
	}
	/* The other 95 Level objects never change after creation; fold their
	 * (random) rotations into one number. */
	double sum = 0;
	for (NSUInteger i = NumLevels; i < [gs.levels count]; i++)
		sum = sum * 7 + ((Level *)[gs.levels objectAtIndex:i]).levelImageRotation;
	strcpy(prefix, "gs.");
	PD("restrot", sum);
}

/* FNV-1a over the bits of a number, least significant byte first; every
 * NaN counts as the same one */
static uint64_t fold_bits(uint64_t h, uint64_t bits, int nbytes)
{
	for (int i = 0; i < nbytes; i++) {
		h ^= (bits >> (8 * i)) & 0xff;
		h *= 1099511628211ULL;
	}
	return h;
}

static uint64_t fold_d(uint64_t h, double v)
{
	uint64_t b;
	if (v != v) return fold_bits(h, 0x7ff8000000000000ULL, 8);
	memcpy(&b, &v, 8);
	return fold_bits(h, b, 8);
}

static uint64_t fold_f(uint64_t h, float v)
{
	uint32_t b;
	if (v != v) return fold_bits(h, 0x7fc00000u, 4);
	memcpy(&b, &v, 4);
	return fold_bits(h, b, 4);
}

static void dump_menu(MainMenu *m)
{
	PS("kind", "menu");
	PB("running", m.isRunning);
	PB("touch", m.isTouchEnabled);
	PD("x", m.position.x);
	PD("y", m.position.y);
	PB("won", m.wonGame);
	PB("zoom", m.zoomLevelImage);
	PI("cur", m.currentTouchedLevelIndex);
	PB("zs", m.zoomIsScheduled);
	PB("ztouch", m.zoomTouch != nil);
	CCLabelBMFont *label = m.label1;
	dump_label("title", label);
	PI("title.op", label.opacity);
	NSUInteger nc = [label.children count];
	PI("title.n", nc);
	for (NSUInteger i = 0; i < nc; i++) {
		CCSprite *ch = (CCSprite *)[label getChildByTag:(NSInteger)i];
		char k[48];
		if (!ch) continue;
		snprintf(k, sizeof k, "t%lu.x", i); PD(k, ch.position.x);
		snprintf(k, sizeof k, "t%lu.y", i); PD(k, ch.position.y);
		snprintf(k, sizeof k, "t%lu.w", i); PD(k, ch.contentSize.width);
		snprintf(k, sizeof k, "t%lu.h", i); PD(k, ch.contentSize.height);
		snprintf(k, sizeof k, "t%lu.op", i); PI(k, ch.opacity);
		snprintf(k, sizeof k, "t%lu.v", i); PB(k, ch.visible);
		snprintf(k, sizeof k, "t%lu.fr", i); PS(k, frame_key(ch));
	}
	for (NSInteger i = 1; i <= NumLevels; i++) {
		CCNode *img = [m.levelImages objectForKey:[NSString stringWithFormat:@"%ld", (long)i]];
		char k[48];
		if (!img) continue;
		snprintf(k, sizeof k, "i%ld.x", (long)i); PD(k, img.position.x);
		snprintf(k, sizeof k, "i%ld.y", (long)i); PD(k, img.position.y);
		snprintf(k, sizeof k, "i%ld.w", (long)i); PD(k, img.contentSize.width);
		snprintf(k, sizeof k, "i%ld.h", (long)i); PD(k, img.contentSize.height);
		snprintf(k, sizeof k, "i%ld.sx", (long)i); PF(k, img.scaleX);
		snprintf(k, sizeof k, "i%ld.sy", (long)i); PF(k, img.scaleY);
		snprintf(k, sizeof k, "i%ld.rot", (long)i); PF(k, img.rotation);
		snprintf(k, sizeof k, "i%ld.kids", (long)i); PI(k, [img.children count]);
		CCNode *ov = [img getChildByTag:HighlightOverlayTag];
		snprintf(k, sizeof k, "i%ld.ov", (long)i); PB(k, ov.visible);
	}
	PB("xb.v", m.extraBounceBubble.visible);
	PD("xb.x", m.extraBounceBubble.position.x);
	PD("xb.y", m.extraBounceBubble.position.y);
	PB("bubble", m.bubble != nil);
	if (m.bubble) { PD("bubble.x", m.bubble.position.x); PD("bubble.y", m.bubble.position.y); }
	CCSprite *z = m.zoomedLevelImage;
	PB("z", z != nil);
	if (z) {
		PB("z.in", z.parent != nil);
		PI("z.op", z.opacity);
		PD("z.w", z.contentSize.width);
		PD("z.h", z.contentSize.height);
	}
	/* dust emitters, in child order */
	int np = 0;
	CCNode *child;
	CCARRAY_FOREACH(m.children, child) {
		if ([child isKindOfClass:[CCParticleSystem class]]) {
			CCParticleSystem *ps = (CCParticleSystem *)child;
			char k[48];
			snprintf(k, sizeof k, "ps%d.x", np); PD(k, ps.position.x);
			snprintf(k, sizeof k, "ps%d.y", np); PD(k, ps.position.y);
			snprintf(k, sizeof k, "ps%d.n", np); PI(k, ps.particleCount);
			snprintf(k, sizeof k, "ps%d.active", np); PB(k, ps.active);
			snprintf(k, sizeof k, "ps%d.el", np); PF(k, IVAR(ps, float, "_elapsed"));
			snprintf(k, sizeof k, "ps%d.ec", np); PF(k, IVAR(ps, float, "_emitCounter"));
			/* every live particle, bit for bit, folded into one number; and
			 * three plain sums that say roughly where a difference lies */
			tCCParticle *pp = IVAR(ps, tCCParticle *, "_particles");
			NSUInteger count = ps.particleCount;
			uint64_t h = 14695981039346656037ULL;
			double sx = 0, sy = 0, st = 0;
			for (NSUInteger i = 0; i < count; i++) {
				const tCCParticle *q = &pp[i];
				h = fold_d(h, q->pos.x); h = fold_d(h, q->pos.y);
				h = fold_d(h, q->startPos.x); h = fold_d(h, q->startPos.y);
				h = fold_f(h, q->color.r); h = fold_f(h, q->color.g); h = fold_f(h, q->color.b); h = fold_f(h, q->color.a);
				h = fold_f(h, q->deltaColor.r); h = fold_f(h, q->deltaColor.g); h = fold_f(h, q->deltaColor.b); h = fold_f(h, q->deltaColor.a);
				h = fold_f(h, q->size); h = fold_f(h, q->deltaSize);
				h = fold_f(h, q->rotation); h = fold_f(h, q->deltaRotation);
				h = fold_d(h, q->timeToLive);
				h = fold_d(h, q->mode.A.dir.x); h = fold_d(h, q->mode.A.dir.y);
				h = fold_f(h, q->mode.A.radialAccel); h = fold_f(h, q->mode.A.tangentialAccel);
				sx += q->pos.x; sy += q->pos.y; st += q->timeToLive;
			}
			snprintf(k, sizeof k, "ps%d.h", np); put(k, "%016llx", (unsigned long long)h);
			snprintf(k, sizeof k, "ps%d.sum", np); put(k, "%.17g,%.17g,%.17g", sx, sy, st);
			np++;
		}
	}
	PI("ps.n", np);
	PI("kids", [m.children count]);

	/* the children in the order they are held (and, once sorted, drawn):
	 * G background, T title, I<n> level picture, X and U the two bubbles,
	 * Z a zoomed level picture, P dust, - nil (a background image that is
	 * not in the bundle still takes its place in the array, as nil) */
	char order[512] = "";
	size_t o = 0;
	CCARRAY_FOREACH(m.children, child) {
		const char *what = "?";
		char tmp[16];
		if (!child) what = "-";
		else if (child == m.label1) what = "T";
		else if (child == m.extraBounceBubble) what = "X";
		else if (child == m.bubble) what = "U";
		else if ([child isKindOfClass:[CCParticleSystem class]]) what = "P";
		else if ([child isKindOfClass:[CCSprite class]]) what = CGPointEqualToPoint(child.anchorPoint, CGPointZero) ? "G" : "Z";
		else {
			for (NSInteger i = 1; i <= NumLevels; i++)
				if ([m.levelImages objectForKey:[NSString stringWithFormat:@"%ld", (long)i]] == child) {
					snprintf(tmp, sizeof tmp, "I%ld", (long)i);
					what = tmp;
				}
		}
		if (o < sizeof order - 8) o += (size_t)snprintf(order + o, sizeof order - o, "%s%s", o ? " " : "", what);
	}
	PS("order", order);
}

static void dump_whaley(Whaley *g)
{
	PS("kind", "game");
	PI("level", g.level.num);
	PB("running", g.isRunning);
	PB("touch", g.isTouchEnabled);
	PD("x", g.position.x);
	PD("y", g.position.y);
	PB("paused", g.isPaused);
	PI("phase", IVAR(g, NSInteger, "_phase"));
	PI("nb", IVAR(g, NSInteger, "_numBubbles"));
	PD("cf", IVAR(g, CGFloat, "_ceilingFactor"));
	PB("water", IVAR(g, BOOL, "_waterLevel"));
	PB("ts", IVAR(g, BOOL, "_touchSustained"));
	PB("inf", IVAR(g, BOOL, "_hasInfiniteBubbles"));
	PI("db", IVAR(g, NSInteger, "_defaultBounces"));
	PB("amb", IVAR(g, BOOL, "_allowMiddleBounce"));
	PD("cl.x", IVAR(g, CGPoint, "_currentLocation").x);
	PD("cl.y", IVAR(g, CGPoint, "_currentLocation").y);
	PD("map.w", g.tileMap.mapSize.width);
	PD("map.h", g.tileMap.mapSize.height);
	PI("kids", [g.children count]);

	Player *p = g.player;
	PD("p.x", p.position.x);
	PD("p.y", p.position.y);
	PD("p.w", p.scaledWidth);
	PD("p.h", p.scaledHeight);
	PI("p.am", p.airMode);
	PB("p.dead", p.isDead);
	PB("p.won", p.hasWon);
	PB("p.lat", p.isMovingLaterally);
	PI("p.jd", p.jumpDiff);
	PI("p.ya", p.yAdd);
	PI("p.xa", p.xAdd);
	PD("p.gy", p.groundYpos);
	PD("p.dx", p.desiredPos.x);
	PD("p.dy", p.desiredPos.y);
	PB("p.fx", p.flipX);
	PB("p.fy", p.flipY);
	PC("p.col", p.color);
	PS("p.fr", frame_key(p));

	NSUInteger i = 0;
	PI("b.n", [g.projectiles count]);
	for (Projectile *b in g.projectiles) {
		char k[48];
		snprintf(k, sizeof k, "b%lu.x", i); PD(k, b.position.x);
		snprintf(k, sizeof k, "b%lu.y", i); PD(k, b.position.y);
		snprintf(k, sizeof k, "b%lu.sx", i); PF(k, b.scaleX);
		snprintf(k, sizeof k, "b%lu.sy", i); PF(k, b.scaleY);
		snprintf(k, sizeof k, "b%lu.fz", i); PB(k, b.isFrozen);
		snprintf(k, sizeof k, "b%lu.mv", i); PB(k, b.isBeingMoved);
		snprintf(k, sizeof k, "b%lu.bl", i); PI(k, b.bouncesLeft);
		snprintf(k, sizeof k, "b%lu.rx", i); PD(k, b.relativeOffset.x);
		snprintf(k, sizeof k, "b%lu.ry", i); PD(k, b.relativeOffset.y);
		snprintf(k, sizeof k, "b%lu.col", i); PC(k, b.color);
		snprintf(k, sizeof k, "b%lu.in", i); PB(k, b.parent != nil);
		i++;
	}

	i = 0;
	PI("h.n", [g.hazards count]);
	for (Hazard *h in g.hazards) {
		char k[48];
		snprintf(k, sizeof k, "h%lu.x", i); PD(k, h.position.x);
		snprintf(k, sizeof k, "h%lu.y", i); PD(k, h.position.y);
		snprintf(k, sizeof k, "h%lu.ph", i); PI(k, h.phase);
		snprintf(k, sizeof k, "h%lu.act", i); PB(k, h.isActive);
		snprintf(k, sizeof k, "h%lu.op", i); PI(k, h.opacity);
		snprintf(k, sizeof k, "h%lu.col", i); PC(k, h.color);
		snprintf(k, sizeof k, "h%lu.rot", i); PF(k, h.rotation);
		i++;
	}

	i = 0;
	PI("c.n", [g.collectibles count]);
	for (Collectible *c in g.collectibles) {
		char k[48];
		snprintf(k, sizeof k, "c%lu.tag", i); PI(k, c.tag);
		snprintf(k, sizeof k, "c%lu.x", i); PD(k, c.position.x);
		snprintf(k, sizeof k, "c%lu.y", i); PD(k, c.position.y);
		snprintf(k, sizeof k, "c%lu.fr", i); PS(k, frame_key(c));
		i++;
	}

	PD("goal.x", g.goal.position.x);
	PD("goal.y", g.goal.position.y);
	PB("goal.in", g.goal.parent != nil);
	PB("sp.v", g.spoutSpriteSheet.visible);
	PD("sp.x", g.spout.position.x);
	PD("sp.y", g.spout.position.y);
	PS("sp.fr", frame_key(g.spout));

	WhaleyHud *hud = g.hud;
	PB("hud", hud != nil);
	if (hud) {
		PB("hud.touch", hud.isTouchEnabled);
		PB("hud.running", hud.isRunning);
		PD("hud.x", hud.position.x);
		PD("hud.y", hud.position.y);
		PD("hud.w", hud.contentSize.width);
		PD("hud.h", hud.contentSize.height);
		dump_label("hud.name", hud.label1);
		dump_label("hud.score", hud.scoreLabel);
		dump_label("hud.resume", hud.resumeLabel);
		dump_label("hud.quit", hud.quitLabel);
		dump_label("hud.warn", hud.warningLabel);
		dump_node("hud.coin", hud.collectibleIcon);
		PS("hud.coin.fr", frame_key(hud.collectibleIcon));
		dump_node("hud.pq", hud.playerQuitIcon);
		PS("hud.pq.fr", frame_key(hud.playerQuitIcon));
		dump_node("hud.pr", hud.playerResumeIcon);
		PS("hud.pr.fr", frame_key(hud.playerResumeIcon));
	}

	WhaleyWinScreen *win = g.winScreen;
	PB("win", win != nil);
	if (win) {
		PB("win.v", win.visible);
		PB("win.touch", win.isTouchEnabled);
		PB("win.running", win.isRunning);
		dump_label("win.l1", win.label1);
		dump_label("win.l2", win.label2);
		static const char *names[] = { "_label3", "_label4", "_label5", "_label6", "_label7", "_label8", "_label9" };
		PI("win.kids", [win.children count]);
		if ([win.children count] > 2) {
			for (int k = 0; k < 7; k++) {
				char nm[16];
				snprintf(nm, sizeof nm, "win.l%d", k + 3);
				dump_label(nm, IVAR(win, CCLabelBMFont *, names[k]));
			}
		}
	}
}

/* Which scenes take part: a transition is written as (out>in). */
static void number_scenes(id scene)
{
	if (!scene) return;
	if ([scene isKindOfClass:[CCTransitionScene class]]) {
		number_scenes(IVAR(scene, CCScene *, "_outScene"));
		number_scenes(IVAR(scene, CCScene *, "_inScene"));
	} else {
		scene_id(scene);
	}
}

static void describe(id scene, char *out, size_t size)
{
	size_t n = strlen(out);
	if (n + 1 >= size) return;
	if (!scene) {
		snprintf(out + n, size - n, "nil");
	} else if ([scene isKindOfClass:[CCTransitionScene class]]) {
		snprintf(out + n, size - n, "(");
		describe(IVAR(scene, CCScene *, "_outScene"), out, size);
		n = strlen(out);
		snprintf(out + n, size - n, ">");
		describe(IVAR(scene, CCScene *, "_inScene"), out, size);
		n = strlen(out);
		snprintf(out + n, size - n, ")");
	} else {
		snprintf(out + n, size - n, "s%d", scene_id(scene));
	}
}

static void dump_scene(id scene)
{
	if (!scene) return;
	if ([scene isKindOfClass:[CCTransitionScene class]]) {
		dump_scene(IVAR(scene, CCScene *, "_outScene"));
		dump_scene(IVAR(scene, CCScene *, "_inScene"));
		return;
	}
	snprintf(prefix, sizeof prefix, "s%d.", scene_id(scene));
	{
		/* which tiles of the scene-change grid still show: tile (col, row) at [col * rows + row] */
		CCGridBase *grid = [(CCNode *)scene grid];
		if (grid && grid.active && [grid isKindOfClass:[CCTiledGrid3D class]]) {
			char tiles[160];
			CGSize gs = grid.gridSize;
			int cols = (int)gs.width, rows = (int)gs.height, count = cols * rows;
			if (count > (int)sizeof tiles - 1) _ref_fatal("grid too large to dump");
			for (int col = 0; col < cols; col++) {
				for (int row = 0; row < rows; row++) {
					ccQuad3 q = [(CCTiledGrid3D *)grid tile:ccp(col, row)];
					const float *f = (const float *)&q;
					int on = 0;
					for (int k = 0; k < 12; k++) if (f[k] != 0) on = 1;
					tiles[col * rows + row] = on ? '1' : '0';
				}
			}
			tiles[count] = 0;
			PS("grid", tiles);
		}
	}
	if ([scene isKindOfClass:[MainMenu class]]) {
		dump_menu(scene);
		return;
	}
	CCNode *child;
	Whaley *game = nil;
	CCARRAY_FOREACH([(CCNode *)scene children], child)
		if ([child isKindOfClass:[Whaley class]]) game = (Whaley *)child;
	PI("scene.kids", [[(CCNode *)scene children] count]);
	PB("scene.v", [(CCNode *)scene visible]);
	if (game) dump_whaley(game);
	else PS("kind", "other");
}

static const char *handler_name(id delegate)
{
	static char buf[64];
	CCNode *n = delegate;
	/* find the scene the delegate belongs to */
	CCNode *top = n;
	while (top.parent) top = top.parent;
	int sid = -1;
	for (int i = 0; i < nscenes; i++)
		if (scene_objs[i] == top) sid = i;
	const char *what = [delegate isKindOfClass:[MainMenu class]] ? "menu" :
	                   [delegate isKindOfClass:[Whaley class]] ? "game" :
	                   [delegate isKindOfClass:[WhaleyHud class]] ? "hud" :
	                   [delegate isKindOfClass:[WhaleyWinScreen class]] ? "win" : "?";
	if (sid >= 0) snprintf(buf, sizeof buf, "s%d.%s", sid, what);
	else snprintf(buf, sizeof buf, "detached.%s", what);
	return buf;
}

static void dump_all_in_pool(void);

static void dump_all(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	dump_all_in_pool();
	[pool release];
}

static void dump_all_in_pool(void)
{
	CCDirector *director = [CCDirector sharedDirector];
	id running = [director runningScene];

	/* number the scenes first, in a fixed order */
	number_scenes(running);

	prefix[0] = 0;
	PB("dir.paused", [director isPaused]);
	PI("rng.n", rnd_calls);
	if (running) {
		char desc[256] = "";
		describe(running, desc, sizeof desc);
		PS("scene", desc);
		dump_scene(running);
	} else {
		PS("scene", "none");
	}

	/* touch routing: who would be offered a new touch, in order */
	prefix[0] = 0;
	CCTouchDispatcher *td = [director touchDispatcher];
	PB("td.on", [td dispatchEvents]);
	NSMutableArray *handlers = IVAR(td, NSMutableArray *, "targetedHandlers");
	char list[512] = "";
	size_t o = 0;
	for (CCTouchHandler *h in handlers)
		o += (size_t)snprintf(list + o, sizeof list - o, "%s%s", o ? " " : "", handler_name([h delegate]));
	PS("td.h", list);

	dump_game_state();
	emit_state();
}

/* ======================================================================
 * a saved game to launch with (the scenario's "save" lines)
 *
 * Written in the form the archiver stand-in (shim/ref_misc.m) gives a
 * GameState; after the original has loaded it, the harness archives the
 * loaded object again and insists on getting the same bytes back, so what
 * goes into the trace is exactly a file the original could have written.
 * ====================================================================== */

typedef struct { long bb, bc, hs; float bt; } sv_score;
typedef struct {
	long num, chk, bub, tot, mode;
	float time, rot;
	int ncap;
	int cap[512];
	sv_score s[3];
} sv_level;

static struct {
	int used;
	long levelsAchieved;
	int hasExtraBounce, transparentCredits;
	char title[16];
	sv_level l[101];
} sv;

static char *sv_bytes;
static size_t sv_length;
static int sv_present;                  /* the app finds a save file at launch */

static void sv_defaults(void)
{
	memset(&sv, 0, sizeof sv);
	sv.levelsAchieved = 1;
	sv.hasExtraBounce = 1;
	strcpy(sv.title, "0000000000");
	for (int i = 0; i < 101; i++) {
		sv_level *l = &sv.l[i];
		l->num = i + 1;
		l->chk = -1;
		for (int m = 0; m < 3; m++) {
			l->s[m].bb = INT_MAX;
			l->s[m].bt = (float)CGFLOAT_MAX;      /* what -[Score encodeWithCoder:] stores for a best time never set */
		}
	}
}

static void sv_set(const char *scenario, int lineno, const char *key, const char *val)
{
	int k = 0, m = 0;
	char field[32] = "";
	if (!strcmp(key, "levelsAchieved")) sv.levelsAchieved = atol(val);
	else if (!strcmp(key, "hasExtraBounce")) sv.hasExtraBounce = atoi(val) != 0;
	else if (!strcmp(key, "transparentCredits")) sv.transparentCredits = atoi(val) != 0;
	else if (!strcmp(key, "title")) {
		if (strlen(val) != 10 || strspn(val, "01") != 10) _ref_fatal("%s:%d: title wants ten 0s and 1s", scenario, lineno);
		strcpy(sv.title, val);
	}
	else if (sscanf(key, "l%d.s%d.%31s", &k, &m, field) == 3 && k >= 1 && k <= 101 && m >= 0 && m <= 2) {
		sv_score *sc = &sv.l[k - 1].s[m];
		if (!strcmp(field, "bb")) sc->bb = atol(val);
		else if (!strcmp(field, "bc")) sc->bc = atol(val);
		else if (!strcmp(field, "hs")) sc->hs = atol(val);
		else if (!strcmp(field, "bt")) sc->bt = strtof(val, NULL);
		else _ref_fatal("%s:%d: unknown save key %s", scenario, lineno, key);
	}
	else if (sscanf(key, "l%d.%31s", &k, field) == 2 && k >= 1 && k <= 101) {
		sv_level *l = &sv.l[k - 1];
		if (!strcmp(field, "rot")) l->rot = strtof(val, NULL);
		else if (!strcmp(field, "time")) l->time = strtof(val, NULL);
		else if (!strcmp(field, "chk")) l->chk = atol(val);
		else if (!strcmp(field, "bub")) l->bub = atol(val);
		else if (!strcmp(field, "tot")) l->tot = atol(val);
		else if (!strcmp(field, "mode")) l->mode = atol(val);
		else if (!strcmp(field, "cap")) {
			l->ncap = 0;
			for (const char *q = val; *q;) {
				if (l->ncap == 512) _ref_fatal("%s:%d: too many captured collectibles", scenario, lineno);
				l->cap[l->ncap++] = (int)strtol(q, (char **)&q, 10);
				if (*q == ',') q++;
				else if (*q) _ref_fatal("%s:%d: bad list in %s", scenario, lineno, key);
			}
		}
		else _ref_fatal("%s:%d: unknown save key %s", scenario, lineno, key);
	}
	else _ref_fatal("%s:%d: unknown save key %s", scenario, lineno, key);
}

static void sv_parse(const char *scenario, int lineno, char *rest)
{
	if (!sv.used) { sv_defaults(); sv.used = 1; }
	for (char *tok = strtok(rest, " \t\r\n"); tok; tok = strtok(NULL, " \t\r\n")) {
		char *eq = strchr(tok, '=');
		if (!eq) _ref_fatal("%s:%d: 'save' wants KEY=VALUE, got '%s'", scenario, lineno, tok);
		*eq = 0;
		sv_set(scenario, lineno, tok, eq + 1);
	}
}

static void sv_float(FILE *f, float v)
{
	uint32_t b;
	memcpy(&b, &v, 4);
	fprintf(f, "float %08x\n", b);
}

static void sv_write(FILE *f)
{
	fprintf(f, "obj GameState 5\n");
	fprintf(f, "key levelsAchieved\nint %ld\n", sv.levelsAchieved);
	fprintf(f, "key hasExtraBounce\nbool %d\n", sv.hasExtraBounce);
	fprintf(f, "key levels\nobj NSMutableArray 102\nkey NS.count\nint 101\n");
	for (int i = 0; i < 101; i++) {
		const sv_level *l = &sv.l[i];
		fprintf(f, "key NS.object.%d\nobj Level 9\n", i);
		fprintf(f, "key num\nint %ld\n", l->num);
		fprintf(f, "key collectiblesCaptured\nobj NSMutableArray %d\nkey NS.count\nint %d\n", l->ncap + 1, l->ncap);
		for (int c = 0; c < l->ncap; c++)
			fprintf(f, "key NS.object.%d\nobj NSNumber 1\nkey v\nint %d\n", c, l->cap[c]);
		fprintf(f, "key checkpointIndex\nint %ld\n", l->chk);
		fprintf(f, "key bubblesUsed\nint %ld\n", l->bub);
		fprintf(f, "key totalTime\n"); sv_float(f, l->time);
		fprintf(f, "key levelImageRotation\n"); sv_float(f, l->rot);
		fprintf(f, "key totalCollectibles\nint %ld\n", l->tot);
		fprintf(f, "key gameMode\nint %ld\n", l->mode);
		fprintf(f, "key scores\nobj NSMutableDictionary 7\nkey NS.count\nint 3\n");
		for (int m = 0; m < 3; m++) {
			const sv_score *sc = &l->s[m];
			fprintf(f, "key NS.key.%d\nstr 1\n%d\n", m, m);
			fprintf(f, "key NS.object.%d\nobj Score 4\n", m);
			fprintf(f, "key bestCollectiblesCaptured\nint %ld\n", sc->bc);
			fprintf(f, "key bestBubblesUsed\nint %ld\n", sc->bb);
			fprintf(f, "key highScore\nint %ld\n", sc->hs);
			fprintf(f, "key bestTime\n"); sv_float(f, sc->bt);
		}
	}
	fprintf(f, "key transparentGameTitleCharacters\nobj NSMutableArray 11\nkey NS.count\nint 10\n");
	for (int i = 0; i < 10; i++) {
		fprintf(f, "key NS.object.%d\n", i);
		if (sv.title[i] == '1') fprintf(f, "obj NSNumber 1\nkey v\nint 1\n");
		else fprintf(f, "null\n");
	}
	fprintf(f, "key transparentCredits\nbool %d\n", sv.transparentCredits);
}

/* Put the scenario's save where the app looks for it; then copy whatever
 * save the app is about to find (the scenario's, or one an earlier run left
 * in a --documents directory) into the trace. */
static void sv_install(void)
{
	const char *path = [[GameState makeSavePath] UTF8String];
	if (sv.used) {
		FILE *f = fopen(path, "wb");
		if (!f) _ref_fatal("cannot write %s", path);
		sv_write(f);
		fclose(f);
	}
	FILE *f = fopen(path, "rb");
	if (!f) return;                       /* a fresh install */
	FILE *mem = open_memstream(&sv_bytes, &sv_length);
	if (!mem) _ref_fatal("open_memstream failed");
	for (int c; (c = fgetc(f)) != EOF;) fputc(c, mem);
	fclose(mem);
	fclose(f);
	sv_present = 1;
	if (sv_length == 0 || sv_bytes[sv_length - 1] != '\n') _ref_fatal("%s is not a save file of the harness", path);
	size_t lines = 0;
	for (size_t i = 0; i < sv_length; i++) lines += sv_bytes[i] == '\n';
	fprintf(trace, "M save %zu\n", lines);
	for (size_t i = 0; i < sv_length;) {
		size_t e = i;
		while (sv_bytes[e] != '\n') e++;
		fprintf(trace, "D %.*s\n", (int)(e - i), sv_bytes + i);
		i = e + 1;
	}
}

/* Once the original has loaded the save: archiving what it loaded must give
 * the file back. */
static void sv_check_loaded(void)
{
	extern char *_ref_archive_bytes(id rootObject, size_t *length);
	if (!sv_present) return;
	size_t length = 0;
	char *bytes = _ref_archive_bytes([GameState gameState], &length);
	if (length != sv_length || memcmp(bytes, sv_bytes, length))
		_ref_fatal("the scenario's save is not what the game would write for the same state");
	free(bytes);
}

/* ======================================================================
 * the pretend device
 * ====================================================================== */

static AppController *app;
static id<UIWindowSceneDelegate> scene_delegate;
static UIScene *scene;
static CCGLView *glview;
static UITouch *touch;
static UIEvent *event;
static long vsyncs;
static double period;          /* seconds per vsync */
static double clock_now;
static NSUInteger frames_seen;
static int quiet;

static double director_dt(void) { return IVAR([CCDirector sharedDirector], ccTime, "_dt"); }

/* Emit a frame record if the director drew one since the last check. */
static void note_frame(void)
{
	CCDirector *director = [CCDirector sharedDirector];
	NSUInteger total = [director totalFrames];
	flush_events();
	if (total == frames_seen) return;
	if (total != frames_seen + 1) _ref_fatal("more than one frame drawn in one step");
	fprintf(trace, "F %lu %.17g\n", (unsigned long)frames_seen, director_dt());
	frames_seen = total;
	dump_all();
}

static void do_vsync(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	vsyncs++;
	clock_now += period;
	fprintf(trace, "V %ld %.17g\n", vsyncs, clock_now);
	ref_displaylink_vsync(clock_now);
	[pool release];
	note_frame();
}

static void do_touch(char kind, double x, double y)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	if (kind == 'b') {
		if (touch) _ref_fatal("scenario: 'down' while a finger is already down");
		touch = [[UITouch alloc] init];
		touch->_view = glview;
		touch->_location = touch->_previousLocation = CGPointMake(x, y);
	} else {
		if (!touch) _ref_fatal("scenario: touch event with no finger down");
		touch->_previousLocation = touch->_location;
		if (kind == 'm') touch->_location = CGPointMake(x, y);
	}
	fprintf(trace, "I %c %.17g %.17g\n", kind, touch->_location.x, touch->_location.y);
	NSSet *set = [NSSet setWithObject:touch];
	switch (kind) {
	case 'b': touch->_phase = UITouchPhaseBegan; [glview touchesBegan:set withEvent:event]; break;
	case 'm': touch->_phase = UITouchPhaseMoved; [glview touchesMoved:set withEvent:event]; break;
	case 'e': touch->_phase = UITouchPhaseEnded; [glview touchesEnded:set withEvent:event]; break;
	case 'c': touch->_phase = UITouchPhaseCancelled; [glview touchesCancelled:set withEvent:event]; break;
	}
	if (kind == 'e' || kind == 'c') {
		[touch release];
		touch = nil;
	}
	[pool release];
	flush_events();
	dump_all();
}

/* What iOS tells the app about its life: the scene's delegate the first four,
 * the app's the other two. */
static void do_app(const char *scenario, int lineno, const char *what)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	UIApplication *a = [UIApplication sharedApplication];
	if (!app) _ref_fatal("%s:%d: '%s' needs the app's own start (no 'level' line)", scenario, lineno, what);
	fprintf(trace, "A %s\n", what);
	if (!strcmp(what, "resign")) [scene_delegate sceneWillResignActive:scene];
	else if (!strcmp(what, "activate")) [scene_delegate sceneDidBecomeActive:scene];
	else if (!strcmp(what, "background")) [scene_delegate sceneDidEnterBackground:scene];
	else if (!strcmp(what, "foreground")) [scene_delegate sceneWillEnterForeground:scene];
	else if (!strcmp(what, "timechange")) [app applicationSignificantTimeChange:a];
	else [app applicationDidReceiveMemoryWarning:a];
	[pool release];
	if ([[CCDirector sharedDirector] totalFrames] != frames_seen) _ref_fatal("a frame was drawn outside a display refresh");
	flush_events();
	dump_all();
}

/* The game's view is one of its two screens in size, on whatever device, and
 * is shown whole, and as large as it can be, clear of the notch and the home
 * indicator. */
static void check_view(void)
{
	CGSize size = [glview bounds].size, device = ref_device_screen();
	UIEdgeInsets edge = ref_device_insets();
	if (!CGSizeEqualToSize(size, ref_game_screen)) _ref_fatal("the game's view is %g x %g points", size.width, size.height);
	if (!app) return;
	CGFloat w = [glview transform].a * size.width, h = [glview transform].d * size.height, e = 1e-9;
	CGFloat left = [glview center].x - w / 2, top = [glview center].y - h / 2;
	if (left < edge.left - e || left + w > device.width - edge.right + e || top < edge.top - e || top + h > device.height - edge.bottom + e)
		_ref_fatal("the game's view does not fit: %g x %g at (%g, %g)", w, h, left, top);
	if (w < device.width - edge.left - edge.right - e && h < device.height - edge.top - edge.bottom - e)
		_ref_fatal("the game's view could be larger than %g x %g", w, h);
}

static void boot(int level, int mode)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	event = [[UIEvent alloc] init];
	sv_install();
	fprintf(trace, "B\n");
	if (level > 0) {
		/* Direct level start: the same director setup as the app delegate,
		 * with the level scene as the first scene instead of the menu. */
		[GameState loadGameStateFromFile];
		sv_check_loaded();
		CGRect frame = CGRectMake(0, 0, ref_game_screen.width, ref_game_screen.height);
		CCGLView *view = [CCGLView viewWithFrame:frame pixelFormat:kEAGLColorFormatRGBA8 depthFormat:0
		                      preserveBackbuffer:NO sharegroup:nil multiSampling:NO numberOfSamples:0];
		CCDirectorIOS *director = (CCDirectorIOS *)[CCDirector sharedDirector];
		[director setDisplayStats:NO];
		[director setAnimationInterval:1.0 / 60];
		[director setView:view];
		[director setProjection:kCCDirectorProjection2D];
		[CCTexture2D setDefaultAlphaPixelFormat:kCCTexture2DPixelFormat_RGBA8888];
		Level *l = [[GameState gameState].levels objectAtIndex:(NSUInteger)(level - 1)];
		[director runWithScene:[Whaley scene:l withGameMode:mode]];
		[director viewWillAppear:NO];
		[director viewDidAppear:NO];
	} else {
		/* What iOS does at a launch: it asks the app who looks after its
		 * scene, connects the scene, and tells it that it comes to the front. */
		UIApplication *a = [UIApplication sharedApplication];
		app = [[AppController alloc] init];
		[a setDelegate:app];
		UISceneSession *session = [[[UISceneSession alloc] init] autorelease];
		UISceneConnectionOptions *options = [[[UISceneConnectionOptions alloc] init] autorelease];
		UISceneConfiguration *configuration = [app application:a configurationForConnectingSceneSession:session options:options];
		scene_delegate = [[[configuration delegateClass] alloc] init];
		scene = [[UIWindowScene alloc] init];
		[scene_delegate scene:scene willConnectToSession:session options:options];
		sv_check_loaded();       /* nothing in the launch changes the game state */
		[scene_delegate sceneWillEnterForeground:scene];
		[scene_delegate sceneDidBecomeActive:scene];
	}
	glview = (CCGLView *)[[CCDirector sharedDirector] view];
	check_view();
	[pool release];
	note_frame();
}

/* ======================================================================
 * scenario
 * ====================================================================== */

int main(int argc, char **argv)
{
	const char *scenario = NULL, *out = NULL, *docs = NULL;
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--selftest")) return selftest();
		else if (!strcmp(argv[i], "--resources") && i + 1 < argc) ref_resources_dir = argv[++i];
		else if (!strcmp(argv[i], "--documents") && i + 1 < argc) docs = argv[++i];
		else if (!strcmp(argv[i], "--screen") && i + 1 < argc) {
			double w, h;
			if (sscanf(argv[++i], "%lfx%lf", &w, &h) != 2) { fprintf(stderr, "bad --screen\n"); return 2; }
			ref_game_screen = CGSizeMake(w, h);
		}
		else if (!strcmp(argv[i], "--quiet")) quiet = 1;
		else if (!scenario) scenario = argv[i];
		else if (!out) out = argv[i];
		else { fprintf(stderr, "unexpected argument %s\n", argv[i]); return 2; }
	}
	if (!scenario || !out) {
		fprintf(stderr, "usage: gray-whale-objc-headless [--resources DIR] [--documents DIR] [--screen WxH] <scenario> <trace-out>\n");
		return 2;
	}
	char tmpl[] = "/tmp/gray-whale-objc-docs_XXXXXX";
	int own_docs = 0;
	if (!docs) {
		docs = mkdtemp(tmpl);
		if (!docs) { perror("mkdtemp"); return 1; }
		own_docs = 1;
	}
	ref_documents_dir = docs;

	FILE *sf = fopen(scenario, "r");
	if (!sf) { perror(scenario); return 1; }
	trace = fopen(out, "w");
	if (!trace) { perror(out); return 1; }

	/* 1/60 s as the float the original director would compute; a multiple
	 * of it is exactly representable, so every frame sees exactly this dt. */
	period = (double)(1.0f / 60.0f);
	clock_now = period;      /* the display link's clock must not read 0 */

	fprintf(trace, "whaley-trace 1\n");
	fprintf(trace, "M model lp64\n");

	char line[512];
	int booted = 0, lineno = 0, header_written = 0;
	while (fgets(line, sizeof line, sf)) {
		lineno++;
		char *hash = strchr(line, '#');
		if (hash) *hash = 0;
		char cmd[32];
		double a = 0, b = 0, c = 0, d = 0, e = 0;
		int n = sscanf(line, "%31s %lf %lf %lf %lf %lf", cmd, &a, &b, &c, &d, &e);
		if (n < 1) continue;
		if (!strcmp(cmd, "by") || !strcmp(cmd, "player") || !strcmp(cmd, "guard") || !strcmp(cmd, "wish")) continue;   /* nothing to the game */
		if (!strcmp(cmd, "screen")) {
			if (booted || header_written) _ref_fatal("%s:%d: 'screen' must be the first command", scenario, lineno);
			ref_game_screen = CGSizeMake(a, b);
			continue;
		}
		if (!header_written) {
			fprintf(trace, "M screen %gx%g\n", ref_game_screen.width, ref_game_screen.height);
			header_written = 1;
		}
		if (!strcmp(cmd, "save")) {
			if (booted) _ref_fatal("%s:%d: 'save' must come before anything happens", scenario, lineno);
			sv_parse(scenario, lineno, strstr(line, "save") + 4);
			continue;
		}
		if (!strcmp(cmd, "level")) {
			if (booted) _ref_fatal("%s:%d: 'level' must come first", scenario, lineno);
			fprintf(trace, "M entry level %d %d\n", (int)a, (int)b);
			boot((int)a, (int)b);
			booted = 1;
			continue;
		}
		if (!booted) {
			fprintf(trace, "M entry app\n");
			boot(0, 0);
			booted = 1;
		}
		if (!strcmp(cmd, "wait")) {
			for (int i = 0; i < (int)a; i++) do_vsync();
		} else if (!strcmp(cmd, "down")) {
			do_touch('b', a, b);
		} else if (!strcmp(cmd, "move")) {
			do_touch('m', a, b);
		} else if (!strcmp(cmd, "up")) {
			do_touch('e', 0, 0);
		} else if (!strcmp(cmd, "cancel")) {
			do_touch('c', 0, 0);
		} else if (!strcmp(cmd, "tap")) {
			int hold = n >= 4 ? (int)c : 3;
			do_touch('b', a, b);
			for (int i = 0; i < hold; i++) do_vsync();
			do_touch('e', 0, 0);
		} else if (!strcmp(cmd, "drag")) {
			int steps = (int)e < 1 ? 1 : (int)e;
			do_touch('b', a, b);
			for (int i = 1; i <= steps; i++) {
				do_vsync();
				do_touch('m', a + (c - a) * i / steps, b + (d - b) * i / steps);
			}
			do_vsync();
			do_touch('e', 0, 0);
		} else if (!strcmp(cmd, "ask")) {
			/* for a program at the other end of two pipes, which now knows that there is no more to come */
			fprintf(trace, "?\n");
			fflush(trace);
		} else if (!strcmp(cmd, "period")) {
			period = (double)((float)a / 1000000.0f);
		} else if (!strcmp(cmd, "resign") || !strcmp(cmd, "activate") || !strcmp(cmd, "background") ||
		           !strcmp(cmd, "foreground") || !strcmp(cmd, "timechange") || !strcmp(cmd, "memwarn")) {
			do_app(scenario, lineno, cmd);
		} else {
			_ref_fatal("%s:%d: unknown command '%s'", scenario, lineno, cmd);
		}
	}
	if (!header_written) fprintf(trace, "M screen %gx%g\n", ref_game_screen.width, ref_game_screen.height);
	if (!booted) { fprintf(trace, "M entry app\n"); boot(0, 0); }
	fprintf(trace, "END %lu frames %ld vsyncs\n", (unsigned long)frames_seen, vsyncs);
	fclose(trace);
	fclose(sf);
	if (own_docs) {
		/* the temporary documents directory and the save file in it */
		NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
		unlink([[GameState makeSavePath] UTF8String]);
		[pool release];
		rmdir(docs);
	}
	if (!quiet)
		printf("%s: %lu frames, %ld vsyncs, %lu random() draws, %lu objects freed\n",
		       out, (unsigned long)frames_seen, vsyncs, rnd_calls, _ref_dealloc_count);
	return 0;
}
