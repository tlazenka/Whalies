// Slots, parameters, meshes and the shared solid primitives.

#include "fc_internal.h"
#include <stdlib.h>
#include <string.h>

int fc_slot_count(void) { return FC_SLOT_COUNT; }

int fc_revision(void) { return 3; }

// MARK: Slots

typedef struct {
    const char *name;
    unsigned rgb;
    fc_finish finish;
} slot_info;

// First-study colours: chapter 19 swatches where the packet gives one, otherwise project-authored values.
static const slot_info slots[FC_SLOT_COUNT] = {
    [FC_SLOT_STRUCTURE] = {"structure", 0xC3C2AF, FC_FINISH_MATTE},
    [FC_SLOT_STRUCTURE_SHADE] = {"structureShade", 0x9E9D8D, FC_FINISH_MATTE},
    [FC_SLOT_RECESS] = {"recess", 0x3A3F44, FC_FINISH_MATTE},
    [FC_SLOT_STEEL] = {"steel", 0x55707A, FC_FINISH_METAL},
    [FC_SLOT_ROOF] = {"roof", 0xC9CCC4, FC_FINISH_SATIN},
    [FC_SLOT_ROOF_UNDER] = {"roofUnder", 0x8C918C, FC_FINISH_MATTE},
    [FC_SLOT_WALL_GLASS] = {"wallGlass", 0xD3EADF, FC_FINISH_GLASS},
    [FC_SLOT_MULLION] = {"mullion", 0x55707A, FC_FINISH_METAL},
    [FC_SLOT_LIT] = {"lit", 0xFFF3D6, FC_FINISH_EMISSIVE},
    [FC_SLOT_RAIL] = {"rail", 0x55707A, FC_FINISH_METAL},
    [FC_SLOT_SEAT] = {"seat", 0x347B85, FC_FINISH_SATIN},
    [FC_SLOT_SEAT_BAND] = {"seatBand", 0x2A6770, FC_FINISH_SATIN},
    [FC_SLOT_SEAT_BRACKET] = {"seatBracket", 0x55707A, FC_FINISH_METAL},
    [FC_SLOT_LANDING] = {"landing", 0xB4B3A0, FC_FINISH_MATTE},
    [FC_SLOT_PLANTER] = {"planter", 0x8A8577, FC_FINISH_MATTE},
    [FC_SLOT_FOLIAGE] = {"foliage", 0x456B48, FC_FINISH_MATTE},
    [FC_SLOT_FOLIAGE_HIGH] = {"foliageHigh", 0x3D6040, FC_FINISH_MATTE},
    [FC_SLOT_STEM] = {"stem", 0x6B5A44, FC_FINISH_MATTE},
    [FC_SLOT_DISTANT] = {"distant", 0xB4BEC0, FC_FINISH_MATTE},
    [FC_SLOT_DISTANT_FAR] = {"distantFar", 0xCBD4D3, FC_FINISH_MATTE},
    [FC_SLOT_RIDGE] = {"ridge", 0xDDE2D8, FC_FINISH_MATTE},
    [FC_SLOT_FASCIA] = {"fascia", 0xE8E3D1, FC_FINISH_MATTE},
    [FC_SLOT_PILE] = {"pile", 0x4D926A, FC_FINISH_MATTE},
    [FC_SLOT_PILE_TURNED] = {"pileTurned", 0x569970, FC_FINISH_MATTE},
    [FC_SLOT_PILE_JOINT] = {"pileJoint", 0x46875F, FC_FINISH_MATTE},
    [FC_SLOT_BACKING] = {"backing", 0x3C4542, FC_FINISH_MATTE},
    [FC_SLOT_CLAY] = {"clay", 0xA85D38, FC_FINISH_MATTE},
    [FC_SLOT_CLAY_EDGE] = {"clayEdge", 0xB76B43, FC_FINISH_MATTE},
    [FC_SLOT_LINE] = {"line", 0xF4F2EA, FC_FINISH_MATTE},
    [FC_SLOT_BASE] = {"base", 0xF7F5EE, FC_FINISH_SATIN},
    [FC_SLOT_BOUNDARY] = {"boundary", 0x2E5A4B, FC_FINISH_SATIN},
    [FC_SLOT_HOME] = {"home", 0x163E50, FC_FINISH_MATTE},
    [FC_SLOT_HOME_ACCENT] = {"homeAccent", 0xF6EFD7, FC_FINISH_MATTE},
    [FC_SLOT_VISITOR] = {"visitor", 0x594B80, FC_FINISH_MATTE},
    [FC_SLOT_VISITOR_ACCENT] = {"visitorAccent", 0xE6E0EE, FC_FINISH_MATTE},
    [FC_SLOT_LETTERING] = {"lettering", 0x163E50, FC_FINISH_SATIN},
    [FC_SLOT_OVERPAINT] = {"overpaint", 0xCF4339, FC_FINISH_MATTE},
    [FC_SLOT_BEZEL] = {"bezel", 0x162634, FC_FINISH_SATIN},
    [FC_SLOT_CASE] = {"case", 0x2B3A45, FC_FINISH_SATIN},
    [FC_SLOT_CASE_SHADE] = {"caseShade", 0x1D2933, FC_FINISH_MATTE},
    [FC_SLOT_PAINT] = {"paint", 0xFFC33D, FC_FINISH_GLOSS},
    [FC_SLOT_SPLASH] = {"splash", 0xCF4339, FC_FINISH_GLOSS},
    [FC_SLOT_GLAZING] = {"glazing", 0x34576A, FC_FINISH_GLASS},
    [FC_SLOT_TRIM] = {"trim", 0x162634, FC_FINISH_SATIN},
    [FC_SLOT_LAMP] = {"lamp", 0xF1EEDF, FC_FINISH_GLOSS},
    [FC_SLOT_LAMP_REAR] = {"lampRear", 0xB3302A, FC_FINISH_GLOSS},
    [FC_SLOT_RIM] = {"rim", 0xCC883A, FC_FINISH_METAL},
    [FC_SLOT_TYRE] = {"tyre", 0x1F252A, FC_FINISH_MATTE},
    [FC_SLOT_HUB] = {"hub", 0x2A2C2E, FC_FINISH_METAL},
    [FC_SLOT_BUN] = {"bun", 0xD69F55, FC_FINISH_MATTE},
    [FC_SLOT_BUN_CUT] = {"bunCut", 0xF1D9A6, FC_FINISH_MATTE},
    [FC_SLOT_SAUSAGE] = {"sausage", 0x8D3A25, FC_FINISH_SATIN},
    [FC_SLOT_SAUSAGE_TIP] = {"sausageTip", 0x5A2216, FC_FINISH_SATIN},
    [FC_SLOT_MUSTARD] = {"mustard", 0xF2C12E, FC_FINISH_SATIN},
    [FC_SLOT_KETCHUP] = {"ketchup", 0x9C1E15, FC_FINISH_SATIN},
    [FC_SLOT_BALL] = {"ball", 0xF6EFD7, FC_FINISH_SATIN},
    [FC_SLOT_SEAM] = {"seam", 0xA0482E, FC_FINISH_MATTE},
    [FC_SLOT_GLOVE] = {"glove", 0x8A5A2C, FC_FINISH_SATIN},
    [FC_SLOT_GLOVE_POCKET] = {"glovePocket", 0x3A2A1E, FC_FINISH_MATTE},
    [FC_SLOT_GLOVE_WEB] = {"gloveWeb", 0xC08B4F, FC_FINISH_SATIN},
    [FC_SLOT_BAT] = {"bat", 0xE2C897, FC_FINISH_SATIN},
    [FC_SLOT_BAT_GRIP] = {"batGrip", 0x1F252A, FC_FINISH_MATTE},
    [FC_SLOT_BONE] = {"bone", 0xF6EFD7, FC_FINISH_SATIN},
    [FC_SLOT_MARINE] = {"marine", 0x163E50, FC_FINISH_SATIN},
    [FC_SLOT_SKIN] = {"skin", 0xD7A37F, FC_FINISH_MATTE},
    [FC_SLOT_INK] = {"ink", 0x101418, FC_FINISH_MATTE},
    [FC_SLOT_PHONE_BACK] = {"phoneBack", 0x23282C, FC_FINISH_MATTE},
    [FC_SLOT_PHONE_BUMPER] = {"phoneBumper", 0x162634, FC_FINISH_SATIN},
    [FC_SLOT_SCREEN] = {"screen", 0x4C8CD9, FC_FINISH_EMISSIVE},
    [FC_SLOT_DISH_TOP] = {"dishTop", 0xFFC33D, FC_FINISH_GLOSS},
    [FC_SLOT_DISH_EDGE] = {"dishEdge", 0xCF4339, FC_FINISH_GLOSS},
    [FC_SLOT_DISH_PANEL] = {"dishPanel", 0x2A3036, FC_FINISH_SATIN},
    [FC_SLOT_WEAR_BRUSHED] = {"wearBrushed", 0x63A276, FC_FINISH_SATIN},
    [FC_SLOT_WEAR_FLAT] = {"wearFlat", 0x86AE88, FC_FINISH_SATIN},
    [FC_SLOT_FRINGE] = {"fringe", 0x5B9A6E, FC_FINISH_MATTE},
    [FC_SLOT_SPOKE] = {"spoke", 0xCC883A, FC_FINISH_BRUSHED},
    [FC_SLOT_PADDING] = {"padding", 0x2C5860, FC_FINISH_MATTE},
    [FC_SLOT_TIER_UPPER] = {"tierUpper", 0xA29C86, FC_FINISH_MATTE},
    [FC_SLOT_GARDEN_PAVING] = {"gardenPaving", 0xC8B38E, FC_FINISH_MATTE},
    [FC_SLOT_HOOD_BLACK] = {"hoodBlack", 0x090D17, FC_FINISH_MATTE},
    [FC_SLOT_HOOD_GOLD] = {"hoodGold", 0xFFC600, FC_FINISH_MATTE},
    [FC_SLOT_HOOD_GREEN] = {"hoodGreen", 0x06C025, FC_FINISH_MATTE},
    [FC_SLOT_HOOD_WHITE] = {"hoodWhite", 0xFFFCED, FC_FINISH_MATTE},
    [FC_SLOT_HOOD_CYAN] = {"hoodCyan", 0x03E7FF, FC_FINISH_MATTE},
    [FC_SLOT_HOOD_RED] = {"hoodRed", 0xFF3325, FC_FINISH_MATTE},
};

