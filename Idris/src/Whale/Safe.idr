||| Whatever a finger does, the whale can live on.
|||
||| This is for a program that stands between a player's finger and the game (Controls.idr). What the finger does gets
||| through if there is a proof that the whale can live on after it. If there is none, nothing happens. And if the whale can
||| only be saved by something that nobody does, the program does it. `neverDies` says that this keeps the whale alive, for
||| all levels, all players and all games.
|||
||| It doesn't say that everything harmless gets through, or that the whale gets anywhere. With advice that is no good nobody
||| could do anything, and the whale would be as safe as ever.
module Whale.Safe

import public Whale.Guide
import Data.Vect

%default total

||| Is it alive now? That doesn't say much, as it may be falling into a flame.
public export
alive : World c -> Bool
alive w = not w.whale.dead

||| It stands on something, and isn't going anywhere.
public export
stands : {l : Level} -> Whale l -> Bool
stands w = w.mode == Grounded && not w.sideways && (overPlatform w || overWall w)

||| No flame gets to it here, whether it burns now or not.
public export
away : Whale l -> List Flame -> Bool
away w []        = True
away w (f :: fs) = not (near w f) && away w fs

||| No bubble touches it, and there is nothing under way with any of them.
public export
apart : Whale l -> List Bubble -> Bool
apart w []        = True
apart w (b :: bs) = null b.changes && not (b.there && touches w b.x b.y b.radius) && apart w bs

||| The finger isn't going to get hold of one. If it rests, it has one already, or there is none that it could reach.
public export
quiet : Finger -> List Bubble -> Bool
quiet (Resting finger) bs = any (isJust . held) bs || isNothing (grab finger bs)
quiet _                bs = True

||| Nothing is going to happen to the whale any more, unless the finger does something. It lies on the ground, no flame is so
||| close that it could burn it, and no bubble that could push it. It will still lie there tomorrow. A program that plays on
||| to see whether that is true never comes to an end, but the proof below does.
public export
record Settled (w : World c) where
  constructor MkSettled
  lives : not w.whale.dead = True
  on    : stands w.whale = True
  far   : away w.whale c.flames = True
  short : not (touches w.whale (cast (fst c.goal)) (cast (snd c.goal)) 16) = True
  free  : apart w.whale w.bubbles = True
  idle  : quiet w.finger w.bubbles = True

-- If all of that is so, a frame changes nothing about the whale and the bubbles. These go through the frame, one part after
-- the other. Wherever the game says `if`, there is something in `Settled` that tells which way it goes.

both : {a : Bool} -> {0 b : Lazy Bool} -> (a && b) = True -> (a = True, Force b = True)
both {a = True}  yes = (Refl, yes)
both {a = False} yes = absurd yes

isNot : {a : Bool} -> not a = True -> a = False
isNot {a = False} _  = Refl
isNot {a = True} yes = absurd yes

||| It isn't burnt.
notBurnt : (n : Integer) -> (w : Whale l) -> (fs : List Flame) -> away w fs = True -> burnt n fs w = False
notBurnt n w []        _   = Refl
notBurnt n w (f :: fs) far =
  let (here, there) = both {a = not (near w f)} far
  in rewrite isNot {a = near w f} here in notBurnt n w fs there

||| The bubbles don't change.
sameBubbles : (w : Whale l) -> (bs : List Bubble) -> apart w bs = True -> mapMaybe Bubbles.tick bs = bs
sameBubbles w []                                    _    = Refl
sameBubbles w (MkBubble x y r t h n (_ :: _) :: bs) free = absurd free
sameBubbles w (MkBubble x y r t h n []       :: bs) free =
  let (_, others) = both {a = not (t && touches w x y r)} free in cong (MkBubble x y r t h n [] ::) (sameBubbles w bs others)

noChange : (w : Whale l) -> (bs : List Bubble) -> apart w bs = True -> tickAll bs = bs
noChange w bs free with (allDone bs)
  _ | True  = Refl
  _ | False = sameBubbles w bs free

||| It meets none of them.
noMeeting : (rules : Rules) -> (here : (Spot, Spot)) -> {l : Level} -> (w : Whale l) -> (bs : List Bubble) ->
            apart w bs = True -> meet rules here w bs = (w, bs)
noMeeting rules here w []        _    = Refl
noMeeting rules here w (b :: bs) free with (both {a = null b.changes} free)
  _ | (_, more) with (both {a = not (b.there && touches w b.x b.y b.radius)} more)
    _ | (missed, others) with (outside here b.x b.y)
      _ | True  = rewrite noMeeting rules here w bs others in Refl
      _ | False = rewrite missed in rewrite noMeeting rules here w bs others in Refl

