/*
 * The app around a game on raylib: an iPhone's, an iPad's, or a Mac's with Catalyst (host.h). What a game takes of it is in uikit.h.
 *
 * There is one window with one view, which Metal draws on, and one thread. When the scene connects, the game's main() is called: it does all
 * until its first frame. Until that can be seen, the picture of the launch screen stays in front. From then on the display calls for each frame.
 * What somebody does meanwhile is handed on as it comes.
 */
#import <Foundation/Foundation.h>
#import <QuartzCore/QuartzCore.h>
#import <TargetConditionals.h>
#import <UIKit/UIKit.h>

#include <math.h>
#include <stdlib.h>
#include <string.h>

#import "gpu_metal.h"
#include "host.h"
#include "sound.h"
#include "uikit.h"
#undef main

enum { FINGERS = 10, FIRST_MODIFIER = 0xE0, LEFT_COMMAND = 0xE3, MODIFIERS = 8 };     /* Control, Shift, Option and Command, on the left and on the right */
#define A_NOTCH 10                                 /* So many points of a trackpad are one of raylib's, which are those of a wheel. */
#define TITLE_BAR 28                               /* points, that a Mac adds to a window */
#define AT_ONCE 0.02                               /* seconds: nobody presses a key twice in that */
#define SEEN 3                                     /* When the game draws its third frame, the first can be seen. */

@interface GameView : UIView
@end

@interface GameController : UIViewController
- (void)refresh:(CADisplayLink *)link;
@end

@interface GameScene : UIResponder <UIWindowSceneDelegate>
@property (strong, nonatomic) UIWindow *window;
@end

@interface GameApp : UIResponder <UIApplicationDelegate>
@end

static struct {
    int argc;
    char **argv;
    bool started, whole;
    GameController *controller;
    GameView *view;
    UIView *launch;                                /* what the launch screen shows, or nil once the game can be seen, */
    int frames;                                    /* and so many it has drawn until then */
    CADisplayLink *link;
    host_view seen;                                /* The game knows of this size. */
    const void *fingers[FINGERS];                  /* the touches that are on the view, each with a number: its place here */
    UIEventButtonMask buttons;
    bool modifiers[MODIFIERS];                     /* The game knows that these are down. */
    int commanded;                                 /* the key that was pressed with Command last, and when */
    double commanded_at;
    char *clipboard;
} app;

static UIWindowScene *scene(void) { return app.view.window.windowScene; }

/* ---- what the game asks for ---- */

host_view host_look(void)
{
    const CGSize size = app.view.bounds.size, all = scene().screen.bounds.size;
    const UIEdgeInsets bars = app.view.safeAreaInsets;
    return (host_view){
        .width = (float)size.width, .height = (float)size.height, .density = (float)app.view.traitCollection.displayScale,
        .screen_width = (float)all.width, .screen_height = (float)all.height, .rate = (int)scene().screen.maximumFramesPerSecond,
        .top = (float)bars.top, .left = (float)bars.left, .bottom = (float)bars.bottom, .right = (float)bars.right,
    };
}

double host_seconds(void) { return CACurrentMediaTime(); }

void host_whole_screen(void)
{
#if !TARGET_OS_MACCATALYST                         /* There only the title of the window is above it, and that stays free. */
    app.whole = true;
    [app.controller.view setNeedsLayout];
    [app.controller.view layoutIfNeeded];
#endif
}

void host_title(const char *title) { scene().title = @(title); }

void host_resize(int width, int height)
{
#if TARGET_OS_MACCATALYST
    const CGSize all = scene().screen.bounds.size;
    const CGFloat wide = width, high = height + TITLE_BAR;
    const CGRect frame = CGRectMake(fmax(0, (all.width - wide) / 2), fmax(0, (all.height - high) / 2), wide, high);
    if (width < 1 || height < 1) return;
    [scene() requestGeometryUpdateWithPreferences:[[UIWindowSceneGeometryPreferencesMac alloc] initWithSystemFrame:frame]
                                     errorHandler:^(NSError *error) { NSLog(@"The window stays as it is: %@", error); }];
#else
    (void)width, (void)height;
#endif
}

