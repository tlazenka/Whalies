/*
 * The keys on the screen, for SQL: letters, what SQL has of signs, and above them the words that may come next, so that
 * most of a statement is a tap for each of its words. The texts of the Builder have other signs, and so have scripts. Every finger is a finger
 * of its own here: the next letter can go down before the last is up. Whoever has real keys as well can use both at once:
 * with Shift down on the one, a letter of the other is a capital.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "raylib.h"
#include "stage.h"

enum { ROWS = 4, ACROSS = 10 };

typedef enum { KEY_TYPES, KEY_SHIFTS, KEY_DELETES, KEY_SIGNS, KEY_SPACE_BAR, KEY_RUNS, KEY_LEFTWARD, KEY_RIGHTWARD, KEY_NEW_LINE } key_does;
typedef struct {
    const char *text;
    float wide;                                    /* in tenths of the keyboard */
    key_does does;
} cap;

static const cap letters[ROWS][ACROSS + 1] = {
    {{"q", 1, KEY_TYPES}, {"w", 1, KEY_TYPES}, {"e", 1, KEY_TYPES}, {"r", 1, KEY_TYPES}, {"t", 1, KEY_TYPES}, {"y", 1, KEY_TYPES}, {"u", 1, KEY_TYPES}, {"i", 1, KEY_TYPES}, {"o", 1, KEY_TYPES}, {"p", 1, KEY_TYPES}},
    {{"a", 1, KEY_TYPES}, {"s", 1, KEY_TYPES}, {"d", 1, KEY_TYPES}, {"f", 1, KEY_TYPES}, {"g", 1, KEY_TYPES}, {"h", 1, KEY_TYPES}, {"j", 1, KEY_TYPES}, {"k", 1, KEY_TYPES}, {"l", 1, KEY_TYPES}, {"'", 1, KEY_TYPES}},
    {{"shift", 1.5f, KEY_SHIFTS}, {"z", 1, KEY_TYPES}, {"x", 1, KEY_TYPES}, {"c", 1, KEY_TYPES}, {"v", 1, KEY_TYPES}, {"b", 1, KEY_TYPES}, {"n", 1, KEY_TYPES}, {"m", 1, KEY_TYPES}, {"delete", 1.5f, KEY_DELETES}},
    {{"1 *", 1.4f, KEY_SIGNS}, {",", 1, KEY_TYPES}, {"_", 1, KEY_TYPES}, {"space", 2.6f, KEY_SPACE_BAR}, {"(", 1, KEY_TYPES}, {")", 1, KEY_TYPES}, {"Run", 2, KEY_RUNS}}};

static const cap signs[ROWS][ACROSS + 1] = {
    {{"1", 1, KEY_TYPES}, {"2", 1, KEY_TYPES}, {"3", 1, KEY_TYPES}, {"4", 1, KEY_TYPES}, {"5", 1, KEY_TYPES}, {"6", 1, KEY_TYPES}, {"7", 1, KEY_TYPES}, {"8", 1, KEY_TYPES}, {"9", 1, KEY_TYPES}, {"0", 1, KEY_TYPES}},
    {{"*", 1, KEY_TYPES}, {"=", 1, KEY_TYPES}, {"<", 1, KEY_TYPES}, {">", 1, KEY_TYPES}, {"'", 1, KEY_TYPES}, {"\"", 1, KEY_TYPES}, {".", 1, KEY_TYPES}, {"$", 1, KEY_TYPES}, {"%", 1, KEY_TYPES}, {"#", 1, KEY_TYPES}},
    {{"left", 1.25f, KEY_LEFTWARD}, {"right", 1.25f, KEY_RIGHTWARD}, {"+", 1, KEY_TYPES}, {"-", 1, KEY_TYPES}, {"/", 1, KEY_TYPES}, {"|", 1, KEY_TYPES}, {"!", 1, KEY_TYPES}, {";", 1, KEY_TYPES}, {"delete", 1.5f, KEY_DELETES}},
    {{"abc", 1.4f, KEY_SIGNS}, {",", 1, KEY_TYPES}, {"_", 1, KEY_TYPES}, {"space", 2.6f, KEY_SPACE_BAR}, {"(", 1, KEY_TYPES}, {")", 1, KEY_TYPES}, {"Run", 2, KEY_RUNS}}};

