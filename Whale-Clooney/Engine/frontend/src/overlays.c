// The front end's overlays added in milestone 4b (see stadium/frontend.h): the menu as StadiumKit's TopBar menu lists it
// (StadiumViews.swift; the app keeps it hidden), and a caption of what VoiceOver reads for the ride and the actions it
// offers (stadium/access.h), with the keys that run them here; since milestone 6a, the recovery screen
// (SkinRecoveryView) when no package passes.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "billboard.h"
#include "internal.h"
#include "stadium/access.h"

static Color shade(float r, float g, float b, float a) {
    Color c = {(unsigned char)(r * 255 + 0.5f), (unsigned char)(g * 255 + 0.5f), (unsigned char)(b * 255 + 0.5f), (unsigned char)(fminf(1, fmaxf(0, a)) * 255 + 0.5f)};
    return c;
}

/// The default font has no multiplication sign: the streak reads "x".
static void plain(const char *text, char *out, size_t size) {
    size_t j = 0;
    for (const char *c = text; *c && j + 1 < size; c++) {
        if ((unsigned char)c[0] == 0xC3 && (unsigned char)c[1] == 0x97) {
            out[j++] = 'x';
            c++;
        } else {
            out[j++] = *c;
        }
    }
    out[j] = 0;
}

/// The menu's lines: RideTallySection, DebugSection, the Appearance section's picker and line and the last section's
/// Play again and Sound, in their order (a rule where the last section has no heading); the run's export is not here.
static int menu_lines(const sc_session *s, const sc_frontend_options *o, const char *package_name, char lines[][64], bool heading[], bool dim[]) {
    int n = 0;
#define LINE(h, d, ...)                                         \
    do {                                                        \
        snprintf(lines[n], 64, __VA_ARGS__);                    \
        heading[n] = (h), dim[n] = (d);                         \
        n++;                                                    \
    } while (0)
    LINE(true, false, "WhaleKart");
    sc_menu_line tally[5];
    int count = sc_ride_menu_tally(&s->snapshot, &s->parameters, tally);
    for (int i = 0; i < count; i++) {
        char text[64];
        plain(tally[i].text, text, sizeof text);
        LINE(false, false, "%s", text);
    }
    int state = sc_session_repeat_state(s);
    LINE(true, false, "Debug");
    LINE(false, false, "Level: %s (R)", sc_ride_debug_title(state));
    // The Static toggle is disabled at the normal level, as the menu has it.
    LINE(false, state == SC_REPEAT_OFF, "Static: %s (P)", sc_session_parked(s) ? "on" : "off");
    LINE(true, false, "Appearance");
    LINE(false, false, "Appearance for the next game: %s (A)", o->appearance_next ? o->appearance_next : package_name);
    LINE(false, false, "Now showing %s", package_name);
    LINE(true, false, "%s", "");
    LINE(false, false, "Play again (N)");
    LINE(false, false, "Sound: %s (S)", s->audio_output >= 0 && s->audio_output < SC_AUDIO_OUTPUTS ? sc_audio_output_names[s->audio_output] : "?");
#undef LINE
    return n;
}

int sc_frontend_menu_text(const sc_frontend *f, const sc_session *s, const sc_frontend_options *o, char *out, size_t size) {
    char lines[FE_MENU_LINES][64];
    bool heading[FE_MENU_LINES], dim[FE_MENU_LINES];
    int n = menu_lines(s, o, fe_package_name(f), lines, heading, dim);
    size_t at = 0;
    for (int i = 0; i < n && size; i++) {
        int w = snprintf(out + at, size - at, "%s\n", lines[i]);
        at += w > 0 && (size_t)w < size - at ? (size_t)w : size - at - 1;
    }
    return n;
}

void fe_draw_menu(const sc_session *s, const sc_frontend_options *o, float x, float y, const char *package_name) {
    float k = o->pixel_scale;
    Font font = GetFontDefault();
    char lines[FE_MENU_LINES][64];
    bool heading[FE_MENU_LINES], dim[FE_MENU_LINES];
    int n = menu_lines(s, o, package_name, lines, heading, dim);
    float width = 0, size = 10 * k, spacing = 1 * k;
    for (int i = 0; i < n; i++) {
        width = fmaxf(width, MeasureTextEx(font, lines[i], size, spacing).x);
    }
    float row = 14 * k, pad = 8 * k;
    DrawRectangleRounded((Rectangle){x, y, width + 2 * pad, (float)n * row + 2 * pad}, 0.12f, 12, shade(0, 0, 0, 0.55f));
    for (int i = 0; i < n; i++) {
        Color c = heading[i] ? shade(1, 1, 1, 0.55f) : dim[i] ? shade(1, 1, 1, 0.35f) : shade(1, 1, 1, 0.9f);
        DrawTextEx(font, lines[i], (Vector2){x + pad, y + pad + (float)i * row}, size, spacing, c);
    }
}

