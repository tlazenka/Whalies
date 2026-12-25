//
//  Created by Francis Lazenka on 8/2/10.
//

#import "Helpers.h"

@implementation Helpers

// The game was made for two screens, 320 x 480 points and the 320 x 568 of the iPhone 5.
+ (BOOL)isiPhone5 {
	return [[CCDirector sharedDirector] winSize].height >= 568;
}

+ (double)getRandomLevelImageAngle {
	double angle = 0;
	if ((ccRandom() % 2) == 1) {
		angle = ((ccRandom() % 3) + 1);
		if ((ccRandom() % 2) == 1)
			angle *= -1;
	}
	return angle;
}

+ (CCPoint)tileCoordForPosition:(CCPoint)position withTileMap:(CCTMXTiledMap *)tileMap {
	long x = position.x / tileMap.tileSize.width;
	long y = ((tileMap.mapSize.height * tileMap.tileSize.height) - position.y - 1) / tileMap.tileSize.height;
	return ccp(x, y);
}

+ (BOOL)isYposExactlyOnTile:(CCPoint)position withTileMap:(CCTMXTiledMap *)tileMap {
	return (((long)position.y) % ((long)tileMap.tileSize.height)) == 0;
}

+ (BOOL)isXposExactlyOnTile:(CCPoint)position withTileMap:(CCTMXTiledMap *)tileMap {
	return (((long)position.x) % ((long)tileMap.tileSize.width)) == 0;
}

+ (CCSprite *)isAtHelper:(CCPoint)tileCoord
			 withTileMap:(CCTMXTiledMap *)tileMap
			   withLayer:(CCTMXLayer *)layer
				 withKey:(OFString *)key
			   withValue:(OFString *)value {
	long tileGid = [layer tileGIDAt:tileCoord];
	if (tileGid) {
		OFDictionary *properties = [tileMap propertiesForGID:tileGid];
		if (properties) {
			OFString *collision = [properties objectForKey:key];
			if ((collision) && ([collision isEqual:value]))
				return [layer tileAt:tileCoord];
		}
	}
	return nil;
}

+ (OFMutableArray *)isAt:(CCPoint)position
			 withTileMap:(CCTMXTiledMap *)tileMap
			   withLayer:(CCTMXLayer *)layer
				 withKey:(OFString *)key
			   withValue:(OFString *)value
				  withDx:(long)dx
				  withDy:(long)dy {
	CCPoint tempPosition = ccp(position.x + dx, position.y + dy);

	OFMutableArray *result = [OFMutableArray array];

	CCPoint tileCoord = [Helpers tileCoordForPosition:tempPosition withTileMap:tileMap];
	CCSprite *tempResult = [Helpers isAtHelper:tileCoord
								   withTileMap:tileMap
									 withLayer:layer
									   withKey:key
									 withValue:value];
	if (tempResult)
		[result addObject:tempResult];

	tileCoord = [Helpers tileCoordForPosition:tempPosition withTileMap:tileMap];
	if ((!([Helpers isXposExactlyOnTile:tempPosition withTileMap:tileMap]))
		&& (tileCoord.x < (tileMap.mapSize.width - 1)))
		tileCoord.x++;
	tempResult = [Helpers isAtHelper:tileCoord
						 withTileMap:tileMap
						   withLayer:layer
							 withKey:key
						   withValue:value];
	if (tempResult)
		[result addObject:tempResult];

	tileCoord = [Helpers tileCoordForPosition:tempPosition withTileMap:tileMap];
	if ((!([Helpers isYposExactlyOnTile:tempPosition withTileMap:tileMap]))
		&& (tileCoord.y > 0))
		tileCoord.y--;
	tempResult = [Helpers isAtHelper:tileCoord
						 withTileMap:tileMap
						   withLayer:layer
							 withKey:key
						   withValue:value];
	if (tempResult)
		[result addObject:tempResult];

	tileCoord = [Helpers tileCoordForPosition:tempPosition withTileMap:tileMap];
	if ((!([Helpers isXposExactlyOnTile:tempPosition withTileMap:tileMap]))
		&& (tileCoord.x < (tileMap.mapSize.width - 1)))
		tileCoord.x++;
	if ((!([Helpers isYposExactlyOnTile:tempPosition withTileMap:tileMap]))
		&& (tileCoord.y > 0))
		tileCoord.y--;
	tempResult = [Helpers isAtHelper:tileCoord
						 withTileMap:tileMap
						   withLayer:layer
							 withKey:key
						   withValue:value];
	if (tempResult)
		[result addObject:tempResult];

	return result;
}

+ (double)clamp:(double)value clampMin:(double)min clampMax:(double)max {
	double result = value;
	if (value > max)
		result = max;
	if (value < min)
		result = min;
	return result;
}

