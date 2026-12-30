||| Cards whose places have no numbers yet
|||
||| On a card that goes somewhere is the number of a card, and nobody knows that before all of the others are punched. So the translator in
||| Idris (Engine.Punch) first says it differently: "to the place after these cards", or "to where these begin". What is on the stack there
||| is in the type, as it is in Engine.Machine. Here the numbers are found, and that is where a translator can go wrong. This one can't: what
||| `program` returns is a `Program`, for whatever it is given. In C, where nothing of the kind is in a type, it takes a test.
|||
||| This is after "A type-correct, stack-safe, provably correct, expression compiler in Epigram" by James McKinna and Joel Wright (2006). It
||| has an if, and a place at the end of it. A loop goes back, and an `exit` goes further than to the end of what it is in, so places have names
||| here: a place is one of those that are around a card.
module Engine.Places

import Data.DPair
import Data.List
import Data.Nat
import public Engine.Machine

%default total

------------------------------------------------------------------------------------------------------------- variables

||| Something on the stack: what is on top, or something under that
public export
data Var : Shape -> Ty -> Type where
  Top   : {s : Shape} -> Var (a :: s) a
  Under : Var s a -> Var (b :: s) a

||| So far up from the bottom it is, however much there is on top.
public export
position : Var s a -> Nat
position (Top {s}) = length s
position (Under v) = position v

0 sameNumber : (n : Nat) -> (n == n) = True
sameNumber Z     = Refl
sameNumber (S n) = sameNumber n

0 lessIsAnother : LT m n -> (m == n) = False
lessIsAnother {m = Z}   (LTESucc _)    = Refl
lessIsAnother {m = S _} (LTESucc less) = lessIsAnother less

0 inside : (v : Var s a) -> LT (position v) (length s)
inside Top       = reflexive
inside (Under v) = lteSuccRight (inside v)

0 isThere : (v : Var s a) -> fromBottom (position v) s = Just a
isThere (Top {s})         = rewrite sameNumber (length s) in Refl
isThere (Under {s} v)     = rewrite lessIsAnother (inside v) in isThere v

||| As it is written on a card
public export
written : Var s a -> (up : Nat ** fromBottom up s = Just a)
written v = (position v ** irrelevantEq (isThere v))

----------------------------------------------------------------------------------------------------------------- places

||| One of the places around here, with what is on the stack there
public export
data Goal : (goals : List Shape) -> Shape -> Type where
  Nearest : Goal (s :: goals) s
  Further : Goal goals s -> Goal (t :: goals) s

||| What the card after them finds there, if somebody gets to it
public export
reached : Bool -> Shape -> Maybe Shape
reached True  s = Just s
reached False _ = Nothing

||| Cards from one stack to another. If it is `Nothing`, nobody gets to the card after them, and that can be any. `goals` are the places
||| outside that they can go to.
public export
data Punched : (goals : List Shape) -> (from : Shape) -> (to : Maybe Shape) -> Type where
  None   : Punched goals s (Just s)
  One    : {s, t : Shape} -> ({0 places : List Shape} -> Card [Itself] Itself places s t) -> Punched goals s (Just t)
  ||| These are cards for variables. A new one has something on the stack, and may not be read before it has a value.
  Load   : {s : Shape} -> {a : Ty} -> Var s a -> Punched goals s (Just (a :: s))
  Store  : {s : Shape} -> {a : Ty} -> Var s a -> Punched goals (a :: s) (Just s)
  New    : {s : Shape} -> {a : Ty} -> Literal a -> Punched goals s (Just (a :: s))
  Stop   : {s : Shape} -> Exception -> Punched goals s Nothing
  Go     : {s : Shape} -> Goal goals s -> Punched goals s Nothing
  ||| Goes there if it is this truth
  GoIf   : {s : Shape} -> (this : Bool) -> Goal goals s -> Punched goals (Truth :: s) (Just s)
  ||| Goes there if the number on top is greater than the one under it, or if it is less. `later`: nobody goes there the first time.
  GoPast : {s : Shape} -> (greater, later : Bool) -> Goal goals (Number :: Number :: s) ->
           Punched goals (Number :: Number :: s) (Just (Number :: Number :: s))
  ||| No card. Whoever gets here has been there, or gets there: such as to the end of a loop that is done once at least.
  Sooner : Goal goals s -> Punched goals s (Just s)
  Then   : Punched goals s (Just t) -> Punched goals t to -> Punched goals s to
  ||| Among these somebody goes to the place after them.
  Ahead  : {t : Shape} -> {on : Bool} -> Punched (t :: goals) s (reached on t) -> Punched goals s (Just t)
  ||| And here to where they begin
  Behind : {s : Shape} -> Punched (s :: goals) s to -> Punched goals s to

