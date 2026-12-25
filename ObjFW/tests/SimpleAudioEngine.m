/*
 * SimpleAudioEngine for the tests: it plays nothing and writes down what the game asks for, as the recordings have it.
 */
#import "SimpleAudioEngine.h"
#import "Replay.h"

@implementation CDSoundSource

@synthesize gain = _gain;

- (id)initWithFile:(OFString *)file {
	static int count = 0;

	if ((self = [super init])) {
		_number = count++;
		writeEvent("snd.source %d %s", _number, file.UTF8String);
	}
	return self;
}

- (void)dealloc {
	writeEvent("snd.free %d", _number);
	[super dealloc];
}

- (void)setGain:(float)gain {
	_gain = gain;
	writeEvent("snd.gain %d %.9g", _number, gain);
}

/* Whether a sound is still to be heard is not a matter of the game's own time, so the recordings always say no. */
- (BOOL)isPlaying {
	writeEvent("snd.isplaying %d", _number);
	return NO;
}

- (BOOL)play {
	writeEvent("snd.play %d", _number);
	return YES;
}

- (BOOL)stop {
	writeEvent("snd.stop %d", _number);
	return YES;
}

@end

@implementation SimpleAudioEngine

@synthesize musicWaits = _musicWaits;

+ (SimpleAudioEngine *)sharedEngine {
	static SimpleAudioEngine *engine = nil;

	if (engine == nil)
		engine = [[self alloc] init];
	return engine;
}

- (void)playBackgroundMusic:(OFString *)file loop:(BOOL)loop {
	writeEvent("music.play %s %d", file.UTF8String, loop);
}

- (void)pauseBackgroundMusic {
	writeEvent("music.pause");
}

- (void)resumeBackgroundMusic {
	writeEvent("music.resume");
}

- (void)playEffect:(OFString *)file {
	writeEvent("snd.effect %s", file.UTF8String);
}

- (CDSoundSource *)soundSourceForFile:(OFString *)file {
	return [[[CDSoundSource alloc] initWithFile:file] autorelease];
}

@end
