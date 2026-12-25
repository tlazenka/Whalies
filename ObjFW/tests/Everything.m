/*
 * The state of the game that the recordings hold: every number and picture that the original has where it matters.
 */
/* On Apple's runtime ObjFW declares objc_setAssociatedObject() only if it is asked to. */
#define OF_DECLARE_SET_ASSOCIATED_OBJECT
#import "cocos2d.h"
#import "GameState.h"
#import "MainMenu.h"
#import "Replay.h"
#import "WhaleyHud.h"
#import "WhaleyScene.h"

#include "State.h"

#include <string.h>

/* ---- small things ------------------------------------------------------- */

static const char *partOf(CCSprite *sprite)
{
	static char text[64];
	CCRect r = sprite.textureRect;

	snprintf(text, sizeof(text), "%g,%g,%g,%g", r.origin.x, r.origin.y, r.size.width, r.size.height);
	return text;
}

static void putPart(const char *name, CCSprite *sprite)
{
	putText(name, "%s", partOf(sprite));
}

static void putColor(const char *name, ccColor3B color)
{
	putText(name, "%d,%d,%d", color.r, color.g, color.b);
}

static void putPoint(const char *xName, const char *yName, CCPoint point)
{
	putDouble(xName, point.x);
	putDouble(yName, point.y);
}

static void putNode(const char *name, CCNode *node)
{
	beginGroup("%s.", name);
	putPoint("x", "y", node.position);
	putInteger("v", node.visible);
	endGroup();
}

static void putLabel(const char *name, CCLabelBMFont *label)
{
	if (label == nil)
		return;
	putNode(name, label);
	beginGroup("%s.", name);
	putText("s", "%s", label.string.UTF8String);
	putDouble("w", label.contentSize.width);
	putDouble("h", label.contentSize.height);
	putPoint("ax", "ay", label.anchorPoint);
	endGroup();
}

/* ---- what is saved ------------------------------------------------------ */

static void putLevel(Level *level)
{
	char captured[1024] = "";
	size_t length = 0;

	putInteger("num", level.num);
	putInteger("chk", level.checkpointIndex);
	putInteger("bub", level.bubblesUsed);
	putDouble("time", level.totalTime);
	putInteger("tot", level.totalCollectibles);
	putDouble("rot", level.levelImageRotation);
	putInteger("mode", level.gameMode);
	for (OFNumber *index in level.collectiblesCaptured)
		length += (size_t)snprintf(captured + length, sizeof(captured) - length, "%s%d", length ? "," : "", [index intValue]);
	putText("cap", "%s", captured);
	for (int mode = 0; mode < 3; mode++) {
		Score *score = [level.scores objectForKey:[OFString stringWithFormat:@"%d", mode]];

		beginGroup("s%d.", mode);
		putInteger("bb", score.bestBubblesUsed);
		putInteger("bc", score.bestCollectiblesCaptured);
		putDouble("bt", score.bestTime);
		putInteger("hs", score.highScore);
		endGroup();
	}
}

static void putGameState(GameState *state)
{
	char title[64] = "";
	double rotations = 0;
	long i = 0;

	beginGroup("gs.");
	putInteger("levelsAchieved", state.levelsAchieved);
	putInteger("hasExtraBounce", state.hasExtraBounce);
	putInteger("transparentCredits", state.transparentCredits);
	for (id character in state.transparentGameTitleCharacters)
		strcat(title, character == [OFNull null] ? "0" : "1");
	putText("title", "%s", title);
	putInteger("levels", (long)state.levels.count);
	for (Level *level in state.levels) {
		if (i++ < NumLevels) {
			beginGroup("l%ld.", i);
			putLevel(level);
			endGroup();
		}
		else	/* The game has six levels and a list of 101. Of the others only this ever changes. */
			rotations = rotations * 7 + level.levelImageRotation;
	}
	putDouble("restrot", rotations);
	endGroup();
}

/* ---- the menu ----------------------------------------------------------- */