----------------------------------------------------------------------------------------------- what the translator needs

||| Cards from s to t, or cards after which nobody gets any further
public export
data To : (goals : List Shape) -> (s, t : Shape) -> Type where
  MkTo : (on : Bool) -> Punched goals s (reached on t) -> To goals s t

public export
onward : Punched goals s (Just t) -> To goals s t
onward = MkTo True

public export
over : Punched goals s Nothing -> To goals s t
over = MkTo False

||| What comes after them. If nobody gets there, it is left out, as the machine doesn't take a card like that.
public export
(>>) : To goals s t -> Lazy (To goals t u) -> To goals s u
MkTo False cards >> _    = MkTo False cards
MkTo True  cards >> more = both (force more)
  where
    both : To goals t u -> To goals s u
    both (MkTo on others) = MkTo on (Then cards others)

||| The same goal when one of those around here is gone, unless it is this one
unless : (before : List Shape) -> Goal (before ++ t :: goals) s -> Maybe (Goal (before ++ goals) s)
unless []        Nearest     = Nothing
unless []        (Further g) = Just g
unless (_ :: _)  Nearest     = Just Nearest
unless (_ :: bs) (Further g) = Further <$> unless bs g

||| The same cards when one of the places is gone, unless one of them goes there
without : (before : List Shape) -> Punched (before ++ t :: goals) s to -> Maybe (Punched (before ++ goals) s to)
without before None               = Just None
without before (One card)         = Just (One card)
without before (Load v)           = Just (Load v)
without before (Store v)          = Just (Store v)
without before (New x)            = Just (New x)
without before (Stop e)           = Just (Stop e)
without before (Sooner goal)      = Sooner <$> unless before goal
without before (Go goal)          = Go <$> unless before goal
without before (GoIf this goal)   = GoIf this <$> unless before goal
without before (GoPast g l goal)  = GoPast g l <$> unless before goal
without before (Then cards more)  = [| Then (without before cards) (without before more) |]
without before (Ahead {t} cards)  = Ahead <$> without (t :: before) cards
without before (Behind {s} cards) = Behind <$> without (s :: before) cards

||| Cards that can go to the place after them. If none of them does, only who comes from the last one gets there.
public export
ahead : {t : Shape} -> To (t :: goals) s t -> To goals s t
ahead (MkTo on cards) = maybe (MkTo True (Ahead cards)) (MkTo on) (without [] cards)

||| Cards that can go to the first of them
public export
behind : {s : Shape} -> To (s :: goals) s t -> To goals s t
behind (MkTo on cards) = MkTo on (Behind cards)

------------------------------------------------------------------------------- whether every variable has a value in time

||| The variables that may have no value yet, by their position. Nothing: nobody gets there.
Empty : Type
Empty = Maybe (List Nat)

||| Two ways come together: what may have no value on one of them may have none then.
together : Empty -> Empty -> Empty
together Nothing    others        = others
together (Just one) Nothing       = Just one
together (Just one) (Just others) = Just (union one others)

||| What it is like at each goal, with the nearest first. For those after the last one nobody gets there.
Gone : Type
Gone = List Empty

there : Goal goals s -> List Nat -> Gone
there Nearest     empty = [Just empty]
there (Further g) empty = Nothing :: there g empty

both : Gone -> Gone -> Gone
both []        others        = others
both one       []            = one
both (a :: as) (b :: others) = together a b :: both as others

