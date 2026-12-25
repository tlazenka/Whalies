//
//  Created by Francis Lazenka on 9/6/10.
//

#import "GameState.h"

@implementation GameState

@synthesize levelsAchieved = _levelsAchieved;
@synthesize levels = _levels;
@synthesize hasExtraBounce = _hasExtraBounce;
@synthesize transparentGameTitleCharacters = _transparentGameTitleCharacters;
@synthesize transparentCredits = _transparentCredits;

static GameState *_gameState = nil;
static OFString *_documentsDirectory = nil;

+ (GameState *)gameState {
	if (!(_gameState)) {
		[GameState loadGameStateFromFile];
	}

	return _gameState;
}

+ (id)alloc {
	CCAssert(_gameState == nil, @"Attempted to allocate a second instance of a singleton.");
	_gameState = [super alloc];
	return _gameState;
}

- (id)init {
	self = [super init];
	if (self != nil) {
		self.levels = [OFMutableArray arrayWithCapacity:NumLevels];
		self.transparentGameTitleCharacters = [OFMutableArray arrayWithCapacity:[GameName1 length]];
		for (long i = 0; i < (long)[GameName1 length]; i++) {
			[self.transparentGameTitleCharacters addObject:[OFNull null]];
		}
		//[self.transparentGameTitleCharacters insertObject:[OFNumber numberWithInt:1] atIndex:6];
	}

	return self;
}

+ (void)saveGameStateToFile {
	OFString* savePath = [self makeSavePath];
	[KeyedArchiver archiveRootObject:_gameState toFile:savePath];
}

+ (void)loadGameStateFromFile {
	_gameState = nil;
	@try {
		[KeyedUnarchiver unarchiveObjectWithFile:[self makeSavePath]
										 classes:[OFArray arrayWithObjects:[GameState class], [Level class], [Score class], nil]];
	} @catch (OFException *e) {
		// not a saved game
		OFLog(@"%@", e);
		_gameState = nil;
	}
	if (_gameState == nil) {
		[[GameState alloc] init];
		_gameState.levelsAchieved = 1;
		_gameState.hasExtraBounce = YES;
		_gameState.transparentCredits = NO;
		for (long i = 0; i < MaxNumLevels; i++) {
			Level *level = [Level levelWithNum:i + 1 withGameMode:NormalBubble];
			level.levelImageRotation = [Helpers getRandomLevelImageAngle];
			[_gameState.levels insertObject:level atIndex:i];
		}
	}
}

- (id)retain {
	return self;
}

- (unsigned int)retainCount {
	//denotes an object that cannot be released
	return UINT_MAX;
}

- (void)release {
	//never release
}

- (id)autorelease {
	return self;
}

+ (void)setDocumentsDirectory:(OFString *)path {
	[_documentsDirectory release];
	_documentsDirectory = [path copy];
}

+ (OFString *)makeSavePath {
	return [_documentsDirectory stringByAppendingPathComponent:GameStateFile];
}

- (void)encodeWithCoder:(KeyedCoder *)coder {
	[coder encodeInt:self.levelsAchieved forKey:@"levelsAchieved"];
	[coder encodeBool:self.hasExtraBounce forKey:@"hasExtraBounce"];
	[coder encodeObject:self.levels forKey:@"levels"];
	[coder encodeObject:self.transparentGameTitleCharacters forKey:@"transparentGameTitleCharacters"];
	[coder encodeBool:self.transparentCredits forKey:@"transparentCredits"];
}

- (id)initWithCoder:(KeyedCoder *)coder {
	self = [super init];
	self.levelsAchieved = [coder decodeIntForKey:@"levelsAchieved"];
	self.hasExtraBounce = [coder decodeBoolForKey:@"hasExtraBounce"];
	self.levels = (OFMutableArray *)[coder decodeObjectForKey:@"levels"];
	self.transparentGameTitleCharacters = (OFMutableArray *)[coder decodeObjectForKey:@"transparentGameTitleCharacters"];
	self.transparentCredits = [coder decodeBoolForKey:@"transparentCredits"];
	return self;
}

@end
