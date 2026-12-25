//
//  Created by Francis Lazenka on 8/3/10.
//

#import "cocos2d.h"
#import "Constants.h"

@interface GameObject : CCSprite {
}

@property (nonatomic, readonly)CGFloat scaledHeight;

- (CGFloat)scaledHeight;

@property (nonatomic, readonly)CGFloat scaledWidth;

- (CGFloat)scaledWidth;

@end