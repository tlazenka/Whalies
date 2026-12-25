//
//  AppDelegate.m
//  Whaley
//
//  Created by Francis Lazenka on 6/3/13.
//  Copyright __MyCompanyName__ 2013. All rights reserved.
//

#import "AppDelegate.h"

#import "SimpleAudioEngine.h"
#import "GameState.h"
#import "MainMenu.h"

@implementation AppController

@synthesize director=director_;

- (void)startOnScreen:(CCSize)screen
{
	director_ = [CCDirector sharedDirector];
	director_.winSize = screen;

	[GameState loadGameStateFromFile];
	OFString *backTrack = ([GameState gameState].levelsAchieved > NumLevels) ? (MusicFile2) : (MusicFile1);

	[[SimpleAudioEngine sharedEngine] playBackgroundMusic:backTrack loop:NO];

	// set FPS at 60
	[director_ setAnimationInterval:1.0/60];

	// Run the intro Scene
	[director_ runWithScene: [MainMenu initWithLevelsAchieved:YES]];
}

// getting a call, pause the game
-(void) applicationWillResignActive
{
	[director_ pause];
	[SimpleAudioEngine sharedEngine].musicWaits = YES;
}

// call got rejected
-(void) applicationDidBecomeActive
{
	[director_ resume];
	[SimpleAudioEngine sharedEngine].musicWaits = NO;
}

-(void) applicationDidEnterBackground
{
	[GameState saveGameStateToFile];
	[director_ stopAnimation];
}

-(void) applicationWillEnterForeground
{
	[director_ startAnimation];
}

// purge memory
- (void)applicationDidReceiveMemoryWarning
{
	[director_ purgeCachedData];
}

// next delta time will be zero
-(void) applicationSignificantTimeChange
{
	[director_ setNextDeltaTimeZero:YES];
}

@end
