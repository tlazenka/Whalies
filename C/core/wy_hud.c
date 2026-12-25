/*
 * Whaley portable core -- WhaleyHud.m: the bar at the top of a level (name,
 * coin count, pause / continue / quit) and the screen shown on winning.
 */
#include "wy_game.h"

#include <stdio.h>
#include <stdlib.h>

#define FMT_D(buf, fmt, v) snprintf((buf), sizeof(buf), (fmt), (int)(v))   /* %d given an NSInteger */

/* ======================================================================
 * WhaleyWinScreen
 * ====================================================================== */

static const wy_touch_vt win_touch;
static void win_next_scene(wn *self, wn *sender);

/* -dealloc: self.gameLayer = nil; ... */
static void win_dealloc(wn *self)
{
	wy_win *w = WIN(self);
	wn *gameLayer = w->gameLayer;
	w->gameLayer = NULL;
	wy_release(gameLayer);
}

/* +initAsColorLayer: */
wn *wy_win_new(whaley *g, wn *gameLayer)
{
	wsz s = g->winSize;
	wn *result = wy_layercolor_new(g, wc(0, 0, 0), 255, (float)s.w, (float)s.h);
	wy_win *w = wy_alloc(sizeof *w);
	result->data = w;
	result->cls = WC_WIN;
	result->touch = &win_touch;
	result->on_dealloc = win_dealloc;
	w->layer = result;
	w->gameLayer = gameLayer;
	wy_retain(gameLayer);

	result->ignoreAnchorPointForPosition = false;
	wy_set_touch_enabled(result, false);
	wy_set_position(result, wp(s.w / 2, s.h / 2));

	w->label1 = wy_label_new(g, wy_level_name(g, GAME(gameLayer)->level->num), WY_FONT_GAME);
	wy_add_child0(result, w->label1);

	w->label2 = wy_label_new(g, "PUSH SCREEN", WY_FONT_GAME);
	w->label2->visible = false;
	wy_add_child0(result, w->label2);

	result->visible = false;
	return result;
}

/* -blink: */
static void win_blink(wn *self, wn *sender)
{
	(void)self;
	sender->visible = !sender->visible;
}