||| Goes along all the ways there are, once. In a loop that is enough, as a variable that has a value keeps it. This says what it is like after
||| the cards and at the goals, or which variable somebody may read before it has a value.
empties : Punched goals s to -> List Nat -> Either Nat (Empty, Gone)
empties None               empty = Right (Just empty, [])
empties (One {t} _)        empty = Right (Just (filter (< length t) empty), [])
empties (Load v)           empty = if elem (position v) empty then Left (position v) else Right (Just empty, [])
empties (Store v)          empty = Right (Just (filter (/= position v) empty), [])
empties (New {s} _)        empty = Right (Just (length s :: empty), [])
empties (Stop _)           empty = Right (Nothing, [])
empties (Go goal)          empty = Right (Nothing, there goal empty)
empties (GoIf _ goal)      empty = Right (Just empty, there goal empty)
empties (GoPast _ l goal)  empty = Right (Just empty, if l then [] else there goal empty)
empties (Sooner goal)      empty = Right (Just empty, there goal empty)
empties (Then cards more)  empty = empties cards empty >>= \case
  (Nothing, gone)    => Right (Nothing, gone)
  (Just empty, gone) => mapSnd (both gone) <$> empties more empty
empties (Ahead cards)      empty = (\(after, gone) => (together after (join (head' gone)), drop 1 gone)) <$> empties cards empty
empties (Behind cards)     empty = mapSnd (drop 1) <$> empties cards empty

||| A variable that somebody may read before it has a value: so far up it is from the bottom of the stack.
export
tooSoon : To [] s t -> Maybe Nat
tooSoon (MkTo _ cards) = either Just (const Nothing) (empties cards [])

------------------------------------------------------------------------------------------------------------ the numbers

||| What is on the stack before each of them
shapes : Punched goals s to -> List Shape
shapes None                = []
shapes (One {s} _)         = [s]
shapes (Load {s} _)        = [s]
shapes (Store {s} {a} _)   = [a :: s]
shapes (New {s} _)         = [s]
shapes (Stop {s} _)        = [s]
shapes (Go {s} _)          = [s]
shapes (GoIf {s} _ _)      = [Truth :: s]
shapes (GoPast {s} _ _ _)  = [Number :: Number :: s]
shapes (Sooner _)          = []
shapes (Then cards others) = shapes cards ++ shapes others
shapes (Ahead cards)       = shapes cards
shapes (Behind cards)      = shapes cards

||| What comes next can be there after these cards.
Meets : (to : Maybe Shape) -> (next : Shape) -> Type
Meets (Just t) next = t = next
Meets Nothing  _    = ()

||| At the first card there is what they begin with, also if there is no card and it is the next one.
0 begins : (cards : Punched goals s to) -> Meets to next -> Exists (\more => shapes cards ++ (next :: later) = s :: more)
begins None                same = rewrite same in Evidence _ Refl
begins (One _)             _    = Evidence _ Refl
begins (Load _)            _    = Evidence _ Refl
begins (Store _)           _    = Evidence _ Refl
begins (New _)             _    = Evidence _ Refl
begins (Stop _)            _    = Evidence _ Refl
begins (Sooner _)          same = rewrite same in Evidence _ Refl
begins (Go _)              _    = Evidence _ Refl
begins (GoIf _ _)          _    = Evidence _ Refl
begins (GoPast _ _ _)      _    = Evidence _ Refl
begins (Then cards others) meets =
  let Evidence more there = begins {later} others meets
      Evidence all  here  = begins {later = more} cards Refl
  in Evidence all (trans (sym (appendAssociative (shapes cards) (shapes others) (next :: later))) (trans (cong (shapes cards ++) there) here))
begins (Ahead {on = True}  cards) meets = begins cards meets
begins (Ahead {on = False} cards) _     = begins cards ()
begins (Behind cards)             meets = begins cards meets

||| The place of whatever comes after so many cards
0 passed : (n : Nat) -> (xs, ys : List a) -> drop n xs = ys ++ zs -> drop (n + length ys) xs = zs
passed Z     xs        []        there = there
passed Z     []        (_ :: _)  there = absurd there
passed Z     (_ :: xs) (_ :: ys) there = passed Z xs ys (snd (consInjective there))
passed (S n) []        []        there = there
passed (S n) []        (_ :: _)  there = absurd there
passed (S n) (_ :: xs) ys        there = passed n xs ys there

||| What is there is the first of those from there on.
0 isAt : {0 rest : List a} -> (n : Nat) -> (xs : List a) -> drop n xs = x :: rest -> at n xs = Just x
isAt Z     []        there = absurd there
isAt Z     (_ :: _)  there = cong Just (fst (consInjective there))
isAt (S n) []        there = absurd there
isAt (S n) (_ :: xs) there = isAt n xs there

||| A place with its number
At : (places : List Shape) -> Shape -> Type
At places s = (n : Nat ** at n places = Just s)

find : All (At places) goals -> Goal goals s -> At places s
find (place :: _)  Nearest        = place
find (_ :: places) (Further goal) = find places goal

||| The cards with their numbers, before those that come after them. They begin at the n-th place of all.
assemble : {0 next : Shape} -> {0 places, later : List Shape} -> (cards : Punched goals s to) -> (0 meets : Meets to next) ->
           (n : Nat) -> (0 here : drop n places = shapes cards ++ (next :: later)) -> All (At places) goals ->
           Code [Itself] Itself places (next :: later) -> Code [Itself] Itself places (shapes cards ++ (next :: later))
assemble None                  _    n here around after = after
assemble (One card)            same n here around after = (rewrite sym same in card) :: after
assemble (Load v)              same n here around after = (rewrite sym same in Do LoadValue [written v]) :: after
assemble (Store v)             same n here around after = (rewrite sym same in Do StoreValue [written v]) :: after
assemble (New x)               same n here around after = (rewrite sym same in Do LoadLiteral [x]) :: after
assemble (Stop e)              _    n here around after = Do Raise [e] :: after
assemble (Sooner _)            _    n here around after = after
assemble (Go goal)             _    n here around after = Do Branch [find around goal] :: after
assemble (GoIf True goal)      same n here around after = (rewrite sym same in Do BranchIfTrue [find around goal]) :: after
assemble (GoIf False goal)     same n here around after = (rewrite sym same in Do BranchIfFalse [find around goal]) :: after
assemble (GoPast True _ goal)  same n here around after = (rewrite sym same in Do BranchGreaterThan [find around goal]) :: after
assemble (GoPast False _ goal) same n here around after = (rewrite sym same in Do BranchLessThan [find around goal]) :: after
assemble (Then cards others)   meets n here around after =
  let 0 nested  = appendAssociative (shapes cards) (shapes others) (next :: later)
      0 here    = trans here (sym nested)
      0 second  = begins {later} {next} others meets
      after     = assemble others meets (n + length (shapes cards)) (passed n places (shapes cards) here) around after
  in rewrite sym nested in
     rewrite snd second in
     assemble cards Refl n (trans here (cong (shapes cards ++) (snd second))) around
       (replace {p = Code [Itself] Itself places} (snd second) after)
assemble (Ahead {t} {on} cards) same n here around after =
  assemble cards (also on) n here ((n + length (shapes cards) ** irrelevantEq there) :: around) after
  where
    0 there : at (n + length (shapes cards)) places = Just t
    there = trans (isAt _ places (passed n places (shapes cards) here)) (cong Just (sym same))

    0 also : (on : Bool) -> Meets (reached on t) next
    also True  = same
    also False = ()
assemble (Behind cards)        meets n here around after =
  let 0 start   = begins {later} cards meets
      place     = (n ** irrelevantEq (isAt n places (trans here (snd start))))
  in assemble cards meets n here (place :: around) after

0 andTheRest : xs = x :: more -> xs = x :: drop 1 xs
andTheRest Refl = Refl

||| All that somebody has punched is a program, if it begins with an empty stack. Every place has its number then, and every card finds what
||| it takes: that is what the type of a `Program` says.
export
program : {t : Shape} -> To [] [] t -> Program
program (MkTo on cards) =
    MkProgram [] [MkBody {more = drop 1 (shapes cards ++ [t])} (rewrite sym begun in assemble cards (meets on) 0 Refl [] [])]
  where
    0 meets : (on : Bool) -> Meets (reached on t) t
    meets True  = Refl
    meets False = ()

    0 begun : shapes cards ++ [t] = the Shape [] :: drop 1 (shapes cards ++ [t])
    begun = let Evidence _ there = begins {later = the (List Shape) []} {next = t} cards (meets on) in andTheRest there
