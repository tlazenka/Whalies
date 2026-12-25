//
//  Created by Francis Lazenka on 9/6/10.
//

#import "cocos2d.h"
#import "Constants.h"
#import "Level.h"

//http://www.cocos2d-iphone.org/forum/topic/737#post-8224

@interface GameState : OFObject<KeyedCoding> {
	long _levelsAchieved;
	BOOL _hasExtraBounce;
	BOOL _transparentCredits;
	OFMutableArray *_levels;
	OFMutableArray *_transparentGameTitleCharacters;
}

@property (nonatomic, readwrite)long levelsAchieved;
@property (nonatomic, readwrite)BOOL hasExtraBounce;
@property (nonatomic, readwrite)BOOL transparentCredits;
@property (nonatomic, retain)OFMutableArray *levels;
@property (nonatomic, retain)OFMutableArray *transparentGameTitleCharacters;

+ (GameState *)gameState;
+ (void)loadGameStateFromFile;
+ (void)saveGameStateToFile;
+ (OFString *)makeSavePath;

// The folder the saved game is kept in. On iOS it is the app's own.
+ (void)setDocumentsDirectory:(OFString *)path;

@end
