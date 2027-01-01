||| Ada's machine, once more
|||
||| The one that the games use is in C: Ada/engine. This one has types. A card has in its type what is on the stack before it and after
||| it, so there are no programs that take something from an empty stack, add a number to a truth, or go to a place where something
||| else is on the stack. A closure has in its type what it takes and leaves, so nobody can call it with anything else, and a reference
||| has a proof that there is something at its other end. And all of it is total, so every program ends. Both machines go by the list in
||| Engine.Cards, and both have to do the same with the same program: `make -C Idris engine` sees to that.
module Engine.Machine

import Control.Function
import Data.DPair
import public Data.List
import public Data.List.Quantifiers
import Data.Maybe
import Data.String
import public Engine.Cards

%default total

------------------------------------------------------------------------------------------------ things, and where they are

||| What there is on the stack, with the top first
public export
Shape : Type
Shape = List Ty

||| A subprogram: what a closure of it captures, what it takes, and what it leaves, each with the top first
public export
data Signature = MkSignature Shape Shape Shape

public export
at : Nat -> List a -> Maybe a
at _     []           = Nothing
at Z     (x :: _)     = Just x
at (S n) (_ :: later) = at n later

||| What is so far up from the bottom
public export
fromBottom : Nat -> Shape -> Maybe Ty
fromBottom _  []       = Nothing
fromBottom up (a :: s) = if up == length s then Just a else fromBottom up s

||| Something out of a list for which there is something of each
public export
get : (n : Nat) -> (0 there : at n xs = Just x) -> All p xs -> p x
get _     there []         = void (absurd there)
get Z     there (px :: _)  = rewrite sym (injective there) in px
get (S n) there (_ :: pxs) = get n there pxs

public export
set : (n : Nat) -> (0 there : at n xs = Just x) -> p x -> All p xs -> All p xs
set _     _     _   []          = []
set Z     there new (_ :: pxs)  = (rewrite injective there in new) :: pxs
set (S n) there new (px :: pxs) = px :: set n there new pxs

||| The same for what is so far up from the bottom
public export
load : {s : Shape} -> (up : Nat) -> (0 there : fromBottom up s = Just a) -> All p s -> p a
load {s = []}     up there []        = void (absurd there)
load {s = b :: s} up there (x :: xs) with (up == length s)
  _ | True  = rewrite sym (injective there) in x
  _ | False = load up there xs

public export
store : {s : Shape} -> (up : Nat) -> (0 there : fromBottom up s = Just a) -> p a -> All p s -> All p s
store {s = []}     up there new []        = []
store {s = b :: s} up there new (x :: xs) with (up == length s)
  _ | True  = (rewrite injective there in new) :: xs
  _ | False = x :: store up there new xs

||| So many from the top, and the rest
public export
split : {upper : Shape} -> All p (upper ++ s) -> (All p upper, All p s)
split {upper = []}     xs        = ([], xs)
split {upper = _ :: _} (x :: xs) = let (these, others) = split xs in (x :: these, others)

public export
onto : All p upper -> All p s -> All p (upper ++ s)
onto []        ys = ys
onto (x :: xs) ys = x :: onto xs ys

------------------------------------------------------------------------------------------------------------- values

mutual
  ||| What is on the stack for a type. `heap` is what there is in the heap by now, and a reference is the number of something there.
  public export
  Value : (signatures : List Signature) -> (heap : Shape) -> Ty -> Type
  Value _          _    Number          = Integer
  Value _          _    Truth           = Bool
  Value _          heap (Reference a)   = Subset Nat (\n => at n heap = Just a)
  Value signatures heap (Closure xs ys) = Made signatures heap xs ys

  ||| A closure as ML has it: which subprogram it is of, and the values that it has been made with. They have been copied into it, so
  ||| it needs nothing any more from whoever made it.
  public export
  data Made : (signatures : List Signature) -> (heap, xs, ys : Shape) -> Type where
    MkMade : {cs : Shape} -> (n : Nat) -> (0 there : at n signatures = Just (MkSignature cs xs ys)) ->
             All (Value signatures heap) cs -> Made signatures heap xs ys