/* What is different where it isn't SQL: the row with the bar, and the signs that are next to the digits */
static const cap plain_letters[ACROSS + 1] = {
    {"1 ?", 1.4f, KEY_SIGNS}, {",", 1, KEY_TYPES}, {".", 1, KEY_TYPES}, {"space", 2.6f, KEY_SPACE_BAR}, {"{", 1, KEY_TYPES}, {"}", 1, KEY_TYPES}, {"Done", 2, KEY_RUNS}};
static const cap plain_signs[ROWS][ACROSS + 1] = {
    {{NULL, 0, KEY_TYPES}},
    {{"?", 1, KEY_TYPES}, {"!", 1, KEY_TYPES}, {":", 1, KEY_TYPES}, {";", 1, KEY_TYPES}, {"'", 1, KEY_TYPES}, {"\"", 1, KEY_TYPES}, {"(", 1, KEY_TYPES}, {")", 1, KEY_TYPES}, {"%", 1, KEY_TYPES}, {"#", 1, KEY_TYPES}},
    {{"left", 1.25f, KEY_LEFTWARD}, {"right", 1.25f, KEY_RIGHTWARD}, {"+", 1, KEY_TYPES}, {"-", 1, KEY_TYPES}, {"/", 1, KEY_TYPES}, {"|", 1, KEY_TYPES}, {"&", 1, KEY_TYPES}, {"=", 1, KEY_TYPES}, {"delete", 1.5f, KEY_DELETES}},
    {{"abc", 1.4f, KEY_SIGNS}, {",", 1, KEY_TYPES}, {".", 1, KEY_TYPES}, {"space", 2.6f, KEY_SPACE_BAR}, {"{", 1, KEY_TYPES}, {"}", 1, KEY_TYPES}, {"Done", 2, KEY_RUNS}}};

/* And where it is a script, which has lines */
static const cap script_letters[ACROSS + 1] = {
    {"1 :", 1.4f, KEY_SIGNS}, {";", 1, KEY_TYPES}, {"(", 1, KEY_TYPES}, {"space", 2.4f, KEY_SPACE_BAR}, {")", 1, KEY_TYPES}, {"enter", 1.2f, KEY_NEW_LINE}, {"Run", 2, KEY_RUNS}};
static const cap script_signs[ROWS][ACROSS + 1] = {
    {{NULL, 0, KEY_TYPES}},
    {{":", 1, KEY_TYPES}, {"=", 1, KEY_TYPES}, {"<", 1, KEY_TYPES}, {">", 1, KEY_TYPES}, {"'", 1, KEY_TYPES}, {",", 1, KEY_TYPES}, {".", 1, KEY_TYPES}, {"+", 1, KEY_TYPES}, {"-", 1, KEY_TYPES}, {"*", 1, KEY_TYPES}},
    {{"left", 1.25f, KEY_LEFTWARD}, {"right", 1.25f, KEY_RIGHTWARD}, {"[", 1, KEY_TYPES}, {"]", 1, KEY_TYPES}, {"{", 1, KEY_TYPES}, {"}", 1, KEY_TYPES}, {"_", 1, KEY_TYPES}, {"$", 1, KEY_TYPES}, {"delete", 1.5f, KEY_DELETES}},
    {{"abc", 1.4f, KEY_SIGNS}, {";", 1, KEY_TYPES}, {"(", 1, KEY_TYPES}, {"space", 2.4f, KEY_SPACE_BAR}, {")", 1, KEY_TYPES}, {"enter", 1.2f, KEY_NEW_LINE}, {"Run", 2, KEY_RUNS}}};

static const cap *row_of(const play *p, int row)
{
    if (p->a.screen == SCREEN_SCRIPT && p->signs && row) return script_signs[row];
    if (p->a.screen == SCREEN_SCRIPT && !p->signs && row == ROWS - 1) return script_letters;
    const attribute *t = p->a.writing ? builder_attribute(&p->a.builder) : NULL;
    const bool plain = t && strcmp(t->format, "sql") != 0;
    if (plain && p->signs && row) return plain_signs[row];
    if (plain && !p->signs && row == ROWS - 1) return plain_letters;
    return p->signs ? signs[row] : letters[row];
}

