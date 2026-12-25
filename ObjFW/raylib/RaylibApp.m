/*
 * The game in a window of raylib's: see Desktop/DesktopApp.h.
 */
#import "DesktopApp.h"
#import "CCRaylibPainter.h"
#import "SimpleAudioEngine+Raylib.h"

@interface RaylibApp : DesktopApp
{
	CCRaylibPainter	*_painter;
	BOOL			_isPressed;
}
@end

OF_APPLICATION_DELEGATE(RaylibApp)

@implementation RaylibApp

-(OFString *) programFolder
{
	return [OFString stringWithUTF8String:GetApplicationDirectory()];
}

-(void) openWindow
{
	CCSize screen = self.screen;

	SetTraceLogLevel(LOG_WARNING);
	SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
	InitWindow(screen.width, screen.height, "Whaley");
	if( ! IsWindowReady() )
		[self failWith:@"There is no window."];

	int monitor = GetCurrentMonitor();
	Vector2 corner = GetMonitorPosition(monitor);
	// raylib knows how high the monitor is, but not how much of that a menu bar and a dock take.
	float scale = windowScale(screen, GetMonitorHeight(monitor) - 100);
	int width = screen.width * scale, height = screen.height * scale;

	SetWindowMinSize(screen.width / 2, screen.height / 2);
	SetWindowSize(width, height);
	SetWindowPosition(corner.x + (GetMonitorWidth(monitor) - width) / 2, corner.y + (GetMonitorHeight(monitor) - height) / 2);
	SetTargetFPS(60);
	SetExitKey(KEY_NULL);	// or it would be Esc
	_painter = [[CCRaylibPainter alloc] initWithSize:screen];
}

-(void) closeWindow
{
	[_painter release];
	if( IsAudioDeviceReady() )
		CloseAudioDevice();
	CloseWindow();
}

-(double) time
{
	return GetTime();
}

-(void) paint:(CCDrawList *)list
{
	[_painter paint:list];
}

/** EndDrawing() waits by itself, as SetTargetFPS() has told it to, and then looks what has happened to the window. */
-(void) showAndWait:(double)seconds
{
	[[SimpleAudioEngine sharedEngine] feedMusic];
	BeginDrawing();
	[_painter show];
	EndDrawing();
}

-(void) idle
{
	[self showAndWait:0];
	WaitTime(0.05);
}

/** raylib has no events, but says how things are now. The mouse is all there is of fingers: raylib's desktop platform
 doesn't know touch screens.
 */
-(BOOL) handleEvents
{
	if( IsWindowMinimized() || IsWindowHidden() )
		[self enterBackground];
	else {
		[self enterForeground];
		if( IsWindowFocused() )
			[self becomeActive];
		else
			[self resignActive];
	}

	BOOL isPressed = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
	CCPoint point = [_painter convertToView:GetMousePosition()];

	if( isPressed && ! _isPressed )
		[self finger:0 touchesAt:point];
	else if( isPressed )
		[self finger:0 movesTo:point];
	else if( _isPressed )
		[self fingerLifts:0];
	_isPressed = isPressed;

	return ! WindowShouldClose();
}

@end
