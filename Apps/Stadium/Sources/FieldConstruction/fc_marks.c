// Identity art for the Field package (chapter 17): the home and visitor marks, an original stroke lettering with
// open counters, and the board housing. Marks and text are drawn in their own 2D frame (u right, v up, metres)
// through a caller's map, so the same drawing lands on a flat header, a curved fascia or an entrance plate.

#include "fc_internal.h"

/// The mark's facing at a point: u right and v up as the viewer sees it, so du x dv points toward the viewer.
static v3 mapped_normal(mark_map map, const void *ctx, float u, float v, float facing) {
    v3 o = map(ctx, u, v, 0), du = sub(map(ctx, u + 0.01f, v, 0), o), dv = sub(map(ctx, u, v + 0.01f, 0), o);
    return scale(norm(cross(du, dv)), facing);
}

static void mapped_quad(fc_mesh *m, mark_map map, const void *ctx, int slot, v2 a, v2 b, v2 c, v2 d, float lift, float facing) {
    v3 n = mapped_normal(map, ctx, (a.x + c.x) / 2, (a.y + c.y) / 2, facing);
    quad(m, slot, map(ctx, a.x, a.y, lift), map(ctx, b.x, b.y, lift), map(ctx, c.x, c.y, lift), map(ctx, d.x, d.y, lift), n);
}

static void mapped_poly(fc_mesh *m, mark_map map, const void *ctx, int slot, const v2 *pts, int n, float lift, float facing) {
    int idx[3 * 16];
    if (n > 16) return;
    int k = triangulate(pts, n, idx);
    for (int i = 0; i < k; i++) {
        v2 a = pts[idx[3 * i]], b = pts[idx[3 * i + 1]], c = pts[idx[3 * i + 2]];
        v3 nn = mapped_normal(map, ctx, (a.x + b.x + c.x) / 3, (a.y + b.y + c.y) / 3, facing);
        tri_n(m, slot, map(ctx, a.x, a.y, lift), map(ctx, b.x, b.y, lift), map(ctx, c.x, c.y, lift), nn);
    }
}

// MARK: Marks

/// Home: a squat folded tab with its upper right corner clipped, a broad horizontal stripe and a contrasting return
/// along the cut edge below it. `size` is the tab's width; the mark is centred on (0, 0).
void mark_home(fc_mesh *m, mark_map map, const void *ctx, float size, int slotMain, int slotReturn, float lift, float facing) {
    mark_home_cut(m, map, ctx, size, slotMain, slotReturn, slotReturn, lift, facing);
}

/// The same mark with the stripe in its own slot: the one-colour plate form (chapter 17's small treatment) passes the
/// plate's colour as the stripe so it reads as a cutout through a solid tab and return.
void mark_home_cut(fc_mesh *m, mark_map map, const void *ctx, float size, int slotMain, int slotReturn, int slotStripe, float lift,
                   float facing) {
    float s = size;
    v2 tab[5] = {V2(-0.5f * s, -0.31f * s), V2(0.5f * s, -0.31f * s), V2(0.5f * s, 0.12f * s), V2(0.31f * s, 0.31f * s), V2(-0.5f * s, 0.31f * s)};
    mapped_poly(m, map, ctx, slotMain, tab, 5, lift, facing);
    v2 back[4] = {V2(-0.5f * s, -0.31f * s), V2(0.5f * s, -0.31f * s), V2(0.42f * s, -0.45f * s), V2(-0.58f * s, -0.45f * s)};
    mapped_poly(m, map, ctx, slotReturn, back, 4, lift, facing);
    mapped_quad(m, map, ctx, slotStripe, V2(-0.5f * s, -0.06f * s), V2(0.5f * s, -0.06f * s), V2(0.5f * s, 0.07f * s), V2(-0.5f * s, 0.07f * s), lift + 0.002f, facing);
}

