/*
 * CCParticleSystem, from cocos2d for iPhone 2.2 (http://www.cocos2d-iphone.org), on ObjFW.
 * Copyright (c) 2008-2010 Ricardo Quesada, (c) 2009 Leonardo Kasperavičius, (c) 2011 Zynga Inc. MIT licence: see LICENSE.
 */
// ideas taken from:
//	 . The ocean spray in your face [Jeff Lander]
//		http://www.double.co.nz/dust/col0798.pdf
//	 . Building an Advanced Particle System [John van der Burg]
//		http://www.gamasutra.com/features/20000623/vanderburg_01.htm
//   . LOVE game engine
//		http://love2d.org/

#import "CCParticleSystem.h"
#import "CCDirector.h"
#import "CCDrawList.h"
#import "ccMacros.h"

@implementation CCParticleSystem

@synthesize active = _active, particleCount = _particleCount, particles = _particles;
@synthesize elapsed = _elapsed, emitCounter = _emitCounter;
@synthesize texture = _texture, blendAdditive = _blendAdditive;
@synthesize autoRemoveOnFinish = _autoRemoveOnFinish;

-(id) initWithTotalParticles:(size_t) numberOfParticles
{
	if( (self=[super init]) ) {

		_totalParticles = numberOfParticles;
		_particles = OFAllocZeroedMemory(_totalParticles, sizeof(*_particles));
		_quads = OFAllocZeroedMemory(_totalParticles, sizeof(*_quads));

		// default, active
		_active = YES;

		_autoRemoveOnFinish = NO;

		// update after action in run!
		[self scheduleUpdateWithPriority:1];
	}
	return self;
}

-(void) dealloc
{
	// Since the scheduler retains the "target (in this case the ParticleSystem)
	// it is not needed to call "unscheduleUpdate" here. In fact, it will be called in "cleanup"

	OFFreeMemory(_particles);
	OFFreeMemory(_quads);
	[_texture release];

	[super dealloc];
}

static float clamped(float value)
{
	return value < 0 ? 0 : value < 1 ? value : 1;
}

// The order in which random numbers are drawn here is part of what a particle looks like.
static ccColor4F randomColor(ccColor4F color, ccColor4F variance)
{
	ccColor4F random;

	random.r = clamped(color.r + variance.r * CCRANDOM_MINUS1_1());
	random.g = clamped(color.g + variance.g * CCRANDOM_MINUS1_1());
	random.b = clamped(color.b + variance.b * CCRANDOM_MINUS1_1());
	random.a = clamped(color.a + variance.a * CCRANDOM_MINUS1_1());
	return random;
}

-(void) initParticle: (tCCParticle*) particle
{
	// timeToLive
	// no negative life. prevent division by 0
	particle->timeToLive = _life + _lifeVar * CCRANDOM_MINUS1_1();
	particle->timeToLive = MAX(0, particle->timeToLive);

	// position
	particle->pos.x = _posVar.x * CCRANDOM_MINUS1_1();
	particle->pos.y = _posVar.y * CCRANDOM_MINUS1_1();

	// Color
	ccColor4F start = randomColor(_startColor, _startColorVar);
	ccColor4F end = randomColor(_endColor, _endColorVar);

	particle->color = start;
	particle->deltaColor.r = (end.r - start.r) / particle->timeToLive;
	particle->deltaColor.g = (end.g - start.g) / particle->timeToLive;
	particle->deltaColor.b = (end.b - start.b) / particle->timeToLive;
	particle->deltaColor.a = (end.a - start.a) / particle->timeToLive;

	// size
	float startS = _startSize + _startSizeVar * CCRANDOM_MINUS1_1();
	startS = MAX(0, startS); // No negative value

	particle->size = startS;
	if( _endSize == kCCParticleStartSizeEqualToEndSize )
		particle->deltaSize = 0;
	else {
		float endS = _endSize + _endSizeVar * CCRANDOM_MINUS1_1();
		endS = MAX(0, endS);	// No negative values
		particle->deltaSize = (endS - startS) / particle->timeToLive;
	}

	// rotation
	float startA = _startSpin + _startSpinVar * CCRANDOM_MINUS1_1();
	float endA = _endSpin + _endSpinVar * CCRANDOM_MINUS1_1();
	particle->rotation = startA;
	particle->deltaRotation = (endA - startA) / particle->timeToLive;

	// position
	particle->startPos = [self convertToWorldSpace:CCPointZero];

	// direction
	float a = CC_DEGREES_TO_RADIANS( _angle + _angleVar * CCRANDOM_MINUS1_1() );

	CCPoint v = {ccCosf( a ), ccSinf( a )};
	float s = _speed + _speedVar * CCRANDOM_MINUS1_1();

	particle->dir = ccpMult( v, s );

	// radial accel
	particle->radialAccel = _radialAccel + _radialAccelVar * CCRANDOM_MINUS1_1();

	// tangential accel
	particle->tangentialAccel = _tangentialAccel + _tangentialAccelVar * CCRANDOM_MINUS1_1();
}

-(void) stopSystem
{
	_active = NO;
	_elapsed = _duration;
	_emitCounter = 0;
}

#pragma mark ParticleSystem - MainLoop

