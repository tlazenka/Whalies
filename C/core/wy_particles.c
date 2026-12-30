/*
 * Whaley portable core -- the dust a popped title letter leaves.
 *
 * ParticleDust.m is a CCParticleExplosion (CCParticleExamples.m) with its
 * own numbers; underneath is CCParticleSystem.m in gravity mode, drawn by
 * CCParticleSystemQuad.m.  Only that one configuration is ported, but all
 * of what it computes is: the nineteen random() draws per particle, the
 * arithmetic in the precision the original uses for each field (the
 * particle's life and position in double, everything else in float), the
 * acceleration terms that are zero here, and the order in which dead
 * particles are overwritten by the last live one.
 */
#include "wy_particles.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {                          /* tCCParticle */
	wpt pos, startPos;
	float color[4], deltaColor[4];        /* ccColor4F */
	float size, deltaSize;
	float rotation, deltaRotation;
	double timeToLive;                    /* ccTime */
	wpt dir;                              /* mode.A */
	float radialAccel, tangentialAccel;
} wy_particle;

struct wy_particles {                     /* CCParticleSystem's instance variables */
	bool active;
	float duration, elapsed;
	wpt sourcePosition, posVar;
	float angle, angleVar;
	wpt gravity;                          /* _mode.A */
	float speed, speedVar;
	float tangentialAccel, tangentialAccelVar;
	float radialAccel, radialAccelVar;
	float startSize, startSizeVar, endSize, endSizeVar;
	float life, lifeVar;
	float startColor[4], startColorVar[4], endColor[4], endColorVar[4];
	float startSpin, startSpinVar, endSpin, endSpinVar;
	wy_particle *particles;
	unsigned long totalParticles, particleCount;
	float emissionRate, emitCounter;
	bool autoRemoveOnFinish;
	unsigned long particleIdx;
	wy_pquad *quads;                      /* CCParticleSystemQuad's _quads, as far as they are drawn */
};

#define kCCParticleStartSizeEqualToEndSize (-1)

/* CCRANDOM_MINUS1_1(): ((random() / (float)0x3fffffff) - 1.0f) */
static float random_minus1_1(whaley *g)
{
	return ((float)wy_random(g) / (float)0x3fffffff) - 1.0f;
}

/* clampf() */
static float clampf(float value, float min_inclusive, float max_inclusive)
{
	if (min_inclusive > max_inclusive) {
		float t = min_inclusive;
		min_inclusive = max_inclusive;
		max_inclusive = t;
	}
	return value < min_inclusive ? min_inclusive : value < max_inclusive ? value : max_inclusive;
}

/* ccpNormalize(): ccpMult(v, 1.0f / ccpLength(v)), with ccpLength's sqrtf */
static wpt ccp_normalize(wpt v)
{
	cgf length = (cgf)sqrtf((float)(v.x * v.x + v.y * v.y));
	cgf s = 1.0f / length;
	return wp(v.x * s, v.y * s);
}

