||| Looks for ways: to the goal of a level, and out of trouble. Nobody has to trust what this finds, because it goes through `byScript`
||| before anybody taps. So it can be sloppy where that is quicker.
module Pilot

import Data.List
import Data.SortedMap
import Data.SortedSet
import Whale.Safe

%default covering

------------------------------------------------------------------------------------------------------------ where to go

||| How many tiles it is from each tile to the closest of some, around the walls
Distances : Type
Distances = SortedMap (Nat, Nat) Integer

||| The way from everywhere in a level to its goal, and to the closest place where the whale can stay
export
record Chart where
  constructor MkChart
  goal, safety : Distances

tileAt : (x, y : Integer) -> (Nat, Nat)
tileAt x y = (cast (x `div` 32), cast (y `div` 32))

export
chart : Course -> Chart
chart c = MkChart (from [end]) (from (end :: [ (x, y) | y <- [0 .. pred c.level.height], x <- [0 .. pred c.level.width], good x y ]))
  where
    end : (Nat, Nat)
    end = uncurry tileAt c.goal

    ||| The whale would lie there, and no flame gets to it.
    good : Nat -> Nat -> Bool
    good x y = case position c.level (At x FZ) (At y FZ) of
      Nothing => False
      Just p  => let w : Whale c.level := MkWhale p Grounded False 3 1 0 0 1 False in stands w && away w c.flames

    isOpen : (Nat, Nat) -> Bool
    isOpen (x, y) = x < c.level.width && y < c.level.height && (case c.level.tile x y of { Wall => False; _ => True })

    from : List (Nat, Nat) -> Distances
    from tiles = spread (fromList (map (\t => (t, 0)) tiles)) tiles
      where
        spread : Distances -> List (Nat, Nat) -> Distances
        spread known []   = known
        spread known edge = let (known, next) = foldl around (known, []) edge in spread known next
          where
            around : (Distances, List (Nat, Nat)) -> (Nat, Nat) -> (Distances, List (Nat, Nat))
            around so (x, y) =
              let away = 1 + fromMaybe 0 (lookup (x, y) (fst so))
              in foldl (\(known, next), t => if isOpen t && isNothing (lookup t known) then (insert t away known, t :: next)
                                             else (known, next))
                       so [(S x, y), (pred x, y), (x, S y), (x, pred y)]

||| How far it is from here
left : Distances -> World c -> Integer
left distances w = 128 * fromMaybe 100000 (lookup (tileAt (w.whale.across + 16) (w.whale.up + 16)) distances)

||| The same, to the pixel
leftToGoal : {c : Course} -> Distances -> World c -> Integer
leftToGoal distances w = left distances w + abs (w.whale.across + 16 - fst c.goal) + abs (w.whale.up + 16 - snd c.goal)

----------------------------------------------------------------------------------------------------------- looking ahead

||| The level with only some of its flames, and without coins
only : Course -> List Flame -> Course
only c flames = MkCourse c.rules c.level c.startX c.startY c.goal c.water [] [] flames

||| What is around the whale. It is quicker to look ahead when the rest is left out. Of the bubbles it says which ones that is.
record Sketch (c : Course) where
  constructor MkSketch
  flames  : List Flame
  world   : World (only c flames)
  bubbles : List (Bool, Bubble)

sketch : {c : Course} -> World c -> Sketch c
sketch w =
    let bubbles = map (\b => (close b.x b.y || isJust b.held || not (null b.changes), b)) w.bubbles
        flames  = filter (\f => close (cast f.x) (cast f.y)) c.flames
    in MkSketch flames (MkWorld w.whale (map snd (filter fst bubbles)) w.finger w.frame [] w.won w.camera) bubbles
  where
    up, across : Double
    up     = cast w.whale.up
    across = cast w.whale.across

    close : Double -> Double -> Bool
    close x y = abs (y - up) < 400 && abs (x - across) < 400

||| Plays on to the next moment that is worth a decision: the top of a jump, the start of a fall, every half second of one, when the
||| whale has been lying still for a while, or when it gets to the edge of the sketch. Nothing if it dies.
ahead : {c : Course} -> (from : Whale c.level) -> World c -> Maybe (World c)
ahead from w = go 1500 0 0 w
  where
    down : World c -> Bool
    down w = w.whale.mode == Sinking || w.whale.mode == Falling

    go : (frames, falls, rests : Nat) -> World c -> Maybe (World c)
    go Z     _     _     _ = Nothing
    go (S n) falls rests w =
      let after = step w in
      if after.won then Just after else if after.whale.dead then Nothing else
      if abs (after.whale.up - from.up) > 320 || abs (after.whale.across - from.across) > 320 then Just after else
      if down after then (if not (down w) || falls >= 29 then Just after else go n (S falls) 0 after) else
      if after.whale.mode == Grounded && not after.whale.sideways then (if rests >= 15 then Just after else go n falls (S rests) after)
      else go n falls rests after