-(void) update: (ccTime) dt
{
	if( _active && _emissionRate ) {
		float rate = 1.0f / _emissionRate;

		//issue #1201, prevent bursts of particles, due to too high emitCounter
		if (_particleCount < _totalParticles)
			_emitCounter += dt;

		while( _particleCount < _totalParticles && _emitCounter > rate ) {
			[self initParticle:&_particles[_particleCount++]];
			_emitCounter -= rate;
		}

		_elapsed += dt;

		if(_duration != -1 && _duration < _elapsed)
			[self stopSystem];
	}

	if( ! _visible )
		return;

	CCPoint currentPosition = [self convertToWorldSpace:CCPointZero];
	size_t particleIdx = 0;

	while( particleIdx < _particleCount )
	{
		tCCParticle *p = &_particles[particleIdx];

		// life
		p->timeToLive -= dt;

		if( p->timeToLive > 0 ) {

			// gravity, direction, tangential accel & radial accel
			CCPoint tmp, radial, tangential;

			radial = CCPointZero;
			// radial acceleration
			if(p->pos.x || p->pos.y)
				radial = ccpNormalize(p->pos);

			tangential = radial;
			radial = ccpMult(radial, p->radialAccel);

			// tangential acceleration
			float newy = tangential.x;
			tangential.x = -tangential.y;
			tangential.y = newy;
			tangential = ccpMult(tangential, p->tangentialAccel);

			// (gravity + radial + tangential) * dt
			tmp = ccpAdd( ccpAdd( radial, tangential), _gravity);
			tmp = ccpMult( tmp, dt);
			p->dir = ccpAdd( p->dir, tmp);
			tmp = ccpMult(p->dir, dt);
			p->pos = ccpAdd( p->pos, tmp );

			// color
			p->color.r += (p->deltaColor.r * dt);
			p->color.g += (p->deltaColor.g * dt);
			p->color.b += (p->deltaColor.b * dt);
			p->color.a += (p->deltaColor.a * dt);

			// size
			p->size += (p->deltaSize * dt);
			p->size = MAX( 0, p->size );

			// angle
			p->rotation += (p->deltaRotation * dt);

			CCPoint diff = ccpSub( currentPosition, p->startPos );
			[self updateQuad:&_quads[particleIdx] withParticle:p newPosition:ccpSub(p->pos, diff)];

			// update particle counter
			particleIdx++;

		} else {
			// life < 0
			if( particleIdx != _particleCount-1 )
				_particles[particleIdx] = _particles[_particleCount-1];

			_particleCount--;

			if( _particleCount == 0 && _autoRemoveOnFinish ) {
				_quadCount = 0;
				[self unscheduleUpdate];
				[_parent removeChild:self cleanup:YES];
				return;
			}
		}
	}//while

	_quadCount = particleIdx;
}

// A fading particle's alpha can end a little below 0, and C leaves open which byte that is.
static GLubyte colorByte(float value)
{
	return (GLubyte)(clamped(value) * 255);
}

-(void) updateQuad:(struct ccParticleQuad *)quad withParticle:(tCCParticle *)p newPosition:(CCPoint)newPos
{
	float size_2 = p->size/2;

	quad->left = newPos.x - size_2;
	quad->bottom = newPos.y - size_2;
	quad->right = newPos.x + size_2;
	quad->top = newPos.y + size_2;
	quad->rotation = p->rotation;
	quad->color = ccc4(colorByte(p->color.r), colorByte(p->color.g), colorByte(p->color.b), colorByte(p->color.a));
}

-(void) draw
{
	if( ! _texture )
		return;

	CCDrawList *list = [CCDirector sharedDirector].drawList;
	CCSize size = _texture.contentSize;

	for( size_t i = 0; i < _quadCount; i++ ) {
		struct ccParticleQuad quad = _quads[i];
		CCAffineTransform turn = CCAffineTransformIdentity;

		if( quad.rotation ) {
			// around its middle
			float radians = -CC_DEGREES_TO_RADIANS(quad.rotation), c = ccCosf(radians), s = ccSinf(radians);
			double x = (quad.left + quad.right) / 2, y = (quad.bottom + quad.top) / 2;
			turn = CCAffineTransformMake(c, s, -s, c, x - c * x + s * y, y - s * x - c * y);
		}
		[list pushTransform:turn];

		CCDraw *draw = [list addDraw:kCCDrawSprite from:self];
		draw->texture = _texture;
		draw->sourceWidth = size.width;
		draw->sourceHeight = size.height;
		draw->x = quad.left;
		draw->y = quad.bottom;
		draw->width = quad.right - quad.left;
		draw->height = quad.top - quad.bottom;
		draw->color = quad.color;
		draw->additive = _blendAdditive;

		[list popTransform];
	}
}

@end

//
// ParticleExplosion
//
@implementation CCParticleExplosion

-(id) init
{
	return [self initWithTotalParticles:700];
}

-(id) initWithTotalParticles:(size_t)p
{
	if( (self=[super initWithTotalParticles:p]) ) {

		// _duration
		_duration = 0.1f;

		// gravity
		_gravity = ccp(0,0);

		// speed of particles
		_speed = 70;
		_speedVar = 40;

		// _angle
		_angle = 90;
		_angleVar = 360;

		// emitter position
		CCSize winSize = [[CCDirector sharedDirector] winSize];
		self.position = ccp(winSize.width/2, winSize.height/2);

		// _life of particles
		_life = 5.0f;
		_lifeVar = 2;

		// size, in pixels
		_startSize = 15.0f;
		_startSizeVar = 10.0f;
		_endSize = kCCParticleStartSizeEqualToEndSize;

		// emits per second
		_emissionRate = _totalParticles/_duration;

		// color of particles
		_startColor = (ccColor4F){0.7f, 0.1f, 0.2f, 1.0f};
		_startColorVar = (ccColor4F){0.5f, 0.5f, 0.5f, 0.0f};
		_endColor = (ccColor4F){0.5f, 0.5f, 0.5f, 0.0f};
		_endColorVar = (ccColor4F){0.5f, 0.5f, 0.5f, 0.0f};
	}

	return self;
}

@end
