/*
 * raylib on an iPhone, an iPad, or a Mac with Catalyst: a platform as those in Vendor/raylib/src/platforms. raylib has none for these.
 *
 * rcore.c is taken in here as it is. It knows no platform by the name of PLATFORM_UIKIT and leaves out what one brings, and that follows. So
 * nothing in Vendor is changed. What it draws goes to OpenGL ES 2, which is gles.c. What only UIKit can do is behind host.h, and so this file is
 * plain C, and the tests have it on any machine.
 *
 * What a frame gets of the input: UIKit tells of a finger, a button or a key as it happens, and a short tap can begin and end between two frames.
 * raylib compares one frame with the one before. So what happens waits in a queue. A frame takes from it up to something that would undo what
 * it has just seen, and the rest is for the next one.
 */
#if !defined(_POSIX_C_SOURCE) && !defined(__APPLE__)
#define _POSIX_C_SOURCE 200809L
#endif
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-W#pragma-messages"
#endif
#include "rcore.c"
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include "gles.h"
#include "host.h"
#include "uikit.h"
#undef main

typedef enum { FINGER_BEGAN, FINGER_MOVED, FINGER_ENDED, FINGER_CANCELLED, POINTER, BUTTON_DOWN, BUTTON_UP, WHEEL, KEY_IS_DOWN, KEY_IS_UP, LETTER } event_kind;
typedef struct { event_kind kind; int which; float x, y; } event;

/* After so long a key that is held is pressed again, and then every so often. */
#define FIRST_AGAIN 0.4
#define NEXT_AGAIN 0.05
enum { LETTERS = 4 };

static struct {
    void (*frame)(void), (*leave)(void);
    event *events;
    int n, room;
    struct { int key, letters[LETTERS]; double again; } held;      /* the key that was pressed last, and what it writes */
    double base;
    int rate;
    bool gone, whole;
    char title[200];
} app;

/* ---- the program ---- */

void uikit_main_loop(void (*frame)(void), void (*leave)(void))
{
    app.frame = frame;
    app.leave = leave;
}

bool uikit_frame(void)
{
    if (app.frame && !app.gone) app.frame();
    return app.frame && !app.gone && !CORE.Window.shouldClose;
}

void uikit_leave(void)
{
    if (app.leave && !app.gone) app.leave();
    app.gone = true;
}

int uikit_rate(void) { return app.rate; }
bool uikit_ends(void) { return host_ends(); }

void uikit_whole_screen(void)
{
    app.whole = true;
    host_whole_screen();
    uikit_resized();
}

uikit_edges uikit_safe_edges(void)
{
    const host_view v = host_look();
    return app.whole ? (uikit_edges){ v.top, v.left, v.bottom, v.right } : (uikit_edges){ 0, 0, 0, 0 };
}

/* ---- the window ---- */

/* The window is as large as the view, and has all of the pixels of the screen. What is drawn is counted in points, as with FLAG_WINDOW_HIGHDPI. */
static bool take_size(void)
{
    const host_view v = host_look();
    const float density = v.density > 0 ? v.density : 1;
    const unsigned int width = (unsigned int)lroundf(v.width * density), height = (unsigned int)lroundf(v.height * density);
    if (!width || !height) return false;
    if (CORE.Window.ready && CORE.Window.render.width == width && CORE.Window.render.height == height && CORE.Window.screenScale.m0 == density) return true;
    if (!gles_screen((int)width, (int)height, FLAG_IS_SET(CORE.Window.flags, FLAG_MSAA_4X_HINT) ? 4 : 1)) return false;
    CORE.Window.screen.width = (unsigned int)lroundf(v.width);
    CORE.Window.screen.height = (unsigned int)lroundf(v.height);
    CORE.Window.display.width = (unsigned int)lroundf(v.screen_width);
    CORE.Window.display.height = (unsigned int)lroundf(v.screen_height);
    CORE.Window.render.width = CORE.Window.currentFbo.width = width;
    CORE.Window.render.height = CORE.Window.currentFbo.height = height;
    CORE.Window.screenScale = MatrixScale((float)width / (float)CORE.Window.screen.width, (float)height / (float)CORE.Window.screen.height, 1);
    return true;
}