/// Visitor: a tall paired-panel device, its panels slanting apart at the top, each with a light outer band.
void mark_visitor(fc_mesh *m, mark_map map, const void *ctx, float size, int slotMain, int slotAccent, float lift, float facing) {
    float s = size;
    for (int side = -1; side <= 1; side += 2) {
        float x0 = side * 0.05f * s, x1 = side * 0.33f * s;
        v2 panel[4] = {V2(x0, -0.5f * s), V2(x1, -0.5f * s), V2(x1, 0.42f * s), V2(x0, 0.5f * s)};
        if (side < 0) { v2 t = panel[0]; panel[0] = panel[1]; panel[1] = t; t = panel[2]; panel[2] = panel[3]; panel[3] = t; }
        mapped_poly(m, map, ctx, slotMain, panel, 4, lift, facing);
        float b0 = side * 0.25f * s, b1 = side * 0.30f * s;
        mapped_quad(m, map, ctx, slotAccent, V2(fminf(b0, b1), -0.46f * s), V2(fmaxf(b0, b1), -0.46f * s), V2(fmaxf(b0, b1), 0.38f * s),
                    V2(fminf(b0, b1), 0.38f * s), lift + 0.002f, facing);
    }
}

// MARK: Lettering

// An original geometric alphabet on a 4 x 6 unit cell: broad strokes (0.8 units), squared corners with chamfers,
// and open counters (bowls stop short of the stem). Each glyph is a list of quads, x right and y up.
typedef struct { float p[8]; } gq;
typedef struct { char c; int n; gq q[6]; } glyph;

