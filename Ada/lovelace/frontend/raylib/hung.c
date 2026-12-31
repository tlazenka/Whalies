/*
 * A picture on a desktop, and the sources that go with it: see desk_picture.
 *
 * The picture has a window of its own, behind the others, with who made it on the line below. A source is a book on the shelf, or the number
 * of a magazine, that names them. Its icon comes to the desktop when a search for the name has found it. The log has that, so it is there on
 * every other day as well. Before them is the one book that has its icon from the beginning, if there is one.
 */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raylib.h"
#include "stage.h"

#define CAPTION 21.0f                              /* the line below the picture */

/* The picture as it is in the file, and once more in as many pixels as it has just now. It is large, so it is only read when it is shown. */
static struct {
    const desk_picture *of;
    Image all;
    Texture2D shown;
} hung;

void hung_close(void)
{
    if (hung.all.data) UnloadImage(hung.all);
    if (hung.shown.id) UnloadTexture(hung.shown);
    memset(&hung, 0, sizeof hung);
}

static const desk_picture *its_picture(const play *p) { return p->user == USER_OTHER ? p->other->picture : NULL; }
bool has_hung(const play *p) { return p->now.windows && its_picture(p); }

/* ---- the picture ---- */

/* Every pixel has what is under it in the large one, on average. */
static Image made_smaller(const Image *from, int wide, int high)
{
    const size_t across = (size_t)wide * 3;
    const float dx = (float)from->width / (float)wide, dy = (float)from->height / (float)high;
    Image to = {malloc(across * (size_t)high), wide, high, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8};
    float *row = malloc(across * 2 * sizeof *row), *sum = row + across;
    int have = -1;                                 /* the row of the large one that is in `row`, as wide as the small one */
    if (!to.data || !row) abort();
    for (int y = 0; y < high; y++) {
        const float top = dy * (float)y, bottom = fminf(dy * (float)(y + 1), (float)from->height);
        memset(sum, 0, across * sizeof *sum);
        for (int k = (int)top; k < from->height && (float)k < bottom; k++) {
            const float much = (fminf(bottom, (float)k + 1) - fmaxf(top, (float)k)) / (bottom - top);
            const unsigned char *in = (const unsigned char *)from->data + (size_t)k * (size_t)from->width * 3;
            for (int x = 0; x < wide && k != have; x++) {
                const float left = dx * (float)x, right = fminf(dx * (float)(x + 1), (float)from->width);
                float c[3] = {0};
                for (int i = (int)left; i < from->width && (float)i < right; i++)
                    for (int j = 0; j < 3; j++) c[j] += (fminf(right, (float)i + 1) - fmaxf(left, (float)i)) * (float)in[i * 3 + j];
                for (int j = 0; j < 3; j++) row[x * 3 + j] = c[j] / (right - left);
            }
            have = k;
            for (size_t i = 0; i < across; i++) sum[i] += much * row[i];
        }
        for (size_t i = 0; i < across; i++) ((unsigned char *)to.data)[(size_t)y * across + i] = (unsigned char)(fminf(sum[i], 255) + 0.5f);
    }
    free(row);
    return to;
}

