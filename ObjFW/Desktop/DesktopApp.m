#import "DesktopApp.h"
#import "AppDelegate.h"
#import "GameState.h"

// The game was written for a display that shows 60 frames a second: that is how often it gets a turn, whatever this
// one does.
static const double RefreshInterval = 1.0 / 60;

float windowScale(CCSize screen, float desktopHeight)
{
	float scale = 2;

	while( scale > 1 && screen.height * scale > desktopHeight - 40 )
		scale -= 0.25f;
	return scale;
}

@interface DesktopApp ()
-(void) takeTurn;
-(void) endTouch:(SEL)selector;
@end

@implementation DesktopApp

@synthesize screen = _screen;

#pragma mark Start

-(void) failWith:(OFString *)message
{
	[OFStdErr writeFormat:@"%@: %@\n", [OFApplication programName], message];
	[OFApplication terminateWithStatus:1];
}

static BOOL hasResources(OFString *folder)
{
	return [[OFFileManager defaultManager] fileExistsAtPath:[folder stringByAppendingPathComponent:@"game_font.fnt"]];
}

/** Beside the program, where an installed game has them, in the app for a Mac around it, or in this repository */
-(OFString *) findResources
{
	OFMutableArray *places = [OFMutableArray arrayWithObjects:@"Assets", @"../Assets", nil];
	OFString *folder = [self programFolder];

	if( folder != nil ) {
		[places insertObject:[folder stringByAppendingPathComponent:@"resources"] atIndex:0];
		[places insertObject:[folder stringByAppendingPathComponent:@"../Resources"] atIndex:1];
		[places addObject:[folder stringByAppendingPathComponent:@"../../Assets"]];
		[places addObject:[folder stringByAppendingPathComponent:@"../../../Assets"]];
	}
	for( OFString *place in places )
		if( hasResources(place) )
			return place;
	return nil;
}

/** Xcode and macOS can start an app with settings for Cocoa, such as -NSDocumentRevisionsDebugMode YES. The parser would take them for options. */
-(bool) hasSettingsForCocoa
{
	for( OFString *argument in [OFApplication arguments] )
		if( [argument hasPrefix:@"-NS"] || [argument hasPrefix:@"-Apple"] )
			return true;
	return false;
}

-(void) readOptions
{
	OFString *resources, *documents;
	bool smallScreen;
	const OFOptionsParserOption options[] = {
		{ 'r', @"resources", 1, NULL, &resources },
		{ 'd', @"documents", 1, NULL, &documents },
		{ 's', @"small-screen", 0, &smallScreen, NULL },
		{ '\0', nil, 0, NULL, NULL }
	};
	OFOptionsParser *parser = [OFOptionsParser parserWithOptions:options];
	OFUnichar option;

	while( ![self hasSettingsForCocoa] && (option = [parser nextOption]) != '\0' )
		if( option == '?' || option == ':' || option == '=' ) {
			[OFStdErr writeFormat:@"usage: %@ [--resources=DIR] [--documents=DIR] [--small-screen]\n", [OFApplication programName]];
			[OFApplication terminateWithStatus:2];
		}

	if( resources == nil )
		resources = [self findResources];
	if( resources == nil || !hasResources(resources) )
		[self failWith:@"The game's pictures and sounds aren't here. --resources= says where they are."];
	[CCFileUtils sharedFileUtils].resourcePath = resources;

	if( documents == nil )
		documents = [[OFSystemInfo userDataIRI] IRIByAppendingPathComponent:@"whaley" isDirectory:YES].fileSystemRepresentation;
	[[OFFileManager defaultManager] createDirectoryAtPath:documents createParents:YES];
	[GameState setDocumentsDirectory:documents];

	_screen = CCSizeMake(320, smallScreen ? 480 : 568);
}

-(void) applicationDidFinishLaunching:(OFNotification *)notification
{
	[self readOptions];
	[self openWindow];

	_app = [[AppController alloc] init];
	[_app startOnScreen:_screen];
	[_app applicationWillEnterForeground];
	[_app applicationDidBecomeActive];
	_isActive = YES;
	[self paint:_app.director.drawList];

	BOOL isWanted = YES;

	_lastTime = [self time];
	while( isWanted )
		@autoreleasepool {
			isWanted = [self handleEvents];
			if( _isInBackground )
				[self idle];
			else
				[self takeTurn];
		}

	[self enterBackground];
	[self closeWindow];
	[OFApplication terminate];
}

#pragma mark Time

-(void) takeTurn
{
	double now = [self time], passed = now - _lastTime;
	BOOL hasDrawn = NO;

	_lastTime = now;
	// Turns are not quite even. On a display with about 60 frames a second, each frame gets its one.
	if( fabs(passed - RefreshInterval) < RefreshInterval / 8 )
		passed = RefreshInterval;
	// After a pause, such as that of a window that is being moved, it doesn't have to catch up.
	_timeLeft = MIN(_timeLeft + passed, 0.25);

	while( _timeLeft >= RefreshInterval ) {
		_timeLeft -= RefreshInterval;
		if( [_app.director displayDidRefresh:++_refreshes * RefreshInterval] )
			hasDrawn = YES;
	}
	if( hasDrawn )
		[self paint:_app.director.drawList];
	[self showAndWait:MAX(0, RefreshInterval - _timeLeft - ([self time] - now))];
}

#pragma mark The app's life

-(void) becomeActive
{
	if( _isActive || _isInBackground )
		return;
	_isActive = YES;
	[_app applicationDidBecomeActive];
}

-(void) resignActive
{
	if( ! _isActive )
		return;
	_isActive = NO;
	// iOS takes the finger away then.
	[self endTouch:@selector(touchCancelled:)];
	[_app applicationWillResignActive];
}

-(void) enterForeground
{
	if( ! _isInBackground )
		return;
	_isInBackground = NO;
	[_app applicationWillEnterForeground];
	_lastTime = [self time];
}

-(void) enterBackground
{
	if( _isInBackground )
		return;
	[self resignActive];
	_isInBackground = YES;
	[_app applicationDidEnterBackground];
}

-(void) receiveMemoryWarning
{
	[_app applicationDidReceiveMemoryWarning];
}

#pragma mark The finger

-(void) finger:(uint64_t)finger touchesAt:(CCPoint)point
{
	if( _touch != nil || ! _isActive || point.x < 0 || point.y < 0 || point.x >= _screen.width || point.y >= _screen.height )
		return;
	_touch = [[CCTouch alloc] init];
	_touch.locationInView = point;
	_finger = finger;
	[_app.director.touchDispatcher touchBegan:_touch];
}

-(void) finger:(uint64_t)finger movesTo:(CCPoint)point
{
	if( _touch == nil || finger != _finger || CCPointEqualToPoint(point, _touch.locationInView) )
		return;
	_touch.locationInView = point;
	[_app.director.touchDispatcher touchMoved:_touch];
}

-(void) fingerLifts:(uint64_t)finger
{
	if( finger == _finger )
		[self endTouch:@selector(touchEnded:)];
}

-(void) fingerIsCancelled:(uint64_t)finger
{
	if( finger == _finger )
		[self endTouch:@selector(touchCancelled:)];
}

-(void) endTouch:(SEL)selector
{
	CCTouch *touch = _touch;

	if( touch == nil )
		return;
	_touch = nil;
	[_app.director.touchDispatcher performSelector:selector withObject:touch];
	[touch release];
}

@end
