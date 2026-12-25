/*
 * SimpleAudioEngine on raylib. If there is nothing to play on, the game is silent.
 */
#import "SimpleAudioEngine+Raylib.h"
#import "cocos2d.h"

#include <raylib.h>

static const char *pathOfFile(OFString *file)
{
	return [[CCFileUtils sharedFileUtils] fullPathForFilename:file].UTF8String;
}

/** The sound in a file, which is loaded once. If there is none, or nothing to play it on, it is empty, and all of
 * raylib's functions do nothing with that. */
static Sound soundOfFile(OFString *file)
{
	static OFMutableDictionary *cache = nil;	/* file names and OFData with a Sound */
	OFData *data = [cache objectForKey:file];

	if (data == nil) {
		Sound sound = { 0 };

		if (IsAudioDeviceReady())
			sound = LoadSound(pathOfFile(file));
		if (cache == nil)
			cache = [[OFMutableDictionary alloc] init];
		data = [OFData dataWithItems:&sound count:1 itemSize:sizeof(sound)];
		[cache setObject:data forKey:file];
	}
	return *(const Sound *)data.items;
}

/** The same for a piece of music. It is a place in the file as well, so there is one of each piece. */
static Music *musicOfFile(OFString *file)
{
	static OFMutableDictionary *cache = nil;	/* file names and OFMutableData with a Music */
	OFMutableData *data = [cache objectForKey:file];

	if (data == nil) {
		Music music = { 0 };

		if (IsAudioDeviceReady())
			music = LoadMusicStream(pathOfFile(file));
		if (cache == nil)
			cache = [[OFMutableDictionary alloc] init];
		data = [OFMutableData dataWithItems:&music count:1 itemSize:sizeof(music)];
		[cache setObject:data forKey:file];
	}
	return data.mutableItems;
}

@implementation CDSoundSource

@synthesize gain = _gain;

/* An alias plays the samples of another sound by itself. */
- (id)initWithFile:(OFString *)file {
	if ((self = [super init])) {
		_gain = 1;
		_track = OFAllocMemory(1, sizeof(Sound));
		*(Sound *)_track = LoadSoundAlias(soundOfFile(file));
	}
	return self;
}

- (void)dealloc {
	if (_track != NULL)
		UnloadSoundAlias(*(Sound *)_track);
	OFFreeMemory(_track);
	[super dealloc];
}

- (void)setGain:(float)gain {
	_gain = gain;
	SetSoundVolume(*(Sound *)_track, gain);
}

- (BOOL)isPlaying {
	return IsSoundPlaying(*(Sound *)_track);
}

- (BOOL)play {
	PlaySound(*(Sound *)_track);
	return IsSoundValid(*(Sound *)_track);
}

- (BOOL)stop {
	StopSound(*(Sound *)_track);
	return IsSoundValid(*(Sound *)_track);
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

- (id)init {
	if ((self = [super init]))
		InitAudioDevice();
	return self;
}

/* The music plays if the game wants it to and the app is active. A piece that has come to its end begins again when it
 * is resumed, like that of an AVAudioPlayer. */
- (void)updateMusic {
	Music *music = _musicTrack;

	if (music == NULL)
		return;
	if (!_musicIsWanted || _musicWaits)
		PauseMusicStream(*music);
	else {
		ResumeMusicStream(*music);
		if (!IsMusicStreamPlaying(*music))
			PlayMusicStream(*music);
	}
}

- (void)setMusicWaits:(BOOL)waits {
	if (waits != _musicWaits) {
		_musicWaits = waits;
		[self updateMusic];
	}
}

- (void)playBackgroundMusic:(OFString *)file loop:(BOOL)loop {
	if (_musicTrack != NULL)
		StopMusicStream(*(Music *)_musicTrack);

	Music *music = musicOfFile(file);

	music->looping = loop;
	PlayMusicStream(*music);
	_musicTrack = music;
	_musicIsWanted = YES;
	[self updateMusic];
}

- (void)pauseBackgroundMusic {
	_musicIsWanted = NO;
	[self updateMusic];
}

- (void)resumeBackgroundMusic {
	_musicIsWanted = YES;
	[self updateMusic];
}

- (void)playEffect:(OFString *)file {
	PlaySound(soundOfFile(file));
}

- (CDSoundSource *)soundSourceForFile:(OFString *)file {
	return [[[CDSoundSource alloc] initWithFile:file] autorelease];
}

@end

@implementation SimpleAudioEngine (Raylib)

- (void)feedMusic {
	if (_musicTrack != NULL)
		UpdateMusicStream(*(Music *)_musicTrack);
}

@end
