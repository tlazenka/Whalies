||| Looks through a program before it runs
|||
||| What somebody has written on cards can be anything. This finds out what is on the stack at each place, and then makes a `Program`
||| of the cards, which has all of that in its type. So nobody has to trust the first half: if that is wrong, the second doesn't come
||| about. The machine in C has only the first (Ada/engine/look.c), and it has to stop at the same cards.
module Engine.Look

import Data.Either
import Data.Maybe
import Data.SortedMap
import Engine.Machine

%default total

--------------------------------------------------------------------------------------------------- cards as they are written

||| What is written on a card, before anybody knows whether it makes sense there
public export
Raw : Operand -> Type
Raw = \case
  ALiteral    => (a : Ty ** Literal a)
  AVariable   => Nat
  ACaptured   => Nat
  ANumber     => Integer
  APlace      => Nat
  ASubprogram => Nat
  ASignature  => Signature
  AnException => Exception
  AText       => String

public export
record RawCard where
  constructor MkRaw
  kind    : Kind
  written : All Raw (operands kind)

||| A subprogram: what is on its SUBPROGRAM, and the cards after that. The program itself has no such card, and is the first of them.
public export
record RawBody where
  constructor MkRawBody
  signature : Signature
  cards     : List RawCard

||| Goes through what is written on a card, and gives up if there is Nothing for one of them.
each : {ops : List Operand} -> ((o : Operand) -> Raw o -> Maybe (p o)) -> All Raw ops -> Maybe (All p ops)
each {ops = []}     f []        = Just []
each {ops = o :: _} f (x :: xs) = [| f o x :: each f xs |]

------------------------------------------------------------------------------------------------------- whether they fit

||| Whether two of them are the same, with a proof if they are
interface Same t where
  same : (x, y : t) -> Maybe (x = y)

sameThing : (a, b : Ty) -> Maybe (a = b)
sameStack : (s, t : Shape) -> Maybe (s = t)

sameThing Number          Number        = Just Refl
sameThing Truth           Truth         = Just Refl
sameThing (Reference a)   (Reference b) = (\Refl => Refl) <$> sameThing a b
sameThing (Closure xs ys) (Closure s t) = (\Refl, Refl => Refl) <$> sameStack xs s <*> sameStack ys t
sameThing _               _             = Nothing

sameStack []       []       = Just Refl
sameStack (a :: s) (b :: t) = (\Refl, Refl => Refl) <$> sameThing a b <*> sameStack s t
sameStack _        _        = Nothing

Same Ty where
  same = sameThing

Same (List Ty) where
  same = sameStack

Same t => Same (Maybe t) where
  same Nothing  Nothing  = Just Refl
  same (Just x) (Just y) = (\Refl => Refl) <$> same x y
  same _        _        = Nothing

Same Signature where
  same (MkSignature cs xs ys) (MkSignature ds s t) = (\Refl, Refl, Refl => Refl) <$> same cs ds <*> same xs s <*> same ys t

||| What is under the things that a card takes, if they are there
beneath : (takes, stack : Shape) -> Maybe (rest : Shape ** takes ++ rest = stack)
beneath []           stack        = Just (stack ** Refl)
beneath (_ :: _)     []           = Nothing
beneath (a :: takes) (b :: stack) = do
  both           <- same a b
  (rest ** more) <- beneath takes stack
  Just (rest ** cong2 (::) both more)

literal : (a : Ty) -> (c : Ty ** Literal c) -> Maybe (Literal a)
literal a (c ** x) = (\both => rewrite both in x) <$> same a c

