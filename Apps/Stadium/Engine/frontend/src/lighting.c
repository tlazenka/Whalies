// Orthographic shadow map for the fixed afternoon sun. Store the highest obstruction on
// each ray through the field plane. Static meshes sample it once, moving shadows once
// per subject. The software renderer and WebGL use the same lighting.

#include "internal.h"
#include "rlgl.h"

#include <stdint.h>
#include <stdlib.h>

enum { SIDE = 1024, SAMPLES_PER_METRE = 5 };

struct fe_daylight {
    float dx, dz;
    uint16_t height[SIDE][SIDE]; // centimetres
};

static sc_v3f project(const fe_daylight *day, const float p[3]) {
    return sc_v3f_make(SIDE / 2 + (p[0] - day->dx * p[1]) * SAMPLES_PER_METRE, p[1],
                       SIDE / 2 + (p[2] + 45 - day->dz * p[1]) * SAMPLES_PER_METRE);
}

static void cast_triangle(fe_daylight *day, sc_v3f a, sc_v3f b, sc_v3f c) {
    if (a.y < 0.4f && b.y < 0.4f && c.y < 0.4f) {
        return;
    }
    float bx = b.x - a.x, bz = b.z - a.z, cx = c.x - a.x, cz = c.z - a.z;
    float det = bx * cz - bz * cx;
    if (fabsf(det) < 1e-5f) {
        return;
    }
    float x0 = fmaxf(0, ceilf(fminf(a.x, fminf(b.x, c.x)))), x1 = fminf(SIDE - 1, fmaxf(a.x, fmaxf(b.x, c.x)));
    float z0 = fmaxf(0, ceilf(fminf(a.z, fminf(b.z, c.z)))), z1 = fminf(SIDE - 1, fmaxf(a.z, fmaxf(b.z, c.z)));
    if (x0 > x1 || z0 > z1) {
        return;
    }
    for (int z = (int)z0; z <= z1; z++) {
        for (int x = (int)x0; x <= x1; x++) {
            float u = ((x - a.x) * cz - (z - a.z) * cx) / det;
            float v = ((z - a.z) * bx - (x - a.x) * bz) / det;
            if (u >= 0 && v >= 0 && u + v <= 1) {
                float h = 100 * (a.y + u * (b.y - a.y) + v * (c.y - a.y));
                if (h > day->height[z][x]) {
                    day->height[z][x] = (uint16_t)fminf(h + 0.5f, UINT16_MAX);
                }
            }
        }
    }
}

static void cast_art(fe_daylight *day, const fe_art *art) {
    for (int k = 0; k < art->mesh_count; k++) {
        const fe_mesh *part = &art->meshes[k];
        if (part->alpha < 1) {
            continue; // Light passes through the glazed concourse.
        }
        const Mesh *m = &part->mesh;
        for (int i = 0; i < m->triangleCount; i++) {
            const unsigned short *tri = m->indices + 3 * i;
            cast_triangle(day, project(day, m->vertices + 3 * tri[0]), project(day, m->vertices + 3 * tri[1]),
                          project(day, m->vertices + 3 * tri[2]));
        }
    }
}

fe_daylight *fe_daylight_make(sc_v3f sun, const fe_art *venue, const fe_art *board) {
    fe_daylight *day = calloc(1, sizeof *day);
    if (day) {
        day->dx = sun.x / sun.y;
        day->dz = sun.z / sun.y;
        cast_art(day, venue);
        cast_art(day, board);
    }
    return day;
}

float fe_shade_at(const fe_daylight *day, const float p[3]) {
    if (!day) {
        return 0;
    }
    sc_v3f q = project(day, p);
    if (!(q.x >= 1 && q.z >= 1 && q.x < SIDE - 2 && q.z < SIDE - 2)) {
        return 0;
    }
    // Feather the penumbra, giving the central sample the most weight. Bias by 45 cm so
    // a roof or tread does not cast a jagged shadow across its own surface.
    int x = (int)(q.x + 0.5f), z = (int)(q.z + 0.5f), weight = 0;
    for (int j = -1; j <= 1; j++) {
        for (int i = -1; i <= 1; i++) {
            if (day->height[z + j][x + i] > q.y * 100 + 45) {
                weight += (i ? 1 : 2) * (j ? 1 : 2);
            }
        }
    }
    return weight / 16.0f;
}

void fe_shade_mesh(const fe_daylight *day, Mesh *mesh) {
    if (!day) {
        return;
    }
    for (int v = 0; v < mesh->vertexCount; v++) {
        const float *p = mesh->vertices + 3 * v;
        // Only the bowl receives this wash. The clubhouse inks and distant art keep their exact paints.
        if (p[0] * p[0] + (p[2] + 45) * (p[2] + 45) > 82 * 82) {
            continue;
        }
        float shade = fe_shade_at(day, p);
        // Warm highlights in the open and cooler, indirect skylight under the decks.
        const float tint[] = {1.08f - 0.41f * shade, 1.05f - 0.30f * shade, 1.0f - 0.14f * shade};
        for (int c = 0; c < 3; c++) {
            unsigned char *channel = mesh->colors + 4 * v + c;
            *channel = (unsigned char)fminf(255, *channel * tint[c] + 0.5f);
        }
    }
    UpdateMeshBuffer(*mesh, RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR, mesh->colors, mesh->vertexCount * 4, 0);
}

static void shadow_vertex(sc_v3f p, float alpha) {
    rlColor4ub(12, 36, 48, (unsigned char)(255 * alpha));
    rlVertex3f(p.x, p.y, p.z);
}

// Two concentric rings around the contact point give a dark core and feathered edge.
// Draw below the chalk and sample the mound profile at each vertex.
void fe_shadow(sc_v3f at, sc_v3f right, sc_v3f aft, float rx, float rz, float alpha) {
    static const float ring[][2] = {
        {1, 0}, {0.93f, 0.55f}, {0.71f, 0.88f}, {0, 1}, {-0.71f, 0.88f}, {-0.93f, 0.55f},
        {-1, 0}, {-0.93f, -0.55f}, {-0.71f, -0.88f}, {0, -1}, {0.71f, -0.88f}, {0.93f, -0.55f}
    };
    sc_v3f core[12], rim[12];
    float mid = 0.71f * alpha;
    for (int i = 0; i < 12; i++) {
        float x = rx * ring[i][0], z = rz * ring[i][1];
        float dx = x * right.x + z * aft.x, dz = x * right.z + z * aft.z;
        core[i] = sc_v3f_make(at.x + 0.53f * dx, at.y, at.z + 0.53f * dz);
        rim[i] = sc_v3f_make(at.x + dx, at.y, at.z + dz);
        core[i].y += sc_field_ground_height(core[i]);
        rim[i].y += sc_field_ground_height(rim[i]);
    }
    at.y += sc_field_ground_height(at);
    for (int i = 0; i < 12; i++) {
        int j = (i + 1) % 12;
        shadow_vertex(at, alpha);
        shadow_vertex(core[j], mid);
        shadow_vertex(core[i], mid);
        shadow_vertex(core[i], mid);
        shadow_vertex(core[j], mid);
        shadow_vertex(rim[j], 0);
        shadow_vertex(core[i], mid);
        shadow_vertex(rim[j], 0);
        shadow_vertex(rim[i], 0);
    }
}