const char *fc_slot_name(int slot) {
    if (slot < 0 || slot >= FC_SLOT_COUNT || !slots[slot].name) return "";
    return slots[slot].name;
}

void fc_slot_default_color(int slot, float rgb[3]) {
    unsigned c = (slot >= 0 && slot < FC_SLOT_COUNT) ? slots[slot].rgb : 0xFF00FF;
    rgb[0] = (float)((c >> 16) & 0xFF) / 255.0f;
    rgb[1] = (float)((c >> 8) & 0xFF) / 255.0f;
    rgb[2] = (float)(c & 0xFF) / 255.0f;
}

fc_finish fc_slot_finish(int slot) {
    if (slot < 0 || slot >= FC_SLOT_COUNT) return FC_FINISH_MATTE;
    return slots[slot].finish;
}

// MARK: Parameters

typedef struct {
    char key[64];
    double value;
} param_entry;

struct fc_params {
    param_entry *entries;
    int count, capacity;
};

fc_params *fc_params_create(void) { return (fc_params *)calloc(1, sizeof(fc_params)); }

void fc_params_destroy(fc_params *params) {
    if (!params) return;
    free(params->entries);
    free(params);
}

void fc_params_set(fc_params *params, const char *key, double value) {
    if (!params || !key || strlen(key) >= sizeof(((param_entry *)0)->key) || !isfinite(value)) return;
    for (int i = 0; i < params->count; i++) {
        if (strcmp(params->entries[i].key, key) == 0) { params->entries[i].value = value; return; }
    }
    if (params->count == params->capacity) {
        int cap = params->capacity ? params->capacity * 2 : 64;
        param_entry *e = (param_entry *)realloc(params->entries, (size_t)cap * sizeof(param_entry));
        if (!e) return;
        params->entries = e;
        params->capacity = cap;
    }
    param_entry *e = &params->entries[params->count++];
    memset(e->key, 0, sizeof(e->key));
    strncpy(e->key, key, sizeof(e->key) - 1);
    e->value = value;
}

