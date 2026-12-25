#import <UIKit/UIKit.h>

// The app's one scene. It hands its window to the 2010 app delegate and passes on what iOS now tells the scene
// instead of the app, so what the game does about it is still AppDelegate.m's.
//
// The name is on record with iOS wherever the app is installed: a scene it brings back is given this class again.
@interface Whaley2010SceneDelegate : UIResponder <UIWindowSceneDelegate>
{
	UIWindow *window_;
}

@property (nonatomic, retain) UIWindow *window;

@end
