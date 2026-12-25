||| A level that is being played: the whale, and all that there is around it, a finger included
|||
||| `step` is one frame of it. Everything here is as in the original, down to the last digit, because a bubble that is off by
||| a hair may miss the whale. IMPLEMENTATION.MD says how that is tested.
module Whale.World

import public Whale.Bubbles
import Data.List

%default total

||| A flame burns always, or in turns with others.
public export
data Burns = Always | Odd | Even

public export
Eq Burns where
  Always == Always = True
  Odd    == Odd    = True
  Even   == Even   = True
  _      == _      = False

public export
record Flame where
  constructor MkFlame
  x, y  : Integer
  burns : Burns

||| A coin is known by the place of its middle.
public export
Coin : Type
Coin = (Integer, Integer)

||| What can be different from game to game: the three modes that the menu offers, and the size of the phone
public export
record Rules where
  constructor MkRules
  bounces : Nat         -- so many times a bubble throws the whale up, and then it bursts
  middle  : Bool        -- a bubble can go under the middle of the whale, too
  endless : Bool        -- bubbles never burst, as a prize for whoever has got through all levels
  screen  : Integer     -- the height of the screen: 568 pixels, or 480 on older phones. All are 320 pixels wide.

||| The first of the game's three modes, on a newer phone
public export
usual : Rules
usual = MkRules 2 False False 568

||| A level with all that is in it
public export
record Course where
  constructor MkCourse
  rules          : Rules
  level          : Level
  startX, startY : Integer
  goal           : (Integer, Integer)
  water          : Bool
  bubbles        : List (Integer, Integer)
  coins          : List Coin
  flames         : List Flame

||| What the finger is doing. The game remembers where it has come down, and forgets that as soon as it moves.
public export
data Finger = Up | Resting Spot | Moving

||| A level that is being played. In a `World course1` the whale can't be in a wall of the first level.
public export
record World (c : Course) where
  constructor MkWorld
  whale   : Whale c.level
  bubbles : List Bubble
  finger  : Finger
  frame   : Integer                    -- of the display
  coins   : List Coin                  -- those that are still there
  won     : Bool                       -- the whale has got to the goal, and nothing moves any more
  camera  : (Double, Double)           -- how far the level is moved to the right and up, in pixels

||| Where the camera should be to look at the middle of the whale, but not beyond the ends of the level
public export
view : (c : Course) -> Whale c.level -> (Double, Double)
view c w = (from 320 c.level.width w.across, from (cast c.rules.screen) c.level.height w.up)
  where
    from : (screen : Double) -> (tiles : Nat) -> Integer -> Double
    from screen tiles place = let half = 0.5 * screen in half - min (max (cast place + 16) half) (cast tiles * 32 - half)

||| The game's first frame shows the whale where it starts, and it falls. There is none if that is in a wall. No map is like
||| that, but this is for any.
public export
start : (c : Course) -> Maybe (World c)
start c = do
  begin <- position c.level (at c.startX) (at c.startY)
  let w = MkWhale begin Falling False 1 1 0 0 1 False
  pure (MkWorld w (map bubble c.bubbles) Up 1 c.coins False (view c w))
  where
    bubble : (Integer, Integer) -> Bubble
    bubble (x, y) = MkBubble (cast x) (cast y) 22 True Nothing c.rules.bounces []

||| What a finger does, at a place on the screen: so many pixels from the left, and from the top
public export
data Touch = Press (Double, Double) | Slide (Double, Double) | Lift

||| The place in the level that is at this place on the screen. The game turns a matrix around for this, in single precision,
||| and so there is some rounding on the way.
public export
under : {c : Course} -> World c -> (Double, Double) -> Spot
under w (x, y) = let high = cast c.rules.screen
                 in (along 320 (2 * x / 320 - 1) (fst w.camera), along high (1 - 2 * y / high) (snd w.camera))
  where
    along : (size, n, camera : Double) -> Double
    along size n camera =
      let turned = single (1 / single (2 / size))
          half   = size / 2
      in single (single (single n * turned) + turned) - single (single (single camera + half) - half)

||| A new bubble for a finger at this place. It goes under the end of the whale that the finger is closer to, or further down
||| if that is where the finger is. There can't be more than 500 of them, so then the first has to go.
public export
blow : {c : Course} -> Spot -> World c -> World c
blow (x, y) w = { bubbles $= (++ [new]) . (if length w.bubbles >= 500 then drop 1 else id) } w
  where
    middle, across, top : Double
    middle = cast w.whale.across + 16
    across = if c.rules.middle && abs (x - middle) <= 22 then middle else
             if x < middle then cast w.whale.across else cast w.whale.across + 33
    -- Right under the whale. If that is on its way down, this is where it will be in a frame.
    top    = cast (w.whale.up - (if w.whale.mode == Sinking || w.whale.mode == Falling then 1 + cast w.whale.speedY else 1))

    new : Bubble
    new = if y + 44 > top then MkBubble across (max 0 top) 0 True Nothing c.rules.bounces [Resize 0 22 0]
                          else MkBubble across (cast w.whale.up) 0 False Nothing c.rules.bounces [Send (max 0 y) 0]