#define R(x0, y0, x1, y1) {{x0, y0, x1, y0, x1, y1, x0, y1}}
static const glyph glyphs[] = {
    {'A', 4, {{{0, 0, 0.9f, 0, 2.3f, 6, 1.5f, 6}}, {{3.1f, 0, 4, 0, 2.5f, 6, 1.7f, 6}}, R(1.0f, 1.9f, 3.0f, 2.7f), R(1.6f, 5.2f, 2.4f, 6)}},
    {'C', 5, {R(1.0f, 5.2f, 4, 6), R(0, 1.0f, 0.8f, 5.0f), R(1.0f, 0, 4, 0.8f), {{0, 5.0f, 0.8f, 5.0f, 1.0f, 6, 1.0f, 5.2f}}, {{0, 1.0f, 1.0f, 0, 1.0f, 0.8f, 0.8f, 1.0f}}}},
    {'E', 4, {R(0, 0, 0.8f, 6), R(0.8f, 5.2f, 3.8f, 6), R(0.8f, 2.6f, 3.2f, 3.4f), R(0.8f, 0, 3.8f, 0.8f)}},
    {'K', 3, {R(0, 0, 0.8f, 6), {{0.8f, 2.6f, 1.8f, 2.6f, 4, 6, 3.0f, 6}}, {{1.7f, 3.3f, 1.2f, 2.6f, 3.0f, 0, 4, 0}}}},
    {'L', 2, {R(0, 0, 0.8f, 6), R(0.8f, 0, 3.8f, 0.8f)}},
    {'N', 3, {R(0, 0, 0.8f, 6), R(3.2f, 0, 4, 6), {{0.8f, 6, 0.8f, 4.6f, 3.2f, 0, 3.2f, 1.4f}}}},
    {'P', 5, {R(0, 0, 0.8f, 6), R(0.8f, 5.2f, 3.0f, 6), R(3.2f, 3.6f, 4, 5.0f), R(0.8f, 2.6f, 3.0f, 3.4f),
              {{3.0f, 5.2f, 3.2f, 5.0f, 4, 5.0f, 3.0f, 6}}}},
    {'R', 6, {R(0, 0, 0.8f, 6), R(0.8f, 5.2f, 3.0f, 6), R(3.2f, 3.6f, 4, 5.0f), R(0.8f, 2.6f, 3.0f, 3.4f),
              {{3.0f, 5.2f, 3.2f, 5.0f, 4, 5.0f, 3.0f, 6}}, {{2.0f, 2.6f, 3.0f, 2.6f, 4, 0, 3.0f, 0}}}},
    {'S', 5, {R(1.0f, 5.2f, 4, 6), R(0, 3.4f, 0.8f, 5.0f), R(0.8f, 2.6f, 3.2f, 3.4f), R(3.2f, 1.0f, 4, 2.6f), R(0, 0, 3.0f, 0.8f)}},
    {'T', 2, {R(0, 5.2f, 4, 6), R(1.6f, 0, 2.4f, 5.2f)}},
    {'U', 4, {R(0, 1.0f, 0.8f, 6), R(3.2f, 1.0f, 4, 6), R(1.0f, 0, 3.0f, 0.8f), {{0, 1.0f, 1.0f, 0, 1.0f, 0.8f, 0.8f, 1.0f}}}},
    {'O', 4, {R(0, 1.0f, 0.8f, 5.0f), R(3.2f, 1.0f, 4, 5.0f), R(1.0f, 0, 3.0f, 0.8f), R(1.0f, 5.2f, 3.0f, 6)}},
    {'I', 1, {R(1.6f, 0, 2.4f, 6)}},
    {'H', 3, {R(0, 0, 0.8f, 6), R(3.2f, 0, 4, 6), R(0.8f, 2.6f, 3.2f, 3.4f)}},
    {'B', 5, {R(0, 0, 0.8f, 6), R(0.8f, 5.2f, 3.2f, 6), R(0.8f, 0, 3.2f, 0.8f), R(0.8f, 2.6f, 3.2f, 3.4f), R(3.2f, 0.8f, 4, 5.2f)}},
    {'D', 4, {R(0, 0, 0.8f, 6), R(0.8f, 5.2f, 3.0f, 6), R(0.8f, 0, 3.0f, 0.8f), R(3.2f, 1.0f, 4, 5.0f)}},
    {'M', 4, {R(0, 0, 0.8f, 6), R(3.2f, 0, 4, 6), {{0.8f, 6, 0.8f, 4.8f, 2.0f, 2.6f, 2.0f, 3.9f}}, {{3.2f, 6, 2.0f, 3.9f, 2.0f, 2.6f, 3.2f, 4.8f}}}},
    {'G', 5, {R(1.0f, 5.2f, 4, 6), R(0, 1.0f, 0.8f, 5.0f), R(1.0f, 0, 4, 0.8f), R(3.2f, 0.8f, 4, 2.9f), R(2.2f, 2.3f, 3.2f, 2.9f)}},
    {'W', 4, {R(0, 0, 0.8f, 6), R(3.2f, 0, 4, 6), {{0.8f, 0, 0.8f, 1.2f, 2.0f, 3.4f, 2.0f, 2.1f}}, {{3.2f, 0, 2.0f, 2.1f, 2.0f, 3.4f, 3.2f, 1.2f}}}},
    {'V', 2, {{{0, 6, 1.5f, 0, 2.3f, 0, 0.9f, 6}}, {{3.1f, 6, 1.7f, 0, 2.5f, 0, 4, 6}}}},
};
#undef R

static const glyph *find_glyph(char c) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    for (size_t i = 0; i < sizeof glyphs / sizeof glyphs[0]; i++)
        if (glyphs[i].c == c) return &glyphs[i];
    return NULL;
}

/// Width of a line of text in metres, for a unit of `unit` metres (glyphs are 6 units tall).
float text_width(const char *text, float unit) {
    float w = 0;
    int n = 0;
    for (const char *p = text; *p; p++, n++) w += (*p == ' ' ? 3.0f : 4.0f);
    return (w + (n > 1 ? (n - 1) * 1.2f : 0)) * unit;
}