static float row_height(const play *p) { return p->upright ? (p->h < 620 ? 39 : 48) : 40; }
static float chips_height(void) { return 40; }

float keys_height(const play *p) { return chips_height() + row_height(p) * ROWS + (p->upright ? 6 : 8); }

bool keys_wanted(const play *p)
{
    const ada *a = &p->a;
    return p->keys_open && !a->choosing && !p->decides && p->whole < 0 && !help_covers(p) && ada_editor((ada *)a);
}

/* The rectangle of a key; false if there is none of that number */
static bool key_at(const play *p, int row, int which, const cap **c, Rectangle *r)
{
    const cap *keys = row_of(p, row);
    const float width = fminf(p->w - 6, 680), unit = width / 10;
    float x = (p->w - width) / 2;
    if (which > ACROSS || !keys[which].text) return false;
    for (int i = 0; i < which; i++) x += keys[i].wide * unit;
    *c = &keys[which];
    *r = (Rectangle){x, p->keys_top + chips_height() + row_height(p) * (float)row, keys[which].wide * unit, row_height(p)};
    return true;
}

static bool capital(const play *p) { return p->shifted || p->in->shift; }

/* For so many seconds one that is pressed on the real ones is seen to be down here. */
#define LIT 0.13f
static void light(play *p, key_does does, char letter)
{
    for (int row = 0; row < ROWS; row++) {
        const cap *keys = row_of(p, row);
        for (int which = 0; which <= ACROSS && keys[which].text; which++)
            if (keys[which].does == does && (does != KEY_TYPES || keys[which].text[0] == letter)) p->lit[row * 16 + which] = LIT;
    }
}

void keys_follow(play *p)
{
    const input *in = p->in;
    for (int k = 0; k < KEYS; k++) p->lit[k] = fmaxf(0, p->lit[k] - p->dt);
    for (const char *s = in->letters; *s; s++) light(p, *s == ' ' ? KEY_SPACE_BAR : KEY_TYPES, *s >= 'A' && *s <= 'Z' ? (char)(*s - 'A' + 'a') : *s);
    for (int i = 0; i < in->pressed; i++) {
        const int k = in->keys[i];
        if (k == KEY_BACKSPACE) light(p, KEY_DELETES, 0);
        else if (k == KEY_ENTER || k == KEY_KP_ENTER) light(p, p->a.screen == SCREEN_SCRIPT ? KEY_NEW_LINE : KEY_RUNS, 0);
        else if (k == KEY_LEFT) light(p, KEY_LEFTWARD, 0);
        else if (k == KEY_RIGHT) light(p, KEY_RIGHTWARD, 0);
    }
}

static void press(play *p, const cap *c, bool again)
{
    ada *a = &p->a;
    editor *e = ada_editor(a);
    if (!e) return;
    switch (c->does) {
    case KEY_TYPES: {
        char s[8];
        snprintf(s, sizeof s, "%s", c->text);
        if (capital(p) && s[0] >= 'a' && s[0] <= 'z') s[0] = (char)(s[0] - 'a' + 'A');
        editor_type(e, s);
        snprintf(p->key_shown, sizeof p->key_shown, "%s", s);
        if (!again) p->shifted = false;
        break;
    }
    case KEY_SPACE_BAR: editor_type(e, " "); break;
    case KEY_DELETES: editor_back(e, false); break;
    case KEY_LEFTWARD: editor_step(e, -1, false, false); break;
    case KEY_RIGHTWARD: editor_step(e, 1, false, false); break;
    case KEY_NEW_LINE: editor_new_line(e); break;
    case KEY_SHIFTS:
        if (!again) p->shifted = !p->shifted;
        break;
    case KEY_SIGNS:
        if (!again) p->signs = !p->signs;
        break;
    case KEY_RUNS:
        if (again) return;
        if (a->writing) written(p, true);
        else if (a->screen == SCREEN_SHELF) look_for(p);
        else if (a->screen == SCREEN_ROOM) room_writes(p);
        else if (a->screen == SCREEN_SCRIPT) script_run(p);
        else run(p);
        return;
    }
    p->heard_key = true;
    ada_edited(a);
    scroll_top(p, SCROLL_CHIPS);
}

