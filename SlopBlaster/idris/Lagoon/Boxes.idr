||| Lagoon: its boxes, and its rules about hits.
|||
||| SlopBlaster's schema wrote this from games/lagoon/Lagoon.scala. To change it, change that, and run "make gen".
|||
||| It does not compile if a box is not generous, or if a rule is about a hit that there cannot be: Slop.Hit says what
||| that means, and what follows from it.
module Lagoon.Boxes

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

||| What Lagoon holds its boxes to, where they lie inside what is seen: 2 parts away from every edge, and no
||| more than one part in 4 of what is seen where the player can be hurt, and one in 2 where what is against
||| the player hits.
public export
standard : Standard
standard = MkStandard 2 4 2

||| krill, adrift: where it can be hurt
public export
krillHurtAdrift : Box (MkStandard 2 4 2) 16 16 Target Hurt
krillHurtAdrift = Grown 0 0 0 0

||| krill, eaten: where it can be hurt
public export
krillHurtEaten : Box (MkStandard 2 4 2) 16 16 Target Hurt
krillHurtEaten = NoBox

||| mother, waiting: where it can be hurt
public export
motherHurtWaiting : Box (MkStandard 2 4 2) 16 16 Target Hurt
motherHurtWaiting = Grown 0 0 0 0

||| mother, together: where it can be hurt
public export
motherHurtTogether : Box (MkStandard 2 4 2) 16 16 Target Hurt
motherHurtTogether = NoBox

||| jelly, rising: where it hits
public export
jellyHitRising : Box (MkStandard 2 4 2) 16 16 Hazard Hit
jellyHitRising = Shrunk 4 4 4 4

||| jelly, sinking: where it hits
public export
jellyHitSinking : Box (MkStandard 2 4 2) 16 16 Hazard Hit
jellyHitSinking = Shrunk 4 4 4 4

||| crab, resting: where it hits
public export
crabHitResting : Box (MkStandard 2 4 2) 16 16 Enemy Hit
crabHitResting = NoBox

||| crab, snapping: where it hits
public export
crabHitSnapping : Box (MkStandard 2 4 2) 16 16 Enemy Hit
crabHitSnapping = Shrunk 4 4 4 4

||| crab, nipping: where it hits
public export
crabHitNipping : Box (MkStandard 2 4 2) 16 16 Enemy Hit
crabHitNipping = NoBox

||| crab, gone: where it hits
public export
crabHitGone : Box (MkStandard 2 4 2) 16 16 Enemy Hit
crabHitGone = NoBox

||| crab, resting: where it can be hurt
public export
crabHurtResting : Box (MkStandard 2 4 2) 16 16 Enemy Hurt
crabHurtResting = Grown 4 0 4 0

||| crab, snapping: where it can be hurt
public export
crabHurtSnapping : Box (MkStandard 2 4 2) 16 16 Enemy Hurt
crabHurtSnapping = NoBox

||| crab, nipping: where it can be hurt
public export
crabHurtNipping : Box (MkStandard 2 4 2) 16 16 Enemy Hurt
crabHurtNipping = NoBox

||| crab, gone: where it can be hurt
public export
crabHurtGone : Box (MkStandard 2 4 2) 16 16 Enemy Hurt
crabHurtGone = NoBox

||| calf, swimming: where it hits
public export
calfHitSwimming : Box (MkStandard 2 4 2) 16 16 Player Hit
calfHitSwimming = Grown 0 0 0 0

||| calf, stung: where it hits
public export
calfHitStung : Box (MkStandard 2 4 2) 16 16 Player Hit
calfHitStung = NoBox

||| calf, drowned: where it hits
public export
calfHitDrowned : Box (MkStandard 2 4 2) 16 16 Player Hit
calfHitDrowned = NoBox

||| calf, home: where it hits
public export
calfHitHome : Box (MkStandard 2 4 2) 16 16 Player Hit
calfHitHome = NoBox

||| calf, swimming: where it can be hurt
public export
calfHurtSwimming : Box (MkStandard 2 4 2) 16 16 Player Hurt
calfHurtSwimming = Shrunk 6 6 6 6

||| calf, stung: where it can be hurt
public export
calfHurtStung : Box (MkStandard 2 4 2) 16 16 Player Hurt
calfHurtStung = NoBox