||| What becomes of the level when the finger does something. If it comes down on a bubble it takes hold of that. Otherwise
||| there is a new bubble, unless the finger is above the whale.
public export
touch : {c : Course} -> Touch -> World c -> World c
touch t w = if w.won || w.whale.dead then w else case t of
    Press place => let at = under w place in { finger := Resting at } (press at)
    Slide place => let at = under w place in { finger := Moving, bubbles $= slide at } w
    Lift        => { finger := Up, bubbles $= map release } w
  where
    press : Spot -> World c
    press at = case grab at w.bubbles of
      Just bubbles => { bubbles := bubbles } w
      Nothing      => if snd at < cast w.whale.up + 32 then blow at w else w

    slide : Spot -> List Bubble -> List Bubble
    slide at bs = fromMaybe bs (carry at bs <|> grab at bs)

||| Can the finger do that? It can't come down twice, or move when it is up. In the bar at the top of the screen it would
||| pause the game, and there is no pause here.
public export
possible : {c : Course} -> Touch -> World c -> Bool
possible t w = case (t, w.finger) of
  (Press (x, y), Up) => x >= 0 && x < 320 && y > 32 && y < cast c.rules.screen
  (Press _, _)       => False
  (_, Up)            => False
  _                  => True

||| Do the flames burn in this frame? Some always do. The others take turns, one kind for two seconds and then the other. It
||| takes a flame a quarter of a second to come up, and it burns nothing before that.
public export
burning : Integer -> Burns -> Bool
burning n Always = True
burning n Odd    = (n >= 16 && n < 122) || (n >= 257 && (n - 257) `mod` 240 < 105)
burning n Even   = n >= 137 && (n - 137) `mod` 240 < 105

||| Is the whale where a flame would burn it? That has a radius of 8 for this, and the whale is two pixels smaller on each
||| side.
public export
near : Whale l -> Flame -> Bool
near w f =
    let up = from (w.up + 2) f.y in up < 8 && (let across = from (w.across + 2) f.x in across * across + up * up < 64)
  where
    from : (low, n : Integer) -> Integer
    from low n = if n > low + 27 then n - low - 27 else if n < low then low - n else 0

||| Does one of them burn it now?
public export
burnt : (frame : Integer) -> List Flame -> Whale l -> Bool
burnt frame []        w = False
burnt frame (f :: fs) w = near w f && burning frame f.burns || burnt frame fs w

||| The end of a whale: it goes on falling, but nothing else happens to it any more.
public export
die : Whale l -> Whale l
die w = { dead := True, speedX := 2, speedY := 1, mode := if w.mode == Grounded then Grounded else Falling } w

||| Whatever touches the whale has its middle in here, as no bubble is larger than 64 pixels.
public export
around : Whale l -> (Spot, Spot)
around w = let (x, y) = (cast w.across, cast w.up) in ((x - 64, y - 64), (x + 96, y + 96))

||| It is quicker to find out that something isn't in there than that it doesn't touch the whale.
public export
outside : (Spot, Spot) -> (x, y : Double) -> Bool
outside ((left, bottom), (right, top)) x y = y < bottom || y > top || x < left || x > right

||| The whale meets the bubbles, one after the other, and those that are used up are gone. If a finger holds one, that one is
||| only used up when it throws the whale up.
public export
meet : Rules -> {l : Level} -> (around : (Spot, Spot)) -> Whale l -> List Bubble -> (Whale l, List Bubble)
meet rules here w []        = (w, [])
meet rules here w (b :: bs) = if outside here b.x b.y then mapSnd (b ::) (meet rules here w bs) else
  case meeting w b of
    Missed       => mapSnd (b ::) (meet rules here w bs)
    Swallowed    => meet rules here w bs
    Bounced next => let after : List Bubble
                              = if rules.endless || isJust b.held && not (above w b) then [b] else
                                if b.left <= 1 then [] else [{ left $= pred } b]
                    in mapSnd (after ++) (meet rules here next bs)

||| A finger that has come down and rests takes hold of a bubble that gets to it, unless it had one already.
public export
rest : Finger -> (before, after : List Bubble) -> List Bubble
rest (Resting finger) before after = if any (isJust . held) before then after else fromMaybe after (grab finger after)
rest _                before after = after

||| The whale after flames and its own move
public export
moved : (c : Course) -> (frame : Integer) -> Whale c.level -> Whale c.level
moved c frame w = move c.water (if not w.dead && burnt frame c.flames w then die w else w)