void keys_touch(play *p)
{
    const input *in = p->in;
    /* The fingers that have been lifted */
    for (int k = 0; k < CONTACTS; k++) {
        bool there = false;
        for (int i = 0; i < in->down; i++) there = there || (p->thumbs[k].on && in->contacts[i].id == p->thumbs[k].id);
        if (!there) p->thumbs[k].on = false;
    }
    if (p->keys_up < 0.95f || !keys_wanted(p)) return;
    for (int i = 0; i < in->down; i++) {
        const float x = in->contacts[i].x / p->zoom, y = in->contacts[i].y / p->zoom;
        thumb *free_one = NULL;
        bool known = p->down && p->id == in->contacts[i].id;
        for (int k = 0; k < CONTACTS; k++) {
            if (!p->thumbs[k].on) free_one = free_one ? free_one : &p->thumbs[k];
            else known = known || p->thumbs[k].id == in->contacts[i].id;
        }
        if (known || !free_one || y < p->keys_top + chips_height()) continue;
        *free_one = (thumb){in->contacts[i].id, -1, 0, true};
        p->by = in->contacts[i].id >= 0 ? BY_FINGER : BY_MOUSE;
        for (int row = 0; row < ROWS; row++)
            for (int which = 0; which <= ACROSS; which++) {
                const cap *c;
                Rectangle r;
                if (!key_at(p, row, which, &c, &r)) break;
                if (!inside(r, x, y)) continue;
                free_one->key = row * 16 + which;
                press(p, c, false);
                row = ROWS;
                break;
            }
        if (!ada_editor(&p->a)) return;            /* that was the last of it */
    }
    /* A key that is held goes on by itself. */
    for (int k = 0; k < CONTACTS; k++) {
        thumb *t = &p->thumbs[k];
        const cap *c;
        Rectangle r;
        const float before = t->held;
        if (!t->on || t->key < 0 || !key_at(p, t->key / 16, t->key % 16, &c, &r)) continue;
        t->held += p->dt;
        if (c->does == KEY_DELETES || c->does == KEY_LEFTWARD || c->does == KEY_RIGHTWARD || c->does == KEY_SPACE_BAR)
            if (t->held > 0.42f && floorf(t->held / 0.06f) != floorf(before / 0.06f)) press(p, c, true);
    }
}

