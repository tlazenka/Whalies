||| Idris is at the controls of a game that somebody else has written. It plays by itself, or lets somebody play and sees to it that
||| the whale survives.
module Controls

import Data.List
import Data.String
import Pilot
import Recordings
import Remote
import System
import System.Clock
import Whale.Courses
import Whale.Safe

%default covering

--------------------------------------------------------------------------------------------------------------- who plays

||| Somebody who plays: what the finger does between two frames, going by the level, by what a finger has done in the window, and by
||| whatever the player keeps in mind
Player : Course -> (memory : Type) -> Type
Player c memory = memory -> World c -> (window : Touches) -> (memory, Touches)

||| The player's finger, and how far the game's has followed it
data Hand
  = Away                                     -- It is up. If the game's isn't, that is Idris' business.
  | Coming (Double, Double)                  -- It has come down here, and nobody has looked at that yet.
  | Tapped (Double, Double)                  -- The same, and it is up again already.
  | Refused (Double, Double) Bool            -- Somebody has, but doesn't know how the whale would survive. True if it is up again.
  | Down (Double, Double) (Double, Double)   -- The game's finger is down as well, here. The player's is there.
  | Going                                    -- It has gone up. The game's still has to.
  | Taken                                    -- It is down, but Idris has taken the game's away to save the whale. This press is over.

||| The player's finger does something.
does : Hand -> Touch -> Hand
does hand       (Press place) = if snd place > 32 then Coming place else case hand of     -- The bar at the top isn't a part of this.
  Going => Going
  _     => Taken
does hand       (Slide place) = case hand of
  Coming _        => Coming place
  Refused _ False => Refused place False
  Down was _      => Down was place
  _               => hand
does hand       Lift          = case hand of
  Coming place    => Tapped place
  Refused place _ => Refused place True
  Down _ _        => Going
  Going           => Going
  _               => Away

isDown : World c -> Bool
isDown w = case w.finger of { Up => False; _ => True }

||| What the game's finger has to do to follow the player's. If the player does nothing, that is also something to follow. There is no
||| wish when Idris has begun something and the finger isn't up again yet.
wish : Hand -> World c -> Maybe Touches
wish hand w = case hand of
    Coming place    => Just (press place)
    Tapped place    => Just (press place)
    Refused place _ => Just (press place)
    Down was is     => if isDown w then Just (if was == is then [] else [Slide is]) else Nothing
    Going           => if isDown w then Just [Lift] else Nothing
    _               => if isDown w then Nothing else Just []
  where
    press : (Double, Double) -> Touches
    press place = (if isDown w then [Lift] else []) ++ [Press place]

||| How far it has got after a frame, with the wish granted or not. A tap that is too old is forgotten, but the game's finger may still be
||| down from the one before.
followed : (granted, old : Bool) -> Hand -> (after : World c) -> Hand
followed granted old hand w = case (hand, granted) of
  (Coming place, True)        => Down place place
  (Coming place, False)       => Refused place False
  (Tapped _, True)            => Going
  (Tapped place, False)       => Refused place True
  (Refused place False, True) => Down place place
  (Refused _ True, True)      => Going
  (Refused _ True, False)     => if not old then hand else if isDown w then Going else Away
  (Down _ is, True)           => Down is is
  (Down _ _, False)           => if isDown w then hand else Taken
  (Going, _)                  => if isDown w then Going else Away
  _                           => hand

||| Is it still the same thing that the player wants? The place may be another one.
sameWish : Hand -> Hand -> Bool
sameWish (Refused _ _) (Refused _ _) = True
sameWish (Down _ _)    (Down _ _)    = True
sameWish Going         Going         = True
sameWish _             _             = False

------------------------------------------------------------------------------------------------------- who looks after them

||| Frames in which the finger does something, from one level to what becomes of it
data Frames : {c : Course} -> (from, to : World c) -> Type where
  Nil  : Frames w w
  Then : (did : Touches) -> (0 can : inTurn did from = True) -> Frames (after did from) to -> Frames from to

