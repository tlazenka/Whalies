//
//  AppDelegate.h
//  Whaley
//
//  Created by Francis Lazenka on 6/3/13.
//  Copyright __MyCompanyName__ 2013. All rights reserved.
//

#import "cocos2d.h"

// What the original's app delegate does with the game. Whoever has the window (Desktop/DesktopApp.m) tells it what iOS
// tells an app.
@interface AppController : OFObject
{
	CCDirector	*director_;							// weak ref
}

@property (readonly) CCDirector *director;

// The game was made for two screens, 320 x 480 points and the 320 x 568 of the iPhone 5.
- (void)startOnScreen:(CCSize)screen;

- (void)applicationWillResignActive;
- (void)applicationDidBecomeActive;
- (void)applicationDidEnterBackground;
- (void)applicationWillEnterForeground;
- (void)applicationDidReceiveMemoryWarning;
- (void)applicationSignificantTimeChange;

@end
