/*
 * The game in a window, for gray-whale-objfw-sdl and gray-whale-objfw-raylib: [--resources=DIR] [--documents=DIR] [--small-screen]
 *
 *     --resources    the game's pictures, sounds and maps: Assets
 *     --documents    where the game is saved, if not where this system keeps an app's data
 *     --small-screen the game as on an iPhone with 480 points in height, not 568
 *
 * The window stands in for the phone. The mouse is a finger; a window that isn't the active one is an app that isn't,
 * as during a call; a window that is minimized is an app in the background; and to close it is to leave the app.
 *
 * This is everything about that which has nothing to do with who makes the window. SDL/SDLApp.m and raylib/RaylibApp.m
 * do that: each is a subclass with the methods of the category below.
 */
#import "cocos2d.h"

@class AppController;

@interface DesktopApp : OFObject <OFApplicationDelegate>
{
	CCSize			_screen;
	AppController	*_app;
	BOOL			_isActive, _isInBackground;

	// the finger on the screen, and which of several it is
	CCTouch			*_touch;
	uint64_t		_finger;

	// time that has passed and that the game has not been given yet, in seconds
	double			_timeLeft;
	double			_lastTime;
	size_t			_refreshes;
}

/** The size of the game's screen in points */
@property (nonatomic,readonly) CCSize screen;

/** Ends the program with a message. */
-(void) failWith:(OFString *)message;

// What the window's events come to. Points are the game's, from the top left of its screen; what isn't on it is ignored.

-(void) becomeActive;
-(void) resignActive;
-(void) enterForeground;
-(void) enterBackground;
-(void) receiveMemoryWarning;

/** The game knows one finger. While it is on the screen, others are ignored. */
-(void) finger:(uint64_t)finger touchesAt:(CCPoint)point;
-(void) finger:(uint64_t)finger movesTo:(CCPoint)point;
-(void) fingerLifts:(uint64_t)finger;
-(void) fingerIsCancelled:(uint64_t)finger;

@end

/** What the subclasses have */
@interface DesktopApp (Window)

/** The folder the program is in, or nil if the system doesn't say */
-(OFString *) programFolder;

/** Opens a window for the game's screen. */
-(void) openWindow;
-(void) closeWindow;

/** Tells the methods above what has happened. Returns whether the window is still wanted. */
-(BOOL) handleEvents;

/** Paints a new frame. */
-(void) paint:(CCDrawList *)list;
/** Shows the last frame. If the display doesn't make it wait, it waits for so many seconds. */
-(void) showAndWait:(double)seconds;
/** Waits while the app is in the background: until something happens, or for a moment. */
-(void) idle;

/** Seconds on a clock that nobody sets */
-(double) time;

@end

/** How much larger than the game's screen a window can be on a desktop of this height, at most twice: with room for a
 title bar.
 */
float windowScale(CCSize screen, float desktopHeight);