public export
Stack : (signatures : List Signature) -> (heap : Shape) -> Shape -> Type
Stack signatures heap = All (Value signatures heap)

||| What there was in the heap is still there when there is more.
public export
still : (n : Nat) -> (xs : List a) -> at n xs = Just x -> at n (xs ++ ys) = Just x
still _     []        there = absurd there
still Z     (_ :: _)  there = there
still (S n) (_ :: xs) there = still n xs there

public export
last : (xs : List a) -> at (length xs) (xs ++ [x]) = Just x
last []        = Refl
last (_ :: xs) = last xs

mutual
  ||| Something new in the heap comes last, so all references keep their numbers. Only the proofs are new.
  public export
  grown : {a : Ty} -> {heap : Shape} -> Value signatures heap a -> Value signatures (heap ++ [b]) a
  grown {a = Number}      n                         = n
  grown {a = Truth}       t                         = t
  grown {a = Reference _} (Element n there)         = Element n (still n heap there)
  grown {a = Closure _ _} (MkMade n there captured) = MkMade n there (allGrown captured)

  public export
  allGrown : {s, heap : Shape} -> Stack signatures heap s -> Stack signatures (heap ++ [b]) s
  allGrown {s = []}     []        = []
  allGrown {s = _ :: _} (x :: xs) = grown x :: allGrown xs

------------------------------------------------------------------------------------------------------- cards that fit

||| A literal can only be there for its own type.
public export
data Literal : Ty -> Type where
  N : Integer -> Literal Number
  T : Bool -> Literal Truth

||| What is written on a card. `a` is what the card is about, `under` is what is on the stack under the things that it takes, `after`
||| is what there is when it has been done, and `places` has for every place among these cards what is on the stack there. So a variable
||| is something on the stack, and a place to go to is one with the same on the stack. `captured` is what the subprogram that the card
||| is in has been made with, and `other` is the one that it is to make a closure of.
public export
Written : (signatures : List Signature) -> (places : List Shape) -> (captured : Shape) ->
          (a : Ty) -> (other : Signature) -> (under, after : Shape) -> Operand -> Type
Written signatures places captured a other under after = \case
  ALiteral    => Literal a
  AVariable   => (up : Nat ** fromBottom up under = Just a)
  ACaptured   => (up : Nat ** fromBottom up captured = Just a)
  ANumber     => Integer
  APlace      => (n : Nat ** at n places = Just after)
  ASubprogram => (n : Nat ** at n signatures = Just other)
  ASignature  => Void                                -- it is on top of a subprogram, and not among its cards
  AnException => Exception
  AText       => String

||| What the next card finds on the stack. If it never comes after this one, that can be anything.
public export
onward : Kind -> (after, any : Shape) -> Shape
onward kind after any = if goesOn kind then after else any

||| Something that a card can have, and most don't: what a and b are in the list of the cards, what the closure is like that it is
||| about, and what is on the stack after a card that the next one never follows. If nobody can tell what it is, then nobody cares, and
||| Idris takes one of these.
public export
data Some : type -> Type where
  Any : (x : type) -> Some x

%defaulthint public export
someType : Some Number
someType = Any Number

%defaulthint public export
someShape : Some (the Shape [])
someShape = Any []

||| What stands for what in the list of the cards: `other` is the closure that a card is about, and `mine` the one that it is in.
public export
things : (a, b : Ty) -> (cs, xs, ys, mineTakes, mineLeaves : Shape) -> Things Ty
things a b cs xs ys mineTakes mineLeaves =
  MkThings Number Truth a b (Reference a) (Closure xs ys) cs xs ys (Closure mineTakes mineLeaves) mineLeaves

