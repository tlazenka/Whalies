/*
 * Whaley portable core -- internal declarations.
 *
 * The core is a line-for-line port of the original Objective-C game
 * (Objective-C/Whaley2010/Game) together with the small part of cocos2d-iphone 2.2
 * that its behaviour depends on: the node tree, the scheduler, the action manager and
 * the handful of actions, the targeted touch dispatcher and the director's
 * frame loop.  Names of original classes, methods and files are quoted
 * throughout so that each piece can be checked against its source.
 *
 * Numeric model: the 64-bit iOS build.  CGFloat and ccTime are double,
 * NSInteger is 64-bit, BOOL is a real boolean.  Wherever the original
 * stores or computes in float (CCNode's scale and rotation, the transform
 * used for touch conversion, kazmath) the port does too, so results are
 * bit-identical.  Build with -ffp-contract=off.
 */
#ifndef WY_INTERNAL_H
#define WY_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "whaley.h"
#include "wy_data.h"

typedef double cgf;                               /* CGFloat */
typedef struct { cgf x, y; } wpt;                 /* CGPoint */
typedef struct { cgf w, h; } wsz;                 /* CGSize */
typedef struct { wpt o; wsz s; } wrc;             /* CGRect */
typedef struct { uint8_t r, g, b; } wc3;          /* ccColor3B */
typedef struct { cgf a, b, c, d, tx, ty; } waff;  /* CGAffineTransform */

static inline wpt wp(cgf x, cgf y) { wpt p; p.x = x; p.y = y; return p; }
static inline wsz ws(cgf w, cgf h) { wsz s; s.w = w; s.h = h; return s; }
static inline wrc wr(cgf x, cgf y, cgf w, cgf h) { wrc r; r.o.x = x; r.o.y = y; r.s.w = w; r.s.h = h; return r; }
static inline wc3 wc(int r, int g, int b) { wc3 c; c.r = (uint8_t)r; c.g = (uint8_t)g; c.b = (uint8_t)b; return c; }

#define WY_MAX(a, b) ((a) < (b) ? (b) : (a))      /* Foundation's MAX */
#define WY_MIN(a, b) ((a) < (b) ? (a) : (b))      /* Foundation's MIN */
#define WY_FLT_EPSILON 1.1920928955078125e-07f

typedef struct wn wn;             /* a node */
typedef struct wact wact;         /* an action */

/* ------------------------------------------------------------------
 * nodes (CCNode and the subclasses the game instantiates)
 * ------------------------------------------------------------------ */

enum {
	WN_NODE,           /* CCNode */
	WN_SCENE,          /* CCScene */
	WN_LAYER,          /* CCLayer */
	WN_LAYERCOLOR,     /* CCLayerColor */
	WN_SPRITE,         /* CCSprite */
	WN_BATCH,          /* CCSpriteBatchNode */
	WN_LABEL,          /* CCLabelBMFont */
	WN_TILEMAP,        /* CCTMXTiledMap (with its visible Background layer) */
	WN_PARTICLES,      /* CCParticleSystemQuad */
	WN_TRANSITION      /* CCTransitionTurnOffTiles */
};

/* which original class a node stands for (for dumps and touch routing) */
enum {
	WC_NONE,
	WC_MENU, WC_GAME, WC_HUD, WC_WIN,
	WC_PLAYER, WC_PROJECTILE, WC_HAZARD, WC_COLLECTIBLE, WC_GOAL
};

typedef struct {
	bool (*began)(wn *self, wpt ui);      /* ccTouchBegan:  (view point of the touch) */
	void (*moved)(wn *self, wpt ui);      /* ccTouchMoved: */
	void (*ended)(wn *self, wpt ui);      /* ccTouchEnded: */
} wy_touch_vt;

struct wn {
	whaley *g;
	uint8_t kind, cls;
	uint8_t role;                 /* WHALEY_ROLE_*, for the draw list */
	int roleIndex;
	int levelScene;               /* a level's CCScene: its number (whaley_level_view.scene) */

	/* NSObject.  The original is manually reference counted and two of its
	 * -dealloc methods stop sounds, so when an object dies is part of the
	 * behaviour.  Every retain and release of the original is mirrored. */
	int rc;
	bool dead;                    /* -dealloc has run; the memory goes at the end of the event */
	int serial;                   /* scenes: number in state dumps, -1 until first dumped */

	/* CCNode */
	float rotationX, rotationY, scaleX, scaleY;
	wpt position, anchorPoint, anchorPointInPoints;
	wsz contentSize;
	bool isRunning, visible, ignoreAnchorPointForPosition, isReorderChildDirty;
	long zOrder, tag;
	unsigned long orderOfArrival;
	wn *parent;
	wn **kids;
	int nkids, capkids;

