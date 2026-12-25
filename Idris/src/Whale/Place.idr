||| Where the whale is, across or up, and the first proofs.
|||
||| IDRIS.MD, at the top of the repository, tells the story of these modules for everybody. They build on each other in this
||| order: Place, Level, Falling, Floors, Moves, Bubbles, World, Guide, Safe.
module Whale.Place

import public Data.Fin
import public Data.Nat

-- Every function has to have an answer for whatever it is given, and to get there in finitely many steps. Functions are
-- proofs here, and one that crashes or runs forever proves nothing.
%default total

||| A place, across or up: whole tiles, and the pixels beyond the last edge. A tile has 32, and `Fin 32` are the numbers
||| below that, so there is no way to write a place that is 40 pixels beyond an edge.
public export
record Place where
  constructor At
  tiles  : Nat
  pixels : Fin 32

||| How many pixels that is
public export
size : Place -> Nat
size (At t p) = finToNat p + t * 32

||| One pixel less. There is nothing below 0.
public export
below : Place -> Place
below (At t     (FS p)) = At t (weaken p)
below (At (S t) FZ)     = At t last
below (At Z     FZ)     = At Z FZ

||| A test that the compiler runs: one pixel below the third edge is pixel 95.
oneTileDown : size (below (At 3 FZ)) = 95
oneTileDown = Refl

||| `weaken` lets a number live among more numbers. It stays the same number.
export
sameNumber : (p : Fin n) -> finToNat (weaken p) = finToNat p
sameNumber FZ     = Refl
sameNumber (FS p) = cong S (sameNumber p)

||| `below` takes one pixel away, and no more. That is so for every place, if it isn't at zero.
export
sizeBelow : (y : Place) -> size y = S n -> size (below y) = n
sizeBelow (At t (FS p)) prf = rewrite sameNumber p in cong pred prf
sizeBelow (At (S t) FZ) prf = cong pred prf
sizeBelow (At Z FZ)     prf = absurd prf

||| The next pixel, if there is one before the edge
public export
further : {n : Nat} -> Fin (S n) -> Maybe (Fin (S n))
further {n = Z}   FZ     = Nothing
further {n = S _} FZ     = Just (FS FZ)
further {n = S _} (FS p) = FS <$> further p

||| One pixel more
public export
above : Place -> Place
above (At t p) = case further p of
  Just q  => At t q
  Nothing => At (S t) FZ

||| The place that is so many pixels from zero
public export
at : Integer -> Place
at n = At (cast (n `div` 32)) (upTo _ (cast (n `mod` 32)))
  where
    upTo : (most : Nat) -> Nat -> Fin (S most)
    upTo _        Z     = FZ
    upTo Z        _     = FZ
    upTo (S most) (S n) = FS (upTo most n)
