/*
 * SimpleAudioEngine on SDL_mixer. If there is nothing to play on, the game is silent.
 */
#import "SimpleAudioEngine.h"
#import "cocos2d.h"

#include <SDL3_mixer/SDL_mixer.h>

static MIX_Mixer *mixer;

/** A sound file. The short ones are kept as they are played, the music is decoded on the way. */
static MIX_Audio *audioOfFile(OFString *file)
{
	static OFMutableDictionary *cache = nil;	// file names and OFValues with pointers
	OFValue *value = [cache objectForKey:file];

	if (value == nil) {
		OFString *path = [[CCFileUtils sharedFileUtils] fullPathForFilename:file];
		BOOL isShort = [[OFFileManager defaultManager] fileExistsAtPath:path] &&
		    [[OFFileManager defaultManager] attributesOfItemAtPath:path].fileSize < 1000000;
		MIX_Audio *audio = MIX_LoadAudio(mixer, path.UTF8String, isShort);

		if (audio == NULL)
			CCLOGWARN(@"%@: %s", path, SDL_GetError());
		if (cache == nil)
			cache = [[OFMutableDictionary alloc] init];
		value = [OFValue valueWithPointer:audio];
		[cache setObject:value forKey:file];
	}
	return [value pointerValue];
}

/** Plays from the start, also what is playing already. */
static BOOL play(MIX_Track *track, BOOL loop)
{
	SDL_PropertiesID options = SDL_CreateProperties();

	SDL_SetNumberProperty(options, MIX_PROP_PLAY_LOOPS_NUMBER, loop ? -1 : 0);

	BOOL plays = MIX_PlayTrack(track, options);

	SDL_DestroyProperties(options);
	return plays;
}

@implementation CDSoundSource

@synthesize gain = _gain;

- (id)initWithFile:(OFString *)file {
	if ((self = [super init])) {
		_gain = 1;
		_track = MIX_CreateTrack(mixer);
		MIX_SetTrackAudio(_track, audioOfFile(file));
	}
	return self;
}

- (void)dealloc {
	MIX_DestroyTrack(_track);
	[super dealloc];
}

- (void)setGain:(float)gain {
	_gain = gain;
	MIX_SetTrackGain(_track, gain);
}

- (BOOL)isPlaying {
	return MIX_TrackPlaying(_track);
}

- (BOOL)play {
	return play(_track, NO);
}

- (BOOL)stop {
	return MIX_StopTrack(_track, 0);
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
	if ((self = [super init])) {
		if (MIX_Init())
			mixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
		if (mixer == NULL)
			CCLOGWARN(@"There will be no sound: %s", SDL_GetError());
		_musicTrack = MIX_CreateTrack(mixer);
	}
	return self;
}

/* The music plays if the game wants it to and the app is active. A piece that has come to its end begins again when it
 * is resumed, like that of an AVAudioPlayer. */
- (void)updateMusic {
	if (!_musicIsWanted || _musicWaits)
		MIX_PauseTrack(_musicTrack);
	else if (MIX_TrackPaused(_musicTrack))
		MIX_ResumeTrack(_musicTrack);
	else if (!MIX_TrackPlaying(_musicTrack))
		play(_musicTrack, _musicLoops);
}

- (void)setMusicWaits:(BOOL)waits {
	if (waits != _musicWaits) {
		_musicWaits = waits;
		[self updateMusic];
	}
}

- (void)playBackgroundMusic:(OFString *)file loop:(BOOL)loop {
	MIX_StopTrack(_musicTrack, 0);
	MIX_SetTrackAudio(_musicTrack, audioOfFile(file));
	_musicIsWanted = YES;
	_musicLoops = loop;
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
	MIX_PlayAudio(mixer, audioOfFile(file));
}

- (CDSoundSource *)soundSourceForFile:(OFString *)file {
	return [[[CDSoundSource alloc] initWithFile:file] autorelease];
}

@end