||| calf, drowned: where it can be hurt
public export
calfHurtDrowned : Box (MkStandard 2 4 2) 16 16 Player Hurt
calfHurtDrowned = NoBox

||| calf, home: where it can be hurt
public export
calfHurtHome : Box (MkStandard 2 4 2) 16 16 Player Hurt
calfHurtHome = NoBox

||| sting: A jellyfish gets to a calf.
public export
stingRule : HitRule
stingRule = MkHitRule "sting" Hazard Player

||| sting, jelly rising and calf swimming: where the hit box and the hurt box touch, what is seen of the two does.
export
stingRisingSwimmingIsSeen : (hitter, hurt : Part) -> Touch (place Lagoon.Boxes.jellyHitRising hitter) (place Lagoon.Boxes.calfHurtSwimming hurt) -> Touch hitter hurt
stingRisingSwimmingIsSeen hitter hurt = noUnfairHit (MkMargins 4 4 4 4) (MkMargins 6 6 6 6) hitter hurt

||| sting, jelly sinking and calf swimming: where the hit box and the hurt box touch, what is seen of the two does.
export
stingSinkingSwimmingIsSeen : (hitter, hurt : Part) -> Touch (place Lagoon.Boxes.jellyHitSinking hitter) (place Lagoon.Boxes.calfHurtSwimming hurt) -> Touch hitter hurt
stingSinkingSwimmingIsSeen hitter hurt = noUnfairHit (MkMargins 4 4 4 4) (MkMargins 6 6 6 6) hitter hurt

||| eat: A calf gets to krill.
public export
eatRule : HitRule
eatRule = MkHitRule "eat" Player Target

||| eat, calf swimming and krill adrift: where what is seen of the two touches, the hit box and the hurt box do.
export
eatSwimmingAdriftIsGot : (hitter, hurt : Part) -> Touch hitter hurt -> Touch (place Lagoon.Boxes.calfHitSwimming hitter) (place Lagoon.Boxes.krillHurtAdrift hurt)
eatSwimmingAdriftIsGot hitter hurt = noUnfairMiss (MkMargins 0 0 0 0) (MkMargins 0 0 0 0) hitter hurt

||| welcome: A calf that has eaten enough gets to its mother.
public export
welcomeRule : HitRule
welcomeRule = MkHitRule "welcome" Player Target

||| welcome, calf swimming and mother waiting: where what is seen of the two touches, the hit box and the hurt box do.
export
welcomeSwimmingWaitingIsGot : (hitter, hurt : Part) -> Touch hitter hurt -> Touch (place Lagoon.Boxes.calfHitSwimming hitter) (place Lagoon.Boxes.motherHurtWaiting hurt)
welcomeSwimmingWaitingIsGot hitter hurt = noUnfairMiss (MkMargins 0 0 0 0) (MkMargins 0 0 0 0) hitter hurt

||| nip: A crab gets to a calf.
public export
nipRule : HitRule
nipRule = MkHitRule "nip" Enemy Player

||| nip, crab snapping and calf swimming: where the hit box and the hurt box touch, what is seen of the two does.
export
nipSnappingSwimmingIsSeen : (hitter, hurt : Part) -> Touch (place Lagoon.Boxes.crabHitSnapping hitter) (place Lagoon.Boxes.calfHurtSwimming hurt) -> Touch hitter hurt
nipSnappingSwimmingIsSeen hitter hurt = noUnfairHit (MkMargins 4 4 4 4) (MkMargins 6 6 6 6) hitter hurt

||| chase: A calf gets to a crab.
public export
chaseRule : HitRule
chaseRule = MkHitRule "chase" Player Enemy

||| chase, calf swimming and crab resting: where what is seen of the two touches, the hit box and the hurt box do.
export
chaseSwimmingRestingIsGot : (hitter, hurt : Part) -> Touch hitter hurt -> Touch (place Lagoon.Boxes.calfHitSwimming hitter) (place Lagoon.Boxes.crabHurtResting hurt)
chaseSwimmingRestingIsGot hitter hurt = noUnfairMiss (MkMargins 0 0 0 0) (MkMargins 4 0 4 0) hitter hurt