/* FNV-1a over the bytes of a number, the lowest first */
static uint64_t mixBytes(uint64_t hash, uint64_t bits, int bytes)
{
	for (int i = 0; i < bytes; i++)
		hash = (hash ^ (bits >> (8 * i) & 0xFF)) * 1099511628211ULL;
	return hash;
}

static uint64_t mixDouble(uint64_t hash, double value)
{
	uint64_t bits = 0x7FF8000000000000ULL;

	if (value == value)
		memcpy(&bits, &value, sizeof(bits));
	return mixBytes(hash, bits, 8);
}

static uint64_t mixFloat(uint64_t hash, float value)
{
	uint32_t bits = 0x7FC00000;

	if (value == value)
		memcpy(&bits, &value, sizeof(bits));
	return mixBytes(hash, bits, 4);
}

static uint64_t mixColor(uint64_t hash, ccColor4F color)
{
	return mixFloat(mixFloat(mixFloat(mixFloat(hash, color.r), color.g), color.b), color.a);
}

static uint64_t mixPoint(uint64_t hash, CCPoint point)
{
	return mixDouble(mixDouble(hash, point.x), point.y);
}

static void putDust(CCParticleSystem *dust)
{
	uint64_t hash = 14695981039346656037ULL;
	double x = 0, y = 0, life = 0;

	putPoint("x", "y", dust.position);
	putInteger("n", (long)dust.particleCount);
	putInteger("active", dust.active);
	putFloat("el", dust.elapsed);
	putFloat("ec", dust.emitCounter);
	for (size_t i = 0; i < dust.particleCount; i++) {
		const tCCParticle *p = &dust.particles[i];

		hash = mixPoint(mixPoint(hash, p->pos), p->startPos);
		hash = mixColor(mixColor(hash, p->color), p->deltaColor);
		hash = mixFloat(mixFloat(hash, p->size), p->deltaSize);
		hash = mixFloat(mixFloat(hash, p->rotation), p->deltaRotation);
		hash = mixPoint(mixDouble(hash, p->timeToLive), p->dir);
		hash = mixFloat(mixFloat(hash, p->radialAccel), p->tangentialAccel);
		x += p->pos.x;
		y += p->pos.y;
		life += p->timeToLive;
	}
	putText("h", "%016llx", (unsigned long long)hash);
	putText("sum", "%.17g,%.17g,%.17g", x, y, life);
}

static void putTitle(CCLabelBMFont *title)
{
	putLabel("title", title);
	putInteger("title.op", title.opacity);
	putInteger("title.n", (long)title.children.count);
	for (long i = 0; i < (long)title.children.count; i++) {
		CCSprite *letter = (CCSprite *)[title getChildByTag:i];

		if (letter == nil)
			continue;
		beginGroup("t%ld.", i);
		putPoint("x", "y", letter.position);
		putDouble("w", letter.contentSize.width);
		putDouble("h", letter.contentSize.height);
		putInteger("op", letter.opacity);
		putInteger("v", letter.visible);
		putPart("fr", letter);
		endGroup();
	}
}

static void putLevelImage(CCNode *image)
{
	putPoint("x", "y", image.position);
	putDouble("w", image.contentSize.width);
	putDouble("h", image.contentSize.height);
	putFloat("sx", image.scaleX);
	putFloat("sy", image.scaleY);
	putFloat("rot", image.rotation);
	putInteger("kids", (long)image.children.count);
	putInteger("ov", [image getChildByTag:HighlightOverlayTag].visible);
}

/* The menu's children in the order they are held, and drawn: a letter for what each is, and - where the game has
 * added a picture that there is no file for. */
