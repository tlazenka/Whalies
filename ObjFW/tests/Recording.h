/*
 * A recording of the original game: a file of Recordings/traces, which Objective-C/Harness/src/driver.m has made. It begins
 * with how the game was started. Then it has, step by step, what the outside world did,
 *
 *     B   the game starts                     V   the display shows a frame, and the time
 *     I   a finger goes down, moves, ...      A   something happens to the app
 *
 * and after each step what came of it:
 *
 *     O   a sound, or a game that is saved    F   a frame is drawn, and the time that has passed for the game
 *     S   a part of the game's state has changed
 */
#import "cocos2d.h"

@class AppController;

@interface Recording : OFObject {
	OFString *_name;
	OFMutableData *_data;
	const char *_line;
	size_t _lineNumber, _refreshes;

	CCSize _screen;
	long _level, _mode;
	AppController *_app;
	CCTouch *_touch;
}

@property (nonatomic, readonly) OFString *name;
/* The next line, and its number. After the last one it is empty. */
@property (nonatomic, readonly) const char *line;
@property (nonatomic, readonly) size_t lineNumber;
/* how often the display has shown a frame */
@property (nonatomic, readonly) size_t refreshes;

/* An OFException is thrown if this isn't a recording. */
- (id)initWithContentsOfFile:(OFString *)path;

- (BOOL)lineBeginsWith:(const char *)start;
- (void)skipLine;

/* Reads the beginning, and has the game find the saved game that the original found. */
- (void)prepare;

/* The next line is a step: does that with the game, and goes on to the line after it. */
- (void)doStep;

@end

/* Where the game is saved while a recording is played: a new folder. removeDocuments() takes it away again. */
void makeDocuments(void);
void removeDocuments(void);