||| A card where it fits, with what is on the stack before it, and what the next card finds there. `mine` is the subprogram that it is in.
public export
data Card : (signatures : List Signature) -> (mine : Signature) -> (places : List Shape) -> (before, next : Shape) -> Type where
  Do : {mineCaptures, mineTakes, mineLeaves : Shape} ->
       (kind : Kind) -> {a, b : Ty} -> {cs, xs, ys, under : Shape} -> {0 next : Shape} ->
       {auto 0 _ : Some a} -> {auto 0 _ : Some b} -> {auto 0 _ : Some cs} -> {auto 0 _ : Some xs} -> {auto 0 _ : Some ys} ->
       {auto 0 _ : Some next} ->
       All (Written signatures places mineCaptures a (MkSignature cs xs ys) under
                    (leaves (things a b cs xs ys mineTakes mineLeaves) kind ++ under)) (operands kind) ->
       Card signatures (MkSignature mineCaptures mineTakes mineLeaves) places
            (takes (things a b cs xs ys mineTakes mineLeaves) kind ++ under)
            (onward kind (leaves (things a b cs xs ys mineTakes mineLeaves) kind ++ under) next)

||| The cards of a subprogram from some place on. `here` is what is on the stack at that place, and at the ones after it. The last one is
||| the end, and whoever gets there goes back to who has called, with what has to be left on top. Engine.Look is stricter: there only the
||| program itself may get to its end, and it can't return or call itself. So whoever goes back does that by a card that can be shown.
public export
data Code : (signatures : List Signature) -> (mine : Signature) -> (places, here : List Shape) -> Type where
  Nil  : {ys, under : Shape} -> {auto 0 _ : Some under} -> Code signatures (MkSignature cs xs ys) places [ys ++ under]
  (::) : Card signatures mine places s next -> Code signatures mine places (next :: later) -> Code signatures mine places (s :: next :: later)

||| All the cards of a subprogram. It begins with what it takes on the stack, and nothing else.
public export
data Body : (signatures : List Signature) -> (mine : Signature) -> Type where
  MkBody : {cs, xs, ys : Shape} -> {more : List Shape} ->
           Code signatures (MkSignature cs xs ys) (xs :: more) (xs :: more) -> Body signatures (MkSignature cs xs ys)

||| The program itself is the first of its subprograms. It captures nothing, takes nothing, and has to leave nothing.
public export
Itself : Signature
Itself = MkSignature [] [] []

public export
record Program where
  constructor MkProgram
  others : List Signature
  bodies : All (Body (Itself :: others)) (Itself :: others)

------------------------------------------------------------------------------------------------------------- the game

||| What the machine asks of it. A tap on the left of the whale is 0, and on the right it is 1. Of the ticks there are 60 in a second.
||| The last two are for games of one's own: a question by its number, and something that the game is to do by its number, and with what.
public export
record Game (m : Type -> Type) where
  constructor MkGame
  put                   : String -> m ()
  tap, wait             : Integer -> m (Maybe Exception)
  across, height, coins : m Integer
  answer                : Integer -> m (Either Exception Integer)
  tell                  : Integer -> Integer -> m (Maybe Exception)

------------------------------------------------------------------------------------------------------- what a card does

||| Where it goes on, and with what
public export
data Outcome : (signatures : List Signature) -> (heap, mineLeaves : Shape) -> (places : List Shape) -> (next : Shape) -> Type where
  ||| With the next card
  Next   : {next : Shape} -> Stack signatures heap next -> Outcome signatures heap zs places next
  ||| Somewhere else
  Go     : {s : Shape} -> (n : Nat) -> (0 there : at n places = Just s) -> Stack signatures heap s -> Outcome signatures heap zs places next
  ||| With the next card, when there is something new in the heap, and a reference to it on the stack
  New    : {a : Ty} -> {s : Shape} -> Value signatures heap a -> Stack signatures heap s -> Outcome signatures heap zs places (Reference a :: s)
  ||| With the next card, when something in the heap is something else now
  Change : {next : Shape} -> Stack signatures heap heap -> Stack signatures heap next -> Outcome signatures heap zs places next
  ||| In a subprogram, and with the next card once it comes back
  Call   : {xs, ys, s : Shape} -> Made signatures heap xs ys -> Stack signatures heap xs -> Stack signatures heap s ->
           Outcome signatures heap zs places (ys ++ s)
  ||| Back, where the call was
  Back   : Stack signatures heap zs -> Outcome signatures heap zs places next
  Raised : Exception -> Outcome signatures heap zs places next