	/* CCRGBAProtocol (sprites, colour layers, labels) */
	uint8_t realOpacity, displayedOpacity;
	wc3 realColor, displayedColor;
	bool cascadeColor, cascadeOpacity;

	/* CCLayer */
	bool touchEnabled;
	const wy_touch_vt *touch;

	/* CCSprite */
	int tex;               /* WY_TEX_*, -1 for none */
	int frame;             /* WY_FRAME_* being displayed, -1 when not from a sheet */
	wrc rect;              /* texture rectangle */
	wpt unflippedOffset;   /* _unflippedOffsetPositionFromCenter */
	bool flipX, flipY;
	bool additive;         /* blend additively (particle systems) */

	/* CCLabelBMFont */
	int font;
	char *string, *initialString;

	/* CCTMXTiledMap */
	const wy_levelinfo *level;

	/* CCTransitionScene */
	wn *inScene, *outScene;
	double trDuration;
	bool trSendCleanup;

	/* CCGridBase / CCTurnOffTiles on a scene (drawing only) */
	bool gridActive;              /* drawn through the tile grid */
	int gridCols, gridRows;
	int gridTilesOff;             /* tiles switched off so far */
	int *gridOrder;               /* shuffled tile order */

	/* scheduler / action manager entries keyed by this node */
	struct wy_am_entry *am;
	struct wy_tm_entry *tm;
	struct wy_upd_entry *upd;

	void *data;                   /* class data: wy_player, wy_game, ... */
	void (*on_dealloc)(wn *self); /* the subclass's -dealloc, before [super dealloc] */
	void (*on_free)(wn *self);    /* releases what `data` owns when the memory goes */
	wn *all_prev, *all_next;      /* every node of the instance */
	wn *grave_next;
};

wn *wy_node_new(whaley *g, int kind);                      /* [[[Class alloc] init] autorelease] */
void wy_retain(wn *n);
void wy_release(wn *n);
void wy_pool_drain(whaley *g);                             /* end of an event: the autorelease pool goes */
void wy_set_position(wn *n, wpt p);
void wy_set_anchor(wn *n, wpt a);
void wy_set_content_size(wn *n, wsz s);
void wy_set_scale(wn *n, float s);
void wy_set_rotation(wn *n, float r);
void wy_set_opacity(wn *n, int opacity);
void wy_set_color(wn *n, wc3 c);
void wy_add_child(wn *parent, wn *child, long z, long tag);
void wy_add_child0(wn *parent, wn *child);                 /* -addChild: */
void wy_remove_child(wn *parent, wn *child, bool cleanup);
wn *wy_child_by_tag(wn *parent, long tag);
void wy_on_enter(wn *n);
void wy_on_enter_transition_did_finish(wn *n);
void wy_on_exit_transition_did_start(wn *n);
void wy_on_exit(wn *n);
void wy_cleanup(wn *n);
void wy_set_touch_enabled(wn *layer, bool enabled);
void wy_pause_scheduler_and_actions(wn *n);
void wy_resume_scheduler_and_actions(wn *n);
wpt wy_convert_to_node_space(wn *n, wpt world);
wpt wy_convert_to_world_space(wn *n, wpt node);

wn *wy_sprite_new_file(whaley *g, int tex);                 /* +spriteWithFile: */
wn *wy_sprite_new_frame(whaley *g, int frame);              /* +spriteWithSpriteFrameName: */
void wy_sprite_set_frame(wn *s, int frame);                 /* -setDisplayFrame: */
wn *wy_scene_node_new(whaley *g);                           /* +[CCScene node] */
wn *wy_layer_new(whaley *g);
wn *wy_layercolor_new(whaley *g, wc3 color, int alpha, float w, float h);
wn *wy_label_new(whaley *g, const char *string, int font);
waff wy_node_to_parent(const wn *n);                        /* -nodeToParentTransform */
waff wy_aff_concat(waff t1, waff t2);
void wy_sort_all_children(wn *n);                           /* -sortAllChildren */
void wy_label_set_string(wn *label, const char *string);

/* ------------------------------------------------------------------
 * scheduler (CCScheduler) and action manager (CCActionManager)
 * ------------------------------------------------------------------ */

typedef void (*wy_tick_fn)(wn *target, double dt);
typedef void (*wy_call_fn)(wn *callback_target, wn *sender);

