/*
 * Whaley portable core -- the engine underneath the game.
 *
 * A port of the parts of cocos2d-iphone 2.2 (Vendor/cocos2d) whose
 * behaviour the game's state depends on.  Each section names the original
 * file.  Evaluation order, operand types and the order in which targets are
 * visited follow the originals exactly; "cleverer" equivalents would not
 * reproduce the original frame for frame.
 */
#include "wy_internal.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

char *wy_strdup(const char *s)
{
	size_t n = strlen(s) + 1;
	char *d = wy_alloc(n);
	memcpy(d, s, n);
	return d;
}

/* ======================================================================
 * random() and rand()
 *
 * The game (Helpers.m) and cocos2d's particle system (CCRANDOM_MINUS1_1)
 * call the C library's random() and never seed it, so the sequence is the
 * same on every launch: the BSD additive-feedback generator, degree 31,
 * seed 1 -- first value 1804289383.  rand() is a separate generator on iOS
 * and only shuffles the scene-transition tiles (BSD libc's algorithm).
 * ====================================================================== */

static long rnd_next(whaley *g)
{
	g->rndState[g->rndF] = (int32_t)((uint32_t)g->rndState[g->rndF] + (uint32_t)g->rndState[g->rndR]);
	long result = (long)(((uint32_t)g->rndState[g->rndF]) >> 1);
	if (++g->rndF >= 31) { g->rndF = 0; ++g->rndR; }
	else if (++g->rndR >= 31) g->rndR = 0;
	return result;
}

static void rnd_seed(whaley *g, unsigned seed)
{
	int32_t word = (int32_t)(seed ? seed : 1);
	g->rndState[0] = word;
	for (int i = 1; i < 31; i++) {
		long hi = word / 127773, lo = word % 127773;
		word = (int32_t)(16807 * lo - 2836 * hi);
		if (word < 0) word += 2147483647;
		g->rndState[i] = word;
	}
	g->rndF = 3;
	g->rndR = 0;
	for (int i = 0; i < 310; i++) rnd_next(g);
}

void wy_random_init(whaley *g) { rnd_seed(g, 1); }

long wy_random(whaley *g)
{
	g->rndCalls++;
	return rnd_next(g);
}

void wy_srand(whaley *g, unsigned seed) { g->randState = seed; }

int wy_rand(whaley *g)
{
	long hi, lo, x;
	if (g->randState == 0) g->randState = 123459876;
	hi = (long)(g->randState / 127773);
	lo = (long)(g->randState % 127773);
	x = 16807 * lo - 2836 * hi;
	if (x < 0) x += 0x7fffffff;
	g->randState = (unsigned long)x;
	return (int)(x % ((unsigned long)0x7fffffff + 1));
}

/* ======================================================================
 * events
 * ====================================================================== */

void wy_emit(whaley *g, int type, int id, int arg, double value)
{
	if (g->nevents == WY_MAX_EVENTS) {
		/* nobody is listening: drop the oldest */
		memmove(g->events, g->events + 1, sizeof g->events[0] * (WY_MAX_EVENTS - 1));
		g->nevents--;
		if (g->eventRead > 0) g->eventRead--;
	}
	whaley_event *e = &g->events[g->nevents++];
	e->type = type;
	e->id = id;
	e->arg = arg;
	e->value = value;
	e->size = 0;
	e->digest = 0;
}

int whaley_poll_event(whaley *g, whaley_event *ev)
{
	if (g->eventRead >= g->nevents) {
		g->nevents = g->eventRead = 0;
		return 0;
	}
	*ev = g->events[g->eventRead++];
	return 1;
}

int wy_sound_source(whaley *g, int file)
{
	int id = g->nextSoundSource++;
	wy_emit(g, WHALEY_EV_SOURCE_NEW, id, file, 0);
	return id;
}

void wy_sound_set_gain(whaley *g, int source, float gain) { wy_emit(g, WHALEY_EV_SOURCE_GAIN, source, 0, (double)gain); }
void wy_sound_play(whaley *g, int source) { wy_emit(g, WHALEY_EV_SOURCE_PLAY, source, 0, 0); }
void wy_sound_play_if_idle(whaley *g, int source) { wy_emit(g, WHALEY_EV_SOURCE_PLAY_IF_IDLE, source, 0, 0); }
void wy_sound_stop(whaley *g, int source) { wy_emit(g, WHALEY_EV_SOURCE_STOP, source, 0, 0); }
void wy_sound_free(whaley *g, int source) { wy_emit(g, WHALEY_EV_SOURCE_FREE, source, 0, 0); }

/* ======================================================================
 * NSObject / NSAutoreleasePool
 *
 * The original manages memory by hand.  Two of its -dealloc methods stop
 * sounds, and what keeps an object alive (its parent, a running action, a
 * scheduled selector, a touch handler, a retaining property, the
 * autorelease pool of the current event) decides when they run -- or
 * whether they run at all, since the game leaks on some paths.  So nodes,
 * actions and touch handlers carry the retain counts the original objects
 * would have.  A pool lasts for one event (a touch or a display refresh)
 * and releases its objects newest first.
 *
 * Dead nodes are only freed when the event is over, which keeps a stale
 * pointer in the port from being worse than it was in the original.
 * ====================================================================== */

enum { POOL_NODE, POOL_ACTION, POOL_HANDLER };

static void act_release(wact *a);
static void handler_release(wy_handler *h);

static void pool_push(whaley *g, int type, void *p)
{
	if (g->npool == g->cappool) {
		g->cappool = g->cappool ? g->cappool * 2 : 256;
		g->pool = wy_resize(g->pool, sizeof(wy_pool_entry) * (size_t)g->cappool);
	}
	g->pool[g->npool].type = (uint8_t)type;
	g->pool[g->npool].p = p;
	g->npool++;
}

static void node_free(wn *n)
{
	whaley *g = n->g;
	if (n->all_prev) n->all_prev->all_next = n->all_next; else g->allNodes = n->all_next;
	if (n->all_next) n->all_next->all_prev = n->all_prev;
	if (n->on_free) n->on_free(n);
	wy_free(n->kids);
	wy_free(n->string);
	wy_free(n->initialString);
	wy_free(n->gridOrder);
	wy_free(n->data);
	wy_free(n);
}

void wy_pool_drain(whaley *g)
{
	while (g->npool > 0) {
		wy_pool_entry e = g->pool[--g->npool];
		switch (e.type) {
		case POOL_NODE: wy_release((wn *)e.p); break;
		case POOL_ACTION: act_release((wact *)e.p); break;
		case POOL_HANDLER: handler_release((wy_handler *)e.p); break;
		}
	}
	while (g->graveyard) {
		wn *n = g->graveyard;
		g->graveyard = n->grave_next;
		node_free(n);
	}
}

void wy_retain(wn *n)
{
	if (n) n->rc++;
}

void wy_release(wn *n)
{
	if (!n) return;
	if (--n->rc > 0) return;

	if (n->on_dealloc) n->on_dealloc(n);
	if (n->kind == WN_TRANSITION) {       /* -[CCTransitionScene dealloc] */
		wn *in = n->inScene, *out = n->outScene;
		n->inScene = n->outScene = NULL;
		wy_release(in);
		wy_release(out);
	}
	/* -[CCNode dealloc]: the children lose their parent, then the array
	 * lets go of them, last one first */
	for (int i = 0; i < n->nkids; i++)
		if (n->kids[i]) n->kids[i]->parent = NULL;
	while (n->nkids > 0) wy_release(n->kids[--n->nkids]);

	n->dead = true;
	n->grave_next = n->g->graveyard;
	n->g->graveyard = n;
}

/* ======================================================================
 * CCNode.m
 * ====================================================================== */

wn *wy_node_new(whaley *g, int kind)
{
	wn *n = wy_alloc(sizeof *n);
	n->g = g;
	n->rc = 1;
	n->serial = -1;
	n->all_next = g->allNodes;
	if (g->allNodes) g->allNodes->all_prev = n;
	g->allNodes = n;
	pool_push(g, POOL_NODE, n);
	n->kind = (uint8_t)kind;
	n->scaleX = n->scaleY = 1.0f;
	n->visible = true;
	n->tag = -1;                          /* kCCNodeTagInvalid */
	n->tex = -1;
	n->frame = -1;
	n->font = -1;
	/* CCNodeRGBA / CCLayerRGBA / CCSprite defaults */
	n->realOpacity = n->displayedOpacity = 255;
	n->realColor = n->displayedColor = wc(255, 255, 255);
	return n;
}

void wy_set_position(wn *n, wpt p) { n->position = p; }
void wy_set_scale(wn *n, float s) { n->scaleX = n->scaleY = s; }
void wy_set_rotation(wn *n, float r) { n->rotationX = n->rotationY = r; }

void wy_set_anchor(wn *n, wpt a)
{
	if (!(a.x == n->anchorPoint.x && a.y == n->anchorPoint.y)) {
		n->anchorPoint = a;
		n->anchorPointInPoints = wp(n->contentSize.w * n->anchorPoint.x, n->contentSize.h * n->anchorPoint.y);
	}
}

void wy_set_content_size(wn *n, wsz s)
{
	if (!(s.w == n->contentSize.w && s.h == n->contentSize.h)) {
		n->contentSize = s;
		n->anchorPointInPoints = wp(n->contentSize.w * n->anchorPoint.x, n->contentSize.h * n->anchorPoint.y);
	}
}