||| What the finger does in each of them, and the level after that
trail : {c : Course} -> {0 end : World c} -> (w : World c) -> Frames w end -> List (Touches, World c)
trail w Nil                = []
trail w (Then did _ later) = (did, after did w) :: trail (after did w) later

||| What becomes of a frame in which somebody may have a wish. `mind` is what there is to know about a level to look after the whale.
record Next {0 c : Course} (mind : World c -> Type) (w : World c) where
  constructor MkNext
  granted : Bool
  did     : Touches
  0 can   : inTurn did w = True
  known   : mind (after did w)

||| If there is no quick answer to a wish, the game goes on for some frames, while somebody thinks about the one after them.
data Decision : {c : Course} -> (mind : World c -> Type) -> World c -> Type where
  Now   : Next mind w -> Decision mind w
  Later : (end : World c) -> Frames w end -> Lazy (Next mind end) -> Decision mind w

||| Who looks after the whale. The wish may have been refused before, so many times. It may be another one when the game's finger has done
||| something in the meantime.
Keeper : (c : Course) -> (mind : World c -> Type) -> Type
Keeper c mind = (refused : Nat) -> (wish : World c -> Maybe Touches) -> (w : World c) -> mind w -> Decision mind w

||| Lets everything through that a finger can do.
careless : {c : Course} -> Keeper c (const ())
careless _ wish w () = Now (fromMaybe (MkNext False [] Refl ()) (do
  touches <- wish w
  can     <- check (inTurn touches w)
  Just (MkNext True touches can ())))

||| In how many frames there is something to do by the instructions, if there is
due : Safe w -> Maybe Nat
due (Alone _)              = Nothing
due (Do touches _ _ later) = if null touches then S <$> due later else Just 0

||| How many frames they are for
howLong : Safe w -> Nat
howLong (Alone _)        = 0
howLong (Do _ _ _ later) = S (howLong later)

||| The instructions from this frame on, as a script once more, and how many frames they are for
instructions : (frame : Integer) -> Safe w -> (Script, Nat)
instructions frame (Alone _)              = ([], 0)
instructions frame (Do touches _ _ later) =
  let (script, n) = instructions (frame + 1) later in (if null touches then script else (frame, touches) :: script, S n)

||| Goes by the instructions, whatever anybody wants.
steady : {c : Course} -> Keeper c Safe
steady _ _ w safe = let MkOutcome did can safe = asPlanned w safe in Now (MkNext False did can safe)

||| What there is to know about a level to look after the whale: how to keep it alive, and whether that takes it to the goal
record Plan {0 c : Course} (w : World c) where
  constructor MkPlan
  toGoal : Bool
  safe   : Safe w

