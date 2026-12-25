||| What a bubble does to the whale, and what a finger does to a bubble
|||
||| A new bubble grows from nothing to a radius of 22 pixels. A finger that touches it takes hold of it. Then it swells to
||| 64, around the finger, and goes where the finger goes. When it is let go it shrinks again, and one that is let go before
||| it has swollen bursts. Each of these changes takes a tenth of a second.
|||
||| A bubble never moves the whale. It only tells it where to go, and `move` does the going.
module Whale.Bubbles

import public Whale.Moves

%default total

||| A place in the level, or the way from one to another
public export
Spot : Type
Spot = (Double, Double)

||| Something that is under way with a bubble
public export
data Change
  = Resize Double Double Nat
  | Grabbed
  | Swell Double Nat
  | Shift Spot Spot Spot Nat
  | Send Double Nat

||| A bubble. Several changes can go on at once: somebody who is quick lets it go while it is still swelling, and takes hold
||| of it again. Then the change that began last has the last word about the size, and each adds its share to the place.
public export
record Bubble where
  constructor MkBubble
  x, y    : Double          -- its middle
  radius  : Double
  there   : Bool            -- it has arrived where it was sent
  held    : Maybe Spot      -- a finger has hold of it, so far from its middle
  left    : Nat             -- so many times it can still throw the whale up before it bursts
  changes : List Change

||| The number between these two that is closest to n
public export
between : Double -> Double -> Double -> Double
between low high n = if n < low then low else if n > high then high else n

||| Does the whale touch a circle? The whale is a square, so this takes the point of it that is closest to the middle of the
||| circle. Both are a bit smaller for the game than they look: it takes a pixel off the circle, and off the left and right
||| of the whale.
public export
touches : Whale l -> (x, y, radius : Double) -> Bool
touches w x y radius =
  let left   = cast w.across
      bottom = cast w.up
      across = x - between (left + 1) (left + 30) x
      up     = y - between bottom (bottom + 31) y
  in across * across + up * up < (radius - 1) * (radius - 1)

||| Is the whale high enough above the bubble to be thrown up?
public export
above : Whale l -> Bubble -> Bool
above w b = cast w.up + 16 - b.y >= b.radius

||| Upwards from the top half of a bubble, and to the side from the rest of it. If the whale is also off the bubble's middle,
||| by half a radius or more, it jumps to that side, for a tile and a half. A whale that is pushed keeps going until
||| something stops it.
public export
bounce : {l : Level} -> Bubble -> Whale l -> Whale l
bounce b w =
    if above w b
       then { mode := Rising, ceiling := 1, takeoff := w.up, speedY := 3
            , sideways := aside, speedX := if aside then 3 else w.speedX
            , target := middle + (if across > 0 then 48 else -48) } w
       else { sideways := True, speedX := 3, target := if across > 0 then cast l.width * 32 - 32 else 0 } w
  where
    middle : Integer
    middle = w.across + 16

    across : Double
    across = cast middle - b.x

    aside : Bool
    aside = abs across >= b.radius / 2

||| In the very middle of the whale a bubble bursts without a bounce.
public export
swallows : Whale l -> Bubble -> Bool
swallows w b = abs (cast w.across + 16 - b.x) <= 2 && abs (cast w.up + 16 - b.y) <= 2

||| What can come of it when there are a whale and a bubble
public export
data Meeting : Level -> Type where
  Missed    : Meeting l
  Swallowed : Meeting l
  Bounced   : (after : Whale l) -> Meeting l

||| What comes of it when there are this whale and this bubble
public export
meeting : {l : Level} -> Whale l -> Bubble -> Meeting l
meeting w b =
  if not (b.there && touches w b.x b.y b.radius) then Missed else
  if swallows w b then Swallowed else Bounced (bounce b w)

||| On its way up, and when it is dead, the whale goes through bubbles.
public export
passes : Whale l -> Bool
passes w = w.dead || w.mode == Rising

||| How much of a change is done in its nth frame, if the first one is 0. cocos2d adds up the time in every frame and looks
||| how much of the tenth of a second is over. The first frame counts for nothing, so a change ends in the seventh. This has
||| to add up as well, as six times a sixtieth is not quite the same.
public export
part : Nat -> Double
part n = min 1 (time n / 0.10000000149011612)
  where
    time : Nat -> Double
    time Z     = 0
    time (S n) = time n + 0.01666666753590107

