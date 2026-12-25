||| A whale that can't be in a wall
|||
||| A position has a field with the proof that no part of the whale is in a wall there, so there is none without one. `move`,
||| one frame of the game for the whale, has the type `Whale l -> Whale l`, and that says that it never takes the whale into
||| a wall.
|||
||| What no type can say is that these are the rules of the game. Recordings.idr holds them to recordings of the original,
||| and in Inside.idr the C version has its whale moved by `move`.
module Whale.Moves

import public Whale.Falling
import public Decidable.Decidable
import public Data.Maybe

%default total

||| Where the whale is, and the proof that no part of it is in a wall there
public export
record Position (l : Level) where
  constructor MkPosition
  x, y   : Place
  isFree : Free l x y

||| The way to get a position is to ask for one. There is none in a wall.
public export
position : (l : Level) -> (x, y : Place) -> Maybe (Position l)
position l x y = case free l x y of
  Yes isFree => Just (MkPosition x y isFree)
  No _       => Nothing

||| On the ground, on the way up after a bounce, on the way down from it, or falling
public export
data Mode = Grounded | Rising | Sinking | Falling

public export
Eq Mode where
  Grounded == Grounded = True
  Rising   == Rising   = True
  Sinking  == Sinking  = True
  Falling  == Falling  = True
  _        == _        = False

||| The whale, and all that the game keeps about it
public export
record Whale (l : Level) where
  constructor MkWhale
  position       : Position l
  mode           : Mode
  sideways       : Bool      -- is it going to the target?
  speedX, speedY : Nat       -- pixels in a frame
  target         : Integer   -- where its middle is going
  takeoff        : Integer   -- how high it was when it bounced
  ceiling        : Double    -- how much of a jump there is room for
  dead           : Bool

||| So many pixels to the right, or up
public export
plus : Place -> Nat -> Place
plus p Z     = p
plus p (S n) = plus (above p) n

||| So many pixels to the left, or down
public export
minus : Place -> Nat -> Place
minus p Z     = p
minus p (S n) = minus (below p) n

public export
inPixels : Place -> Integer
inPixels = cast . size

||| How far the whale is to the right, and up
public export
(.across), (.up) : Whale l -> Integer
w.across = inPixels w.position.x
w.up     = inPixels w.position.y

||| Is there a wall so many pixels below it?
public export
overWall : {l : Level} -> Whale l -> Bool
overWall w = isNo (free l w.position.x (minus w.position.y w.speedY))

||| Is it on a platform?
public export
overPlatform : {l : Level} -> Whale l -> Bool
overPlatform w = isYes (onPlatform l w.position.x w.position.y)

||| Towards its target, as far as its speed and the walls allow
public export
sidewards : {l : Level} -> Whale l -> Whale l
sidewards w = if not (w.sideways && (not w.dead || w.mode == Grounded)) then w else
    let next   = fromMaybe w.position (fastest w.speedX)
        x      = inPixels next.x
        inside = x <= end l.width && w.up <= end l.height
        there  = abs way < cast w.speedX || x == end l.width || x == 0
    in { position := if inside then next else w.position
       , sideways := isJust (fastest w.speedX) && inside && not there } w
  where
    way : Integer
    way = w.target - (w.across + 16)

    end : Nat -> Integer
    end tiles = cast tiles * 32 - 32

    fastest : Nat -> Maybe (Position l)
    fastest Z     = Nothing
    fastest (S n) = position l (if way > 0 then plus w.position.x (S n) else minus w.position.x (S n)) w.position.y
                    <|> fastest n

||| How fast a jump goes on, so many pixels above the place of its bounce, or whether it turns. The game has no formula for
||| this, but a list of speeds for heights: 3 pixels a frame at first, then 2, then 1, and at 90 pixels it turns. The way
||| down is the same list backwards.
|||
||| There is nothing to prove about these numbers, and nothing to make nicer. 45 times 52/90 is 26, but `45 * (52 / 90.0)` is
||| 25.999999999999996, and a whale that bumps its head after 52 pixels comes down at another speed because of it.
public export
arc : Whale l -> Whale l
arc w = if height <= 0 then { mode := Falling } w else
        if part 45 then { speedY := 3 } w else
        if part 75 then { speedY := 2 } w else
        if part 87 && w.ceiling >= 4 / 5.0 then { speedY := 2 } w else
        if part 90 then { speedY := 1 } w else
        { speedY := 1, mode := Sinking } w
  where
    height : Integer
    height = w.up - w.takeoff

    part : Double -> Bool
    part of90 = cast height <= of90 * w.ceiling

||| Under a ceiling a jump turns, and `ceiling` says how much of a jump it was.
public export
bump : {l : Level} -> Whale l -> Whale l
bump w =
  if w.up + 32 < cast l.height * 32 && isYes (free l w.position.x (plus w.position.y w.speedY)) then w else
  case w.mode of
    Rising  => let part = cast (w.up - w.takeoff) / 90.0
               in { speedY := 1, ceiling := part, mode := if part < 1 / 3.0 then Falling else Sinking } w
    Sinking => w
    _       => { mode := Falling } w

||| Up or down, for a whale that came to its place from another one, `last`, in this frame
public export
vertical : (water : Bool) -> {l : Level} -> (last : Whale l) -> Whale l -> Whale l
vertical water last now = if now.mode == Grounded then now else
    let slow   : Whale l := { speedX := 2 } now
        turned = bump slow
        w      : Whale l := if water then { ceiling := 0.5, speedY := 1 } turned else turned
    in case w.mode of
         Falling => fall w
         Rising  => arrive (arc (to (plus w.position.y w.speedY) w))
         _       => arrive (arc (to (minus w.position.y w.speedY) w))
  where
    to : Place -> Whale l -> Whale l
    to y w = { position := fromMaybe w.position (position l w.position.x y) } w

    -- On its way to the side it now makes for the place where it was at the start of this frame, and not for the end of it.
    -- That is what the original does. Only a recording could tell.
    land : Whale l -> Whale l
    land w = { mode := Grounded, speedX := 3, target := last.across + 16, takeoff := w.up } w

    fall : Whale l -> Whale l
    fall w =
      let (next ** grounded ** drop) = frame l w.position.x w.position.y w.position.isFree
          lower = MkPosition w.position.x next (freeAfter w.position.isFree drop)
          after : Whale l := { position := lower, speedY := 1 } w
      in if grounded then land after else after

    arrive : Whale l -> Whale l
    arrive w = if w.mode == Rising || not (overPlatform w || overWall w) then w else
               if w.position.y.pixels == FZ then land w else { mode := Falling } w

||| Off a ledge
public export
ledge : {l : Level} -> Whale l -> Whale l
ledge w = if (w.mode == Grounded || w.mode == Falling) && not (overPlatform w) && not (overWall w)
             then { mode := Falling, sideways := False, speedY := 1 } w else w

||| One frame of the game for the whale. Its type says that this never takes it into a wall.
public export
move : (water : Bool) -> {l : Level} -> Whale l -> Whale l
move water w = ledge (vertical water w (sidewards w))
