||| A program in Ada whose names and types have been found out
|||
||| Engine.Check makes this of what somebody has written, and Engine.Punch makes cards of it. A value has in its type what it is on the stack,
||| a number or a truth, and which variables there are where it stands. A variable is one of these, so there is none here without a place on the
||| stack, and an `exit` can only leave a loop that it is in. What is left of Ada's own types are the ranges that somebody has to look after.
module Engine.Tree

import public Engine.Places

%default total

||| One card, whatever is on the stack under the things that it takes
public export
0 Step : (takes : Shape) -> Ty -> Type
Step takes a = {0 places : List Shape} -> {s : Shape} -> Card [Itself] Itself places (takes ++ s) (a :: s)

mutual
  public export
  data Value : (scope : Shape) -> Ty -> Type where
    ||| What is known before the program runs
    Known    : Literal a -> Value scope a
    Get      : {a : Ty} -> Var scope a -> Value scope a
    Ask      : {a : Ty} -> Step [] a -> Value scope a
    With     : {a, b : Ty} -> Step [a] b -> Value scope a -> Value scope b
    Both     : {a, b, c : Ty} -> Step [b, a] c -> Value scope a -> Value scope b -> Value scope c
    ||| `not`. Whoever goes somewhere by it goes by what is after it, the other way round.
    Opposite : Value scope Truth -> Value scope Truth
    ||| `and then`, and with True `or else`: what is over as soon as the first one is that
    Short    : (over : Bool) -> Value scope Truth -> Value scope Truth -> Value scope Truth
    Choose   : {a : Ty} -> (condition : Value scope Truth) -> (yes, no : Value scope a) -> Value scope a
    Among    : Value scope Number -> Choice scope -> List (Choice scope) -> Value scope Truth

  ||| What comes after `in`, and after `when`
  public export
  data Choice : (scope : Shape) -> Type where
    Between : (low, high : Integer) -> Choice scope
    Within  : (low, high : Value scope Number) -> Choice scope
    Same    : Value scope Number -> Choice scope

||| Something to print
public export
data Piece : (scope : Shape) -> Type where
  Text   : String -> Piece scope
  Figure : Value scope Number -> Piece scope
  ||| A name, for each of the numbers from `first` on
  Named  : (first : Integer) -> (names : List String) -> Value scope Number -> Piece scope

||| The scope of a loop, or of the program, is that of something in it, but for so many variables.
public export
data Down : (from, to : Shape) -> Type where
  Here : Down s s
  Past : {a : Ty} -> Down s t -> Down (a :: s) t

mutual
  ||| `loops` has what is on the stack where each loop is over, with the innermost first, and `end` the same for the program.
  public export
  data Statement : (loops : List Shape) -> (end, scope : Shape) -> Type where
    Assign : {a : Ty} -> Var scope a -> Value scope a -> Statement loops end scope
    ||| A card that takes a number, such as TAP
    Give   : ({0 places : List Shape} -> {s : Shape} -> Card [Itself] Itself places (Number :: s) s) -> Value scope Number -> Statement loops end scope
    Print  : List (Piece scope) -> (newLine : Bool) -> Statement loops end scope
    If     : List (Value scope Truth, List (Statement loops end scope)) -> (otherwise : List (Statement loops end scope)) -> Statement loops end scope
    ||| Each `when` but the last one, which needs no choice: it is what is left. Without it there is no value at all that it could be.
    Case   : Value scope Number -> List (Choice scope, List (Choice scope), List (Statement loops end scope)) ->
             (rest : Maybe (List (Statement loops end scope))) -> Statement loops end scope
    While  : Maybe (Value scope Truth) -> List (Statement (scope :: loops) end scope) -> Statement loops end scope
    ||| `once`: at least once. `wide`: its last number is the last that there is.
    For    : (down, once, wide : Bool) -> (limit, first : Value scope Number) ->
             List (Statement ((Number :: Number :: scope) :: loops) end (Number :: Number :: scope)) -> Statement loops end scope
    Block  : Body loops end scope -> Statement loops end scope
    Exit   : {t : Shape} -> Goal loops t -> Down scope t -> Maybe (Value scope Truth) -> Statement loops end scope
    Return : Down scope end -> Statement loops end scope
    Raise  : Exception -> Statement loops end scope

  ||| Variables, and what is done with them
  public export
  data Body : (loops : List Shape) -> (end, scope : Shape) -> Type where
    Declare : {a : Ty} -> Value scope a -> Body loops end (a :: scope) -> Body loops end scope
    Late    : {a : Ty} -> Literal a -> Body loops end (a :: scope) -> Body loops end scope
    Begin   : List (Statement loops end scope) -> Body loops end scope

||| The program itself
public export
data Whole : (scope : Shape) -> Type where
  First : {a : Ty} -> Value scope a -> Whole (a :: scope) -> Whole scope
  Empty : {a : Ty} -> Literal a -> Whole (a :: scope) -> Whole scope
  Does  : List (Statement [] scope scope) -> Whole scope