||| Everything is counted with 64 bits.
public export
fits : Integer -> Bool
fits n = -9223372036854775808 <= n && n <= 9223372036854775807

||| Leaves a number on the stack. If it doesn't fit, or if there is none, that raises Constraint_Error.
public export
number : {s : Shape} -> Maybe Integer -> Stack signatures heap s -> Outcome signatures heap zs places (Number :: s)
number (Just n) s = if fits n then Next (n :: s) else Raised ConstraintError
number Nothing  _ = Raised ConstraintError

||| How often y goes into x. Ada leaves out what is behind the point, so for -7 / 2 this is -3.
public export
quotient : (x, y : Integer) -> Maybe Integer
quotient x 0 = Nothing
quotient x y = let q = assert_total (abs x `div` abs y) in Just (if (x < 0) == (y < 0) then q else negate q)

||| What is left over then. It has the sign of x, and with `mod` that of y.
public export
remainder, modulus : (x, y : Integer) -> Maybe Integer
remainder x y = (\q => x - q * y) <$> quotient x y
modulus   x y = (\r => if r /= 0 && (r < 0) /= (y < 0) then r + y else r) <$> remainder x y

public export
within : (first, last, n : Integer) -> Bool
within first last n = first <= n && n <= last

public export
literal : Literal a -> Value signatures heap a
literal (N n) = n
literal (T t) = t

||| Asks the game for something, if that makes sense. The game can raise something, too.
public export
ask : Monad m => {s : Shape} -> Stack signatures heap s -> (sense : Bool) -> m (Maybe Exception) -> m (Outcome signatures heap zs places s)
ask s sense answer = if sense then maybe (Next s) Raised <$> answer else pure (Raised ConstraintError)

||| The one whose cards are being done: which it is, and what it has been made with
public export
data Self : (signatures : List Signature) -> (heap : Shape) -> (mine : Signature) -> Type where
  MkSelf : {cs, xs, ys : Shape} -> (n : Nat) -> (0 there : at n signatures = Just (MkSignature cs xs ys)) ->
           Stack signatures heap cs -> Self signatures heap (MkSignature cs xs ys)

public export
madeWith : Self signatures heap (MkSignature cs xs ys) -> Stack signatures heap cs
madeWith (MkSelf _ _ them) = them

public export
closure : Self signatures heap (MkSignature cs xs ys) -> Made signatures heap xs ys
closure (MkSelf n there them) = MkMade n there them

||| What a card does: from what is on the stack to what the next card finds there, or whoever comes next
public export
does : Monad m => {heap : Shape} -> Game m -> Self signatures heap (MkSignature mcs mxs mys) -> (cells : Stack signatures heap heap) ->
       Card signatures (MkSignature mcs mxs mys) places s next -> Stack signatures heap s -> m (Outcome signatures heap mys places next)