||| Grants a wish if there is a proof that the whale can live on after it, by the instructions that there are or by new ones. Where there
||| is a place to stay close by, that is found within the frame. The way to the goal takes longer, and so does anything that has been
||| refused before. Then the game goes on for some frames, while Idris thinks about the one after them.
careful : {c : Course} -> Chart -> Keeper c Plan
careful chart refused wish w plan = case wish w of
    Nothing          => Now (asPlanned False w plan)
    Just []          => putOff
    Just [ Slide _ ] => look (min 1 refused)
    Just _           => look refused
  where
    ||| True for what leads to the goal
    Advised : Type
    Advised = (Bool, Advice c)

    ||| So many frames it takes to find a way to the goal, and to prove that it is one.
    long : Nat
    long = 1 + cast (farOff chart w) `div` 600

    close, goal : Advised
    close = (False, rescue chart 1500 1500)
    goal  = (True, hurry chart 5 (2 * long))

    asPlanned : (granted : Bool) -> (w : World c) -> Plan w -> Next Plan w
    asPlanned granted w (MkPlan toGoal safe) =
      let MkOutcome did can safe = Safe.asPlanned w safe in MkNext granted did can (MkPlan toGoal safe)

    ||| The first of these that is any good
    grantBy : List Advised -> (w : World c) -> Maybe (Next Plan w)
    grantBy advice w = wish w >>= \touches => choiceMap (by touches) advice
      where
        by : Touches -> Advised -> Maybe (Next Plan w)
        by touches (toGoal, advice) =
          (\(MkOutcome did can safe) => MkNext True did can (MkPlan toGoal safe)) <$> grant advice touches w

    ||| First by the same instructions, if they are short
    decide : List Advised -> (w : World c) -> Plan w -> Next Plan w
    decide advice w plan = fromMaybe (asPlanned False w plan) (grantBy (same ++ advice) w)
      where
        same : List Advised
        same = if plan.toGoal || howLong plan.safe >= 500 then []
                 else [(False, const (Just (mapSnd (+ 300) (instructions w.frame plan.safe))))]

    think : (frames : Nat) -> List Advised -> Decision Plan w
    think Z      advice = Now (decide advice w plan)
    think frames advice = let (end ** (way, plan)) = ahead frames w plan in Later end way (decide advice end plan)
      where
        ahead : Nat -> (w : World c) -> Plan w -> (end : World c ** (Frames w end, Plan end))
        ahead Z     w plan = (w ** (Nil, plan))
        ahead (S n) w plan = let MkNext _ did can plan = asPlanned True w plan
                                 (end ** (way, plan))  = ahead n (after did w) plan
                             in (end ** (Then did can way, plan))

    ||| At a wish that has been refused so often. The more often that was, the longer it thinks.
    look : (refused : Nat) -> Decision Plan w
    look refused = case (plan.toGoal, refused) of
        (True,  0) => maybe (think long [goal]) Now (grantBy [close] w)
        (False, 0) => think (howLong plan.safe `div` 500) [close]
        (False, 1) => think 2 [(False, rescue chart 1500 4000)]
        (False, 2) => think long [goal]
        _          => think (2 * long) [(False, rescue chart 6000 4000), (True, hurry chart 15 0)]

    ||| Only advice that has nothing to do before so many frames
    notBefore : Nat -> Advice c -> Advice c
    notBefore n advice w = advice w >>= \(script, frames) => case script of
      (frame, _) :: _ => if frame < w.frame + cast n then Nothing else Just (script, frames)
      []              => Just (script, frames)

    ||| Nobody wants anything. When there is something to do by the instructions, is there another way that leaves the finger alone for now?
    ||| So Idris only does what has to be done, and as late as possible.
    putOff : Decision Plan w
    putOff = case due plan.safe of
      Nothing => Now (asPlanned True w plan)
      Just n  =>
        let frames = if plan.toGoal then long          else howLong plan.safe `div` 500
            advice = if plan.toGoal then [close, goal] else [close]
        in if n > frames then Now (asPlanned True w plan) else case (n, frames) of
             (Z, Z) => think 0 advice
             (Z, _) => Now (asPlanned False w plan)
             _      => think n (map (mapSnd (notBefore (S frames))) advice)

------------------------------------------------------------------------------------------------------------- playing it

||| How a game went. While the finger is down, it may want to move.
record Flight where
  constructor MkFlight
  frames          : Nat
  presses         : Nat
  lags            : List Integer     -- of those that got through, how many frames later that was
  moves, followed : Nat              -- so often it wanted to move, and could
  own, taken      : Nat              -- presses by Idris, and how often it has taken the finger away
  waits           : Nat              -- so often the game had to wait for a decision,
  longest         : Integer          -- for so many microseconds at most

noFlight : Flight
noFlight = MkFlight 0 0 [] 0 0 0 0 0 0

data End = Won | Dead | TimeIsUp | Gone | Parted String

Show End where
  show Won           = "won"
  show Dead          = "dead"
  show TimeIsUp      = "time is up"
  show Gone          = "the game is gone"
  show (Parted what) = "the game went another way than the model: " ++ what

isPress : Touch -> Bool
isPress (Press _) = True
isPress _         = False

||| The player's finger, how often the wish that it has now has been refused, and the number of the frame in which it came down
record Follower where
  constructor MkFollower
  hand    : Hand
  refused : Nat
  since   : Integer

||| Plays a game, frame by frame. It is only told what the keeper lets through, and has to do what the model does.
fly : {c : Course} -> {0 mind : World c -> Type} -> {0 memory : Type} -> Keeper c mind -> Player c memory -> memory ->
      (w : World c) -> Remote w -> mind w -> (frames : Nat) -> IO (Flight, World c, End)
