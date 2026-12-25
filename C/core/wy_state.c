/*
 * Whaley portable core -- GameState.m, Level.m, Score.m.
 */
#include "wy_game.h"

#include <float.h>
#include <limits.h>
#include <string.h>

/* +[Helpers getRandomLevelImageAngle] */
cgf wy_random_level_image_angle(whaley *g)
{
	cgf angle = 0;
	if ((wy_random(g) % 2) == 1) {
		angle = (cgf)((wy_random(g) % 3) + 1);
		if ((wy_random(g) % 2) == 1) angle *= -1;
	}
	return angle;
}

/* -[Score init] */
static void score_init(wy_score *s)
{
	s->bestCollectiblesCaptured = 0;
	s->bestBubblesUsed = INT_MAX;
	s->bestTime = DBL_MAX;                /* CGFLOAT_MAX */
	s->highScore = 0;
}

/* +[Level levelWithNum:withGameMode:] */
static void level_init(whaley *g, wy_level *l, long num, long gameMode)
{
	memset(l, 0, sizeof *l);
	l->num = num;
	l->ncaptured = 0;
	l->bubblesUsed = 0;
	l->checkpointIndex = -1;
	l->totalTime = 0;
	l->totalCollectibles = 0;
	l->levelImageRotation = wy_random_level_image_angle(g);
	l->gameMode = gameMode;
	for (int i = 0; i < 3; i++) score_init(&l->scores[i]);
}

/* +[GameState loadGameStateFromFile] */
void wy_gamestate_init(whaley *g)
{
	wy_gamestate *gs = &g->gs;
	/* _gameState = [[NSKeyedUnarchiver unarchiveObjectWithFile:savePath] retain]; */
	if (wy_gamestate_load(gs, g->cfg.save_data, g->cfg.save_size)) return;
	/* if (_gameState == nil): a fresh install */
	memset(gs, 0, sizeof *gs);
	/* -[GameState init]: every title character starts as NSNull */
	gs->levelsAchieved = 1;
	gs->hasExtraBounce = true;
	gs->transparentCredits = false;
	for (long i = 0; i < WY_MAX_NUM_LEVELS; i++) {
		wy_level *level = &gs->levels[i];
		level_init(g, level, i + 1, WY_NORMAL_BUBBLE);
		level->levelImageRotation = wy_random_level_image_angle(g);
	}
}

static const char *const titles_2010[6] = {
	"DRYDOCK AT LIVERPOOL", "LIFE LINE", "HMS CALCUTTA", "LAS MENINAS", "LA BELLE DAME", "PEARL EARRING"
};

const char *const whaley_current_titles[6] = {
	"DRYDOCK AT LIVERPOOL", "THE CREATION", "IN THE OMNIBUS", "LAS MENINAS", "THE SCAPEGOAT", "PEARL EARRING"
};

/* -[Level name] */
const char *wy_level_name(const whaley *g, long num)
{
	if (num < 1 || num > 6) return "(null)";
	return (g->cfg.titles ? g->cfg.titles : titles_2010)[num - 1];
}
