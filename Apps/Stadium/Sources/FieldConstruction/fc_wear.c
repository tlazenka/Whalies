// Worn artificial turf (chapter 15): each grounded wheel brushes the pile flat along its travel; repeated passes
// expose the woven backing inside a broken fringe of fibres. The accepted wear grid decides where and how much;
// this only draws it. Built in stadium coordinates, emitted in scene ones, between the pile and the markings.

#include "fc_internal.h"

static float jitter(uint32_t seed, int k) { return fc_hash01((int)(seed & 0x7fffffff), k, 17); }

// Join neighbouring impressions right up to their shared edge. Clip just the exposed
// corners so a long run reads as a tyre track instead of a string of separate dots.
static void track_cell(fc_mesh *m, const fc_wear_cell *c, int slot, float y, v2 centre) {
    const float h = c->half;
    const v3 up = V3(0, 1, 0);
    v3 p[8];
    int n = 0;
    for (int k = 0; k < 4; k++) {
        int sx = k == 0 || k == 3 ? -1 : 1, sz = k < 2 ? -1 : 1;
        int edges = (sx < 0 ? 1 : 2) | (sz < 0 ? 4 : 8);
        v3 corner = V3(c->x + sx * h, y, c->z + sz * h);
        if (!(c->open & edges)) {
            p[n++] = corner;
            continue;
        }
        float cut = h * (0.18f + 0.42f * jitter(c->seed, k));
        v3 a = V3(corner.x, y, corner.z - sz * cut), b = V3(corner.x - sx * cut, y, corner.z);
        p[n++] = sx == sz ? a : b;
        p[n++] = sx == sz ? b : a;
    }
    for (int k = 1; k + 1 < n; k++) tri_n(m, slot, p[0], p[k], p[k + 1], up);

    // A tapered streak following the ring tangent. On exposed backing the remaining
    // fibres run across it. All strokes stay inside the cell and below the next layer.
    v3 tangent = V3(c->z - centre.y, 0, centre.x - c->x);
    v3 along = len(tangent) > 1e-6f ? norm(tangent) : V3(1, 0, 0);
    v3 across = cross(along, up);
    v3 mid = V3(c->x, y + 0.0007f, c->z);
    if (c->stage == 3) {
        for (int side = -1; side <= 1; side += 2) {
            v3 root = madd(mid, along, side * 0.34f * h);
            v3 end = madd(root, across, -0.65f * h);
            tri_n(m, FC_SLOT_FRINGE, madd(end, along, -0.09f * h), madd(end, along, 0.09f * h),
                  madd(root, across, 0.65f * h), up);
        }
    } else {
        int paint = c->stage == 1 ? FC_SLOT_WEAR_FLAT : FC_SLOT_WEAR_BRUSHED;
        mid = madd(mid, across, h * (jitter(c->seed, 5) - 0.5f) * 0.52f);
        v3 root = madd(mid, along, -0.63f * h);
        tri_n(m, paint, madd(root, across, -0.14f * h), madd(root, across, 0.14f * h), madd(mid, along, 0.72f * h), up);
    }
}

void fc_build_wear(fc_mesh *mesh, const fc_params *params, const fc_wear_cell *cells, int count) {
    if (!mesh || !cells || count <= 0) return;
    float base = (float)P(params, "wear.height", 0.012);
    int field = P(params, "wear.fieldFinish", 0) > 0.5;
    v2 centre = V2((float)P(params, "field.cx", 0), (float)P(params, "field.cz", 45));
    for (int i = 0; i < count; i++) {
        const fc_wear_cell *c = &cells[i];
        if (c->stage < 1 || c->stage > 3) continue;
        float h = c->half;
        int slot = c->stage == 1 ? FC_SLOT_WEAR_BRUSHED : c->stage == 2 ? FC_SLOT_WEAR_FLAT : FC_SLOT_BACKING;
        float y = base + 0.0015f * c->stage;
        if (field) {
            track_cell(mesh, c, slot, y, centre);
        } else {
            // The original study's slightly irregular octagon.
            v2 pts[8];
            for (int k = 0; k < 8; k++) {
                float a = (float)FC_TAU * (k + 0.5f) / 8;
                float r = h * (1.18f + 0.10f * (jitter(c->seed, k) - 0.5f));
                float cx = cosf(a), cz = sinf(a);
                // Square-ish: push the octagon's points out toward the cell's corners.
                float m = fmaxf(fabsf(cx), fabsf(cz));
                pts[k] = V2(c->x + cx / m * r * 0.92f, c->z + cz / m * r * 0.92f);
            }
            if (c->stage == 3) {
                // Backing sits a little inside its cell so the fringe can stand on the edge.
                for (int k = 0; k < 8; k++) pts[k] = V2(c->x + (pts[k].x - c->x) * 0.86f, c->z + (pts[k].y - c->z) * 0.86f);
            }
            for (int k = 1; k + 1 < 8; k++)
                tri_n(mesh, slot, V3(pts[0].x, y, pts[0].y), V3(pts[k].x, y, pts[k].y), V3(pts[k + 1].x, y, pts[k + 1].y), V3(0, 1, 0));
        }
        if (c->stage != 3 || !c->open) continue;
        // A broken fringe: short leaning tufts along every side that borders less worn turf.
        for (int side = 0; side < 4; side++) {
            if (!(c->open & (1 << side))) continue;
            float nx = side == 0 ? -1.0f : side == 1 ? 1.0f : 0.0f, nz = side == 2 ? -1.0f : side == 3 ? 1.0f : 0.0f;
            float tx = -nz, tz = nx;
            int tufts = 5;
            for (int k = 0; k < tufts; k++) {
                float j = jitter(c->seed, 20 + side * 8 + k);
                if (j < 0.28f) continue;                       // broken: some tufts are gone
                float along = (k + 0.5f) / tufts * 2 - 1;
                float ox = c->x + nx * h * 0.86f + tx * along * h * 0.9f, oz = c->z + nz * h * 0.86f + tz * along * h * 0.9f;
                float len = h * (0.35f + 0.45f * j), w = h * 0.09f;
                v3 a = V3(ox - tx * w, y + 0.0005f, oz - tz * w), b = V3(ox + tx * w, y + 0.0005f, oz + tz * w);
                v3 tip = V3(ox - nx * len * 0.6f + tx * (j - 0.5f) * w * 3, y + 0.004f + 0.006f * j, oz - nz * len * 0.6f + tz * (j - 0.5f) * w * 3);
                tri_n(mesh, FC_SLOT_FRINGE, a, b, tip, V3(0, 1, 0));
            }
        }
    }
    mesh_flip_z(mesh);
}
