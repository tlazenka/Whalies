||| What two boxes come to when the game runs.
|||
||| A rule about a hit holds for two rows whose hit box and hurt box have a point in common. How near the two rows have
||| to be for that follows from the boxes, and so does where what is seen of them meets, and in how many cells of the
||| grid the hit counts, since a row is in a cell. `meeting` works that out for a hit box and a hurt box, each where
||| `place` of Slop.Hit puts it, which is what the proofs there are about. So what a design comes to can be read before
||| anybody plays it.
|||
||| The file of a game says the same of its boxes as they are, in its view "meeting", also after somebody has changed
||| one while the game runs. "make test-idris" holds what Idris says of a design to what the file says of the game as
||| it begins. POTSLOP/SLOPBLASTER.md tells the rest.
module Slop.Meet

import Slop.Hit

%default total

||| How often a number holds another, which is one more than `less`: 20 holds 16 once. It counts down with `fuel`, of
||| which as much as the number itself is enough.
whole : (fuel, number, less : Nat) -> Nat
whole Z _ _ = Z
whole (S fuel) number less =
  if notMore (S less) number then S (whole fuel (minus number (S less)) less) else Z

||| How far a number of parts that is less than nothing is from one part less than a whole cell.
short : (cell : Nat) -> (parts : Integer) -> Nat
short cell parts = integerToNat (natToInteger cell - 1 - parts)

||| So many parts in whole cells, counted downwards: with 16 parts to a cell, 15 parts are no cell and 16 are one, and
||| one part less than none is one cell less than none.
cellsOf : (cell : Nat) -> (parts : Integer) -> Integer
cellsOf cell parts =
  if parts >= 0
    then natToInteger (whole (integerToNat parts) (integerToNat parts) (minus cell 1))
    else negate (natToInteger (whole (short cell parts) (short cell parts) (minus cell 1)))

||| What a hit box and a hurt box come to, in a game whose cells have `cell` parts: the two boxes, and what is seen of
||| the row that hits and of the row that is hurt, all four as they are when both rows are in the same place.
|||
||| The numbers are in the order of the view "meeting" of a file. First, for the left, above, the right and below:
||| the hit counts when the row that is hurt is less than so many parts that way from the row that hits. Then the same
||| four for what is seen of the two, which is where they are seen to meet. Then as far as how many cells each way the
||| hit counts, and last in how many cells that is in all.
export
meeting : (cell : Nat) -> (hit, hitterSeen, hurt, hurtSeen : Part) -> List Integer
meeting cell (MkPart hitLeft hitRight hitTop hitBottom) (MkPart mineLeft mineRight mineTop mineBottom)
        (MkPart hurtLeft hurtRight hurtTop hurtBottom) (MkPart theirsLeft theirsRight theirsTop theirsBottom) =
  let fromLeft   = natToInteger hurtRight - natToInteger hitLeft
      fromAbove  = natToInteger hurtBottom - natToInteger hitTop
      fromRight  = natToInteger hitRight - natToInteger hurtLeft
      fromBelow  = natToInteger hitBottom - natToInteger hurtTop
      seenLeft   = natToInteger theirsRight - natToInteger mineLeft
      seenAbove  = natToInteger theirsBottom - natToInteger mineTop
      seenRight  = natToInteger mineRight - natToInteger theirsLeft
      seenBelow  = natToInteger mineBottom - natToInteger theirsTop
      cellsLeft  = cellsOf cell (fromLeft - 1)
      cellsAbove = cellsOf cell (fromAbove - 1)
      cellsRight = cellsOf cell (fromRight - 1)
      cellsBelow = cellsOf cell (fromBelow - 1)
      across     = max 0 (cellsLeft + cellsRight + 1)
      down       = max 0 (cellsAbove + cellsBelow + 1)
  in [fromLeft, fromAbove, fromRight, fromBelow, seenLeft, seenAbove, seenRight, seenBelow,
      cellsLeft, cellsAbove, cellsRight, cellsBelow, across * down]

||| Words with " | " between each two of them, which is how a file says a row.
between : List String -> String
between [] = ""
between [word] = word
between (word :: more) = word ++ " | " ++ between more

||| A meeting as a line: the rule, the row that hits and its state, the row that is hurt and its state, and the
||| numbers, as the view "meeting" of a file has them.
export
line : (rule, hitter, hitterState, hurt, hurtState : String) -> List Integer -> String
line rule hitter hitterState hurt hurtState numbers =
  between ([rule, hitter, hitterState, hurt, hurtState] ++ map show numbers)