/* -winLevel: */
void wy_win_win_level(wn *self)
{
	whaley *g = self->g;
	wy_win *w = WIN(self);
	wn *gameLayer = w->gameLayer;
	wy_game *gm = GAME(gameLayer);
	wy_level *level = gm->level;
	wy_gamestate *gs = &g->gs;
	char buf[64];

	wy_pause_scheduler_and_actions(gameLayer);

	/* [level.scores objectForKey:@"<gameMode>"]: nil for a mode without a score */
	wy_score *score = (level->gameMode >= 0 && level->gameMode < 3) ? &level->scores[level->gameMode] : NULL;

	wsz s = g->winSize;
	FMT_D(buf, "      x %d", level->totalCollectibles);
	w->label3 = wy_label_new(g, buf, WY_FONT_GAME);
	FMT_D(buf, "      x %d", level->bubblesUsed);
	w->label4 = wy_label_new(g, buf, WY_FONT_GAME);
	FMT_D(buf, "   TIME %d", (long)level->totalTime);
	w->label5 = wy_label_new(g, buf, WY_FONT_GAME);
	w->label6 = wy_label_new(g, "  SCORE ", WY_FONT_GAME);
	FMT_D(buf, "%d", wy_game_calculate_score(gameLayer));
	w->label9 = wy_label_new(g, buf, WY_FONT_GAME);

	if (score) score->highScore = WY_MAX(wy_game_calculate_score(gameLayer), score->highScore);

	w->label7 = wy_label_new(g, "     HI ", WY_FONT_GAME);
	FMT_D(buf, "%d", score ? score->highScore : 0);
	w->label8 = wy_label_new(g, buf, WY_FONT_GAME);

	wy_set_anchor(w->label3, wp(0, 0.5));
	wy_set_anchor(w->label4, wp(0, 0.5));
	wy_set_anchor(w->label5, wp(0, 0.5));
	wy_set_anchor(w->label6, wp(0, 0.5));
	wy_set_anchor(w->label7, wp(0, 0.5));
	wy_set_anchor(w->label8, wp(0, 0.5));
	wy_set_anchor(w->label9, wp(0, 0.5));

	wy_set_position(w->label3, wp(16 * 4, (s.h / 2) + (w->label3->contentSize.h * 3)));
	wy_set_position(w->label4, wp(w->label3->position.x, w->label3->position.y - w->label3->contentSize.h));
	wy_set_position(w->label5, wp(w->label3->position.x, w->label4->position.y - w->label4->contentSize.h));
	wy_set_position(w->label6, wp(w->label3->position.x, w->label5->position.y - (w->label5->contentSize.h * 2)));
	wy_set_position(w->label7, wp(w->label3->position.x, w->label6->position.y - w->label6->contentSize.h));
	wy_set_position(w->label8, wp(w->label7->position.x + w->label7->contentSize.w, w->label7->position.y));
	wy_set_position(w->label9, wp(w->label6->position.x + w->label6->contentSize.w, w->label6->position.y));

	wy_set_position(w->label1, wp(s.w / 2, w->label3->position.y + (w->label3->contentSize.h * 2)));
	wy_set_position(w->label2, wp(s.w / 2, -(w->label2->contentSize.h / 2)));

	wy_add_child0(self, w->label3);
	wy_add_child0(self, w->label4);
	wy_add_child0(self, w->label5);
	wy_add_child0(self, w->label6);
	wy_add_child0(self, w->label7);
	wy_add_child0(self, w->label8);
	wy_add_child0(self, w->label9);

	wn *collectibleSpriteSheet = wy_node_new(g, WN_BATCH);
	collectibleSpriteSheet->tex = WY_TEX_COIN;
	wy_add_child0(self, collectibleSpriteSheet);

	wn *collectible = wy_collectible_new(g);
	wy_add_child0(collectibleSpriteSheet, collectible);
	wy_set_scale(collectible, 0.5);
	wy_set_anchor(collectible, wp(0, 0.5));
	wy_set_position(collectible, wp(w->label3->position.x + (16 * 4), w->label3->position.y));

	wn *bubble = wy_sprite_new_file(g, (gs->levelsAchieved >= NumLevels) ? WY_TEX_BUBBLE_INF : WY_TEX_BUBBLE);

	bool hasExtraBounce = level->gameMode == WY_EXTRA_BOUNCE;

	if (gs->levelsAchieved <= NumLevels) wy_set_color(bubble, hasExtraBounce ? COLOR_MAGENTA : COLOR_PURPLE);
	wy_set_scale(bubble, 0.125);
	wy_set_anchor(bubble, wp(0, 0.5));
	wy_set_position(bubble, wp(w->label4->position.x + (16 * 4), w->label4->position.y));
	wy_add_child0(self, bubble);

	if ((level->num == NumLevels) && (gs->levelsAchieved == NumLevels)) {
		gs->titleTransparent[1] = false;
		gs->titleTransparent[3] = false;
		wy_emit(g, WHALEY_EV_MUSIC_PLAY, 0, WHALEY_MUSIC_B, 0);
		gs->hasExtraBounce = false;
	}

	if ((level->num + 1) > gs->levelsAchieved) gs->levelsAchieved = level->num + 1;
	if (score) {
		score->bestBubblesUsed = WY_MIN(score->bestBubblesUsed, level->bubblesUsed);
		score->bestCollectiblesCaptured = WY_MAX(score->bestCollectiblesCaptured, level->totalCollectibles);
		score->bestTime = WY_MIN(score->bestTime, level->totalTime);
	}

	level->bubblesUsed = 0;
	level->checkpointIndex = -1;
	level->totalTime = 0;
	level->ncaptured = 0;

	wy_gamestate_save(g);

	self->visible = true;

	wy_set_touch_enabled(self, true);
	w->label2->visible = false;
	{
		wact *action = wy_call_func_n(self, win_next_scene);
		wy_run_action(self, wy_sequence2(wy_delay(3.0f), action));
	}

	wy_run_action(w->label8, wy_repeat_forever(wy_sequence2(wy_delay(0.5f), wy_call_func_n(self, win_blink))));
	wy_run_action(w->label9, wy_repeat_forever(wy_sequence2(wy_delay(0.5f), wy_call_func_n(self, win_blink))));
}