static void putOrder(MainMenu *menu)
{
	char order[512] = "";
	CCNode *child;

	CCARRAY_FOREACH(menu.children, child) {
		OFString *what = @"?";

		if (child == nil)
			what = @"-";
		else if (child == menu.label1)
			what = @"T";
		else if (child == menu.extraBounceBubble)
			what = @"X";
		else if (child == menu.bubble)
			what = @"U";
		else if ([child isKindOfClass:[CCParticleSystem class]])
			what = @"P";
		else if ([child isKindOfClass:[CCSprite class]])
			what = CCPointEqualToPoint(child.anchorPoint, CCPointZero) ? @"G" : @"Z";
		else
			for (OFString *key in menu.levelImageKeys)
				if ([menu.levelImages objectForKey:key] == child)
					what = [@"I" stringByAppendingString:key];
		if (order[0] != 0)
			strcat(order, " ");
		strcat(order, what.UTF8String);
	}
	putText("order", "%s", order);
}

static void putMenu(MainMenu *menu)
{
	CCSprite *zoomed = menu.zoomedLevelImage;
	CCNode *child;
	int emitters = 0;

	putText("kind", "menu");
	putInteger("running", menu.isRunning);
	putInteger("touch", menu.isTouchEnabled);
	putPoint("x", "y", menu.position);
	putInteger("won", menu.wonGame);
	putInteger("zoom", menu.zoomLevelImage);
	putInteger("cur", menu.currentTouchedLevelIndex);
	putInteger("zs", menu.zoomIsScheduled);
	putInteger("ztouch", menu.zoomTouch != nil);
	putTitle(menu.label1);
	for (OFString *key in menu.levelImageKeys) {
		beginGroup("i%s.", key.UTF8String);
		putLevelImage([menu.levelImages objectForKey:key]);
		endGroup();
	}
	putInteger("xb.v", menu.extraBounceBubble.visible);
	putPoint("xb.x", "xb.y", menu.extraBounceBubble.position);
	putInteger("bubble", menu.bubble != nil);
	if (menu.bubble != nil)
		putPoint("bubble.x", "bubble.y", menu.bubble.position);
	putInteger("z", zoomed != nil);
	if (zoomed != nil) {
		putInteger("z.in", zoomed.parent != nil);
		putInteger("z.op", zoomed.opacity);
		putDouble("z.w", zoomed.contentSize.width);
		putDouble("z.h", zoomed.contentSize.height);
	}
	CCARRAY_FOREACH(menu.children, child) {
		if (![child isKindOfClass:[CCParticleSystem class]])
			continue;
		beginGroup("ps%d.", emitters++);
		putDust((CCParticleSystem *)child);
		endGroup();
	}
	putInteger("ps.n", emitters);
	putInteger("kids", (long)menu.children.count);
	putOrder(menu);
}

/* ---- a level ------------------------------------------------------------ */

static void putPlayer(Player *player)
{
	beginGroup("p.");
	putPoint("x", "y", player.position);
	putDouble("w", player.scaledWidth);
	putDouble("h", player.scaledHeight);
	putInteger("am", player.airMode);
	putInteger("dead", player.isDead);
	putInteger("won", player.hasWon);
	putInteger("lat", player.isMovingLaterally);
	putInteger("jd", player.jumpDiff);
	putInteger("ya", player.yAdd);
	putInteger("xa", player.xAdd);
	putDouble("gy", player.groundYpos);
	putPoint("dx", "dy", player.desiredPos);
	putInteger("fx", player.flipX);
	putInteger("fy", player.flipY);
	putColor("col", player.color);
	putPart("fr", player);
	endGroup();
}

static void putBubble(Projectile *bubble)
{
	putPoint("x", "y", bubble.position);
	putFloat("sx", bubble.scaleX);
	putFloat("sy", bubble.scaleY);
	putInteger("fz", bubble.isFrozen);
	putInteger("mv", bubble.isBeingMoved);
	putInteger("bl", bubble.bouncesLeft);
	putPoint("rx", "ry", bubble.relativeOffset);
	putColor("col", bubble.color);
	putInteger("in", bubble.parent != nil);
}

static void putFlame(Hazard *flame)
{
	putPoint("x", "y", flame.position);
	putInteger("ph", flame.phase);
	putInteger("act", flame.isActive);
	putInteger("op", flame.opacity);
	putColor("col", flame.color);
	putFloat("rot", flame.rotation);
}

