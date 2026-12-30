/*
 * What a frame sees of fingers, a mouse and keys, and what becomes of an app that somebody leaves: rcore_uikit.c.
 */
#include <string.h>

#include "raylib.h"

#include "../UIKit/host.h"
#include "check.h"
#include "host_script.h"
#include "uikit.h"

static void frame(void)
{
    BeginDrawing();
    script_wait(1.0 / 60);
    EndDrawing();
}

static void fingers(void)
{
    uikit_touch(HOST_BEGAN, 0, 10, 20);
    CHECK(!GetTouchPointCount(), "a finger is there before the next frame");
    frame();
    CHECK(GetTouchPointCount() == 1 && GetTouchPosition(0).x == 10 && GetTouchPosition(0).y == 20, "a finger is not where it came down");
    CHECK(IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && GetMousePosition().x == 10, "the first finger is no mouse");
    uikit_touch(HOST_MOVED, 0, 15, 20);
    uikit_touch(HOST_MOVED, 0, 30, 25);
    uikit_touch(HOST_BEGAN, 1, 100, 200);
    frame();
    CHECK(GetTouchPointCount() == 2 && GetTouchPosition(0).x == 30 && GetTouchPosition(1).y == 200 && GetTouchPointId(1) == 1, "a second finger doesn't come beside the first");
    CHECK(IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !IsMouseButtonPressed(MOUSE_BUTTON_LEFT), "it is pressed twice");
    uikit_touch(HOST_ENDED, 0, 30, 25);
    frame();
    CHECK(GetTouchPointCount() == 1 && GetTouchPointId(0) == 1 && GetTouchPosition(0).x == 100, "the second finger is not the first now");
    uikit_touch(HOST_CANCELLED, 1, 0, 0);
    frame();
    CHECK(!GetTouchPointCount() && !IsMouseButtonDown(MOUSE_BUTTON_LEFT) && IsMouseButtonReleased(MOUSE_BUTTON_LEFT), "a finger stays");
    frame();
}

/* Taps that begin and end before the next frame, two of them */
static void taps(void)
{
    int downs = 0, ups = 0;
    bool was = false;
    for (int i = 0; i < 2; i++) {
        uikit_touch(HOST_BEGAN, 0, 50, 50);
        uikit_touch(HOST_ENDED, 0, 50, 50);
    }
    for (int i = 0; i < 6; i++) {
        bool is;
        frame();
        is = GetTouchPointCount() > 0;
        downs += is && !was;
        ups += !is && was;
        was = is;
    }
    CHECK(downs == 2 && ups == 2, "of two short taps a game sees %d, and %d ends", downs, ups);
    uikit_touch(HOST_BEGAN, 0, 50, 50);
    uikit_touch(HOST_ENDED, 0, 50, 50);
    uikit_touch(HOST_BEGAN, 1, 90, 50);            /* another finger comes at once */
    frame();
    frame();
    CHECK(!GetTouchPointCount(), "nobody sees that the first has gone up");
    frame();
    CHECK(GetTouchPointCount() == 1 && GetTouchPosition(0).x == 90, "the other one doesn't come after that");
    uikit_touch(HOST_ENDED, 1, 90, 50);
    frame();
    frame();
}

static void mouse(void)
{
    uikit_pointer(5, 6);
    uikit_button(0, true);
    uikit_button(0, false);
    uikit_wheel(0, 1.5f);
    uikit_wheel(0, 0.5f);
    frame();
    CHECK(GetMousePosition().x == 5 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !GetTouchPointCount(), "a click is not one");
    frame();
    CHECK(IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && GetMouseWheelMoveV().y == 2, "the wheel, or the end of a click");
    frame();
    CHECK(GetMouseWheelMoveV().y == 0, "the wheel goes on");
    uikit_button(1, true);
    frame();
    CHECK(IsMouseButtonDown(MOUSE_BUTTON_RIGHT) && !IsMouseButtonDown(MOUSE_BUTTON_LEFT), "the right button is not the right one");
    uikit_button(1, false);
    frame();
}

