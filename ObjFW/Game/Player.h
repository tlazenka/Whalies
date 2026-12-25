//
//  Created by Francis Lazenka on 8/2/10.
//

#import "GameObject.h"
#import "GameState.h"

typedef enum air_mode_types {
	GROUNDED,
	JUMPING_UP,
	JUMPING_DOWN,
	FALLING
} AirMode;

@interface Player : GameObject {
	CCAction *spoutAction;
	AirMode airMode;
	BOOL isDead;
	BOOL hasWon;
	BOOL isMovingLaterally;
	long jumpDiff;
	long yAdd;
	long xAdd;
	double groundYpos;
	CCPoint desiredPos;
	CCAction *moveAction;
}

@property (nonatomic, retain)CCAction *spoutAction;

@property (nonatomic, readwrite)AirMode airMode;
@property (nonatomic, readwrite)BOOL isDead;
@property (nonatomic, readwrite)BOOL hasWon;
@property (nonatomic, readwrite)BOOL isMovingLaterally;
@property (nonatomic, readwrite)long jumpDiff;
@property (nonatomic, readwrite)long yAdd;
@property (nonatomic, readwrite)long xAdd;
@property (nonatomic, readwrite)double groundYpos;
@property (nonatomic, readwrite)CCPoint desiredPos;
@property (nonatomic, retain)CCAction *moveAction;

+ (Player *)initDefaults:(OFString *)file;

// The last three are numbers. The original has BOOL here too, and so they become 1 on a 64-bit iPhone, which the game's
// first steps depend on. On an Intel Mac a BOOL is a char and would keep them; a bool is one everywhere.
+ (Player *)initWithFile:(OFString *)file
			 withAirMode:(BOOL)airmode
   withIsMovingLaterally:(BOOL)movinglaterally
			withJumpDiff:(bool)jumpdiff
				withYadd:(bool)yadd
				withXadd:(bool)xadd
		  withGroundYpos:(double)groundypos
		  withDesiredPos:(CCPoint)desiredpos;

@end
