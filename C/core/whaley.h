/*
 * Whaley -- portable game core.
 *
 * Plain C99 with no dependency beyond the C library's memory and string
 * functions: no graphics, audio, file or clock access.  A front end (the
 * raylib one in this repository, or SpriteKit, or anything else) drives it:
 *
 *     whaley *g = whaley_create(&cfg);
 *     every display refresh (60 Hz):
 *         whaley_touch_began / moved / ended (g, ...)   as input arrives
 *         whaley_vsync(g, timestamp);
 *         draw   whaley_draw_list(g, &n)
 *         handle whaley_poll_event(g, &ev)               sounds, music, saving
 *
 * The core reproduces the original iOS game exactly: given the same touches
 * and refresh timestamps, its state matches the original's on every frame
 * (64-bit build, 320x568-point screen).  tests/replay.c holds it to that.
 */
#ifndef WHALEY_H
#define WHALEY_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct whaley whaley;

/* The canonical length of one refresh of a 60 Hz display: 1/60 s rounded to
 * single precision.  Every multiple of it, and every difference between two
 * multiples, is exact in double precision, so a game stepped with
 * timestamps n * WHALEY_FRAME_TIME sees the same frame time on every frame.
 * The recorded traces use these timestamps. */
#define WHALEY_FRAME_TIME ((double)(1.0f / 60.0f))

typedef struct {
	int screen_width, screen_height;   /* points, portrait; 0 means 320 x 568 */
	/* Where the game starts.  0 (or anything but 1..6): where the app
	 * starts, at the main menu.  1..6: inside that level with game mode
	 * start_mode, the menu skipped (demos, tests). */
	int start_level;
	int start_mode;                    /* WHALEY_MODE_* */
	/* The saved game to continue from: the bytes whaley_save_data() gave an
	 * earlier run, or NULL and 0 on a fresh install.  Bytes the game did
	 * not write count as no save.  The buffer is not needed after
	 * whaley_create() returns. */
	const void *save_data;
	size_t save_size;
	/* The names of the six levels, or NULL for the ones of 2010, which are
	 * in the recorded traces.  Four paintings were replaced since;
	 * whaley_current_titles has the names that go with today's.  The
	 * strings are not copied. */
	const char *const *titles;
} whaley_config;

extern const char *const whaley_current_titles[6];

/* The original's NormalBubble, ExtraBounce and InfiniteBubble: two bounces
 * per bubble; three, and a bubble straight below the whale sends it straight
 * up; the third only selects another score slot. */
enum { WHALEY_MODE_NORMAL = 0, WHALEY_MODE_EXTRA_BOUNCE = 1, WHALEY_MODE_INFINITE = 2 };

whaley *whaley_create(const whaley_config *cfg);
void whaley_destroy(whaley *g);

/* A host owns the controls and draws its bubbles. Start in a level (1 by
 * default), without the menu, HUD or score screen. Death restarts at the
 * last checkpoint; a win stays on the level until the host moves on. */
whaley *whaley_create_embedded(const whaley_config *cfg);
/* The host moves on: a level (1..6) from its beginning, after the change of
 * scene that the game has between its own. */
void whaley_start_level(whaley *g, int level);

/* The host's bubbles for the next refresh only, copied here. Centres are
 * screen points from the bottom left. A bubble being moved only spends a
 * use on a jump, and a fixed one never does: it lasts for as long as the
 * host holds it there. Read the resulting contacts in whaley_level_views(). */
typedef struct {
	int id;
	double x, y, diameter;
	int remaining_uses, moved, fixed;
} whaley_external_bubble;
void whaley_set_external_bubbles(whaley *g, const whaley_external_bubble *bubbles, int count);

/* One refresh of a 60 Hz display.  `timestamp` is the refresh's time in
 * seconds on any monotonic clock that never reads zero (the original uses
 * CADisplayLink's timestamp).  For a fixed step pass n * WHALEY_FRAME_TIME,
 * n = 1, 2, ...
 *
 * Returns 1 if the game drew a frame for this refresh and 0 if it skipped
 * it: like the original, a paused game only redraws on every 15th refresh.
 * The draw list is unchanged after a skipped refresh. */
