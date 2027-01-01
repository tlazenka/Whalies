||| Trial: its boxes, and its rules about hits.
|||
||| SlopBlaster's schema wrote this from tests/trial/Trial.scala. To change it, change that, and run "make gen".
|||
||| It does not compile if a box is not generous, or if a rule is about a hit that there cannot be: Slop.Hit says what
||| that means, and what follows from it.
module Trial.Boxes

import Slop.Hit

%default total

||| A cell has so many parts.
public export
cell : Nat
cell = 16

||| A box that lies inside what is seen keeps so many of them away from its edges.
public export
grace : Nat
grace = 2

||| What Trial holds its boxes to, where they lie inside what is seen: 2 parts away from every edge, and no
||| more than one part in 4 of what is seen where the player can be hurt, and one in 2 where what is against
||| the player hits.
public export
standard : Standard
standard = MkStandard 2 4 2

||| food, adrift: where it can be hurt
public export
foodHurtAdrift : Box (MkStandard 2 4 2) 16 16 Target Hurt
foodHurtAdrift = Grown 0 0 0 0

||| food, eaten: where it can be hurt
public export
foodHurtEaten : Box (MkStandard 2 4 2) 16 16 Target Hurt
foodHurtEaten = NoBox

||| goal, waiting: where it can be hurt
public export
goalHurtWaiting : Box (MkStandard 2 4 2) 16 16 Target Hurt
goalHurtWaiting = Grown 0 0 0 0

||| goal, reached: where it can be hurt
public export
goalHurtReached : Box (MkStandard 2 4 2) 16 16 Target Hurt
goalHurtReached = NoBox

||| thorn, rising: where it hits
public export
thornHitRising : Box (MkStandard 2 4 2) 16 16 Hazard Hit
thornHitRising = Shrunk 4 4 4 4

||| thorn, sinking: where it hits
public export
thornHitSinking : Box (MkStandard 2 4 2) 16 16 Hazard Hit
thornHitSinking = Shrunk 4 4 4 4

||| trap, resting: where it hits
public export
trapHitResting : Box (MkStandard 2 4 2) 16 16 Enemy Hit
trapHitResting = NoBox

||| trap, snapping: where it hits
public export
trapHitSnapping : Box (MkStandard 2 4 2) 16 16 Enemy Hit
trapHitSnapping = Shrunk 4 4 4 4

||| trap, nipping: where it hits
public export
trapHitNipping : Box (MkStandard 2 4 2) 16 16 Enemy Hit
trapHitNipping = NoBox

||| trap, gone: where it hits
public export
trapHitGone : Box (MkStandard 2 4 2) 16 16 Enemy Hit
trapHitGone = NoBox

||| trap, resting: where it can be hurt
public export
trapHurtResting : Box (MkStandard 2 4 2) 16 16 Enemy Hurt
trapHurtResting = Grown 4 0 4 0

||| trap, snapping: where it can be hurt
public export
trapHurtSnapping : Box (MkStandard 2 4 2) 16 16 Enemy Hurt
trapHurtSnapping = NoBox

||| trap, nipping: where it can be hurt
public export
trapHurtNipping : Box (MkStandard 2 4 2) 16 16 Enemy Hurt
trapHurtNipping = NoBox

||| trap, gone: where it can be hurt
public export
trapHurtGone : Box (MkStandard 2 4 2) 16 16 Enemy Hurt
trapHurtGone = NoBox

||| swimmer, swimming: where it hits
public export
swimmerHitSwimming : Box (MkStandard 2 4 2) 16 16 Player Hit
swimmerHitSwimming = Grown 0 0 0 0

||| swimmer, stung: where it hits
public export
swimmerHitStung : Box (MkStandard 2 4 2) 16 16 Player Hit
swimmerHitStung = NoBox

||| swimmer, drowned: where it hits
public export
swimmerHitDrowned : Box (MkStandard 2 4 2) 16 16 Player Hit
swimmerHitDrowned = NoBox

||| swimmer, home: where it hits
public export
swimmerHitHome : Box (MkStandard 2 4 2) 16 16 Player Hit
swimmerHitHome = NoBox

||| swimmer, swimming: where it can be hurt
public export
swimmerHurtSwimming : Box (MkStandard 2 4 2) 16 16 Player Hurt
swimmerHurtSwimming = Shrunk 6 6 6 6

