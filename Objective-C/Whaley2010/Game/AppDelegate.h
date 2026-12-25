//
//  AppDelegate.h
//  Whaley
//
//  Created by Francis Lazenka on 6/3/13.
//  Copyright __MyCompanyName__ 2013. All rights reserved.
//

#import <UIKit/UIKit.h>
#import "cocos2d.h"

@interface AppController : UIResponder <UIApplicationDelegate, CCDirectorDelegate>
{
	UIWindow *window_;
	UIViewController *container_;

	CCDirectorIOS	*director_;							// weak ref
}

@property (nonatomic, retain) UIWindow *window;
@property (readonly) UIViewController *container;
@property (readonly) CCDirectorIOS *director;

// The app's scene has connected: start the game in its window, or, if iOS had
// taken the scene away from a running game, show the game there again.
- (void)startInWindow:(UIWindow *)window;

@end