/* -ccTouchBegan:withEvent: -- [self unschedule:@selector(nextScene:)] finds
 * nothing to unschedule: -nextScene: is only ever reached through an action. */
static bool win_touch_began(wn *self, wpt ui)
{
	(void)self;
	(void)ui;
	return true;
}

static void win_touch_moved(wn *self, wpt ui)
{
	(void)self;
	(void)ui;
}

static void win_touch_ended(wn *self, wpt ui)
{
	(void)ui;
	win_next_scene(self, NULL);
}

static const wy_touch_vt win_touch = { win_touch_began, win_touch_moved, win_touch_ended };

/* -nextScene: */
static void win_next_scene(wn *self, wn *sender)
{
	whaley *g = self->g;
	wy_win *w = WIN(self);
	wy_game *gm = GAME(w->gameLayer);
	wn *nextScene;
	(void)sender;

	wy_set_touch_enabled(self, false);

	if (gm->level->num < NumLevels) {
		/* gameState levels have a different indexing scheme than level.num */
		wy_level *nextLevel = &g->gs.levels[gm->level->num];
		nextScene = wy_game_scene(g, nextLevel, gm->level->gameMode);
	} else {
		nextScene = wy_menu_scene(g, false);
	}

	wy_replace_scene(g, wy_transition_new(g, 0.5f, nextScene));
	wy_game_release_retained(w->gameLayer);
}

/* ======================================================================
 * WhaleyHud
 * ====================================================================== */

static const wy_touch_vt hud_touch;

/* -dealloc: self.gameLayer = nil; ... */
static void hud_dealloc(wn *self)
{
	wy_hud *h = HUD(self);
	wn *gameLayer = h->gameLayer;
	h->gameLayer = NULL;
	wy_release(gameLayer);
}

