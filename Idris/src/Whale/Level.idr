||| What is in the whale's way
|||
||| The questions about that are answered with more than yes or no. `Dec p` is either `Yes`, with a proof of `p`, or `No`,
||| with a proof that there can't be one. So `free` can't say `Yes` where the whale is in a wall.
module Whale.Level

import public Whale.Place
import public Decidable.Equality

%default total

||| Nothing, a platform, where the whale can come to rest, or a wall
public export
data Tile = Air | Platform | Wall

||| Mainly a function that says what is where. Columns are counted from the left and rows from the bottom. A platform is
||| marked where the whale stands, and not a row below that.
public export
record Level where
  constructor MkLevel
  width, height : Nat
  tile : (column, row : Nat) -> Tile

||| The whale is as large as a tile. From place p on it covers some of tile t: of the one that p is in, and also of the next
||| one if p is beyond the edge.
public export
data Covers : Place -> Nat -> Type where
  Here : Covers (At t p) t
  Next : Covers (At t (FS p)) (S t)

||| No part of the whale is in a wall: for every column that it covers, and for every row, the tile there isn't one.
public export
Free : Level -> (x, y : Place) -> Type
Free l x y = (c : Nat) -> Covers x c -> (r : Nat) -> Covers y r -> Not (l.tile c r = Wall)

||| A part of the whale is on a platform.
public export
OnPlatform : Level -> (x, y : Place) -> Type
OnPlatform l x y = (c ** (Covers x c, (r ** (Covers y r, l.tile c r = Platform))))

||| Is this tile something else than a wall?
public export
notWall : (t : Tile) -> Dec (Not (t = Wall))
notWall Air      = Yes (\case Refl impossible)
notWall Platform = Yes (\case Refl impossible)
notWall Wall     = No (\no => no Refl)

||| Is it a platform?
public export
platform : (t : Tile) -> Dec (t = Platform)
platform Air      = No (\case Refl impossible)
platform Platform = Yes Refl
platform Wall     = No (\case Refl impossible)

||| What can be decided for a tile can be decided for all that the whale covers ...
public export
every : {0 p : Nat -> Type} -> ((t : Nat) -> Dec (p t)) -> (at : Place) -> Dec ((t : Nat) -> Covers at t -> p t)
every decide (At t FZ) = case decide t of
  Yes yes => Yes (\_, Here => yes)
  No no   => No (\all => no (all t Here))
every decide (At t (FS _)) = case (decide t, decide (S t)) of
  (Yes here, Yes next) => Yes (\_, covers => case covers of { Here => here; Next => next })
  (No no, _)           => No (\all => no (all t Here))
  (_, No no)           => No (\all => no (all (S t) Next))

||| ... and for one of them.
public export
some : {0 p : Nat -> Type} -> ((t : Nat) -> Dec (p t)) -> (at : Place) -> Dec (t ** (Covers at t, p t))
some decide (At t FZ) = case decide t of
  Yes yes => Yes (t ** (Here, yes))
  No no   => No (\case (_ ** (Here, yes)) => no yes)
some decide (At t (FS _)) = case (decide t, decide (S t)) of
  (Yes yes, _)    => Yes (t ** (Here, yes))
  (_, Yes yes)    => Yes (S t ** (Next, yes))
  (No no, No non) => No (\case (_ ** (Here, yes)) => no yes
                               (_ ** (Next, yes)) => non yes)

||| Is the whale free here? "For every column and every row" is `every` twice.
public export
free : (l : Level) -> (x, y : Place) -> Dec (Free l x y)
free l x y = every (\c => every (\r => notWall (l.tile c r)) y) x

||| Is a part of it on a platform?
public export
onPlatform : (l : Level) -> (x, y : Place) -> Dec (OnPlatform l x y)
onPlatform l x y = some (\c => some (\r => platform (l.tile c r)) y) x

||| The nth of a list, counted from 0
public export
nth : Nat -> List a -> Maybe a
nth _     []        = Nothing
nth Z     (x :: _)  = Just x
nth (S n) (_ :: xs) = nth n xs

||| A drawn level, from the bottom up: # is a wall, _ a platform, and everything else is air.
public export
fromRows : (width : Nat) -> (rows : List String) -> Level
fromRows width rows = MkLevel width (length rows) at
  where
    -- `assert_total` is a promise that Idris can't check, and the only one in the proofs: `prim__strIndex` is asked only for
    -- characters that are there. It holds if every row is as wide as the level says, and tools/levels.py sees to that.
    at : Nat -> Nat -> Tile
    at column row = if column >= width then Air else
      case nth row rows of
        Nothing    => Air
        Just drawn => case assert_total (prim__strIndex drawn (cast column)) of
          '#' => Wall
          '_' => Platform
          _   => Air