static void keys(void)
{
    static const struct { int usage, key; } some[] = {
        { 0x04, KEY_A }, { 0x1D, KEY_Z }, { 0x1E, KEY_ONE }, { 0x26, KEY_NINE }, { 0x27, KEY_ZERO }, { 0x28, KEY_ENTER }, { 0x29, KEY_ESCAPE }, { 0x2A, KEY_BACKSPACE },
        { 0x2B, KEY_TAB }, { 0x2C, KEY_SPACE }, { 0x2D, KEY_MINUS }, { 0x31, KEY_BACKSLASH }, { 0x33, KEY_SEMICOLON }, { 0x36, KEY_COMMA }, { 0x37, KEY_PERIOD }, { 0x38, KEY_SLASH },
        { 0x39, KEY_CAPS_LOCK }, { 0x3A, KEY_F1 }, { 0x44, KEY_F11 }, { 0x49, KEY_INSERT }, { 0x4A, KEY_HOME }, { 0x4B, KEY_PAGE_UP }, { 0x4C, KEY_DELETE }, { 0x4D, KEY_END },
        { 0x4E, KEY_PAGE_DOWN }, { 0x4F, KEY_RIGHT }, { 0x50, KEY_LEFT }, { 0x51, KEY_DOWN }, { 0x52, KEY_UP }, { 0x53, KEY_NUM_LOCK }, { 0x58, KEY_KP_ENTER }, { 0x59, KEY_KP_1 },
        { 0x62, KEY_KP_0 }, { 0x63, KEY_KP_DECIMAL }, { 0x67, KEY_KP_EQUAL }, { 0xE0, KEY_LEFT_CONTROL }, { 0xE1, KEY_LEFT_SHIFT }, { 0xE3, KEY_LEFT_SUPER }, { 0xE7, KEY_RIGHT_SUPER },
    };
    for (size_t i = 0; i < sizeof some / sizeof *some; i++) {
        uikit_key(some[i].usage, true, NULL);
        uikit_key(some[i].usage, false, NULL);
        frame();
        CHECK(IsKeyPressed(some[i].key) && GetKeyPressed() == some[i].key && !GetKeyPressed(), "usage 0x%x is not key %d", some[i].usage, some[i].key);
        frame();
        CHECK(IsKeyReleased(some[i].key), "key %d doesn't go up", some[i].key);
    }
    uikit_key(0x04, true, "a");
    uikit_key(0x04, false, NULL);
    uikit_key(0x05, true, "\xc3\x9f");
    uikit_key(0x05, false, NULL);
    uikit_key(0x52, true, "UIKeyInputUpArrow");    /* What Apple has for a key without a letter is no text. */
    uikit_key(0x52, false, NULL);
    frame();
    CHECK(GetCharPressed() == 'a' && GetCharPressed() == 0, "a letter");
    frame();
    CHECK(GetCharPressed() == 0xDF, "a letter that is not in ASCII");
    for (int i = 0; i < 4; i++) {
        frame();
        CHECK(!GetCharPressed(), "an arrow writes something");
    }
}

/* A key that is held is pressed again after a while, and then again and again. */
static void held(void)
{
    int again = 0, letters = 0;
    uikit_key(0x04, true, "a");
    frame();
    CHECK(GetCharPressed() == 'a', "the letter of a key that is held");
    for (int i = 0; i < 18; i++) {
        frame();
        again += IsKeyPressedRepeat(KEY_A);
    }
    CHECK(!again, "it is pressed again too early");
    for (int i = 0; i < 60; i++) {
        frame();
        again += IsKeyPressedRepeat(KEY_A);
        letters += GetCharPressed() == 'a';
    }
    CHECK(again >= 14 && again <= 20 && letters == again, "in a second it is pressed %d times more, and writes %d letters", again, letters);
    uikit_key(0x04, false, NULL);
    frame();
    for (int i = 0; i < 60; i++) {
        frame();
        CHECK(!IsKeyPressedRepeat(KEY_A), "it is still pressed");
    }
    uikit_key(0xE1, true, NULL);                   /* Shift is held all the time, and nothing is pressed again. */
    for (int i = 0; i < 60; i++) {
        frame();
        CHECK(!IsKeyPressedRepeat(KEY_LEFT_SHIFT) && IsKeyDown(KEY_LEFT_SHIFT), "Shift is pressed again");
    }
    uikit_key(0xE1, false, NULL);
    frame();
}

/* ⌘C from the menu: all of it at once, and the game sees both keys down in one frame. */
static void with_command(void)
{
    uikit_key(0xE3, true, NULL);
    uikit_key(0x06, true, NULL);
    uikit_key(0x06, false, NULL);
    uikit_key(0xE3, false, NULL);
    frame();
    CHECK(IsKeyDown(KEY_LEFT_SUPER) && IsKeyPressed(KEY_C), "Command and C are not down together");
    frame();
    CHECK(!IsKeyDown(KEY_LEFT_SUPER) && !IsKeyDown(KEY_C), "they stay down");
    CHECK(!GetClipboardText(), "something was copied");
    SetClipboardText("copied");
    CHECK(GetClipboardText() && !strcmp(GetClipboardText(), "copied"), "the clipboard");
}

static void life(void)
{
    uikit_touch(HOST_BEGAN, 0, 10, 20);
    uikit_key(0x04, true, "a");
    frame();
    CHECK(IsWindowFocused() && !IsWindowHidden() && !IsWindowMinimized() && IsWindowMaximized(), "an app in front");
    uikit_active(false);
    frame();
    CHECK(!IsWindowFocused() && !IsWindowHidden(), "an app that isn't active");
    CHECK(!GetTouchPointCount() && !IsKeyDown(KEY_A), "something is still pressed when the app isn't in front");
    uikit_hidden(true);
    CHECK(IsWindowHidden() && IsWindowMinimized(), "an app in the background");
    uikit_hidden(false);
    uikit_active(true);
    frame();
    CHECK(IsWindowFocused() && !IsWindowHidden(), "an app that is back");
}

static void exits(void)
{
    CHECK(!uikit_ends(), "this one can be left");
    uikit_key(0x29, true, NULL);
    frame();
    CHECK(!WindowShouldClose(), "Escape ends an app that has no end");
    uikit_key(0x29, false, NULL);
    frame();
}

static void bars(void)
{
    const uikit_edges e = uikit_safe_edges();
    CHECK(e.top == 0 && e.bottom == 0, "a view that ends at the bars is under one");
}

int main(int argc, char **argv)
{
    (void)argc, (void)argv;
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(390, 844, "input");
    SetTargetFPS(60);
    frame();
    CHECK(uikit_rate() == 60, "it wants %d frames a second", uikit_rate());
    CHECK(GetFrameTime() < 0.02f, "a frame waits by itself");
    fingers();
    taps();
    mouse();
    keys();
    held();
    with_command();
    life();
    exits();
    bars();
    CloseWindow();
    return checked("input");
}
