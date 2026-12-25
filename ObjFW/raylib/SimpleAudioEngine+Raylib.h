#import "SimpleAudioEngine.h"

@interface SimpleAudioEngine (Raylib)

/** raylib decodes the music bit by bit, in the thread of the game and only when it is told to. It is half a second ahead
 * at most, so this has to be called in every turn. */
- (void)feedMusic;

@end