double fc_params_get(const fc_params *params, const char *key, double fallback) {
    if (!params || !key) return fallback;
    for (int i = 0; i < params->count; i++) {
        if (strcmp(params->entries[i].key, key) == 0) return params->entries[i].value;
    }
    return fallback;
}

int fc_params_count(const fc_params *params) { return params ? params->count : 0; }

double P(const fc_params *p, const char *key, double fallback) { return fc_params_get(p, key, fallback); }

// MARK: Meshes

typedef struct {
    float *pos, *nrm;
    uint32_t vcount, vcap;
    uint32_t *idx;
    uint32_t icount, icap;
} batch;

struct fc_mesh {
    batch b[FC_SLOT_COUNT];
};

fc_mesh *fc_mesh_create(void) { return (fc_mesh *)calloc(1, sizeof(fc_mesh)); }

void fc_mesh_clear(fc_mesh *mesh) {
    if (!mesh) return;
    for (int s = 0; s < FC_SLOT_COUNT; s++) { mesh->b[s].vcount = 0; mesh->b[s].icount = 0; }
}

void fc_mesh_destroy(fc_mesh *mesh) {
    if (!mesh) return;
    for (int s = 0; s < FC_SLOT_COUNT; s++) {
        free(mesh->b[s].pos);
        free(mesh->b[s].nrm);
        free(mesh->b[s].idx);
    }
    free(mesh);
}

