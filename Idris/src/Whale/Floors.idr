||| The levels of the game have a floor, so what Falling.idr says is about them.
|||
||| The type checker finds these proofs, by working out the answer to a question (`evident`). If somebody makes a hole in the
||| floor of a map, tools/levels.py writes that down in Levels.idr, and this module doesn't compile any more.
|||
||| It doesn't go much further than this. The type checker doesn't remember what it has worked out, and a frame of the game
||| would take it forever. So in Guide.idr and Safe.idr the program itself looks for the proof, while it runs.
module Whale.Floors

import public Whale.Falling
import public Whale.Levels
import public Decidable.Decidable

%default total

||| Is this tile a wall?
public export
wall : (t : Tile) -> Dec (t = Wall)
wall Air      = No (\case Refl impossible)
wall Platform = No (\case Refl impossible)
wall Wall     = Yes Refl

||| What can be decided for a number can be decided for all below n.
public export
allBelow : {0 p : Nat -> Type} -> ((k : Nat) -> Dec (p k)) -> (n : Nat) -> Dec ((k : Nat) -> LT k n -> p k)
allBelow decide Z     = Yes (\_, none => absurd none)
allBelow decide (S n) = case (decide 0, allBelow (\k => decide (S k)) n) of
  (Yes first, Yes others) => Yes (\case
    Z     => \_ => first
    (S k) => \less => others k (fromLteSucc less))
  (No no, _) => No (\all => no (all 0 (LTESucc LTEZero)))
  (_, No no) => No (\all => no (\k, less => all (S k) (LTESucc less)))

||| Does the level have a floor?
public export
hasFloor : (l : Level) -> Dec (Floor l)
hasFloor l = allBelow (\c => wall (l.tile c 0)) l.width

||| If Idris can work out that the answer is Yes, it has the proof.
public export
evident : (d : Dec p) -> {auto 0 yes : IsYes d} -> p
evident (Yes prf) = prf

export
floor1 : Floor Levels.level1
floor1 = evident (hasFloor level1)

export
floor2 : Floor Levels.level2
floor2 = evident (hasFloor level2)

export
floor2Tall : Floor Levels.level2Tall
floor2Tall = evident (hasFloor level2Tall)

export
floor3 : Floor Levels.level3
floor3 = evident (hasFloor level3)

||| Whether the whale is between the ends of the level can be decided as well.
public export
inside : (l : Level) -> (x : Place) -> Dec (Inside l x)
inside l = every (\c => isLT c l.width)

||| For one place in one level it is a plain statement: if no bubble caught it, the whale of the first level would be on the
||| ground after at most 101 frames, which is less than two seconds.
firstFall : (end ** fall : Falls Levels.level1 (at 33) (at 101) end ** LTE (frames fall) 101)
firstFall = lands level1 floor1 (at 33) (evident (inside level1 (at 33))) (at 101) (evident (free level1 (at 33) (at 101))) Refl
