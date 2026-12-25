//
//  Created by Francis Lazenka on 8/2/10.
//

#import "cocos2d.h"

@interface Helpers : OFObject {
}

+ (BOOL)isiPhone5;

+ (double)getRandomLevelImageAngle;

+ (CCPoint)tileCoordForPosition:(CCPoint)position withTileMap:(CCTMXTiledMap *)tileMap;

+ (BOOL)isYposExactlyOnTile:(CCPoint)position withTileMap:(CCTMXTiledMap *)tileMap;

+ (BOOL)isXposExactlyOnTile:(CCPoint)position withTileMap:(CCTMXTiledMap *)tileMap;

+ (CCSprite *)isAtHelper:(CCPoint)tileCoord
			 withTileMap:(CCTMXTiledMap *)tileMap
			   withLayer:(CCTMXLayer *)layer
				 withKey:(OFString *)key
			   withValue:(OFString *)value;

+ (OFMutableArray *)isAt:(CCPoint)position
			 withTileMap:(CCTMXTiledMap *)tileMap
			   withLayer:(CCTMXLayer *)layer
				 withKey:(OFString *)key
			   withValue:(OFString *)value
				  withDx:(long)dx
				  withDy:(long)dy;

+ (double)clamp:(double)value clampMin:(double)min clampMax:(double)max;

+ (BOOL)rectIntersectsCircle:(CCRect)rect
				   forCircle:(CCRect)circle
			withRadiusOffset:(long)radiusOffset
		 withRectWidthOffset:(long)rectWidthOffset
		withRectHeightOffset:(long)rectHeightOffset;

+ (double)distanceBetweenPoints:(CCPoint)point1 forPoint:(CCPoint)point2;

+ (BOOL)circleIntersectsCircle:(CCRect)circle1
					forCircle2:(CCRect)circle2
			 withRadius1Offset:(long)radius1Offset
			 withRadius2Offset:(long)radius2Offset
					   inRange:(long)range;

+ (CCRect)spriteRectangle:(CCNode *)sprite;

+ (CCPoint)spriteCenter:(CCSprite *)sprite;

+ (void)setViewpointCenter:(CCPoint)position
				 withLayer:(CCLayer *)layer
			   withTileMap:(CCTMXTiledMap *)tileMap
			   withDamping:(BOOL)hasDamping
				   adjustY:(BOOL)withY
			   forceCenter:(BOOL)forceCent;

@end