fly keeper player blank = go noFlight blank (MkFollower Away 0 0)
  where
    microseconds : IO Integer
    microseconds = (`div` 1000) . toNano <$> clockTime Monotonic

    ||| Tells the game what the finger does in some frames, one after the other.
    tellAll : Remote w -> Frames w end -> IO (Maybe (Remote end))
    tellAll game Nil                  = pure (Just game)
    tellAll game (Then did can later) = do
      Just game <- tell game Own did can | Nothing => pure Nothing
      tellAll game later

    ||| Sees whether the game goes through these levels, and stops where that ends. In the meantime the player does something, in the
    ||| frames with these numbers.
    follow : Remote v -> memory -> (last : World c) -> List (World c) ->
             IO (Either (World c, End) (Remote v, memory, List (Integer, Touch)))
    follow game so last []           = pure (Right (game, so, []))
    follow game so last (w :: later) = do
      Just (game, window) <- hear game | Nothing => pure (Left (last, Gone))
      case wrongIn game w of
        Just what => pure (Left (w, Parted what))
        Nothing   =>
          if w.won then celebrate game $> Left (w, Won) else
          if w.whale.dead then pure (Left (w, Dead)) else do
            let (so, done) = player so w window
            when (null window && not (null done)) (wished game (length later) done)
            Right (game, so, more) <- follow game so w later | Left end => pure (Left end)
            pure (Right (game, so, map (w.frame,) done ++ more))

    more : Bool -> Nat -> Nat
    more yes = if yes then S else id

    ||| How a decision about this frame shows in the account, that took so long and had so much time
    count : Follower -> (granted : Bool) -> (did : Touches) -> (frame, took, had : Integer) -> Flight -> Flight
    count player granted did frame took had =
        let (new, waiting) = case player.hand of
                               Coming _    => (True, True)
                               Tapped _    => (True, True)
                               Refused _ _ => (False, True)
                               _           => (False, False)
            on             = case player.hand of { Down was is => was /= is; _ => False } in
        { frames   $= S
        , presses  $= more new
        , lags     $= ((if waiting && granted then [frame - player.since] else []) ++)
        , moves    $= more on
        , followed $= more (on && granted)
        , own      $= more (any isPress did && not granted)
        , waits    $= more (took > had)
        , longest  $= max (took - had) }

    ||| What has become of the player's finger, after a frame and in what the player has done since
    onwards : (granted : Bool) -> Follower -> World c -> (done : List (Integer, Touch)) -> Flight -> (Flight, Follower)
    onwards granted (MkFollower hand refused since) w done account =
      let next  = followed granted (w.frame - since >= 10) hand w
          now   = foldl does next (map snd done)
          press = head' (reverse (filter (isPress . snd) done))
          lost  = case (hand, next) of { (Down _ _, Taken) => True; _ => False }
          again = not granted && isNothing press && sameWish next now
      in ({ taken $= more lost } account, MkFollower now (if again then S refused else 0) (maybe since fst press))

    go : Flight -> memory -> Follower -> (w : World c) -> Remote w -> mind w -> (frames : Nat) -> IO (Flight, World c, End)

    ||| A frame that has been decided, and the rest of the game. In the meantime the player may have done something already.
    decided : Flight -> memory -> Follower -> (early : List (Integer, Touch)) -> (w : World c) -> Remote w -> Next mind w ->
              (frames : Nat) -> IO (Flight, World c, End)
    decided account so finger early w game (MkNext granted did can known) frames = do
      let whose = if granted then Players else Own
      Just game              <- tell game whose did can        | Nothing => pure (account, w, Gone)
      Right (game, so, done) <- follow game so w [after did w] | Left (w, end) => pure (account, w, end)
      let (account, finger) = onwards granted finger (after did w) (early ++ done) account
      go account so finger (after did w) game known frames

    go account so finger w game known Z     = pure (account, w, TimeIsUp)
    go account so finger w game known (S n) = do
      begun <- microseconds
      case keeper finger.refused (wish finger.hand) w known of
        Now next => do
          known <- microseconds
          decided (count finger next.granted next.did w.frame (known - begun) 16667 account) so finger [] w game next n
        Later end way thought => do
          let levels = trail w way
          Just game <- tellAll game way | Nothing => pure (account, w, Gone)
          next      <- pure (force thought)
          known     <- microseconds
          let account : Flight = { frames $= (+ length levels), own $= (+ length (filter (any isPress . fst) levels)) }
                                   (count finger next.granted next.did end.frame (known - begun) (cast (length levels) * 16667) account)
          Right (game, so, early) <- follow game so w (map snd levels) | Left (w, stop) => pure (account, w, stop)
          decided account so finger early end game next (n `minus` length levels)