void fe_caption_update(fe_caption *c, const sc_session *s, bool on) {
    // A new game, or the caption turned on or off, reads the element afresh, as a screen reader starting would.
    if (c->game != s->serial || c->on != on) {
        sc_access_init(&c->access);
        c->announcement[0] = 0;
        c->game = s->serial;
        c->on = on;
    }
    char said[96];
    sc_access_refresh(&c->access, &s->snapshot, on, said, sizeof said);
    if (s->snapshot.ride.cannon_quiet) {
        c->announcement[0] = 0;
    } else if (said[0]) {
        snprintf(c->announcement, sizeof c->announcement, "%s", said);
        c->announced_tick = s->snapshot.tick;
    }
}

typedef enum text_mode { MEASURE_TEXT, DRAW_LEFT, DRAW_CENTRED } text_mode;

/// Draws one line, centred in the width when `centre`.
static void line_at(const char *line, float x, float y, float width, float size, float spacing, bool centre, Color colour) {
    Font font = GetFontDefault();
    float w = MeasureTextEx(font, line, size, spacing).x;
    // Align the recovery labels to whole pixels on both the software and GL renderers.
    Vector2 pos = centre ? (Vector2){roundf(x + (width - w) / 2), roundf(y)} : (Vector2){x, y};
    DrawTextEx(font, line, pos, size, spacing, colour);
}

/// Draws text wrapped to a width from a baseline at y; returns the height used.
static float wrapped(const char *text, float x, float y, float width, float size, float spacing, Color colour, text_mode mode) {
    Font font = GetFontDefault();
    char line[640] = "", word[128];
    float line_y = y;
    const char *at = text;
    while (*at) {
        size_t len = strcspn(at, " ");
        snprintf(word, sizeof word, "%.*s", (int)(len < sizeof word - 1 ? len : sizeof word - 1), at);
        char trial[640 + 130];
        snprintf(trial, sizeof trial, "%s%s%s", line, line[0] ? " " : "", word);
        if (line[0] && MeasureTextEx(font, trial, size, spacing).x > width) {
            if (mode != MEASURE_TEXT) {
                line_at(line, x, line_y, width, size, spacing, mode == DRAW_CENTRED, colour);
            }
            line_y += size * 1.3f;
            snprintf(line, sizeof line, "%s", word);
        } else {
            snprintf(line, sizeof line, "%.639s", trial);
        }
        at += len;
        while (*at == ' ') {
            at++;
        }
    }
    if (line[0]) {
        if (mode != MEASURE_TEXT) {
            line_at(line, x, line_y, width, size, spacing, mode == DRAW_CENTRED, colour);
        }
        line_y += size * 1.3f;
    }
    return line_y - y;
}

void fe_billboard_caption(const sc_session *s, const sc_frontend_options *o) {
    static const struct {
        const char *text;
        float size, bright;
    } lines[] = {{"Release to open", 20, 1},
                 {"Ada Lovelace teaches SQL. Counter and Countee.", 10, 0.95f},
                 {"Portraits: Margaret Carpenter, 1836. Carl Van Vechten, 1941.", 10, 0.6f}};
    enum { LINES = sizeof lines / sizeof lines[0] };
    int first = s->billboard.leads ? 0 : LINES - 1;
    float shown = (float)s->billboard.lit / SC_BILLBOARD_GLOW, k = o->pixel_scale, w = s->view_w * k, pad = 10 * k;
    if (shown <= 0) {
        return;
    }
    float inner = fminf(w - 20 * k, 400 * k) - 2 * pad, h = 2 * pad;
    for (int i = first; i < LINES; i++) {
        h += wrapped(lines[i].text, 0, 0, inner, lines[i].size * k, lines[i].size / 10 * k, BLANK, MEASURE_TEXT);
    }
    float x = (w - inner) / 2, y = s->view_h * k - h - 10 * k;
    DrawRectangleRounded((Rectangle){x - pad, y, inner + 2 * pad, h}, 0.12f, 12, shade(0, 0, 0, 0.7f * shown));
    y += pad;
    for (int i = first; i < LINES; i++) {
        y += wrapped(lines[i].text, x, y, inner, lines[i].size * k, lines[i].size / 10 * k, shade(1, 1, 1, lines[i].bright * shown), DRAW_CENTRED);
    }
}