||| In the list of the cards an a and a b are anything, and so is the closure that a card is about. What they are is written on the card,
||| or it is on top of the stack. This has all that they can be. At most one of these fits.
ways : (signatures : List Signature) -> (captured, before : Shape) -> RawCard -> List (Ty, Ty, Signature)
ways signatures captured before (MkRaw kind written) = [ (a, b, closure) | a <- as, b <- bs, closure <- closures ]
  where
    on : {ops : List Operand} -> All Raw ops -> (List Ty, List Signature)
    on                          []               = ([], [])
    on {ops = ALiteral :: _}    ((a ** _) :: xs) = mapFst (a ::) (on xs)
    on {ops = AVariable :: _}   (up :: xs)       = mapFst (toList (fromBottom up before) ++) (on xs)
    on {ops = ACaptured :: _}   (up :: xs)       = mapFst (toList (fromBottom up captured) ++) (on xs)
    on {ops = ASubprogram :: _} (n :: xs)        = mapSnd (toList (at n signatures) ++) (on xs)
    on {ops = _ :: _}           (_ :: xs)        = on xs

    as, bs : List Ty
    as = fst (on written) ++ (case before of { Reference a :: _ => [Reference a, a]; a :: _ => [a]; [] => [] }) ++ [Number]
    bs = case before of { _ :: b :: _ => [b]; _ => [Number] }

    closures : List Signature
    closures = snd (on written) ++ (case before of { Closure xs ys :: _ => [MkSignature [] xs ys]; _ => [] }) ++ [Itself]

------------------------------------------------------------------------------------ what is on the stack at each place

||| What is there after a card, if that fits on `before`. This doesn't look where it goes.
afterwards : (signatures : List Signature) -> (mine : Signature) -> (before : Shape) -> RawCard -> Maybe Shape
afterwards signatures (MkSignature captured mxs mys) before raw@(MkRaw kind written) = choiceMap way (ways signatures captured before raw)
  where
    way : (Ty, Ty, Signature) -> Maybe Shape
    way (a, b, other@(MkSignature cs xs ys)) = do
        (rest ** _) <- beneath (takes about kind) before
        _           <- each {p = const ()} (fits rest) written
        Just (leaves about kind ++ rest)
      where
        about : Things Ty
        about = things a b cs xs ys mxs mys

        fits : (rest : Shape) -> (o : Operand) -> Raw o -> Maybe ()
        fits _    ALiteral    x        = guard (isJust (literal a x))
        fits rest AVariable   up       = guard (isJust (same (fromBottom up rest) (Just a)))
        fits _    ACaptured   up       = guard (isJust (same (fromBottom up captured) (Just a)))
        fits _    ASubprogram n        = guard (n > 0 && isJust (same (at n signatures) (Just other)))
        fits _    ASignature  _        = Nothing
        fits _    _           _        = Just ()

||| Where a card may go, other than to the next one
goes : {ops : List Operand} -> All Raw ops -> List Nat
goes                     []        = []
goes {ops = APlace :: _} (n :: xs) = n :: goes xs
goes {ops = _ :: _}      (_ :: xs) = goes xs

||| These cards are about the subprogram that they are in, so the program itself can't have them.
onlyInside : Kind -> Bool
onlyInside LoadSelf = True
onlyInside Return   = True
onlyInside _        = False

||| Goes through the cards of a subprogram once, from above. Somebody has to have got to each of them by then, from the one before it or
||| from further up, and whoever gets to a place has to bring the same there. Only the program itself may get to its end, and a
||| subprogram has to return before that. If all of that isn't so, this says at which card.
shapes : (signatures : List Signature) -> (itself : Bool) -> RawBody -> Either Nat (List Shape)
shapes signatures itself (MkRawBody mine@(MkSignature _ xs ys) cards) = do
    when (not itself && null cards) (Left 0)
    known <- through 0 (singleton 0 xs) cards
    Right (map (\n => fromMaybe ys (lookup n known)) [0 .. length cards])      -- it may be that nobody gets to the end
  where
    end : Nat
    end = length cards

    bring : (from : Nat) -> Shape -> SortedMap Nat Shape -> (to : Nat) -> Either Nat (SortedMap Nat Shape)
    bring from shape known to = if to > end || (to == end && not itself) then Left from else case lookup to known of
      Nothing => Right (insert to shape known)
      Just is => if isJust (same is shape) then Right known else Left from

    through : (n : Nat) -> SortedMap Nat Shape -> List RawCard -> Either Nat (SortedMap Nat Shape)
    through _ known []              = Right known
    through n known (card :: cards) = do
      when (itself && onlyInside card.kind) (Left n)
      before <- maybeToEither n (lookup n known)
      after  <- maybeToEither n (afterwards signatures mine before card)
      known  <- foldlM (bring n after) known ((if goesOn card.kind then [S n] else []) ++ goes card.written)
      through (S n) known cards

