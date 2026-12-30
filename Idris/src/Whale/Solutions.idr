||| Small proofs to try by yourself, with a solution for each. There are other ways to do them, and if Idris takes yours, it is right.
module Whale.Solutions

import Whale.Floors
import Whale.Safe

%default total

-- 1. One pixel up is one pixel more. To say what is known about `further` takes longer than to prove it.

||| Either there is a next pixel, and it is one more, or this is the last one.
nextOrLast : {n : Nat} -> (p : Fin (S n)) ->
             Either (q ** (further p = Just q, finToNat q = S (finToNat p))) (further p = Nothing, finToNat p = n)
nextOrLast {n = Z}   FZ     = Right (Refl, Refl)
nextOrLast {n = S _} FZ     = Left (FS FZ ** (Refl, Refl))
nextOrLast {n = S _} (FS p) = case nextOrLast p of
  Left (q ** (next, more)) => Left (FS q ** (rewrite next in Refl, cong S more))
  Right (none, last)       => Right (rewrite none in Refl, cong S last)

sizeAbove : (y : Place) -> size (above y) = S (size y)
sizeAbove (At t p) = case nextOrLast p of
  Left (q ** (next, more)) => rewrite next in rewrite more in Refl
  Right (none, last)       => rewrite none in rewrite last in Refl

-- 2. The whale never covers more than two tiles. There are two ways to cover one, and in each it is clear which that is.

atMostTwo : Covers p t -> Either (t = p.tiles) (t = S p.tiles)
atMostTwo Here = Left Refl
atMostTwo Next = Right Refl

-- 3. Every fall ends on an edge. Whatever kind of a last frame there was, it had to come with a proof of that.

endsOnEdge : {0 x, y, end : Place} -> Falls l x y end -> end.pixels = FZ
endsOnEdge (Last (Stays edge _))              = edge
endsOnEdge (Last (Arrives _ (OnWall edge _))) = edge
endsOnEdge (Last (Arrives _ (On edge _)))     = edge
endsOnEdge (Then _ fall)                      = endsOnEdge fall

-- 4. A whale that falls two pixels in a frame can hang in the air for good: one pixel above the floor there is no room for
-- two. This isn't only so on paper. Build the original with `SlowYspd` 2 instead of 1, start the first level and don't touch
-- anything. After seven and a half seconds the whale is one pixel above the ground, falling, and there it stays.

||| A frame of a fall of two pixels, if there is room for that
twoDown : Level -> (x, y : Place) -> Place
twoDown l x y = case free l x (below (below y)) of
  Yes _ => below (below y)
  No _  => y

plain : Level
plain = fromRows 3 [ "###", "...", "..." ]

hangs : (twoDown Solutions.plain (at 32) (at 33) = at 33, Not ((at 33).pixels = FZ))
hangs = (Refl, \case Refl impossible)

-- 5. A level with a hole has no floor. If someone claims that it has, ask about the column with the hole.

holed : Level
holed = fromRows 3 [ "#.#", "...", "..." ]

noFloor : Not (Floor Solutions.holed)
noFloor floor = case floor 1 (LTESucc (LTESucc LTEZero)) of Refl impossible

-- 6. If a lesson works when the taps are late, it works when they are less late. The proof has a branch for each way to be
-- late, and for fewer ways it takes fewer branches. Nothing is played for this, so it holds for every lesson in every level.

sameLate : (k : Fin n) -> (more : LTE n m) -> finToNat (weakenLTE k more) = finToNat k
sameLate FZ     (LTESucc _)    = Refl
sameLate (FS k) (LTESucc more) = cong S (sameLate k more)

inLessTime : {0 steps : List Step} -> LTE m n -> Works n coin steps w -> Works m coin steps w
inLessTime _    (Rests played yes) = Rests played yes
inLessTime less (Taps played rest) = Taps played (\late =>
  let (free, works) = rest (weakenLTE late (LTESucc less))
  in rewrite sym (sameLate late (LTESucc less)) in (free, inLessTime less works))

-- 7. A whale that is safe may need help right now, and then nothing can be said about a frame in which the finger does
-- nothing. If the whale can be left alone, that is so from the next frame on as well.

idle : {c : Course} -> {w : World c} -> Safe w -> Maybe (Safe (step w))
idle (Alone always)        = Just (Alone (\n => always (S n)))
idle (Do []       _ _ rest) = Just rest
idle (Do (_ :: _) _ _ _)    = Nothing

-- 8. A whale that is safe may be stuck. This is `Safe` once more, but there is only one good end.

||| The goal can be reached from here.
data Winnable : {c : Course} -> World c -> Type where
  There : w.won = True -> Winnable w
  Then  : (touches : Touches) -> inTurn touches w = True -> Winnable (after touches w) -> Winnable w

winnable : {c : Course} -> Script -> (frames : Nat) -> (w : World c) -> Maybe (Winnable w)
winnable script frames w = There <$> check w.won <|> case frames of
    Z   => Nothing
    S n => case script of
      []                       => go n [] []
      (frame, touches) :: more => if frame > w.frame then go n [] script else go n touches more
  where
    go : Nat -> Touches -> Script -> Maybe (Winnable w)
    go n touches script = do
      can <- check (inTurn touches w)
      Then touches can <$> winnable script n (after touches w)
