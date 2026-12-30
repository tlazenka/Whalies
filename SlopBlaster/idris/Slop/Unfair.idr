||| What does not compile, and is not meant to: boxes that are not generous to whoever plays, and rules about hits that
||| there cannot be. Each of them is in a block that says `failing`, and Idris takes this module only if it refuses
||| every one of those. Beside each is the same thing put right, so that it is plain what was wrong with it.
|||
||| The game that these boxes are of keeps 2 parts away from every edge of what is seen. Its player can be hurt in no
||| more than a quarter of what is seen, across and down, and what is against the player hits in no more than half of
||| it. What is seen of a row is 16 parts wide and 16 high, unless it says otherwise.
module Slop.Unfair

import Slop.Hit

%default total

-- A hazard hits inside what is seen of it: here in 8 parts across, which is half, and 6 down.
hazard : Box (MkStandard 2 4 2) 16 16 Hazard Hit
hazard = Shrunk 4 5 4 5

-- One that hits beyond what is seen of it is none.
failing
  beyond : Box (MkStandard 2 4 2) 16 16 Hazard Hit
  beyond = Grown 1 1 1 1

-- Nor is one that hits too near an edge: 1 from the left, where 2 are to be spared.
failing
  tooNear : Box (MkStandard 2 4 2) 16 16 Hazard Hit
  tooNear = Shrunk 1 5 7 5

-- Nor one that hits in more than half of what is seen: 9 parts across, of 16.
failing
  tooWide : Box (MkStandard 2 4 2) 16 16 Hazard Hit
  tooWide = Shrunk 3 5 4 5

-- Or 9 down.
failing
  tooHigh : Box (MkStandard 2 4 2) 16 16 Hazard Hit
  tooHigh = Shrunk 4 3 4 4

-- The same 9 across are a box where more is seen of the row, 18 parts, of which they are half ...
moreIsSeen : Box (MkStandard 2 4 2) 18 16 Hazard Hit
moreIsSeen = Shrunk 4 5 5 5

-- ... and in a game that asks for no more than that a box keeps away from the edges.
anySize : Box (MkStandard 2 1 1) 16 16 Hazard Hit
anySize = Shrunk 3 5 4 5

-- The player can be hurt inside what is seen of them, in a quarter of it across and down.
player : Box (MkStandard 2 4 2) 16 16 Player Hurt
player = Shrunk 6 6 6 6

-- Not wherever they are seen, where something that only seems to graze them would hurt, and not beyond that.
failing
  grazed : Box (MkStandard 2 4 2) 16 16 Player Hurt
  grazed = Shrunk 0 0 0 0

failing
  hurtBeyond : Box (MkStandard 2 4 2) 16 16 Player Hurt
  hurtBeyond = Grown 1 1 1 1

-- And not in more than a quarter of what is seen. 5 parts across are one too many, and the half that would do for
-- what hits them is twice too much.
failing
  aPartTooMuch : Box (MkStandard 2 4 2) 16 16 Player Hurt
  aPartTooMuch = Shrunk 5 6 6 6

failing
  likeAHazard : Box (MkStandard 2 4 2) 16 16 Player Hurt
  likeAHazard = Shrunk 4 4 4 4

-- The player hits wherever they are seen to reach, or further.
reach : Box (MkStandard 2 4 2) 16 16 Player Hit
reach = Grown 0 4 0 0

-- Not less far: then they would miss what they seem to have got.
failing
  short : Box (MkStandard 2 4 2) 16 16 Player Hit
  short = Shrunk 6 6 6 6

-- An enemy hits inside what is seen of it, in no more than half of it, and can be hurt wherever it is seen, or further.
enemyHits : Box (MkStandard 2 4 2) 16 16 Enemy Hit
enemyHits = Shrunk 4 4 4 4

enemyHurt : Box (MkStandard 2 4 2) 16 16 Enemy Hurt
enemyHurt = Grown 1 1 1 1

failing
  nipsTooWide : Box (MkStandard 2 4 2) 16 16 Enemy Hit
  nipsTooWide = Shrunk 3 4 4 4

failing
  hardToGet : Box (MkStandard 2 4 2) 16 16 Enemy Hurt
  hardToGet = Shrunk 4 4 4 4

-- What the player is after is got wherever it is seen. It does not hit, and a hazard cannot be hurt.
target : Box (MkStandard 2 4 2) 16 16 Target Hurt
target = Grown 0 0 0 0

failing
  targetHits : Box (MkStandard 2 4 2) 16 16 Target Hit
  targetHits = Shrunk 4 4 4 4

failing
  hazardHurt : Box (MkStandard 2 4 2) 16 16 Hazard Hurt
  hazardHurt = Grown 0 0 0 0

-- The player hits an enemy, and gets what they are after. An enemy and a hazard hit the player.
strike : HitRule
strike = MkHitRule "strike" Player Enemy

sting : HitRule
sting = MkHitRule "sting" Hazard Player

-- The rows of the player do not hit each other, nothing hits a hazard, and what the player is after hits nothing.
failing
  ownGoal : HitRule
  ownGoal = MkHitRule "own_goal" Player Player

failing
  dentTheSpikes : HitRule
  dentTheSpikes = MkHitRule "dent_the_spikes" Player Hazard

failing
  theKeyBites : HitRule
  theKeyBites = MkHitRule "the_key_bites" Target Player
