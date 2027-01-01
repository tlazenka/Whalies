/*
 * Whaley portable core -- the game's own classes.
 */
#ifndef WY_GAME_H
#define WY_GAME_H

#include "wy_internal.h"

/* Constants.m */
#define NormYspd 2
#define SlowYspd 1
#define FastYspd 3
#define NormXspd 3
#define SlowXspd 2
#define FastXspd 4
#define NumLevels 6
#define HighlightOverlayTag 3334
/* SmallSize (44 / 128.0) and NormalSize 1.0 are in the world: a bubble's picture is 128 points wide. */
#define BUBBLE_PICTURE 128.0
#define SmallSize(g) ((g)->world[WHALEY_WORLD_BUBBLE_SIZE] / BUBBLE_PICTURE)
#define NormalSize(g) ((g)->world[WHALEY_WORLD_BUBBLE_EXPANDED] / BUBBLE_PICTURE)
#define COLOR_RED wc(255, 44, 56)
#define COLOR_PURPLE wc(153, 153, 255)
#define COLOR_MAGENTA wc(211, 24, 149)
#define ccWHITE wc(255, 255, 255)
#define ccBLACK wc(0, 0, 0)
#define ccRED wc(255, 0, 0)
#define ccGRAY wc(166, 166, 166)

/* Player.h */
enum { GROUNDED, JUMPING_UP, JUMPING_DOWN, FALLING };

typedef struct {
	int airMode;
	bool isDead, hasWon, isMovingLaterally;
	long jumpDiff, yAdd, xAdd;
	cgf groundYpos;
	wpt desiredPos;
} wy_player;

typedef struct {                  /* Projectile */
	bool isFrozen, isBeingMoved;
	long bouncesLeft;
	wpt relativeOffset;
	cgf sizeMode;
	int serial;                   /* for whaley_contact: the bubbles of a level are numbered from 1 */
	bool lasts;                   /* a host's fixed bubble: the whale does not wear it out */
} wy_projectile;

typedef struct {                  /* Hazard */
	long phase;
	bool isActive;
} wy_hazard;

typedef struct wy_hud wy_hud;
typedef struct wy_win wy_win;

typedef struct {                  /* Whaley (the game layer) */
	wn *layer;
	wy_level *level;
	const wy_levelinfo *map;
	int mapIndex;                 /* index into wy_levels (for drawing) */

	long numBubbles;
	cgf ceilingFactor;
	bool waterLevel, touchSustained;
	long phase;
	bool hasInfiniteBubbles;
	long defaultBounces;
	wpt currentLocation;
	bool allowMiddleBounce;
	bool isPaused;

	wn *tileMap, *player, *goal, *spoutSpriteSheet, *spout;
	wn **hazards;
	int nhazards;
	wn **projectiles;
	int nprojectiles, capprojectiles;
	wn **collectibles;
	int ncollectibles;

	wn *hud, *winScreen;          /* retained; nil after -releaseRetained */

	int bubbleTex;
	int bounceSound, flameSound, jumpSound, collectibleSound, goalSound, bgSound;

	/* for whaley_level_views(); the game does not read any of it */
	int sceneNumber, nextBubble;
	unsigned long updates;
	double seconds;
	int coinsTaken, ncontacts, capcontacts;
	whaley_contact *contacts;
	whaley_flame_view *flameViews;
	whaley_coin_view *coinViews;
	whaley_bubble_view *bubbleViews;
	int capbubbleViews;
} wy_game;

struct wy_hud {                   /* WhaleyHud */
	wn *layer;
	wn *gameLayer;
	wn *label1, *warningLabel, *scoreLabel, *collectibleIcon, *resumeLabel, *quitLabel;
	wn *playerResumeIcon, *playerQuitIcon;
};

struct wy_win {                   /* WhaleyWinScreen */
	wn *layer;
	wn *gameLayer;
	wn *label1, *label2;
	wn *label3, *label4, *label5, *label6, *label7, *label8, *label9;
};

#define GAME(n) ((wy_game *)(n)->data)
#define PLAYER(n) ((wy_player *)(n)->data)
#define PROJ(n) ((wy_projectile *)(n)->data)
#define HAZ(n) ((wy_hazard *)(n)->data)
#define HUD(n) ((wy_hud *)(n)->data)
#define WIN(n) ((wy_win *)(n)->data)

/* GameObject */
static inline cgf scaledHeight(const wn *n) { return n->contentSize.h * n->scaleY; }
static inline cgf scaledWidth(const wn *n) { return n->contentSize.w * n->scaleX; }

/* Helpers.m */
wrc wy_sprite_rectangle(const wn *sprite);
wpt wy_sprite_center(const wn *sprite);
bool wy_rect_intersects_circle(wrc rect, wrc circle, long radiusOffset, long rectWidthOffset, long rectHeightOffset);
bool wy_rect_intersects_rect(wrc a, wrc b);          /* CGRectIntersectsRect */
bool wy_rect_contains_point(wrc r, wpt p);           /* CGRectContainsPoint */

/* Player.m / Collectible.m */
wn *wy_player_new(whaley *g);                        /* +[Player initDefaults:] */
wn *wy_collectible_new(whaley *g);                   /* +[Collectible initWithFile:@"coin1.png"] */
void wy_game_world_changed(whaley *g);               /* the bubbles that are there get the size that they have now */

int wy_whale_frame(int frame);                       /* which of its animation's three frames a WY_FRAME_* is */

/* WhaleyScene.m */
long wy_game_calculate_score(wn *gameLayer);
void wy_game_release_retained(wn *gameLayer);

/* WhaleyHud.m */
wn *wy_hud_new(whaley *g, wn *gameLayer);            /* +[WhaleyHud initAsColorLayer:] */
wn *wy_win_new(whaley *g, wn *gameLayer);            /* +[WhaleyWinScreen initAsColorLayer:] */
void wy_hud_pause_game(wn *hud);
void wy_hud_resume_level(wn *hud);
void wy_hud_replay_level(wn *hud);
void wy_hud_update_score(wn *hud);
void wy_hud_set_warning(wn *hud, bool value);
void wy_win_win_level(wn *win);

const char *wy_level_name(const whaley *g, long num);   /* -[Level name] */

#endif
