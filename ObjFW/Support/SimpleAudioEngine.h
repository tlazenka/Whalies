/*
 * The part of CocosDenshion the game uses: cocos2d's sound engine, which plays with AVAudioPlayer and OpenAL on iOS.
 *
 * There are three implementations: those in SDL/ and raylib/ play the sounds, and the one in tests/ writes down what the
 * game asks for.
 */
#import <ObjFW/ObjFW.h>

/** A sound that is loaded and can be played again and again, once at a time. */
@interface CDSoundSource : OFObject {
	float _gain;
	void *_track;	/* what the implementation plays it with */
	int _number;	/* tests */
}

/** How loud it is: from 0 to 1 */
@property (nonatomic, readwrite) float gain;
@property (nonatomic, readonly) BOOL isPlaying;

- (id)initWithFile:(OFString *)file;

/** Plays it from the start, also if it is playing. */
- (BOOL)play;
- (BOOL)stop;

@end

@interface SimpleAudioEngine : OFObject {
	BOOL _musicWaits;
	void *_musicTrack;
	BOOL _musicIsWanted, _musicLoops;
}

+ (SimpleAudioEngine *)sharedEngine;

/** While the app isn't active, the music waits. On iOS CocosDenshion sees to that by itself. */
@property (nonatomic, readwrite) BOOL musicWaits;

/** There is one piece of music at a time. */
- (void)playBackgroundMusic:(OFString *)file loop:(BOOL)loop;
- (void)pauseBackgroundMusic;
- (void)resumeBackgroundMusic;

/** Plays a sound once. */
- (void)playEffect:(OFString *)file;

- (CDSoundSource *)soundSourceForFile:(OFString *)file;

@end