/* -initParticle: */
static void init_particle(wn *self, wy_particles *ps, wy_particle *particle)
{
	whaley *g = self->g;

	/* timeToLive
	 * no negative life. prevent division by 0 */
	particle->timeToLive = ps->life + ps->lifeVar * random_minus1_1(g);
	particle->timeToLive = WY_MAX(0, particle->timeToLive);

	/* position */
	particle->pos.x = ps->sourcePosition.x + ps->posVar.x * random_minus1_1(g);
	particle->pos.y = ps->sourcePosition.y + ps->posVar.y * random_minus1_1(g);

	/* color */
	float start[4], end[4];
	for (int i = 0; i < 4; i++)
		start[i] = clampf(ps->startColor[i] + ps->startColorVar[i] * random_minus1_1(g), 0, 1);
	for (int i = 0; i < 4; i++)
		end[i] = clampf(ps->endColor[i] + ps->endColorVar[i] * random_minus1_1(g), 0, 1);
	for (int i = 0; i < 4; i++) {
		particle->color[i] = start[i];
		particle->deltaColor[i] = (float)((end[i] - start[i]) / particle->timeToLive);
	}

	/* size */
	float startS = ps->startSize + ps->startSizeVar * random_minus1_1(g);
	startS = WY_MAX(0, startS);           /* No negative value */
	particle->size = startS;
	if (ps->endSize == kCCParticleStartSizeEqualToEndSize) {
		particle->deltaSize = 0;
	} else {
		float endS = ps->endSize + ps->endSizeVar * random_minus1_1(g);
		endS = WY_MAX(0, endS);           /* No negative values */
		particle->deltaSize = (float)((endS - startS) / particle->timeToLive);
	}

	/* rotation */
	float startA = ps->startSpin + ps->startSpinVar * random_minus1_1(g);
	float endA = ps->endSpin + ps->endSpinVar * random_minus1_1(g);
	particle->rotation = startA;
	particle->deltaRotation = (float)((endA - startA) / particle->timeToLive);

	/* position: kCCPositionTypeFree */
	particle->startPos = wy_convert_to_world_space(self, wp(0, 0));

	/* direction */
	float a = (ps->angle + ps->angleVar * random_minus1_1(g)) * 0.01745329252f;   /* CC_DEGREES_TO_RADIANS */

	/* Mode Gravity: A */
	{
		wpt v = wp(wy_cosf(a), wy_sinf(a));
		float s = ps->speed + ps->speedVar * random_minus1_1(g);

		/* direction */
		particle->dir = wp(v.x * s, v.y * s);

		/* radial accel */
		particle->radialAccel = ps->radialAccel + ps->radialAccelVar * random_minus1_1(g);

		/* tangential accel */
		particle->tangentialAccel = ps->tangentialAccel + ps->tangentialAccelVar * random_minus1_1(g);
	}
}

/* -[CCParticleSystemQuad updateQuadWithParticle:newPosition:] */
static uint8_t gl_ubyte(float v)
{
	if (!(v > 0)) return 0;
	if (v >= 255) return 255;
	return (uint8_t)v;
}

static void update_quad(wy_particles *ps, const wy_particle *p, wpt newPos)
{
	wy_pquad *quad = &ps->quads[ps->particleIdx];
	/* _opacityModifyRGB is on: setting the (premultiplied) dust texture
	 * turned it on before the blend function became additive */
	quad->r = gl_ubyte(p->color[0] * p->color[3] * 255);
	quad->g = gl_ubyte(p->color[1] * p->color[3] * 255);
	quad->b = gl_ubyte(p->color[2] * p->color[3] * 255);
	quad->a = gl_ubyte(p->color[3] * 255);
	quad->straight_r = gl_ubyte(p->color[0] * 255);
	quad->straight_g = gl_ubyte(p->color[1] * 255);
	quad->straight_b = gl_ubyte(p->color[2] * 255);
	/* vertices (the particles of this game never rotate) */
	float size_2 = p->size / 2;
	quad->x0 = (float)(newPos.x - size_2);
	quad->y0 = (float)(newPos.y - size_2);
	quad->x1 = (float)(newPos.x + size_2);
	quad->y1 = (float)(newPos.y + size_2);
}

/* -stopSystem */
static void stop_system(wy_particles *ps)
{
	ps->active = false;
	ps->elapsed = ps->duration;
	ps->emitCounter = 0;
}

