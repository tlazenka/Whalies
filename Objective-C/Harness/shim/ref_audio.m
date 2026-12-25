/* Reference harness: audio requests become trace events (see SimpleAudioEngine.h). */
#import "SimpleAudioEngine.h"

@implementation CDAudioManager
static CDAudioManager *shared_manager = nil;
+ (CDAudioManager *)sharedManager
{
	if (!shared_manager) shared_manager = [[self alloc] init];
	return shared_manager;
}
+ (void)configure:(tAudioManagerMode)mode { (void)mode; }
- (void)setResignBehavior:(tAudioManagerResignBehavior)resignBehavior autoHandle:(BOOL)autoHandle { (void)resignBehavior; (void)autoHandle; }
@end

static int next_source_serial = 0;

@implementation CDSoundSource

- (id)ref_initWithFile:(NSString *)file
{
	if ((self = [super init])) {
		_file = [file copy];
		_serial = next_source_serial++;
		_gain = 1.0f;
		ref_event("snd.source %d %s", _serial, [_file UTF8String]);
	}
	return self;
}

- (void)dealloc
{
	ref_event("snd.free %d", _serial);
	[_file release];
	[super dealloc];
}

- (float)gain { return _gain; }
- (void)setGain:(float)g { _gain = g; ref_event("snd.gain %d %.9g", _serial, (double)g); }
- (float)pitch { return 1; }
- (void)setPitch:(float)p { (void)p; }
- (float)pan { return 0; }
- (void)setPan:(float)p { (void)p; }
- (BOOL)looping { return NO; }
- (void)setLooping:(BOOL)l { (void)l; }
- (BOOL)isPlaying { ref_event("snd.isplaying %d", _serial); return NO; }
- (BOOL)play { ref_event("snd.play %d", _serial); return YES; }
- (BOOL)stop { ref_event("snd.stop %d", _serial); return YES; }
- (BOOL)pause { ref_event("snd.pause %d", _serial); return YES; }
- (BOOL)rewind { ref_event("snd.rewind %d", _serial); return YES; }

@end

@implementation SimpleAudioEngine

static SimpleAudioEngine *shared_engine = nil;

+ (SimpleAudioEngine *)sharedEngine
{
	if (!shared_engine) shared_engine = [[self alloc] init];
	return shared_engine;
}

- (float)backgroundMusicVolume { return 1; }
- (void)setBackgroundMusicVolume:(float)v { (void)v; }
- (float)effectsVolume { return 1; }
- (void)setEffectsVolume:(float)v { (void)v; }
- (void)preloadBackgroundMusic:(NSString *)filePath { (void)filePath; }
- (void)playBackgroundMusic:(NSString *)filePath { [self playBackgroundMusic:filePath loop:YES]; }
- (void)playBackgroundMusic:(NSString *)filePath loop:(BOOL)loop { ref_event("music.play %s %d", [filePath UTF8String], loop ? 1 : 0); }
- (void)stopBackgroundMusic { ref_event("music.stop"); }
- (void)pauseBackgroundMusic { ref_event("music.pause"); }
- (void)resumeBackgroundMusic { ref_event("music.resume"); }
- (void)rewindBackgroundMusic { ref_event("music.rewind"); }
- (BOOL)isBackgroundMusicPlaying { return NO; }
- (unsigned int)playEffect:(NSString *)filePath { ref_event("snd.effect %s", [filePath UTF8String]); return 1; }
- (void)stopEffect:(unsigned int)soundId { (void)soundId; }
- (void)preloadEffect:(NSString *)filePath { (void)filePath; }
- (void)unloadEffect:(NSString *)filePath { (void)filePath; }
- (CDSoundSource *)soundSourceForFile:(NSString *)filePath
{
	return [[[CDSoundSource alloc] ref_initWithFile:filePath] autorelease];
}

@end