||| swimmer, stung: where it can be hurt
public export
swimmerHurtStung : Box (MkStandard 2 4 2) 16 16 Player Hurt
swimmerHurtStung = NoBox

||| swimmer, drowned: where it can be hurt
public export
swimmerHurtDrowned : Box (MkStandard 2 4 2) 16 16 Player Hurt
swimmerHurtDrowned = NoBox

||| swimmer, home: where it can be hurt
public export
swimmerHurtHome : Box (MkStandard 2 4 2) 16 16 Player Hurt
swimmerHurtHome = NoBox

||| sting: A thorn gets to a swimmer.
public export
stingRule : HitRule
stingRule = MkHitRule "sting" Hazard Player

||| sting, thorn rising and swimmer swimming: where the hit box and the hurt box touch, what is seen of the two does.
export
stingRisingSwimmingIsSeen : (hitter, hurt : Part) -> Touch (place Trial.Boxes.thornHitRising hitter) (place Trial.Boxes.swimmerHurtSwimming hurt) -> Touch hitter hurt
stingRisingSwimmingIsSeen hitter hurt = noUnfairHit (MkMargins 4 4 4 4) (MkMargins 6 6 6 6) hitter hurt

||| sting, thorn sinking and swimmer swimming: where the hit box and the hurt box touch, what is seen of the two does.
export
stingSinkingSwimmingIsSeen : (hitter, hurt : Part) -> Touch (place Trial.Boxes.thornHitSinking hitter) (place Trial.Boxes.swimmerHurtSwimming hurt) -> Touch hitter hurt
stingSinkingSwimmingIsSeen hitter hurt = noUnfairHit (MkMargins 4 4 4 4) (MkMargins 6 6 6 6) hitter hurt

||| eat: A swimmer gets to food.
public export
eatRule : HitRule
eatRule = MkHitRule "eat" Player Target

||| eat, swimmer swimming and food adrift: where what is seen of the two touches, the hit box and the hurt box do.
export
eatSwimmingAdriftIsGot : (hitter, hurt : Part) -> Touch hitter hurt -> Touch (place Trial.Boxes.swimmerHitSwimming hitter) (place Trial.Boxes.foodHurtAdrift hurt)
eatSwimmingAdriftIsGot hitter hurt = noUnfairMiss (MkMargins 0 0 0 0) (MkMargins 0 0 0 0) hitter hurt

||| welcome: A swimmer that has eaten enough gets to the goal.
public export
welcomeRule : HitRule
welcomeRule = MkHitRule "welcome" Player Target

||| welcome, swimmer swimming and goal waiting: where what is seen of the two touches, the hit box and the hurt box do.
export
welcomeSwimmingWaitingIsGot : (hitter, hurt : Part) -> Touch hitter hurt -> Touch (place Trial.Boxes.swimmerHitSwimming hitter) (place Trial.Boxes.goalHurtWaiting hurt)
welcomeSwimmingWaitingIsGot hitter hurt = noUnfairMiss (MkMargins 0 0 0 0) (MkMargins 0 0 0 0) hitter hurt

||| nip: A trap gets to a swimmer.
public export
nipRule : HitRule
nipRule = MkHitRule "nip" Enemy Player

||| nip, trap snapping and swimmer swimming: where the hit box and the hurt box touch, what is seen of the two does.
export
nipSnappingSwimmingIsSeen : (hitter, hurt : Part) -> Touch (place Trial.Boxes.trapHitSnapping hitter) (place Trial.Boxes.swimmerHurtSwimming hurt) -> Touch hitter hurt
nipSnappingSwimmingIsSeen hitter hurt = noUnfairHit (MkMargins 4 4 4 4) (MkMargins 6 6 6 6) hitter hurt

||| chase: A swimmer gets to a trap.
public export
chaseRule : HitRule
chaseRule = MkHitRule "chase" Player Enemy

||| chase, swimmer swimming and trap resting: where what is seen of the two touches, the hit box and the hurt box do.
export
chaseSwimmingRestingIsGot : (hitter, hurt : Part) -> Touch hitter hurt -> Touch (place Trial.Boxes.swimmerHitSwimming hitter) (place Trial.Boxes.trapHurtResting hurt)
chaseSwimmingRestingIsGot hitter hurt = noUnfairMiss (MkMargins 0 0 0 0) (MkMargins 4 0 4 0) hitter hurt