/* -update: */
static void particles_update(wn *self, double dt)
{
	wy_particles *ps = self->data;

	if (ps->active && ps->emissionRate) {
		float rate = 1.0f / ps->emissionRate;

		/* issue #1201, prevent bursts of particles, due to too high emitCounter */
		if (ps->particleCount < ps->totalParticles)
			ps->emitCounter = (float)(ps->emitCounter + dt);

		while (ps->particleCount < ps->totalParticles && ps->emitCounter > rate) {
			/* -addParticle */
			init_particle(self, ps, &ps->particles[ps->particleCount]);
			ps->particleCount++;
			ps->emitCounter -= rate;
		}

		ps->elapsed = (float)(ps->elapsed + dt);

		if (ps->duration != -1 && ps->duration < ps->elapsed)
			stop_system(ps);
	}

	ps->particleIdx = 0;

	/* kCCPositionTypeFree */
	wpt currentPosition = wy_convert_to_world_space(self, wp(0, 0));

	if (self->visible) {
		while (ps->particleIdx < ps->particleCount) {
			wy_particle *p = &ps->particles[ps->particleIdx];

			/* life */
			p->timeToLive -= dt;

			if (p->timeToLive > 0) {
				/* Mode A: gravity, direction, tangential accel & radial accel */
				wpt tmp, radial, tangential;

				radial = wp(0, 0);
				/* radial acceleration */
				if (p->pos.x || p->pos.y)
					radial = ccp_normalize(p->pos);

				tangential = radial;
				radial = wp(radial.x * p->radialAccel, radial.y * p->radialAccel);

				/* tangential acceleration */
				float newy = (float)tangential.x;
				tangential.x = -tangential.y;
				tangential.y = newy;
				tangential = wp(tangential.x * p->tangentialAccel, tangential.y * p->tangentialAccel);

				/* (gravity + radial + tangential) * dt */
				tmp = wp((radial.x + tangential.x) + ps->gravity.x, (radial.y + tangential.y) + ps->gravity.y);
				tmp = wp(tmp.x * dt, tmp.y * dt);
				p->dir = wp(p->dir.x + tmp.x, p->dir.y + tmp.y);
				tmp = wp(p->dir.x * dt, p->dir.y * dt);
				p->pos = wp(p->pos.x + tmp.x, p->pos.y + tmp.y);

				/* color */
				for (int i = 0; i < 4; i++)
					p->color[i] = (float)(p->color[i] + (p->deltaColor[i] * dt));

				/* size */
				p->size = (float)(p->size + (p->deltaSize * dt));
				p->size = WY_MAX(0, p->size);

				/* angle */
				p->rotation = (float)(p->rotation + (p->deltaRotation * dt));

				/* update values in quad */
				wpt diff = wp(currentPosition.x - p->startPos.x, currentPosition.y - p->startPos.y);
				wpt newPos = wp(p->pos.x - diff.x, p->pos.y - diff.y);
				update_quad(ps, p, newPos);

				/* update particle counter */
				ps->particleIdx++;
			} else {
				/* life < 0 */
				if (ps->particleIdx != ps->particleCount - 1)
					ps->particles[ps->particleIdx] = ps->particles[ps->particleCount - 1];

				ps->particleCount--;

				if (ps->particleCount == 0 && ps->autoRemoveOnFinish) {
					wy_unschedule_update(self);
					wy_remove_child(self->parent, self, true);
					return;
				}
			}
		}
	}
}

static void particles_free(wn *self)
{
	wy_particles *ps = self->data;
	if (!ps) return;
	wy_free(ps->particles);
	wy_free(ps->quads);
}