static void putCoin(Collectible *coin)
{
	putInteger("tag", coin.tag);
	putPoint("x", "y", coin.position);
	putPart("fr", coin);
}

/* The things of an array, which are called by a letter and a number: "b0." and so on, and how many there are: "b.n". */
static void putAll(char letter, OFArray *things, void (*put)(id thing))
{
	char count[] = { letter, '.', 'n', 0 };
	int i = 0;

	putInteger(count, (long)things.count);
	for (id thing in things) {
		beginGroup("%c%d.", letter, i++);
		put(thing);
		endGroup();
	}
}

static void putHud(WhaleyHud *hud)
{
	beginGroup("hud.");
	putInteger("touch", hud.isTouchEnabled);
	putInteger("running", hud.isRunning);
	putPoint("x", "y", hud.position);
	putDouble("w", hud.contentSize.width);
	putDouble("h", hud.contentSize.height);
	putLabel("name", hud.label1);
	putLabel("score", hud.scoreLabel);
	putLabel("resume", hud.resumeLabel);
	putLabel("quit", hud.quitLabel);
	putLabel("warn", hud.warningLabel);
	putNode("coin", hud.collectibleIcon);
	putPart("coin.fr", hud.collectibleIcon);
	putNode("pq", hud.playerQuitIcon);
	putPart("pq.fr", hud.playerQuitIcon);
	putNode("pr", hud.playerResumeIcon);
	putPart("pr.fr", hud.playerResumeIcon);
	endGroup();
}

@interface WhaleyWinScreen (State)
- (void)putState;
@end

@implementation WhaleyWinScreen (State)

- (void)putState {
	beginGroup("win.");
	putInteger("v", self.visible);
	putInteger("touch", self.isTouchEnabled);
	putInteger("running", self.isRunning);
	putInteger("kids", (long)self.children.count);
	putLabel("l1", self.label1);
	putLabel("l2", self.label2);
	/* The others come when the level is won. */
	if (self.children.count > 2) {
		putLabel("l3", _label3);
		putLabel("l4", _label4);
		putLabel("l5", _label5);
		putLabel("l6", _label6);
		putLabel("l7", _label7);
		putLabel("l8", _label8);
		putLabel("l9", _label9);
	}
	endGroup();
}

@end

@interface Whaley (State)
- (void)putState;
@end

@implementation Whaley (State)

- (void)putState {
	putText("kind", "game");
	putInteger("level", self.level.num);
	putInteger("running", self.isRunning);
	putInteger("touch", self.isTouchEnabled);
	putPoint("x", "y", self.position);
	putInteger("paused", self.isPaused);
	putInteger("phase", _phase);
	putInteger("nb", _numBubbles);
	putDouble("cf", _ceilingFactor);
	putInteger("water", _waterLevel);
	putInteger("ts", _touchSustained);
	putInteger("inf", _hasInfiniteBubbles);
	putInteger("db", _defaultBounces);
	putInteger("amb", _allowMiddleBounce);
	putPoint("cl.x", "cl.y", _currentLocation);
	putDouble("map.w", self.tileMap.mapSize.width);
	putDouble("map.h", self.tileMap.mapSize.height);
	putInteger("kids", (long)self.children.count);

	putPlayer(self.player);
	putAll('b', self.projectiles, putBubble);
	putAll('h', self.hazards, putFlame);
	putAll('c', self.collectibles, putCoin);
	putPoint("goal.x", "goal.y", self.goal.position);
	putInteger("goal.in", self.goal.parent != nil);
	putInteger("sp.v", self.spoutSpriteSheet.visible);
	putPoint("sp.x", "sp.y", self.spout.position);
	putPart("sp.fr", self.spout);

	putInteger("hud", self.hud != nil);
	if (self.hud != nil)
		putHud(self.hud);
	putInteger("win", self.winScreen != nil);
	[self.winScreen putState];
}

@end

