/*
 * raylib's sound on an iPhone, an iPad, or a Mac with Catalyst. raudio.c is taken in as it is, but as Objective-C, because miniaudio speaks to
 * AVAudioSession there.
 *
 * raudio.c starts miniaudio as if somebody wanted to record, too. The sound would come out of the loudspeaker then although there are
 * headphones, also when the phone is switched to silent, and what another app plays would stop. So miniaudio is taken in first, with what
 * raudio.c leaves out of it, and gets the configuration of a game.
 */
#import <AVFoundation/AVFoundation.h>
#import <Foundation/Foundation.h>

#include "raylib.h"

#define MA_MALLOC RL_MALLOC
#define MA_FREE RL_FREE
#define MA_NO_JACK
#define MA_NO_WAV
#define MA_NO_FLAC
#define MA_NO_MP3
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#define MA_NO_GENERATION
#define MA_COINIT_VALUE 2
#define MINIAUDIO_IMPLEMENTATION
#include "external/miniaudio.h"

static ma_context_config of_a_game(void)
{
    ma_context_config config = ma_context_config_init();
    config.coreaudio.sessionCategory = ma_ios_session_category_ambient;
    return config;
}
#define ma_context_config_init of_a_game
#include "raudio.c"
#undef ma_context_config_init

#include "sound.h"

static bool wanted;

static void start_or_stop(void)
{
    if (!AUDIO.System.isReady || wanted == (ma_device_get_state(&AUDIO.System.device) == ma_device_state_started)) return;
    if (!wanted) ma_device_stop(&AUDIO.System.device);
    else if ([AVAudioSession.sharedInstance setActive:YES error:nil]) ma_device_start(&AUDIO.System.device);
}

void uikit_sound(bool heard)
{
    static id<NSObject> watching;
    wanted = heard;
    start_or_stop();
    /* When somebody calls, miniaudio stops the device. After that it only says that the call is over. */
    if (!watching)
        watching = [NSNotificationCenter.defaultCenter addObserverForName:AVAudioSessionInterruptionNotification object:nil queue:NSOperationQueue.mainQueue
                                                               usingBlock:^(NSNotification *note) {
            const NSNumber *kind = note.userInfo[AVAudioSessionInterruptionTypeKey];
            if (kind.unsignedIntegerValue == AVAudioSessionInterruptionTypeEnded) start_or_stop();
        }];
}