/* +initAsColorLayer: */
wn *wy_hud_new(whaley *g, wn *gameLayer)
{
	wsz s = g->winSize;
	wn *result = wy_layercolor_new(g, wc(0, 0, 0), 255, (float)s.w, 32);
	wy_hud *h = wy_alloc(sizeof *h);
	wy_level *level = GAME(gameLayer)->level;
	result->data = h;
	result->cls = WC_HUD;
	result->touch = &hud_touch;
	result->on_dealloc = hud_dealloc;
	h->layer = result;
	h->gameLayer = gameLayer;
	wy_retain(gameLayer);

	result->ignoreAnchorPointForPosition = false;
	wy_set_touch_enabled(result, false);
	wy_set_position(result, wp(s.w / 2, s.h - (result->contentSize.h / 2)));

	h->label1 = wy_label_new(g, wy_level_name(g, level->num), WY_FONT_GAME);
	wy_set_position(h->label1, wp(result->contentSize.w / 2, result->contentSize.h / 2));

	wn *collectibleSpriteSheet = wy_node_new(g, WN_BATCH);
	collectibleSpriteSheet->tex = WY_TEX_COIN;
	wy_add_child0(result, collectibleSpriteSheet);

	wn *collectible = wy_collectible_new(g);
	wy_add_child0(collectibleSpriteSheet, collectible);

	h->collectibleIcon = collectible;
	wy_set_scale(h->collectibleIcon, 0.5);
	wy_set_anchor(h->collectibleIcon, wp(0, 0.5));
	wy_set_position(h->collectibleIcon, wp(0, result->contentSize.h / 2));

	h->scoreLabel = wy_label_new(g, "x0", WY_FONT_GAME);
	wy_set_anchor(h->scoreLabel, wp(0, 0.5));
	wy_set_position(h->scoreLabel, wp(h->collectibleIcon->contentSize.w * h->collectibleIcon->scaleX,
	                                  result->contentSize.h / 2));

	if (level->ncaptured > 0) {
		h->label1->visible = false;
		h->scoreLabel->visible = true;
		h->collectibleIcon->visible = true;
	} else {
		h->label1->visible = true;
		h->scoreLabel->visible = false;
		h->collectibleIcon->visible = false;
	}

	wy_add_child0(result, h->label1);
	wy_add_child0(result, h->scoreLabel);

	wn *playerSpriteSheet = wy_node_new(g, WN_BATCH);
	playerSpriteSheet->tex = (g->gs.levelsAchieved > NumLevels) ? WY_TEX_PLAYER_WIN : WY_TEX_PLAYER;
	wy_add_child0(result, playerSpriteSheet);

	h->playerQuitIcon = wy_player_new(g);
	wy_set_scale(h->playerQuitIcon, 0.5);
	wy_set_anchor(h->playerQuitIcon, wp(0, 0.5));
	wy_set_position(h->playerQuitIcon, wp(4, result->contentSize.h / 2));
	wy_set_color(h->playerQuitIcon, ccRED);
	h->playerQuitIcon->flipY = true;
	wy_add_child0(playerSpriteSheet, h->playerQuitIcon);

	h->resumeLabel = wy_label_new(g, "CONTINUE", WY_FONT_GAME);
	h->quitLabel = wy_label_new(g, "QUIT", WY_FONT_GAME);

	wy_set_anchor(h->resumeLabel, wp(1, 0.5));
	wy_set_anchor(h->quitLabel, wp(0, 0.5));

	wy_set_position(h->resumeLabel, wp(result->contentSize.w, result->contentSize.h / 2));
	wy_set_position(h->quitLabel, wp(scaledWidth(h->playerQuitIcon) + h->playerQuitIcon->position.x + 4,
	                                 result->contentSize.h / 2));

	wy_add_child0(result, h->resumeLabel);
	wy_add_child0(result, h->quitLabel);

	h->playerResumeIcon = wy_player_new(g);
	wy_set_scale(h->playerResumeIcon, 0.5);
	wy_set_anchor(h->playerResumeIcon, wp(1, 0.5));
	wy_set_position(h->playerResumeIcon, wp(h->resumeLabel->position.x - h->resumeLabel->contentSize.w - 4,
	                                        result->contentSize.h / 2));
	wy_add_child0(playerSpriteSheet, h->playerResumeIcon);

	h->playerResumeIcon->visible = h->playerQuitIcon->visible = h->resumeLabel->visible = h->quitLabel->visible = false;

	h->warningLabel = wy_label_new(g, "!", WY_FONT_GAME);
	h->warningLabel->visible = false;

	wy_set_anchor(h->warningLabel, wp(0.5, 0.5));
	wy_set_position(h->warningLabel, wp(result->contentSize.w / 2, result->contentSize.h / 2));
	wy_add_child0(result, h->warningLabel);

	return result;
}

/* -setWarning: */
void wy_hud_set_warning(wn *hud, bool value)
{
	wy_hud *h = HUD(hud);
	if (h->warningLabel->visible != value) {
		h->warningLabel->visible = value;
		if ((value == true) && h->label1->visible) h->label1->visible = false;
		else if (!h->scoreLabel->visible) h->label1->visible = true;
	}
}

/* -updateScore */
void wy_hud_update_score(wn *hud)
{
	wy_hud *h = HUD(hud);
	char buf[32];
	h->label1->visible = false;
	h->scoreLabel->visible = true;
	h->collectibleIcon->visible = true;
	FMT_D(buf, "x%d", GAME(h->gameLayer)->level->totalCollectibles);
	wy_label_set_string(h->scoreLabel, buf);
}