void host_least(int width, int height) { scene().sizeRestrictions.minimumSize = CGSizeMake(width, height + TITLE_BAR); }
bool host_ends(void) { return TARGET_OS_MACCATALYST; }

const char *host_clipboard(void)
{
    const char *text = UIPasteboard.generalPasteboard.string.UTF8String;
    free(app.clipboard);
    app.clipboard = text ? strdup(text) : NULL;
    return app.clipboard;
}

void host_copy(const char *text) { UIPasteboard.generalPasteboard.string = @(text); }

void host_open(const char *url)
{
    NSURL *to = [NSURL URLWithString:@(url)];
    if (to) [UIApplication.sharedApplication openURL:to options:@{} completionHandler:nil];
}

/* ---- from one frame to the next ---- */

static void end(void)
{
    app.link.paused = YES;
    if (!host_ends()) return;
    uikit_leave();
    exit(0);
}

static bool same(host_view a, host_view b)
{
    return a.width == b.width && a.height == b.height && a.density == b.density && a.top == b.top && a.left == b.left && a.bottom == b.bottom && a.right == b.right;
}

static void next_frame(void)
{
    @autoreleasepool {
        const host_view now = host_look();
        const int rate = uikit_rate();
        if (!same(now, app.seen)) {
            app.seen = now;
            uikit_resized();
        }
        if (!uikit_frame()) end();
        if (app.launch && ++app.frames == SEEN) {
            [app.launch removeFromSuperview];
            app.launch = nil;
        }
        if (rate && app.link.preferredFrameRateRange.preferred != (float)rate) app.link.preferredFrameRateRange = (CAFrameRateRange){ (float)rate, (float)rate, (float)rate };
    }
}

/* The launch screen's picture once more, in front of the game. On a Mac, which has no launch screen, it is in the window from the beginning. */
static UIView *launch_picture(void)
{
    UIView *all;
    if (![NSBundle.mainBundle pathForResource:@"LaunchScreen" ofType:@"storyboardc"]) return nil;
    all = [[UIStoryboard storyboardWithName:@"LaunchScreen" bundle:nil] instantiateInitialViewController].view;
    all.userInteractionEnabled = NO;
#if TARGET_OS_MACCATALYST                          /* The dots of the desktop are laid side by side there, for a window of any size. */
    UIImage *dots = [UIImage imageNamed:@"Launch"];
    for (UIView *desktop in dots ? all.subviews : @[]) {
        [desktop.subviews makeObjectsPerformSelector:@selector(removeFromSuperview)];
        desktop.backgroundColor = [UIColor colorWithPatternImage:dots];
    }
#endif
    return all;
}