||| The finger doesn't get hold of one.
noGrab : (finger : Finger) -> (bs : List Bubble) -> quiet finger bs = True -> rest finger bs bs = bs
noGrab Up               bs _ = Refl
noGrab Moving           bs _ = Refl
noGrab (Resting finger) bs idle with (any (isJust . Bubbles.Bubble.held) bs)
  _ | True  = Refl
  _ | False with (grab finger bs)
    _ | Nothing = Refl
    _ | Just _  = absurd idle

||| It doesn't move.
still : (water : Bool) -> {l : Level} -> (w : Whale l) -> stands w = True -> move water w = w
still water (MkWhale p Grounded False sx sy t o c d) on
  with (overPlatform (MkWhale p Grounded False sx sy t o c d)) proof plat
  _ | True  = Refl
  _ | False with (overWall (MkWhale p Grounded False sx sy t o c d)) proof wall
    _ | True  = Refl
    _ | False = absurd on
still water (MkWhale p Grounded True sx sy t o c d) on = absurd on
still water (MkWhale p Rising   _ sx sy t o c d) on = absurd on
still water (MkWhale p Sinking  _ sx sy t o c d) on = absurd on
still water (MkWhale p Falling  _ sx sy t o c d) on = absurd on

notRising : {l : Level} -> (w : Whale l) -> stands w = True -> (w.mode == Rising) = False
notRising (MkWhale _ Grounded _ _ _ _ _ _ _) _  = Refl
notRising (MkWhale _ Rising   _ _ _ _ _ _ _) on = absurd on
notRising (MkWhale _ Sinking  _ _ _ _ _ _ _) _  = Refl
notRising (MkWhale _ Falling  _ _ _ _ _ _ _) _  = Refl

||| So after a frame it is all as it was.
unchanged : (c : Course) -> (n : Integer) -> (finger : Finger) -> (w : Whale c.level) -> (bs : List Bubble) ->
            not w.dead = True -> stands w = True -> away w c.flames = True -> apart w bs = True -> quiet finger bs = True ->
            through c n finger w (tickAll bs) = (w, bs)
unchanged c n finger w bs lives on far free idle =
  rewrite noChange w bs free in rewrite notBurnt n w c.flames far in rewrite isNot {a = w.dead} lives in
  rewrite still c.water w on in rewrite isNot {a = w.dead} lives in rewrite notRising w on in
  rewrite noMeeting c.rules (around w) w bs free in rewrite noGrab finger bs idle in Refl

||| However many frames go by, the whale is alive.
forever : {c : Course} -> (w : World c) -> w.won = False -> Settled w -> (n : Nat) -> alive (wait n w) = True
forever w playing now Z = now.lives
forever (MkWorld w bs finger frame coins False camera) Refl now (S n) =
  rewrite unchanged c (frame + 1) finger w bs now.lives now.on now.far now.free now.idle in
  rewrite isNot {a = w.dead} now.lives in
  rewrite isNot {a = touches w (cast (fst c.goal)) (cast (snd c.goal)) 16} now.short in
  forever (MkWorld w bs finger (frame + 1) (leave w coins) False (World.follow camera (view c w))) Refl
          (MkSettled now.lives now.on now.far now.short now.free now.idle) n

||| A level that has been won is over, and nothing happens in it.
over : {c : Course} -> (w : World c) -> w.won = True -> alive w = True -> (n : Nat) -> alive (wait n w) = True
over w _   lives Z     = lives
over w won lives (S n) = rewrite won in over w won lives n

||| What the finger does between two frames: mostly nothing, but it may also go up and come down again somewhere else
public export
Touches : Type
Touches = List Touch

||| Can it do that, one after the other?
public export
inTurn : {c : Course} -> Touches -> World c -> Bool
inTurn []        w = True
inTurn (t :: ts) w = possible t w && inTurn ts (touch t w)

||| The next frame, when the finger has done that
public export
after : {c : Course} -> Touches -> World c -> World c
after []        w = step w
after (t :: ts) w = after ts (touch t w)

||| The whale can be kept alive from here on. Either whatever happens, happens without harm (`Alone`), or it is alive now,
||| and if the finger does this, which it can, it is safe a frame later (`Do`).
|||
||| So this is a proof, and also the instructions: take it apart, and it says what to do in this frame. The equations in it
||| have a `0`, so they aren't there when the program runs, and what is left is a list of frames with a few touches in it.
public export
data Safe : {c : Course} -> World c -> Type where
  Alone : (0 always : (n : Nat) -> alive (wait n w) = True) -> Safe w
  Do    : (touches : Touches) -> (0 can : inTurn touches w = True) -> (0 now : alive w = True) ->
          Safe (after touches w) -> Safe w