summary : Flight -> String
summary so =
    show so.presses ++ " presses: " ++ show (length so.lags) ++ " got through, half of them within " ++ share 50 ++ " frames, 90% within "
    ++ share 90 ++ "; " ++ show so.moves ++ " moves: " ++ show so.followed ++ " got through; Idris pressed " ++ show so.own
    ++ " times and took the finger away " ++ show so.taken ++ " times; the game had to wait for it " ++ show so.waits ++ " times"
    ++ (if so.waits == 0 then "" else ", " ++ show (cast (so.longest `div` 100) / 10.0) ++ " ms at most")
  where
    ||| So many percent of the presses that got through were not later than this.
    share : Nat -> String
    share percent = maybe "-" show (head' (drop (((length so.lags * percent) `minus` 1) `div` 100) (sort so.lags)))

||| How a game ended, for whoever was there
report : Flight -> World c -> End -> String
report so w end = case end of
    Won         => "The whale is at the goal after " ++ clock ++ "."
    Dead        => "The whale has died after " ++ clock ++ "."
    TimeIsUp    => "Time is up after " ++ clock ++ ", and the whale is alive."
    Gone        => "The game was closed after " ++ clock ++ ", and the whale is " ++ (if w.whale.dead then "dead." else "alive.")
    Parted what => "After " ++ show so.frames ++ " frames the game went another way than the model: " ++ what
  where
    ||| Minutes and seconds
    clock : String
    clock = let seconds = (so.frames + 30) `div` 60 in show (seconds `div` 60) ++ ":" ++ padLeft 2 '0' (show (seconds `mod` 60))

||| What Idris has done for somebody who played
help : Flight -> String
help so = taps (length so.lags) so.presses ++ case (so.own, so.taken) of
    (0, 0) => "Idris didn't have to do anything."
    (n, 0) => "Idris tapped " ++ times n ++ "."
    (0, m) => "Idris let go of a bubble " ++ times m ++ "."
    (n, m) => "Idris tapped " ++ times n ++ ", and let go of a bubble " ++ times m ++ "."
  where
    taps : (through, all : Nat) -> String
    taps _ 0 = ""
    taps 1 1 = "Your tap got through. "
    taps m n = (if m == n then "All your " else show m ++ " of your ") ++ show n ++ " taps got through. "

    times : Nat -> String
    times 1 = "once"
    times 2 = "twice"
    times n = show n ++ " times"

||| A level with all its rows in one string. What is proven holds for all levels, so for this one as well, and it is quicker to look
||| something up in it.
%noinline
inOne : (width, height : Nat) -> (rows : String) -> Level
inOne width height rows = MkLevel width height (\x, y => if x >= width || y >= height then Air else
  case assert_total (prim__strIndex rows (cast (y * width + x))) of { '#' => Wall; '_' => Platform; _ => Air })

||| A level of the game, where the whale starts. Levels 4 to 6 are the first three again, under water.
beginning : (level : String) -> IO (c : Course ** World c)
beginning level = do
    Just c <- pure course    | Nothing => die "Which level, 1 to 6?"
    c      <- pure (the Course ({ level := quick c.level } c))
    Just w <- pure (start c) | Nothing => die "The whale starts in a wall."
    pure (c ** w)
  where
    quick : Level -> Level
    quick l = inOne l.width l.height (pack
      [ (case l.tile x y of { Wall => '#'; Platform => '_'; Air => '.' }) | y <- [0 .. pred l.height], x <- [0 .. pred l.width] ])

    course : Maybe Course
    course = case level of
      "1" => Just course1
      "2" => Just course2Tall
      "3" => Just course3
      "4" => Just ({ water := True } course1)
      "5" => Just ({ water := True } course2Tall)
      "6" => Just ({ water := True } course3)
      _   => Nothing

------------------------------------------------------------------------------------------------------------ the programs

||| Finds a way to the goal of a level, proves that the whale survives it, and goes it in the game.
export
pilot : (level, command : String) -> IO ()
pilot level command = do
  (c ** w)  <- beginning level
  begun     <- clockTime Monotonic
  chart     <- pure (chart c)
  Just way  <- pure (wayToGoal chart 1000000 w) | Nothing => die "The pilot doesn't find a way to the goal."
  found     <- clockTime Monotonic
  Just safe <- pure (heed (const (Just way)) w) | Nothing => die "The whale would not survive the pilot's way."
  proven    <- clockTime Monotonic
  let touches = concatMap snd (fst way)
  putStrLn ("Idris has found a way to the goal in " ++ milliseconds begun found ++ " ms, and has proven in "
            ++ milliseconds found proven ++ " ms that the whale survives it: "
            ++ count isPress touches ++ " presses and " ++ count isSlide touches ++ " moves.")
  Just game    <- begin ["player Idris"] command level w | Nothing => die "The game did not start."
  (so, w, end) <- fly {mind = Safe} steady (\_, _, _ => ((), [])) () w game safe 20000
  over game
  putStrLn (report so w end)
  case end of
    Won => putStrLn ("In each of these " ++ show so.frames ++ " frames the game did what the model had said.")
    _   => exitFailure
  where
    isSlide : Touch -> Bool
    isSlide = \case { Slide _ => True; _ => False }

    count : (Touch -> Bool) -> Touches -> String
    count this = show . length . filter this

    milliseconds : Clock Monotonic -> Clock Monotonic -> String
    milliseconds from to = show (toNano (timeDifference to from) `div` 1000000)

||| The whale is safe where a level starts, and it doesn't matter how long it takes to find that out.
safely : {c : Course} -> Chart -> (w : World c) -> IO (Plan w)
safely chart w = case MkPlan False <$> heed (rescue chart 6000 20000) w <|> MkPlan True <$> heed (wayToGoal chart 1000000) w of
  Just plan => pure plan
  Nothing   => die "Nobody knows how to keep the whale alive here."

||| Lets somebody play who sits at the window.
export
guard : (level, command : String) -> IO ()
guard level command = do
    (c ** w)     <- beginning level
    chart        <- pure (chart c)
    plan         <- safely chart w
    putStrLn "You play, and Idris looks after the whale. The pointer is your finger, and Esc closes the window."
    Just game    <- begin ["guard Idris"] command level w | Nothing => die "The game did not start."
    (so, w, end) <- fly {mind = Plan} (careful chart) (\_, _, window => ((), window)) () w game plan 1000000
    over game
    putStrLn (report so w end)
    putStrLn (help so)
    case end of
      Parted _ => exitFailure
      _        => pure ()

||| A number below n that looks like chance, and what to make the next one of
roll : (dice, n : Integer) -> (Integer, Integer)
roll dice n = let next = (dice * 1103515245 + 12345) `mod` 2147483648 in ((next `div` 65536) `mod` n, next)

||| Somebody who presses, drags and lets go without thinking, mostly somewhere around the whale
record Monkey where
  constructor MkMonkey
  dice : Integer
  down : Maybe (Integer, (Integer, Integer), (Integer, Integer))   -- for so many frames; where its finger is, and where to

monkey : Player c Monkey
monkey so w _ = act so
  where
    onScreen : (Integer, Integer) -> (Integer, Integer)
    onScreen (x, y) = (max 0 (min 319 x), max 33 (min 567 y))

    ||| Where on the screen something is that is in the level
    seen : World c -> (x, y : Double) -> (Integer, Integer)
    seen w x y = (cast (x + fst w.camera), cast (568 - (y + snd w.camera)))

    around : World c -> Integer -> Integer -> (Integer, Integer) -> Integer -> ((Integer, Integer), Integer)
    around w wide high (x, y) dice =
      let (a, dice) = roll dice (2 * wide + 1)
          (b, dice) = roll dice (2 * high + 1)
      in (onScreen (x + a - wide, y + b - high), dice)

    whale : World c -> (Integer, Integer)
    whale w = seen w (cast (w.whale.across + 16)) (cast (w.whale.up + 16))

    ||| Around the whale, on a bubble, or anywhere
    place : World c -> Integer -> ((Integer, Integer), Integer)
    place w dice =
      let (which, dice) = roll dice 10
          near          = filter (\(x, y) => x >= 0 && x < 320 && y > 32 && y < 568) (map (\b => seen w b.x b.y) w.bubbles)
      in if which < 6 || null near && which < 9 then around w 70 60 (whale w) dice else
         if which < 9 then let (n, dice) = roll dice (cast (length near))
                           in around w 15 15 (fromMaybe (160, 300) (head' (drop (cast n) near))) dice
         else around w 160 270 (160, 300) dice

    towards : (step, from, to : Integer) -> Integer
    towards step from to = from + max (-step) (min step (to - from))

    act : Monkey -> (Monkey, Touches)
    act (MkMonkey dice Nothing) =
      let (n, dice) = roll dice 30 in if n /= 0 then (MkMonkey dice Nothing, []) else
      let (at, dice)   = place w dice
          (long, dice) = roll dice 2
          (n, dice)    = roll dice (if long == 0 then 7 else 120)
          (to, dice)   = around w 80 80 (whale w) dice
      in (MkMonkey dice (Just (n + 2, at, to)), [Press (cast (fst at), cast (snd at))])
    act (MkMonkey dice (Just (n, at, to))) =
      if n <= 0 then (MkMonkey dice Nothing, [Lift]) else
      let (still, dice) = roll dice 3 in if still == 0 then (MkMonkey dice (Just (n - 1, at, to)), []) else
      if at == to then let (to, dice) = around w 80 80 (whale w) dice in (MkMonkey dice (Just (n - 1, at, to)), []) else
      let (step, dice) = roll dice 25
          at           = (towards step (fst at) (fst to), towards step (snd at) (snd to))
      in (MkMonkey dice (Just (n - 1, at, to)), [Slide (cast (fst at), cast (snd at))])

||| Somebody who knows the way and what to do next, but isn't that exact with it
record Person where
  constructor MkPerson
  dice : Integer
  from : (Double, Double)            -- where on the screen the whale was when the finger came down, or a few pixels off
  todo : List (Integer, Touch)       -- what the finger does next, and before which frames. The places are as far from there as this.
  look : Integer                     -- When that has been done, there is time for another look from this frame on.

person : {c : Course} -> Chart -> Player c Person
person chart so w _ = if null so.todo && w.frame >= so.look && not (isDown w) then act (plan so) else act so
  where
    plus, minus : (Double, Double) -> (Double, Double) -> (Double, Double)
    plus  (x, y) (u, v) = (x + u, y + v)
    minus (x, y) (u, v) = (x - u, y - v)

    onScreen : World c -> (Double, Double)
    onScreen w = (cast w.whale.across + fst w.camera, cast c.rules.screen - (cast w.whale.up + snd w.camera))

    place : ((Double, Double) -> (Double, Double)) -> Touch -> Touch
    place f t = case t of { Press at => Press (f at); Slide at => Slide (f at); Lift => Lift }

    ||| What to do next: the first thing on the way to the goal, until the finger is up again. If this doesn't see a way, a tap on some
    ||| side of the whale may help.
    first : (side : Side) -> List (Integer, Touch)
    first side = case wayToGoal chart 300000 w of
      Just (script, _) => let touches : List (Integer, Touch) = concatMap (\(frame, touches) => map (frame,) touches) script
                              (now, later) = List.span (\case { (_, Lift) => False; _ => True }) touches
                          in now ++ take 1 later
      Nothing          => maybe [] (\place => [(w.frame, Press place), (w.frame + 4, Lift)]) (aim side w)

    ||| This may be up to a tenth of a second late, and the finger stays for a bit longer.
    plan : Person -> Person
    plan so =
      let (side, dice) = roll so.dice 2
          (late, dice) = roll dice 7
          (stay, dice) = roll dice 5
          touches      = first (if side == 0 then Left else Right)
          begin        = maybe w.frame fst (head' touches)
          there        = onScreen (wait (cast (begin - w.frame)) w)
          again        = map (\(frame, t) => (frame + late + (case t of { Lift => stay; _ => 0 }), place (`minus` there) t)) touches
      in { dice := dice, todo := again, look := maybe w.frame fst (last' again) + 6 } so

    act : Person -> (Person, Touches)
    act so = case so.todo of
      []                 => (so, [])
      (frame, t) :: more => if frame > w.frame then (so, []) else
        let so        = { todo := more } (case t of
                          Press _ => let (x, dice) = roll so.dice 13
                                         (y, dice) = roll dice 13
                                     in { dice := dice, from := onScreen w `plus` (cast (x - 6), cast (y - 6)) } so
                          _       => so)
            (so, more) = act so
        in (so, place (plus so.from) t :: more)

||| Lets many players play, each of them once alone and once with Idris, and says what became of the whales.
many : (who, one : String) -> {0 memory : Type} -> (player : {c : Course} -> Chart -> Player c memory) -> (blank : Integer -> memory) ->
       (level, howMany, frames, command : String) -> IO ()
many who one player blank level howMany frames command = do
    (c ** w) <- beginning level
    chart    <- pure (chart c)
    plan     <- safely chart w
    putStrLn ("level " ++ level ++ ", " ++ howMany ++ " " ++ who ++ ", " ++ frames ++ " frames each at most")
    outcome "alone     " [] careless chart w ()
    outcome {mind = Plan} "with Idris" ["guard Idris"] (careful chart) chart w plan
  where
    outcome : {c : Course} -> {0 mind : World c -> Type} -> String -> (guard : List String) -> Keeper c mind -> Chart -> (w : World c) ->
              mind w -> IO ()
    outcome name guard keeper chart w known = do
        runs <- for [1 .. cast howMany] $ \seed => do
          Just game    <- begin (("player " ++ one ++ " " ++ show seed) :: guard) command level w | Nothing => die "The game did not start."
          (so, _, end) <- fly keeper (player chart) (blank (cast seed * 7919)) w game known (cast frames)
          over game
          case end of
            Gone     => die "The game is gone."
            Parted _ => die (show end ++ ", with number " ++ show seed)
            _        => pure (so, end)
        let died = mapMaybe (\case { (so, Dead) => Just so.frames; _ => Nothing }) runs
        let won  = mapMaybe (\case { (so, Won) => Just so.frames; _ => Nothing }) runs
        let all  = foldl (<+>) noFlight (map fst runs)
        putStrLn (name ++ ": of " ++ howMany ++ " whales " ++ show (length died) ++ " died" ++ average died ++ ", and " ++ show (length won)
          ++ " got to the goal" ++ average won ++ "; " ++ show all.frames ++ " frames, " ++ summary all)
      where
        average : List Nat -> String
        average []     = ""
        average frames = ", after " ++ show (sum frames `div` length frames) ++ " frames on average"

        (<+>) : Flight -> Flight -> Flight
        a <+> b = MkFlight (a.frames + b.frames) (a.presses + b.presses) (a.lags ++ b.lags) (a.moves + b.moves) (a.followed + b.followed)
                           (a.own + b.own) (a.taken + b.taken) (a.waits + b.waits) (max a.longest b.longest)

||| Players who don't look, and players who know the way but aren't that exact
export
monkeys, people : (level, howMany, frames, command : String) -> IO ()
monkeys = many "monkeys" "monkey" (const monkey) (\seed => MkMonkey seed Nothing)
people  = many "people" "expert" person (\seed => MkPerson seed (0, 0) [] 0)
