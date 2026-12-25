//
//  Created by Francis Lazenka on 8/3/10.
//

#import "cocos2d.h"
#import "Constants.h"

@interface GameObject : CCSprite {
}

@property (nonatomic, readonly)double scaledHeight;

- (double)scaledHeight;

@property (nonatomic, readonly)double scaledWidth;

- (double)scaledWidth;

@end