static int valid(const fc_mesh *m, int slot) { return m && slot >= 0 && slot < FC_SLOT_COUNT; }

uint32_t fc_mesh_vertex_count(const fc_mesh *mesh, int slot) { return valid(mesh, slot) ? mesh->b[slot].vcount : 0; }
uint32_t fc_mesh_index_count(const fc_mesh *mesh, int slot) { return valid(mesh, slot) ? mesh->b[slot].icount : 0; }
const float *fc_mesh_positions(const fc_mesh *mesh, int slot) { return valid(mesh, slot) ? mesh->b[slot].pos : NULL; }
const float *fc_mesh_normals(const fc_mesh *mesh, int slot) { return valid(mesh, slot) ? mesh->b[slot].nrm : NULL; }
const uint32_t *fc_mesh_indices(const fc_mesh *mesh, int slot) { return valid(mesh, slot) ? mesh->b[slot].idx : NULL; }

uint32_t fc_mesh_triangle_total(const fc_mesh *mesh) {
    uint32_t t = 0;
    if (!mesh) return 0;
    for (int s = 0; s < FC_SLOT_COUNT; s++) t += mesh->b[s].icount / 3;
    return t;
}

int fc_mesh_bounds(const fc_mesh *mesh, int slot, float lo[3], float hi[3]) {
    int any = 0;
    if (!mesh) return 0;
    for (int s = 0; s < FC_SLOT_COUNT; s++) {
        if (slot >= 0 && s != slot) continue;
        const batch *b = &mesh->b[s];
        for (uint32_t i = 0; i < b->vcount; i++) {
            for (int k = 0; k < 3; k++) {
                float v = b->pos[3 * i + k];
                if (!any || v < lo[k]) lo[k] = v;
                if (!any || v > hi[k]) hi[k] = v;
            }
            any = 1;
        }
    }
    return any;
}

static int reserve(batch *b, uint32_t verts, uint32_t idx) {
    if (b->vcount + verts > b->vcap) {
        uint32_t cap = b->vcap ? b->vcap : 256;
        while (cap < b->vcount + verts) cap *= 2;
        float *p = (float *)realloc(b->pos, (size_t)cap * 3 * sizeof(float));
        if (!p) return 0;
        b->pos = p;
        float *n = (float *)realloc(b->nrm, (size_t)cap * 3 * sizeof(float));
        if (!n) return 0;
        b->nrm = n;
        b->vcap = cap;
    }
    if (b->icount + idx > b->icap) {
        uint32_t cap = b->icap ? b->icap : 384;
        while (cap < b->icount + idx) cap *= 2;
        uint32_t *i = (uint32_t *)realloc(b->idx, (size_t)cap * sizeof(uint32_t));
        if (!i) return 0;
        b->idx = i;
        b->icap = cap;
    }
    return 1;
}

static uint32_t vertex(batch *b, v3 p, v3 n) {
    uint32_t i = b->vcount++;
    b->pos[3 * i] = p.x; b->pos[3 * i + 1] = p.y; b->pos[3 * i + 2] = p.z;
    b->nrm[3 * i] = n.x; b->nrm[3 * i + 1] = n.y; b->nrm[3 * i + 2] = n.z;
    return i;
}

void tri_smooth(fc_mesh *m, int slot, v3 a, v3 b, v3 c, v3 na, v3 nb, v3 nc) {
    if (!valid(m, slot)) return;
    v3 g = cross(sub(b, a), sub(c, a));
    if (dot(g, g) < 1e-14f) return;
    batch *bt = &m->b[slot];
    if (!reserve(bt, 3, 3)) return;
    v3 avg = add(na, add(nb, nc));
    if (dot(g, avg) < 0) { v3 t = b; b = c; c = t; v3 tn = nb; nb = nc; nc = tn; }
    uint32_t ia = vertex(bt, a, norm(na)), ib = vertex(bt, b, norm(nb)), ic = vertex(bt, c, norm(nc));
    bt->idx[bt->icount++] = ia; bt->idx[bt->icount++] = ib; bt->idx[bt->icount++] = ic;
}

void tri_n(fc_mesh *m, int slot, v3 a, v3 b, v3 c, v3 n) {
    v3 g = cross(sub(b, a), sub(c, a));
    if (dot(n, n) < 1e-12f) n = g;
    n = norm(n);
    tri_smooth(m, slot, a, b, c, n, n, n);
}

void tri(fc_mesh *m, int slot, v3 a, v3 b, v3 c) { tri_n(m, slot, a, b, c, V3(0, 0, 0)); }

