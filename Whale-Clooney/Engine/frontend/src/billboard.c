// The billboard beside the Jumbotron (stadium/billboard.h), as it stands in the scene, and what is seen of it above that: the
// green while a bubble is over it, and its picture on the way to whoever has let go there.

#include "billboard.h"

#include <stdio.h>

#include "rlgl.h"

/// What is around the picture, and what of that is there while nothing is over it
static const Color frame = {20, 38, 51, 255}, lamps = {255, 248, 217, 255}, green = {64, 235, 112, 255};
/// The ground of the picture, for what is beside it in a window of another shape
static const Color ground = {14, 14, 14, 255};

static Texture2D load(const char *path) {
    Image im = LoadImage(path);
    if (!im.data) {
        // It leads in all the same.
        im = GenImageColor(4, 3, ground);
    }
    ImageFormat(&im, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    Texture2D t = LoadTextureFromImage(im);
    UnloadImage(im);
    return t;
}

void fe_billboard_load(fe_billboard *b, const char *dir) {
    snprintf(b->dir, sizeof b->dir, "%s", dir);
    b->picture = load(TextFormat("%s/poster.png", dir));
}

void fe_billboard_unload(fe_billboard *b) {
    if (b->picture.id) {
        UnloadTexture(b->picture);
    }
    if (b->closer.id) {
        UnloadTexture(b->closer);
    }
    *b = (fe_billboard){0};
}

int fe_billboard_texels(const fe_billboard *b) { return b->picture.width * b->picture.height; }

/// How green it is, 0...1
static float lit(const sc_session *s) { return s->billboard.leads ? (float)s->billboard.lit / SC_BILLBOARD_GLOW : 0; }

static Color between(Color a, Color b, float t) {
    return (Color){(unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t), (unsigned char)(a.b + (b.b - a.b) * t), 255};
}

/// A panel in its plane, from `x` to `x + w` metres to the right of the picture's middle and from `y` to `y + h` above its foot
static void panel(fe_saturn *r, const sc_v3f at[4], float x, float y, float w, float h, Color c) {
    float ux = (at[1].x - at[0].x) / SC_BILLBOARD_WIDTH, uz = (at[1].z - at[0].z) / SC_BILLBOARD_WIDTH;
    sc_v3f o = {(at[3].x + at[2].x) / 2, at[3].y, (at[3].z + at[2].z) / 2};
    sc_v3f a = {o.x + ux * x, o.y + y + h, o.z + uz * x}, b = {a.x + ux * w, a.y, a.z + uz * w};
    fe_quad(r, a, b, (sc_v3f){b.x, b.y - h, b.z}, (sc_v3f){a.x, a.y - h, a.z}, c);
}

void fe_billboard_draw(const fe_billboard *b, fe_saturn *r, const sc_session *s) {
    sc_v3f at[4];
    sc_billboard_corners(at);
    sc_v3f middle = {(at[0].x + at[2].x) / 2, (at[0].y + at[2].y) / 2, (at[0].z + at[2].z) / 2};
    if (!fe_visible(r, middle, 16)) {
        return;
    }
    // Its frame is around the picture and not behind it, as a coarse depth buffer would mix them up from across the field.
    float much = lit(s), edge = 0.6f + 0.3f * much;
    Color c = between(frame, green, much);
    const float half = SC_BILLBOARD_WIDTH / 2, high = SC_BILLBOARD_HEIGHT, wide = 2 * (half + edge);
    for (int side = -1; side <= 1; side += 2) {
        panel(r, at, 5.5f * side - 0.45f, -7, 0.9f, 7 - edge, frame);
        panel(r, at, side < 0 ? -half - edge : half, 0, edge, high, c);
    }
    panel(r, at, -half - edge, -edge, wide, edge, c);
    panel(r, at, -half - edge, high, wide, edge, c);
    panel(r, at, -3.5f, high + edge, 7, 0.45f, between(lamps, green, much));
    Texture2D t = b->picture;
    fe_tex(r, t, (Rectangle){0, 0, (float)t.width, (float)t.height}, at[0], at[1], at[2], at[3], WHITE);
}

void fe_billboard_glow(const sc_session *s, const sc_frontend_options *o) {
    float x[4], y[4], much = lit(s), k = o->pixel_scale;
    if (much <= 0 || !sc_session_billboard(s, x, y)) {
        return;
    }
    float cx = (x[0] + x[1] + x[2] + x[3]) / 4, cy = (y[0] + y[1] + y[2] + y[3]) / 4;
    // Three lines around it, each further out, wider and fainter than the last. What is in the picture keeps its greys.
    for (int ring = 0; ring < 3; ring++) {
        float out = 5 + 4 * (float)ring, wide = 2.5f + 2 * (float)ring;
        Vector2 p[4];
        for (int i = 0; i < 4; i++) {
            p[i].x = (x[i] + (x[i] < cx ? -out : out)) * k;
            p[i].y = (y[i] + (y[i] < cy ? -out : out)) * k;
        }
        for (int i = 0; i < 4; i++) {
            DrawLineEx(p[i], p[(i + 1) % 4], wide * k, Fade(green, much * (ring == 0 ? 0.95f : ring == 1 ? 0.4f : 0.18f)));
            DrawCircleV(p[i], wide * k / 2, Fade(green, much * (ring == 0 ? 0.95f : 0)));
        }
    }
}

/// A picture between four corners, clockwise from the top left
static void hang(Texture2D t, const float x[4], const float y[4], float opacity) {
    // Counter-clockwise, as raylib has them in two dimensions
    static const int order[4] = {0, 3, 2, 1};
    rlSetTexture(t.id);
    rlBegin(RL_QUADS);
    rlColor4ub(255, 255, 255, (unsigned char)(255 * opacity + 0.5f));
    for (int i = 0; i < 4; i++) {
        int c = order[i];
        rlTexCoord2f(c == 1 || c == 2, c >= 2);
        rlVertex2f(x[c], y[c]);
    }
    rlEnd();
    rlSetTexture(0);
}

void sc_frontend_draw_billboard(sc_frontend *f, const sc_session *s, float way) {
    fe_billboard *b = fe_frontend_billboard(f);
    float w = (float)GetScreenWidth(), h = (float)GetScreenHeight(), x[4], y[4];
    if (!b->closer.id) {
        b->closer = load(TextFormat("%s/closer.png", b->dir));
        SetTextureFilter(b->closer, TEXTURE_FILTER_BILINEAR);
    }
    way = fminf(1, fmaxf(0, way));
    float t = way * way * (3 - 2 * way);
    // All of it is to be seen in the end, whatever the shape of the window.
    float wide = fminf(w, h * SC_BILLBOARD_WIDTH / SC_BILLBOARD_HEIGHT), high = wide * SC_BILLBOARD_HEIGHT / SC_BILLBOARD_WIDTH;
    if (!sc_session_billboard(s, x, y)) {
        for (int i = 0; i < 4; i++) {
            x[i] = w / 2, y[i] = h / 2;
        }
    } else {
        for (int i = 0; i < 4; i++) {
            x[i] *= w / s->view_w, y[i] *= h / s->view_h;
        }
    }
    for (int i = 0; i < 4; i++) {
        bool right = i == 1 || i == 2, low = i >= 2;
        x[i] += ((w - wide) / 2 + (right ? wide : 0) - x[i]) * t;
        y[i] += ((h - high) / 2 + (low ? high : 0) - y[i]) * t;
    }
    DrawRectangle(0, 0, (int)w, (int)h, Fade(ground, t));
    if (t < 1) {
        hang(b->picture, x, y, 1);
    }
    hang(b->closer, x, y, t);
}