void uikit_resized(void)
{
    const unsigned int width = CORE.Window.render.width, height = CORE.Window.render.height;
    if (!CORE.Window.ready || !take_size() || (width == CORE.Window.render.width && height == CORE.Window.render.height)) return;
    rlSetFramebufferWidth(CORE.Window.render.width);
    rlSetFramebufferHeight(CORE.Window.render.height);
    SetupViewport(CORE.Window.render.width, CORE.Window.render.height);
    CORE.Window.resizedLastFrame = true;
}

static void *no_extension(const char *name)
{
    (void)name;
    return NULL;
}

int InitPlatform(void)
{
    const int width = CORE.Window.screen.width, height = CORE.Window.screen.height;
    /* The system says how large the window is and where. A game that finds it maximized doesn't try. */
    FLAG_SET(CORE.Window.flags, FLAG_WINDOW_HIGHDPI | FLAG_WINDOW_MAXIMIZED);
    FLAG_CLEAR(CORE.Window.flags, FLAG_WINDOW_HIDDEN | FLAG_WINDOW_MINIMIZED | FLAG_WINDOW_UNFOCUSED);
    host_resize(width, height);
    if (CORE.Window.title) SetWindowTitle(CORE.Window.title);
    if (!take_size()) {
        TRACELOG(LOG_FATAL, "PLATFORM: There is no GPU to draw with");
        return -1;
    }
    CORE.Window.ready = true;
    rlLoadExtensions((void *)no_extension);
    app.base = host_seconds();
    CORE.Time.previous = 0;
    CORE.Storage.basePath = GetWorkingDirectory();
    TRACELOG(LOG_INFO, "PLATFORM: UIKIT: %i x %i points, %i x %i pixels", CORE.Window.screen.width, CORE.Window.screen.height, CORE.Window.render.width,
             CORE.Window.render.height);
    return 0;
}

void ClosePlatform(void)
{
    free(app.events);
    app.events = NULL;
    app.n = app.room = 0;
}

bool WindowShouldClose(void) { return CORE.Window.ready ? CORE.Window.shouldClose : true; }
void ToggleFullscreen(void) { }
void ToggleBorderlessWindowed(void) { }
void MaximizeWindow(void) { }
void MinimizeWindow(void) { }
void RestoreWindow(void) { }
void SetWindowState(unsigned int flags) { (void)flags; }
void ClearWindowState(unsigned int flags) { (void)flags; }
void SetWindowIcon(Image image) { (void)image; }
void SetWindowIcons(Image *images, int count) { (void)images, (void)count; }

void SetWindowTitle(const char *title)
{
    snprintf(app.title, sizeof app.title, "%s", title ? title : "");
    CORE.Window.title = app.title;
    host_title(app.title);
}

void SetWindowPosition(int x, int y) { (void)x, (void)y; }
void SetWindowMonitor(int monitor) { (void)monitor; }

void SetWindowMinSize(int width, int height)
{
    CORE.Window.screenMin.width = width;
    CORE.Window.screenMin.height = height;
    host_least(width, height);
}

void SetWindowMaxSize(int width, int height)
{
    CORE.Window.screenMax.width = width;
    CORE.Window.screenMax.height = height;
}

void SetWindowSize(int width, int height) { host_resize(width, height); }
void SetWindowOpacity(float opacity) { (void)opacity; }
void SetWindowFocused(void) { }
void *GetWindowHandle(void) { return NULL; }

int GetMonitorCount(void) { return 1; }
int GetCurrentMonitor(void) { return 0; }
Vector2 GetMonitorPosition(int monitor) { (void)monitor; return (Vector2){ 0, 0 }; }
int GetMonitorWidth(int monitor) { (void)monitor; return (int)lroundf(host_look().screen_width); }
int GetMonitorHeight(int monitor) { (void)monitor; return (int)lroundf(host_look().screen_height); }
int GetMonitorPhysicalWidth(int monitor) { (void)monitor; return 0; }
int GetMonitorPhysicalHeight(int monitor) { (void)monitor; return 0; }
int GetMonitorRefreshRate(int monitor) { (void)monitor; return host_look().rate; }
const char *GetMonitorName(int monitor) { (void)monitor; return ""; }
Vector2 GetWindowPosition(void) { return (Vector2){ 0, 0 }; }
Vector2 GetWindowScaleDPI(void) { return (Vector2){ CORE.Window.screenScale.m0, CORE.Window.screenScale.m5 }; }