void quad(fc_mesh *m, int slot, v3 a, v3 b, v3 c, v3 d, v3 n) {
    if (dot(n, n) < 1e-12f) n = cross(sub(c, a), sub(d, b));
    tri_n(m, slot, a, b, c, n);
    tri_n(m, slot, a, c, d, n);
}

void quad2(fc_mesh *m, int slot, v3 a, v3 b, v3 c, v3 d) {
    v3 n = cross(sub(c, a), sub(d, b));
    quad(m, slot, a, b, c, d, n);
    quad(m, slot, a, b, c, d, scale(n, -1));
}

void mesh_flip_z_since(fc_mesh *m, const uint32_t *vertices, const uint32_t *indices) {
    if (!m) return;
    for (int s = 0; s < FC_SLOT_COUNT; s++) {
        batch *b = &m->b[s];
        for (uint32_t i = vertices[s]; i < b->vcount; i++) {
            b->pos[3 * i + 2] = -b->pos[3 * i + 2];
            b->nrm[3 * i + 2] = -b->nrm[3 * i + 2];
        }
        for (uint32_t t = indices[s]; t + 2 < b->icount; t += 3) {
            uint32_t k = b->idx[t + 1];
            b->idx[t + 1] = b->idx[t + 2];
            b->idx[t + 2] = k;
        }
    }
}

void mesh_flip_z(fc_mesh *m) {
    if (!m) return;
    for (int s = 0; s < FC_SLOT_COUNT; s++) {
        batch *b = &m->b[s];
        for (uint32_t i = 0; i < b->vcount; i++) {
            b->pos[3 * i + 2] = -b->pos[3 * i + 2];
            b->nrm[3 * i + 2] = -b->nrm[3 * i + 2];
        }
        for (uint32_t t = 0; t + 2 < b->icount; t += 3) {
            uint32_t k = b->idx[t + 1];
            b->idx[t + 1] = b->idx[t + 2];
            b->idx[t + 2] = k;
        }
    }
}

// MARK: Helpers

frame3 frame_heading(v3 origin, float turns) {
    float a = turns * (float)FC_TAU;
    frame3 f;
    f.o = origin;
    f.z = V3(sinf(a), 0, cosf(a));
    f.y = V3(0, 1, 0);
    f.x = cross(f.y, f.z);
    return f;
}

float fc_hash01(int a, int b, int c) {
    uint32_t h = 2166136261u;
    int v[3] = {a, b, c};
    for (int i = 0; i < 3; i++) {
        uint32_t x = (uint32_t)v[i];
        for (int k = 0; k < 4; k++) { h ^= (x >> (8 * k)) & 0xFF; h *= 16777619u; }
    }
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
    return (float)(h >> 8) / 16777216.0f;
}

// MARK: Solids

void box(fc_mesh *m, int slot, v3 c, v3 ax, v3 ay, v3 az, float hx, float hy, float hz) {
    v3 X = scale(ax, hx), Y = scale(ay, hy), Z = scale(az, hz);
    v3 p[8];
    for (int i = 0; i < 8; i++) {
        v3 q = c;
        q = add(q, scale(X, (i & 1) ? 1.0f : -1.0f));
        q = add(q, scale(Y, (i & 2) ? 1.0f : -1.0f));
        q = add(q, scale(Z, (i & 4) ? 1.0f : -1.0f));
        p[i] = q;
    }
    quad(m, slot, p[1], p[3], p[7], p[5], ax);
    quad(m, slot, p[0], p[4], p[6], p[2], scale(ax, -1));
    quad(m, slot, p[2], p[6], p[7], p[3], ay);
    quad(m, slot, p[0], p[1], p[5], p[4], scale(ay, -1));
    quad(m, slot, p[4], p[5], p[7], p[6], az);
    quad(m, slot, p[0], p[2], p[3], p[1], scale(az, -1));
}

void box_aa(fc_mesh *m, int slot, v3 lo, v3 hi) {
    v3 c = scale(add(lo, hi), 0.5f);
    box(m, slot, c, V3(1, 0, 0), V3(0, 1, 0), V3(0, 0, 1), (hi.x - lo.x) / 2, (hi.y - lo.y) / 2, (hi.z - lo.z) / 2);
}

void beam(fc_mesh *m, int slot, v3 p0, v3 p1, float width, float height, v3 up) {
    v3 d = sub(p1, p0);
    float l = len(d);
    if (l < 1e-6f) return;
    v3 az = scale(d, 1.0f / l);
    v3 ay = sub(up, scale(az, dot(up, az)));
    if (len(ay) < 1e-5f) {
        v3 alt = fabsf(az.y) < 0.9f ? V3(0, 1, 0) : V3(1, 0, 0);
        ay = sub(alt, scale(az, dot(alt, az)));
    }
    ay = norm(ay);
    v3 ax = norm(cross(ay, az));
    box(m, slot, scale(add(p0, p1), 0.5f), ax, ay, az, width / 2, height / 2, l / 2);
}

