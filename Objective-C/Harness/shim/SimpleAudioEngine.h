/*
 * Reference harness: stand-in for CocosDenshion's SimpleAudioEngine.
 *
 * Nothing is played.  Every request the game makes is appended to the
 * harness event log so that it ends up in the trace.  -isPlaying always
 * answers NO: whether a sound is still audible depends on wall-clock audio
 * playback, which is outside the game state; the trace records the question
 * being asked instead.
 */
#ifndef REF_SIMPLEAUDIOENGINE_H
#define REF_SIMPLEAUDIOENGINE_H
#import <Foundation/Foundation.h>

typedef enum {
	kAMM_FxOnly, kAMM_FxPlusMusic, kAMM_FxPlusMusicIfNoOtherAudio, kAMM_MediaPlayback, kAMM_PlayAndRecord
} tAudioManagerMode;

typedef enum { kAMRBDoNothing, kAMRBStopPlay, kAMRBStop } tAudioManagerResignBehavior;

@interface CDAudioManager : NSObject
+ (CDAudioManager *)sharedManager;
+ (void)configure:(tAudioManagerMode)mode;
- (void)setResignBehavior:(tAudioManagerResignBehavior)resignBehavior autoHandle:(BOOL)autoHandle;
@end

@interface CDSoundSource : NSObject {
	NSString *_file;
	int _serial;
	float _gain;
}
@property (readwrite, nonatomic) float gain;
@property (readwrite, nonatomic) float pitch;
@property (readwrite, nonatomic) float pan;
@property (readwrite, nonatomic) BOOL looping;
@property (readonly) BOOL isPlaying;
- (BOOL)play;
- (BOOL)stop;
- (BOOL)pause;
- (BOOL)rewind;
@end

@interface SimpleAudioEngine : NSObject
+ (SimpleAudioEngine *)sharedEngine;
@property (readwrite) float backgroundMusicVolume;
@property (readwrite) float effectsVolume;
- (void)preloadBackgroundMusic:(NSString *)filePath;
- (void)playBackgroundMusic:(NSString *)filePath;
- (void)playBackgroundMusic:(NSString *)filePath loop:(BOOL)loop;
- (void)stopBackgroundMusic;
- (void)pauseBackgroundMusic;
- (void)resumeBackgroundMusic;
- (void)rewindBackgroundMusic;
- (BOOL)isBackgroundMusicPlaying;
- (unsigned int)playEffect:(NSString *)filePath;
- (void)stopEffect:(unsigned int)soundId;
- (void)preloadEffect:(NSString *)filePath;
- (void)unloadEffect:(NSString *)filePath;
- (CDSoundSource *)soundSourceForFile:(NSString *)filePath;
@end

/* Append one line to the current frame's event list (printf style). */
void ref_event(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
#endif