does game me cells (Do LoadLiteral [x])                  s             = pure (Next (literal x :: s))
does game me cells (Do LoadValue [(up ** there)])        s             = pure (Next (load up there s :: s))
does game me cells (Do StoreValue [(up ** there)])       (x :: s)      = pure (Next (store up there x s))
does game me cells (Do PopStack [])                      (_ :: s)      = pure (Next s)
does game me cells (Do Swap [])                          (x :: y :: s) = pure (Next (y :: x :: s))
does game me cells (Do AddInteger [])                    (y :: x :: s) = pure (number (Just (x + y)) s)
does game me cells (Do SubtractInteger [])               (y :: x :: s) = pure (number (Just (x - y)) s)
does game me cells (Do MultiplyInteger [])               (y :: x :: s) = pure (number (Just (x * y)) s)
does game me cells (Do DivideInteger [])                 (y :: x :: s) = pure (number (quotient x y) s)
does game me cells (Do RemInteger [])                    (y :: x :: s) = pure (number (remainder x y) s)
does game me cells (Do ModInteger [])                    (y :: x :: s) = pure (number (modulus x y) s)
does game me cells (Do NegateInteger [])                 (x :: s)      = pure (number (Just (negate x)) s)
does game me cells (Do AbsInteger [])                    (x :: s)      = pure (number (Just (abs x)) s)
does game me cells (Do EqualsInteger [])                 (y :: x :: s) = pure (Next ((x == y) :: s))
does game me cells (Do NotEqualsInteger [])              (y :: x :: s) = pure (Next ((x /= y) :: s))
does game me cells (Do LessThanInteger [])               (y :: x :: s) = pure (Next ((x < y) :: s))
does game me cells (Do GreaterThanInteger [])            (y :: x :: s) = pure (Next ((x > y) :: s))
does game me cells (Do LessThanOrEqualsInteger [])       (y :: x :: s) = pure (Next ((x <= y) :: s))
does game me cells (Do GreaterThanOrEqualsInteger [])    (y :: x :: s) = pure (Next ((x >= y) :: s))
does game me cells (Do And [])                           (y :: x :: s) = pure (Next ((x && y) :: s))
does game me cells (Do Or [])                            (y :: x :: s) = pure (Next ((x || y) :: s))
does game me cells (Do Xor [])                           (y :: x :: s) = pure (Next ((x /= y) :: s))
does game me cells (Do Not [])                           (x :: s)      = pure (Next (not x :: s))
does game me cells (Do CheckRange [first, last])         (x :: s)      = pure (if within first last x then Next (x :: s) else Raised ConstraintError)
does game me cells (Do InInteger [first, last])          (x :: s)      = pure (Next (within first last x :: s))
does game me cells (Do Branch [(n ** there)])            s             = pure (Go n there s)
does game me cells (Do BranchIfTrue [(n ** there)])      (x :: s)      = pure (if x then Go n there s else Next s)
does game me cells (Do BranchIfFalse [(n ** there)])     (x :: s)      = pure (if x then Next s else Go n there s)
does game me cells (Do Increment [])                     (x :: s)      = pure (number (Just (x + 1)) s)
does game me cells (Do Decrement [])                     (x :: s)      = pure (number (Just (x - 1)) s)
does game me cells (Do BranchGreaterThan [(n ** there)]) (y :: x :: s) = pure (if y > x then Go n there (y :: x :: s) else Next (y :: x :: s))
does game me cells (Do BranchLessThan [(n ** there)])    (y :: x :: s) = pure (if y < x then Go n there (y :: x :: s) else Next (y :: x :: s))
does game me cells (Do Raise [e])                        s             = pure (Raised e)
does game me cells (Do Subprogram [no])                  _             = void no
does game me cells (Do MakeClosure [(n ** there)])       s             = let (captured, s) = split s in pure (Next (MkMade n there captured :: s))
does game me cells (Do LoadCaptured [(up ** there)])     s             = pure (Next (load up there (madeWith me) :: s))
does game me cells (Do LoadSelf [])                      s             = pure (Next (closure me :: s))
does game me cells (Do CallClosure [])                   (f :: s)      = let (these, s) = split s in pure (Call f these s)
does game me cells (Do Return [])                        s             = pure (Back (fst (split s)))
does game me cells (Do AllocateReference [])             (x :: s)      = pure (New x s)
does game me cells (Do LoadIndirectValue [])             (Element n there :: s) = pure (Next (get n there cells :: s))
does game me cells (Do StoreIndirectValue [])            (Element n there :: x :: s) = pure (Change (set n there x cells) s)
does game me cells (Do PutInteger [])                    (x :: s)      = Next s <$ game.put (if x < 0 then show x else " " ++ show x)
does game me cells (Do PutText [text])                   s             = Next s <$ game.put text
does game me cells (Do NewLine [])                       s             = Next s <$ game.put "\n"
does game me cells (Do Tap [])                           (x :: s)      = ask s (within 0 1 x) (game.tap x)
does game me cells (Do Wait [])                          (x :: s)      = ask s (x >= 0) (game.wait x)
does game me cells (Do Across [])                        s             = (\n => Next (n :: s)) <$> game.across
does game me cells (Do Height [])                        s             = (\n => Next (n :: s)) <$> game.height
does game me cells (Do Coins [])                         s             = (\n => Next (n :: s)) <$> game.coins
does game me cells (Do Ask [which])                      s             = either Raised (\n => Next (n :: s)) <$> game.answer which
does game me cells (Do Tell [which])                     (x :: s)      = ask s True (game.tell which x)

