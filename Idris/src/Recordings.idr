||| Holds the model to recordings of the original game. C/tests/replay.c says what is in one of these.
module Recordings

import public Whale.Courses
import public Whale.Safe
import Data.List
import Data.List1
import public Data.SortedMap
import Data.String
import System
import System.File

%hide System.File.Mode.Mode

||| What is on record of a part of the game after a frame: "p.x" is "33", and so on
public export
Part : Type
Part = SortedMap String String

||| The parts are the scenes, s0, s1 and so on, and gs, the game that is saved.
public export
State : Type
State = SortedMap String Part

number : Part -> String -> Maybe Double
number s key = cast <$> lookup key s

whole : Part -> String -> Maybe Integer
whole s key = do
  n <- number s key
  let i = cast {to = Integer} n
  if cast i == n then Just i else Nothing

flag : Part -> String -> Maybe Bool
flag s key = (== 1) <$> whole s key

||| There is a whale only where it is proven to be free.
whale : (l : Level) -> Part -> Maybe (Whale l)
whale l s = do
  x     <- whole s "p.x"
  y     <- whole s "p.y"
  place <- position l (at x) (at y)
  [| MkWhale (pure place) (mode <$> whole s "p.am") (flag s "p.lat") (cast <$> whole s "p.xa") (cast <$> whole s "p.ya")
             (whole s "p.dx") (whole s "p.gy") (number s "cf") (flag s "p.dead") |]
  where
    mode : Integer -> Mode
    mode 0 = Grounded
    mode 1 = Rising
    mode 2 = Sinking
    mode _ = Falling

||| Things of a kind: b0, b1 and so on, of which there are b.n
things : (kind : String) -> (Part -> String -> Maybe a) -> Part -> List a
things kind read s = mapMaybe (\n => read s (kind ++ show n ++ ".")) [0 .. fromMaybe 0 (whole s (kind ++ ".n")) - 1]

||| The picture of a bubble has a radius of 64 pixels, and is made smaller. What is under way with it is not on record.
bubble : Part -> String -> Maybe Bubble
bubble s b = [| MkBubble (number s (b ++ "x")) (number s (b ++ "y")) ((* 64) . single <$> number s (b ++ "sx")) (flag s (b ++ "fz"))
                         held (cast <$> whole s (b ++ "bl")) (pure []) |]
  where
    held : Maybe (Maybe Spot)
    held = do
      yes <- flag s (b ++ "mv")
      if yes then Just <$> [| MkPair (number s (b ++ "rx")) (number s (b ++ "ry")) |] else Just Nothing

coin : Part -> String -> Maybe Coin
coin s c = [| MkPair (whole s (c ++ "x")) (whole s (c ++ "y")) |]

||| A level after a frame
public export
record Frame where
  constructor MkFrame
  scene   : String
  course  : Course
  running : Bool
  time    : Double
  whale   : Whale course.level
  bubbles : List Bubble
  camera  : (Double, Double)
  coins   : Lazy (List Coin)
  left    : Nat                 -- so many coins
  flames  : Lazy (List Bool)    -- which of them burn
  count   : Integer             -- of the frames in which the level has been going on, which is what flames go by

frame : (small : Bool) -> (saved : Part) -> (String, Part) -> Maybe Recordings.Frame
frame small saved (scene, s) = do
  level <- whole s "level"
  time  <- number saved ("l" ++ show level ++ ".time")
  water <- flag s "water"
  rules <- [| MkRules (cast <$> whole s "db") (flag s "amb") (flag s "inf") (Just (if small then 480 else 568)) |]
  let c : Course = { water := water, rules := rules }
                     (case level `mod` 3 of { 1 => course1; 2 => if small then course2 else course2Tall; _ => course3 })
  going <- flag s "running"
  w     <- whale c.level s
  left  <- whole s "c.n"
  at    <- [| MkPair (number s "x") (number s "y") |]
  Just (MkFrame scene c going time w (things "b" bubble s) at (things "c" coin s) (cast left)
                (mapMaybe (\n => flag s ("h" ++ show n ++ ".act")) [0 .. length c.flames `minus` 1]) 0)

||| The bubbles that a frame begins with. One that is used up in it is only in the state before.
present : (before, after : List Bubble) -> List Bubble
present before after = map now before ++ filter (\b => not (any (at b) before)) after
  where
    at : Bubble -> Bubble -> Bool
    at a b = a.x == b.x && a.y == b.y
    now : Bubble -> Bubble
    now b = fromMaybe b (find (at b) after)