void SetClipboardText(const char *text) { host_copy(text ? text : ""); }
const char *GetClipboardText(void) { return host_clipboard(); }
#if SUPPORT_CLIPBOARD_IMAGE
Image GetClipboardImage(void) { return (Image){ 0 }; }
#endif

void ShowCursor(void) { CORE.Input.Mouse.cursorHidden = false; }
void HideCursor(void) { CORE.Input.Mouse.cursorHidden = true; }
void EnableCursor(void) { CORE.Input.Mouse.cursorHidden = CORE.Input.Mouse.cursorLocked = false; }
void DisableCursor(void) { CORE.Input.Mouse.cursorHidden = CORE.Input.Mouse.cursorLocked = true; }
void SetMouseCursor(int cursor) { CORE.Input.Mouse.cursor = cursor; }

void SetMousePosition(int x, int y)
{
    CORE.Input.Mouse.currentPosition = (Vector2){ (float)x, (float)y };
    CORE.Input.Mouse.previousPosition = CORE.Input.Mouse.currentPosition;
}

/* The host calls for a frame when it is time for one. So the game doesn't wait for that itself, but the host gets to know how many it wants. */
void SwapScreenBuffer(void)
{
    if (CORE.Time.target > 0) app.rate = (int)lround(1 / CORE.Time.target);
    CORE.Time.target = 0;
    gles_show();
}

double GetTime(void) { return host_seconds() - app.base; }
void OpenURL(const char *url) { host_open(url); }
int SetGamepadMappings(const char *mappings) { (void)mappings; return 0; }
void SetGamepadVibration(int gamepad, float left, float right, float duration) { (void)gamepad, (void)left, (void)right, (void)duration; }
const char *GetKeyName(int key) { (void)key; return ""; }

/* ---- what somebody does ---- */

static void add(event_kind kind, int which, float x, float y)
{
    if (!CORE.Window.ready) return;
    if (app.n == app.room) {
        const int room = app.room ? app.room * 2 : 64;
        event *more = realloc(app.events, (size_t)room * sizeof *more);
        if (!more) return;
        app.events = more;
        app.room = room;
    }
    /* A finger or a mouse that only moves on is where it is now. */
    if (app.n && (kind == FINGER_MOVED || kind == POINTER) && app.events[app.n - 1].kind == kind && app.events[app.n - 1].which == which) app.n--;
    app.events[app.n++] = (event){ kind, which, x, y };
}

void uikit_touch(host_phase phase, int finger, float x, float y)
{
    add(phase == HOST_BEGAN ? FINGER_BEGAN : phase == HOST_MOVED ? FINGER_MOVED : phase == HOST_ENDED ? FINGER_ENDED : FINGER_CANCELLED, finger, x, y);
}

void uikit_pointer(float x, float y) { add(POINTER, 0, x, y); }

void uikit_button(int button, bool down)
{
    if (button >= 0 && button <= MOUSE_BUTTON_BACK) add(down ? BUTTON_DOWN : BUTTON_UP, button, 0, 0);
}

void uikit_wheel(float x, float y) { add(WHEEL, 0, x, y); }