static void start(void)
{
    int status;
    if (app.started) return;
    app.started = true;
    [app.controller.view layoutIfNeeded];
    gpu_layer((CAMetalLayer *)app.view.layer);
    app.seen = host_look();
    status = uikit_main(app.argc, app.argv);
    if (status) exit(status);
    app.link = [CADisplayLink displayLinkWithTarget:app.controller selector:@selector(refresh:)];
    [app.link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}

@implementation GameView

+ (Class)layerClass { return CAMetalLayer.class; }

@end

@implementation GameController

- (void)viewDidLoad
{
    UIHoverGestureRecognizer *hover = [[UIHoverGestureRecognizer alloc] initWithTarget:self action:@selector(hovers:)];
    UIPanGestureRecognizer *wheel = [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(scrolls:)];
    [super viewDidLoad];
    self.view.backgroundColor = UIColor.blackColor;
    self.view.multipleTouchEnabled = YES;
    app.view = [GameView new];
    app.view.multipleTouchEnabled = YES;
    [self.view addSubview:app.view];
    wheel.allowedScrollTypesMask = UIScrollTypeMaskAll;
    wheel.allowedTouchTypes = @[];                 /* Fingers are for the game. */
    [self.view addGestureRecognizer:hover];
    [self.view addGestureRecognizer:wheel];
    app.launch = launch_picture();
    if (!app.launch) return;
    app.launch.frame = self.view.bounds;
    app.launch.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    [self.view addSubview:app.launch];
}

- (void)viewDidLayoutSubviews
{
    const CGRect all = self.view.bounds;
    const UIEdgeInsets bars = app.whole ? (UIEdgeInsets){ 0, 0, 0, 0 } : self.view.safeAreaInsets;
    [super viewDidLayoutSubviews];
    app.view.frame = CGRectMake(all.origin.x + bars.left, all.origin.y + bars.top, all.size.width - bars.left - bars.right, all.size.height - bars.top - bars.bottom);
    app.view.layer.contentsScale = self.traitCollection.displayScale;
}

- (void)viewSafeAreaInsetsDidChange
{
    [super viewSafeAreaInsetsDidChange];
    [self.view setNeedsLayout];
}

- (void)viewDidAppear:(BOOL)animated
{
    [super viewDidAppear:animated];
    [self becomeFirstResponder];                   /* for the keys */
}

- (BOOL)canBecomeFirstResponder { return YES; }
- (BOOL)prefersStatusBarHidden { return YES; }
- (UIRectEdge)preferredScreenEdgesDeferringSystemGestures { return UIRectEdgeAll; }
- (void)refresh:(CADisplayLink *)link { next_frame(); }

/* ---- fingers and the mouse ---- */

static int number_of(const void *touch)
{
    for (int i = 0; i < FINGERS; i++)
        if (app.fingers[i] == touch) return i;
    return -1;
}

static void press_buttons(UIEventButtonMask now)
{
    for (int i = 0; i < 3; i++) {
        const UIEventButtonMask button = (UIEventButtonMask)1 << i;
        if ((now & button) != (app.buttons & button)) uikit_button(i, (now & button) != 0);
    }
    app.buttons = now;
}

static void hand_on(NSSet<UITouch *> *touches, UIEvent *event, host_phase phase)
{
    for (UITouch *touch in touches) {
        const CGPoint at = [touch locationInView:app.view];
        const void *which = (__bridge const void *)touch;
        int finger;
        if (touch.type == UITouchTypeIndirectPointer) {
            uikit_pointer((float)at.x, (float)at.y);
            press_buttons(phase == HOST_ENDED || phase == HOST_CANCELLED ? 0 : event.buttonMask);
            continue;
        }
        finger = number_of(phase == HOST_BEGAN ? NULL : which);
        if (finger < 0) continue;
        app.fingers[finger] = phase == HOST_ENDED || phase == HOST_CANCELLED ? NULL : which;
        uikit_touch(phase, finger, (float)at.x, (float)at.y);
    }
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event { hand_on(touches, event, HOST_BEGAN); }
- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event { hand_on(touches, event, HOST_MOVED); }
- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event { hand_on(touches, event, HOST_ENDED); }
- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event { hand_on(touches, event, HOST_CANCELLED); }

- (void)hovers:(UIHoverGestureRecognizer *)hover
{
    const CGPoint at = [hover locationInView:app.view];
    if (hover.state == UIGestureRecognizerStateBegan || hover.state == UIGestureRecognizerStateChanged) uikit_pointer((float)at.x, (float)at.y);
}

- (void)scrolls:(UIPanGestureRecognizer *)wheel
{
    const CGPoint by = [wheel translationInView:app.view];
    if (by.x != 0 || by.y != 0) uikit_wheel((float)(by.x / A_NOTCH), (float)(by.y / A_NOTCH));
    [wheel setTranslation:CGPointMake(0, 0) inView:app.view];
}

/* ---- keys ---- */

static void set_modifier(int i, bool down)
{
    if (app.modifiers[i] == down) return;
    app.modifiers[i] = down;
    uikit_key(FIRST_MODIFIER + i, down, NULL);
}

/* Nobody says that a modifier has gone up while a menu was open. But every other key says which ones are down, if not on which side. */
static void set_modifiers(UIKeyModifierFlags flags)
{
    static const UIKeyModifierFlags all[] = { UIKeyModifierControl, UIKeyModifierShift, UIKeyModifierAlternate, UIKeyModifierCommand };
    for (int i = 0; i < MODIFIERS / 2; i++) {
        const bool down = (flags & all[i]) != 0;
        if (down == (app.modifiers[i] || app.modifiers[i + MODIFIERS / 2])) continue;
        set_modifier(i, down);
        if (!down) set_modifier(i + MODIFIERS / 2, false);
    }
}

/* Command and a key. That the key goes up is not said then, so it does at once. The menu Edit takes some of these keys for itself, and the game
 * gets them from there: once, should they come on both ways. */
static void press_with_command(int usage)
{
    const bool held = app.modifiers[LEFT_COMMAND - FIRST_MODIFIER] || app.modifiers[LEFT_COMMAND - FIRST_MODIFIER + MODIFIERS / 2];
    const double now = host_seconds();
    if (usage == app.commanded && now - app.commanded_at < AT_ONCE) return;
    app.commanded = usage;
    app.commanded_at = now;
    if (!held) uikit_key(LEFT_COMMAND, true, NULL);
    uikit_key(usage, true, NULL);
    uikit_key(usage, false, NULL);
    if (!held) uikit_key(LEFT_COMMAND, false, NULL);
}

static bool hand_on_keys(NSSet<UIPress *> *presses, bool down)
{
    bool all = true;
    for (UIPress *press in presses) {
        UIKey *key = press.key;
        const int usage = (int)key.keyCode;
        if (!key) {                                /* It is no key of a keyboard. */
            all = false;
            continue;
        }
        if (usage >= FIRST_MODIFIER && usage < FIRST_MODIFIER + MODIFIERS) {
            set_modifier(usage - FIRST_MODIFIER, down);
            continue;
        }
        set_modifiers(key.modifierFlags);
        if (!down) uikit_key(usage, false, NULL);
        else if (key.modifierFlags & UIKeyModifierCommand) press_with_command(usage);
        else uikit_key(usage, true, key.modifierFlags & UIKeyModifierControl ? NULL : key.characters.UTF8String);
    }
    return all;
}

- (void)pressesBegan:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event
{
    if (!hand_on_keys(presses, true)) [super pressesBegan:presses withEvent:event];
}

- (void)pressesEnded:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event
{
    if (!hand_on_keys(presses, false)) [super pressesEnded:presses withEvent:event];
}

- (void)pressesCancelled:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event
{
    if (!hand_on_keys(presses, false)) [super pressesCancelled:presses withEvent:event];
}

- (void)cut:(id)sender { press_with_command(0x1B); }
- (void)copy:(id)sender { press_with_command(0x06); }
- (void)paste:(id)sender { press_with_command(0x19); }
- (void)selectAll:(id)sender { press_with_command(0x04); }
- (void)undo:(id)sender { press_with_command(0x1D); }
- (void)redo:(id)sender { press_with_command(0x1C); }

@end

/* ---- the app's life ---- */

@implementation GameScene

- (void)scene:(UIScene *)connected willConnectToSession:(UISceneSession *)session options:(UISceneConnectionOptions *)options
{
    if (![connected isKindOfClass:UIWindowScene.class]) return;
    if (!app.controller) app.controller = [GameController new];
    self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene *)connected];
    self.window.rootViewController = app.controller;
    [self.window makeKeyAndVisible];
    start();
}

