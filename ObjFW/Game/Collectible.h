//
//  Created by Francis Lazenka on 8/11/10.
//

#import "GameObject.h"

@interface Collectible : GameObject {
	CCAction *shineAction;
}

@property (nonatomic, retain)CCAction *shineAction;

+ (Collectible *)initWithFile:(OFString *)file;

@end
