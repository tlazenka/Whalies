//
//  Created by Francis Lazenka on 8/18/10.
//

#import "cocos2d.h"
#import "WhaleyScene.h"
#import "ParticleDust.h"
#import "SimpleAudioEngine.h"
#import "GameState.h"

@interface MainMenu : CCLayer {
	CCLabelBMFont *_label1;
	OFMutableDictionary *_levelImages;
	OFMutableArray *_levelImageKeys;
	CCSprite *_bubble;
	CCSprite *_extraBounceBubble;
	CCSprite *_zoomedLevelImage;
	CCSprite *_credits;
	CCTouch *_zoomTouch;
	BOOL _wonGame;
	BOOL _zoomLevelImage;
	long _currentTouchedLevelIndex;
	BOOL _zoomIsScheduled;
	CDSoundSource *_knockSound;
}

@property (nonatomic, retain)CCLabelBMFont *label1;
@property (nonatomic, retain)OFMutableDictionary *levelImages;
// "1" to "6". A loop over the dictionary would come by them in another order each time the game starts, and the
// random angles would go to other pictures.
@property (nonatomic, retain)OFMutableArray *levelImageKeys;
@property (nonatomic, retain)CCSprite *bubble;
@property (nonatomic, retain)CCSprite *extraBounceBubble;
@property (nonatomic, retain)CCSprite *zoomedLevelImage;
@property (nonatomic, retain)CCSprite *credits;
@property (nonatomic, retain)CCTouch *zoomTouch;
@property (nonatomic, readwrite)BOOL wonGame;
@property (nonatomic, readwrite)BOOL zoomLevelImage;
@property (nonatomic, readwrite)long currentTouchedLevelIndex;
@property (nonatomic, readwrite)BOOL zoomIsScheduled;
@property (nonatomic, retain)CDSoundSource *knockSound;

+ (id)initWithLevelsAchieved;

+ (id)initWithLevelsAchieved:(BOOL)firstLaunch;

- (void)setOpacity:(GLubyte)opacity;

- (void)runFadeIn:(ccTime)duration;

@end