- (void)sceneDidBecomeActive:(UIScene *)now
{
    uikit_active(true);
    uikit_sound(true);
}

- (void)sceneWillResignActive:(UIScene *)now
{
    uikit_active(false);                           /* The game lets go of everything. */
    memset(app.fingers, 0, sizeof app.fingers);
    memset(app.modifiers, 0, sizeof app.modifiers);
    app.buttons = 0;
}

- (void)sceneWillEnterForeground:(UIScene *)now
{
    uikit_hidden(false);
    app.link.paused = NO;
}

/* The game sees one frame more, in which it can save. After that the app may not use the GPU, and may never be woken again. */
- (void)sceneDidEnterBackground:(UIScene *)now
{
    app.link.paused = YES;
    uikit_hidden(true);
    next_frame();
    gpu_settle();
    uikit_sound(false);
}

/* On a Mac somebody has closed the window. */
- (void)sceneDidDisconnect:(UIScene *)gone { end(); }

@end

@implementation GameApp

- (void)applicationWillTerminate:(UIApplication *)application { uikit_leave(); }

@end

int main(int argc, char **argv)
{
    app.argc = argc;
    app.argv = argv;
    @autoreleasepool {
        return UIApplicationMain(argc, argv, nil, NSStringFromClass(GameApp.class));
    }
}
