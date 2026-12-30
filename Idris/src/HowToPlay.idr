||| Lessons for the first level: in words, for players, and as taps, for the original game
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

||| What a tap waits for
whenever : Tap -> String
whenever (cue, w, _) = time cue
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

||| On which side of the whale it is
sideOf : Tap -> String
sideOf (_, _, Left)  = "left"
sideOf (_, _, Right) = "right"

describe : Tap -> String
describe tap = whenever tap ++ ", tap on its upper " ++ sideOf tap ++ "."

||| The lessons in words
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
    Just (unlines ([ "# The lessons of HowToPlay.idr, which leave " ++ show (length end.coins) ++ " coins.", "level 1 0" ]
                   ++ go end.frame 0 taps))
  where
    go : (end, from : Integer) -> List Tap -> List String
    go end from []                     = ["wait " ++ show (end - from)]
    go end from ((_, w, side) :: taps) =
      let (x, y) = fromMaybe (0, 0) (aim side w)
      in ("wait " ++ show (w.frame - from))
         :: ("tap " ++ show (cast {to = Integer} (x + 0.5)) ++ " " ++ show (cast {to = Integer} (y + 0.5)) ++ " " ++ show stays)
         :: go end (w.frame + cast stays) taps

||| The same as rows of the table `step`, which Ada's log has: Ada/whaley/steps.sql. A tap is for a coin. It waits for something, and so
||| many ticks since the one before. And as many ticks later as it says it still does what it is for.
export
steps : String
steps = fromMaybe "" $ do
    w <- opening
    let taps = go 0 (number 2 (lessons howMany w))
    Just (unlines ([ "-- The taps for the first coins of level 1. Idris has written this, and proven that they bring them: make -C Idris gen"
                   , "INSERT INTO step (id, coin, cue, side, waits, late) VALUES" ] ++ zipWith (row (length taps)) [1 .. length taps] taps))
  where
    ||| Each tap, with the coin that it is for, and how late it can be
    number : Nat -> List Played -> List (Nat, Nat, Tap)
    number _    []        = []
    number coin (p :: ps) = map (\tap => (coin, p.lesson.slack, tap)) p.taps ++ number (S coin) ps

    ||| The first waits since the level began
    go : (from : Integer) -> List (Nat, Nat, Tap) -> List (Nat, Nat, Integer, Tap)
    go _    []                                       = []
    go from ((coin, late, tap@(_, w, _)) :: others) = (coin, late, w.frame - from, tap) :: go (w.frame + cast stays) others

    row : (all, n : Nat) -> (Nat, Nat, Integer, Tap) -> String
    row all n (coin, late, waits, tap) =
      "(" ++ show n ++ ", " ++ show coin ++ ", '" ++ whenever tap ++ "', '" ++ sideOf tap ++ "', " ++ show waits ++ ", " ++ show late ++ ")"
      ++ (if n == all then ";" else ",")

||| What a program does: the taps, each so many ticks after the one before, and so many ticks after the last one until the coin is there.
||| It knows by itself where to tap, so what it has to be told is only how long to wait, and on which side.
score : Maybe (Nat, List (Integer, Tap), Integer)
score = do
    w           <- opening
    (taps, end) <- play [] (concatMap (\p => p.lesson.steps) (lessons howMany w)) w
    let (waits, last) = go end.frame 0 taps
    Just (length course1.coins `minus` length end.coins, waits, last)
  where
    go : (end, from : Integer) -> List Tap -> (List (Integer, Tap), Integer)
    go end from []                      = ([], end - from)
    go end from (tap@(_, w, _) :: taps) =
      let (others, last) = go end (w.frame + cast stays) taps in ((w.frame - from, tap) :: others, last)

introduction : Nat -> List String
introduction coins =
  [ "The first " ++ show coins ++ " coins of level 1. Idris has found out how to get them, and has proven that it works, with a tenth of a second"
  , "to spare for every tap. `gray-whale-idris lessons` says the same to players. Idris has written this, too: make -C Idris gen" ]

||| The same as cards for Ada's machine: see Ada/engine/programs/four-coins.cards
export
cards : String
cards = fromMaybe "" $ do
    (coins, taps, last) <- score
    Just (unlines (map ("-- " ++) (introduction coins) ++ concatMap tapped taps ++ "" :: waits last))
  where
    statement : (name, value, ada : String) -> List String
    statement name value ada = [ padRight 24 ' ' ("LOAD_LITERAL " ++ value) ++ "-- " ++ ada, name ]

    waits : Integer -> List String
    waits ticks = statement "WAIT" (show ticks) ("Wait (" ++ show ticks ++ ");")

    tapped : (Integer, Tap) -> List String
    tapped (ticks, tap@(_, _, side)) =
      [ "", "-- " ++ describe tap ] ++ waits ticks
      ++ (case side of { Left => statement "TAP" "0" "Tap (Left);"; Right => statement "TAP" "1" "Tap (Right);" })

||| And as a program in Ada: see Ada/engine/programs/four_coins.adb. The translator has to make the cards above of it.
export
inAda : String
inAda = fromMaybe "" $ do
    (coins, taps, last) <- score
    Just (unlines (map ("--  " ++) (introduction coins)
                   ++ [ "", "with Whaley; use Whaley;", "", "procedure Four_Coins is", "begin" ]
                   ++ concatMap tapped taps
                   ++ [ waits last, "end Four_Coins;" ]))
  where
    waits : Integer -> String
    waits ticks = "   Wait (" ++ show ticks ++ ");"

    tapped : (Integer, Tap) -> List String
    tapped (ticks, tap@(_, _, side)) =
      [ "   --  " ++ describe tap, waits ticks, (case side of { Left => "   Tap (Left);"; Right => "   Tap (Right);" }), "" ]