int whaley_vsync(whaley *g, double timestamp);

/* Single-finger touch input in view points, origin at the top-left corner,
 * exactly as UIKit reports it.  Begin a new touch only after the previous
 * one ended or was cancelled. */
void whaley_touch_began(whaley *g, double x, double y);
void whaley_touch_moved(whaley *g, double x, double y);
void whaley_touch_ended(whaley *g);
void whaley_touch_cancelled(whaley *g);

/* ---- the app's life -----------------------------------------------------
 * What iOS tells an app, for platforms that have the like.  The original
 * - on resigning active (a call, the notification centre, the home button)
 *   freezes: no game time passes and it redraws on every 15th refresh only;
 * - on entering the background saves the game and stops drawing altogether:
 *   whaley_vsync() returns 0 until the foreground call;
 * - after a significant time change (and after every return to the
 *   foreground) gives its next frame a frame time of zero.
 * iOS cancels a touch in progress when the app resigns; so should the caller.
 * A front end without such events never calls these. */
void whaley_app_will_resign_active(whaley *g);
void whaley_app_did_become_active(whaley *g);
void whaley_app_did_enter_background(whaley *g);
void whaley_app_will_enter_foreground(whaley *g);
void whaley_app_significant_time_change(whaley *g);

/* An extra the original does not have: flames do nothing to the whale while
 * this is on.  Off at first, and then the game is the original's. */
void whaley_set_invincible(whaley *g, int on);
int whaley_invincible(const whaley *g);

/* ---- the sizes in the game's world ---------------------------------------
 * How large a bubble is, and where things meet: a hitbox is a little less than what there is to see.  At first they are the original's, and
 * then the game is, too.  Somebody who makes the game can change them, in whole points, and a change counts at once.
 *
 * A hitbox is given by how far it goes beyond the edge of what is seen, and less than 0 is inside of that. */
enum {
	WHALEY_WORLD_BUBBLE_SIZE,      /* how wide a bubble is, */
	WHALEY_WORLD_BUBBLE_EXPANDED,  /* and while a finger has hold of it */
	WHALEY_WORLD_BUBBLE_REACH,     /* A finger takes hold of it from so far beside it. */
	WHALEY_WORLD_BUBBLE_HITBOX,    /* for the whale, */
	WHALEY_WORLD_COIN_HITBOX,      /* likewise, */
	WHALEY_WORLD_FLAME_HITBOX,
	WHALEY_WORLD_WHALE_SIDES,      /* and of the whale: to the left and the right, */
	WHALEY_WORLD_WHALE_ENDS,       /* above and below, */
	WHALEY_WORLD_WHALE_FLAMES,     /* and for flames all around */
	WHALEY_WORLD_COUNT
};
typedef struct {
	const char *name;              /* "bubble.size": what it is of, and what it is */
	int original, least, most;
} whaley_world_size;
const whaley_world_size *whaley_world_info(int which);         /* NULL if there is none of that number */
int whaley_world_find(const char *name);                       /* its number, or -1 */
int whaley_world(const whaley *g, int which);
void whaley_set_world(whaley *g, int which, int points);       /* or as near to that as it can be */

/* ---- drawing ---------------------------------------------------------
 * After every drawn frame the core holds the list of things the original
 * drew for it, back to front. */

enum {
	WHALEY_DRAW_QUAD,          /* textured quad */
	WHALEY_DRAW_RECT,          /* solid colour quad */
	WHALEY_DRAW_TILEMAP,       /* a level's background tile layer, painted with `texture` */
	/* What lies between GRID_BEGIN and GRID_END (a whole scene during a
	 * scene change) is cut into grid_cols x grid_rows equal screen tiles,
	 * and only the tiles whose grid_on flag is set are shown. */
	WHALEY_DRAW_GRID_BEGIN,
	WHALEY_DRAW_GRID_END
};

/* What a thing in the list is, where a front end may want to show it another
 * way (presentation/whaley_look.c does).  Drawing the list as it is needs
 * none of this. */