/* -[CCNodeRGBA updateDisplayedOpacity:] and friends.  Only bitmap-font
 * labels cascade to their children in this game. */
static void update_displayed_opacity(wn *n, int parentOpacity)
{
	n->displayedOpacity = (uint8_t)(n->realOpacity * parentOpacity / 255.0);
	if (n->kind == WN_LABEL || n->cascadeOpacity)
		for (int i = 0; i < n->nkids; i++) update_displayed_opacity(n->kids[i], n->displayedOpacity);
}

static void update_displayed_color(wn *n, wc3 parent)
{
	n->displayedColor.r = (uint8_t)(n->realColor.r * parent.r / 255.0);
	n->displayedColor.g = (uint8_t)(n->realColor.g * parent.g / 255.0);
	n->displayedColor.b = (uint8_t)(n->realColor.b * parent.b / 255.0);
	if (n->kind == WN_LABEL || n->cascadeColor)
		for (int i = 0; i < n->nkids; i++) update_displayed_color(n->kids[i], n->displayedColor);
}

static bool is_rgba(const wn *n)
{
	return n && (n->kind == WN_SPRITE || n->kind == WN_LAYERCOLOR || n->kind == WN_LABEL);
}

void wy_set_opacity(wn *n, int opacity)
{
	n->displayedOpacity = n->realOpacity = (uint8_t)opacity;
	if (n->cascadeOpacity) {
		int parentOpacity = 255;
		if (is_rgba(n->parent) && n->parent->cascadeOpacity) parentOpacity = n->parent->displayedOpacity;
		update_displayed_opacity(n, parentOpacity);
	}
}

void wy_set_color(wn *n, wc3 c)
{
	n->displayedColor = n->realColor = c;
	if (n->cascadeColor) {
		wc3 parentColor = wc(255, 255, 255);
		if (is_rgba(n->parent) && n->parent->cascadeColor) parentColor = n->parent->displayedColor;
		update_displayed_color(n, parentColor);
	}
}

wn *wy_child_by_tag(wn *parent, long tag)
{
	if (!parent) return NULL;
	for (int i = 0; i < parent->nkids; i++)
		if (parent->kids[i] && parent->kids[i]->tag == tag) return parent->kids[i];
	return NULL;
}

/* -addChild:z:tag: */
void wy_add_child(wn *parent, wn *child, long z, long tag)
{
	if (parent->nkids == parent->capkids) {
		parent->capkids = parent->capkids ? parent->capkids * 2 : 4;
		parent->kids = wy_resize(parent->kids, sizeof(wn *) * (size_t)parent->capkids);
	}
	/* -insertChild:z: */
	parent->isReorderChildDirty = true;
	parent->kids[parent->nkids++] = child;
	if (!child) return;                   /* -addChild:nil in a release build */
	wy_retain(child);
	child->zOrder = z;
	child->tag = tag;
	child->parent = parent;
	child->orderOfArrival = parent->g->globalOrderOfArrival++;
	if (parent->isRunning) {
		wy_on_enter(child);
		wy_on_enter_transition_did_finish(child);
	}
}

void wy_add_child0(wn *parent, wn *child)
{
	wy_add_child(parent, child, child ? child->zOrder : 0, child ? child->tag : -1);
}

/* -removeChild:cleanup: -> -detachChild:cleanup: */
void wy_remove_child(wn *parent, wn *child, bool cleanup)
{
	if (!parent || !child) return;
	int idx = -1;
	for (int i = 0; i < parent->nkids; i++)
		if (parent->kids[i] == child) { idx = i; break; }
	if (idx < 0) return;
	if (parent->isRunning) {
		wy_on_exit_transition_did_start(child);
		wy_on_exit(child);
	}
	if (cleanup) wy_cleanup(child);
	child->parent = NULL;
	/* the array may have changed under us */
	for (int i = 0; i < parent->nkids; i++) {
		if (parent->kids[i] == child) {
			memmove(parent->kids + i, parent->kids + i + 1, sizeof(wn *) * (size_t)(parent->nkids - i - 1));
			parent->nkids--;
			wy_release(child);
			break;
		}
	}
}

/* -sortAllChildren: a stable insertion sort by z order, then arrival order */
void wy_sort_all_children(wn *n)
{
	if (!n->isReorderChildDirty) return;
	wn **x = n->kids;
	for (int i = 1; i < n->nkids; i++) {
		wn *t = x[i];
		long tz = t ? t->zOrder : 0;
		unsigned long ta = t ? t->orderOfArrival : 0;
		int j = i - 1;
		while (j >= 0) {
			long jz = x[j] ? x[j]->zOrder : 0;
			unsigned long ja = x[j] ? x[j]->orderOfArrival : 0;
			if (!(tz < jz || (tz == jz && ta < ja))) break;
			x[j + 1] = x[j];
			j--;
		}
		x[j + 1] = t;
	}
	n->isReorderChildDirty = false;
}

void wy_resume_scheduler_and_actions(wn *n);
void wy_pause_scheduler_and_actions(wn *n);
static void transition_on_enter(wn *t);
static void transition_on_exit(wn *t);
static void transition_cleanup(wn *t);

/* The child list is walked live by index, as -[CCArray
 * makeObjectsPerformSelector:] does. */
void wy_on_enter(wn *n)
{
	if (!n) return;
	if (n->kind == WN_TRANSITION) { transition_on_enter(n); return; }
	/* -[CCLayer onEnter] registers for touches before calling super */
	if ((n->kind == WN_LAYER || n->kind == WN_LAYERCOLOR) && n->touchEnabled) wy_touch_add(n);
	for (int i = 0; i < n->nkids; i++) wy_on_enter(n->kids[i]);
	wy_resume_scheduler_and_actions(n);
	n->isRunning = true;
}

void wy_on_enter_transition_did_finish(wn *n)
{
	if (!n) return;
	for (int i = 0; i < n->nkids; i++) wy_on_enter_transition_did_finish(n->kids[i]);
}

void wy_on_exit_transition_did_start(wn *n)
{
	if (!n) return;
	for (int i = 0; i < n->nkids; i++) wy_on_exit_transition_did_start(n->kids[i]);
}

void wy_on_exit(wn *n)
{
	if (!n) return;
	if (n->kind == WN_TRANSITION) { transition_on_exit(n); return; }
	if ((n->kind == WN_LAYER || n->kind == WN_LAYERCOLOR) && n->touchEnabled) wy_touch_remove(n);
	wy_pause_scheduler_and_actions(n);
	n->isRunning = false;
	for (int i = 0; i < n->nkids; i++) wy_on_exit(n->kids[i]);
}

void wy_cleanup(wn *n)
{
	if (!n) return;
	if (n->kind == WN_TRANSITION) { transition_cleanup(n); return; }
	wy_stop_all_actions(n);
	wy_unschedule_all(n);
	for (int i = 0; i < n->nkids; i++) wy_cleanup(n->kids[i]);
}

/* -[CCLayer setTouchEnabled:] */
void wy_set_touch_enabled(wn *layer, bool enabled)
{
	if (layer->touchEnabled != enabled) {
		layer->touchEnabled = enabled;
		if (layer->isRunning) {
			if (enabled) wy_touch_add(layer);
			else wy_touch_remove(layer);
		}
	}
}

/* -nodeToParentTransform.  Note the float temporaries: the original
 * narrows the position to single precision here. */
static waff node_to_parent(const wn *n)
{
	float x = (float)n->position.x;
	float y = (float)n->position.y;
	if (n->ignoreAnchorPointForPosition) {
		x = (float)(x + n->anchorPointInPoints.x);
		y = (float)(y + n->anchorPointInPoints.y);
	}
	float cx = 1, sx = 0, cy = 1, sy = 0;
	if (n->rotationX || n->rotationY) {
		float radiansX = -(n->rotationX * 0.01745329252f);
		float radiansY = -(n->rotationY * 0.01745329252f);
		cx = wy_cosf(radiansX);
		sx = wy_sinf(radiansX);
		cy = wy_cosf(radiansY);
		sy = wy_sinf(radiansY);
	}
	if (!(n->anchorPointInPoints.x == 0 && n->anchorPointInPoints.y == 0)) {
		x = (float)(x + (cy * -n->anchorPointInPoints.x * n->scaleX + -sx * -n->anchorPointInPoints.y * n->scaleY));
		y = (float)(y + (sy * -n->anchorPointInPoints.x * n->scaleX + cx * -n->anchorPointInPoints.y * n->scaleY));
	}
	waff t;
	t.a = cy * n->scaleX;
	t.b = sy * n->scaleX;
	t.c = -sx * n->scaleY;
	t.d = cx * n->scaleY;
	t.tx = x;
	t.ty = y;
	return t;
}

static waff aff_concat(waff t1, waff t2)
{
	waff t;
	t.a = t1.a * t2.a + t1.b * t2.c;
	t.b = t1.a * t2.b + t1.b * t2.d;
	t.c = t1.c * t2.a + t1.d * t2.c;
	t.d = t1.c * t2.b + t1.d * t2.d;
	t.tx = t1.tx * t2.a + t1.ty * t2.c + t2.tx;
	t.ty = t1.tx * t2.b + t1.ty * t2.d + t2.ty;
	return t;
}

static waff aff_invert(waff t)
{
	cgf det = t.a * t.d - t.b * t.c;
	if (det == 0) return t;
	waff r;
	r.a = t.d / det;
	r.b = -t.b / det;
	r.c = -t.c / det;
	r.d = t.a / det;
	r.tx = (t.c * t.ty - t.d * t.tx) / det;
	r.ty = (t.b * t.tx - t.a * t.ty) / det;
	return r;
}