//http://stackoverflow.com/questions/401847/circle-rectangle-collision-detection-intersection
+ (BOOL)rectIntersectsCircle:(CCRect)rect
				   forCircle:(CCRect)circle
			withRadiusOffset:(long)radiusOffset
		 withRectWidthOffset:(long)rectWidthOffset
		withRectHeightOffset:(long)rectHeightOffset {
	double radius = (circle.size.width / 2.0f) + radiusOffset;

	double circleMiddleX = circle.origin.x;
	double circleMiddleY = circle.origin.y;

	// Find the closest point to the circle within the rectangle
	double closestX = [Helpers
						clamp:circleMiddleX
						clampMin:(rect.origin.x - rectWidthOffset)
						clampMax:(rect.origin.x + rect.size.width + rectWidthOffset - 1)];
	double closestY = [Helpers
						clamp:circleMiddleY
						clampMin:(rect.origin.y - rectHeightOffset)
						clampMax:(rect.origin.y + rect.size.height + rectHeightOffset - 1)];

	// Calculate the distance between the circle's center and this closest point
	double distanceX = circleMiddleX - closestX;
	double distanceY = circleMiddleY - closestY;

	// If the distance is less than the circle's radius, an intersection occurs
	double distanceSquared = (distanceX * distanceX) + (distanceY * distanceY);
	return distanceSquared < (radius * radius);
}

+ (double)distanceBetweenPoints:(CCPoint)point1 forPoint:(CCPoint)point2 {
	double dx = point2.x - point1.x;
	double dy = point2.y - point1.y;
	return sqrt((dx * dx) + (dy * dy));
};

+ (BOOL)circleIntersectsCircle:(CCRect)circle1
					forCircle2:(CCRect)circle2
			 withRadius1Offset:(long)radius1Offset
			 withRadius2Offset:(long)radius2Offset
					   inRange:(long)range {
	double radius1 = (circle1.size.width / 2.0f) + radius1Offset;
	double radius2 = (circle2.size.width / 2.0f) + radius2Offset;

	CCPoint middle1 = ccp(circle1.origin.x, circle1.origin.y);
	CCPoint middle2 = ccp(circle2.origin.x, circle2.origin.y);

	return ([Helpers distanceBetweenPoints:middle1 forPoint:middle2] < (radius1 + radius2 - range));
}

+ (CCRect)spriteRectangle:(CCNode *)sprite {
	return CCRectMake(sprite.position.x,
					  sprite.position.y,
					  (sprite.contentSize.width * sprite.scaleX),
					  (sprite.contentSize.height * sprite.scaleY));
}

+ (CCPoint)spriteCenter:(CCSprite *)sprite {
	return ccp(sprite.position.x + ((sprite.contentSize.width * sprite.scaleX) / 2),
			   sprite.position.y + ((sprite.contentSize.height * sprite.scaleY) / 2));
}

//http://www.raywenderlich.com/1163/how-to-make-a-tile-based-game-with-cocos2d
+ (void)setViewpointCenter:(CCPoint)position
				 withLayer:(CCLayer *)layer
			   withTileMap:(CCTMXTiledMap *)tileMap
			   withDamping:(BOOL)hasDamping
				   adjustY:(BOOL)withY
			   forceCenter:(BOOL)forceCent {
	CCSize winSize = [[CCDirector sharedDirector] winSize];

	if ((!(forceCent))
		&&(winSize.width >= (tileMap.mapSize.width * tileMap.tileSize.width))
		&& (winSize.height >= (tileMap.mapSize.height * tileMap.tileSize.height)))
		layer.position = ccp((winSize.width - (tileMap.mapSize.width * tileMap.tileSize.width)) / 2,
							 (winSize.height - (tileMap.mapSize.height * tileMap.tileSize.height)) / 2);
	else {
		long x = MAX(position.x, winSize.width / 2);
		long y = MAX(position.y, winSize.height / 2);
		x = MIN(x, (tileMap.mapSize.width * tileMap.tileSize.width) - (winSize.width / 2));
		if (withY)
			y = MIN(y, (tileMap.mapSize.height * tileMap.tileSize.height) - (winSize.height / 2));
		CCPoint actualPosition = ccp(x, y);

		CCPoint centerOfView = ccp(winSize.width / 2, winSize.height / 2);
		CCPoint viewPoint = ccpSub(centerOfView, actualPosition);

		if (hasDamping) {
			double damping = 0.1f;
			layer.position = ccpAdd(layer.position,ccpMult(ccpSub(viewPoint, layer.position), damping));
		}
		else
			layer.position = viewPoint;
	}
}

@end