void tube(fc_mesh *m, int slot, v3 p0, v3 p1, float r0, float r1, int segments, int caps) {
    v3 d = sub(p1, p0);
    float l = len(d);
    if (l < 1e-6f || segments < 3) return;
    v3 az = scale(d, 1.0f / l);
    v3 ref = fabsf(az.y) < 0.9f ? V3(0, 1, 0) : V3(1, 0, 0);
    v3 ax = norm(cross(ref, az)), ay = cross(az, ax);
    float slope = (r0 - r1) / l;
    for (int i = 0; i < segments; i++) {
        float a0 = (float)FC_TAU * i / segments, a1 = (float)FC_TAU * (i + 1) / segments;
        v3 u0 = add(scale(ax, cosf(a0)), scale(ay, sinf(a0))), u1 = add(scale(ax, cosf(a1)), scale(ay, sinf(a1)));
        v3 n0 = norm(add(u0, scale(az, slope))), n1 = norm(add(u1, scale(az, slope)));
        v3 a = madd(p0, u0, r0), b = madd(p0, u1, r0), c = madd(p1, u1, r1), e = madd(p1, u0, r1);
        tri_smooth(m, slot, a, b, c, n0, n1, n1);
        tri_smooth(m, slot, a, c, e, n0, n1, n0);
        if (caps) {
            tri_n(m, slot, p0, b, a, scale(az, -1));
            tri_n(m, slot, p1, e, c, az);
        }
    }
}

static float cross2(v2 a, v2 b, v2 c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }

int triangulate(const v2 *pts, int n, int *out) {
    if (n < 3) return 0;
    int *idx = (int *)malloc((size_t)n * sizeof(int));
    if (!idx) return 0;
    float area = 0;
    for (int i = 0; i < n; i++) { v2 a = pts[i], b = pts[(i + 1) % n]; area += a.x * b.y - b.x * a.y; }
    for (int i = 0; i < n; i++) idx[i] = area >= 0 ? i : n - 1 - i;
    int count = n, written = 0, guard = 0;
    while (count > 3 && guard++ < 4 * n * n) {
        int found = 0;
        for (int i = 0; i < count; i++) {
            int ia = idx[(i + count - 1) % count], ib = idx[i], ic = idx[(i + 1) % count];
            v2 a = pts[ia], b = pts[ib], c = pts[ic];
            if (cross2(a, b, c) <= 1e-12f) continue;
            int inside = 0;
            for (int k = 0; k < count && !inside; k++) {
                int ip = idx[k];
                if (ip == ia || ip == ib || ip == ic) continue;
                v2 p = pts[ip];
                if (cross2(a, b, p) >= 0 && cross2(b, c, p) >= 0 && cross2(c, a, p) >= 0) inside = 1;
            }
            if (inside) continue;
            out[written++] = ia; out[written++] = ib; out[written++] = ic;
            for (int k = i; k < count - 1; k++) idx[k] = idx[k + 1];
            count--;
            found = 1;
            break;
        }
        if (!found) break;
    }
    if (count == 3) { out[written++] = idx[0]; out[written++] = idx[1]; out[written++] = idx[2]; }
    free(idx);
    return written / 3;
}

void polygon(fc_mesh *m, int slot, frame3 f, const v2 *pts, int n) {
    if (n < 3) return;
    int *t = (int *)malloc((size_t)(3 * n) * sizeof(int));
    if (!t) return;
    int k = triangulate(pts, n, t);
    for (int i = 0; i < k; i++) {
        v2 a = pts[t[3 * i]], b = pts[t[3 * i + 1]], c = pts[t[3 * i + 2]];
        tri_n(m, slot, frame_point(f, V3(a.x, a.y, 0)), frame_point(f, V3(b.x, b.y, 0)), frame_point(f, V3(c.x, c.y, 0)), f.z);
    }
    free(t);
}