/// Lettering laid from u = 0 rightward, baseline at v = 0.
void text_strokes(fc_mesh *m, mark_map map, const void *ctx, const char *text, float unit, int slot, float lift, float facing) {
    float x = 0;
    for (const char *p = text; *p; p++) {
        const glyph *g = find_glyph(*p);
        if (g) {
            for (int i = 0; i < g->n; i++) {
                const float *q = g->q[i].p;
                mapped_quad(m, map, ctx, slot, V2(x + q[0] * unit, q[1] * unit), V2(x + q[2] * unit, q[3] * unit), V2(x + q[4] * unit, q[5] * unit),
                            V2(x + q[6] * unit, q[7] * unit), lift, facing);
            }
        }
        x += ((*p == ' ') ? 3.0f : 4.0f) * unit + 1.2f * unit;
    }
}

/// Text passed as character codes in "<prefix>.length" and "<prefix>.0", "<prefix>.1" ...; returns its length.
int param_text(const fc_params *p, const char *prefix, char *out, int cap) {
    char key[64];
    snprintf(key, sizeof key, "%s.length", prefix);
    int n = (int)P(p, key, 0);
    if (n < 0) n = 0;
    if (n > cap - 1) n = cap - 1;
    for (int i = 0; i < n; i++) {
        snprintf(key, sizeof key, "%s.%d", prefix, i);
        int c = (int)P(p, key, ' ');
        out[i] = (c >= 32 && c < 127) ? (char)c : ' ';
    }
    out[n] = 0;
    return n;
}

// MARK: Board housing

typedef struct { float dx, dy, z; } plane_at;
static v3 plane_map(const void *ctx, float u, float v, float lift) {
    const plane_at *a = (const plane_at *)ctx;
    return V3(a->dx + u, a->dy + v, a->z + lift);
}

// The removable panels attach to the rear of the screen, above the service walk.
// Leave the face inset and the two folded ribbons and central badge unobstructed.
static void board_fittings(fc_mesh *m, float x, float bottom, float top, float depth, float lip) {
    const v3 front = V3(0, 0, 1), back = V3(0, 0, -1);
    float pitch = 2 * x / 8, low = bottom + 1.15f, high = top - 0.24f;
    for (int i = 0; i < 8; i++) {
        float left = -x + pitch * i + 0.08f, right = left + pitch - 0.16f;
        box_aa(m, FC_SLOT_CASE, V3(left, low, -depth - 0.09f), V3(right, high, -depth));
        // Two banks of louvres per door with a shadow line under each blade.
        for (int end = 0; end < 2; end++) {
            float mid = end ? high - 1.6f : low + 1.6f;
            float l = left + 0.18f, r = right - 0.18f, z = -depth - 0.10f;
            quad(m, FC_SLOT_BEZEL, V3(l, mid - 0.92f, z), V3(r, mid - 0.92f, z),
                 V3(r, mid + 0.92f, z), V3(l, mid + 0.92f, z), back);
            for (int k = -2; k <= 2; k++) {
                float y = mid + k * 0.35f;
                quad(m, FC_SLOT_STEEL, V3(l, y, z - 0.14f), V3(r, y, z - 0.14f),
                     V3(r, y + 0.14f, z), V3(l, y + 0.14f, z), V3(0, 1, -1));
            }
        }
    }
    // Recessed edge rails with ivory ends and a short red dash at each lower corner.
    const float edges[] = {bottom + 0.16f * lip, bottom + 4 * lip, bottom + 4.7f * lip, top - 0.34f};
    const int slots[] = {FC_SLOT_HOOD_RED, FC_SLOT_FASCIA, FC_SLOT_STEEL};
    float z = -0.006f;
    for (int side = -1; side <= 1; side += 2) {
        float a = side * (x - 0.84f * lip), b = side * (x - 0.16f * lip);
        for (int k = 0; k < 3; k++) {
            float y0 = edges[k], y1 = edges[k + 1];
            quad(m, slots[k], V3(a, y0, z), V3(b, y0, z), V3(b, y1, z), V3(a, y1, z), front);
        }
        float c = side * (x - 1.2f * lip), d = side * (x - 6.2f * lip);
        quad(m, FC_SLOT_HOOD_RED, V3(c, bottom + 0.16f * lip, z), V3(d, bottom + 0.16f * lip, z),
             V3(d + side * 0.68f * lip, bottom + 0.84f * lip, z), V3(c, bottom + 0.84f * lip, z), front);
    }
}

