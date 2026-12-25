//
//  Created by Francis Lazenka on 7/25/10.
//

#import "cocos2d.h"
#import "SimpleAudioEngine.h"
#import "Helpers.h"
#import "GameObject.h"
#import "Player.h"
#import "Projectile.h"
#import "Hazard.h"
#import "Collectible.h"
#import "Level.h"
#import "WhaleyHud.h"
#import "MainMenu.h"
#import "GameState.h"

@class WhaleyHud;
@class WhaleyWinScreen;

@interface Whaley : CCLayer {
	long _numBubbles;
	double _ceilingFactor;
	BOOL _waterLevel;
	BOOL _touchSustained;
	long _phase;
	BOOL _hasInfiniteBubbles;
	long _defaultBounces;
	CCPoint _currentLocation;
	BOOL _allowMiddleBounce;
	CCTMXTiledMap *_tileMap;
	CCTMXLayer *_background;
	CCTMXLayer *_meta;
	Player *_player;
	OFMutableArray *_hazards;
	OFMutableArray *_projectiles;
	OFMutableArray *_collectibles;
	WhaleyHud *_hud;
	WhaleyWinScreen *_winScreen;
	BOOL _isPaused;
	GameObject *_goal;
	Level *_level;
	OFString *_tmxFile;
	CDSoundSource *_bounceSound;
	CDSoundSource *_flameSound;
	CDSoundSource *_jumpSound;
	CDSoundSource *_collectibleSound;
	CDSoundSource *_goalSound;
	CDSoundSource *_bgSound;
	CCSpriteBatchNode *_spoutSpriteSheet;
	CCSprite *_spout;
	OFString *_bubbleFileName;
}

@property (nonatomic, retain)CCTMXTiledMap *tileMap;
@property (nonatomic, retain)CCTMXLayer *background;
@property (nonatomic, retain)CCTMXLayer *meta;
@property (nonatomic, retain)Player *player;
@property (nonatomic, retain)OFMutableArray *hazards;
@property (nonatomic, retain)OFMutableArray *projectiles;
@property (nonatomic, retain)OFMutableArray *collectibles;
@property (nonatomic, retain)WhaleyHud *hud;
@property (nonatomic, retain)WhaleyWinScreen *winScreen;
@property (nonatomic, readwrite)BOOL isPaused;
@property (nonatomic, retain)GameObject *goal;
@property (nonatomic, retain)Level *level;

@property (nonatomic, retain)OFString *tmxFile;

@property (nonatomic, retain)CDSoundSource *bounceSound;
@property (nonatomic, retain)CDSoundSource *flameSound;
@property (nonatomic, retain)CDSoundSource *jumpSound;
@property (nonatomic, retain)CDSoundSource *collectibleSound;
@property (nonatomic, retain)CDSoundSource *goalSound;
@property (nonatomic, retain)CDSoundSource *bgSound;

@property (nonatomic, retain)CCSpriteBatchNode *spoutSpriteSheet;
@property (nonatomic, retain)CCSprite *spout;
@property (nonatomic, retain)OFString *bubbleFileName;

- (BOOL)playerIsRestingOnGroundTile;

- (void)releaseRetained;

+ (id)scene:(Level *)level withGameMode:(long)gameMode;

- (id)initWithLevel:(Level *)level withGameMode:(long)gameMode;

- (void)switchPhase:(ccTime)dt;

- (long)calculateScore;

@end
