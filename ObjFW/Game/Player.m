//
//  Created by Francis Lazenka on 8/2/10.
//

#import "Player.h"

@implementation Player

@synthesize spoutAction;

@synthesize airMode;
@synthesize isMovingLaterally;
@synthesize isDead;
@synthesize hasWon;
@synthesize jumpDiff;
@synthesize yAdd;
@synthesize xAdd;
@synthesize groundYpos;
@synthesize desiredPos;
@synthesize moveAction;

+ (Player *)initDefaults:(OFString *)file {
	return [Player
			initWithFile:file
			withAirMode:GROUNDED
			withIsMovingLaterally:NO
			withJumpDiff:2
			withYadd:NormYspd
			withXadd:NormXspd
			withGroundYpos:0
			withDesiredPos:ccp(0, 0)];
}

+ (Player *)initWithFile:(OFString *)file
			 withAirMode:(BOOL)airmode
   withIsMovingLaterally:(BOOL)movinglaterally
			withJumpDiff:(bool)jumpdiff
				withYadd:(bool)yadd
				withXadd:(bool)xadd
		  withGroundYpos:(double)groundypos
		  withDesiredPos:(CCPoint)desiredpos {

	Player *player = [Player spriteWithSpriteFrameName:file];

	if (player) {
		player.airMode = airmode;
		player.isMovingLaterally = movinglaterally;
		player.jumpDiff = jumpdiff;
		player.yAdd = yadd;
		player.xAdd = xadd;
		player.groundYpos = groundypos;
		player.desiredPos = desiredpos;
		player.anchorPoint = ccp(0, 0);
		player.isDead = NO;
		player.hasWon = NO;

		OFString *playerImage = ([GameState gameState].levelsAchieved > NumLevels) ? (@"player-win") : (@"player");

		OFMutableArray *moveAnimFrames = [OFMutableArray array];
		for (long i = 1; i <= 3; ++i) {
			[moveAnimFrames addObject:
			 [[CCSpriteFrameCache sharedSpriteFrameCache] spriteFrameByName:
			  [OFString stringWithFormat:@"%@%ld.png", playerImage, i]]];
		}
		CCAnimation *moveAnim = [CCAnimation animationWithSpriteFrames:moveAnimFrames delay:0.25f];
			player.moveAction = [CCRepeatForever actionWithAction:
							 [CCAnimate actionWithAnimation:moveAnim]];
		[player runAction:player.moveAction];
	}

	return player;
}

- (BOOL)sqcky:(CCPoint)position withTileMap:(CCTMXTiledMap *)tileMap {
	long y = (long)position.y;
	long height = (long)tileMap.tileSize.height;

	switch (self.yAdd) {
		case 1:
			return ((y % height) == 0);
		case 2:
			return ((y % height) == 0)
			|| (((y - 1) % height) == 0);
		case 3:
			return ((y % height) == 0)
			|| (((y - 1) % height) == 0)
			|| (((y - 2) % height) == 0);
	}
	return NO;
}

- (void)dealloc {
	self.moveAction = nil;
	self.spoutAction = nil;
	[[CCSpriteFrameCache sharedSpriteFrameCache] removeUnusedSpriteFrames];

	[super dealloc];
}
@end
