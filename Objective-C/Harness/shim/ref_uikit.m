/*
 * Reference harness: inert UIKit / QuartzCore / EAGL classes.  There is no
 * window system: the driver advances display links and delivers touches.
 */
#import <UIKit/UIKit.h>
#import <OpenGLES/EAGL.h>

void _ref_fatal(const char *fmt, ...) __attribute__((noreturn));

CGSize ref_game_screen = { 320, 568 };

static BOOL current_iphone(void) { return ref_game_screen.height >= 568; }
CGSize ref_device_screen(void) { return current_iphone() ? CGSizeMake(393, 852) : ref_game_screen; }
UIEdgeInsets ref_device_insets(void)
{
	UIEdgeInsets none = { 0, 0, 0, 0 }, notch = { 59, 0, 34, 0 };
	return current_iphone() ? notch : none;
}

NSString * const kEAGLColorFormatRGB565 = @"EAGLColorFormat565";
NSString * const kEAGLColorFormatRGBA8 = @"EAGLColorFormatRGBA8";
NSString * const kEAGLDrawablePropertyRetainedBacking = @"EAGLDrawablePropertyRetainedBacking";
NSString * const kEAGLDrawablePropertyColorFormat = @"EAGLDrawablePropertyColorFormat";

@implementation UIResponder
- (void)touchesBegan:(NSSet *)touches withEvent:(UIEvent *)event { (void)touches; (void)event; }
- (void)touchesMoved:(NSSet *)touches withEvent:(UIEvent *)event { (void)touches; (void)event; }
- (void)touchesEnded:(NSSet *)touches withEvent:(UIEvent *)event { (void)touches; (void)event; }
- (void)touchesCancelled:(NSSet *)touches withEvent:(UIEvent *)event { (void)touches; (void)event; }
@end

CGRect UIEdgeInsetsInsetRect(CGRect r, UIEdgeInsets i)
{
	return CGRectMake(r.origin.x + i.left, r.origin.y + i.top, r.size.width - i.left - i.right, r.size.height - i.top - i.bottom);
}

@implementation UIColor
+ (UIColor *)blackColor { return nil; }
@end

@implementation UIView
- (id)init { return [self initWithFrame:CGRectZero]; }
- (id)initWithFrame:(CGRect)frame
{
	if ((self = [super init])) {
		_uiTransform = CGAffineTransformIdentity;
		_uiContentScaleFactor = 1;
		[self setFrame:frame];
	}
	return self;
}
- (CGRect)frame { return CGRectMake(_uiCenter.x - _uiSize.width / 2, _uiCenter.y - _uiSize.height / 2, _uiSize.width, _uiSize.height); }
- (void)setFrame:(CGRect)f { _uiSize = f.size; _uiCenter = CGPointMake(f.origin.x + f.size.width / 2, f.origin.y + f.size.height / 2); }
- (CGRect)bounds { return CGRectMake(0, 0, _uiSize.width, _uiSize.height); }
- (void)setBounds:(CGRect)bounds { _uiSize = bounds.size; }
- (CGPoint)center { return _uiCenter; }
- (void)setCenter:(CGPoint)center { _uiCenter = center; }
- (CGAffineTransform)transform { return _uiTransform; }
- (void)setTransform:(CGAffineTransform)t { _uiTransform = t; }
- (UIEdgeInsets)safeAreaInsets { return ref_device_insets(); }
- (UIColor *)backgroundColor { return nil; }
- (void)setBackgroundColor:(UIColor *)c { (void)c; }
- (CGFloat)contentScaleFactor { return _uiContentScaleFactor; }
- (void)setContentScaleFactor:(CGFloat)f { _uiContentScaleFactor = f; }
- (BOOL)isMultipleTouchEnabled { return _uiMultipleTouchEnabled; }
- (void)setMultipleTouchEnabled:(BOOL)v { _uiMultipleTouchEnabled = v; }
- (UIView *)superview { return _uiSuperview; }
- (UIWindow *)window { return nil; }
- (CALayer *)layer { return nil; }
- (void)addSubview:(UIView *)view { view->_uiSuperview = self; }
- (void)removeFromSuperview { _uiSuperview = nil; }
- (void)setNeedsLayout {}
- (void)layoutSubviews {}
+ (Class)layerClass { return [CALayer class]; }
@end