void wy_schedule(wn *n, wy_tick_fn fn, double interval);    /* -schedule: / -schedule:interval: */
void wy_unschedule(wn *n, wy_tick_fn fn);
void wy_unschedule_all(wn *n);
void wy_schedule_update(wn *n, long priority, wy_tick_fn fn);   /* -scheduleUpdateWithPriority: */
void wy_unschedule_update(wn *n);
void wy_scheduler_update(whaley *g, double dt);

enum {
	WA_SEQUENCE, WA_REPEAT_FOREVER, WA_DELAY, WA_ROTATE_BY, WA_MOVE_TO, WA_SCALE_TO,
	WA_FADE_IN, WA_FADE_OUT, WA_FADE_TO, WA_ANIMATE, WA_CALLFUNC, WA_CALLFUNC_N,
	WA_TURN_OFF_TILES, WA_STOP_GRID
};

wact *wy_delay(double d);
wact *wy_rotate_by(double d, float angle);
wact *wy_move_to(double d, wpt p);
wact *wy_scale_to(double d, float s);
wact *wy_fade_in(double d);
wact *wy_fade_out(double d);
wact *wy_fade_to(double d, int opacity);
wact *wy_animate(const int *frames, int n, float delay);
wact *wy_call_func(wn *target, void (*fn)(wn *target));
wact *wy_call_func_n(wn *target, wy_call_fn fn);
wact *wy_sequence2(wact *one, wact *two);
wact *wy_sequence3(wact *a, wact *b, wact *c);
wact *wy_repeat_forever(wact *inner);
wact *wy_turn_off_tiles(double d, int cols, int rows);
wact *wy_stop_grid(void);
void wy_run_action(wn *n, wact *a);                          /* -runAction: */
void wy_stop_all_actions(wn *n);
void wy_rescale(wn *n, float s);                             /* not in cocos2d: this is its scale now, or what it is on its way to */

/* ------------------------------------------------------------------
 * director, touch dispatch, events
 * ------------------------------------------------------------------ */

void wy_run_with_scene(whaley *g, wn *root);                 /* -runWithScene: */
void wy_replace_scene(whaley *g, wn *root);                  /* -replaceScene: */
wn *wy_transition_new(whaley *g, double duration, wn *in_root);   /* +[CCTransitionTurnOffTiles transitionWithDuration:scene:] */
void wy_director_pause(whaley *g);
void wy_director_resume(whaley *g);
wpt wy_convert_to_gl(whaley *g, wpt ui);                     /* -[CCDirectorIOS convertToGL:] */
void wy_touch_add(wn *layer);                                /* addTargetedDelegate:priority:0 swallowsTouches:YES */
void wy_touch_remove(wn *layer);

long wy_random(whaley *g);                                   /* random(), unseeded */
int wy_rand(whaley *g);                                      /* rand(), visual effects only */
void wy_srand(whaley *g, unsigned seed);

void wy_emit(whaley *g, int type, int id, int arg, double value);

/* sounds: one "source" per -soundSourceForFile: call */
int wy_sound_source(whaley *g, int file);
void wy_sound_set_gain(whaley *g, int source, float gain);
void wy_sound_play(whaley *g, int source);
void wy_sound_play_if_idle(whaley *g, int source);           /* if (!s.isPlaying) [s play]; */
void wy_sound_stop(whaley *g, int source);
void wy_sound_free(whaley *g, int source);                   /* the CDSoundSource is released */

float wy_sinf(float x);                                      /* wy_trig.c: the same answer on every platform */
float wy_cosf(float x);

void *wy_alloc(size_t n);                                    /* wy_memory.c: zeroed; aborts on failure */
void *wy_resize(void *p, size_t n);                          /* as realloc(), and aborts on failure */
void wy_free(void *p);
char *wy_strdup(const char *s);

/* ------------------------------------------------------------------
 * the game itself
 * ------------------------------------------------------------------ */

/* Level.h */
enum { WY_NORMAL_BUBBLE = 0, WY_EXTRA_BOUNCE = 1, WY_INFINITE_BUBBLE = 2 };
#define WY_MAX_NUM_LEVELS 101
#define WY_MAX_COINS 128

typedef struct {                  /* Score */
	long bestBubblesUsed, bestCollectiblesCaptured;
	cgf bestTime;
	long highScore;
} wy_score;

typedef struct {                  /* Level */
	long num, checkpointIndex, bubblesUsed;
	cgf totalTime;
	long totalCollectibles;
	cgf levelImageRotation;
	long gameMode;
	int ncaptured;
	int captured[WY_MAX_COINS * 4];       /* collectiblesCaptured, with repeats as in the original */
	wy_score scores[3];
} wy_level;

