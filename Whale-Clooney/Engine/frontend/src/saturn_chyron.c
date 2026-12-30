// Field's scoreboard type is drawn directly on the pixel grid. A four-pixel capital
// leaves enough room for the complete umpire's call in the right half of the board.
#include "saturn_board.h"

static const Color navy = {10, 33, 54, 255}, gold = {255, 204, 64, 255}, cream = {255, 250, 224, 255};

static Color pigment(sc_paint p) {
    return (Color){(unsigned char)(255 * p.r + .5), (unsigned char)(255 * p.g + .5), (unsigned char)(255 * p.b + .5), 255};
}

// Seven rows per glyph, top to bottom. M and W have a fifth column.
static const unsigned char capitals[26][7] = {
    {6, 9, 9, 15, 9, 9, 9}, {14, 9, 9, 14, 9, 9, 14}, {7, 8, 8, 8, 8, 8, 7}, {14, 9, 9, 9, 9, 9, 14},
    {15, 8, 8, 14, 8, 8, 15}, {15, 8, 8, 14, 8, 8, 8}, {7, 8, 8, 11, 9, 9, 7}, {9, 9, 9, 15, 9, 9, 9},
    {7, 2, 2, 2, 2, 2, 7}, {1, 1, 1, 1, 1, 9, 6}, {9, 9, 10, 12, 10, 9, 9}, {4, 4, 4, 4, 4, 4, 7},
    {17, 27, 21, 17, 17, 17, 17}, {9, 9, 13, 11, 9, 9, 9}, {6, 9, 9, 9, 9, 9, 6}, {14, 9, 9, 14, 8, 8, 8},
    {6, 9, 9, 9, 9, 10, 5}, {14, 9, 9, 14, 10, 9, 9}, {7, 8, 8, 6, 1, 1, 14}, {7, 2, 2, 2, 2, 2, 2},
    {9, 9, 9, 9, 9, 9, 6}, {9, 9, 9, 9, 9, 6, 6}, {17, 17, 17, 17, 21, 21, 10}, {9, 9, 9, 6, 9, 9, 9},
    {9, 9, 9, 6, 2, 2, 2}, {15, 1, 2, 2, 4, 8, 15}
};

static int lettering(Image *frame, const char *text, int x, int y, int stretch, Color ink) {
    int offset = 0;
    for (const char *p = text; *p; ++p) {
        int w = *p == ' ' ? 1 : (*p == 'I' || *p == 'T' || *p == 'L') ? 3 : (*p == 'M' || *p == 'W') ? 5 : 4;
        if (frame && *p >= 'A' && *p <= 'Z') {
            const unsigned char *rows = capitals[*p - 'A'];
            for (int j = 0; j < 7; ++j) {
                for (int i = 0; i < w; ++i) {
                    if (rows[j] & (1 << (w - 1 - i))) ImageDrawRectangle(frame, x + offset + i * stretch, y + j, stretch, 1, ink);
                }
            }
        }
        offset += (w + 1) * stretch;
    }
    return offset ? offset - stretch : 0;
}

static void centered(Image *frame, const char *text, int x, int y, int stretch, Color ink) {
    int w = lettering(NULL, text, 0, 0, stretch, ink);
    lettering(frame, text, x - w / 2, y, stretch, ink);
}

static void badge(Image *frame, const sc_board_badge *b) {
    Color face = pigment(b->primary), line = pigment(b->secondary);
    int x = 2;
    if (b->folded_tab) {
        ImageDrawRectangle(frame, x, 10, 10, 2, face);
        ImageDrawRectangle(frame, x + 1, 3, 8, 7, line);
        ImageDrawRectangle(frame, x + 9, 4, 1, 6, line);
        ImageDrawRectangle(frame, x + 10, 5, 1, 5, line);
        ImageDrawRectangle(frame, x + 1, 6, 10, 2, face);
        x += 12;
    }
    int w = lettering(NULL, b->short_name, 0, 0, 1, line) + 6;
    ImageDrawRectangle(frame, x + 2, 2, w - 4, 11, line);
    ImageDrawRectangle(frame, x + 1, 3, w - 2, 9, line);
    ImageDrawRectangle(frame, x, 4, w, 7, line);
    ImageDrawRectangle(frame, x + 2, 3, w - 4, 9, face);
    ImageDrawRectangle(frame, x + 1, 4, w - 2, 7, face);
    lettering(frame, b->short_name, x + 3, 4, 1, line);
}

enum { WHALEY_STRIP = 13, LIVE_STRIP = 15 };

static void verdict(Image *frame, int width, int height, bool success, Color fill) {
    int x = width / 2, y = frame->height - (height + 1) / 2;
    ImageDrawRectangle(frame, 0, frame->height - height, width, height, fill);
    ImageDrawCircle(frame, x, y, height / 2 - 1, WHITE);
    for (int i = 0; i < 2; ++i) {
        if (success) {
            ImageDrawLine(frame, x - 3, y + i, x - 1, y + 2 + i, fill);
            ImageDrawLine(frame, x - 1, y + 2 + i, x + 3, y - 3 + i, fill);
        } else {
            ImageDrawLine(frame, x - 3 + i, y - 2, x + 2 + i, y + 3, fill);
            ImageDrawLine(frame, x - 3 + i, y + 3, x + 2 + i, y - 2, fill);
        }
    }
}

void fe_board_titles(Image *frame, const sc_board_overlays *o, int shows, const sc_board_looks *looks, const char *call, bool reader) {
    int half = frame->width / 2;
    bool split = call && *call;
    if (!reader && (!split || shows == SC_BOARD_CREW)) {
        if (o->has_result) {
            bool success = sc_shot_success(o->result.result);
            verdict(frame, split ? half : frame->width, shows == SC_BOARD_WHALEY ? WHALEY_STRIP : LIVE_STRIP, success,
                    pigment(success ? looks->correct : looks->incorrect));
        }
        if (o->badge && looks->badge.shown) badge(frame, &looks->badge);
        if (o->caption && !split) {
            int w = lettering(NULL, o->caption, 0, 0, 1, gold) + 8;
            ImageDrawRectangle(frame, half - w / 2, 2, w, 11, navy);
            centered(frame, o->caption, half, 4, 1, gold);
        }
    }
    if (split) {
        int mid = half + half / 2 + 1;
        ImageDrawRectangle(frame, half, 0, half, 9, navy);
        ImageDrawRectangle(frame, half, 9, half, 1, gold);
        ImageDrawRectangle(frame, half, frame->height - 10, half, 10, gold);
        ImageDrawRectangle(frame, half - 1, 0, 3, frame->height, navy);
        ImageDrawRectangle(frame, half, 0, 1, frame->height, cream);
        centered(frame, "BALK", mid, 1, 2, cream);
        centered(frame, call, mid, frame->height - 8, 1, navy);
    }
}
