#import "Whaley2010SceneDelegate.h"

#import "AppDelegate.h"
#import "GameState.h"

@implementation Whaley2010SceneDelegate

@synthesize window=window_;

- (AppController *)app
{
	return (AppController *)[[UIApplication sharedApplication] delegate];
}

- (void)scene:(UIScene *)scene willConnectToSession:(UISceneSession *)session options:(UISceneConnectionOptions *)connectionOptions
{
	self.window = [[[UIWindow alloc] initWithWindowScene:(UIWindowScene *)scene] autorelease];
	[[self app] startInWindow:self.window];
}

- (void)sceneWillResignActive:(UIScene *)scene
{
	[[self app] applicationWillResignActive:[UIApplication sharedApplication]];
}

- (void)sceneDidBecomeActive:(UIScene *)scene
{
	[[self app] applicationDidBecomeActive:[UIApplication sharedApplication]];
}

- (void)sceneDidEnterBackground:(UIScene *)scene
{
	[[self app] applicationDidEnterBackground:[UIApplication sharedApplication]];
}

// Also told at launch, when an app was not: the director is running by then and stays as it is.
- (void)sceneWillEnterForeground:(UIScene *)scene
{
	[[self app] applicationWillEnterForeground:[UIApplication sharedApplication]];
}

// Closed in the app switcher, or taken away to save memory.
- (void)sceneDidDisconnect:(UIScene *)scene
{
	[GameState saveGameStateToFile];
}

- (void)dealloc
{
	[window_ release];
	[super dealloc];
}

@end
