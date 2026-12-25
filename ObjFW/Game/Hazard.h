//
//  Created by Francis Lazenka on 8/4/10.
//

#import "GameObject.h"

@interface Hazard : GameObject {
	long phase;
	BOOL isActive;
}

@property (nonatomic, readwrite)long phase;
@property (nonatomic, readwrite)BOOL isActive;

@end
