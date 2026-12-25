/*
 * Whaley portable core -- the dust particle system (see wy_particles.c).
 */
#ifndef WY_PARTICLES_H
#define WY_PARTICLES_H

#include "wy_internal.h"

typedef struct wy_particles wy_particles;

/* One drawn particle: the corners of its square in the emitter's space and
 * the vertex colour the original hands to OpenGL (already multiplied by the
 * particle's alpha), plus the colour before that multiplication. */
typedef struct {
	float x0, y0, x1, y1;
	uint8_t r, g, b, a;
	uint8_t straight_r, straight_g, straight_b;
} wy_pquad;

wn *wy_particle_dust_new(whaley *g);                 /* +[ParticleDust node] */
void wy_particles_set_auto_remove(wn *n, bool v);    /* emitter.autoRemoveOnFinish = v */
int wy_particles_quads(const wn *n, const wy_pquad **quads);

typedef struct {
	unsigned long particleCount;
	bool active;
	float elapsed, emitCounter;
	uint64_t digest;                      /* every live particle, bit for bit, folded into one number */
	double sumX, sumY, sumLife;
} wy_particles_info;

void wy_particles_info_get(const wn *n, wy_particles_info *info);

#endif
