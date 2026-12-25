||| Lessons for the first level: in words, for the players who read IDRIS.MD, and as taps, for the original game
module HowToPlay

import Data.String
import Whale.Courses
import Whale.Guide

%default total

||| So many lessons
howMany : Nat
howMany = 3

||| A tap as it is played: what it waits for, what the level is like when it comes, and on what half of the whale it is
Tap : Type
Tap = (Cue, World Courses.course1, Side)

||| Plays the steps, with each tap so many frames late.
play : (late : List Nat) -> List Step -> World Courses.course1 -> Maybe (List Tap, World Courses.course1)
play _    []           w = ([], ) <$> until atRest 900 w
play late (s :: steps) w = do
  time        <- await s.cue w
  let now = wait (fromMaybe 0 (head' late)) time
  (taps, end) <- play (drop 1 late) steps (tap s.side now)
  Just ((s.cue, now, s.side) :: taps, end)

||| A lesson, and how it goes when the taps are on time
record Played where
  constructor MkPlayed
  from   : World Courses.course1
  {coin  : Coin}
  lesson : Lesson from coin
  taps   : List Tap
  end    : World Courses.course1

||| Lessons for the next coins. The taps can be a fifth of a second late, or if there is nothing else a tenth, and there are no
||| more than four of them. Each lesson begins where the one before ends.
lessons : (coins : Nat) -> World Courses.course1 -> List Played
lessons Z     _    = []
lessons (S n) from = case from.coins of
  []        => []
  coin :: _ => fromMaybe [] $ do
    found       <- lesson from coin [12, 6] 4
    (taps, end) <- play [] found.steps from
    Just (MkPlayed from found taps end :: lessons n end)

||| In the opening nobody has to do anything: the bubbles that are there carry the whale to the first coin.
opening : Maybe (World Courses.course1)
opening = start course1 >>= until atRest 400

seconds : Integer -> String
seconds frames = let tenths = (frames + 3) `div` 6 in show (tenths `div` 10) ++ "." ++ show (tenths `mod` 10)

ordinal : Nat -> String
ordinal n = fromMaybe (show (n + 1) ++ "th") (nth n ["first", "second", "third", "fourth", "fifth", "sixth"])

||| Where something is, seen from the whale
seenFrom : (whale : String) -> World c -> (x, y : Integer) -> String
seenFrom whale w x y =
    let up     = y - w.whale.up - 16
        across = x - w.whale.across - 16
        height = (if up > 0 then "above " else "below ") ++ whale
        side   = if across > 0 then "to the right" else "to the left"
    in if abs across < 16 then height else if abs up < 16 then side ++ " of " ++ whale else height ++ " " ++ side

describe : Tap -> String
describe (cue, w, side) = time cue ++ ", tap on its upper " ++ (case side of { Left => "left"; Right => "right" }) ++ "."
  where
    distance : Flame -> Integer
    distance f = abs (f.x - w.whale.across - 16) + abs (f.y - w.whale.up - 16)

    time : Cue -> String
    time (Top Z)     = "At the top of its jump"
    time (Top n)     = "At the top of its " ++ ordinal n ++ " jump"
    time (Out burns) =
      let flames  = filter (\f => f.burns == burns && seen w f) course1.flames
          nearest = head' (sortBy (comparing distance) flames)
      in "When the whale lies still and the flames " ++ maybe "" (\f => seenFrom "it" w f.x f.y) nearest ++ " go out"

||| The lessons as they are in IDRIS.MD
export
howToPlay : String
howToPlay = fromMaybe "The whale never comes to rest.\n" $ do
    begin <- start course1
    w     <- opening
    Just (unlines (opened (w.frame - begin.frame) ++ concat (zipWith tell [1 .. howMany] (lessons howMany w))))
  where
    opened : Integer -> List String
    opened frames =
      [ "### The first coin"
      , ""
      , "Do nothing. The bubbles that are there carry the whale to it, and after " ++ seconds frames ++ " seconds it lies still." ]

    tell : Nat -> Played -> List String
    tell n p =
      [ "", "### The " ++ ordinal n ++ " coin", ""
      , "It hangs " ++ uncurry (seenFrom "the whale" p.from) p.coin ++ "." , "" ]
      ++ zipWith (\k, t => show k ++ ". " ++ describe t) [1 .. length p.taps] p.taps
      ++ [ ""
         , "The whale gets the coin and lies still again, " ++ seconds (p.end.frame - p.from.frame) ++ " seconds after it last did. There is "
           ++ (if p.lesson.slack >= 12 then "a fifth" else "a tenth") ++ " of a second for each tap." ]

||| So many frames the finger stays on the screen in a tap, a tenth of a second.
stays : Nat
stays = 6

||| The same as a scenario for the test harness of the original game, with each tap so many frames late
export
scenario : (late : List Nat) -> String
scenario late = fromMaybe "" $ do
    w           <- opening
    (taps, end) <- play late (concatMap (\p => p.lesson.steps) (lessons howMany w)) w
    Just (unlines ([ "# The lessons in IDRIS.MD, which leave " ++ show (length end.coins) ++ " coins.", "level 1 0" ]
                   ++ go end.frame 0 taps))
  where
    go : (end, from : Integer) -> List Tap -> List String
    go end from []                     = ["wait " ++ show (end - from)]
    go end from ((_, w, side) :: taps) =
      let (x, y) = fromMaybe (0, 0) (aim side w)
      in ("wait " ++ show (w.frame - from))
         :: ("tap " ++ show (cast {to = Integer} (x + 0.5)) ++ " " ++ show (cast {to = Integer} (y + 0.5)) ++ " " ++ show stays)
         :: go end (w.frame + cast stays) taps