void prism(fc_mesh *m, int slot, frame3 f, const v2 *pts, int n, float depth) {
    if (n < 3) return;
    frame3 top = f;
    top.o = madd(f.o, f.z, depth);
    polygon(m, slot, top, pts, n);
    // The base faces the other way: the same triangles with the normal reversed.
    int *t = (int *)malloc((size_t)(3 * n) * sizeof(int));
    if (t) {
        int k = triangulate(pts, n, t);
        v3 down = scale(f.z, -1);
        for (int i = 0; i < k; i++) {
            v2 a = pts[t[3 * i]], b = pts[t[3 * i + 1]], c = pts[t[3 * i + 2]];
            tri_n(m, slot, frame_point(f, V3(a.x, a.y, 0)), frame_point(f, V3(b.x, b.y, 0)), frame_point(f, V3(c.x, c.y, 0)), down);
        }
        free(t);
    }
    float area = 0;
    for (int i = 0; i < n; i++) { v2 a = pts[i], b = pts[(i + 1) % n]; area += a.x * b.y - b.x * a.y; }
    for (int i = 0; i < n; i++) {
        v2 a = pts[i], b = pts[(i + 1) % n];
        v3 e = frame_dir(f, V3(b.x - a.x, b.y - a.y, 0));
        v3 out = cross(e, f.z);
        if (area < 0) out = scale(out, -1);
        v3 p0 = frame_point(f, V3(a.x, a.y, 0)), p1 = frame_point(f, V3(b.x, b.y, 0));
        quad(m, slot, p0, p1, madd(p1, f.z, depth), madd(p0, f.z, depth), out);
    }
}

void lathe(fc_mesh *m, int slot, frame3 f, const v2 *profile, int n, int segments, float a0, float a1) {
    if (n < 2 || segments < 3) return;
    for (int s = 0; s < segments; s++) {
        float t0 = a0 + (a1 - a0) * s / segments, t1 = a0 + (a1 - a0) * (s + 1) / segments;
        v3 d0 = add(scale(f.x, cosf(t0)), scale(f.z, sinf(t0))), d1 = add(scale(f.x, cosf(t1)), scale(f.z, sinf(t1)));
        for (int i = 0; i + 1 < n; i++) {
            v2 p = profile[i], q = profile[i + 1];
            v3 a = add(f.o, add(scale(d0, p.x), scale(f.y, p.y))), b = add(f.o, add(scale(d1, p.x), scale(f.y, p.y)));
            v3 c = add(f.o, add(scale(d1, q.x), scale(f.y, q.y))), e = add(f.o, add(scale(d0, q.x), scale(f.y, q.y)));
            // Profile normal: perpendicular to the profile tangent, pointing away from the axis.
            float tx = q.x - p.x, ty = q.y - p.y;
            float nx = ty, ny = -tx;
            float l = sqrtf(nx * nx + ny * ny);
            if (l < 1e-9f) continue;
            nx /= l; ny /= l;
            v3 n0 = add(scale(d0, nx), scale(f.y, ny)), n1 = add(scale(d1, nx), scale(f.y, ny));
            if (p.x < 1e-6f && q.x < 1e-6f) continue;
            tri_smooth(m, slot, a, b, c, n0, n1, n1);
            tri_smooth(m, slot, a, c, e, n0, n1, n0);
        }
    }
}

void ellipsoid(fc_mesh *m, int slot, frame3 f, v3 r, int rings, int segments) {
    if (rings < 2 || segments < 3) return;
    for (int i = 0; i < rings; i++) {
        float t0 = (float)M_PI * i / rings - (float)M_PI / 2, t1 = (float)M_PI * (i + 1) / rings - (float)M_PI / 2;
        for (int j = 0; j < segments; j++) {
            float p0 = (float)FC_TAU * j / segments, p1 = (float)FC_TAU * (j + 1) / segments;
            v3 u[4];
            float th[4] = {t0, t0, t1, t1}, ph[4] = {p0, p1, p1, p0};
            v3 pt[4], nn[4];
            for (int k = 0; k < 4; k++) {
                u[k] = V3(cosf(th[k]) * cosf(ph[k]), sinf(th[k]), cosf(th[k]) * sinf(ph[k]));
                v3 local = V3(u[k].x * r.x, u[k].y * r.y, u[k].z * r.z);
                pt[k] = frame_point(f, local);
                v3 ln = V3(u[k].x / (r.x > 1e-6f ? r.x : 1e-6f), u[k].y / (r.y > 1e-6f ? r.y : 1e-6f), u[k].z / (r.z > 1e-6f ? r.z : 1e-6f));
                nn[k] = norm(frame_dir(f, ln));
            }
            tri_smooth(m, slot, pt[0], pt[1], pt[2], nn[0], nn[1], nn[2]);
            tri_smooth(m, slot, pt[0], pt[2], pt[3], nn[0], nn[2], nn[3]);
        }
    }
}

