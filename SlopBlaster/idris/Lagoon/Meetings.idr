||| Lagoon: what its boxes come to when the game runs.
|||
||| SlopBlaster's schema wrote this from games/lagoon/Lagoon.scala. To change it, change that, and run "make gen".
|||
||| For every rule about a hit, and every state of the row that hits and of the row that is hurt in which both have a
||| box, it says how near the two rows have to be for the hit to count, where what is seen of them meets, and in how
||| many cells of the grid the hit counts. Slop.Meet says how that is worked out. "make test-idris" builds this, runs it,
||| and holds what it prints to what the file of a game says of its boxes as the game begins.
module Lagoon.Meetings

import Slop.Hit
import Slop.Meet
import Lagoon.Boxes

%default total

||| No box of Lagoon reaches further beyond what is seen than this. So a row is put this far from the corner of the
||| plane, to the right of it and below it, and all of its boxes are on the plane.
room : Nat
room = 16

||| What is seen of krill, for a row that is there
krillSeen : Part
krillSeen = MkPart 16 32 16 32

||| What is seen of mother, for a row that is there
motherSeen : Part
motherSeen = MkPart 16 32 16 32

||| What is seen of jelly, for a row that is there
jellySeen : Part
jellySeen = MkPart 16 32 16 32

||| What is seen of crab, for a row that is there
crabSeen : Part
crabSeen = MkPart 16 32 16 32

||| What is seen of calf, for a row that is there
calfSeen : Part
calfSeen = MkPart 16 32 16 32

||| A line for each of them, as the view "meeting" of a file has it: the rule, the row that hits and its state, the row
||| that is hurt and its state, and then the numbers that Slop.Meet tells of.
export
meetings : List String
meetings =
  [ line "sting" "jelly" "rising" "calf" "swimming"
      (meeting 16 (place Lagoon.Boxes.jellyHitRising jellySeen) jellySeen
        (place Lagoon.Boxes.calfHurtSwimming calfSeen) calfSeen)
  , line "sting" "jelly" "sinking" "calf" "swimming"
      (meeting 16 (place Lagoon.Boxes.jellyHitSinking jellySeen) jellySeen
        (place Lagoon.Boxes.calfHurtSwimming calfSeen) calfSeen)
  , line "eat" "calf" "swimming" "krill" "adrift"
      (meeting 16 (place Lagoon.Boxes.calfHitSwimming calfSeen) calfSeen
        (place Lagoon.Boxes.krillHurtAdrift krillSeen) krillSeen)
  , line "welcome" "calf" "swimming" "mother" "waiting"
      (meeting 16 (place Lagoon.Boxes.calfHitSwimming calfSeen) calfSeen
        (place Lagoon.Boxes.motherHurtWaiting motherSeen) motherSeen)
  , line "nip" "crab" "snapping" "calf" "swimming"
      (meeting 16 (place Lagoon.Boxes.crabHitSnapping crabSeen) crabSeen
        (place Lagoon.Boxes.calfHurtSwimming calfSeen) calfSeen)
  , line "chase" "calf" "swimming" "crab" "resting"
      (meeting 16 (place Lagoon.Boxes.calfHitSwimming calfSeen) calfSeen
        (place Lagoon.Boxes.crabHurtResting crabSeen) crabSeen)
  ]

||| Says them, a line each. It takes nothing for that but what the Prelude has.
main : IO ()
main = traverse_ putStrLn meetings