waff wy_node_to_parent(const wn *n) { return node_to_parent(n); }
waff wy_aff_concat(waff a, waff b) { return aff_concat(a, b); }

/* -convertToNodeSpace: */
wpt wy_convert_to_node_space(wn *n, wpt world)
{
	waff t = node_to_parent(n);
	for (wn *p = n->parent; p; p = p->parent) t = aff_concat(t, node_to_parent(p));
	t = aff_invert(t);
	return wp(t.a * world.x + t.c * world.y + t.tx, t.b * world.x + t.d * world.y + t.ty);
}

/* -convertToWorldSpace: */
wpt wy_convert_to_world_space(wn *n, wpt node)
{
	waff t = node_to_parent(n);
	for (wn *p = n->parent; p; p = p->parent) t = aff_concat(t, node_to_parent(p));
	return wp(t.a * node.x + t.c * node.y + t.tx, t.b * node.x + t.d * node.y + t.ty);
}

/* ======================================================================
 * CCScheduler.m
 * ====================================================================== */

typedef struct wy_timer {
	wy_tick_fn fn;
	double elapsed, interval;
} wy_timer;

typedef struct wy_tm_entry {
	wn *target;
	wy_timer **timers;
	unsigned ntimers, cap;
	unsigned timerIndex;
	wy_timer *currentTimer;
	bool currentTimerSalvaged, paused;
	struct wy_tm_entry *prev, *next;
} wy_tm_entry;

typedef struct wy_upd_entry {
	wn *target;
	wy_tick_fn fn;
	long priority;
	bool paused, markedForDeletion;
	struct wy_upd_entry *prev, *next;
} wy_upd_entry;

static void tm_remove_entry(whaley *g, wy_tm_entry *e)
{
	if (e->prev) e->prev->next = e->next; else g->timers = e->next;
	if (e->next) e->next->prev = e->prev; else g->timersTail = e->prev;
	wn *target = e->target;
	target->tm = NULL;
	wy_free(e->timers);
	wy_free(e);
	wy_release(target);
}

/* -scheduleSelector:forTarget:interval:paused: */
void wy_schedule(wn *n, wy_tick_fn fn, double interval)
{
	whaley *g = n->g;
	wy_tm_entry *e = n->tm;
	if (!e) {
		e = wy_alloc(sizeof *e);
		e->target = n;
		wy_retain(n);
		e->paused = !n->isRunning;
		e->prev = g->timersTail;
		if (g->timersTail) g->timersTail->next = e; else g->timers = e;
		g->timersTail = e;
		n->tm = e;
	}
	for (unsigned i = 0; i < e->ntimers; i++) {
		if (e->timers[i]->fn == fn) {       /* already scheduled: only the interval changes */
			e->timers[i]->interval = interval;
			return;
		}
	}
	if (e->ntimers == e->cap) {
		e->cap = e->cap ? e->cap * 2 : 4;
		e->timers = wy_resize(e->timers, sizeof(wy_timer *) * e->cap);
	}
	wy_timer *t = wy_alloc(sizeof *t);
	t->fn = fn;
	t->elapsed = -1;
	t->interval = interval;
	e->timers[e->ntimers++] = t;
}

/* -unscheduleSelector:forTarget: */
void wy_unschedule(wn *n, wy_tick_fn fn)
{
	whaley *g = n->g;
	wy_tm_entry *e = n->tm;
	if (!e) return;
	for (unsigned i = 0; i < e->ntimers; i++) {
		wy_timer *t = e->timers[i];
		if (t->fn != fn) continue;
		if (t == e->currentTimer && !e->currentTimerSalvaged)
			e->currentTimerSalvaged = true;       /* freed by the update loop once its callback returns */
		else
			wy_free(t);
		memmove(e->timers + i, e->timers + i + 1, sizeof(wy_timer *) * (e->ntimers - i - 1));
		e->ntimers--;
		if (e->timerIndex >= i) e->timerIndex--;
		if (e->ntimers == 0) {
			if (g->currentTimerTarget == e) g->currentTimerTargetSalvaged = true;
			else tm_remove_entry(g, e);
		}
		return;
	}
}

static void upd_remove(whaley *g, wy_upd_entry *u)
{
	if (u->prev) u->prev->next = u->next; else g->updates = u->next;
	if (u->next) u->next->prev = u->prev;
	wn *target = u->target;
	target->upd = NULL;
	wy_free(u);
	wy_release(target);
}

void wy_unschedule_update(wn *n)
{
	whaley *g = n->g;
	if (!n->upd) return;
	if (g->updateHashLocked) n->upd->markedForDeletion = true;
	else upd_remove(g, n->upd);
}

/* -unscheduleAllForTarget: */
void wy_unschedule_all(wn *n)
{
	whaley *g = n->g;
	wy_tm_entry *e = n->tm;
	if (e) {
		for (unsigned i = 0; i < e->ntimers; i++) {
			wy_timer *t = e->timers[i];
			if (t == e->currentTimer && !e->currentTimerSalvaged) e->currentTimerSalvaged = true;
			else wy_free(t);
		}
		e->ntimers = 0;
		if (g->currentTimerTarget == e) g->currentTimerTargetSalvaged = true;
		else tm_remove_entry(g, e);
	}
	wy_unschedule_update(n);
}

/* -scheduleUpdateForTarget:priority:paused: (positive priorities: -priorityIn:) */
void wy_schedule_update(wn *n, long priority, wy_tick_fn fn)
{
	whaley *g = n->g;
	if (n->upd) {
		n->upd->markedForDeletion = false;
		return;
	}
	wy_upd_entry *u = wy_alloc(sizeof *u);
	u->target = n;
	wy_retain(n);
	u->fn = fn;
	u->priority = priority;
	u->paused = !n->isRunning;
	wy_upd_entry *after = NULL;
	for (wy_upd_entry *e = g->updates; e; e = e->next) {
		if (priority < e->priority) break;
		after = e;
	}
	u->prev = after;
	u->next = after ? after->next : g->updates;
	if (u->next) u->next->prev = u;
	if (after) after->next = u; else g->updates = u;
	n->upd = u;
}

static void am_update(whaley *g, double dt);

/* -[CCScheduler update:] */
void wy_scheduler_update(whaley *g, double dt)
{
	g->updateHashLocked = true;

	/* updates with negative priority: only the action manager (kCCPrioritySystem) */
	am_update(g, dt);

	/* updates with positive priority (particle systems) */
	for (wy_upd_entry *u = g->updates, *next; u; u = next) {
		next = u->next;
		if (!u->paused && !u->markedForDeletion) u->fn(u->target, dt);
	}

	/* custom selectors, target by target in the order the targets were first scheduled */
	for (wy_tm_entry *elt = g->timers; elt;) {
		g->currentTimerTarget = elt;
		g->currentTimerTargetSalvaged = false;
		if (!elt->paused) {
			for (elt->timerIndex = 0; elt->timerIndex < elt->ntimers; elt->timerIndex++) {
				wy_timer *t = elt->currentTimer = elt->timers[elt->timerIndex];
				elt->currentTimerSalvaged = false;
				/* -[CCTimer update:], the "standard" (repeat forever, no delay) case */
				if (t->elapsed == -1) {
					t->elapsed = 0;
				} else {
					t->elapsed += dt;
					if (t->elapsed >= t->interval) {
						t->fn(elt->target, t->elapsed);
						t->elapsed = 0;
					}
				}
				if (elt->currentTimerSalvaged) wy_free(t);
				elt->currentTimer = NULL;
			}
		}
		wy_tm_entry *next = elt->next;
		if (g->currentTimerTargetSalvaged && elt->ntimers == 0) tm_remove_entry(g, elt);
		elt = next;
	}

	for (wy_upd_entry *u = g->updates, *next; u; u = next) {
		next = u->next;
		if (u->markedForDeletion) upd_remove(g, u);
	}

	g->updateHashLocked = false;
	g->currentTimerTarget = NULL;
}

/* ======================================================================
 * CCActionManager.m
 * ====================================================================== */

struct wact {
	uint8_t kind;
	int refs;
	bool pooled;                  /* its constructor's reference is in the autorelease pool */
	wn *target, *originalTarget;
	double duration, elapsed;
	bool firstTick;
	bool instant;                 /* CCActionInstant subclass */
	wact *a[2];                   /* CCSequence's two actions / CCRepeatForever's inner action */
	double split;                 /* CCSequence */
	int last;
	float f[8];                   /* per-kind single-precision fields */
	wpt positionDelta, startPos, previousPos, endPosition;   /* CCMoveBy / CCMoveTo */
	int fromOpacity, toOpacity;   /* CCFadeTo */
	int frames[8], nframes;       /* CCAnimate */
	float splitTimes[8];
	unsigned nextFrame;
	float animDelay;
	wn *cbTarget;                 /* CCCallFunc */
	void (*cb0)(wn *);
	wy_call_fn cbN;
	int cols, rows;               /* CCTurnOffTiles */
};

typedef struct wy_am_entry {
	wn *target;
	wact **actions;
	unsigned nactions, cap;
	unsigned actionIndex;
	wact *currentAction;
	bool currentActionSalvaged, paused;
	struct wy_am_entry *prev, *next;
} wy_am_entry;

static void act_start(wact *a, wn *target);
static void act_step(wact *a, double dt);
static void act_update(wact *a, double t);
static void act_stop(wact *a);
static bool act_done(const wact *a);