@implementation UIWindow
- (id)initWithWindowScene:(UIWindowScene *)scene { (void)scene; return [self initWithFrame:[[UIScreen mainScreen] bounds]]; }
- (UIViewController *)rootViewController { return _uiRoot; }
- (void)setRootViewController:(UIViewController *)vc
{
	[vc retain];
	[_uiRoot release];
	_uiRoot = vc;
}
/* Showing the window loads its root controller's view and makes it appear. */
- (void)makeKeyAndVisible
{
	[[_uiRoot view] setFrame:[self bounds]];
	[_uiRoot viewWillAppear:NO];
	[_uiRoot viewDidLayoutSubviews];
	[_uiRoot viewDidAppear:NO];
}
- (void)dealloc { [_uiRoot release]; [super dealloc]; }
@end

@implementation UIViewController
/* The director is given its view; any other controller makes one when asked. */
- (UIView *)view
{
	if (!_uiView) {
		_uiView = [[UIView alloc] init];
		[self viewDidLoad];
	}
	return _uiView;
}
- (void)setView:(UIView *)view
{
	[view retain];
	[_uiView release];
	_uiView = view;
}
- (UIInterfaceOrientation)interfaceOrientation { return UIInterfaceOrientationPortrait; }
- (void)addChildViewController:(UIViewController *)child
{
	if (_uiChild) _ref_fatal("a second child view controller");
	_uiChild = [child retain];
}
- (void)didMoveToParentViewController:(UIViewController *)parent { (void)parent; }
- (void)viewDidLoad {}
- (void)viewDidUnload {}
- (void)viewDidLayoutSubviews {}
/* A container's child appears and disappears with it. */
- (void)viewWillAppear:(BOOL)animated { [_uiChild viewWillAppear:animated]; }
- (void)viewDidAppear:(BOOL)animated { [_uiChild viewDidAppear:animated]; }
- (void)viewWillDisappear:(BOOL)animated { [_uiChild viewWillDisappear:animated]; }
- (void)viewDidDisappear:(BOOL)animated { [_uiChild viewDidDisappear:animated]; }
- (void)didReceiveMemoryWarning {}
- (BOOL)prefersStatusBarHidden { return NO; }
- (BOOL)prefersHomeIndicatorAutoHidden { return NO; }
- (UIRectEdge)preferredScreenEdgesDeferringSystemGestures { return UIRectEdgeNone; }
- (BOOL)shouldAutorotateToInterfaceOrientation:(UIInterfaceOrientation)o { return o == UIInterfaceOrientationPortrait; }
- (void)willRotateToInterfaceOrientation:(UIInterfaceOrientation)o duration:(NSTimeInterval)duration { (void)o; (void)duration; }
- (void)dealloc { [_uiChild release]; [_uiView release]; [super dealloc]; }
@end

@implementation UISceneSession
- (NSString *)role { return @"UIWindowSceneSessionRoleApplication"; }
@end

@implementation UISceneConnectionOptions
@end

@implementation UISceneConfiguration
- (id)initWithName:(NSString *)name sessionRole:(NSString *)role { (void)name; (void)role; return [self init]; }
- (Class)delegateClass { return _uiDelegateClass; }
- (void)setDelegateClass:(Class)c { _uiDelegateClass = c; }
@end

@implementation UIScene
@end

@implementation UIWindowScene
@end

@implementation UIScreenMode
/* native pixel size of the pretend device (a 2x screen) */
- (CGSize)size { CGSize s = ref_device_screen(); return CGSizeMake(s.width * 2, s.height * 2); }
@end

@implementation UIScreen
static UIScreen *main_screen = nil;
static UIScreenMode *preferred_mode = nil;
+ (UIScreen *)mainScreen
{
	if (!main_screen) main_screen = [[self alloc] init];
	return main_screen;
}
- (CGRect)bounds { CGSize s = ref_device_screen(); return CGRectMake(0, 0, s.width, s.height); }
- (CGFloat)scale { return 2.0; }
- (UIScreenMode *)preferredMode
{
	if (!preferred_mode) preferred_mode = [[UIScreenMode alloc] init];
	return preferred_mode;
}
- (UIScreenMode *)currentMode { return [self preferredMode]; }
- (void)setCurrentMode:(UIScreenMode *)m { (void)m; }
@end

@implementation UIDevice
static UIDevice *current_device = nil;
+ (UIDevice *)currentDevice
{
	if (!current_device) current_device = [[self alloc] init];
	return current_device;
}
- (UIUserInterfaceIdiom)userInterfaceIdiom { return UIUserInterfaceIdiomPhone; }
- (NSString *)systemVersion { return @"10.1"; }
- (NSString *)model { return @"iPhone"; }
- (UIDeviceOrientation)orientation { return UIDeviceOrientationPortrait; }
@end