/* raylib's name for a key. Both count the letters by where they are on an American keyboard. */
static int key_of(int usage)
{
    static const short others[] = {                /* from Return, 0x28, to the keypad's =, 0x67 */
        KEY_ENTER, KEY_ESCAPE, KEY_BACKSPACE, KEY_TAB, KEY_SPACE, KEY_MINUS, KEY_EQUAL, KEY_LEFT_BRACKET, KEY_RIGHT_BRACKET, KEY_BACKSLASH, 0, KEY_SEMICOLON,
        KEY_APOSTROPHE, KEY_GRAVE, KEY_COMMA, KEY_PERIOD, KEY_SLASH, KEY_CAPS_LOCK, KEY_F1, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_F6, KEY_F7, KEY_F8, KEY_F9,
        KEY_F10, KEY_F11, KEY_F12, KEY_PRINT_SCREEN, KEY_SCROLL_LOCK, KEY_PAUSE, KEY_INSERT, KEY_HOME, KEY_PAGE_UP, KEY_DELETE, KEY_END, KEY_PAGE_DOWN,
        KEY_RIGHT, KEY_LEFT, KEY_DOWN, KEY_UP, KEY_NUM_LOCK, KEY_KP_DIVIDE, KEY_KP_MULTIPLY, KEY_KP_SUBTRACT, KEY_KP_ADD, KEY_KP_ENTER, KEY_KP_1, KEY_KP_2,
        KEY_KP_3, KEY_KP_4, KEY_KP_5, KEY_KP_6, KEY_KP_7, KEY_KP_8, KEY_KP_9, KEY_KP_0, KEY_KP_DECIMAL, 0, KEY_KB_MENU, 0, KEY_KP_EQUAL,
    };
    static const short modifiers[] = {
        KEY_LEFT_CONTROL, KEY_LEFT_SHIFT, KEY_LEFT_ALT, KEY_LEFT_SUPER, KEY_RIGHT_CONTROL, KEY_RIGHT_SHIFT, KEY_RIGHT_ALT, KEY_RIGHT_SUPER,
    };
    if (usage >= 0x04 && usage <= 0x1D) return KEY_A + usage - 0x04;
    if (usage >= 0x1E && usage <= 0x26) return KEY_ONE + usage - 0x1E;
    if (usage == 0x27) return KEY_ZERO;
    if (usage >= 0x28 && usage <= 0x67) return others[usage - 0x28];
    if (usage >= 0xE0 && usage <= 0xE7) return modifiers[usage - 0xE0];
    return 0;
}

/* Letters, digits, signs, and the block of numbers. The others have a name where these have what they write, such as UIKeyInputUpArrow. */
static bool writes(int usage)
{
    return !usage || (usage >= 0x04 && usage <= 0x27) || (usage >= 0x2C && usage <= 0x38) || (usage >= 0x54 && usage <= 0x64) || usage == 0x67
        || (usage >= 0x85 && usage < 0xE0);
}

void uikit_key(int usage, bool down, const char *letters)
{
    const int key = key_of(usage);
    if (key) add(down ? KEY_IS_DOWN : KEY_IS_UP, key, 0, 0);
    if (!down || !letters || !writes(usage)) return;
    while (*letters) {
        int size = 0;
        const int letter = GetCodepointNext(letters, &size);
        if (letter >= 0x20 && letter != 0x7F && (letter < 0xF700 || letter > 0xF8FF)) add(LETTER, letter, 0, 0);       /* Apple has keys without a letter there. */
        letters += size > 0 ? size : 1;
    }
}

/* Everything is let go of: nobody says so once the app is not in front any more. */
static void let_go(void)
{
    for (int i = CORE.Input.Touch.pointCount - 1; i >= 0; i--) add(FINGER_CANCELLED, CORE.Input.Touch.pointId[i], 0, 0);
    for (int i = 0; i <= MOUSE_BUTTON_BACK; i++)
        if (CORE.Input.Mouse.currentButtonState[i]) add(BUTTON_UP, i, 0, 0);
    for (int i = 0; i < MAX_KEYBOARD_KEYS; i++)
        if (CORE.Input.Keyboard.currentKeyState[i]) add(KEY_IS_UP, i, 0, 0);
}

void uikit_active(bool active)
{
    if (active) FLAG_CLEAR(CORE.Window.flags, FLAG_WINDOW_UNFOCUSED);
    else {
        FLAG_SET(CORE.Window.flags, FLAG_WINDOW_UNFOCUSED);
        app.n = 0;
        let_go();
    }
}

void uikit_hidden(bool hidden)
{
    if (hidden) FLAG_SET(CORE.Window.flags, FLAG_WINDOW_HIDDEN | FLAG_WINDOW_MINIMIZED);
    else FLAG_CLEAR(CORE.Window.flags, FLAG_WINDOW_HIDDEN | FLAG_WINDOW_MINIMIZED);
}