static void act_release(wact *a)
{
	if (!a) return;
	if (--a->refs > 0) return;
	wact *a0 = a->a[0], *a1 = a->a[1];
	wn *cb = a->cbTarget;
	wy_free(a);
	act_release(a0);
	act_release(a1);
	wy_release(cb);                       /* -[CCCallFunc dealloc] */
}

/* -deleteHashElement: */
static void am_delete_entry(whaley *g, wy_am_entry *e)
{
	wn *target = e->target;
	if (e->prev) e->prev->next = e->next; else g->amTargets = e->next;
	if (e->next) e->next->prev = e->prev; else g->amTail = e->prev;
	target->am = NULL;
	wy_free(e->actions);
	wy_free(e);
	wy_release(target);
}

/* -removeActionAtIndex:hashElement: */
static void am_remove_at(whaley *g, wy_am_entry *e, unsigned index)
{
	wact *a = e->actions[index];
	if (a == e->currentAction && !e->currentActionSalvaged) {
		a->refs++;
		e->currentActionSalvaged = true;
	}
	memmove(e->actions + index, e->actions + index + 1, sizeof(wact *) * (e->nactions - index - 1));
	e->nactions--;
	act_release(a);
	if (e->actionIndex >= index) e->actionIndex--;
	if (e->nactions == 0) {
		if (g->amCurrent == e) g->amCurrentSalvaged = true;
		else am_delete_entry(g, e);
	}
}

static void act_autorelease(whaley *g, wact *a)
{
	if (!a || a->pooled) return;
	act_autorelease(g, a->a[0]);          /* inner actions were created first */
	act_autorelease(g, a->a[1]);
	a->pooled = true;
	pool_push(g, POOL_ACTION, a);
}

/* -addAction:target:paused: */
void wy_run_action(wn *n, wact *a)
{
	whaley *g = n->g;
	act_autorelease(g, a);
	wy_am_entry *e = n->am;
	if (!e) {
		e = wy_alloc(sizeof *e);
		e->paused = !n->isRunning;
		e->target = n;
		wy_retain(n);
		e->prev = g->amTail;
		if (g->amTail) g->amTail->next = e; else g->amTargets = e;
		g->amTail = e;
		n->am = e;
	}
	if (e->nactions == e->cap) {
		e->cap = e->cap ? e->cap * 2 : 4;
		e->actions = wy_resize(e->actions, sizeof(wact *) * e->cap);
	}
	e->actions[e->nactions++] = a;
	a->refs++;
	act_start(a, n);
}

/* -removeAllActionsFromTarget: */
/* Every change of scale in it ends there, also if it has begun already. */
static void ends_at(wact *a, float s)
{
	for (int i = 0; i < 2; i++) if (a->a[i]) ends_at(a->a[i], s);
	if (a->kind != WA_SCALE_TO) return;
	a->f[0] = a->f[1] = s;
	a->f[4] = s - a->f[2];
	a->f[5] = s - a->f[3];
}

void wy_rescale(wn *n, float s)
{
	wy_set_scale(n, s);                   /* One that is still going on has it on its way again with the next step. */
	for (unsigned i = 0; n->am && i < n->am->nactions; i++) ends_at(n->am->actions[i], s);
}

void wy_stop_all_actions(wn *n)
{
	whaley *g = n->g;
	wy_am_entry *e = n->am;
	if (!e) return;
	for (unsigned i = 0; i < e->nactions; i++) {
		if (e->actions[i] == e->currentAction && !e->currentActionSalvaged) {
			e->currentAction->refs++;
			e->currentActionSalvaged = true;
		}
	}
	while (e->nactions > 0) act_release(e->actions[--e->nactions]);   /* ccArrayRemoveAllObjects */
	if (g->amCurrent == e) g->amCurrentSalvaged = true;
	else am_delete_entry(g, e);
}

/* -[CCActionManager update:] */
static void am_update(whaley *g, double dt)
{
	for (wy_am_entry *elt = g->amTargets; elt;) {
		g->amCurrent = elt;
		g->amCurrentSalvaged = false;
		if (!elt->paused) {
			for (elt->actionIndex = 0; elt->actionIndex < elt->nactions; elt->actionIndex++) {
				wact *a = elt->currentAction = elt->actions[elt->actionIndex];
				elt->currentActionSalvaged = false;
				act_step(a, dt);
				if (elt->currentActionSalvaged) {
					act_release(a);
				} else if (act_done(a)) {
					act_stop(a);
					elt->currentAction = NULL;
					/* -removeAction: */
					for (unsigned i = 0; i < elt->nactions; i++) {
						if (elt->actions[i] == a) { am_remove_at(g, elt, i); break; }
					}
				}
				elt->currentAction = NULL;
			}
		}
		wy_am_entry *next = elt->next;
		if (g->amCurrentSalvaged && elt->nactions == 0) am_delete_entry(g, elt);
		elt = next;
	}
	g->amCurrent = NULL;
}

void wy_resume_scheduler_and_actions(wn *n)
{
	if (n->tm) n->tm->paused = false;
	if (n->upd) n->upd->paused = false;
	if (n->am) n->am->paused = false;
}

void wy_pause_scheduler_and_actions(wn *n)
{
	if (n->tm) n->tm->paused = true;
	if (n->upd) n->upd->paused = true;
	if (n->am) n->am->paused = true;
}

/* ======================================================================
 * CCAction.m, CCActionInterval.m, CCActionInstant.m, CCActionTiledGrid.m
 * ====================================================================== */

/* Every action of the game comes from an autoreleasing constructor and is
 * handed to -runAction: in the same statement; the constructor's reference
 * joins the autorelease pool there (see wy_run_action). */
static wact *act_new(int kind)
{
	wact *a = wy_alloc(sizeof *a);
	a->kind = (uint8_t)kind;
	a->refs = 1;
	return a;
}

/* -[CCActionInterval initWithDuration:] */
static wact *interval_new(int kind, double d)
{
	wact *a = act_new(kind);
	a->duration = d;
	if (a->duration == 0) a->duration = WY_FLT_EPSILON;
	a->elapsed = 0;
	a->firstTick = true;
	return a;
}

wact *wy_delay(double d) { return interval_new(WA_DELAY, d); }
wact *wy_fade_in(double d) { return interval_new(WA_FADE_IN, d); }
wact *wy_fade_out(double d) { return interval_new(WA_FADE_OUT, d); }

wact *wy_rotate_by(double d, float angle)
{
	wact *a = interval_new(WA_ROTATE_BY, d);
	a->f[0] = a->f[1] = angle;            /* _angleX, _angleY */
	return a;
}

wact *wy_move_to(double d, wpt p)
{
	wact *a = interval_new(WA_MOVE_TO, d);
	a->endPosition = p;
	return a;
}

wact *wy_scale_to(double d, float s)
{
	wact *a = interval_new(WA_SCALE_TO, d);
	a->f[0] = a->f[1] = s;                /* _endScaleX, _endScaleY */
	return a;
}

wact *wy_fade_to(double d, int opacity)
{
	wact *a = interval_new(WA_FADE_TO, d);
	a->toOpacity = opacity;
	return a;
}

/* +[CCAnimation animationWithSpriteFrames:delay:] wrapped in -[CCAnimate initWithAnimation:] */
wact *wy_animate(const int *frames, int n, float delay)
{
	float totalDelayUnits = 0;
	for (int i = 0; i < n; i++) totalDelayUnits++;
	float singleDuration = totalDelayUnits * delay;       /* -[CCAnimation duration] */
	wact *a = interval_new(WA_ANIMATE, singleDuration * 1 /* loops */);
	a->nframes = n;
	a->animDelay = delay;
	float accumUnitsOfTime = 0;
	float newUnitOfTimeValue = singleDuration / totalDelayUnits;
	for (int i = 0; i < n; i++) {
		a->frames[i] = frames[i];
		a->splitTimes[i] = (accumUnitsOfTime * newUnitOfTimeValue) / singleDuration;
		accumUnitsOfTime += 1;
	}
	return a;
}

wact *wy_call_func(wn *target, void (*fn)(wn *target))
{
	wact *a = act_new(WA_CALLFUNC);
	a->instant = true;
	a->cbTarget = target;
	wy_retain(target);
	a->cb0 = fn;
	return a;
}

wact *wy_call_func_n(wn *target, wy_call_fn fn)
{
	wact *a = act_new(WA_CALLFUNC_N);
	a->instant = true;
	a->cbTarget = target;
	wy_retain(target);
	a->cbN = fn;
	return a;
}

/* +[CCSequence actionOne:two:] */
wact *wy_sequence2(wact *one, wact *two)
{
	wact *a = interval_new(WA_SEQUENCE, one->duration + two->duration);
	a->a[0] = one;
	a->a[1] = two;
	one->refs++;
	two->refs++;
	return a;
}

/* +[CCSequence actions:a, b, c, nil] nests to the left */
wact *wy_sequence3(wact *a, wact *b, wact *c) { return wy_sequence2(wy_sequence2(a, b), c); }

wact *wy_repeat_forever(wact *inner)
{
	wact *a = act_new(WA_REPEAT_FOREVER);
	a->a[0] = inner;
	inner->refs++;
	return a;
}

wact *wy_turn_off_tiles(double d, int cols, int rows)
{
	wact *a = interval_new(WA_TURN_OFF_TILES, d);
	a->cols = cols;
	a->rows = rows;
	return a;
}

