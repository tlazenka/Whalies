||| Who hits whom, where, and why that is fair.
|||
||| A row of a game hits with one box and can be hurt in another, and both are measured from what is seen of the row. The
||| types here see to it that the boxes are generous to whoever plays: one that could hurt the player lies inside what is
||| seen, with some parts to spare, and is small, and one that the player has to get lies around it. A box that is not
||| generous is no `Box`, and a rule about a hit that there cannot be is no `HitRule`, so a game that has either does
||| not compile.
|||
||| SlopBlaster's schema writes the boxes and the rules of a game as a module that builds on this one ("make gen"), and
||| "make test-idris" has Idris check them. POTSLOP/SLOPBLASTER.md tells the rest.
module Slop.Hit

import public Data.Nat

-- Every function has to have an answer for whatever it is given. Functions are proofs here, and one without an answer
-- proves nothing.
%default total

-- ---- who hits whom

||| On which side a row is, as far as hitting goes: what somebody plays, what is against that and can be hit back, what
||| is against it and cannot, and what the player is after.
public export
data Side = Player | Enemy | Hazard | Target

||| Which side hits which. There is no fifth way: the rows of the player do not hit each other, and nothing hits a
||| hazard.
public export
data CanHit : (hitter, hurt : Side) -> Type where
  PlayerHitsEnemy  : CanHit Player Enemy
  PlayerGetsTarget : CanHit Player Target
  EnemyHitsPlayer  : CanHit Enemy Player
  HazardHitsPlayer : CanHit Hazard Player

||| A rule of a game about a hit: what it is called, and the sides of the row that hits and of the row that is hurt.
||| Idris finds out by itself whether the one can hit the other, and there is no rule if it cannot.
public export
data HitRule : Type where
  MkHitRule : (name : String) -> (hitter, hurt : Side) -> {auto 0 fair : CanHit hitter hurt} -> HitRule

-- ---- where

||| The two boxes of a row: where it hits, and where it can be hurt.
public export
data Kind = Hit | Hurt

||| How a box lies: inside what is seen of its row, or around it.
public export
data Fit = Inside | Around

||| How a box has to lie to be generous to whoever plays. Where the player can be hurt, and where what is against the
||| player hits, is inside what is seen: nobody is hit by what does not seem to touch them. Where the player hits, and
||| where the others can be hurt, is around it: nobody misses what they seem to have got. A hazard cannot be hurt and a
||| target does not hit, so those boxes have no way to lie.
public export
data Fits : Side -> Kind -> Fit -> Type where
  PlayerHurtInside : Fits Player Hurt Inside
  PlayerHitsAround : Fits Player Hit Around
  EnemyHitsInside  : Fits Enemy Hit Inside
  EnemyHurtAround  : Fits Enemy Hurt Around
  HazardHitsInside : Fits Hazard Hit Inside
  TargetGotAround  : Fits Target Hurt Around

-- ---- how small

||| What a game holds its boxes to, where they lie inside what is seen. Such a box keeps `grace` parts of a cell away
||| from every edge. And it is small: where the player can be hurt, no more than one part in `hurtIn` of what is seen,
||| across and down, and where what is against the player hits, no more than one part in `hitIn`. With 1 a box can be
||| all that the edges leave. The shooters of Cave, whose ships can be hurt in a few pixels, are what more is after.
public export
data Standard : Type where
  MkStandard : (grace, hurtIn, hitIn : Nat) -> Standard

||| The parts that a box inside what is seen keeps away from every edge.
public export
spare : Standard -> Nat
spare (MkStandard grace _ _) = grace

||| One part in how many of what is seen a box inside it can be, for a row on this side. The player's is where they
||| can be hurt, and anybody else's is where they hit.
public export
oneIn : Standard -> Side -> Nat
oneIn (MkStandard _ hurtIn _) Player = hurtIn
oneIn (MkStandard _ _ hitIn) _ = hitIn

||| Whether a number is not more than another.
public export
notMore : Nat -> Nat -> Bool
notMore Z _ = True
notMore (S _) Z = False
notMore (S a) (S b) = notMore a b

||| Whether a box that is so wide, or so high, is small enough for what is seen of its row, which is `seen` wide, or
||| high.
public export
smallEnough : Standard -> Side -> (box, seen : Nat) -> Bool
smallEnough standard side box seen = notMore (box * oneIn standard side) seen

||| That the answer to a question is yes. There is no saying so of one whose answer is no.
public export
data IsSo : Bool -> Type where
  ItIs : IsSo True

||| A box of a row on a side, of a kind, in a game that holds its boxes to a standard, for a row of which so much is
||| seen: `wide` parts across and `high` parts down. The four numbers say how far the box is from the left, upper,
||| right and lower edge of what is seen.
public export
data Box : Standard -> (wide, high : Nat) -> Side -> Kind -> Type where
  ||| Inside what is seen, by so much. It takes a side and a kind for which that is generous, the standard's `grace`
  ||| or more on every side, and what that leaves has to be small enough for the side, across and down.
  Shrunk : (left, top, right, bottom : Nat) ->
           {auto 0 fits : Fits side kind Inside} ->
           {auto 0 leftSpare : LTE (spare standard) left} ->
           {auto 0 topSpare : LTE (spare standard) top} ->
           {auto 0 rightSpare : LTE (spare standard) right} ->
           {auto 0 bottomSpare : LTE (spare standard) bottom} ->
           {auto 0 narrow : IsSo (smallEnough standard side (minus wide (left + right)) wide)} ->
           {auto 0 low : IsSo (smallEnough standard side (minus high (top + bottom)) high)} ->
           Box standard wide high side kind
  ||| Around what is seen, by so much. It takes a side and a kind for which that is generous.
  Grown : (left, top, right, bottom : Nat) ->
          {auto 0 fits : Fits side kind Around} ->
          Box standard wide high side kind
  ||| No box: in this state the row does not hit, or cannot be hurt.
  NoBox : Box standard wide high side kind

