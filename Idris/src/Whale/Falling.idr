||| Every fall ends on the ground.
|||
||| In every frame the game (`game_loop` in C/core/wy_game.c) moves a falling whale down if there is room for that. If there
||| is something below it, it is on the ground, but only if it is exactly on a tile; otherwise it goes on falling, where it
||| is. A whale that got into that place would hang in the air for good. `stopsAtEdge` says that there is no such place, in
||| no level, because a falling whale goes one pixel in a frame. With two it would be wrong: see `hangs` in Solutions.idr.
module Whale.Falling

import public Whale.Level

%default total

||| Between two edges, a pixel further down there is nothing that the whale doesn't cover already.
public export
nothingNew : {p : Fin 31} -> Covers (At t (weaken p)) r -> Covers (At t (FS p)) r
nothingNew {p = FZ}   Here = Here
nothingNew {p = FS _} Here = Here
nothingNew {p = FS _} Next = Next

||| What stops a falling whale is an edge: it never hangs between two.
public export
stopsAtEdge : (y : Place) -> Free l x y -> Not (Free l x (below y)) -> y.pixels = FZ
stopsAtEdge (At t FZ) _ _ = Refl
stopsAtEdge (At t (FS p)) isFree stuck = absurd (stuck (\c, across, r, up => isFree c across r (nothingNew up)))

||| The whale is on an edge, and on a platform or above a wall: it is on the ground.
public export
data Rests : Level -> (x, y : Place) -> Type where
  OnWall : y.pixels = FZ -> Not (Free l x (below y)) -> Rests l x y
  On     : y.pixels = FZ -> OnPlatform l x y -> Rests l x y

||| Is it on the ground here?
public export
rests : (l : Level) -> (x, y : Place) -> Dec (Rests l x y)
rests l x y = case (decEq y.pixels FZ, free l x (below y), onPlatform l x y) of
  (No between, _, _)          => No (\case OnWall edge _ => between edge
                                           On edge _     => between edge)
  (Yes edge, No stuck, _)     => Yes (OnWall edge stuck)
  (Yes edge, _, Yes on)       => Yes (On edge on)
  (Yes _, Yes lower, No off)  => No (\case OnWall _ stuck => stuck lower
                                           On _ on        => off on)

||| One frame of a fall takes the whale from y to next, and maybe to the ground. There is no fourth way, for a whale that
||| stays where it is and isn't on the ground.
public export
data Frame : Level -> (x, y, next : Place) -> (grounded : Bool) -> Type where
  Stays   : y.pixels = FZ -> Not (Free l x (below y))       -> Frame l x y y True
  Arrives : Free l x (below y) -> Rests l x (below y)       -> Frame l x y (below y) True
  Sinks   : Free l x (below y) -> Not (Rests l x (below y)) -> Frame l x y (below y) False

||| What the game does in a frame of a fall
public export
frame : (l : Level) -> (x, y : Place) -> Free l x y -> (next ** grounded ** Frame l x y next grounded)
frame l x y isFree = case free l x (below y) of
  No stuck  => (y ** True ** Stays (stopsAtEdge y isFree stuck) stuck)
  Yes lower => case rests l x (below y) of
    Yes ground => (below y ** True ** Arrives lower ground)
    No none    => (below y ** False ** Sinks lower none)

||| It is free after that, too.
public export
freeAfter : Free l x y -> Frame l x y next grounded -> Free l x next
freeAfter isFree (Stays _ _)     = isFree
freeAfter _      (Arrives low _) = low
freeAfter _      (Sinks low _)   = low

||| A fall is a number of frames, and the last one ends on the ground.
public export
data Falls : Level -> (x, y, end : Place) -> Type where
  Last : Frame l x y end True -> Falls l x y end
  Then : Frame l x y next False -> Falls l x next end -> Falls l x y end

||| How many frames it takes
public export
frames : Falls l x y end -> Nat
frames (Last _)   = 1
frames (Then _ f) = S (frames f)

||| The lowest row is a wall all the way.
public export
Floor : Level -> Type
Floor l = (c : Nat) -> LT c l.width -> l.tile c 0 = Wall

||| The whale is between the left and the right end of the level.
public export
Inside : Level -> Place -> Type
Inside l x = (c : Nat) -> Covers x c -> LT c l.width

||| A whale that is free isn't at the very bottom, where the floor is.
notAtBottom : Floor l -> (x : Place) -> Inside l x -> (y : Place) -> size y = 0 -> Not (Free l x y)
notAtBottom floor (At c _) inside (At Z FZ) _ isFree = isFree c Here 0 Here (floor c (inside c Here))
notAtBottom _ (At _ _) _ (At (S _) FZ) prf _ = absurd prf
notAtBottom _ (At _ _) _ (At _ (FS _)) prf _ = absurd prf

||| Every fall ends on the ground, after at most as many frames as the whale has pixels below it. That is for every level
||| that has a floor, those that nobody has drawn yet included.
public export
lands : (l : Level) -> Floor l -> (x : Place) -> Inside l x ->
        (y : Place) -> Free l x y -> {n : Nat} -> size y = n ->
        (end ** fall : Falls l x y end ** LTE (frames fall) n)
lands l floor x inside y isFree {n = Z}   prf = void (notAtBottom floor x inside y prf isFree)
lands l floor x inside y isFree {n = S _} prf = case frame l x y isFree of
  (end ** True  ** final)          => (end ** Last final ** LTESucc LTEZero)
  (_   ** False ** Sinks low none) =>
    let (end ** rest ** inTime) = lands l floor x inside (below y) low (sizeBelow y prf)
    in (end ** Then (Sinks low none) rest ** LTESucc inTime)
