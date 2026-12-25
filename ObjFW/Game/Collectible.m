//
//  Created by Francis Lazenka on 8/11/10.
//

#import "Collectible.h"

@implementation Collectible

@synthesize shineAction;

+ (Collectible *)initWithFile:(OFString *)file {
	Collectible *collectible = [Collectible spriteWithSpriteFrameName:file];

	if (collectible) {
		//[[CCSpriteFrameCache sharedSpriteFrameCache] addSpriteFramesWithFile:@"coin.plist"];
		OFMutableArray *shineAnimFrames = [OFMutableArray array];
		for (long i = 1; i <= 8; ++i) {
			[shineAnimFrames addObject:
			 [[CCSpriteFrameCache sharedSpriteFrameCache] spriteFrameByName:
			  [OFString stringWithFormat:@"coin%ld.png", i]]];
		}
		CCAnimation *shineAnim = [CCAnimation animationWithSpriteFrames:shineAnimFrames delay:0.1f];
			collectible.shineAction = [CCRepeatForever actionWithAction:
								   [CCAnimate actionWithAnimation:shineAnim]];
		[collectible runAction:collectible.shineAction];
	}

	return collectible;
}

- (void)dealloc {
	self.shineAction = nil;
	[[CCSpriteFrameCache sharedSpriteFrameCache] removeUnusedSpriteFrames];
	[super dealloc];
}

@end