same : Whale k -> Whale l -> Bool
same v w = v.across == w.across && v.up == w.up

export
alike : Whale k -> Whale l -> Bool
alike v w = same v w && v.mode == w.mode && v.sideways == w.sideways && v.speedX == w.speedX && v.speedY == w.speedY
         && v.target == w.target && v.takeoff == w.takeoff && v.ceiling == w.ceiling && v.dead == w.dead

||| In how many frames ...
record Count where
  constructor MkCount
  frames, falls, places, wholes, coins, flames, burns, unread : Nat

Semigroup Count where
  a <+> b = MkCount (a.frames + b.frames) (a.falls + b.falls) (a.places + b.places) (a.wholes + b.wholes)
                    (a.coins + b.coins) (a.flames + b.flames) (a.burns + b.burns) (a.unread + b.unread)

Monoid Count where
  neutral = MkCount 0 0 0 0 0 0 0 0

||| The frame that the model makes of the one before, held against the one that is on record. A level's first frame only shows it,
||| and in some later ones time stands still.
compare : (before : Recordings.Frame) -> (after : Recordings.Frame) -> (Recordings.Frame, Count)
compare before after =
  if before.count == 0 then ({ coins := before.coins, count := 1 } after, neutral) else
  if after.time <= before.time then ({ coins := before.coins, count := before.count } after, neutral) else
    let count = before.count + 1
        burns = not before.whale.dead && burnt count before.course.flames before.whale
        whale : Whale before.course.level := if burns then die before.whale else before.whale
        moved = move before.course.water whale
        met   = if passes moved then moved else foldl bounced moved (present before.bubbles after.bubbles)
        coins = if met.dead then force before.coins else leave met before.coins
    in ( { coins := delay coins, count := count } after
       , MkCount 1 (one (moved.mode == Falling)) (one (same met after.whale)) (one (alike met after.whale))
                   (one (length coins == after.left))
                   (one (map (burning count . (.burns)) before.course.flames == force after.flames)) (one burns) 0 )
  where
    one : Bool -> Nat
    one yes = if yes then 1 else 0

    bounced : {l : Level} -> Whale l -> Bubble -> Whale l
    bounced w b = case meeting w b of { Bounced w => w; _ => w }

||| The levels that there are, two when one gives way to another. Nothing stands for one that could not be read, and one with a
||| whale in a wall can't be.
export
levels : (small : Bool) -> State -> List (Maybe Recordings.Frame)
levels small s = map (frame small (fromMaybe empty (lookup "gs" s)))
                     (filter (\(_, part) => lookup "kind" part == Just "game") (SortedMap.toList s))

||| After a frame has been drawn. A level that has not begun yet can wait.
drawn : (small : Bool) -> State -> (List Recordings.Frame, Count) -> (List Recordings.Frame, Count)
drawn small s (before, count) =
    let next = mapMaybe follow (levels small s) in (mapMaybe fst next, foldl (<+>) count (map snd next))
  where
    follow : Maybe Recordings.Frame -> Maybe (Maybe Recordings.Frame, Count)
    follow Nothing  = Just (Nothing, { unread := 1 } neutral)
    follow (Just f) = case find (\b => b.scene == f.scene) before of
      Just b  => Just (mapFst Just (compare b f))
      Nothing => if f.running then Just (Just f, neutral) else Nothing

||| What there is in a recording: a finger does something, or the system takes the finger away, or a frame is drawn, and then things
||| are so
data Event = Finger State Touch | Cancel | Drawn State

||| The rest of the state isn't needed here.
export
wanted : (part, key : String) -> Bool
wanted "gs"  key = isSuffixOf ".time" key
wanted "dir" key = key == "paused"
wanted "td"  key = key == "on"
wanted _     key = any (`isPrefixOf` key) ["p.", "b", "c"] && not (isSuffixOf ".fr" key) || isSuffixOf ".act" key
                || elem key ["kind", "level", "running", "water", "x", "y", "db", "amb", "inf", "paused", "touch"]

export
set : (part, key, value : String) -> State -> State
set part key value s = insert part (insert key value (fromMaybe empty (lookup part s))) s

export
unset : (part, key : String) -> State -> State
unset part "kind" s = delete part s
unset part key    s = maybe s (\p => insert part (delete key p) s) (lookup part s)