enum {
	WHALEY_ROLE_NONE,
	WHALEY_ROLE_PAINTING,      /* behind a level */
	WHALEY_ROLE_TILES,         /* a level's tiles: the TILEMAP */
	WHALEY_ROLE_WHALE,         /* role_index: the frame of its animation, 0 to 2 */
	WHALEY_ROLE_FLAME,         /* role_index: which one */
	WHALEY_ROLE_SPOUT,
	WHALEY_ROLE_SCANLINES,     /* over a level */
	WHALEY_ROLE_WATER,         /* the tint over a level under water */
	WHALEY_ROLE_TITLE_BUBBLE   /* beside the title of a finished game */
};

typedef struct {
	int type;
	int texture;               /* index for whaley_texture_file(); -1 for none */
	float src_x, src_y, src_w, src_h;   /* texture rectangle in pixels, origin top-left */
	int flip_x, flip_y;
	/* The quad covers (x, y)-(x + w, y + h) in the node's own space; the
	 * affine transform maps that to screen points with the origin at the
	 * BOTTOM-left (OpenGL convention):  X = a*x + c*y + tx,  Y = b*x + d*y + ty */
	float x, y, w, h;
	double a, b, c, d, tx, ty;
	/* Every texel is multiplied by this colour and opacity (each 0..255)
	 * and alpha-blended over what is already there. */
	unsigned char red, green, blue, alpha;
	/* Set for the dust particles of the menu, which the original adds to
	 * the picture with OpenGL's (SRC_ALPHA, ONE) on premultiplied colour:
	 *   result = destination + texel.rgb * colour * (texel.alpha * opacity)^2 */
	int additive;
	int level;                 /* TILEMAP: index for whaley_level_tilemap() */
	int role, role_index;      /* WHALEY_ROLE_* */
	int scene;                 /* the level scene it belongs to (whaley_level_view.scene), 0 for the menu's things */
	int grid_cols, grid_rows;  /* GRID_BEGIN: grid size ... */
	const unsigned char *grid_on;       /* ... and a flag per tile: tile (col, row) is grid_on[col * grid_rows + row], row 0 at the bottom of the screen */
} whaley_draw;

const whaley_draw *whaley_draw_list(const whaley *g, int *count);
int whaley_screen_width(const whaley *g);
int whaley_screen_height(const whaley *g);

int whaley_texture_count(void);
const char *whaley_texture_file(int texture);      /* its file in Assets */
void whaley_texture_size(int texture, int *width, int *height);

/* The character that a quad shows, if it is a letter of one of the game's fonts, and 0 if it is anything else. */
int whaley_draw_letter(const whaley_draw *d);

/* A level's background tile layer, for WHALEY_DRAW_TILEMAP. */
typedef struct {
	int map_w, map_h, tile_w, tile_h;
	const unsigned char *tiles;        /* map_w * map_h global tile ids, row 0 at the top; 0 = empty */
	int texture, first_gid, spacing, margin;
	/* What the game itself goes by: the ids of walls and of ground in a layer of the same size. */
	const unsigned char *meta;
	int wall, ground;
} whaley_tilemap;
void whaley_level_tilemap(int level, whaley_tilemap *out);

/* ---- looking on ---------------------------------------------------------
 * What goes on in the levels on screen, for a front end that shows more than
 * the original does.  Reading it changes nothing.  Positions are points of
 * the level's map, origin at the bottom left. */

enum { WHALEY_GROUNDED, WHALEY_JUMPING_UP, WHALEY_JUMPING_DOWN, WHALEY_FALLING };

typedef struct { double x, y; int active; } whaley_flame_view;          /* its centre */
typedef struct { double x, y; int id; } whaley_coin_view;               /* its centre */
/* Its centre again.  A finger that takes hold of a bubble makes it swell from a radius of 22 to 64; `bounces` is how often
 * the whale can still jump off it. */
typedef struct { double x, y, radius; int id, held, bounces; } whaley_bubble_view;
/* Where a thing is met: a rectangle, or a circle that is just as wide.  The whale has one for flames, and one for all else; a bubble has one
 * for the whale, and one for a finger. */