void fc_build_board(fc_mesh *m, const fc_params *p) {
    if (!m) return;
    float W = (float)P(p, "board.width", 24), H = (float)P(p, "board.height", 13.5);
    float band = (float)P(p, "board.band", 0.025) * H, lip = (float)P(p, "board.lip", 0.035) * H;
    float header = (float)P(p, "board.header", 0.14) * H, depth = (float)P(p, "board.caseDepth", 0.10) * H;
    float canopyReach = (float)P(p, "board.canopyReach", 0.035) * H;
    float hw = W / 2, hh = H / 2;
    float ox = hw + band + lip, oyBottom = -hh - band - lip, oyTop = hh + header;
    // Inner dark band touching the outside of the active rectangle, just behind its plane.
    float zb = -0.01f;
    quad(m, FC_SLOT_BEZEL, V3(-hw - band, -hh - band, zb), V3(hw + band, -hh - band, zb), V3(hw + band, -hh, zb), V3(-hw - band, -hh, zb), V3(0, 0, 1));
    quad(m, FC_SLOT_BEZEL, V3(-hw - band, hh, zb), V3(hw + band, hh, zb), V3(hw + band, hh + band, zb), V3(-hw - band, hh + band, zb), V3(0, 0, 1));
    quad(m, FC_SLOT_BEZEL, V3(-hw - band, -hh, zb), V3(-hw, -hh, zb), V3(-hw, hh, zb), V3(-hw - band, hh, zb), V3(0, 0, 1));
    quad(m, FC_SLOT_BEZEL, V3(hw, -hh, zb), V3(hw + band, -hh, zb), V3(hw + band, hh, zb), V3(hw, hh, zb), V3(0, 0, 1));
    // Structural lip on the sides and below, a little proud of the band but never in front of the active plane.
    float zl = -0.02f;
    quad(m, FC_SLOT_CASE, V3(-ox, oyBottom, zl), V3(ox, oyBottom, zl), V3(ox, -hh - band, zl), V3(-ox, -hh - band, zl), V3(0, 0, 1));
    quad(m, FC_SLOT_CASE, V3(-ox, -hh - band, zl), V3(-hw - band, -hh - band, zl), V3(-hw - band, hh + band, zl), V3(-ox, hh + band, zl), V3(0, 0, 1));
    quad(m, FC_SLOT_CASE, V3(hw + band, -hh - band, zl), V3(ox, -hh - band, zl), V3(ox, hh + band, zl), V3(hw + band, hh + band, zl), V3(0, 0, 1));
    // Header: the rise above the band, its face carrying the home mark; a narrow canopy on top.
    quad(m, FC_SLOT_CASE, V3(-ox, hh + band, zl), V3(ox, hh + band, zl), V3(ox, oyTop, zl), V3(-ox, oyTop, zl), V3(0, 0, 1));
    float pw = fminf(0.30f * W, 3.2f * (header - band)), ph = (header - band) * 0.78f, py = hh + band + (header - band) * 0.5f;
    quad(m, FC_SLOT_HOME_ACCENT, V3(-pw / 2, py - ph / 2, zl + 0.003f), V3(pw / 2, py - ph / 2, zl + 0.003f), V3(pw / 2, py + ph / 2, zl + 0.003f),
         V3(-pw / 2, py + ph / 2, zl + 0.003f), V3(0, 0, 1));
    float canopyY = oyTop, thick = 0.06f * H / 13.5f;
    v3 c0 = V3(-ox - 0.15f, canopyY, -depth - 0.1f), c1 = V3(ox + 0.15f, canopyY, -depth - 0.1f);
    v3 c2 = V3(ox + 0.15f, canopyY, canopyReach), c3 = V3(-ox - 0.15f, canopyY, canopyReach);
    quad(m, FC_SLOT_CASE, add(c0, V3(0, thick, 0)), add(c3, V3(0, thick, 0)), add(c2, V3(0, thick, 0)), add(c1, V3(0, thick, 0)), V3(0, 1, 0));
    quad(m, FC_SLOT_CASE_SHADE, c0, c1, c2, c3, V3(0, -1, 0));
    // Folded front lip of the canopy.
    quad(m, FC_SLOT_CASE, add(c3, V3(0, -0.12f, 0.02f)), add(c2, V3(0, -0.12f, 0.02f)), add(c2, V3(0, thick, 0)), add(c3, V3(0, thick, 0)), V3(0, 0, 1));
    // Rear case with a separate service edge: a stepped back panel and a walkway ledge at the bottom.
    float zc = -depth;
    quad(m, FC_SLOT_CASE_SHADE, V3(ox, oyBottom, zc), V3(-ox, oyBottom, zc), V3(-ox, oyTop, zc), V3(ox, oyTop, zc), V3(0, 0, -1));
    quad(m, FC_SLOT_CASE_SHADE, V3(-ox, oyBottom, zl), V3(ox, oyBottom, zl), V3(ox, oyBottom, zc), V3(-ox, oyBottom, zc), V3(0, -1, 0));
    quad(m, FC_SLOT_CASE, V3(-ox, oyTop, zl), V3(-ox, oyTop, zc), V3(ox, oyTop, zc), V3(ox, oyTop, zl), V3(0, 1, 0));
    box(m, FC_SLOT_STEEL, V3(0, oyBottom - 0.12f, zc - 0.35f), V3(1, 0, 0), V3(0, 1, 0), V3(0, 0, 1), ox, 0.06f, 0.45f);
    for (int k = 0; k <= 24; k++) {
        float x = -ox + 2 * ox * k / 24;
        tube(m, FC_SLOT_RAIL, V3(x, oyBottom - 0.06f, zc - 0.78f), V3(x, oyBottom + 1.0f, zc - 0.78f), 0.02f, 0.02f, 4, 0);
    }
    tube(m, FC_SLOT_RAIL, V3(-ox, oyBottom + 1.0f, zc - 0.78f), V3(ox, oyBottom + 1.0f, zc - 0.78f), 0.025f, 0.025f, 5, 0);
    // Side returns: large openings modelled as recesses; the fine perforation is a steady mid tone.
    for (int side = -1; side <= 1; side += 2) {
        float x = side * ox;
        v3 n = V3((float)side, 0, 0);
        quad(m, FC_SLOT_CASE_SHADE, V3(x, oyBottom, zl), V3(x, oyBottom, zc), V3(x, oyTop, zc), V3(x, oyTop, zl), n);
        int rows = 4;
        for (int r = 0; r < rows; r++) {
            float y0 = oyBottom + (oyTop - oyBottom) * (r + 0.18f) / rows, y1 = oyBottom + (oyTop - oyBottom) * (r + 0.82f) / rows;
            float z0 = zl - depth * 0.18f, z1 = zc + depth * 0.18f;
            quad(m, FC_SLOT_RECESS, V3(x + side * 0.004f, y0, z0), V3(x + side * 0.004f, y0, z1), V3(x + side * 0.004f, y1, z1), V3(x + side * 0.004f, y1, z0), n);
        }
    }
    // The home mark on the header, centred and well inside its margins.
    plane_at at = {0, py + 0.06f * ph, zl + 0.006f};
    float size = ph / 0.76f * 0.84f;
    mark_home(m, plane_map, &at, size, FC_SLOT_HOME, FC_SLOT_CASE, 0, 1);
    if (P(p, "board.fieldFinish", 0) > 0.5) board_fittings(m, ox, oyBottom, oyTop, depth, lip);
}