---------------------------------------------------------------------------------------------------------- how it runs

||| The cards from a place on
public export
from : (n : Nat) -> (0 there : at n here = Just s) -> Code signatures mine places here ->
       Exists (\later => Code signatures mine places (s :: later))
from Z     there []             = Evidence _ (rewrite sym (injective there) in [])
from Z     there (card :: code) = Evidence _ (rewrite sym (injective there) in card :: code)
from (S n) there (_ :: code)    = from n there code
from (S n) there []             = void (absurd there)

||| Those who have called, and where each of them goes on: with which of its cards, and with what on the stack under what it gets back.
||| `owes` is what the one that is being done has to leave.
public export
data Frames : (signatures : List Signature) -> (heap, owes : Shape) -> Type where
  Nobody : Frames signatures heap []
  Caller : {cs, xs, ys, zs, s : Shape} -> {0 places, later : List Shape} -> (n : Nat) ->
           (code : Code signatures (MkSignature cs xs ys) places places) ->
           (onwards : Code signatures (MkSignature cs xs ys) places ((zs ++ s) :: later)) ->
           Self signatures heap (MkSignature cs xs ys) -> Stack signatures heap s -> Frames signatures heap ys -> Frames signatures heap zs

public export
selfGrown : {heap : Shape} -> Self signatures heap mine -> Self signatures (heap ++ [b]) mine
selfGrown (MkSelf n there captured) = MkSelf n there (allGrown captured)

public export
framesGrown : {heap : Shape} -> Frames signatures heap owes -> Frames signatures (heap ++ [b]) owes
framesGrown Nobody                                 = Nobody
framesGrown (Caller n code onwards self s callers) = Caller n code onwards (selfGrown self) (allGrown s) (framesGrown callers)

||| A thing in words, with whatever is in it: a closure is the number of its subprogram, and has in brackets what it has been made with,
||| and a reference has a ^ before what is at its other end. That can lead round in a circle, so what is too deep in there is left out.
public export
inWords : (deep : Nat) -> {heap : Shape} -> (cells : Stack signatures heap heap) -> {a : Ty} -> Value signatures heap a -> String

||| The same for all of a stack, from the bottom up
public export
allInWords : (deep : Nat) -> {heap : Shape} -> (cells : Stack signatures heap heap) -> {s : Shape} -> Stack signatures heap s -> List String

inWords Z        _     _                                       = ".."
inWords (S _)    _     {a = Number}      n                     = show n
inWords (S _)    _     {a = Truth}       t                     = if t then "TRUE" else "FALSE"
inWords (S deep) cells {a = Reference _} (Element n there)     = "^" ++ inWords deep cells (get n there cells)
inWords (S deep) cells {a = Closure _ _} (MkMade n _ captured) = show n ++ case allInWords deep cells captured of
  []   => ""
  them => "[" ++ unwords them ++ "]"

allInWords deep cells {s = []}     []        = []
allInWords deep cells {s = _ :: _} (x :: xs) = allInWords deep cells xs ++ [inWords deep cells x]

||| How a program has ended, and by which card of which subprogram if there was an exception
public export
data Ended = Done | Uncaught Exception Nat Nat | OutOfSteam

||| So much a program may use. A card takes one of the steam. In the heap is what has been captured and what there is a reference to, and
||| nobody clears up there. Of the calls so many can be under way at the same time. Whoever wants more of these gets a Storage_Error.
public export
record Limits where
  constructor MkLimits
  steam, heap, calls : Nat

||| So much room in the heap a card needs: a closure has what it captures there, and which subprogram it is of.
public export
needs : Card signatures mine places s next -> Nat
needs (Do MakeClosure {cs = _ :: cs} _) = 2 + length cs
needs (Do AllocateReference _)          = 1
needs _                                 = 0