wact *wy_stop_grid(void)
{
	wact *a = act_new(WA_STOP_GRID);
	a->instant = true;
	return a;
}

static bool act_done(const wact *a)
{
	if (a->instant) return true;
	if (a->kind == WA_REPEAT_FOREVER) return false;
	return a->elapsed >= a->duration;
}

static void act_start(wact *a, wn *target)
{
	a->originalTarget = a->target = target;
	if (a->kind == WA_REPEAT_FOREVER) {
		act_start(a->a[0], target);
		return;
	}
	if (!a->instant) {                    /* -[CCActionInterval startWithTarget:] */
		a->elapsed = 0.0f;
		a->firstTick = true;
	}
	switch (a->kind) {
	case WA_SEQUENCE:
		a->split = a->a[0]->duration / WY_MAX(a->duration, WY_FLT_EPSILON);
		a->last = -1;
		break;
	case WA_ROTATE_BY:
		a->f[2] = target->rotationX;      /* _startAngleX */
		a->f[3] = target->rotationY;
		break;
	case WA_MOVE_TO:
		/* -[CCMoveBy startWithTarget:] then CCMoveTo's */
		a->previousPos = a->startPos = target->position;
		a->positionDelta = wp(a->endPosition.x - target->position.x, a->endPosition.y - target->position.y);
		break;
	case WA_SCALE_TO:
		a->f[2] = target->scaleX;         /* _startScaleX */
		a->f[3] = target->scaleY;
		a->f[4] = a->f[0] - a->f[2];      /* _deltaX */
		a->f[5] = a->f[1] - a->f[3];
		break;
	case WA_FADE_TO:
		a->fromOpacity = target->realOpacity;
		break;
	case WA_ANIMATE:
		a->nextFrame = 0;
		break;
	case WA_TURN_OFF_TILES: {
		/* -[CCGridAction startWithTarget:] gives the target an active grid;
		 * -[CCTurnOffTiles startWithTarget:] shuffles the tile order.  The
		 * seed field is never initialised by the original (so it is 0). */
		whaley *g = target->g;
		int count = a->cols * a->rows;
		target->gridActive = true;
		target->gridCols = a->cols;
		target->gridRows = a->rows;
		target->gridTilesOff = 0;
		wy_free(target->gridOrder);
		target->gridOrder = wy_alloc(sizeof(int) * (size_t)(count + 1));
		wy_srand(g, 0);
		for (int i = 0; i < count; i++) target->gridOrder[i] = i;
		for (int i = count - 1; i >= 0; i--) {
			int j = wy_rand(g) % (i + 1);
			int v = target->gridOrder[i];
			target->gridOrder[i] = target->gridOrder[j];
			target->gridOrder[j] = v;
		}
		break;
	}
	case WA_STOP_GRID:
		target->gridActive = false;
		break;
	default:
		break;
	}
}

static void act_stop(wact *a)
{
	if (a->kind == WA_SEQUENCE && a->last != -1) act_stop(a->a[a->last]);
	a->target = NULL;
}

static void act_step(wact *a, double dt)
{
	if (a->kind == WA_REPEAT_FOREVER) {
		wact *in = a->a[0];
		act_step(in, dt);
		if (act_done(in)) {
			double diff = in->elapsed - in->duration;
			act_start(in, a->target);
			act_step(in, 0.0f);
			act_step(in, diff);
		}
		return;
	}
	if (a->instant) {                     /* -[CCActionInstant step:] */
		act_update(a, 1);
		return;
	}
	if (a->firstTick) {
		a->firstTick = false;
		a->elapsed = 0;
	} else {
		a->elapsed += dt;
	}
	{
		double x = a->elapsed / WY_MAX(a->duration, WY_FLT_EPSILON);
		double m = WY_MIN(1, x);
		act_update(a, WY_MAX(0, m));
	}
}

static void act_update(wact *a, double t)
{
	wn *target = a->target;
	switch (a->kind) {
	case WA_SEQUENCE: {
		int found = 0;
		double new_t = 0.0f;
		if (t < a->split) {
			found = 0;
			if (a->split != 0) new_t = t / a->split;
			else new_t = 1;
		} else {
			found = 1;
			if (a->split == 1) new_t = 1;
			else new_t = (t - a->split) / (1 - a->split);
		}
		if (found == 1) {
			if (a->last == -1) {
				/* action[0] was skipped, execute it */
				act_start(a->a[0], target);
				act_update(a->a[0], 1.0f);
				act_stop(a->a[0]);
			} else if (a->last == 0) {
				/* switching to action 1; stop action 0 */
				act_update(a->a[0], 1.0f);
				act_stop(a->a[0]);
			}
		} else if (found == 0 && a->last == 1) {
			act_update(a->a[1], 0);
			act_stop(a->a[1]);
		}
		/* last action found and it is done */
		if (found == a->last && act_done(a->a[found])) return;
		/* the sequence may have been stopped (and its target cleared) by a callback above */
		if (found != a->last) act_start(a->a[found], a->target);
		act_update(a->a[found], new_t);
		a->last = found;
		break;
	}
	case WA_DELAY:
		break;
	case WA_ROTATE_BY:
		if (target) {
			target->rotationX = (float)(a->f[2] + a->f[0] * t);
			target->rotationY = (float)(a->f[3] + a->f[1] * t);
		}
		break;
	case WA_MOVE_TO:
		/* -[CCMoveBy update:] with CC_ENABLE_STACKABLE_ACTIONS */
		if (target) {
			wpt currentPos = target->position;
			wpt diff = wp(currentPos.x - a->previousPos.x, currentPos.y - a->previousPos.y);
			a->startPos = wp(a->startPos.x + diff.x, a->startPos.y + diff.y);
			wpt newPos = wp(a->startPos.x + a->positionDelta.x * t, a->startPos.y + a->positionDelta.y * t);
			target->position = newPos;
			a->previousPos = newPos;
		}
		break;
	case WA_SCALE_TO:
		if (target) {
			target->scaleX = (float)(a->f[2] + a->f[4] * t);
			target->scaleY = (float)(a->f[3] + a->f[5] * t);
		}
		break;
	case WA_FADE_IN:
		if (target) wy_set_opacity(target, (uint8_t)(255 * t));
		break;
	case WA_FADE_OUT:
		if (target) wy_set_opacity(target, (uint8_t)(255 * (1 - t)));
		break;
	case WA_FADE_TO:
		if (target) wy_set_opacity(target, (uint8_t)(a->fromOpacity + (a->toOpacity - a->fromOpacity) * t));
		break;
	case WA_ANIMATE: {
		/* if t==1, ignore. Animation should finish with t==1 */
		if (t < 1.0f) {
			t *= 1;                       /* loops */
			t = fmodf((float)t, 1.0f);
		}
		for (unsigned i = a->nextFrame; i < (unsigned)a->nframes; i++) {
			if (a->splitTimes[i] <= t) {
				if (target) wy_sprite_set_frame(target, a->frames[i]);
				a->nextFrame = i + 1;
			} else {
				break;
			}
		}
		break;
	}
	case WA_CALLFUNC:
		a->cb0(a->cbTarget);
		break;
	case WA_CALLFUNC_N:
		a->cbN(a->cbTarget, target);
		break;
	case WA_TURN_OFF_TILES: {
		/* l = (NSUInteger)(time * (float)_tilesCount) tiles are off */
		if (target) target->gridTilesOff = (int)(unsigned long)(t * (float)(a->cols * a->rows));
		break;
	}
	case WA_STOP_GRID:
		break;
	default:
		break;
	}
}

/* ======================================================================
 * CCTouchDispatcher.m (targeted handlers, one touch)
 * ====================================================================== */

/* +[CCTargetedTouchHandler handlerWithDelegate:priority:swallowsTouches:] */
static wy_handler *handler_new(whaley *g, wn *delegate)
{
	wy_handler *h = wy_alloc(sizeof *h);
	h->rc = 1;
	h->delegate = delegate;
	wy_retain(delegate);
	h->priority = 0;
	pool_push(g, POOL_HANDLER, h);
	return h;
}

static void handler_release(wy_handler *h)
{
	if (--h->rc > 0) return;
	wn *delegate = h->delegate;
	wy_free(h);
	wy_release(delegate);
}

/* -forceAddHandler:array: */
static void td_force_add(whaley *g, wy_handler *h)
{
	/* inserted after the handlers of strictly lower priority, i.e. in front
	 * of every existing handler of the same priority */
	int i = 0;
	for (int k = 0; k < g->nhandlers; k++)
		if (g->handlers[k]->priority < h->priority) i++;
	if (g->nhandlers == WY_MAX_HANDLERS) abort();
	memmove(g->handlers + i + 1, g->handlers + i, sizeof(wy_handler *) * (size_t)(g->nhandlers - i));
	g->handlers[i] = h;
	g->nhandlers++;
	h->rc++;
}

/* -forceRemoveDelegate: */
static void td_force_remove(whaley *g, wn *delegate)
{
	for (int k = 0; k < g->nhandlers; k++) {
		if (g->handlers[k]->delegate == delegate) {
			wy_handler *h = g->handlers[k];
			memmove(g->handlers + k, g->handlers + k + 1, sizeof(wy_handler *) * (size_t)(g->nhandlers - k - 1));
			g->nhandlers--;
			handler_release(h);
			break;
		}
	}
}