||| All that can happen to the whale and the bubbles in a frame: that, and what comes of it when they meet
public export
through : (c : Course) -> (frame : Integer) -> Finger -> Whale c.level -> List Bubble -> (Whale c.level, List Bubble)
through c frame finger w bubbles =
  let w = moved c frame w
  in if passes w then (w, bubbles) else mapSnd (rest finger bubbles) (meet c.rules (around w) w bubbles)

||| Coins that the whale touches are taken.
public export
leave : Whale l -> List Coin -> List Coin
leave w = let here = around w in
  filter (\(x, y) => outside here (cast x) (cast y) || not (touches w (cast x) (cast y) 16))

||| The camera is always a tenth of the way behind. The number is what a `float` makes of 0.1.
public export
follow : (now, to : (Double, Double)) -> (Double, Double)
follow (x, y) (u, v) = (x + (u - x) * 0.10000000149011612, y + (v - y) * 0.10000000149011612)

||| The level in the frame with this number, in which the bubbles have got so far
public export
oneFrame : {c : Course} -> (frame : Integer) -> List Bubble -> World c -> World c
oneFrame frame bubbles w =
  let (whale, bubbles) = through c frame w.finger w.whale bubbles
      after : World c := { frame := frame, whale := whale, bubbles := bubbles } w
  in if whale.dead then after else
     { coins $= leave whale, won := touches whale (cast (fst c.goal)) (cast (snd c.goal)) 16
     , camera := follow w.camera (view c whale) } after

||| One frame of the game
public export
step : {c : Course} -> World c -> World c
step w = if w.won then w else oneFrame (w.frame + 1) (tickAll w.bubbles) w

||| So many frames, in which the finger does nothing
public export
wait : {c : Course} -> Nat -> World c -> World c
wait Z     w = w
wait (S n) w = wait n (step w)

||| The half of the whale that a tap is on
public export
data Side = Left | Right

public export
Eq Side where
  Left  == Left  = True
  Right == Right = True
  _     == _     = False

||| What comes of a tap: the finger goes up again at once.
public export
tap : {c : Course} -> Side -> World c -> World c
tap side w = blow (cast (w.whale.across + (case side of { Left => 8; Right => 24 })), cast (w.whale.up + 24)) w

||| Can somebody tap anywhere on the upper left of the whale, or on the upper right, and stay there for a sixth of a second?
|||
||| People don't take their finger away at once. That makes no difference as long as there is no bubble for it to take hold
||| of, neither when it comes down nor while it stays. The new bubble is one, too. It is under a corner of the whale, so
||| people had better tap on the upper half.
export
room : {c : Course} -> Side -> World c -> Bool
room side w = nothingNear w && stays 10 (tap side w)
  where
    left, low : Double
    left = cast (w.whale.across + (case side of { Left => 0; Right => 16 }))
    low  = cast (w.whale.up + 16)

    nothingNear : World c -> Bool
    nothingNear w = all (\b => let across = b.x - between left (left + 15) b.x
                                   up     = b.y - between low (low + 15) b.y
                               in across * across + up * up > (b.radius + 6) * (b.radius + 6)) w.bubbles

    ||| While the whale goes up, the game doesn't look what is under the finger.
    stays : (frames : Nat) -> World c -> Bool
    stays Z     _ = True
    stays (S n) w = let next = step w in
      (passes (moved c next.frame w.whale) || nothingNear next) && stays n next

||| The first of them that gives something. The others aren't tried.
public export
first : (a -> Maybe b) -> List a -> Maybe b
first try []        = Nothing
first try (x :: xs) = case try x of
  Just y  => Just y
  Nothing => first try xs

||| Where on the screen a tap puts a bubble under this end of the whale. (On a screen, y goes down.) A program can put its
||| finger down where it likes. It taps on the whale if it can, but up to 40 pixels below it are as good. So when there is a
||| bubble in the way, it taps next to that.
public export
aim : {c : Course} -> Side -> World c -> Maybe (Double, Double)
aim side w = first place [ (aside, up) | up <- [24, 16, -20, -32], aside <- [8, 24, 40, 56, 72, 88, 104, 120, 136, 152] ]
  where
    place : (Integer, Integer) -> Maybe (Double, Double)
    place (aside, up) =
      let x    = cast (w.whale.across + 16 + (case side of { Left => -aside; Right => aside }))
          y    = cast (w.whale.up + up)
          over = x + fst w.camera
          down = cast c.rules.screen - (y + snd w.camera)
      in if over > 0 && over < 320 && down > 32 && down < cast c.rules.screen
            && all (\b => (b.x - x) * (b.x - x) + (b.y - y) * (b.y - y) >= 30 * 30) w.bubbles
         then Just (over, down) else Nothing
