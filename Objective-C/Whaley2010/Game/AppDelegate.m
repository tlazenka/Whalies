//
//  AppDelegate.m
//  Whaley
//
//  Created by Francis Lazenka on 6/3/13.
//  Copyright __MyCompanyName__ 2013. All rights reserved.
//

#import "cocos2d.h"

#import "AppDelegate.h"
#import "GameContainerController.h"
#import "Whaley2010SceneDelegate.h"

#import "SimpleAudioEngine.h"
#import "GameState.h"
#import "MainMenu.h"

@implementation AppController

@synthesize window=window_, container=container_, director=director_;

// An app has scenes now, and gets its window with the scene (see Whaley2010SceneDelegate.m).
- (UISceneConfiguration *)application:(UIApplication *)application configurationForConnectingSceneSession:(UISceneSession *)session options:(UISceneConnectionOptions *)options
{
	UISceneConfiguration *configuration = [[[UISceneConfiguration alloc] initWithName:@"Whaley2010" sessionRole:session.role] autorelease];
	configuration.delegateClass = [Whaley2010SceneDelegate class];
	return configuration;
}

- (void)startInWindow:(UIWindow *)window
{
	self.window = window;
	if( container_ ) {
		[window_ setRootViewController:container_];
		[window_ makeKeyAndVisible];
		return;
	}

	[CDAudioManager configure:kAMM_FxPlusMusicIfNoOtherAudio];
	[[CDAudioManager sharedManager] setResignBehavior:kAMRBStopPlay autoHandle:YES];
	
	[GameState loadGameStateFromFile];
	NSString *backTrack = ([GameState gameState].levelsAchieved > NumLevels) ? (MusicFile2) : (MusicFile1);
	
	[[SimpleAudioEngine sharedEngine] playBackgroundMusic:backTrack loop:NO];

	// The game was made for two screens, and [Helpers isiPhone5] tells which one it is on. Today's are all at least
	// as tall as the taller one. The container enlarges the view to fit them; the game goes on counting in its points.
	CGRect screen = [Helpers isiPhone5] ? CGRectMake(0, 0, 320, 568) : CGRectMake(0, 0, 320, 480);

	// Create an CCGLView with a RGBA8 color buffer, and a depth buffer of 0-bits
	CCGLView *glView = [CCGLView viewWithFrame:screen
								   pixelFormat:kEAGLColorFormatRGBA8	//kEAGLColorFormatRGB565
								   depthFormat:0	//GL_DEPTH_COMPONENT24_OES
							preserveBackbuffer:NO
									sharegroup:nil
								 multiSampling:NO
							   numberOfSamples:0];

	director_ = (CCDirectorIOS*) [CCDirector sharedDirector];

	// Display FSP and SPF
	[director_ setDisplayStats:NO];

	// set FPS at 60
	[director_ setAnimationInterval:1.0/60];

	// attach the openglView to the director
	[director_ setView:glView];

	// for rotation and other messages
	[director_ setDelegate:self];

	// 2D projection
	[director_ setProjection:kCCDirectorProjection2D];
//	[director setProjection:kCCDirectorProjection3D];

	/*
	// Enables High Res mode (Retina Display) on iPhone 4 and maintains low res on all other devices
	if( ! [director_ enableRetinaDisplay:YES] )
		CCLOG(@"Retina Display Not supported");
	 */

	// Default texture format for PNG/BMP/TIFF/JPEG/GIF images
	// It can be RGBA8888, RGBA4444, RGB5_A1, RGB565
	// You can change anytime.
	[CCTexture2D setDefaultAlphaPixelFormat:kCCTexture2DPixelFormat_RGBA8888];

	// If the 1st suffix is not found and if fallback is enabled then fallback suffixes are going to searched. If none is found, it will try with the name without suffix.
	// On iPad HD  : "-ipadhd", "-ipad",  "-hd"
	// On iPad     : "-ipad", "-hd"
	// On iPhone HD: "-hd"
	CCFileUtils *sharedFileUtils = [CCFileUtils sharedFileUtils];
	[sharedFileUtils setEnableFallbackSuffixes:NO];				// Default: NO. No fallback suffixes are going to be used
	[sharedFileUtils setiPhoneRetinaDisplaySuffix:@"-hd"];		// Default on iPhone RetinaDisplay is "-hd"
	[sharedFileUtils setiPadSuffix:@"-ipad"];					// Default on iPad is "ipad"
	[sharedFileUtils setiPadRetinaDisplaySuffix:@"-ipadhd"];	// Default on iPad RetinaDisplay is "-ipadhd"

	// Assume that PVR images have premultiplied alpha
	[CCTexture2D PVRImagesHavePremultipliedAlpha:YES];

	// and add the scene to the stack. The director will run it when it automatically when the view is displayed.
	//[director_ pushScene: [IntroLayer scene]];
	
	// Replaces above
	// Run the intro Scene
	[[CCDirector sharedDirector] runWithScene: [MainMenu initWithLevelsAchieved:YES]];
	
	// Put the Director in a container, and that in the window
	container_ = [[GameContainerController alloc] initWithDirector:director_];
	[window_ setRootViewController:container_];
	
	// make main window visible
	[window_ makeKeyAndVisible];
}

// Whaley2010SceneDelegate.m passes the next four on: with scenes, iOS tells the scene.

// getting a call, pause the game
-(void) applicationWillResignActive:(UIApplication *)application
{
	[director_ pause];
}

// call got rejected
-(void) applicationDidBecomeActive:(UIApplication *)application
{
	[director_ resume];
}

-(void) applicationDidEnterBackground:(UIApplication*)application
{
	[GameState saveGameStateToFile];
	[director_ stopAnimation];
}

-(void) applicationWillEnterForeground:(UIApplication*)application
{
	[director_ startAnimation];
}

// application will be killed
- (void)applicationWillTerminate:(UIApplication *)application
{
	CC_DIRECTOR_END();
}

// purge memory
- (void)applicationDidReceiveMemoryWarning:(UIApplication *)application
{
	[[CCDirector sharedDirector] purgeCachedData];
}

// next delta time will be zero
-(void) applicationSignificantTimeChange:(UIApplication *)application
{
	[[CCDirector sharedDirector] setNextDeltaTimeZero:YES];
}

- (void) dealloc
{
	[window_ release];
	[container_ release];

	[super dealloc];
}
@end

