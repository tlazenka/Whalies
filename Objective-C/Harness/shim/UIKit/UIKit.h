/* Minimal UIKit stand-in for the reference harness: just the classes the
 * game and cocos2d-iphone touch, with no real windowing. */
#ifndef REF_UIKIT_H
#define REF_UIKIT_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <QuartzCore/QuartzCore.h>

@class UIView, UIWindow, UIEvent, UITouch, UIViewController, UIImage, UIFont, UIScreenMode, UIWindowScene;

typedef enum {
	UIInterfaceOrientationUnknown = 0,
	UIInterfaceOrientationPortrait = 1,
	UIInterfaceOrientationPortraitUpsideDown = 2,
	UIInterfaceOrientationLandscapeLeft = 4,
	UIInterfaceOrientationLandscapeRight = 3
} UIInterfaceOrientation;
#define UIInterfaceOrientationIsPortrait(o)  ((o) == UIInterfaceOrientationPortrait || (o) == UIInterfaceOrientationPortraitUpsideDown)
#define UIInterfaceOrientationIsLandscape(o) ((o) == UIInterfaceOrientationLandscapeLeft || (o) == UIInterfaceOrientationLandscapeRight)

typedef enum {
	UIDeviceOrientationUnknown, UIDeviceOrientationPortrait, UIDeviceOrientationPortraitUpsideDown,
	UIDeviceOrientationLandscapeLeft, UIDeviceOrientationLandscapeRight, UIDeviceOrientationFaceUp, UIDeviceOrientationFaceDown
} UIDeviceOrientation;

typedef enum { UIUserInterfaceIdiomPhone, UIUserInterfaceIdiomPad } UIUserInterfaceIdiom;

typedef enum { UITextAlignmentLeft, UITextAlignmentCenter, UITextAlignmentRight } UITextAlignment;
typedef enum { NSTextAlignmentLeft, NSTextAlignmentCenter, NSTextAlignmentRight } NSTextAlignment;
typedef enum {
	UILineBreakModeWordWrap, UILineBreakModeCharacterWrap, UILineBreakModeClip,
	UILineBreakModeHeadTruncation, UILineBreakModeTailTruncation, UILineBreakModeMiddleTruncation
} UILineBreakMode;
typedef UILineBreakMode NSLineBreakMode;

typedef enum {
	UITouchPhaseBegan, UITouchPhaseMoved, UITouchPhaseStationary, UITouchPhaseEnded, UITouchPhaseCancelled
} UITouchPhase;

@interface UIResponder : NSObject
- (void)touchesBegan:(NSSet *)touches withEvent:(UIEvent *)event;
- (void)touchesMoved:(NSSet *)touches withEvent:(UIEvent *)event;
- (void)touchesEnded:(NSSet *)touches withEvent:(UIEvent *)event;
- (void)touchesCancelled:(NSSet *)touches withEvent:(UIEvent *)event;
@end

typedef struct UIEdgeInsets { CGFloat top, left, bottom, right; } UIEdgeInsets;
CGRect UIEdgeInsetsInsetRect(CGRect rect, UIEdgeInsets insets);

typedef enum {
	UIRectEdgeNone = 0, UIRectEdgeTop = 1, UIRectEdgeLeft = 2, UIRectEdgeBottom = 4, UIRectEdgeRight = 8, UIRectEdgeAll = 15
} UIRectEdge;

@interface UIColor : NSObject
+ (UIColor *)blackColor;
@end

/* A view knows its size and its place; a transform is kept and does nothing
 * (its size in points is what the game reads, and a transform leaves that). */
@interface UIView : UIResponder {
	CGPoint _uiCenter;
	CGSize _uiSize;
	CGAffineTransform _uiTransform;
	CGFloat _uiContentScaleFactor;
	BOOL _uiMultipleTouchEnabled;
	UIView *_uiSuperview;
}
- (id)initWithFrame:(CGRect)frame;
@property (nonatomic) CGRect frame;
@property (nonatomic) CGRect bounds;
@property (nonatomic) CGPoint center;
@property (nonatomic) CGAffineTransform transform;
@property (nonatomic, readonly) UIEdgeInsets safeAreaInsets;
@property (nonatomic, retain) UIColor *backgroundColor;
@property (nonatomic) CGFloat contentScaleFactor;
@property (nonatomic, getter=isMultipleTouchEnabled) BOOL multipleTouchEnabled;
@property (nonatomic, readonly) UIView *superview;
@property (nonatomic, readonly) UIWindow *window;
@property (nonatomic, readonly) CALayer *layer;
- (void)addSubview:(UIView *)view;
- (void)removeFromSuperview;
- (void)setNeedsLayout;
- (void)layoutSubviews;
+ (Class)layerClass;
@end

@interface UIWindow : UIView {
	UIViewController *_uiRoot;
}
- (id)initWithWindowScene:(UIWindowScene *)scene;
@property (nonatomic, retain) UIViewController *rootViewController;
- (void)makeKeyAndVisible;
@end