void fe_caption_draw(const fe_caption *c, const sc_session *s, const sc_frontend_options *o) {
    float k = o->pixel_scale, w = s->view_w * k, pad = 8 * k, size = 10 * k, spacing = 1 * k;
    // The actions VoiceOver offers, with the keys that run them here.
    static const char *const keys[SC_ACTIONS] = {"F", "W", "[", "]"};
    char actions[SC_ACTIONS + 1][96];
    int shown = 0;
    for (int i = 0; i < c->access.action_count; i++) {
        int a = c->access.actions[i];
        snprintf(actions[shown++], sizeof actions[0], "%s  %s", keys[a], sc_access_action_names[a]);
    }
    if (s->billboard.leads && !s->snapshot.ride.interlude.has_on) {
        // The app has no billboard.
        snprintf(actions[shown++], sizeof actions[0], "B  Carry a bubble onto the billboard and open the desks");
    }
    bool announcing = c->announcement[0] && s->snapshot.tick - c->announced_tick < 120;
    float inner = w - 2 * pad - 20 * k;
    float h = wrapped(c->access.label, 0, 0, inner, size, spacing, BLANK, MEASURE_TEXT) + (announcing ? wrapped(c->announcement, 0, 0, inner, size, spacing, BLANK, MEASURE_TEXT) : 0);
    for (int i = 0; i < shown; i++) {
        h += wrapped(actions[i], 0, 0, inner, size, spacing, BLANK, MEASURE_TEXT);
    }
    float x = 10 * k, y = s->view_h * k - h - 2 * pad - 10 * k;
    DrawRectangleRounded((Rectangle){x, y, w - 20 * k, h + 2 * pad}, 0.12f, 12, shade(0, 0, 0, 0.7f));
    float at = y + pad;
    if (announcing) {
        at += wrapped(c->announcement, x + pad, at, inner, size, spacing, shade(1, 0.85f, 0.2f, 1), DRAW_LEFT);
    }
    at += wrapped(c->access.label, x + pad, at, inner, size, spacing, shade(1, 1, 1, 0.95f), DRAW_LEFT);
    for (int i = 0; i < shown; i++) {
        at += wrapped(actions[i], x + pad, at, inner, size, spacing, shade(0.7f, 0.85f, 1, 0.9f), DRAW_LEFT);
    }
}

// MARK: The recovery screen

/// Only the summary belongs on screen. The player reports each package rejection to the console.
typedef struct recovery_layout {
    float title_y, body_y, diagnostics_y;
    Rectangle button;
} recovery_layout;

#define RECOVERY_TITLE "Error starting Stadium"
#define RECOVERY_BODY "Error loading appearance packages"
#define RECOVERY_DIAGNOSTICS "diagnostics"
#define RECOVERY_BUTTON "Retry"

static recovery_layout layout_recovery(const sc_frontend_options *o) {
    float k = o->pixel_scale, w = (float)GetScreenWidth(), h = (float)GetScreenHeight(), pad = 24 * k, gap = 16 * k, inner = w - 2 * pad;
    float title = wrapped(RECOVERY_TITLE, 0, 0, inner, 20 * k, 2 * k, WHITE, MEASURE_TEXT);
    float body = wrapped(RECOVERY_BODY, 0, 0, inner, 12 * k, 1 * k, WHITE, MEASURE_TEXT);
    float diagnostics = wrapped(RECOVERY_DIAGNOSTICS, 0, 0, inner, 10 * k, 1 * k, WHITE, MEASURE_TEXT);
    float button_h = 34 * k, total = title + gap + body + gap + diagnostics + gap + button_h;
    recovery_layout l;
    l.title_y = fmaxf(pad, (h - total) / 2);
    l.body_y = l.title_y + title + gap;
    l.diagnostics_y = l.body_y + body + gap;
    float button_w = MeasureTextEx(GetFontDefault(), RECOVERY_BUTTON, 12 * k, 1 * k).x + 32 * k;
    l.button = (Rectangle){(w - button_w) / 2, l.diagnostics_y + diagnostics + gap, button_w, button_h};
    return l;
}

