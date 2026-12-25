//
//  Created by Francis Lazenka on 8/23/10.
//

#import "Level.h"

@implementation Level

@synthesize num = _num;
@synthesize checkpointIndex = _checkpointIndex;
@synthesize bubblesUsed = _bubblesUsed;
@synthesize collectiblesCaptured = _collectiblesCaptured;
@synthesize levelImageRotation = _levelImageRotation;
@synthesize totalCollectibles = _totalCollectibles;
@synthesize totalTime = _totalTime;
@synthesize gameMode = _gameMode;
@synthesize scores = _scores;

const long NormalBubble = 0;
const long ExtraBounce = 1;
const long InfiniteBubble = 2;

static OFMutableDictionary *_names = nil;

+ (OFMutableDictionary *)names {
	if (!(_names))
		_names = [[OFMutableDictionary alloc] initWithKeysAndObjects:
				  @"1", @"DRYDOCK AT LIVERPOOL",
				  @"2", @"THE CREATION",
				  @"3", @"IN THE OMNIBUS",
				  @"4", @"LAS MENINAS",
				  @"5", @"THE SCAPEGOAT",
				  @"6", @"PEARL EARRING",
				  nil];
	return _names;
}

+ (void)setName:(OFString *)name ofLevel:(long)num {
	[[self names] setObject:name forKey:[OFString stringWithFormat:@"%ld", num]];
}

+ (id)levelWithNum:(long)num withGameMode:(long)gameMode {
	Level *result = [[[self alloc] init] autorelease];
	result.num = num;
	result.collectiblesCaptured = [OFMutableArray array];
	result.bubblesUsed = 0;
	result.checkpointIndex = -1;
	result.totalTime = 0;
	result.totalCollectibles = 0;
	result.levelImageRotation = [Helpers getRandomLevelImageAngle];
	result.gameMode = gameMode;
	result.scores = [OFMutableDictionary dictionary];
	for (long i = 0; i < 3; i++) {
		Score *newScore = [[Score alloc] init];
		[result.scores setObject:newScore forKey:[OFString stringWithFormat:@"%ld", i]];
		[newScore release];
	}
	return result;
}

- (OFString *)name {
	return [[Level names] objectForKey:[OFString stringWithFormat:@"%ld", self.num]];
}

- (void)encodeWithCoder:(KeyedCoder *)coder {
	[coder encodeInt:self.num forKey:@"num"];
	[coder encodeObject:self.collectiblesCaptured forKey:@"collectiblesCaptured"];
	[coder encodeInt:self.checkpointIndex forKey:@"checkpointIndex"];
	[coder encodeInt:self.bubblesUsed forKey:@"bubblesUsed"];
	[coder encodeFloat:self.totalTime forKey:@"totalTime"];
	[coder encodeFloat:self.levelImageRotation forKey:@"levelImageRotation"];
	[coder encodeInt:self.totalCollectibles forKey:@"totalCollectibles"];
	[coder encodeInt:self.gameMode forKey:@"gameMode"];
	[coder encodeObject:self.scores forKey:@"scores"];
}

- (id)initWithCoder:(KeyedCoder *)coder {
	self = [super init];
	self.num = [coder decodeIntForKey:@"num"];
	self.collectiblesCaptured = (OFMutableArray *)[coder decodeObjectForKey:@"collectiblesCaptured"];
	self.checkpointIndex = [coder decodeIntForKey:@"checkpointIndex"];
	self.bubblesUsed = [coder decodeIntForKey:@"bubblesUsed"];
	self.totalTime = [coder decodeFloatForKey:@"totalTime"];
	self.levelImageRotation = [coder decodeFloatForKey:@"levelImageRotation"];
	self.totalCollectibles = [coder decodeIntForKey:@"totalCollectibles"];
	self.gameMode = [coder decodeIntForKey:@"gameMode"];
	self.scores = (OFMutableDictionary *)[coder decodeObjectForKey:@"scores"];
	return self;
}

- (void)dealloc {
	self.collectiblesCaptured = nil;
	self.scores = nil;
	[super dealloc];
}

@end