void loft(fc_mesh *m, int slot, const v3 *s, int nsec, int n, int closed) {
    if (nsec < 2 || n < 2) return;
    // Smooth normals from the grid's neighbours.
    v3 *nrm = (v3 *)calloc((size_t)(nsec * n), sizeof(v3));
    if (!nrm) return;
    int cols = closed ? n : n - 1;
    for (int i = 0; i + 1 < nsec; i++) {
        for (int j = 0; j < cols; j++) {
            int j1 = (j + 1) % n;
            v3 a = s[i * n + j], b = s[i * n + j1], c = s[(i + 1) * n + j1], d = s[(i + 1) * n + j];
            v3 g = cross(sub(c, a), sub(d, b));
            nrm[i * n + j] = add(nrm[i * n + j], g); nrm[i * n + j1] = add(nrm[i * n + j1], g);
            nrm[(i + 1) * n + j1] = add(nrm[(i + 1) * n + j1], g); nrm[(i + 1) * n + j] = add(nrm[(i + 1) * n + j], g);
        }
    }
    for (int i = 0; i + 1 < nsec; i++) {
        for (int j = 0; j < cols; j++) {
            int j1 = (j + 1) % n;
            int ia = i * n + j, ib = i * n + j1, ic = (i + 1) * n + j1, id = (i + 1) * n + j;
            tri_smooth(m, slot, s[ia], s[ib], s[ic], nrm[ia], nrm[ib], nrm[ic]);
            tri_smooth(m, slot, s[ia], s[ic], s[id], nrm[ia], nrm[ic], nrm[id]);
        }
    }
    free(nrm);
}

// MARK: Splitting a slot by a field

static v3 vat(const batch *b, uint32_t i) { return V3(b->pos[3 * i], b->pos[3 * i + 1], b->pos[3 * i + 2]); }
static v3 nat(const batch *b, uint32_t i) { return V3(b->nrm[3 * i], b->nrm[3 * i + 1], b->nrm[3 * i + 2]); }

/// Re-emit every triangle of `slot`: the part where field > 0 goes to `inside`, the rest stays in `slot`. Triangles
/// that cross the zero level are cut along it (linear on each edge), so boundaries follow the field, not the mesh.
void mesh_split_slot(fc_mesh *m, int slot, int inside, float (*field)(v3 p, const void *ctx), const void *ctx) {
    if (!m || slot < 0 || slot >= FC_SLOT_COUNT || inside < 0 || inside >= FC_SLOT_COUNT || slot == inside) return;
    batch old = m->b[slot];
    uint32_t nt = old.icount / 3;
    // Take the slot's arrays and start it empty; the copies are freed at the end.
    m->b[slot].pos = NULL; m->b[slot].nrm = NULL; m->b[slot].idx = NULL;
    m->b[slot].vcount = m->b[slot].vcap = m->b[slot].icount = m->b[slot].icap = 0;
    for (uint32_t t = 0; t < nt; t++) {
        uint32_t ia = old.idx[3 * t], ib = old.idx[3 * t + 1], ic = old.idx[3 * t + 2];
        v3 p[3] = {vat(&old, ia), vat(&old, ib), vat(&old, ic)};
        v3 n[3] = {nat(&old, ia), nat(&old, ib), nat(&old, ic)};
        float f[3] = {field(p[0], ctx), field(p[1], ctx), field(p[2], ctx)};
        int pos = (f[0] > 0) + (f[1] > 0) + (f[2] > 0);
        if (pos == 0 || pos == 3) {
            tri_smooth(m, pos ? inside : slot, p[0], p[1], p[2], n[0], n[1], n[2]);
            continue;
        }
        // Rotate so vertex 0 is the odd one out.
        int odd = 0;
        for (int k = 0; k < 3; k++) {
            int sk = f[k] > 0, s1 = f[(k + 1) % 3] > 0, s2 = f[(k + 2) % 3] > 0;
            if (sk != s1 && sk != s2) odd = k;
        }
        v3 a = p[odd], b = p[(odd + 1) % 3], cc = p[(odd + 2) % 3];
        v3 na = n[odd], nb = n[(odd + 1) % 3], nc = n[(odd + 2) % 3];
        float fa = f[odd], fb = f[(odd + 1) % 3], fc = f[(odd + 2) % 3];
        float tb = fa / (fa - fb), tc = fa / (fa - fc);
        v3 ab = lerp3(a, b, tb), ac = lerp3(a, cc, tc);
        v3 nab = norm(lerp3(na, nb, tb)), nac = norm(lerp3(na, nc, tc));
        int sideA = fa > 0 ? inside : slot, sideB = fa > 0 ? slot : inside;
        tri_smooth(m, sideA, a, ab, ac, na, nab, nac);
        tri_smooth(m, sideB, ab, b, cc, nab, nb, nc);
        tri_smooth(m, sideB, ab, cc, ac, nab, nc, nac);
    }
    free(old.pos); free(old.nrm); free(old.idx);
}