||| What is left of a number when there are only 24 bits for its digits. The game keeps sizes that way.
public export
single : Double -> Double
single n = let much = n * 536870913 in much - (much - n)

||| How large a bubble is on the way from one size to another
size : (from, to : Double) -> Nat -> Double
size from to n = single (from + single (to - from) * part n)

||| The same done with both coordinates
public export
each : (Double -> Double -> Double) -> Spot -> Spot -> Spot
each f (x, y) (u, v) = (f x u, f y v)

||| One frame of a change. If there is more to come, that goes to the end of the list. Nothing is left of a bubble when it
||| bursts.
onwards : Change -> Bubble -> Maybe Bubble
onwards change b = case change of
    -- From one size to another
    Resize from to n => Just (more (Resize from to) n ({ radius := size from to n } b))
    -- A finger has taken hold of it, and now it swells. If it isn't held any more at the end of that, it bursts.
    Grabbed          => Just ({ changes $= (++ [Swell b.radius 1]) } b)
    Swell from n     => if n >= 6 && isNothing b.held then Nothing else
                        Just (more (Swell from) n ({ radius := size from 64 n } b))
    -- To another place: from there, it was here last, and it is so far
    Shift from last by n =>
      let from   = each (+) from (each (-) (b.x, b.y) last)
          (x, y) = each (\from, by => from + by * part n) from by
      in Just (more (Shift from (x, y) by) n ({ x := x, y := y } b))
    -- A new one for a finger far below the whale grows first and then goes there. Until it has arrived nothing touches it.
    Send to n        => Just (if n >= 12 then { y := b.y + (to - b.y), radius := 22, there := True } b
                                         else { changes $= (++ [Send to (S n)]) } b)
  where
    more : (Nat -> Change) -> Nat -> Bubble -> Bubble
    more change n b = if n >= 6 then b else { changes $= (++ [change (S n)]) } b

||| One frame of all that is under way with a bubble
public export
tick : Bubble -> Maybe Bubble
tick b = case b.changes of
  []      => Just b
  changes => foldlM (\b, change => onwards change b) ({ changes := [] } b) changes

||| Is there nothing under way with any of them?
public export
allDone : List Bubble -> Bool
allDone []        = True
allDone (b :: bs) = case b.changes of
  [] => allDone bs
  _  => False

||| The same for all of them. Mostly there is nothing to do.
public export
tickAll : List Bubble -> List Bubble
tickAll bs = if allDone bs then bs else mapMaybe tick bs

||| Can a finger take hold of it from there? Five pixels next to it will do.
public export
reaches : Spot -> Bubble -> Bool
reaches (x, y) b = let (across, up, reach) = (b.x - x, b.y - y, b.radius + 5)
                   in b.there && isNothing b.held && across * across + up * up < reach * reach

||| On its way to another place
shift : (to : Spot) -> Bubble -> Change
shift to b = Shift (b.x, b.y) (b.x, b.y) (each (-) to (b.x, b.y)) 0

||| It is going to swell to 64 / 22 of its size, and then the finger is so much further from its middle.
public export
take : Spot -> Bubble -> Bubble
take finger b =
  let away = each (\finger, middle => (finger - middle) / 0.34375) finger (b.x, b.y)
  in { held := Just away, changes $= (++ [shift (each (-) finger away) b, Grabbed]) } b

||| The finger takes hold of the first one that it reaches, if there is one.
public export
grab : Spot -> List Bubble -> Maybe (List Bubble)
grab finger []        = Nothing
grab finger (b :: bs) = if reaches finger b then Just (take finger b :: bs) else (b ::) <$> grab finger bs

||| The one that it holds goes along, if there is one.
public export
carry : Spot -> List Bubble -> Maybe (List Bubble)
carry finger []        = Nothing
carry finger (b :: bs) = case b.held of
  Nothing   => (b ::) <$> carry finger bs
  Just away => let (x, y) = each (-) finger away in Just ({ x := x, y := y } b :: bs)

||| It shrinks around the place where the finger was.
public export
release : Bubble -> Bubble
release b = case b.held of
  Nothing   => b
  Just away => let to = each (\middle, away => middle + away * 0.65625) (b.x, b.y) away
               in { held := Nothing, changes $= (++ [shift to b, Resize b.radius 22 0]) } b