/* ---- what a frame sees of it ---- */

static int finger_at(int finger)
{
    for (int i = 0; i < CORE.Input.Touch.pointCount; i++)
        if (CORE.Input.Touch.pointId[i] == finger) return i;
    return -1;
}

static void gesture(int action)
{
#if SUPPORT_GESTURES_SYSTEM
    GestureEvent e = { .touchAction = action, .pointCount = CORE.Input.Touch.pointCount };
    for (int i = 0; i < e.pointCount && i < MAX_TOUCH_POINTS; i++) {
        e.pointId[i] = CORE.Input.Touch.pointId[i];
        e.position[i] = (Vector2){ CORE.Input.Touch.position[i].x / (float)GetScreenWidth(), CORE.Input.Touch.position[i].y / (float)GetScreenHeight() };
    }
    ProcessGestureEvent(e);
#else
    (void)action;
#endif
}

static void press(int key)
{
    CORE.Input.Keyboard.currentKeyState[key] = 1;
    if (CORE.Input.Keyboard.keyPressedQueueCount < MAX_KEY_PRESSED_QUEUE) CORE.Input.Keyboard.keyPressedQueue[CORE.Input.Keyboard.keyPressedQueueCount++] = key;
}

static void write_letter(int letter)
{
    if (CORE.Input.Keyboard.charPressedQueueCount < MAX_CHAR_PRESSED_QUEUE) CORE.Input.Keyboard.charPressedQueue[CORE.Input.Keyboard.charPressedQueueCount++] = letter;
}

/* Does it undo something of this frame? A finger that comes down after another one has gone up would, too: many games only ask whether one is down. */
static bool belongs_to_the_next(const event *e, const event *seen, int n)
{
    for (int i = 0; i < n; i++)
        switch (e->kind) {
        case FINGER_BEGAN: if (seen[i].kind == FINGER_ENDED || seen[i].kind == FINGER_CANCELLED) return true; break;
        case FINGER_ENDED: case FINGER_CANCELLED: if (seen[i].kind == FINGER_BEGAN && seen[i].which == e->which) return true; break;
        case BUTTON_DOWN: if (seen[i].kind == BUTTON_UP && seen[i].which == e->which) return true; break;
        case BUTTON_UP: if (seen[i].kind == BUTTON_DOWN && seen[i].which == e->which) return true; break;
        case KEY_IS_DOWN: if (seen[i].kind == KEY_IS_UP && seen[i].which == e->which) return true; break;
        case KEY_IS_UP: if (seen[i].kind == KEY_IS_DOWN && seen[i].which == e->which) return true; break;
        default: break;
        }
    return false;
}

static void finger_goes(int i)
{
    for (; i + 1 < CORE.Input.Touch.pointCount; i++) {
        CORE.Input.Touch.pointId[i] = CORE.Input.Touch.pointId[i + 1];
        CORE.Input.Touch.position[i] = CORE.Input.Touch.position[i + 1];
    }
    CORE.Input.Touch.pointCount--;
}

