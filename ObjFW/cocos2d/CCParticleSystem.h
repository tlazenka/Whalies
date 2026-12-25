/*
 * CCParticleSystem, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2009 Leonardo Kasperavičius, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
#import "CCNode.h"
#import "CCTexture2D.h"

enum {
	/** The Particle emitter lives forever */
	kCCParticleDurationInfinity = -1,

	/** The starting size of the particle is equal to the ending size */
	kCCParticleStartSizeEqualToEndSize = -1,
};

/** The values of each particle */
typedef struct tCCParticle {
	CCPoint		pos;
	CCPoint		startPos;

	ccColor4F	color;
	ccColor4F	deltaColor;

	float		size;
	float		deltaSize;

	float		rotation;
	float		deltaRotation;

	ccTime		timeToLive;

	CCPoint		dir;
	float		radialAccel;
	float		tangentialAccel;
} tCCParticle;

/** Particle System
 Attributes of a Particle System:
	- emmision rate of the particles
	- gravity
	- direction
	- speed +-  variance
	- tangential acceleration +- variance
	- radial acceleration +- variance
	- life +- life variance
	- start spin +- variance
	- end spin +- variance
	- start size +- variance
	- end size +- variance
	- start color +- variance
	- end color +- variance
	- texture

 This is cocos2d's CCParticleSystemQuad in "Gravity Mode", with particles that stay where they are when the emitter
 moves. Its "Radius Mode", files of the Particle Designer and batches are not here.
 */
@interface CCParticleSystem : CCNode
{
	// is the particle system active ?
	BOOL _active;
	// duration in seconds of the system. -1 is infinity
	float _duration;
	// time elapsed since the start of the system (in seconds)
	float _elapsed;

	// Position variance
	CCPoint _posVar;

	// The angle (direction) of the particles measured in degrees, and its variance
	float _angle, _angleVar;

	// gravity of the particles
	CCPoint _gravity;
	// The speed the particles will have, and its variance
	float _speed, _speedVar;
	// Tangential acceleration, and its variance
	float _tangentialAccel, _tangentialAccelVar;
	// Radial acceleration, and its variance
	float _radialAccel, _radialAccelVar;

	// size of the particles at the start and at the end, and their variances
	float _startSize, _startSizeVar;
	float _endSize, _endSizeVar;

	// How many seconds will the particle live, and its variance
	float _life, _lifeVar;

	// color of the particles at the start and at the end, and their variances
	ccColor4F _startColor, _startColorVar;
	ccColor4F _endColor, _endColorVar;

	// angle of the particles at the start and at the end, and their variances
	float _startSpin, _startSpinVar;
	float _endSpin, _endSpinVar;

	// Array of particles
	tCCParticle *_particles;
	// Maximum particles
	size_t _totalParticles;
	// Count of active particles
	size_t _particleCount;

	// How the last update left them, to be drawn
	struct ccParticleQuad {
		float left, bottom, right, top, rotation;
		ccColor4B color;
	} *_quads;
	size_t _quadCount;

	// How many particles can be emitted per second
	float _emissionRate;
	float _emitCounter;

	CCTexture2D *_texture;
	BOOL _blendAdditive;

	// Whether or not the node will be auto-removed when there are not particles
	BOOL _autoRemoveOnFinish;
}

/** Is the emitter active */
@property (nonatomic,readonly) BOOL active;
/** Quantity of particles that are being simulated at the moment, and what they are like */
@property (nonatomic,readonly) size_t particleCount;
@property (nonatomic,readonly) const tCCParticle *particles;
/** seconds since the start, and the part of a second for which particles are still owed */
@property (nonatomic,readonly) float elapsed, emitCounter;
/** the texture of every particle */
@property (nonatomic,readwrite,retain) CCTexture2D *texture;
/** whether or not the particles are using blend additive: see CCDrawList.h */
@property (nonatomic,readwrite) BOOL blendAdditive;
/** whether or not the node will be auto-removed when it has no particles left.
 By default it is NO.
 */
@property (nonatomic,readwrite) BOOL autoRemoveOnFinish;

//! Initializes a system with a fixed number of particles
-(id) initWithTotalParticles:(size_t) numberOfParticles;
//! stop emitting particles. Running particles will continue to run until they die
-(void) stopSystem;

//! called in every loop.
-(void) update: (ccTime) dt;

@end

//! An explosion particle system
@interface CCParticleExplosion : CCParticleSystem
@end
