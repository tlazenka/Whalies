//
//  Created by Francis Lazenka on 10/14/10.
//

#import "KeyedArchiver.h"

@interface Score : OFObject<KeyedCoding> {
	long _bestBubblesUsed;
	long _bestCollectiblesCaptured;
	double _bestTime;
	long _highScore;
}

@property (nonatomic, readwrite)long bestBubblesUsed;
@property (nonatomic, readwrite)long bestCollectiblesCaptured;
@property (nonatomic, readwrite)double bestTime;
@property (nonatomic, readwrite)long highScore;

@end