static void see(const event *e)
{
    const int i = finger_at(e->which);
    switch (e->kind) {
    case FINGER_BEGAN:
        if (i >= 0 || CORE.Input.Touch.pointCount == MAX_TOUCH_POINTS) break;
        CORE.Input.Touch.pointId[CORE.Input.Touch.pointCount] = e->which;
        CORE.Input.Touch.position[CORE.Input.Touch.pointCount++] = (Vector2){ e->x, e->y };
        gesture(TOUCH_ACTION_DOWN);
        break;
    case FINGER_MOVED:
        if (i < 0) break;
        CORE.Input.Touch.position[i] = (Vector2){ e->x, e->y };
        gesture(TOUCH_ACTION_MOVE);
        break;
    case FINGER_ENDED:
    case FINGER_CANCELLED:
        if (i < 0) break;
        if (e->kind == FINGER_ENDED) CORE.Input.Touch.position[i] = (Vector2){ e->x, e->y };
        if (!i) CORE.Input.Mouse.currentPosition = CORE.Input.Touch.position[0];
        gesture(e->kind == FINGER_ENDED ? TOUCH_ACTION_UP : TOUCH_ACTION_CANCEL);
        finger_goes(i);
        break;
    case POINTER:
        CORE.Input.Mouse.currentPosition = (Vector2){ e->x, e->y };
        CORE.Input.Mouse.cursorOnScreen = true;
        break;
    case BUTTON_DOWN: CORE.Input.Mouse.currentButtonState[e->which] = 1; break;
    case BUTTON_UP: CORE.Input.Mouse.currentButtonState[e->which] = 0; break;
    case WHEEL:
        CORE.Input.Mouse.currentWheelMove.x += e->x;
        CORE.Input.Mouse.currentWheelMove.y += e->y;
        break;
    case KEY_IS_DOWN:
        if (CORE.Input.Keyboard.currentKeyState[e->which]) break;
        press(e->which);
        app.held.key = e->which < KEY_LEFT_SHIFT || e->which > KEY_RIGHT_SUPER ? e->which : 0;
        memset(app.held.letters, 0, sizeof app.held.letters);
        app.held.again = GetTime() + FIRST_AGAIN;
        if (e->which == CORE.Input.Keyboard.exitKey && host_ends()) CORE.Window.shouldClose = true;
        break;
    case KEY_IS_UP:
        CORE.Input.Keyboard.currentKeyState[e->which] = 0;
        if (app.held.key == e->which) app.held.key = 0;
        break;
    case LETTER:
        write_letter(e->which);
        for (int k = 0; k < LETTERS; k++)
            if (!app.held.letters[k]) {
                app.held.letters[k] = e->which;
                break;
            }
        break;
    }
}

void PollInputEvents(void)
{
    int n = 0;
#if SUPPORT_GESTURES_SYSTEM
    UpdateGestures();
#endif
    CORE.Window.resizedLastFrame = false;
    CORE.Input.Keyboard.keyPressedQueueCount = CORE.Input.Keyboard.charPressedQueueCount = 0;
    memcpy(CORE.Input.Keyboard.previousKeyState, CORE.Input.Keyboard.currentKeyState, sizeof CORE.Input.Keyboard.previousKeyState);
    memset(CORE.Input.Keyboard.keyRepeatInFrame, 0, sizeof CORE.Input.Keyboard.keyRepeatInFrame);
    memcpy(CORE.Input.Mouse.previousButtonState, CORE.Input.Mouse.currentButtonState, sizeof CORE.Input.Mouse.previousButtonState);
    memcpy(CORE.Input.Touch.previousTouchState, CORE.Input.Touch.currentTouchState, sizeof CORE.Input.Touch.previousTouchState);
    memcpy(CORE.Input.Touch.previousPosition, CORE.Input.Touch.position, sizeof CORE.Input.Touch.previousPosition);
    CORE.Input.Mouse.previousWheelMove = CORE.Input.Mouse.currentWheelMove;
    CORE.Input.Mouse.currentWheelMove = (Vector2){ 0, 0 };
    CORE.Input.Mouse.previousPosition = CORE.Input.Mouse.currentPosition;

    while (n < app.n && !belongs_to_the_next(&app.events[n], app.events, n)) see(&app.events[n++]);
    if (n) memmove(app.events, app.events + n, (size_t)(app.n -= n) * sizeof *app.events);

    /* The first finger counts as the mouse as well, as with raylib on Android. */
    memset(CORE.Input.Touch.currentTouchState, 0, sizeof CORE.Input.Touch.currentTouchState);
    if (CORE.Input.Touch.pointCount) {
        CORE.Input.Touch.currentTouchState[MOUSE_BUTTON_LEFT] = 1;
        CORE.Input.Mouse.currentPosition = CORE.Input.Touch.position[0];
    }
    if (app.held.key && GetTime() >= app.held.again) {
        app.held.again = GetTime() + NEXT_AGAIN;
        CORE.Input.Keyboard.keyRepeatInFrame[app.held.key] = 1;
        for (int k = 0; k < LETTERS && app.held.letters[k]; k++) write_letter(app.held.letters[k]);
    }
}