@interface UIViewController : UIResponder {
	UIView *_uiView;
	UIViewController *_uiChild;
}
@property (nonatomic, retain) UIView *view;
@property (nonatomic, readonly) UIInterfaceOrientation interfaceOrientation;
- (void)addChildViewController:(UIViewController *)child;      /* one is enough here */
- (void)didMoveToParentViewController:(UIViewController *)parent;
- (void)viewDidLayoutSubviews;
- (BOOL)prefersStatusBarHidden;
- (BOOL)prefersHomeIndicatorAutoHidden;
- (UIRectEdge)preferredScreenEdgesDeferringSystemGestures;
- (void)viewDidLoad;
- (void)viewDidUnload;
- (void)viewWillAppear:(BOOL)animated;
- (void)viewDidAppear:(BOOL)animated;
- (void)viewWillDisappear:(BOOL)animated;
- (void)viewDidDisappear:(BOOL)animated;
- (void)didReceiveMemoryWarning;
- (BOOL)shouldAutorotateToInterfaceOrientation:(UIInterfaceOrientation)interfaceOrientation;
- (void)willRotateToInterfaceOrientation:(UIInterfaceOrientation)toInterfaceOrientation duration:(NSTimeInterval)duration;
@end

@interface UIScreenMode : NSObject
@property (nonatomic, readonly) CGSize size;
@end

@interface UIScreen : NSObject
+ (UIScreen *)mainScreen;
@property (nonatomic, readonly) CGRect bounds;
@property (nonatomic, readonly) CGFloat scale;
@property (nonatomic, retain) UIScreenMode *currentMode;
@property (nonatomic, readonly) UIScreenMode *preferredMode;
@end

@interface UIDevice : NSObject
+ (UIDevice *)currentDevice;
@property (nonatomic, readonly) UIUserInterfaceIdiom userInterfaceIdiom;
@property (nonatomic, readonly) NSString *systemVersion;
@property (nonatomic, readonly) NSString *model;
@property (nonatomic, readonly) UIDeviceOrientation orientation;
@end
#define UI_USER_INTERFACE_IDIOM() ([[UIDevice currentDevice] userInterfaceIdiom])

@class UIApplication, UIScene;

/* The scene and what comes with it: one window scene, as big as the screen. */
@interface UISceneSession : NSObject
@property (nonatomic, readonly) NSString *role;
@end

@interface UISceneConnectionOptions : NSObject
@end

@interface UISceneConfiguration : NSObject {
	Class _uiDelegateClass;
}
- (id)initWithName:(NSString *)name sessionRole:(NSString *)role;
@property (nonatomic, assign) Class delegateClass;
@end

@protocol UISceneDelegate <NSObject>
@optional
- (void)scene:(UIScene *)scene willConnectToSession:(UISceneSession *)session options:(UISceneConnectionOptions *)connectionOptions;
- (void)sceneDidDisconnect:(UIScene *)scene;
- (void)sceneDidBecomeActive:(UIScene *)scene;
- (void)sceneWillResignActive:(UIScene *)scene;
- (void)sceneWillEnterForeground:(UIScene *)scene;
- (void)sceneDidEnterBackground:(UIScene *)scene;
@end

@protocol UIWindowSceneDelegate <UISceneDelegate>
@end

@interface UIScene : UIResponder
@end

@interface UIWindowScene : UIScene
@end

@protocol UIApplicationDelegate <NSObject>
@optional
- (UISceneConfiguration *)application:(UIApplication *)application configurationForConnectingSceneSession:(UISceneSession *)session options:(UISceneConnectionOptions *)options;
- (void)applicationDidReceiveMemoryWarning:(UIApplication *)application;
- (void)applicationSignificantTimeChange:(UIApplication *)application;
@end

@interface UIApplication : UIResponder
+ (UIApplication *)sharedApplication;
@property (nonatomic, assign) id delegate;
@property (nonatomic) UIInterfaceOrientation statusBarOrientation;
- (void)setStatusBarOrientation:(UIInterfaceOrientation)o animated:(BOOL)animated;
@end

@interface UIEvent : NSObject
@end

/* The harness creates one UITouch per scripted touch and moves it around. */
@interface UITouch : NSObject {
@public
	CGPoint _location;
	CGPoint _previousLocation;
	UIView *_view;
	UITouchPhase _phase;
	NSTimeInterval _timestamp;
}
- (CGPoint)locationInView:(UIView *)view;
- (CGPoint)previousLocationInView:(UIView *)view;
@property (nonatomic, readonly) UIView *view;
@property (nonatomic, readonly) UITouchPhase phase;
@property (nonatomic, readonly) NSTimeInterval timestamp;
@property (nonatomic, readonly) NSUInteger tapCount;
@end

/* The pretend device, in portrait points.  The game knows two screens, 320 x
 * 568 and 320 x 480 (ref_game_screen; a scenario's `screen` line).  For the
 * first the device is a current iPhone: 393 x 852, a notch, a home indicator.
 * For the second it is that screen itself. */
extern CGSize ref_game_screen;
CGSize ref_device_screen(void);
UIEdgeInsets ref_device_insets(void);

#endif