/* +[ParticleDust node] */
wn *wy_particle_dust_new(whaley *g)
{
	wn *n = wy_node_new(g, WN_PARTICLES);
	wy_particles *ps = wy_alloc(sizeof *ps);
	n->data = ps;
	n->on_free = particles_free;
	n->tex = -1;

	/* -[CCParticleSystem initWithTotalParticles:250] */
	ps->totalParticles = 250;
	ps->particles = wy_alloc(sizeof(wy_particle) * ps->totalParticles);
	ps->quads = wy_alloc(sizeof(wy_pquad) * ps->totalParticles);
	ps->active = true;
	ps->autoRemoveOnFinish = false;
	/* update after action in run! */
	wy_schedule_update(n, 1, particles_update);

	/* -[CCParticleExplosion initWithTotalParticles:] */
	ps->duration = 0.1f;
	ps->gravity = wp(0, 0);
	ps->speed = 70;
	ps->speedVar = 40;
	ps->radialAccel = 0;
	ps->radialAccelVar = 0;
	ps->tangentialAccel = 0;
	ps->tangentialAccelVar = 0;
	ps->angle = 90;
	ps->angleVar = 360;
	wy_set_position(n, wp(g->winSize.w / 2, g->winSize.h / 2));
	ps->posVar = wp(0, 0);
	ps->life = 5.0f;
	ps->lifeVar = 2;
	ps->startSize = 15.0f;
	ps->startSizeVar = 10.0f;
	ps->endSize = kCCParticleStartSizeEqualToEndSize;
	/* emits per second */
	ps->emissionRate = (float)ps->totalParticles / ps->duration;
	/* (colours, the fire.png texture the bundle does not contain, and the
	 * blend function are all replaced below) */

	/* -[ParticleDust init] */
	n->tex = WY_TEX_DUST;
	ps->life = (float)0.1;
	ps->lifeVar = 0.1f;
	ps->duration = 0.1f;
	ps->startSize = 5.0f;
	ps->startSizeVar = 1.0f;
	ps->endSize = 7.0f;
	for (int i = 0; i < 4; i++) {
		ps->startColor[i] = 1.0f;
		ps->startColorVar[i] = 0.0f;
		ps->endColor[i] = i == 3 ? 0.0f : 1.0f;
		ps->endColorVar[i] = 0.0f;
	}
	n->additive = true;                   /* self.blendAdditive = YES */
	return n;
}

void wy_particles_set_auto_remove(wn *n, bool v)
{
	wy_particles *ps = n->data;
	ps->autoRemoveOnFinish = v;
}

int wy_particles_quads(const wn *n, const wy_pquad **quads)
{
	const wy_particles *ps = n->data;
	*quads = ps->quads;
	return (int)ps->particleIdx;
}

/* ---- for the state dump: what the reference harness records of an emitter ---- */

static uint64_t fold_bits(uint64_t h, uint64_t bits, int nbytes)
{
	for (int i = 0; i < nbytes; i++) {
		h ^= (bits >> (8 * i)) & 0xff;
		h *= 1099511628211ULL;
	}
	return h;
}

static uint64_t fold_d(uint64_t h, double v)
{
	uint64_t b;
	if (v != v) return fold_bits(h, 0x7ff8000000000000ULL, 8);
	memcpy(&b, &v, 8);
	return fold_bits(h, b, 8);
}

static uint64_t fold_f(uint64_t h, float v)
{
	uint32_t b;
	if (v != v) return fold_bits(h, 0x7fc00000u, 4);
	memcpy(&b, &v, 4);
	return fold_bits(h, b, 4);
}

void wy_particles_info_get(const wn *n, wy_particles_info *info)
{
	const wy_particles *ps = n->data;
	uint64_t h = 14695981039346656037ULL;
	double sx = 0, sy = 0, st = 0;
	for (unsigned long i = 0; i < ps->particleCount; i++) {
		const wy_particle *q = &ps->particles[i];
		h = fold_d(h, q->pos.x); h = fold_d(h, q->pos.y);
		h = fold_d(h, q->startPos.x); h = fold_d(h, q->startPos.y);
		for (int k = 0; k < 4; k++) h = fold_f(h, q->color[k]);
		for (int k = 0; k < 4; k++) h = fold_f(h, q->deltaColor[k]);
		h = fold_f(h, q->size); h = fold_f(h, q->deltaSize);
		h = fold_f(h, q->rotation); h = fold_f(h, q->deltaRotation);
		h = fold_d(h, q->timeToLive);
		h = fold_d(h, q->dir.x); h = fold_d(h, q->dir.y);
		h = fold_f(h, q->radialAccel); h = fold_f(h, q->tangentialAccel);
		sx += q->pos.x; sy += q->pos.y; st += q->timeToLive;
	}
	info->particleCount = ps->particleCount;
	info->active = ps->active;
	info->elapsed = ps->elapsed;
	info->emitCounter = ps->emitCounter;
	info->digest = h;
	info->sumX = sx;
	info->sumY = sy;
	info->sumLife = st;
}