||| The text up to a character, and what comes after that
export
cut : Char -> String -> (String, String)
cut c s = let (before, after) = break (== c) s in (before, maybe "" snd (strUncons after))

||| What a finger does: b, m and e are for began, moved and ended.
export
finger : List String -> Maybe Touch
finger ["b", x, y] = Just (Press (cast x, cast y))
finger ["m", x, y] = Just (Slide (cast x, cast y))
finger ("e" :: _)  = Just Lift
finger _           = Nothing

||| Goes through a recording. F is a new frame, and the lines with S after it are what has changed.
covering
events : (Event -> a -> a) -> a -> File -> IO a
events happens = go empty False
  where
    done : State -> (new : Bool) -> a -> a
    done s new so = if new then happens (Drawn s) so else so

    covering
    go : State -> (new : Bool) -> a -> File -> IO a
    go s new so file = do
      Right line <- fGetLine file | Left _ => pure (done s new so)
      case strM line of
        StrNil           => pure (done s new so)
        StrCons 'S' rest =>
          let (name, value) = cut '=' (trim rest)
              (part, key)   = cut '.' name in
          if isPrefixOf "-" part then go (unset (snd (cut '-' part)) key s) new so file
          else if wanted part key then go (set part key value s) new so file
          else go s new so file
        StrCons 'F' rest => go (set "frame" "time" (last ("" ::: words rest)) s) True (done s new so) file
        StrCons 'I' rest => case finger (words rest) of
          Nothing => go s False (happens Cancel (done s new so)) file
          Just t  => go s False (happens (Finger s t) (done s new so)) file
        _ => go s False (done s new so) file

covering
recorded : (Event -> a -> a) -> a -> (path : String) -> IO a
recorded happens so path = do
  Right file <- popen ("gunzip -c '" ++ path ++ "'") Read | Left e => die (path ++ ": " ++ show e)
  so <- events happens so file
  0  <- pclose file | _ => die ("could not read all of " ++ path)
  pure so

covering
checked : (path : String) -> IO Count
checked path = do
  (_, count) <- recorded one ([], neutral) path
  putStrLn (last (split (== '/') path) ++ ": " ++ show count.frames ++ " frames")
  pure count
  where
    one : Event -> (List Recordings.Frame, Count) -> (List Recordings.Frame, Count)
    one (Drawn s) so = drawn (isInfixOf "small-screen" path) s so
    one _         so = so

||| Is what the model makes of each frame the next one that is on record?
export
covering
check : (paths : List String) -> IO ()
check paths = do
  n <- concat <$> traverse checked paths
  putStrLn (unlines
    [ show n.frames ++ " frames in " ++ show (length paths) ++ " recordings, " ++ show n.falls ++ " of them of a fall"
    , show n.places ++ " with the whale in the same place"
    , show n.wholes ++ " with the whale the same in everything"
    , show n.coins ++ " with the same coins"
    , show n.flames ++ " with the same flames, which burnt the whale " ++ show n.burns ++ " times" ])
  when (n.unread > 0) (die (show n.unread ++ " frames could not be read, or have a whale in a wall."))
  when (n.frames == 0 || any (/= n.frames) [n.places, n.coins, n.flames]) exitFailure

||| A level that the model plays by itself, and how that goes
record Run where
  constructor MkRun
  scene        : String
  {course      : Course}
  world        : World course
  begun        : Bool            -- the first frame of a level only shows it, and so does the one after that
  frames, same : Nat             -- in which something could happen
  lost         : Maybe String    -- where the model and the game parted

||| The level that is being played, whether that is what the finger has come down on, and the levels before
record Replay where
  constructor MkReplay
  now    : Maybe Run
  ours   : Bool
  before : List Run

||| Something that the model has got wrong, if it has. It doesn't say where a bubble is that is on its way, and when a level has been
||| won it is over.
export
wrong : World c -> Recordings.Frame -> Maybe String
wrong w f =
    if not (alike w.whale f.whale) then Just "the whale" else
    if length w.coins /= f.left then Just "the coins" else
    if w.won then Nothing else
    if w.camera /= f.camera then Just "the camera" else
    if length w.bubbles /= length f.bubbles then Just "how many bubbles there are" else
    describe <$> find (\(a, b) => not (equal a b)) (zip w.bubbles f.bubbles)
  where
    equal : Bubble -> Bubble -> Bool
    equal a b = a.there == b.there && a.left == b.left && a.held == b.held
             && (not a.there || a.x == b.x && a.y == b.y && a.radius == b.radius)

    describe : (Bubble, Bubble) -> String
    describe (a, b) = "a bubble, " ++ tell a ++ " and not " ++ tell b
      where
        tell : Bubble -> String
        tell b = "at " ++ show b.x ++ " " ++ show b.y ++ " with a radius of " ++ show b.radius
              ++ (if b.there then "" else ", on its way") ++ (if isJust b.held then ", held" else "") ++ ", good for " ++ show b.left

