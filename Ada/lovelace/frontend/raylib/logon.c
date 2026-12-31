/*
 * Users, as on a Star. End Session, in the line at the top, closes a desktop: its windows, and what the log calls a session. What has been done
 * there is in the log, so there is nothing to be saved. Then there is an option sheet, Logon, with the name of everybody who has a desktop here,
 * and Start opens that of the one who is chosen. After Cancel nobody is there: the sign of a keyboard goes across the screen, until somebody
 * presses a key, or the screen.
 *
 * On a Star there is also a password. Here everybody is at the same computer, and has the same log.
 */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "raylib.h"
#include "stage.h"

#define EACH (p->upright ? 40.0f : 26.0f)          /* a row of the list, */
#define FIELD (p->upright ? 36.0f : 27.0f)         /* and the field above it */
#define SIDE 16.0f

int users_here(const play *p, user list[USERS])
{
    const bool here[USERS] = {true, p->other != NULL, p->plays_n > 0, false};
    int n = 0;
    for (int i = 0; i < USERS; i++) {
        if (!here[i]) continue;
        if (list) list[n] = (user)i;
        n++;
    }
    return n;
}

static const char *name_of(const play *p, user who) { return who == USER_ADA ? "Ada Lovelace" : who == USER_OTHER ? p->other->called : p->plays[0].by->who; }
static const char *game_of(const play *p, user who) { return who == USER_ADA ? LOCAL(DESK_ADA) : local_of(who == USER_OTHER ? p->other->name : p->plays[0].by->name); }

/* Who has this game among others, and winds it back, would not know that somebody else is at the desk. And without windows there is no line for
 * the command. */
bool can_end_session(const play *p) { return p->user != USER_NOBODY && !p->a.winds && p->now.windows && users_here(p, NULL) > 1; }

void end_session(play *p) { p->next = USER_NOBODY + 1; }

bool play_log_on(play *p, const char *name)
{
    user list[USERS];
    const int n = users_here(p, list);
    for (int i = 0; i < n; i++) {
        const char *it = name_of(p, list[i]), *s = name;
        while (*s && tolower((unsigned char)*s) == tolower((unsigned char)*it)) s++, it++;
        if (*s) continue;
        if (list[i] != p->user) p->next = list[i] + 1;
        return true;
    }
    return false;
}

/* The one whose name is chosen. Whoever types goes to the next name that begins like that. */
static user choose(play *p, const user *list, int n)
{
    const char typed = p->in->letters[0];
    if (p->choice < 0 || p->choice >= n) p->choice = 0;
    if (key(p, KEY_DOWN)) p->choice = (p->choice + 1) % n;
    if (key(p, KEY_UP)) p->choice = (p->choice + n - 1) % n;
    for (int i = 1; i <= n && typed > ' '; i++) {
        const int at = (p->choice + i) % n;
        if (tolower((unsigned char)name_of(p, list[at])[0]) != tolower((unsigned char)typed)) continue;
        p->choice = at;
        break;
    }
    return list[p->choice];
}

void draw_logon(play *p, Rectangle room)
{
    const dress *d = &p->now;
    const float em = 16, cap = type_cap(FACE_TEXT, em), label = type_width(FACE_TEXT, em, LOCAL(LOGON_NAME), -1) + 14;
    user list[USERS];
    const int n = users_here(p, list);
    const user who = choose(p, list, n);
    float names = 0, games = 0, wide, high, x, y;
    bool start = key(p, KEY_ENTER) || key(p, KEY_KP_ENTER), cancel;
    window w;
    for (int i = 0; i < n; i++) {
        names = fmaxf(names, type_width(FACE_TEXT, em, name_of(p, list[i]), -1));
        games = fmaxf(games, type_width(FACE_TEXT, em, game_of(p, list[i]), -1));
    }
    wide = fminf(room.width, SIDE * 2 + label + names + games + 44 + window_sides(p));
    high = window_head(p) + SIDE + FIELD + 12 + EACH * (float)n + SIDE;
    w = window_open(p, WINDOW_LOGON, (Rectangle){roundf(room.x + (room.width - wide) / 2), roundf(room.y + fmaxf(0, room.height - high) * 0.36f), wide, high});
    /* A header has them from the right to the left, and a menu from the left to the right. */
    if (w.tabs && window_command(p, &w, THING(ON_BUTTON, 80), LOCAL(COMMAND_START), LOCAL(KEY_ENTER))) start = true;
    cancel = window_command(p, &w, THING(ON_BUTTON, 81), LOCAL(COMMAND_CANCEL), LOCAL(KEY_ESC));
    if (!w.tabs && window_command(p, &w, THING(ON_BUTTON, 80), LOCAL(COMMAND_START), LOCAL(KEY_ENTER))) start = true;
    window_title(p, &w, local_of(help_about(HELP_LOGON)->name));
    x = w.in.x + SIDE + label;
    y = w.in.y + SIDE;
    type_draw(FACE_TEXT, em, LOCAL(LOGON_NAME), -1, w.in.x + SIDE, y + (FIELD + cap) / 2, d->ink);
    frame((Rectangle){x, y, w.in.x + w.in.width - SIDE - x, FIELD}, 1.5f, d->ink);
    type_draw(FACE_TEXT, em, name_of(p, who), -1, x + 9, y + (FIELD + cap) / 2, d->ink);
    y += FIELD + 12;
    for (int i = 0; i < n; i++) {
        const Rectangle r = {x, y + EACH * (float)i, w.in.x + w.in.width - SIDE - x, EACH};
        const bool on = list[i] == who;
        const Color ink = on ? chosen_ink(d) : d->ink;
        const float base = r.y + (EACH + cap) / 2, right = r.x + 9 + names + 18;
        if (on) box(r.x, r.y, r.width, r.height, chosen_paper(d));
        else if (hover(p, r)) box(r.x, r.y, r.width, r.height, mixed(d->paper, d->ink, 0.12f));
        type_draw(FACE_TEXT, em, name_of(p, list[i]), -1, r.x + 9, base, ink);
        draw_name(FACE_TEXT, em, game_of(p, list[i]), right, base, r.x + r.width - 6 - right, on ? ink : d->soft, on ? ink : d->soft);
        if (!tap(p, THING(ON_ROW, i), r)) continue;
        p->choice = i;
        if (twice(p, THING(ON_ROW, i))) start = true;
    }
    say(p, "%s", LOCAL(SAYS_LOGON));
    if (start) p->next = list[p->choice] + 1;
    else if (cancel) p->closes = true;
}

/* So far, and back again */
static float there_and_back(double way, float room)
{
    const float at = room > 0 ? (float)fmod(way, room * 2) : 0;
    return at < room ? at : room * 2 - at;
}

void draw_vacant(play *p)
{
    const dress *d = &p->now;
    const float times = 3, wide = 24 * times, high = 15 * times;
    draw_keyboard_sign(there_and_back(p->seconds * 48, p->w - wide), there_and_back(p->seconds * 31, p->h - high), times, d->ink, d->paper, true);
    if (p->released || p->in->pressed || p->in->letters[0]) ada_show(&p->a, SCREEN_LOGON);
}