||| What is left of the room, if that is enough
public export
spend : (n, room : Nat) -> Maybe Nat
spend Z     room     = Just room
spend (S n) (S room) = spend n room
spend (S _) Z        = Nothing

parameters {auto monad : Monad m} {signatures : List Signature} (game : Game m) (watch : (which, n : Nat) -> List String -> m ())
           (bodies : All (Body signatures) signatures)

  public export
  told : {heap, s : Shape} -> (which, n : Nat) -> (cells : Stack signatures heap heap) -> Stack signatures heap s -> m ()
  told which n cells s = watch which n (allInWords 4 cells s)

  mutual
    public export
    go : {cs, xs, ys, heap, s : Shape} -> {0 places, later : List Shape} -> (steam, room, deeper, n : Nat) ->
         (code : Code signatures (MkSignature cs xs ys) places places) -> (onwards : Code signatures (MkSignature cs xs ys) places (s :: later)) ->
         Self signatures heap (MkSignature cs xs ys) -> (cells : Stack signatures heap heap) -> Stack signatures heap s ->
         Frames signatures heap ys -> m (Ended, Nat)
    go steam     room deeper n code []                self                 cells s callers = back steam room deeper Nothing (fst (split s)) cells callers
    go Z         _    _      _ _    (_ :: _)          _                    _     _ _       = pure (OutOfSteam, Z)
    go (S steam) room deeper n code (card :: onwards) self@(MkSelf me _ _) cells s callers = case spend (needs card) room of
      Nothing   => pure (Uncaught StorageError me n, steam)
      Just room => does game self cells card s >>= \case
        Raised e       => pure (Uncaught e me n, steam)
        Next s         => told me n cells s *> go steam room deeper (S n) code onwards self cells s callers
        Go to there s  => told me n cells s *> (let Evidence _ onwards = from to there code in go steam room deeper to code onwards self cells s callers)
        Change cells s => told me n cells s *> go steam room deeper (S n) code onwards self cells s callers
        New x s        => do
          let cells = allGrown cells `onto` [grown x]
          let s     = Element (length heap) (last heap) :: allGrown s
          told me n cells s *> go steam room deeper (S n) code onwards (selfGrown self) cells s (framesGrown callers)
        Call (MkMade which there captured) these s => case deeper of
          Z        => pure (Uncaught StorageError me n, steam)
          S deeper => do
            let MkBody called = get which there bodies
            told me n cells these *> go steam room deeper 0 called called (MkSelf which there captured) cells these (Caller (S n) code onwards self s callers)
        Back these     => back steam room deeper (Just (me, n)) these cells callers

    ||| Goes on where the last call was. `by` is the card that has come back, if it was one.
    public export
    back : {ys, heap : Shape} -> (steam, room, deeper : Nat) -> (by : Maybe (Nat, Nat)) -> Stack signatures heap ys -> (cells : Stack signatures heap heap) ->
           Frames signatures heap ys -> m (Ended, Nat)
    back steam room deeper by these cells Nobody = whenJust by (\(which, n) => told which n cells these) *> pure (Done, steam)
    back steam room deeper by these cells (Caller n code onwards self s callers) = do
      whenJust by (\(which, n) => told which n cells (onto these s))
      go steam room (S deeper) n code onwards self cells (onto these s) callers

||| Runs a program until it has ended, one way or another. A card takes one of the steam, so it always does. `watch` sees every card
||| that has been done: of which subprogram, which one it was, and what is on the stack now. The program itself is subprogram 0. This
||| says how it has ended, and what is left of the steam.
public export
run : Monad m => Game m -> (watch : (which, n : Nat) -> List String -> m ()) -> Limits -> Program -> m (Ended, Nat)
run game watch limits (MkProgram others (MkBody code :: bodies)) =
  go game watch (MkBody code :: bodies) limits.steam limits.heap limits.calls 0 code code (MkSelf 0 Refl []) [] [] Nobody
