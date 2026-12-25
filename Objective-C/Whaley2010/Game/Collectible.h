//
//  Created by Francis Lazenka on 8/11/10.
//

#import "GameObject.h"

@interface Collectible : GameObject {
}

@property (nonatomic, retain)CCAction *shineAction;

+ (Collectible *)initWithFile:(NSString *)file;

@end