enum { WHALEY_MEETS_WHALE, WHALEY_MEETS_WHALE_FLAMES, WHALEY_MEETS_BUBBLE, WHALEY_MEETS_FINGER, WHALEY_MEETS_COIN, WHALEY_MEETS_FLAME };
typedef struct {
	int meets;                 /* one of these */
	int index;                 /* which bubble, coin or flame of the level's view */
	int round;
	double x, y, w, h;         /* its corner at the bottom left, and how wide and high it is */
} whaley_hitbox;
/* the whale met a bubble: from which side (-1: it was left of it) and whether it jumped off it */
typedef struct {
	int bubble, side, jumped;
	int external;              /* bubble is the host's id instead of a level bubble's */
	int remaining_uses, popped;
} whaley_contact;

typedef struct {
	int scene;                 /* a number of its own for each level scene, from 1 on */
	int level;                 /* index for whaley_level_tilemap() */
	int number;                /* level number, 1..6 */
	double game_time;          /* elapsed level time, including previous attempts */
	long taken, used, score;   /* likewise: coins, bubbles, and the points that they come to with the time */
	double layer_x, layer_y;   /* add to map positions to get screen points from bottom left */
	unsigned long updates;     /* how many times its rules have run; a paused level stands still */
	double seconds;            /* the time the last of those was given */
	double x, y;               /* the whale's centre */
	int air_mode, facing_left, dead, won, paused;
	int mode;                  /* WHALEY_MODE_* */
	int middle;                /* a finger close to the whale's middle puts a bubble right under it */
	int nflames, ncoins, nbubbles;
	const whaley_flame_view *flames;
	const whaley_coin_view *coins;     /* those still there */
	const whaley_bubble_view *bubbles; /* likewise, the oldest first */
	/* in the last update: */
	int ncontacts, coins_taken;
	const whaley_contact *contacts;
} whaley_level_view;

/* Fills in up to `max` views, one per level on screen (two while one level
 * follows another), and returns how many there are.  What they point at is
 * good until the next call that takes the game. */
int whaley_level_views(whaley *g, whaley_level_view *views, int max);

/* The hitboxes of everything in such a level. Fills in up to `max`, and returns how many there are. */
int whaley_hitboxes(const whaley *g, const whaley_level_view *v, whaley_hitbox *boxes, int max);

/* ---- a game's memory ----------------------------------------------------
 * comes from malloc(). While a region is in use it comes from there, and what was in it can be put back, to the same place. So a game that
 * has all of its memory in one can go back to a moment before, and on from there:
 *
 *     whaley_region *r = whaley_region_create(WHALEY_REGION);
 *     whaley_region_use(r);                          before everything that takes the game, or its look,
 *     whaley *g = whaley_create(&cfg);
 *     whaley_region_use(NULL);                       and after it, for whatever else uses malloc() through here
 *     const void *now = whaley_region_memory(r, &size);              size bytes to be copied somewhere,
 *     whaley_region_put_back(r, copy, size);         and g is again as it was then
 *
 * With the region all that is in it is gone, and whaley_destroy() isn't needed. One thread. */

typedef struct whaley_region whaley_region;
#define WHALEY_REGION ((size_t)24 << 20)               /* more than a game and its look have ever needed */
whaley_region *whaley_region_create(size_t size);      /* NULL if there isn't so much memory */
void whaley_region_destroy(whaley_region *r);
void whaley_region_use(whaley_region *r);              /* or NULL, as at first */
const void *whaley_region_memory(const whaley_region *r, size_t *size);
void whaley_region_put_back(whaley_region *r, const void *memory, size_t size);
void *whaley_memory(void *old, size_t size);           /* realloc() from there, and with a size of 0 free() */

/* ---- somebody else moves the whale --------------------------------------
 * In every update of a level the game sees whether a flame burns the whale,
 * moves the whale, and then lets it meet the bubbles, the coins and the goal.
 * The second of these can be done by another function, in another language
 * for instance: the one in Idris/ has a proof.  It is given the whale as it
 * is, and makes of it what it is to be after the move.  Lengths are points
 * of the level's map, speeds are points in one update. */