static Texture2D in_pixels(const desk_picture *it, int wide, int high)
{
    if (hung.of != it) {
        hung_close();
        hung.of = it;
        hung.all = LoadImageFromMemory(".jpg", it->jpeg, it->size);
        if (hung.all.data) {
            ImageCrop(&hung.all, it->part);
            ImageFormat(&hung.all, PIXELFORMAT_UNCOMPRESSED_R8G8B8);
        }
    }
    if (hung.all.data && (!hung.shown.id || hung.shown.width != wide || hung.shown.height != high)) {
        Image image = made_smaller(&hung.all, wide, high);
        if (hung.shown.id) UnloadTexture(hung.shown);
        hung.shown = LoadTextureFromImage(image);
        SetTextureFilter(hung.shown, TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(hung.shown, TEXTURE_WRAP_CLAMP);
        UnloadImage(image);
    }
    return hung.shown;
}

/* As high as a page can be. With tabs there is a slip at the bottom, which would cover who has made it. */
float hung_height(const play *p) { return p->h - desk_strip(p) - 28 - (p->now.tabs ? 24 : 0); }

/* The window that has all of it, and is no larger than that. It is at the place of `r`. */
Rectangle hung_window(const play *p, Rectangle r)
{
    const Rectangle part = its_picture(p)->part;
    const float shape = part.width / part.height, sides = window_sides(p), around = window_head(p) + 1.5f + CAPTION;
    r.width = floorf(fminf(r.width, (r.height - around) * shape + sides));
    r.height = roundf((r.width - sides) / shape + around);
    return r;
}

/* At the right, and a little lower than what is beside it. A wide picture leaves room there for the commands of the Engine, as far as its own
 * title has room then. It is the same place with the first statement and without it. */
Rectangle hung_place(const play *p, Rectangle room)
{
    const float wide = fminf(room.width * 0.62f, fmaxf(room.width - 274, window_least(p, its_picture(p)->title)));
    Rectangle at = hung_window(p, (Rectangle){room.x, room.y + ASKEW + 2, wide, hung_height(p)});
    at.x += room.width + ASKEW - at.width;
    return at;
}

/* It is always shown whole. */
void draw_hung(play *p, Rectangle r)
{
    const desk_picture *it = its_picture(p);
    const dress *d = &p->now;
    const window w = window_open(p, WINDOW_HUNG, r);
    const Rectangle in = {w.in.x, w.in.y, w.in.width, w.in.height - CAPTION};
    const float size = fminf(in.width / it->part.width, in.height / it->part.height);
    const int wide = (int)lroundf(it->part.width * size * p->zoom), high = (int)lroundf(it->part.height * size * p->zoom);
    char by[120];
    window_title(p, &w, it->title);
    snprintf(by, sizeof by, "%s, %s", it->by, it->when);
    draw_name(FACE_LABEL, 12.5f, by, in.x + 9, in.y + in.height + (CAPTION + type_cap(FACE_LABEL, 12.5f)) / 2, in.width - 18, d->ink, d->ink);
    if (w.tabs) box(in.x, in.y, in.width, in.height, mixed(d->paper, d->ink, 0.153f));
    if (!p->draw || wide < 1 || high < 1) return;
    {
        /* Its pixels are those of the screen, unless that has more of them than the file. */
        const Texture2D t = in_pixels(it, wide < (int)it->part.width ? wide : (int)it->part.width, high < (int)it->part.height ? high : (int)it->part.height);
        const float x = roundf((in.x + in.width / 2) * p->zoom - (float)wide / 2), y = roundf((in.y + in.height / 2) * p->zoom - (float)high / 2);
        if (t.id) paint_picture(t, (Rectangle){0, 0, (float)t.width, (float)t.height}, (Rectangle){x / p->zoom, y / p->zoom, (float)wide / p->zoom, (float)high / p->zoom}, WHITE);
    }
}

/* ---- the sources ---- */

static const char *text_in(sqlite3_stmt *st, int column) { return sqlite3_column_type(st, column) == SQLITE_NULL ? "" : (const char *)sqlite3_column_text(st, column); }

/* Those that have been found come one after the other, so no icon changes its place when there is another one. */
static void put_before(play *p, int which, int to)
{
    const source it = p->sources[which];
    memmove(&p->sources[to + 1], &p->sources[to], (size_t)(which - to) * sizeof it);
    p->sources[to] = it;
}

/* The book, the text and the line of a row, for one more icon. sheet is what stands on that, if it isn't the title as it is. */
static source *add_source(play *p, sqlite3_stmt *st, const char *sheet)
{
    source *s = &p->sources[p->sources_n++];
    snprintf(s->book, sizeof s->book, "%s", text_in(st, 0));
    snprintf(s->sheet, sizeof s->sheet, "%s", sheet ? sheet : s->book);
    snprintf(s->who, sizeof s->who, "%s", text_in(st, 1));
    snprintf(s->title, sizeof s->title, "%s", text_in(st, 2));
    s->line = sqlite3_column_int(st, 3);
    snprintf(s->text, sizeof s->text, "%s", text_in(st, 4));
    return s;
}

/* Whoever sits down here has the book, and the sources that somebody has found before. */
void sources_open(play *p)
{
    static const char begins[] = "SELECT shelf.book, line.who, line.title, line.n, line.text, book.year FROM shelf "
                                 "JOIN line ON line.who = shelf.who AND line.title = shelf.title JOIN book ON book.title = shelf.book "
                                 "WHERE shelf.book = replace(?1, char(173), '') ORDER BY line.id LIMIT 1";
    /* The first line of each book that has the name: with min() the other columns are of that row. */
    static const char named[] = "SELECT shelf.book, line.who, line.title, line.n, line.text, book.year, "
                                "(SELECT min(id) FROM analytics WHERE game = ?2 AND event = 'source_found' AND json_extract(properties, '$.book') = shelf.book) AS found, "
                                "min(line.id) AS first "
                                "FROM word JOIN line ON line.id = word.rowid JOIN shelf ON shelf.who = line.who AND shelf.title = line.title JOIN book ON book.title = shelf.book "
                                "WHERE word MATCH ?1 AND shelf.book IS NOT replace(?3, char(173), '') GROUP BY shelf.book ORDER BY found IS NULL, found, first";
    const desk_picture *it = its_picture(p);
    const char *book = p->user == USER_OTHER ? p->other->book : NULL;
    sqlite3_stmt *st = NULL;
    p->sources_n = 0;
    p->news[0] = 0;
    if (book && sqlite3_prepare_v2(p->a.db, begins, -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, book, -1, SQLITE_STATIC);
        if (sqlite3_step(st) == SQLITE_ROW) {
            source *s = add_source(p, st, book);
            snprintf(s->says, sizeof s->says, LOCAL(ICON_BOOK_SAYS), s->who, sqlite3_column_int(st, 5));
            s->there = true;
        }
        sqlite3_finalize(st);
    }
    if (!it || sqlite3_prepare_v2(p->a.db, named, -1, &st, NULL) != SQLITE_OK) return;
    sqlite3_bind_text(st, 1, it->name, -1, SQLITE_STATIC);
    sqlite3_bind_text(st, 2, p->a.teacher->game, -1, SQLITE_STATIC);
    sqlite3_bind_text(st, 3, book, -1, SQLITE_STATIC);
    while (p->sources_n < SOURCES && sqlite3_step(st) == SQLITE_ROW) {
        source *s = add_source(p, st, NULL);
        snprintf(s->says, sizeof s->says, LOCAL(ICON_SOURCE_SAYS), sqlite3_column_int(st, 5), it->by);
        s->there = sqlite3_column_int(st, 6);
    }
    sqlite3_finalize(st);
}

static bool mentions(const char *text, const char *name)
{
    for (; *text; text++) {
        size_t i = 0;
        while (name[i] && tolower((unsigned char)text[i]) == tolower((unsigned char)name[i])) i++;
        if (!name[i]) return true;
    }
    return false;
}

static bool has(const table *t, const source *s)
{
    for (int k = 0; k < t->rows * t->columns; k++) {
        const char *is = table_at(t, k / t->columns, k % t->columns)->text;
        if (is && (!strcmp(is, s->book) || !strcmp(is, s->title) || !strcmp(is, s->text))) return true;
    }
    return false;
}

/* What somebody has asked, and what came of it. It has found a source if it asks for the name, and has a row with the book, the text or the line. */
void sources_look(play *p, const char *asked, const table *t)
{
    const desk_picture *it = its_picture(p);
    char found[sizeof p->news] = "";
    int there = 0;
    if (!it || !mentions(asked, it->name)) return;
    while (there < p->sources_n && p->sources[there].there) there++;
    for (int i = there; i < p->sources_n; i++) {
        source *s = &p->sources[i];
        if (!has(t, s)) continue;
        s->there = true;
        ada_found_source(&p->a, s->book, s->title, it->by);
        snprintf(found + strlen(found), sizeof found - strlen(found), "%s%s", found[0] ? ", " : "", s->book);
        put_before(p, i, there++);
    }
    if (found[0]) snprintf(p->news, sizeof p->news, LOCAL(SAYS_SOURCE_FOUND), found);
}

/* Its page is open at the line with the name. */
bool source_open(const play *p, const source *s) { return p->a.screen == SCREEN_SHELF && p->a.reader.row >= 0 && !strcmp(p->a.reader.page.title, s->title); }
void source_go(play *p, const source *s) { ada_open_source(&p->a, s->book, s->who, s->title, s->line); }
