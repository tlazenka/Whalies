||| Trial: what its boxes come to when the game runs.
|||
||| SlopBlaster's schema wrote this from tests/trial/Trial.scala. To change it, change that, and run "make gen".
|||
||| For every rule about a hit, and every state of the row that hits and of the row that is hurt in which both have a
||| box, it says how near the two rows have to be for the hit to count, where what is seen of them meets, and in how
||| many cells of the grid the hit counts. Slop.Meet says how that is worked out. "make test-idris" builds this, runs it,
||| and holds what it prints to what the file of a game says of its boxes as the game begins.
module Trial.Meetings

import Slop.Hit
import Slop.Meet
import Trial.Boxes

%default total

||| No box of Trial reaches further beyond what is seen than this. So a row is put this far from the corner of the
||| plane, to the right of it and below it, and all of its boxes are on the plane.
room : Nat
room = 16

||| What is seen of food, for a row that is there
foodSeen : Part
foodSeen = MkPart 16 32 16 32

||| What is seen of goal, for a row that is there
goalSeen : Part
goalSeen = MkPart 16 32 16 32

||| What is seen of thorn, for a row that is there
thornSeen : Part
thornSeen = MkPart 16 32 16 32

||| What is seen of trap, for a row that is there
trapSeen : Part
trapSeen = MkPart 16 32 16 32

||| What is seen of swimmer, for a row that is there
swimmerSeen : Part
swimmerSeen = MkPart 16 32 16 32

||| A line for each of them, as the view "meeting" of a file has it: the rule, the row that hits and its state, the row
||| that is hurt and its state, and then the numbers that Slop.Meet tells of.
export
meetings : List String
meetings =
  [ line "sting" "thorn" "rising" "swimmer" "swimming"
      (meeting 16 (place Trial.Boxes.thornHitRising thornSeen) thornSeen
        (place Trial.Boxes.swimmerHurtSwimming swimmerSeen) swimmerSeen)
  , line "sting" "thorn" "sinking" "swimmer" "swimming"
      (meeting 16 (place Trial.Boxes.thornHitSinking thornSeen) thornSeen
        (place Trial.Boxes.swimmerHurtSwimming swimmerSeen) swimmerSeen)
  , line "eat" "swimmer" "swimming" "food" "adrift"
      (meeting 16 (place Trial.Boxes.swimmerHitSwimming swimmerSeen) swimmerSeen
        (place Trial.Boxes.foodHurtAdrift foodSeen) foodSeen)
  , line "welcome" "swimmer" "swimming" "goal" "waiting"
      (meeting 16 (place Trial.Boxes.swimmerHitSwimming swimmerSeen) swimmerSeen
        (place Trial.Boxes.goalHurtWaiting goalSeen) goalSeen)
  , line "nip" "trap" "snapping" "swimmer" "swimming"
      (meeting 16 (place Trial.Boxes.trapHitSnapping trapSeen) trapSeen
        (place Trial.Boxes.swimmerHurtSwimming swimmerSeen) swimmerSeen)
  , line "chase" "swimmer" "swimming" "trap" "resting"
      (meeting 16 (place Trial.Boxes.swimmerHitSwimming swimmerSeen) swimmerSeen
        (place Trial.Boxes.trapHurtResting trapSeen) trapSeen)
  ]

||| Says them, a line each. It takes nothing for that but what the Prelude has.
main : IO ()
main = traverse_ putStrLn meetings
