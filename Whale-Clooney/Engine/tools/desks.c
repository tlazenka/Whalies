// The desks in the window of the ride (see desks.h).

#include "desks.h"

#include <stddef.h>

#include "local.h"
#include "visit.h"

/// So much of the screen stays free around a window that is made for them, points: for the bar of the window and those of the system.
#define ASIDE 20
#define ABOVE 60

static struct {
    visit *visit;
    /// Where the window was, if it has been changed
    bool changed;
    int x, y, wide, high;
} desks;

static int within(int at, int least, int most) { return at > most ? most : at < least ? least : at; }

void desks_enter(void) {
    int wide = GetScreenWidth(), high = GetScreenHeight();
    local_speak(NULL);
    SetWindowTitle(LOCAL(DESK_ADA));
    SetWindowMinSize(VISIT_LEAST_WIDE, VISIT_LEAST_HIGH);
    desks.changed = false;
    if (IsWindowFullscreen() || IsWindowMaximized() || (!play_upright((float)wide, (float)high) && wide >= VISIT_WIDE * 3 / 4 && high >= VISIT_HIGH * 3 / 4)) {
        return;
    }
    int monitor = GetCurrentMonitor(), most_wide = GetMonitorWidth(monitor) - 2 * ASIDE, most_high = GetMonitorHeight(monitor) - 2 * ABOVE;
    int w = within(VISIT_WIDE, 0, most_wide), h = within(VISIT_HIGH, 0, most_high);
    if (w <= wide || h < VISIT_LEAST_HIGH || play_upright((float)w, (float)h)) {
        return;
    }
    // Its middle stays where it is, unless that is too near to an edge.
    Vector2 from = GetMonitorPosition(monitor), at = GetWindowPosition();
    desks.changed = true;
    desks.x = (int)at.x, desks.y = (int)at.y;
    desks.wide = wide, desks.high = high;
    SetWindowSize(w, h);
    SetWindowPosition(within(desks.x + (wide - w) / 2, (int)from.x + ASIDE, (int)from.x + ASIDE + most_wide - w),
                      within(desks.y + (high - h) / 2, (int)from.y + ABOVE, (int)from.y + ABOVE + most_high - h));
}

/// raylib says what was asked for (GetScreenWidth) and what there is to draw on (GetRenderWidth), and here these are in the same pixels.
bool desks_settled(void) {
    return !desks.changed || (GetRenderWidth() == GetScreenWidth() && GetRenderHeight() == GetScreenHeight());
}

bool desks_open(bool quiet) {
    if (!desks_settled()) {
        SetWindowSize(GetRenderWidth(), GetRenderHeight());
        desks.changed = false;
    }
    desks.visit = visit_open(NULL);
    if (!desks.visit) {
        return false;
    }
    play *game = visit_play(desks.visit);
    play_leads_back(game, LOCAL(QUESTION_STADIUM));
    if (quiet) {
        play_ada(game)->music = false;
    }
    // Escape closes a window there, and not the program.
    SetExitKey(KEY_NULL);
    return true;
}

bool desks_frame(void) { return visit_frame(desks.visit, NULL); }

void desks_close(void) {
    if (desks.visit) {
        visit_close(desks.visit);
        desks.visit = NULL;
        SetExitKey(KEY_ESCAPE);
    }
}

void desks_leave(const char *title) {
    SetWindowTitle(title);
    SetWindowMinSize(0, 0);
    if (desks.changed && !IsWindowFullscreen() && !IsWindowMaximized()) {
        SetWindowSize(desks.wide, desks.high);
        SetWindowPosition(desks.x, desks.y);
    }
    desks.changed = false;
}