||| What can be done at such a moment: go on for so many frames, or wait for so many and tap, or push the whale to the side. All of this
||| is something that a person could do as well.
data Choice = Go Nat | One Nat Side | Push Side

||| All that is worth a look, and how much closer to its goal the whale has to get with it so that the others don't matter. Here they
||| always do.
choices : (thorough : Bool) -> World c -> List (Choice, Integer)
choices thorough w = map (\choice => (choice, 1000000)) $ case w.whale.mode of
  Grounded => [One 0 Left, One 0 Right] ++ (if thorough then [Push Left, Push Right] else []) ++ [Go 20]
  _        => [ One n side | n <- (if thorough then [0, 3, 6, 9, 12, 15] else [0, 6, 12]), side <- [Left, Right] ] ++ [Go 1]

||| What the finger does in it, and what the level is like then
done : {c : Course} -> Choice -> World c -> Maybe (Script, World c)
done choice w = case choice of
    Go n       => Just ([], wait n w)
    One n side => let w = wait n w in aim side w >>= \place => play [(Press place, 4), (Lift, 0)] w
    Push side  => play (push side) w
  where
    ||| Does one thing after the other, with so many frames after each.
    play : List (Touch, Nat) -> World c -> Maybe (Script, World c)
    play []                 w = Just ([], w)
    play ((t, n) :: others) w = if w.whale.dead || w.won || not (possible t w) then Nothing else
      map (mapFst ((w.frame, [t]) ::)) (play others (wait n (touch t w)))

    ||| A bubble so far below that end of the whale that it doesn't touch it even when it has swollen, and then around to the side
    ||| of the whale and against it
    push : Side -> List (Touch, Nat)
    push side =
        (Press (at 0 (-70)), 24) :: map (\(x, y) => (Slide (at x y), 1))
          ([ (-8 * k, -70) | k <- [1 .. 9] ] ++ [ (-72, -70 + 8 * k) | k <- [1 .. 11] ] ++ [ (-72 + 8 * k, 18) | k <- [1 .. 3] ])
        ++ [(Lift, 0)]
      where
        at : (x, y : Integer) -> (Double, Double)
        at x y = ( cast (w.whale.across + (case side of { Left => x; Right => 33 - x })) + fst w.camera
                 , cast c.rules.screen - (cast (w.whale.up + y) + snd w.camera) )

||| What has become of the bubbles around the whale, and the others where they have been. When it meets two at once, it matters which of
||| them comes first in the list.
together : (before : List (Bool, Bubble)) -> (after : List Bubble) -> List Bubble
together []                    after = after
together ((False, b) :: more) after = b :: together more after
together ((True, b)  :: more) after = case after of
  []        => together more []
  a :: rest => if a.x == b.x && a.y == b.y then a :: together more rest else together more after

||| A choice, and what comes of it by the next moment: what the finger does, and the level then
try : {c : Course} -> World c -> Choice -> Maybe (Script, World c)
try w choice = do
  let here = sketch w
  (did, small) <- done choice here.world
  small        <- if small.whale.dead || small.won then Nothing else ahead here.world.whale small
  Just (did, MkWorld small.whale (together here.bubbles small.bubbles) small.finger small.frame [] small.won small.camera)

||| What the finger does, and the number of the frame in which the whale has got there
Found : Type
Found = (Script, Integer)

||| Looks for something to do that gets the whale there. It goes for the choice that leaves least of the way, where a touch may count
||| like some of the way too, and comes back for the others when that leads nowhere. If a choice gets the whale close enough, it goes
||| for that before it has looked at the others. It gives up when it has looked at so many frames.
seek : {c : Course} -> (there : World c -> Bool) -> (left : World c -> Integer) -> (price : Integer) ->
       (choices : World c -> List (Choice, Integer)) -> (budget : Integer) -> World c -> Maybe Found