/* -addTargetedDelegate:priority:swallowsTouches: */
void wy_touch_add(wn *layer)
{
	whaley *g = layer->g;
	wy_handler *h = handler_new(g, layer);
	if (!g->tdLocked) {
		td_force_add(g, h);
		return;
	}
	/* -removeDelegate:fromQueue:handlersToRemove */
	for (int i = 0; i < g->ntdRemove; i++) {
		if (g->tdRemove[i] == layer) {
			memmove(g->tdRemove + i, g->tdRemove + i + 1, sizeof(wn *) * (size_t)(g->ntdRemove - i - 1));
			g->ntdRemove--;
			wy_release(layer);
			return;
		}
	}
	if (g->ntdAdd == WY_MAX_HANDLERS) abort();
	g->tdAdd[g->ntdAdd++] = h;
	h->rc++;
	g->tdToAdd = true;
}

/* -removeDelegate: */
void wy_touch_remove(wn *layer)
{
	whaley *g = layer->g;
	if (!g->tdLocked) {
		td_force_remove(g, layer);
		return;
	}
	/* -removeDelegate:fromQueue:handlersToAdd */
	for (int i = 0; i < g->ntdAdd; i++) {
		if (g->tdAdd[i]->delegate == layer) {
			wy_handler *h = g->tdAdd[i];
			memmove(g->tdAdd + i, g->tdAdd + i + 1, sizeof(wy_handler *) * (size_t)(g->ntdAdd - i - 1));
			g->ntdAdd--;
			handler_release(h);
			return;
		}
	}
	if (g->ntdRemove == WY_MAX_HANDLERS) abort();
	g->tdRemove[g->ntdRemove++] = layer;
	wy_retain(layer);
	g->tdToRemove = true;
}

enum { TOUCH_BEGAN, TOUCH_MOVED, TOUCH_ENDED, TOUCH_CANCELLED };

/* -touches:withEvent:withTouchType: */
static void td_dispatch(whaley *g, int type)
{
	if (!g->dispatchEvents) return;
	g->tdLocked = true;
	for (int k = 0; k < g->nhandlers; k++) {
		wy_handler *h = g->handlers[k];
		const wy_touch_vt *vt = h->delegate->touch;
		bool claimed = false;
		if (type == TOUCH_BEGAN) {
			claimed = vt && vt->began ? vt->began(h->delegate, g->touchLocation) : true;
			if (claimed) {
				h->claimed = true;
				h->claimedTouch = g->touchSerial;
			}
		} else if (h->claimed && h->claimedTouch == g->touchSerial) {
			claimed = true;
			if (type == TOUCH_MOVED && vt && vt->moved) vt->moved(h->delegate, g->touchLocation);
			if (type == TOUCH_ENDED && vt && vt->ended) vt->ended(h->delegate, g->touchLocation);
			/* no class in the game implements ccTouchCancelled: */
			if (type == TOUCH_ENDED || type == TOUCH_CANCELLED) h->claimed = false;
		}
		if (claimed) break;               /* every handler swallows */
	}
	g->tdLocked = false;
	/* first add, then remove */
	if (g->tdToAdd) {
		g->tdToAdd = false;
		for (int i = 0; i < g->ntdAdd; i++) td_force_add(g, g->tdAdd[i]);
		while (g->ntdAdd > 0) handler_release(g->tdAdd[--g->ntdAdd]);
	}
	if (g->tdToRemove) {
		g->tdToRemove = false;
		for (int i = 0; i < g->ntdRemove; i++) td_force_remove(g, g->tdRemove[i]);
		while (g->ntdRemove > 0) wy_release(g->tdRemove[--g->ntdRemove]);
	}
}

/* The view tracks one finger (multiple touch is off).  Each call is one
 * UIKit event with an autorelease pool of its own. */
void whaley_touch_began(whaley *g, double x, double y)
{
	if (g->touchDown) return;
	g->touchDown = true;
	g->touchSerial++;
	g->prevTouchLocation = g->touchLocation;
	g->touchLocation = wp(x, y);
	td_dispatch(g, TOUCH_BEGAN);
	wy_pool_drain(g);
}

void whaley_touch_moved(whaley *g, double x, double y)
{
	if (!g->touchDown) return;
	g->touchLocation = wp(x, y);
	td_dispatch(g, TOUCH_MOVED);
	wy_pool_drain(g);
}

void whaley_touch_ended(whaley *g)
{
	if (!g->touchDown) return;
	td_dispatch(g, TOUCH_ENDED);
	g->touchDown = false;
	wy_pool_drain(g);
}

void whaley_touch_cancelled(whaley *g)
{
	if (!g->touchDown) return;
	td_dispatch(g, TOUCH_CANCELLED);
	g->touchDown = false;
	wy_pool_drain(g);
}

/* ======================================================================
 * kazmath: -[CCDirectorIOS convertToGL:]
 *
 * The original maps a view point to GL coordinates by inverting the
 * projection matrix with a single-precision Gauss-Jordan elimination, so
 * the result is not simply (x, height - y).  Ported literally, including
 * the integer abs() the pivot search applies to floats.
 * ====================================================================== */

static float mget(const float *m, int row, int col) { return m[row + 4 * col]; }
static void mset(float *m, int row, int col, float v) { m[row + 4 * col] = v; }

static void mswap(float *m, int r1, int c1, int r2, int c2)
{
	float tmp = mget(m, r1, c1);
	mset(m, r1, c1, mget(m, r2, c2));
	mset(m, r2, c2, tmp);
}

static int gaussj(float *a)
{
	int i, icol = 0, irow = 0, j, k, l, ll, n = 4;
	float big, dum, pivinv;
	int indxc[4], indxr[4], ipiv[4];

	for (j = 0; j < n; j++) ipiv[j] = 0;
	for (i = 0; i < n; i++) {
		big = 0.0f;
		for (j = 0; j < n; j++) {
			if (ipiv[j] != 1) {
				for (k = 0; k < n; k++) {
					if (ipiv[k] == 0) {
						if (abs((int)mget(a, j, k)) >= big) {
							big = (float)abs((int)mget(a, j, k));
							irow = j;
							icol = k;
						}
					}
				}
			}
		}
		++(ipiv[icol]);
		if (irow != icol)
			for (l = 0; l < n; l++) mswap(a, irow, l, icol, l);
		indxr[i] = irow;
		indxc[i] = icol;
		if (mget(a, icol, icol) == 0.0) return 0;
		pivinv = 1.0f / mget(a, icol, icol);
		mset(a, icol, icol, 1.0f);
		for (l = 0; l < n; l++) mset(a, icol, l, mget(a, icol, l) * pivinv);
		for (ll = 0; ll < n; ll++) {
			if (ll != icol) {
				dum = mget(a, ll, icol);
				mset(a, ll, icol, 0.0f);
				for (l = 0; l < n; l++) mset(a, ll, l, mget(a, ll, l) - mget(a, icol, l) * dum);
			}
		}
	}
	for (l = n - 1; l >= 0; l--) {
		if (indxr[l] != indxc[l])
			for (k = 0; k < n; k++) mswap(a, k, indxr[l], k, indxc[l]);
	}
	return 1;
}

/* kmMat4Multiply */
static void mat4_multiply(float *out, const float *m1, const float *m2)
{
	float mat[16];
	mat[0] = m1[0] * m2[0] + m1[4] * m2[1] + m1[8] * m2[2] + m1[12] * m2[3];
	mat[1] = m1[1] * m2[0] + m1[5] * m2[1] + m1[9] * m2[2] + m1[13] * m2[3];
	mat[2] = m1[2] * m2[0] + m1[6] * m2[1] + m1[10] * m2[2] + m1[14] * m2[3];
	mat[3] = m1[3] * m2[0] + m1[7] * m2[1] + m1[11] * m2[2] + m1[15] * m2[3];
	mat[4] = m1[0] * m2[4] + m1[4] * m2[5] + m1[8] * m2[6] + m1[12] * m2[7];
	mat[5] = m1[1] * m2[4] + m1[5] * m2[5] + m1[9] * m2[6] + m1[13] * m2[7];
	mat[6] = m1[2] * m2[4] + m1[6] * m2[5] + m1[10] * m2[6] + m1[14] * m2[7];
	mat[7] = m1[3] * m2[4] + m1[7] * m2[5] + m1[11] * m2[6] + m1[15] * m2[7];
	mat[8] = m1[0] * m2[8] + m1[4] * m2[9] + m1[8] * m2[10] + m1[12] * m2[11];
	mat[9] = m1[1] * m2[8] + m1[5] * m2[9] + m1[9] * m2[10] + m1[13] * m2[11];
	mat[10] = m1[2] * m2[8] + m1[6] * m2[9] + m1[10] * m2[10] + m1[14] * m2[11];
	mat[11] = m1[3] * m2[8] + m1[7] * m2[9] + m1[11] * m2[10] + m1[15] * m2[11];
	mat[12] = m1[0] * m2[12] + m1[4] * m2[13] + m1[8] * m2[14] + m1[12] * m2[15];
	mat[13] = m1[1] * m2[12] + m1[5] * m2[13] + m1[9] * m2[14] + m1[13] * m2[15];
	mat[14] = m1[2] * m2[12] + m1[6] * m2[13] + m1[10] * m2[14] + m1[14] * m2[15];
	mat[15] = m1[3] * m2[12] + m1[7] * m2[13] + m1[11] * m2[14] + m1[15] * m2[15];
	memcpy(out, mat, sizeof mat);
}

static void mat4_identity(float *m)
{
	memset(m, 0, sizeof(float) * 16);
	m[0] = m[5] = m[10] = m[15] = 1.0f;
}