/* -resumeLevel: */
void wy_hud_resume_level(wn *hud)
{
	whaley *g = hud->g;
	wy_hud *h = HUD(hud);
	wy_game *gm = GAME(h->gameLayer);
	wy_player *pl = PLAYER(gm->player);

	wy_set_color(gm->player, ccWHITE);
	h->playerResumeIcon->visible = h->playerQuitIcon->visible = h->resumeLabel->visible = h->quitLabel->visible = false;

	if (gm->level->ncaptured > 0) {
		h->label1->visible = false;
		h->scoreLabel->visible = true;
		h->collectibleIcon->visible = true;
	} else {
		h->label1->visible = true;
		h->scoreLabel->visible = false;
		h->collectibleIcon->visible = false;
	}

	if ((!pl->isDead) && (!pl->hasWon)) {
		wy_set_touch_enabled(hud, false);
		gm->isPaused = false;
	}
	wy_director_resume(g);
	wy_resume_scheduler_and_actions(h->gameLayer);
	wy_on_enter(h->gameLayer);
}

/* -replayLevel: */
void wy_hud_replay_level(wn *hud)
{
	whaley *g = hud->g;
	wy_hud *h = HUD(hud);
	wy_level *level = GAME(h->gameLayer)->level;

	wy_hud_resume_level(hud);
	wy_replace_scene(g, wy_transition_new(g, 0.5f, wy_game_scene(g, level, level->gameMode)));
	wy_game_release_retained(h->gameLayer);
}

/* -exitLevel: */
static void hud_exit_level(wn *hud)
{
	whaley *g = hud->g;
	wy_hud *h = HUD(hud);
	wy_level *level = GAME(h->gameLayer)->level;

	level->ncaptured = 0;
	level->checkpointIndex = -1;
	level->totalTime = 0;
	level->bubblesUsed = 0;
	wy_gamestate_save(g);

	wy_director_resume(g);
	wy_replace_scene(g, wy_transition_new(g, 0.5f, wy_menu_scene(g, false)));
	wy_game_release_retained(h->gameLayer);
}

/* -pauseGame: */
void wy_hud_pause_game(wn *hud)
{
	whaley *g = hud->g;
	wy_hud *h = HUD(hud);
	wy_game *gm = GAME(h->gameLayer);

	wy_set_color(gm->player, ccGRAY);
	if (!gm->isPaused) {
		if (!PLAYER(gm->player)->isDead) wy_emit(g, WHALEY_EV_EFFECT, 0, WHALEY_SND_PAUSE, 0);

		wy_pause_scheduler_and_actions(h->gameLayer);
		wy_on_exit(h->gameLayer);
		wy_director_pause(g);
		gm->isPaused = true;
		wy_set_touch_enabled(hud, true);

		h->playerResumeIcon->visible = h->playerQuitIcon->visible = h->resumeLabel->visible = h->quitLabel->visible = true;
		h->label1->visible = false;
		h->scoreLabel->visible = false;
		h->warningLabel->visible = false;
		h->collectibleIcon->visible = false;
	}
}

/* -ccTouchBegan:withEvent: */
static bool hud_touch_began(wn *hud, wpt ui)
{
	whaley *g = hud->g;
	wy_hud *h = HUD(hud);
	wy_game *gm = GAME(h->gameLayer);
	wy_player *pl = PLAYER(gm->player);

	wpt touchLocation = wy_convert_to_gl(g, ui);
	touchLocation = wy_convert_to_node_space(hud, touchLocation);

	wrc touchRect = wr(touchLocation.x, touchLocation.y, 1, 1);
	wrc quitRect = wr(0, 0, h->quitLabel->contentSize.w + h->quitLabel->position.x, hud->contentSize.h);

	if (wy_rect_intersects_rect(touchRect, quitRect)) {
		hud_exit_level(hud);
		wy_set_color(gm->player, ccRED);
		gm->player->flipY = true;
		return false;
	}

	if ((!pl->isDead) && (!pl->hasWon)) wy_hud_resume_level(hud);
	return true;
}

static void hud_touch_moved(wn *hud, wpt ui)
{
	(void)hud;
	(void)ui;
}

static void hud_touch_ended(wn *hud, wpt ui)
{
	(void)ui;
	wy_hud_pause_game(hud);
}

static const wy_touch_vt hud_touch = { hud_touch_began, hud_touch_moved, hud_touch_ended };
