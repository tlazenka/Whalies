//
//  Created by Francis Lazenka on 8/23/10.
//

#import "cocos2d.h"
#import "Helpers.h"
#import "KeyedArchiver.h"
#import "Score.h"

@interface Level : OFObject<KeyedCoding> {
	long _num;
	long _checkpointIndex;
	long _bubblesUsed;
	double _totalTime;
	long _totalCollectibles;
	double _levelImageRotation;
	OFMutableArray *_collectiblesCaptured;
	long _gameMode;
	OFMutableDictionary *_scores;
}

extern long const NormalBubble;
extern long const ExtraBounce;
extern long const InfiniteBubble;

@property (nonatomic, readwrite)long num;
@property (nonatomic, readwrite)long checkpointIndex;
@property (nonatomic, readwrite)long bubblesUsed;
@property (nonatomic, readwrite)double totalTime;
@property (nonatomic, readwrite)long totalCollectibles;
@property (nonatomic, readwrite)double levelImageRotation;
@property (nonatomic, retain)OFMutableArray *collectiblesCaptured;
@property (nonatomic, readwrite)long gameMode;
@property (nonatomic, retain)OFMutableDictionary *scores;

+ (id)levelWithNum:(long)num withGameMode:(long)gameMode;

// Another name for one of the levels: the recorded games know three of them by the names they had in 2010.
+ (void)setName:(OFString *)name ofLevel:(long)num;

- (OFString *)name;

@end