@implementation UIApplication
static UIApplication *shared_app = nil;
static id app_delegate = nil;
+ (UIApplication *)sharedApplication
{
	if (!shared_app) shared_app = [[self alloc] init];
	return shared_app;
}
- (id)delegate { return app_delegate; }
- (void)setDelegate:(id)d { app_delegate = d; }
- (UIInterfaceOrientation)statusBarOrientation { return UIInterfaceOrientationPortrait; }
- (void)setStatusBarOrientation:(UIInterfaceOrientation)o { (void)o; }
- (void)setStatusBarOrientation:(UIInterfaceOrientation)o animated:(BOOL)animated { (void)o; (void)animated; }
@end

@implementation UIEvent
@end

@implementation UITouch
- (CGPoint)locationInView:(UIView *)view { (void)view; return _location; }
- (CGPoint)previousLocationInView:(UIView *)view { (void)view; return _previousLocation; }
- (UIView *)view { return _view; }
- (UITouchPhase)phase { return _phase; }
- (NSTimeInterval)timestamp { return _timestamp; }
- (NSUInteger)tapCount { return 1; }
@end

/* ---- QuartzCore -------------------------------------------------------- */

CFTimeInterval CACurrentMediaTime(void) { return 0; }

@implementation CALayer
@end
@implementation CAEAGLLayer
@end

#define MAX_LINKS 16
static CADisplayLink *live_links[MAX_LINKS];
static int live_link_count = 0;

@implementation CADisplayLink

+ (CADisplayLink *)displayLinkWithTarget:(id)target selector:(SEL)sel
{
	CADisplayLink *l = [[[self alloc] init] autorelease];
	l->_target = [target retain];       /* the real one retains its target */
	l->_selector = sel;
	l->_frameInterval = 1;
	l->_countdown = 0;
	l->_valid = YES;
	return l;
}

- (void)addToRunLoop:(NSRunLoop *)runloop forMode:(NSString *)mode
{
	(void)runloop; (void)mode;
	if (live_link_count == MAX_LINKS) _ref_fatal("too many display links");
	live_links[live_link_count++] = [self retain];   /* the run loop keeps it alive */
}

- (void)invalidate
{
	if (!_valid) return;
	_valid = NO;
	for (int i = 0; i < live_link_count; i++) {
		if (live_links[i] == self) {
			memmove(live_links + i, live_links + i + 1, (size_t)(live_link_count - i - 1) * sizeof(id));
			live_link_count--;
			id t = _target;
			_target = nil;
			[t release];
			[self release];
			return;
		}
	}
	id t = _target;
	_target = nil;
	[t release];
}

/* On a display that refreshes 60 times a second, as this one does. */
- (void)setPreferredFramesPerSecond:(NSInteger)rate { _frameInterval = rate < 1 || rate > 60 ? 1 : 60 / rate; _countdown = 0; }
- (NSInteger)preferredFramesPerSecond { return 60 / _frameInterval; }
- (CFTimeInterval)timestamp { return _timestamp; }
- (CFTimeInterval)duration { return 1.0 / 60.0; }

- (BOOL)ref_vsync:(CFTimeInterval)t
{
	if (!_valid) return NO;
	if (_countdown > 0) { _countdown--; return NO; }
	_countdown = _frameInterval - 1;
	_timestamp = t;
	[[self retain] autorelease];
	[_target performSelector:_selector withObject:self];
	return YES;
}

@end

int ref_displaylink_vsync(CFTimeInterval t)
{
	int fired = 0;
	CADisplayLink *snapshot[MAX_LINKS];
	int n = live_link_count;
	memcpy(snapshot, live_links, sizeof(id) * (size_t)n);
	for (int i = 0; i < n; i++)
		if ([snapshot[i] ref_vsync:t]) fired++;
	return fired;
}

/* ---- EAGL -------------------------------------------------------------- */

@implementation EAGLSharegroup
@end

@implementation EAGLContext
static EAGLContext *current_ctx = nil;
- (id)initWithAPI:(EAGLRenderingAPI)api { (void)api; return self; }
- (id)initWithAPI:(EAGLRenderingAPI)api sharegroup:(EAGLSharegroup *)sharegroup { (void)api; (void)sharegroup; return self; }
+ (BOOL)setCurrentContext:(EAGLContext *)context { current_ctx = context; return YES; }
+ (EAGLContext *)currentContext { return current_ctx; }
- (EAGLSharegroup *)sharegroup { return nil; }
- (BOOL)presentRenderbuffer:(NSUInteger)target { (void)target; return YES; }
@end