seek there left price choices budget w = snd (search 3000 (budget, empty) w)
  where
    ||| So many frames may still be looked at, and the whale has been at these places.
    So : Type
    So = (Integer, SortedSet (Integer, Integer, Integer))

    place : World c -> (Integer, Integer, Integer)
    place w = (w.whale.across `div` 2, w.whale.up `div` 2, case w.whale.mode of { Grounded => 0; Rising => 1; Sinking => 2; Falling => 3 })

    search : (depth : Nat) -> So -> World c -> (So, Maybe Found)
    search Z     so              _ = (so, Nothing)
    search (S n) (budget, known) w =
        if there w then ((budget, known), Just ([], w.frame)) else
        if contains (place w) known then ((budget, known), Nothing) else
        among (budget, insert (place w) known) (choices w) []
      where
        mutual
          ||| Goes on from there, and looks at what else there is if that leads nowhere.
          onward : So -> (Script, World c) -> (otherwise : So -> (So, Maybe Found)) -> (So, Maybe Found)
          onward so (did, after) otherwise = case search n so after of
            (so, Just (later, end)) => (so, Just (did ++ later, end))
            (so, Nothing)           => otherwise so

          among : So -> List (Choice, Integer) -> (seen : List (Integer, Script, World c)) -> (So, Maybe Found)
          among so []               seen = oneOf so (map snd (sortBy (comparing fst) (reverse seen)))
          among (budget, known) ((choice, enough) :: more) seen = if budget <= 0 then ((budget, known), Nothing) else case try w choice of
            Nothing               => among (budget - 10, known) more seen
            Just way@(did, after) =>
              let so   = (budget - (after.frame - w.frame), known)
                  togo = if there after then 0 else left after in
              if left w - togo >= enough then onward so way (\so => among so more seen)
                else among so more ((price * cast (length did) + togo, way) :: seen)

          oneOf : So -> List (Script, World c) -> (So, Maybe Found)
          oneOf so []            = (so, Nothing)
          oneOf so (way :: more) = onward so way (\so => oneOf so more)

--------------------------------------------------------------------------------------------------------- what it is for

||| Advice, from what has been found for this level. What the finger does before the same frame belongs together.
advice : World c -> Found -> (Script, Nat)
advice w (script, end) = (joined script, cast (end - w.frame))
  where
    joined : Script -> Script
    joined ((m, these) :: (n, those) :: more) =
      if m == n then joined ((m, these ++ those) :: more) else (m, these) :: joined ((n, those) :: more)
    joined script = script

||| What gets the whale to the goal. It may look at so many frames to find that.
export
wayToGoal : {c : Course} -> Chart -> (budget : Integer) -> Advice c
wayToGoal chart budget w = advice w <$> (ahead w.whale w >>= seek (.won) (leftToGoal chart.goal) 0 (choices True) budget)

||| A way with the finger up. If it is down, it stays for so many frames and goes up then.
letGo : {c : Course} -> (after : Nat) -> (way : World c -> Maybe Found) -> World c -> Maybe Found
letGo after way w = case w.finger of
  Up => way w
  _  => let w' = wait after w in mapFst ((w'.frame, [Lift]) ::) <$> way (touch Lift w')

||| How many frames it is to the goal, roughly. In the water everything takes longer.
export
farOff : {c : Course} -> Chart -> World c -> Integer
farOff chart w = min 20000 (left chart.goal w `div` (if c.water then 3 else 8))

||| What gets the whale to the goal, in a hurry. It may look at so many times the frames that it takes to get there. If there is
||| something to do soon, it does it as late as it can, because somebody is playing who may want to do that. If the finger is down,
||| it stays there for so many frames.
export
hurry : {c : Course} -> Chart -> (times : Integer) -> (hold : Nat) -> Advice c
hurry chart times hold w = advice w <$> letGo hold (seek (.won) (leftToGoal chart.goal) 64 inOrder (times * farOff chart w)) w
  where
    ||| Half a tile is enough. On the way up it is enough that the whale survives that, and it doesn't look at anything else.
    inOrder : World c -> List (Choice, Integer)
    inOrder v = case v.whale.mode of
        Grounded => if soon then (Go 20, 1000000) :: taps [0] else taps [0] ++ [(Go 20, 64)]
        Rising   => (Go 1, -1000000) :: taps [0, 6, 12]
        _        => taps (if soon then [12, 6, 0] else [0, 6, 12]) ++ [(Go 1, 64)]
      where
        soon : Bool
        soon = v.frame < w.frame + 90

        ||| First what gets it to the side where the goal is
        sides : List Side
        sides = if fst c.goal >= v.whale.across + 16 then [Left, Right] else [Right, Left]

        taps : List Nat -> List (Choice, Integer)
        taps times = [ (One n side, 64) | n <- times, side <- sides ]

||| What keeps the whale alive: nothing, if it comes to rest by itself, or taps that get it to a place where it can stay. The numbers
||| say how many frames each of these may look at. A touch counts like half a tile of the way, because somebody is playing who wants
||| to do that. If the finger is down, it goes up first.
export
rescue : {c : Course} -> Chart -> (alone, taps : Integer) -> Advice c
rescue chart alone taps w = advice w <$> (rest alone w <|> (case w.finger of
    Up => tap w
    _  => letGo 0 (\w => rest alone w <|> tap w) w))
  where
    calm : World c -> Bool
    calm w = w.won || stands w.whale && away w.whale c.flames && apart w.whale w.bubbles && quiet w.finger w.bubbles

    rest : Integer -> World c -> Maybe Found
    rest budget w = if calm w then Just ([], w.frame) else if budget <= 0 then Nothing else do
      (_, after) <- try w (Go 0)
      rest (budget - (after.frame - w.frame)) after

    tap : World c -> Maybe Found
    tap = seek calm (left chart.safety) 64 (choices False) taps