/* -[CCDirectorIOS setProjection:kCCDirectorProjection2D]: the projection
 * stack's identity multiplied by kmMat4OrthographicProjection(0, w, 0, h, -1024, 1024) */
static void set_projection(whaley *g)
{
	float left = 0, right = (float)(g->winSize.w / 1.0f), bottom = 0, top = (float)(g->winSize.h / 1.0f);
	float nearVal = -1024, farVal = 1024;
	float tx = -((right + left) / (right - left));
	float ty = -((top + bottom) / (top - bottom));
	float tz = -((farVal + nearVal) / (farVal - nearVal));
	float ortho[16], ident[16];
	mat4_identity(ortho);
	ortho[0] = 2 / (right - left);
	ortho[5] = 2 / (top - bottom);
	ortho[10] = -2 / (farVal - nearVal);
	ortho[12] = tx;
	ortho[13] = ty;
	ortho[14] = tz;
	mat4_identity(ident);
	mat4_multiply(g->projection, ident, ortho);
}

void wy_set_projection(whaley *g) { set_projection(g); }

wpt wy_convert_to_gl(whaley *g, wpt ui)
{
	float transform[16], inv[16], modelview[16];
	mat4_identity(modelview);
	mat4_multiply(transform, g->projection, modelview);    /* GLToClipTransform */
	memcpy(inv, transform, sizeof inv);
	if (!gaussj(inv)) return wp(0, 0);

	float zClip = transform[14] / transform[15];
	float cx = (float)(2.0 * ui.x / g->winSize.w - 1.0);
	float cy = (float)(1.0 - 2.0 * ui.y / g->winSize.h);
	float cz = zClip;

	/* kmVec3TransformCoord */
	float vx = cx * inv[0] + cy * inv[4] + cz * inv[8] + 1.0f * inv[12];
	float vy = cx * inv[1] + cy * inv[5] + cz * inv[9] + 1.0f * inv[13];
	float vw = cx * inv[3] + cy * inv[7] + cz * inv[11] + 1.0f * inv[15];
	return wp(vx / vw, vy / vw);
}

/* ======================================================================
 * CCDirector.m / CCDirectorIOS.m / CCTransition.m
 * ====================================================================== */

/* +[CCScene node] */
wn *wy_scene_node_new(whaley *g)
{
	wn *scene = wy_node_new(g, WN_SCENE);
	scene->ignoreAnchorPointForPosition = true;
	scene->anchorPoint = wp(0.5f, 0.5f);
	wy_set_content_size(scene, g->winSize);
	return scene;
}

static void draw_scene(whaley *g, double timestamp, bool haveLink);

/* -[CCDirectorDisplayLink startAnimation]: a new CADisplayLink that fires on
 * every (animation interval x 60)th refresh.  When the first callback of a
 * new link comes is up to iOS; here, as in the reference harness, it is the
 * next display refresh. */
static void start_animation(whaley *g)
{
	g->nextDeltaTimeZero = true;          /* [super startAnimation], whether or not it was animating */
	if (g->linkValid) return;             /* _isAnimating */
	g->linkInterval = (long)floor(g->animationInterval * 60.0f);
	if (g->linkInterval < 1) g->linkInterval = 1;
	g->linkCountdown = 0;
	g->linkValid = true;
}

/* -[CCDirectorDisplayLink stopAnimation] */
static void stop_animation(whaley *g)
{
	g->linkValid = false;
}

/* -[CCDirectorDisplayLink setAnimationInterval:] */
static void set_animation_interval(whaley *g, double interval)
{
	g->animationInterval = interval;
	if (g->linkValid) {                   /* if (_displayLink) */
		stop_animation(g);
		start_animation(g);
	}
}

/* -[CCDirectorIOS runWithScene:]: push the scene and draw one frame at
 * once; the display link starts when the view appears, right after. */
void wy_run_with_scene(whaley *g, wn *root)
{
	/* -pushScene: */
	g->sendCleanupToScene = false;
	wy_retain(root);
	g->sceneStackTop = root;
	g->nextScene = root;
	draw_scene(g, 0, false);
	/* -viewWillAppear: */
	g->animationInterval = 1.0 / 60;      /* [director_ setAnimationInterval:1.0/60] */
	start_animation(g);
}

/* -[CCDirector replaceScene:] */
void wy_replace_scene(whaley *g, wn *root)
{
	wn *old = g->sceneStackTop;
	g->sendCleanupToScene = true;
	wy_retain(root);
	g->sceneStackTop = root;
	wy_release(old);
	g->nextScene = root;                  /* a weak reference */
}

/* +[CCTransitionTurnOffTiles transitionWithDuration:scene:] */
wn *wy_transition_new(whaley *g, double duration, wn *in_root)
{
	wn *t = wy_scene_node_new(g);
	t->kind = WN_TRANSITION;
	t->trDuration = duration;
	t->inScene = in_root;
	wy_retain(t->inScene);
	t->outScene = g->runningScene;
	wy_retain(t->outScene);
	return t;
}

static void transition_finish(wn *t);
static void transition_set_new_scene(wn *t, double dt);

/* -[CCTransitionTurnOffTiles onEnter] */
static void transition_on_enter(wn *t)
{
	whaley *g = t->g;
	/* -[CCTransitionScene onEnter] */
	wy_resume_scheduler_and_actions(t);
	t->isRunning = true;
	g->dispatchEvents = false;
	wy_on_exit_transition_did_start(t->outScene);
	wy_on_enter(t->inScene);

	wsz s = g->winSize;
	float aspect = (float)(s.w / s.h);
	int x = (int)(12 * aspect);
	int y = 12;
	wy_run_action(t->outScene, wy_sequence3(wy_turn_off_tiles(t->trDuration, x, y),
	                                        wy_call_func(t, transition_finish),
	                                        wy_stop_grid()));
}

/* -[CCTransitionScene finish] */
static void transition_finish(wn *t)
{
	t->inScene->visible = true;
	wy_set_position(t->inScene, wp(0, 0));
	wy_set_scale(t->inScene, 1.0f);
	wy_set_rotation(t->inScene, 0.0f);
	t->outScene->visible = false;
	wy_set_position(t->outScene, wp(0, 0));
	wy_set_scale(t->outScene, 1.0f);
	wy_set_rotation(t->outScene, 0.0f);
	wy_schedule(t, transition_set_new_scene, 0);
}

/* -[CCTransitionScene setNewScene:] */
static void transition_set_new_scene(wn *t, double dt)
{
	whaley *g = t->g;
	(void)dt;
	wy_unschedule(t, transition_set_new_scene);
	t->trSendCleanup = g->sendCleanupToScene;
	wy_replace_scene(g, t->inScene);
	t->outScene->visible = true;
}

/* -[CCTransitionScene onExit] */
static void transition_on_exit(wn *t)
{
	whaley *g = t->g;
	wy_pause_scheduler_and_actions(t);
	t->isRunning = false;
	g->dispatchEvents = true;
	wy_on_exit(t->outScene);
	wy_on_enter_transition_did_finish(t->inScene);
}

/* -[CCTransitionScene cleanup] */
static void transition_cleanup(wn *t)
{
	wy_stop_all_actions(t);
	wy_unschedule_all(t);
	if (t->trSendCleanup) wy_cleanup(t->outScene);
}

/* -[CCDirector setNextScene] */
static void set_next_scene(whaley *g)
{
	bool runningIsTransition = g->runningScene && g->runningScene->kind == WN_TRANSITION;
	bool newIsTransition = g->nextScene->kind == WN_TRANSITION;

	if (!newIsTransition) {
		wy_on_exit_transition_did_start(g->runningScene);
		wy_on_exit(g->runningScene);
		if (g->sendCleanupToScene) wy_cleanup(g->runningScene);
	}

	/* A finished transition is deallocated here and takes the scene it
	 * replaced with it, if nothing else holds on to them. */
	wy_release(g->runningScene);

	g->runningScene = g->nextScene;
	wy_retain(g->runningScene);
	g->nextScene = NULL;

	if (!runningIsTransition) {
		wy_on_enter(g->runningScene);
		wy_on_enter_transition_did_finish(g->runningScene);
	}
}

/* -[CCDirector pause]: the animation interval becomes 1/4 s, which makes
 * CCDirectorDisplayLink throw its display link away and start a new one
 * that fires on every 15th refresh. */
void wy_director_pause(whaley *g)
{
	if (g->dirPaused) return;
	g->oldAnimationInterval = g->animationInterval;
	/* when paused, don't consume CPU */
	set_animation_interval(g, 1 / 4.0);
	g->dirPaused = true;
}

/* -[CCDirector resume] */
void wy_director_resume(whaley *g)
{
	if (!g->dirPaused) return;
	set_animation_interval(g, g->oldAnimationInterval);
	g->dirPaused = false;
	g->dt = 0;
}

/* ======================================================================
 * AppDelegate.m: what iOS tells the app about its life.  (The navigation
 * controller's visible view controller is always the director.)
 * ====================================================================== */

/* -applicationWillResignActive: */
void whaley_app_will_resign_active(whaley *g)
{
	wy_director_pause(g);
	wy_pool_drain(g);
}

/* -applicationDidBecomeActive: */
void whaley_app_did_become_active(whaley *g)
{
	wy_director_resume(g);
	wy_pool_drain(g);
}

/* -applicationDidEnterBackground: */
void whaley_app_did_enter_background(whaley *g)
{
	wy_gamestate_save(g);
	stop_animation(g);
	wy_pool_drain(g);
}

