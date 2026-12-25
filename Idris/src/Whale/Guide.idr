||| Lessons for players that can't be wrong
|||
||| A `Lesson` is some taps, and the proof that they bring the coin, however late each of them is, up to a limit. The program
||| looks for lessons (`lesson`). That part can be as clever, as sloppy or as wrong as it likes, because `works` plays what
||| it finds, late in every way that there is, and only that makes a proof. HowToPlay.idr puts the lessons into words, and
||| they are in IDRIS.MD.
module Whale.Guide

import public Whale.World
import public Data.List

%default total

||| What the player waits for before a tap. A player doesn't count frames, but can see these on the screen.
public export
data Cue = Out Burns   -- the whale lies still, and these flames go out
         | Top Nat     -- it is at the top of its next jump, or of the one so many jumps later

||| A tap, and when it is time for it
public export
record Step where
  constructor MkStep
  cue  : Cue
  side : Side

||| The game goes on until something is so. There is a number of frames after which this gives up, as it has to come to an
||| end.
public export
until : {c : Course} -> (World c -> Bool) -> (atMost : Nat) -> World c -> Maybe (World c)
until yes atMost w = if yes w then Just w else case atMost of
  Z   => Nothing
  S n => if w.whale.dead then Nothing else until yes n (step w)

||| The whale is on the ground, and there is no new bubble about to push it off.
public export
atRest : World c -> Bool
atRest w = w.whale.mode == Grounded && not w.whale.sideways && all (null . changes) w.bubbles

||| The game goes on until it is time for the tap.
public export
await : {c : Course} -> Cue -> World c -> Maybe (World c)
await (Out burns) w = do
  w <- until atRest 900 w
  w <- until (\w => burning w.frame burns) 300 w
  until (\w => not (burning w.frame burns)) 300 w
await (Top n) w = do
  w <- until (\w => w.whale.mode == Rising) 200 w
  w <- until (\w => w.whale.mode == Sinking) 200 w
  case n of
    Z   => Just w
    S n => await (Top n) w

||| The player has got it, and the whale is alive.
public export
got : Coin -> World c -> Bool
got coin w = not (elem coin w.coins) && not w.whale.dead

||| These steps bring the coin, even if each tap comes up to so many frames late.
|||
||| With no steps left (`Rests`), the whale has to come to rest, alive and with the coin. With a step to go (`Taps`), the
||| time for it has to come, and then, for every number of frames up to `slack`, there has to be room for the tap if it comes
||| so late, and the remaining steps have to work from there. So a proof is a tree: with 7 ways to be late for each of 4 taps
||| it has 2,401 branches.
public export
data Works : {c : Course} -> (slack : Nat) -> Coin -> List Step -> World c -> Type where
  Rests : until Guide.atRest 900 w = Just end -> got coin end = True -> Works slack coin [] w
  Taps  : await s.cue w = Just time
       -> ((late : Fin (S slack)) -> (room s.side (wait (finToNat late) time) = True,
                                      Works slack coin steps (tap s.side (wait (finToNat late) time))))
       -> Works slack coin (s :: steps) w

||| A lesson is what to do, and the proof that it works. The `0` says that the proof is there for the compiler only: it is
||| gone when the program runs, but whoever makes a `Lesson` has to have had one.
public export
record Lesson {0 c : Course} (from : World c) (coin : Coin) where
  constructor MkLesson
  steps   : List Step
  slack   : Nat         -- how many frames late each tap may be
  0 works : Works slack coin steps from

||| What can be shown for each number below n can be shown for all of them.
public export
forEach : {n : Nat} -> {0 p : Fin n -> Type} -> ((k : Fin n) -> Maybe (p k)) -> Maybe ((k : Fin n) -> p k)
forEach {n = Z}   _    = Just (\k => absurd k)
forEach {n = S _} show = do
  first  <- show FZ
  others <- forEach (\k => show (FS k))
  Just (\case { FZ => first; FS k => others k })

||| It is so, and here is the proof, or nothing.
public export
check : (b : Bool) -> Maybe (b = True)
check True  = Just Refl
check False = Nothing

||| Plays the steps, late in every way that there is. If all goes well, that is the proof. If not, it doesn't say why.
public export
works : {c : Course} -> (slack : Nat) -> (coin : Coin) -> (steps : List Step) -> (w : World c) ->
        Maybe (Works slack coin steps w)
works _ coin [] w with (until atRest 900 w) proof played
  _ | Nothing  = Nothing
  _ | Just end = Rests played <$> check (got coin end)
works slack coin (s :: steps) w with (await s.cue w) proof played
  _ | Nothing   = Nothing
  _ | Just time = Taps played <$> forEach (\late => do
        free <- check (room s.side (wait (finToNat late) time))
        rest <- works slack coin steps (tap s.side (wait (finToNat late) time))
        Just (free, rest))

||| Flames can only tell the player something when they are in the picture.
public export
seen : World c -> Flame -> Bool
seen w f = let (x, y) = (cast f.x + fst w.camera, cast f.y + snd w.camera) in x > 0 && x < 320 && y > 0 && y < 568

||| What the player could wait for now
cues : {c : Course} -> World c -> List Cue
cues w = (if atRest w then [] else [Top 0, Top 1, Top 2]) ++ map Out (filter visible [Odd, Even])
  where
    visible : Burns -> Bool
    visible burns = any (\f => f.burns == burns && seen w f) c.flames

||| Taps, the last one first, and where they lead when they are on time
record Way (c : Course) where
  constructor MkWay
  taps : List Step
  now  : World c

||| All the ways that are one tap longer
onwards : {c : Course} -> Way c -> List (Way c)
onwards way = do
  cue  <- cues way.now
  now  <- toList (await cue way.now)
  side <- [Left, Right]
  if room side now then [MkWay (MkStep cue side :: way.taps) (tap side now)] else []

||| Looks for a lesson with one tap, then two, and so on: the one that leaves most time for the taps, and of those the
||| quickest. Nobody has to trust this, as it is `works` that plays what it finds.
export
lesson : {c : Course} -> (from : World c) -> (coin : Coin) -> (slacks : List Nat) -> (taps : Nat) -> Maybe (Lesson from coin)
lesson from coin slacks taps = search taps [MkWay [] from]
  where
    done : Way c -> Maybe (Integer, List Step)
    done way = do
      end <- until atRest 900 way.now
      if got coin end then Just (end.frame, reverse way.taps) else Nothing

    proven : Nat -> List Step -> Maybe (Lesson from coin)
    proven slack steps = case works slack coin steps from of
      Just yes => Just (MkLesson steps slack yes)
      Nothing  => Nothing

    search : Nat -> List (Way c) -> Maybe (Lesson from coin)
    search Z        _    = Nothing
    search (S more) ways =
      let longer = ways >>= onwards
          quick  = map snd (sortBy (comparing fst) (mapMaybe done longer))
      in first (\slack => first (proven slack) quick) slacks <|> search more longer
