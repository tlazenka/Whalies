//
//  Created by Francis Lazenka on 7/31/10.
//

#import "GameObject.h"
#import "GameState.h"

@interface Projectile : GameObject {
	double _sizeMode;
	BOOL isFrozen;
	BOOL isBeingMoved;
	long bouncesLeft;
	CCPoint _relativeOffset;
}

@property (nonatomic, readwrite)BOOL isFrozen;
@property (nonatomic, readwrite)double sizeMode;
@property (nonatomic, readwrite)BOOL isBeingMoved;
@property (nonatomic, readwrite)long bouncesLeft;
@property (nonatomic, readwrite)CCPoint relativeOffset;

- (double)sizeMode;
- (void)setSizeMode:(double)newValue;

+ (Projectile *)initDefaults;

+ (Projectile *)initWithFile:(OFString *)file
				withIsFrozen:(BOOL)f
				withSizeMode:(double)s
			withIsBeingMoved:(BOOL)m
			 withBouncesLeft:(long)b;

+ (void)projectileCollides:(CCSprite *)projectile1
			withProjectile:(CCSprite *)projectile2
				withOffset:(long)diff
			   withTileMap:(CCTMXTiledMap*)tileMap;

@end