---------------------------------------------------------------------------------------------------------- the program

||| The card with its type
fitted : (signatures : List Signature) -> (mine : Signature) -> (places : List Shape) -> (before, next : Shape) -> RawCard ->
         Maybe (Card signatures mine places before next)
fitted signatures (MkSignature captured mxs mys) places before next raw@(MkRaw kind written) =
    choiceMap way (ways signatures captured before raw)
  where
    way : (Ty, Ty, Signature) -> Maybe (Card signatures (MkSignature captured mxs mys) places before next)
    way (a, b, MkSignature cs xs ys) = do
        (rest ** found) <- beneath (takes (things a b cs xs ys mxs mys) kind) before
        written         <- each (fits rest (leaves (things a b cs xs ys mxs mys) kind ++ rest)) written
        goes            <- same (onward kind (leaves (things a b cs xs ys mxs mys) kind ++ rest) next) next
        Just (rewrite sym found in
              replace {p = Card signatures (MkSignature captured mxs mys) places (takes (things a b cs xs ys mxs mys) kind ++ rest)} goes
                      (Do kind written))
      where
        fits : (rest, after : Shape) -> (o : Operand) -> Raw o -> Maybe (Written signatures places captured a (MkSignature cs xs ys) rest after o)
        fits _    _     ALiteral    x        = literal a x
        fits rest _     AVariable   up       = MkDPair up <$> same (fromBottom up rest) (Just a)
        fits _    _     ACaptured   up       = MkDPair up <$> same (fromBottom up captured) (Just a)
        fits _    _     ANumber     n        = Just n
        fits _    after APlace      n        = MkDPair n <$> same (at n places) (Just after)
        fits _    _     ASubprogram n        = MkDPair n <$> same (at n signatures) (Just (MkSignature cs xs ys))
        fits _    _     ASignature  _        = Nothing
        fits _    _     AnException e        = Just e
        fits _    _     AText       text     = Just text

||| A subprogram, if all of its cards fit, or else the first one that doesn't
body : (signatures : List Signature) -> (itself : Bool) -> (raw : RawBody) -> Either Nat (Body signatures raw.signature)
body signatures itself raw@(MkRawBody (MkSignature cs xs ys) cards) = shapes signatures itself raw >>= \case
    []             => Left 0
    before :: more => do
      Refl <- maybeToEither 0 (same before xs)
      MkBody <$> code (xs :: more) 0 (xs :: more) cards
  where
    code : (places : List Shape) -> (n : Nat) -> (here : List Shape) -> List RawCard -> Either Nat (Code signatures (MkSignature cs xs ys) places here)
    code places n [end]                    []              = maybeToEither n ((\(_ ** found) => rewrite sym found in []) <$> beneath ys end)
    code places n (before :: next :: more) (card :: cards) =
      [| maybeToEither n (fitted signatures (MkSignature cs xs ys) places before next card) :: code places (S n) (next :: more) cards |]
    code _      n _                        _               = Left n

bodies : (signatures : List Signature) -> (which : Nat) -> (raw : List RawBody) ->
         Either (Nat, Nat) (All (Body signatures) (map RawBody.signature raw))
bodies _          _     []            = Right []
bodies signatures which (raw :: more) = [| mapFst (which,) (body signatures False raw) :: bodies signatures (S which) more |]

||| A program, or else in which subprogram there is a card that doesn't fit, and which one. Its own cards come first.
export
look : (own : List RawCard) -> (others : List RawBody) -> Either (Nat, Nat) Program
look own others = MkProgram (map signature others) <$> [| mapFst (0,) (body signatures True (MkRawBody Itself own)) :: bodies signatures 1 others |]
  where
    signatures : List Signature
    signatures = Itself :: map signature others
