//
//  Created by Francis Lazenka on 8/3/10.
//

#import "GameObject.h"

@implementation GameObject

- (double)scaledHeight {
	return self.contentSize.height * self.scaleY;
}

- (double)scaledWidth {
	return self.contentSize.width * self.scaleX;
}

@end