||| The level as it begins
beginning : Recordings.Frame -> Run
beginning f = MkRun f.scene (MkWorld f.whale f.bubbles Up 1 (force f.coins) False f.camera) False 0 0 Nothing

||| What becomes of bubbles in a frame that takes no time: what is new gets under way, and the rest waits.
standstill : List Bubble -> List Bubble
standstill = mapMaybe (\b => if all new b.changes then tick b else Just b)
  where
    new : Change -> Bool
    new (Resize _ _ n)  = n == 0
    new Grabbed         = True
    new (Swell _ n)     = n == 0
    new (Shift _ _ _ n) = n == 0
    new (Send _ n)      = n == 0

||| The model plays by itself. It is shown how a level begins, and then told only what the finger does, and when time stands still.
replayed : Bool -> Event -> Replay -> Replay
replayed small event r = case event of
    Cancel         => { ours := False } r
    Finger s touch =>
      let ours = case touch of { Press (_, y) => y > 32 && any (open' s) (current s); _ => r.ours }
      in { ours := ours, now $= map (\run => if ours then { world $= World.touch touch } run else run) } r
    Drawn s => case current s of
      Nothing => { now := Nothing, before $= (toList r.now ++) } r
      Just f  => case r.now of
        Just run => if run.scene == f.scene then { now := Just (drawnBy run s f) } r
                                            else if f.running then MkReplay (Just (beginning f)) False (run :: r.before) else r
        Nothing  => if f.running then MkReplay (Just (beginning f)) False r.before else r
  where
    ||| When one level gives way to another, only the new one counts, as soon as it runs.
    current : State -> Maybe Recordings.Frame
    current s = let all = catMaybes (levels small s)
                in last' (filter (.running) all) <|> (r.now >>= \run => find (\f => f.scene == run.scene) all)

    is : State -> (part, key : String) -> Bool
    is s part key = fromMaybe False (lookup part s >>= \p => flag p key)

    ||| Does the level hear of a finger that comes down?
    open' : State -> Recordings.Frame -> Bool
    open' s f = f.running && is s "td" "on" && is s f.scene "touch" && not (is s f.scene "paused")

    drawnBy : Run -> State -> Recordings.Frame -> Run
    drawnBy run s f =
      let w     = run.world
          goes  = run.begun && not w.won && f.running && not (is s "dir" "paused")
          still = (lookup "frame" s >>= \p => number p "time") == Just 0
          world : World run.course
                = if not run.begun then { bubbles $= standstill } w else
                  if not goes then w else
                  -- After a pause there is a frame that takes no time, but the whale moves.
                  if still then oneFrame w.frame (standstill w.bubbles) w else step w
          bad   = wrong world f
      in { world := world, begun := True
         , frames $= (+ (if goes then 1 else 0)), same $= (+ (if goes && isNothing bad then 1 else 0))
         , lost $= (<|> ((\what => "after " ++ show run.frames ++ " frames: " ++ what) <$> bad)) } run

export
covering
replay : (paths : List String) -> IO ()
replay paths = do
    runs <- concat <$> traverse one paths
    let frames : Nat = sum (map (.frames) runs)
    let same   : Nat = sum (map (.same) runs)
    putStrLn ("The model has played " ++ show (length runs) ++ " levels by itself. " ++ show same ++ " of " ++ show frames
              ++ " frames are the same.")
    when (frames == 0 || any (\run => isJust run.lost) runs) exitFailure
  where
    one : String -> IO (List Run)
    one path = do
      r <- recorded (replayed (isInfixOf "small-screen" path)) (MkReplay Nothing False []) path
      let runs = reverse (toList r.now ++ r.before)
      putStrLn (last (split (== '/') path) ++ ": " ++ joinBy ", " (map (\run => show run.frames ++ " frames") runs))
      for_ (mapMaybe (.lost) runs) $ \what => putStrLn ("  not the same " ++ what)
      pure runs