/* -applicationWillEnterForeground: */
void whaley_app_will_enter_foreground(whaley *g)
{
	start_animation(g);
	wy_pool_drain(g);
}

/* -applicationSignificantTimeChange: next delta time will be zero */
void whaley_app_significant_time_change(whaley *g)
{
	g->nextDeltaTimeZero = true;
}

/* -[CCDirectorIOS drawScene] with -[CCDirectorDisplayLink calculateDeltaTime] */
static void draw_scene(whaley *g, double timestamp, bool haveLink)
{
	if (g->nextDeltaTimeZero || g->lastDisplayTime == 0) {
		g->dt = 0;
		g->nextDeltaTimeZero = false;
	} else {
		g->dt = timestamp - g->lastDisplayTime;
		g->dt = WY_MAX(0, g->dt);
	}
	g->lastDisplayTime = haveLink ? timestamp : 0;

	if (!g->dirPaused) wy_scheduler_update(g, g->dt);

	if (g->nextScene) set_next_scene(g);

	wy_visit(g, g->runningScene);

	g->totalFrames++;
}

/* One display refresh: the display link fires or skips, then the event's
 * autorelease pool is drained. */
int whaley_vsync(whaley *g, double timestamp)
{
	int fired = 0;
	if (g->linkValid) {
		if (g->linkCountdown > 0) {
			g->linkCountdown--;
		} else {
			g->linkCountdown = g->linkInterval - 1;
			draw_scene(g, timestamp, true);
			fired = 1;
		}
	}
	g->nexternal = 0;
	wy_pool_drain(g);
	return fired;
}

double whaley_last_dt(const whaley *g) { return g->dt; }
unsigned long whaley_frame_count(const whaley *g) { return g->totalFrames; }

/* ======================================================================
 * CCSprite.m, CCLayer.m, CCLabelBMFont.m
 * ====================================================================== */

static wn *sprite_alloc(whaley *g)
{
	wn *s = wy_node_new(g, WN_SPRITE);
	s->anchorPoint = wp(0.5f, 0.5f);
	return s;
}

/* -setTextureRect:rotated:untrimmedSize: (the parts that outlive drawing) */
static void sprite_set_rect(wn *s, wrc rect, wsz untrimmed)
{
	wy_set_content_size(s, untrimmed);
	s->rect = rect;
}

wn *wy_sprite_new_file(whaley *g, int tex)
{
	if (tex < 0) return NULL;             /* the file is not in the bundle: +spriteWithFile: answers nil */
	wn *s = sprite_alloc(g);
	s->tex = tex;
	sprite_set_rect(s, wr(0, 0, wy_textures[tex].width, wy_textures[tex].height),
	                ws(wy_textures[tex].width, wy_textures[tex].height));
	return s;
}

void wy_sprite_set_frame(wn *s, int frame)
{
	const wy_frameinfo *f = &wy_frames[frame];
	s->unflippedOffset = wp(f->offset_x, f->offset_y);
	s->tex = f->tex;
	s->frame = frame;
	sprite_set_rect(s, wr(f->x, f->y, f->w, f->h), ws(f->original_w, f->original_h));
}

wn *wy_sprite_new_frame(whaley *g, int frame)
{
	wn *s = sprite_alloc(g);
	const wy_frameinfo *f = &wy_frames[frame];
	/* -initWithTexture:rect: then -setDisplayFrame: */
	s->tex = f->tex;
	sprite_set_rect(s, wr(f->x, f->y, f->w, f->h), ws(f->w, f->h));
	wy_sprite_set_frame(s, frame);
	return s;
}

wn *wy_layer_new(whaley *g)
{
	wn *l = wy_node_new(g, WN_LAYER);
	l->anchorPoint = wp(0.5f, 0.5f);
	wy_set_content_size(l, g->winSize);
	l->ignoreAnchorPointForPosition = true;
	return l;
}

/* +[CCLayerColor layerWithColor:width:height:] -- width and height are GLfloat */
wn *wy_layercolor_new(whaley *g, wc3 color, int alpha, float w, float h)
{
	wn *l = wy_layer_new(g);
	l->kind = WN_LAYERCOLOR;
	l->displayedColor = l->realColor = color;
	l->displayedOpacity = l->realOpacity = (uint8_t)alpha;
	wy_set_content_size(l, ws(w, h));
	return l;
}

static const wy_glyph *find_glyph(const wy_fontinfo *f, int c)
{
	for (int i = 0; i < f->nglyphs; i++)
		if (f->glyphs[i].id == c) return &f->glyphs[i];
	return NULL;
}

/* -[CCLabelBMFont createFontChars] */
static void label_create_font_chars(wn *label)
{
	const wy_fontinfo *font = &wy_fonts[label->font];
	long nextFontPositionX = 0, nextFontPositionY = 0;
	long longestLine = 0;
	unsigned long totalHeight = 0, quantityOfLines = 1;
	const char *string = label->string;
	size_t stringLen = string ? strlen(string) : 0;
	const wy_glyph *fontDef = NULL;
	wsz tmpSize = ws(0, 0);

	if (!stringLen) return;
	for (size_t i = 0; i < stringLen - 1; i++)
		if (string[i] == '\n') quantityOfLines++;
	totalHeight = (unsigned long)font->common_height * quantityOfLines;
	nextFontPositionY = -((long)font->common_height - (long)font->common_height * (long)quantityOfLines);

	for (size_t i = 0; i < stringLen; i++) {
		int c = (unsigned char)string[i];
		if (c == '\n') {
			nextFontPositionX = 0;
			nextFontPositionY -= font->common_height;
			continue;
		}
		const wy_glyph *gl = find_glyph(font, c);
		if (!gl) continue;
		fontDef = gl;
		wrc rect = wr(gl->x, gl->y, gl->width, gl->height);
		wn *fontChar = wy_child_by_tag(label, (long)i);
		if (fontChar) {
			fontChar->visible = true;
		} else {
			fontChar = sprite_alloc(label->g);
			fontChar->tex = font->tex;
			sprite_set_rect(fontChar, rect, rect.s);
			wy_add_child(label, fontChar, (long)i, (long)i);
			/* -updateDisplayedColor: / -updateDisplayedOpacity: with the label's */
			update_displayed_color(fontChar, label->displayedColor);
			update_displayed_opacity(fontChar, label->displayedOpacity);
		}
		sprite_set_rect(fontChar, rect, rect.s);
		long yOffset = font->common_height - gl->yoffset;
		wpt fontPos = wp((cgf)nextFontPositionX + gl->xoffset + rect.s.w * 0.5f + 0 /* kerning */,
		                 (cgf)nextFontPositionY + yOffset - rect.s.h * 0.5f * 1.0f);
		fontChar->position = fontPos;
		nextFontPositionX += gl->xadvance;
		if (longestLine < nextFontPositionX) longestLine = nextFontPositionX;
	}
	if (fontDef && fontDef->xadvance < fontDef->width)
		tmpSize.w = (cgf)(longestLine + fontDef->width - fontDef->xadvance);
	else
		tmpSize.w = (cgf)longestLine;
	tmpSize.h = (cgf)totalHeight;
	wy_set_content_size(label, tmpSize);
}

/* -setString:updateLabel: */
static void label_set_string_internal(wn *label, const char *s, bool update)
{
	char *copy = wy_strdup(s);
	if (!update) {
		wy_free(label->string);
		label->string = copy;
	} else {
		wy_free(label->initialString);
		label->initialString = copy;
	}
	for (int i = 0; i < label->nkids; i++) label->kids[i]->visible = false;
	label_create_font_chars(label);
	if (update) {
		/* -updateLabel: the label has automatic width and left alignment */
		label_set_string_internal(label, label->initialString, false);
	}
}

void wy_label_set_string(wn *label, const char *string)
{
	label_set_string_internal(label, string, true);
}

/* +[CCLabelBMFont labelWithString:fntFile:] */
wn *wy_label_new(whaley *g, const char *string, int font)
{
	wn *l = wy_node_new(g, WN_LABEL);
	l->font = font;
	l->tex = wy_fonts[font].tex;
	l->cascadeOpacity = true;
	l->cascadeColor = true;
	l->anchorPoint = wp(0.5f, 0.5f);
	wy_label_set_string(l, string);
	return l;
}

/* ======================================================================
 * teardown
 * ====================================================================== */

static void act_free_tree(wact *a)
{
	if (!a) return;
	act_free_tree(a->a[0]);
	act_free_tree(a->a[1]);
	wy_free(a);
}

/* Frees everything the engine holds without running any more game code. */
void wy_engine_destroy(whaley *g)
{
	wy_pool_drain(g);
	for (wy_am_entry *e = g->amTargets, *next; e; e = next) {
		next = e->next;
		for (unsigned i = 0; i < e->nactions; i++) act_free_tree(e->actions[i]);
		wy_free(e->actions);
		wy_free(e);
	}
	for (wy_tm_entry *e = g->timers, *next; e; e = next) {
		next = e->next;
		for (unsigned i = 0; i < e->ntimers; i++) wy_free(e->timers[i]);
		wy_free(e->timers);
		wy_free(e);
	}
	for (wy_upd_entry *u = g->updates, *next; u; u = next) {
		next = u->next;
		wy_free(u);
	}
	for (int i = 0; i < g->nhandlers; i++) wy_free(g->handlers[i]);
	while (g->allNodes) node_free(g->allNodes);
	wy_free(g->pool);
}