typedef struct {                  /* GameState */
	long levelsAchieved;
	bool hasExtraBounce, transparentCredits;
	bool titleTransparent[10];            /* transparentGameTitleCharacters: NSNull (false) or a number (true) */
	wy_level levels[WY_MAX_NUM_LEVELS];
} wy_gamestate;

void wy_gamestate_init(whaley *g);        /* +[GameState loadGameStateFromFile] */
void wy_gamestate_save(whaley *g);        /* +[GameState saveGameStateToFile] */
bool wy_gamestate_load(wy_gamestate *gs, const void *data, size_t size);   /* wy_save.c */
cgf wy_random_level_image_angle(whaley *g);

wn *wy_game_scene(whaley *g, wy_level *level, long gameMode);    /* +[Whaley scene:withGameMode:] */
wn *wy_menu_scene(whaley *g, bool firstLaunch);                  /* +[MainMenu initWithLevelsAchieved:] */

void wy_set_projection(whaley *g);                           /* -[CCDirectorIOS setProjection:] */

/* drawing (wy_render.c) */
void wy_visit(whaley *g, wn *root);                          /* [_runningScene visit]: rebuilds the draw list */

void wy_random_init(whaley *g);
void wy_engine_destroy(whaley *g);

/* ------------------------------------------------------------------
 * the instance
 * ------------------------------------------------------------------ */

typedef struct wy_handler {       /* CCTargetedTouchHandler */
	int rc;
	wn *delegate;                 /* retained */
	long priority;
	bool claimed;                 /* claimedTouches contains the current touch */
	long claimedTouch;            /* serial of the touch it claimed */
} wy_handler;

typedef struct {                  /* an entry of the autorelease pool */
	uint8_t type;
	void *p;
} wy_pool_entry;

#define WY_MAX_HANDLERS 16
#define WY_MAX_EVENTS 256

struct whaley {
	whaley_config cfg;
	wsz winSize;
	bool isiPhone5;
	bool invincible;
	int world[WHALEY_WORLD_COUNT];        /* the sizes that the rules go by */
	bool embedded;
	whaley_external_bubble *external;
	int nexternal, capexternal;
	whaley_mover mover;                   /* NULL: the game moves the whale itself */
	void *moverContext;
	int nextLevelScene, drawnScene;       /* numbers for level scenes; the one being visited */

	/* CCDirector */
	wn *runningScene, *nextScene;
	wn *sceneStackTop;                    /* _scenesStack never holds more than one scene here */
	bool sendCleanupToScene;
	bool dirPaused, nextDeltaTimeZero;
	double lastDisplayTime, dt;
	unsigned long totalFrames;
	unsigned long globalOrderOfArrival;
	float projection[16];

	/* CADisplayLink as CCDirectorDisplayLink drives it */
	double animationInterval, oldAnimationInterval;
	long linkInterval, linkCountdown;
	bool linkValid;                       /* there is a display link: the director is animating */

	/* CCScheduler */
	struct wy_upd_entry *updates;         /* priority lists flattened: sorted by priority, then arrival */
	struct wy_tm_entry *timers, *timersTail;
	struct wy_tm_entry *currentTimerTarget;
	bool currentTimerTargetSalvaged;
	bool updateHashLocked;

	/* CCActionManager */
	struct wy_am_entry *amTargets, *amTail;
	struct wy_am_entry *amCurrent;
	bool amCurrentSalvaged;

	/* CCTouchDispatcher */
	wy_handler *handlers[WY_MAX_HANDLERS];
	int nhandlers;
	bool tdLocked, tdToAdd, tdToRemove, dispatchEvents;
	wy_handler *tdAdd[WY_MAX_HANDLERS];
	int ntdAdd;
	wn *tdRemove[WY_MAX_HANDLERS];
	int ntdRemove;
	bool touchDown;
	long touchSerial;
	wpt touchLocation;                    /* current view location of the finger */
	wpt prevTouchLocation;                /* where the touch before this one was last seen */

	/* random() */
	int32_t rndState[31];
	int rndF, rndR;
	unsigned long rndCalls;
	unsigned long randState;

	/* memory management */
	wy_pool_entry *pool;
	int npool, cappool;
	wn *allNodes;
	wn *graveyard;
	int nextSceneSerial;

	/* outputs */
	whaley_event events[WY_MAX_EVENTS];
	int nevents, eventRead;
	int nextSoundSource;
	whaley_draw *draws;
	int ndraws, capdraws;
	unsigned char **gridFlags;            /* tile flags the draw list points at */
	int ngridFlags, capgridFlags;

	wy_gamestate gs;
	char *saveData;                       /* what the last +saveGameStateToFile wrote */
	size_t saveSize, saveCap;
};

#endif