void sc_frontend_draw_recovery(const sc_appearance_staging *staging, const sc_frontend_options *o) {
    (void)staging;
    float k = o->pixel_scale, w = (float)GetScreenWidth(), pad = 24 * k, inner = w - 2 * pad;
    // StadiumSplash.blue, the launch screen's #0072CE, under it all.
    ClearBackground((Color){0, 114, 206, 255});
    recovery_layout l = layout_recovery(o);
    wrapped(RECOVERY_TITLE, pad, l.title_y, inner, 20 * k, 2 * k, WHITE, DRAW_CENTRED);
    wrapped(RECOVERY_BODY, pad, l.body_y, inner, 12 * k, 1 * k, WHITE, DRAW_CENTRED);
    wrapped(RECOVERY_DIAGNOSTICS, pad, l.diagnostics_y, inner, 10 * k, 1 * k, WHITE, DRAW_CENTRED);
    // The prominent button: filled, its title in the background's blue.
    DrawRectangleRounded(l.button, 0.5f, 16, WHITE);
    float text_h = MeasureTextEx(GetFontDefault(), RECOVERY_BUTTON, 12 * k, 1 * k).y;
    line_at(RECOVERY_BUTTON, l.button.x, l.button.y + (l.button.height - text_h) / 2, l.button.width, 12 * k, 1 * k, true,
            (Color){0, 114, 206, 255});
}

bool sc_frontend_recovery_try_again_at(const sc_appearance_staging *staging, const sc_frontend_options *o, float x, float y) {
    (void)staging;
    float k = o->pixel_scale;
    recovery_layout l = layout_recovery(o);
    return CheckCollisionPointRec((Vector2){x * k, y * k}, l.button);
}

// The rulebook scrolls behind a fixed toolbar. The normal handset pass adds Done and both hands on top.
static void rule_text(Image *im, const char *line, int x, int y, int size, Color ink) {
    if (y + size > 0 && y < im->height) {
        ImageDrawTextEx(im, GetFontDefault(), line, (Vector2){(float)x, (float)y}, (float)size, 1, ink);
    }
}

Image fe_rule_screen(const sc_session *s, const sc_phone_overlay *o) {
    sc_rule_page page = sc_rule_page_make(s);
    const Color navy = {12, 35, 56, 255}, gold = {255, 204, 64, 255}, teal = {0, 99, 98, 255};
    const Color paper = {255, 251, 238, 255}, muted = {210, 218, 210, 255};
    int w = SC_RULE_WIDTH;
    double k = w / o->screen.w;
    int h = (int)round(o->screen.h * k), bar = (int)round(SC_PHONE_BAR * k);
    if (h <= bar || !page.reference) {
        return (Image){0};
    }
    Image im = GenImageColor(w, h, paper);
    int y = bar - (int)round(s->reader.scroll * k);
    rule_text(&im, page.title, 18, y + 15, 24, navy);
    rule_text(&im, page.reference, 18, y + 48, 18, teal);
    for (int i = 0; i < SC_RULE_SECTIONS; i++) {
        int top = y + page.top[i];
        if (top >= h) {
            break;
        }
        if (top >= 4) {
            ImageDrawRectangle(&im, 18, top - 4, w - 42, 2, muted);
        }
        rule_text(&im, page.heading[i], 18, top + 7, 16, teal);
        int row = top + 32;
        for (const char *p = page.text[i]; *p;) {
            char line[80];
            size_t n = strcspn(p, "\n");
            snprintf(line, sizeof line, "%.*s", (int)n, p);
            rule_text(&im, line, 18, row, 20, navy);
            row += SC_RULE_LINE;
            p += n + (p[n] == '\n');
        }
    }
    // Scroll position remains visible while the animated finger is at rest.
    int track = h - bar - 32;
    double limit = sc_rule_scroll_limit(s);
    if (limit > 0 && track > 0) {
        int thumb = track * (h - bar) / page.height;
        int at = bar + 12 + (int)round((track - thumb) * s->reader.scroll / limit);
        ImageDrawRectangle(&im, w - 11, bar + 12, 4, track, muted);
        ImageDrawRectangle(&im, w - 11, at, 4, thumb, teal);
    }
    ImageDrawRectangle(&im, 0, 0, w, bar, navy);
    ImageDrawRectangle(&im, 0, bar - 3, w, 3, gold);
    int cy = bar / 2 - 1;
    for (int j = -8; j <= 8; j++) {
        int r = 8 - abs(j);
        ImageDrawRectangle(&im, 25 - r, cy + j, r * 2 + 1, 1, gold);
    }
    rule_text(&im, "RULEBOOK", 44, cy - 10, 20, paper);
    // Keep the screen's rounded corners clear of the bezel.
    int radius = (int)round(SC_PHONE_SCREEN_CORNER * k);
    Color *px = im.data;
    for (int j = 0; j < radius; j++) {
        for (int i = 0; i < radius; i++) {
            if ((i - radius) * (i - radius) + (j - radius) * (j - radius) > radius * radius) {
                px[j * w + i] = px[j * w + w - i - 1] = BLANK;
                px[(h - 1 - j) * w + i] = px[(h - 1 - j) * w + w - i - 1] = BLANK;
            }
        }
    }
    return im;
}