||| The whale can be left alone if the level is won, or if nothing is going to happen to it any more.
export
resting : {c : Course} -> (w : World c) -> Maybe (Safe w)
resting w with (w.won) proof won
  _ | True  = (\lives => Alone (over w won lives)) <$> check (alive w)
  _ | False = do
        lives <- check (not w.whale.dead)
        on    <- check (stands w.whale)
        far   <- check (away w.whale c.flames)
        short <- check (not (touches w.whale (cast (fst c.goal)) (cast (snd c.goal)) 16))
        free  <- check (apart w.whale w.bubbles)
        idle  <- check (quiet w.finger w.bubbles)
        Just (Alone (forever w won (MkSettled lives on far short free idle)))

||| What the finger does, and before which frames
public export
Script : Type
Script = List (Integer, Touches)

||| If the whale survives this, and can be left alone after so many frames at most, that is a proof.
export
byScript : {c : Course} -> Script -> (frames : Nat) -> (w : World c) -> Maybe (Safe w)
byScript script Z     w = resting w
byScript script (S n) w = case script of
    []                       => resting w <|> go [] []
    (frame, touches) :: more => if frame > w.frame then go [] script else go touches more
  where
    go : Touches -> Script -> Maybe (Safe w)
    go touches script = do
      can <- check (inTurn touches w)
      now <- check (alive w)
      Do touches can now <$> byScript script n (after touches w)

||| What somebody would do to save the whale, and how many frames that takes. It may be nonsense.
public export
Advice : Course -> Type
Advice c = World c -> Maybe (Script, Nat)

||| The whale is safe if the advice is any good.
export
heed : {c : Course} -> Advice c -> (w : World c) -> Maybe (Safe w)
heed advice w = advice w >>= \(script, frames) => byScript script frames w

||| What the finger does before a frame, and the proofs that it can, and that the whale is safe after it
public export
record Outcome {0 c : Course} (w : World c) where
  constructor MkOutcome
  did   : Touches
  0 can : inTurn did w = True
  safe  : Safe (after did w)

||| A frame by the instructions
export
asPlanned : {c : Course} -> (w : World c) -> Safe w -> Outcome w
asPlanned w (Do touches can _ rest) = MkOutcome touches can rest
asPlanned w (Alone always)          = MkOutcome [] Refl (Alone (\n => always (S n)))

||| The wish comes true if the finger can do that, and if the advice for the time after it is good.
export
grant : {c : Course} -> Advice c -> (wish : Touches) -> (w : World c) -> Maybe (Outcome w)
grant advice wish w = do
  can  <- check (inTurn wish w)
  safe <- heed advice (after wish w)
  Just (MkOutcome wish can safe)

||| A frame in which somebody may have a wish. `Just []` is the wish that the finger stays as it is. If it can be granted,
||| there are new instructions. If not, it goes on by the old ones. Either way there is a proof that the whale is safe after
||| that, or this wouldn't have its type.
export
next : {c : Course} -> Advice c -> (wish : Maybe Touches) -> (w : World c) -> Safe w -> Outcome w
next advice wish w safe = fromMaybe (asPlanned w safe) (wish >>= \wish => grant advice wish w)

||| The same for many frames
public export
afterAll : {c : Course} -> (did : Vect n Touches) -> World c -> World c
afterAll []           w = w
afterAll (one :: did) w = afterAll did (after one w)

||| A game in which somebody wants something in every frame: what the finger does
public export
play : {c : Course} -> Advice c -> (wishes : Vect n (Maybe Touches)) -> (w : World c) -> Safe w ->
       (did : Vect n Touches ** Safe (afterAll did w))
play advice []              w safe = ([] ** safe)
play advice (wish :: later) w safe =
  let MkOutcome one _ safe = next advice wish w safe
      (did ** safe)        = play advice later (after one w) safe
  in (one :: did ** safe)

||| Who is safe is alive.
0 nowAlive : Safe w -> alive w = True
nowAlive (Alone always) = always 0
nowAlive (Do _ _ now _) = now

||| Whatever anybody wants, and whatever anybody advises, the whale is alive after what the finger does. The proof is a
||| single line, because `play` can't lose the proof on the way.
export
0 neverDies : {c : Course} -> (advice : Advice c) -> (wishes : Vect n (Maybe Touches)) ->
              (w : World c) -> (safe : Safe w) ->
              alive (afterAll (fst (play advice wishes w safe)) w) = True
neverDies advice wishes w safe = nowAlive (snd (play advice wishes w safe))