-- ---- and why that is fair

||| A part of the plane, in parts of a cell: from its left edge to before its right edge, and from its upper edge to
||| before its lower edge. The numbers grow to the right and downwards, as they do on a screen, from a corner that
||| nothing is to the left of or above.
public export
data Part : Type where
  MkPart : (left, right, top, bottom : Nat) -> Part

||| How far a box is from the left, upper, right and lower edge of what is seen.
public export
data Margins : Type where
  MkMargins : (left, top, right, bottom : Nat) -> Margins

||| The part inside another, so far from its edges. If the other is too small for that, there is nothing in it.
public export
inside : Margins -> Part -> Part
inside (MkMargins l t r b) (MkPart w e n s) = MkPart (w + l) (minus e r) (n + t) (minus s b)

||| The part around another, so far beyond its edges.
public export
around : Margins -> Part -> Part
around (MkMargins l t r b) (MkPart w e n s) = MkPart (minus w l) (e + r) (minus n t) (s + b)

||| Where a box is, for a row of which this much is seen.
public export
place : Box standard wide high side kind -> Part -> Part
place (Shrunk l t r b) seen = inside (MkMargins l t r b) seen
place (Grown l t r b) seen = around (MkMargins l t r b) seen
place NoBox seen = MkPart 0 0 0 0

||| A point is in a part: not before its left and upper edge, and before its right and lower edge.
public export
data Covers : Part -> (x, y : Nat) -> Type where
  MkCovers : LTE w x -> LT x e -> LTE n y -> LT y s -> Covers (MkPart w e n s) x y

||| Two parts touch: they have a point in common. That is what the game asks about two boxes (slop_touch in
||| runtime/slop.c), and its tests hold it to that.
public export
data Touch : Part -> Part -> Type where
  Shared : (x, y : Nat) -> Covers p x y -> Covers q x y -> Touch p q

-- What it takes to know about numbers for that. Data.Nat has all of it under other names; it is here so that it is
-- plain what the proofs rest on.

||| No number is more than itself.
notMoreThanItself : (a : Nat) -> LTE a a
notMoreThanItself Z = LTEZero
notMoreThanItself (S a) = LTESucc (notMoreThanItself a)

||| What is not more than a number is not more than the next one.
notMoreThanTheNext : LTE a b -> LTE a (S b)
notMoreThanTheNext LTEZero = LTEZero
notMoreThanTheNext (LTESucc ab) = LTESucc (notMoreThanTheNext ab)

||| What is not more than a second number, which is not more than a third, is not more than the third.
notMoreThrough : LTE a b -> LTE b c -> LTE a c
notMoreThrough LTEZero _ = LTEZero
notMoreThrough (LTESucc ab) (LTESucc bc) = LTESucc (notMoreThrough ab bc)

||| Adding to a number does not make it less.
notLessForAdding : (a, b : Nat) -> LTE a (a + b)
notLessForAdding Z b = LTEZero
notLessForAdding (S a) b = LTESucc (notLessForAdding a b)

||| Taking away from a number does not make it more.
notMoreForTaking : (a, b : Nat) -> LTE (minus a b) a
notMoreForTaking Z b = LTEZero
notMoreForTaking (S a) Z = notMoreThanItself (S a)
notMoreForTaking (S a) (S b) = notMoreThanTheNext (notMoreForTaking a b)

||| What is inside a part is part of it: a point in the one is in the other.
export
insideIsPart : (m : Margins) -> (p : Part) -> Covers (inside m p) x y -> Covers p x y
insideIsPart (MkMargins l t r b) (MkPart w e n s) (MkCovers wx xe ny ys) =
  MkCovers (notMoreThrough (notLessForAdding w l) wx) (notMoreThrough xe (notMoreForTaking e r))
           (notMoreThrough (notLessForAdding n t) ny) (notMoreThrough ys (notMoreForTaking s b))

||| A part is part of what is around it: a point in the one is in the other.
export
aroundHasPart : (m : Margins) -> (p : Part) -> Covers p x y -> Covers (around m p) x y
aroundHasPart (MkMargins l t r b) (MkPart w e n s) (MkCovers wx xe ny ys) =
  MkCovers (notMoreThrough (notMoreForTaking w l) wx) (notMoreThrough xe (notLessForAdding e r))
           (notMoreThrough (notMoreForTaking n t) ny) (notMoreThrough ys (notLessForAdding s b))

||| Nobody is hit by what does not seem to touch them. Where a box inside what is seen of one row touches a box inside
||| what is seen of another, what is seen of the two touches.
export
noUnfairHit : (a, b : Margins) -> (hitter, hurt : Part) ->
              Touch (inside a hitter) (inside b hurt) -> Touch hitter hurt
noUnfairHit a b hitter hurt (Shared x y inHitter inHurt) =
  Shared x y (insideIsPart a hitter inHitter) (insideIsPart b hurt inHurt)

||| Nobody misses what they seem to have got. Where what is seen of two rows touches, a box around the one touches a box
||| around the other.
export
noUnfairMiss : (a, b : Margins) -> (hitter, hurt : Part) ->
               Touch hitter hurt -> Touch (around a hitter) (around b hurt)
noUnfairMiss a b hitter hurt (Shared x y inHitter inHurt) =
  Shared x y (aroundHasPart a hitter inHitter) (aroundHasPart b hurt inHurt)