typedef struct {
	double x, y;               /* its bottom left corner; it is 32 x 32 */
	double target_x;           /* where its middle is going, if it is going sideways */
	double takeoff_y;          /* how high it was when it bounced or landed last */
	double ceiling;            /* how much of a full jump there is room for, up to 1 */
	int air_mode;              /* WHALEY_GROUNDED and so on */
	int sideways, dead;
	int speed_x, speed_y;
} whaley_whale;

/* `level` is the index for whaley_level_tilemap(), and `water` is 1 under water. */
typedef void (*whaley_mover)(void *context, int level, int water, whaley_whale *whale);
void whaley_set_mover(whaley *g, whaley_mover move, void *context);   /* NULL, as at first: the game does it itself */

/* ---- sounds, music, saving -------------------------------------------- */

enum {
	WHALEY_SND_BOUNCE, WHALEY_SND_FLAME, WHALEY_SND_JUMP, WHALEY_SND_COIN, WHALEY_SND_GOAL,
	WHALEY_SND_BG, WHALEY_SND_KNOCK, WHALEY_SND_PAUSE, WHALEY_MUSIC_A, WHALEY_MUSIC_B,
	WHALEY_SND_COUNT
};
const char *whaley_sound_file(int sound);          /* its file in Assets */

enum {
	WHALEY_EV_NONE,
	/* A sound "source" is one playing voice.  The game creates a fresh set
	 * for every scene; `id` is the source, `arg` its WHALEY_SND_* file. */
	WHALEY_EV_SOURCE_NEW,
	WHALEY_EV_SOURCE_GAIN,             /* value = gain */
	WHALEY_EV_SOURCE_PLAY,             /* (re)start from the beginning */
	WHALEY_EV_SOURCE_PLAY_IF_IDLE,     /* start only if this source is not playing */
	WHALEY_EV_SOURCE_STOP,
	WHALEY_EV_SOURCE_FREE,             /* the source will not be used again */
	WHALEY_EV_EFFECT,                  /* fire-and-forget sound: arg = WHALEY_SND_* */
	WHALEY_EV_MUSIC_PLAY,              /* arg = WHALEY_MUSIC_*, value = 1 to loop */
	WHALEY_EV_MUSIC_PAUSE,
	WHALEY_EV_MUSIC_RESUME,
	/* The original writes its save file here.  `size` and `digest` (64-bit
	 * FNV-1a) describe the bytes it writes at this moment; whaley_save_data()
	 * hands out the bytes of the most recent save. */
	WHALEY_EV_SAVE
};

typedef struct {
	int type, id, arg;
	double value;
	size_t size;                       /* WHALEY_EV_SAVE only */
	unsigned long long digest;         /* WHALEY_EV_SAVE only */
} whaley_event;

/* Returns 1 and fills *ev while events are pending, 0 when drained. */
int whaley_poll_event(whaley *g, whaley_event *ev);

/* The saved game: progress, scores, and the state of the menu.  A front end
 * stores these bytes when it sees WHALEY_EV_SAVE and passes them to the
 * next whaley_create().  whaley_save_size() is 0 until the game has saved
 * for the first time; whaley_save_data() copies up to `size` bytes and
 * returns the full length.  (The format is text; see core/wy_save.c.) */
size_t whaley_save_size(const whaley *g);
size_t whaley_save_data(const whaley *g, void *buffer, size_t size);

/* ---- introspection (tests, debugging) ---------------------------------
 * Calls put(ctx, key, value) for every item of observable state, the same
 * keys and formatting the reference harness records from the original. */
void whaley_dump_state(whaley *g, void (*put)(void *ctx, const char *key, const char *value), void *ctx);
double whaley_last_dt(const whaley *g);            /* the frame time the last drawn frame used */
unsigned long whaley_frame_count(const whaley *g); /* frames drawn so far */

#ifdef __cplusplus
}
#endif

#endif