static void draw_cap(const play *p, const cap *c, Rectangle r, bool down)
{
    const dress *d = &p->now;
    const bool runs = c->does == KEY_RUNS, plain = c->does == KEY_TYPES || c->does == KEY_SPACE_BAR;
    const Color ground = runs ? d->accent : plain ? d->paper : mixed(d->paper, d->backdrop, 0.28f);
    const Color ink = runs ? d->windows ? d->paper : on_accent(d) : d->ink;
    const Rectangle k = {r.x + 2, r.y + 2, r.width - 4, r.height - 5};
    const float mx = k.x + k.width / 2, my = k.y + k.height / 2;
    if (d->windows) {
        plate(k, d->ink);
        plate((Rectangle){k.x + 1, k.y + 1, k.width - 2, k.height - 2}, down ? mixed(d->paper, d->ink, 0.4f) : runs ? d->ink : plain ? d->paper : mixed(d->paper, d->ink, 0.16f));
    } else {
        if (!down) box(k.x + 1, k.y + 2, k.width, k.height, Fade(BLACK, 0.28f));
        box(k.x, k.y + (down ? 1 : 0), k.width, k.height, down ? mixed(ground, d->backdrop, 0.35f) : ground);
    }
    if (c->does == KEY_SHIFTS) {
        const Color on = capital(p) ? d->accent : ink;
        for (int i = 0; i < 8; i++) box(mx - 1 - (float)i, my - 8 + (float)i, 2 + (float)i * 2, 1.4f, on);
        box(mx - 3.5f, my, 7, 6, on);
    } else if (c->does == KEY_DELETES) {
        for (int i = 0; i < 7; i++) box(mx - 11 + (float)i, my - (float)i, 1.4f, 1 + (float)i * 2, ink);
        box(mx - 4, my - 6, 15, 13, ink);
        for (int i = 0; i < 7; i++) {
            box(mx + (float)i, my - 3 + (float)i, 1.6f, 1.6f, ground);
            box(mx + 6 - (float)i, my - 3 + (float)i, 1.6f, 1.6f, ground);
        }
    } else if (c->does == KEY_LEFTWARD || c->does == KEY_RIGHTWARD) {
        const char *arrow = c->does == KEY_LEFTWARD ? "\xe2\x86\x90" : "\xe2\x86\x92";
        type_draw(FACE_TEXT, 20, arrow, -1, mx - type_width(FACE_TEXT, 20, arrow, -1) / 2, my + 6, ink);
    } else if (c->does == KEY_NEW_LINE) {
        box(mx + 8, my - 6, 1.6f, 9, ink);
        box(mx - 8, my + 2, 17, 1.6f, ink);
        for (int i = 0; i < 5; i++) box(mx - 9 + (float)i, my + 2 - (float)i, 1.4f, 1.6f + (float)i * 2, ink);
    } else if (c->does == KEY_SPACE_BAR) box(mx - k.width * 0.28f, my + 5, k.width * 0.56f, 1.5f, d->soft);
    else {
        char s[8];
        const face f = plain ? FACE_CODE : runs ? FACE_BOLD : FACE_CODE;
        const float em = plain ? 20 : 16;
        const char *label = !runs ? c->text : p->a.screen == SCREEN_BUILDER ? LOCAL(COMMAND_DONE) : p->a.screen == SCREEN_SHELF ? LOCAL(COMMAND_SEARCH) : p->a.screen == SCREEN_ROOM ? LOCAL(COMMAND_SAVE) : ada_done((ada *)&p->a) ? LOCAL(COMMAND_NEXT) : LOCAL(COMMAND_RUN);
        snprintf(s, sizeof s, "%s", label);
        if (plain && capital(p) && s[0] >= 'a' && s[0] <= 'z') s[0] = (char)(s[0] - 'a' + 'A');
        type_draw(f, em, s, -1, mx - type_width(f, em, s, -1) / 2, my + type_cap(f, em) / 2, ink);
    }
}

void draw_keys(play *p)
{
    const dress *d = &p->now;
    int pressed_row = -1, pressed_which = -1;
    box(0, p->keys_top, p->w, p->h - p->keys_top + 1, d->windows ? mixed(d->paper, d->ink, 0.5f) : mixed(d->backdrop, BLACK, 0.34f));
    if (d->windows) box(0, p->keys_top, p->w, 1.5f, d->ink);
    if (keys_wanted(p)) {
        const float width = fminf(p->w - 6, 680);
        draw_chips(p, (Rectangle){(p->w - width) / 2, p->keys_top + 1, width, chips_height()}, d, true);
    }
    for (int row = 0; row < ROWS; row++)
        for (int which = 0; which <= ACROSS; which++) {
            const cap *c;
            Rectangle r;
            bool down = false;
            if (!key_at(p, row, which, &c, &r)) break;
            for (int k = 0; k < CONTACTS; k++) down = down || (p->thumbs[k].on && p->thumbs[k].key == row * 16 + which);
            draw_cap(p, c, r, down || p->lit[row * 16 + which] > 0);
            if (down && c->does == KEY_TYPES) {
                pressed_row = row;
                pressed_which = which;
            }
        }
    if (pressed_row >= 0) {
        /* The letter again, above the finger that is on it */
        const cap *c;
        Rectangle r, over;
        if (key_at(p, pressed_row, pressed_which, &c, &r)) {
            over = (Rectangle){r.x + r.width / 2 - 22, r.y - 50, 44, 48};
            box(over.x + 2, over.y + 3, over.width, over.height, Fade(BLACK, 0.3f));
            box(over.x, over.y, over.width, over.height, d->paper);
            if (d->windows) frame(over, 1.5f, d->ink);
            type_draw(FACE_CODE, 28, p->key_shown, -1, over.x + 22 - type_width(FACE_CODE, 28, p->key_shown, -1) / 2, over.y + 34, d->ink);
        }
    }
}