/* ---- scenes ------------------------------------------------------------- */

/* Scenes have numbers, in the order they are met. A scene that has gone leaves its address to another one, so each
 * carries its number itself. */
static const char numberKey;

static int numberOf(CCNode *scene)
{
	OFNumber *number = objc_getAssociatedObject(scene, &numberKey);

	return number == nil ? -1 : [number intValue];
}

static void numberScene(CCNode *scene)
{
	static int count = 0;

	if ([scene isKindOfClass:[CCTransitionScene class]]) {
		numberScene(((CCTransitionScene *)scene).outScene);
		numberScene(((CCTransitionScene *)scene).inScene);
	}
	else if (scene != nil && numberOf(scene) == -1)
		objc_setAssociatedObject(scene, &numberKey, [OFNumber numberWithInt:count++], OBJC_ASSOCIATION_RETAIN);
}

/* "s0", and "(s0>s1)" while one takes the place of the other */
static OFString *nameOf(CCNode *scene)
{
	if ([scene isKindOfClass:[CCTransitionScene class]])
		return [OFString stringWithFormat:@"(%@>%@)", nameOf(((CCTransitionScene *)scene).outScene),
		    nameOf(((CCTransitionScene *)scene).inScene)];
	return scene == nil ? @"nil" : [OFString stringWithFormat:@"s%d", numberOf(scene)];
}

static void putGrid(CCGrid *grid)
{
	char tiles[160];
	size_t count = grid.gridSize.width * grid.gridSize.height;

	for (size_t i = 0; i < count; i++)
		tiles[i] = [grid isTileOn:i] ? '1' : '0';
	tiles[count] = 0;
	putText("grid", "%s", tiles);
}

static void putScene(CCNode *scene)
{
	if ([scene isKindOfClass:[CCTransitionScene class]]) {
		putScene(((CCTransitionScene *)scene).outScene);
		putScene(((CCTransitionScene *)scene).inScene);
		return;
	}
	if (scene == nil)
		return;

	beginGroup("s%d.", numberOf(scene));
	if (scene.grid.active)
		putGrid(scene.grid);
	if ([scene isKindOfClass:[MainMenu class]])
		putMenu((MainMenu *)scene);
	else {
		CCNode *child;
		Whaley *game = nil;

		CCARRAY_FOREACH(scene.children, child)
			if ([child isKindOfClass:[Whaley class]])
				game = (Whaley *)child;
		putInteger("scene.kids", (long)scene.children.count);
		putInteger("scene.v", scene.visible);
		[game putState];
	}
	endGroup();
}

/* Who is offered a new touch, in this order */
static void putTouchDelegates(CCTouchDispatcher *dispatcher)
{
	OFMutableString *names = [OFMutableString string];

	for (CCNode *delegate in dispatcher.delegates) {
		CCNode *scene = delegate;

		while (scene.parent != nil)
			scene = scene.parent;
		[names appendFormat:@"%@%@.%@", names.length > 0 ? @" " : @"",
		    numberOf(scene) == -1 ? @"detached" : nameOf(scene),
		    [delegate isKindOfClass:[MainMenu class]] ? @"menu" :
		    [delegate isKindOfClass:[Whaley class]] ? @"game" :
		    [delegate isKindOfClass:[WhaleyHud class]] ? @"hud" :
		    [delegate isKindOfClass:[WhaleyWinScreen class]] ? @"win" : @"?"];
	}
	putInteger("td.on", dispatcher.dispatchEvents);
	putText("td.h", "%s", names.UTF8String);
}

void putEverything(void)
{
	CCDirector *director = [CCDirector sharedDirector];

	numberScene(director.runningScene);
	putInteger("dir.paused", director.isPaused);
	putInteger("rng.n", (long)ccRandomCount);
	putText("scene", "%s", director.runningScene == nil ? "none" : nameOf(director.runningScene).UTF8String);
	putScene(director.runningScene);
	putTouchDelegates(director.touchDispatcher);
	putGameState([GameState gameState]);
}
