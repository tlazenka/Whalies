||| Finds out what the names in a program stand for and which types its values have, and refuses what Ada refuses
|||
||| This is what Ada/engine/ada_check.c does, by the same clauses of the Ada Reference Manual of 2022: their numbers are in the comments. What
||| comes of it is a tree with types, Engine.Tree. A name is there only as what it stands for, and a variable of that is on the stack.
|||
||| Of every value it also finds the numbers between which it is, so that nobody has to look after what can't go wrong.
module Engine.Check

import Data.Either
import Data.List
import Data.Maybe
import Data.String
import Engine.Grammar
import Engine.Tree

%default total

----------------------------------------------------------------------------------------------------------------- types

||| `Own` is the one that a game brings along.
public export
data Package = Whaley | TextIO | Own

Eq Package where
  Whaley == Whaley = True
  TextIO == TextIO = True
  Own    == Own    = True
  _      == _      = False

||| What a game brings along for programs of its own: lists of names as types, what can be asked of the game, and what it can be told. Such a
||| program has this package instead of Whaley. On the cards ASK and TELL is which of them it is, from 0 on. Names are in small letters here.
public export
record Brought where
  constructor MkBrought
  package : String
  lists   : List (String, List String)
  asks    : List (String, String)                    -- a function, and its type: one of the lists, or one that Ada has
  tells   : List (String, Maybe (String, String))    -- a procedure, and what it takes: its name, and the type

data Sort = Universal                                -- a number that has no type of its own, such as 3
          | Counting | Listing | Deciding

Eq Sort where
  Universal == Universal = True
  Counting  == Counting  = True
  Listing   == Listing   = True
  Deciding  == Deciding  = True
  _         == _         = False

||| `low` and `high` are what it can count at all: its base range. No two types have the same number.
record AdaType where
  constructor MkType
  which     : Integer
  sort      : Sort
  low, high : Integer
  names     : List String
  package   : Maybe Package

Eq AdaType where
  a == b = a.which == b.which

||| A type, and so much of its range. In a loop this may not be known.
record Subtype where
  constructor MkSubtype
  type      : AdaType
  low, high : Integer
  known     : Bool

lowest, highest : Integer
lowest  = -9223372036854775808
highest = 9223372036854775807

universal, integer, truth, side : AdaType
universal = MkType 0 Universal lowest highest [] Nothing
integer   = MkType (-1) Counting (-2147483648) 2147483647 [] Nothing
truth     = MkType (-2) Deciding 0 1 ["false", "true"] Nothing
side      = MkType (-3) Listing 0 1 ["left", "right"] (Just Whaley)

||| All of a type
whole : AdaType -> Subtype
whole type = MkSubtype type type.low type.high True

natural, positive : Subtype
natural  = MkSubtype integer 0 2147483647 True
positive = MkSubtype integer 1 2147483647 True

||| Where only a number is wanted, any integer type does: 3.4.1 (7)
fitsType : AdaType -> (wanted : AdaType) -> Bool
fitsType is wanted = is == wanted || (wanted.sort == Universal && is.sort == Counting)

alike : AdaType -> AdaType -> Bool
alike a b = fitsType a b || fitsType b a

------------------------------------------------------------------------------------------------ what names stand for

||| What the stack has for a variable
data Plain : Ty -> Type where
  AsNumber : Plain Number
  AsTruth  : Plain Truth

data Procedure = Taps | Waits | Puts Bool | EndsLine
               | Tells Integer (Maybe (String, Subtype))

data Entity : Shape -> Type where
  Begun    : Entity s                                -- its declaration isn't over yet
  AType    : Subtype -> Entity s
  Variable : Subtype -> Plain a -> Var s a -> Entity s
  Constant : Subtype -> Plain a -> Var s a -> Entity s
  Counter  : Subtype -> Var s Number -> Entity s
  Settled  : Subtype -> Integer -> Entity s          -- a constant whose value is known before the program runs
  ANumber  : Integer -> Entity s
  AValue   : AdaType -> Integer -> Entity s
  Asks     : Subtype -> Step [] Number -> Entity s   -- a truth is a number here, and 0 is False
  Does     : Procedure -> Entity s
  Raises   : Exception -> Entity s
  Labels   : (loop : Bool) -> Entity s               -- the name of a loop or of a block
  Itself   : Entity s                                -- the program

||| With one more on the stack
grown : Entity s -> Entity (a :: s)
grown Begun                   = Begun
grown (AType type)            = AType type
grown (Variable type plain v) = Variable type plain (Under v)
grown (Constant type plain v) = Constant type plain (Under v)
grown (Counter type v)        = Counter type (Under v)
grown (Settled type n)        = Settled type n
grown (ANumber n)             = ANumber n
grown (AValue type n)         = AValue type n
grown (Asks type card)        = Asks type card
grown (Does what)             = Does what
grown (Raises e)              = Raises e
grown (Labels loop)           = Labels loop
grown Itself                  = Itself

||| All that can be seen, with the innermost first. `region` says which declarations something is one of.
record Names (s : Shape) where
  constructor MkNames
  visible : List (String, Nat, Entity s)
  region  : Nat
  has     : List Package                             -- those that the program has with `with`, and those that are used
  uses    : List Package
  idle    : Bool                                     -- It is known that nobody ever gets here.
  brought : Maybe Brought

another : Names s -> Names (a :: s)
another (MkNames visible region has uses idle brought) = MkNames (map (mapSnd (mapSnd grown)) visible) region has uses idle brought

standard : List (String, Nat, Entity s)
standard = map (mapSnd (0,))
  [ ("integer", AType (whole integer)), ("natural", AType natural), ("positive", AType positive)
  , ("boolean", AType (whole truth)), ("false", AValue truth 0), ("true", AValue truth 1)
  , ("constraint_error", Raises ConstraintError), ("program_error", Raises ProgramError), ("storage_error", Raises StorageError) ]

inPackages : List (Package, String, Entity s)
inPackages =
  [ (Whaley, "side", AType (whole side)), (Whaley, "left", AValue side 0), (Whaley, "right", AValue side 1)
  , (Whaley, "tap", Does Taps), (Whaley, "wait", Does Waits), (Whaley, "across", Asks natural (Do Across []))
  , (Whaley, "height", Asks natural (Do Height [])), (Whaley, "coins", Asks natural (Do Coins [])), (Whaley, "burnt", Raises Burnt)
  , (TextIO, "put", Does (Puts False)), (TextIO, "put_line", Does (Puts True)), (TextIO, "new_line", Does EndsLine) ]

numbered : List a -> List (Integer, a)
numbered = from 0
  where
    from : Integer -> List b -> List (Integer, b)
    from _ []        = []
    from n (x :: xs) = (n, x) :: from (n + 1) xs

||| The same for what a game brings along. A type that there isn't is a mistake of the game's, and then that one is missing.
brings : Brought -> List (Package, String, Entity s)
brings its = map (Own,) (concatMap listed types ++ mapMaybe asked (numbered its.asks) ++ mapMaybe told (numbered its.tells))
  where
    types : List (String, Subtype)
    types = map (\(n, name, values) => (name, whole (MkType (-4 - n) Listing 0 (cast (length values) - 1) values (Just Own)))) (numbered its.lists)

    called : String -> Maybe Subtype
    called name = lookup name (types ++ [("integer", whole integer), ("natural", natural), ("positive", positive), ("boolean", whole truth)])

    listed : (String, Subtype) -> List (String, Entity s)
    listed (name, is) = (name, AType is) :: map (\(n, value) => (value, AValue is.type n)) (numbered is.type.names)

    asked : (Integer, String, String) -> Maybe (String, Entity s)
    asked (n, name, type) = (\is => (name, Asks is (Do Ask [n]))) <$> called type

    told : (Integer, String, Maybe (String, String)) -> Maybe (String, Entity s)
    told (n, name, Nothing)            = Just (name, Does (Tells n Nothing))
    told (n, name, Just (takes, type)) = (\is => (name, Does (Tells n (Just (takes, is))))) <$> called type

||| These can share a name. Then the types say which of them is meant: 8.6
shares : Entity s -> Bool
shares (AValue _ _) = True
shares (Asks _ _)   = True
shares (Does _)     = True
shares _            = False

||| The type of what has one
typeOf : Entity s -> Maybe AdaType
typeOf (Variable is _ _) = Just is.type
typeOf (Constant is _ _) = Just is.type
typeOf (Counter is _)    = Just is.type
typeOf (Settled is _)    = Just is.type
typeOf (ANumber _)       = Just universal
typeOf (AValue type _)   = Just type
typeOf (Asks is _)       = Just is.type
typeOf _                 = Nothing

||| What is wanted of a name: a procedure, or anything else, and that of this type, if there is one
data Wish = AProcedure | Any (Maybe AdaType)

||| What a name can mean: how many there are, and how many of them are what is wanted. The one is the first of these.
record Meaning (s : Shape) where
  constructor MkMeaning
  is         : Maybe (Entity s)
  count, fit : Nat

weigh : Wish -> Meaning s -> Entity s -> Meaning s
weigh wanted (MkMeaning is count fit) e =
    if fits then MkMeaning (if fit == 0 then Just e else is) (S count) (S fit) else MkMeaning (is <|> Just e) (S count) fit
  where
    fits : Bool
    fits = case (wanted, e) of
      (AProcedure, Does _)    => True
      (AProcedure, _)         => False
      (Any _, Does _)         => False
      (Any Nothing, _)        => True
      (Any (Just wanted), e)  => maybe False (alike wanted) (typeOf e)

||| The innermost declaration of a name hides the others, unless all of them can share it. One in a package that is used is hidden by any.
||| 8.3 and 8.4
mean : Names s -> Maybe Package -> String -> Wish -> Meaning s
mean names package name wanted = either id (inThese (maybe [] brings names.brought ++ inPackages)) (outwards (if isJust package then [] else names.visible) nobody)
  where
    nobody : Meaning s
    nobody = MkMeaning Nothing 0 0

    alone : Meaning s -> Entity s -> Meaning s
    alone so e = if so.count == 0 then MkMeaning (Just e) 1 1 else so

    outwards : List (String, Nat, Entity s) -> Meaning s -> Either (Meaning s) (Meaning s)
    outwards []                    so = Right so
    outwards ((other, _, e) :: es) so = if other /= name then outwards es so else if shares e then outwards es (weigh wanted so e) else Left (alone so e)

    inThese : List (Package, String, Entity s) -> Meaning s -> Meaning s
    inThese []                     so = so
    inThese ((from, other, e) :: es) so =
      if other /= name || not (maybe (elem from names.uses) (from ==) package) then inThese es so
      else if shares e then inThese es (weigh wanted so e)
      else if so.count == 0 then MkMeaning (Just e) 1 1 else inThese es so

||| Which package a name is that of, whether or not the program has it
packageCalled : Names s -> Raw -> Maybe Package
packageCalled names (Called name)              = case names.brought of
  Nothing  => if name == "whaley" then Just Whaley else Nothing
  Just its => if name == its.package then Just Own else Nothing
packageCalled _     (Dot (Called "ada") "text_io") = Just TextIO
packageCalled _     _                          = Nothing

firstName : Raw -> Maybe String
firstName (Called name) = Just name
firstName (Dot a _)     = firstName a
firstName _             = Nothing

||| The package before the point in Whaley.Left, if the program has it, and nothing hides it
packageOf : Names s -> Raw -> Maybe Package
packageOf names a = do
  name    <- firstName a
  package <- packageCalled names a
  if elem package names.has && (mean names Nothing name (Any Nothing)).count == 0 then Just package else Nothing

||| What a name means, whatever that is
meanAny : Names s -> Raw -> Wish -> Meaning s
meanAny names (Called name) wanted = mean names Nothing name wanted
meanAny names (Dot a name)  wanted = maybe (MkMeaning Nothing 0 0) (\package => mean names (Just package) name wanted) (packageOf names a)
meanAny _     _             _      = MkMeaning Nothing 0 0

||| What a name stands for, if it stands for one thing
resolve : Names s -> Raw -> Wish -> Refused (Entity s)
resolve names a wanted = case meanAny names a wanted of
  MkMeaning Nothing      _     _   => Left "a name that nothing has"
  MkMeaning (Just Begun) _     _   => Left "a name before its declaration is over"
  MkMeaning (Just e)     count fit => if count > 1 && fit /= 1 then Left "a name with several meanings" else Right e

||| The type that a name stands for, if it does
typeNamed : Names s -> Raw -> Maybe Subtype
typeNamed names a = case (meanAny names a (Any Nothing)).is of { Just (AType is) => Just is; _ => Nothing }

typeMark : Names s -> Raw -> Refused Subtype
typeMark names a = resolve names a (Any Nothing) >>= \case { AType is => Right is; _ => Left "something else where a type has to be" }

------------------------------------------------------------------------------------------------------- what is found out

||| Whatever a value is on the stack, it can be a number there. A truth is 0 or 1 then.
data Code : Shape -> Type where
  Numeric : Value s Number -> Code s
  Logical : Value s Truth -> Value s Number -> Code s

||| What there is to know about a value: its type, the subtype of what has a name, the value itself if it is known before the program runs, or
||| else the numbers between which it is, and what makes it
record Found (s : Shape) where
  constructor MkFound
  type      : AdaType
  nominal   : Maybe Subtype
  value     : Maybe Integer
  low, high : Integer
  code      : Code s

known : AdaType -> Integer -> Found s
known type n = MkFound type Nothing (Just n) n n (Numeric (Known (N n)))

||| If there is no number between these, then nothing gets there, and it doesn't matter.
between : AdaType -> (low, high : Integer) -> Code s -> Found s
between type low high = if low <= high then MkFound type Nothing Nothing low high else MkFound type Nothing Nothing type.low type.high

aTruth : Value s Truth -> Code s
aTruth x = Logical x (Choose x (Known (N 1)) (Known (N 0)))

fromNumber : Value s Number -> Value s Truth
fromNumber x = Both (Do EqualsInteger []) x (Known (N 1))

deciding : Value s Truth -> Found s
deciding x = between truth 0 1 (aTruth x)

toNumber : Found s -> Value s Number
toNumber (MkFound _ _ (Just n) _ _ _)               = Known (N n)
toNumber (MkFound _ _ Nothing  _ _ (Numeric x))     = x
toNumber (MkFound _ _ Nothing  _ _ (Logical _ x))   = x

toTruth : Found s -> Value s Truth
toTruth (MkFound _ _ (Just n) _ _ _)                = Known (T (n /= 0))
toTruth (MkFound _ _ Nothing  _ _ (Numeric x))      = fromNumber x
toTruth (MkFound _ _ Nothing  _ _ (Logical x _))    = x

||| Where a value can be outside of a range, the machine looks.
checked : (low, high : Integer) -> Found s -> Value s Number
checked low high x = if x.low >= low && x.high <= high then toNumber x else With (Do CheckRange [low, high]) (toNumber x)

inStack : Plain a -> Subtype -> Found s -> Value s a
inStack AsNumber is x = checked is.low is.high x
inStack AsTruth  _  x = toTruth x

||| The same type again, with other code: a number or a truth
coded : AdaType -> (numeric : Value s Number) -> (logical : Value s Truth) -> Code s
coded type x t = if type.sort == Deciding then aTruth t else Numeric x

------------------------------------------------------------------------------------------------- calculating with ranges

||| These stay within 64 bits, as the machine raises an exception where it would have to go further.
clamp : Integer -> Integer
clamp n = max lowest (min highest n)

over : Integer -> Integer -> Integer
over x y = fromMaybe 0 (quotient x y)

||| Between which numbers x op y is, and the card for it
calculated : String -> Found s -> Found s -> (Integer, Integer, Step [Number, Number] Number)
calculated op a b = case op of
    "+"   => (clamp (a.low + b.low), clamp (a.high + b.high), Do AddInteger [])
    "-"   => (clamp (a.low - b.high), clamp (a.high - b.low), Do SubtractInteger [])
    "*"   => let corners = [a.low * b.low, a.low * b.high, a.high * b.low, a.high * b.high] in
             (clamp (foldr min (a.low * b.low) corners), clamp (foldr max (a.low * b.low) corners), Do MultiplyInteger [])
    "/"   => if b.low <= 0 then (min a.low (clamp (negate a.high)), max a.high (clamp (negate a.low)), Do DivideInteger [])
             else (if a.low < 0 then over a.low b.low else over a.low b.high, if a.high < 0 then over a.high b.high else over a.high b.low, Do DivideInteger [])
    "rem" => (if a.low >= 0 then 0 else max a.low (1 - widest), if a.high <= 0 then 0 else min a.high (widest - 1), Do RemInteger [])
    _     => (if b.low >= 0 then 0 else b.low + 1, if b.high <= 0 then 0 else b.high - 1, Do ModInteger [])
  where
    ||| So far is b from 0
    widest : Integer
    widest = max 1 (max (max b.high (clamp (negate b.high))) (max b.low (clamp (negate b.low))))

comparing, joining : String -> Bool
comparing op = elem op ["=", "/=", "<", "<=", ">", ">="]
joining   op = elem op ["and", "or", "xor"]

compares : String -> Integer -> Integer -> Bool
compares op x y = case op of
  "="  => x == y
  "/=" => x /= y
  "<"  => x < y
  "<=" => x <= y
  ">"  => x > y
  _    => x >= y

||| The machine compares numbers. For truths these are the same: x = y is not (x xor y), and x < y is not x and y.
comparison : String -> Found s -> Found s -> Value s Truth
comparison op a b = if a.type.sort == Deciding then truths op else numbers op
  where
    no : Value s Truth -> Value s Truth
    no = With (Do Not [])

    truths, numbers : String -> Value s Truth
    truths "="  = no (Both (Do Xor []) (toTruth a) (toTruth b))
    truths "/=" = Both (Do Xor []) (toTruth a) (toTruth b)
    truths "<"  = Both (Do And []) (no (toTruth a)) (toTruth b)
    truths "<=" = Both (Do Or []) (no (toTruth a)) (toTruth b)
    truths ">"  = Both (Do And []) (toTruth a) (no (toTruth b))
    truths _    = Both (Do Or []) (toTruth a) (no (toTruth b))
    numbers "="  = Both (Do EqualsInteger []) (toNumber a) (toNumber b)
    numbers "/=" = Both (Do NotEqualsInteger []) (toNumber a) (toNumber b)
    numbers "<"  = Both (Do LessThanInteger []) (toNumber a) (toNumber b)
    numbers "<=" = Both (Do LessThanOrEqualsInteger []) (toNumber a) (toNumber b)
    numbers ">"  = Both (Do GreaterThanInteger []) (toNumber a) (toNumber b)
    numbers _    = Both (Do GreaterThanOrEqualsInteger []) (toNumber a) (toNumber b)

------------------------------------------------------------------------------------------- the type that a value says it has

||| The type of a value as far as it says so itself. It is `universal` for one that has none of its own, and Nothing if a name in it has several
||| meanings, or if something is wrong, which comes out later.
ownType : Names s -> Raw -> Maybe AdaType

||| The type that two values have to have if both have the same
common : Names s -> Raw -> Raw -> Maybe AdaType

ownType names (Figure _)            = Just universal
ownType names (Called name)         = let m = mean names Nothing name (Any Nothing) in if m.count == 1 then m.is >>= typeOf else Nothing
ownType names (Dot a name)          = let m = meanAny names (Dot a name) (Any Nothing) in if m.count == 1 then m.is >>= typeOf else Nothing
ownType names (Tick a "pos" _)      = Just universal
ownType names (Tick a attribute _)  = if elem attribute ["first", "last", "range", "succ", "pred", "val"] then type <$> typeNamed names a else Nothing
ownType names (Apply a _)           = type <$> typeNamed names a
ownType names (Qualified a _)       = type <$> typeNamed names a
ownType names (Brackets a)          = ownType names a
ownType names (Unary "not" _)       = Just truth
ownType names (Unary _ a)           = ownType names a
ownType names (Binary op a b)       = if comparing op || joining op then Just truth else common names a b
ownType names (Short _ _ _)         = Just truth
ownType names (Within _ _ _)        = Just truth
ownType names (IfThen _ b (Just c)) = common names b c
ownType names (IfThen _ _ Nothing)  = Just truth
ownType _     _                     = Nothing

common names a b = case (ownType names a, ownType names b) of
  (Just x,  Just y)  => if x.sort /= Universal then Just x else Just y
  (Just x,  Nothing) => if x.sort /= Universal then Just x else Nothing
  (Nothing, Just y)  => if y.sort /= Universal then Just y else Nothing
  _                  => Nothing

||| A number, wherever it is one that is wanted: with the type of the others, or else with that which comes from outside
numberType : Names s -> Raw -> (wanted : Maybe AdaType) -> AdaType
numberType names a wanted = case (ownType names a, wanted) of
  (Just type, Just wanted) => if type.sort /= Universal then type else if wanted.sort == Counting then wanted else type
  (Just type, Nothing)     => type
  (Nothing, Just wanted)   => if wanted.sort == Counting then wanted else integer
  _                        => integer

||| The type that a range or a type has by itself, in the same way
rangedType : Names s -> Raw -> Maybe AdaType
rangedType names a@(Tick b "pos" _) = ownType names a
rangedType names a@(Tick b _ _)     = maybe (ownType names a) (Just . type) (typeNamed names b)
rangedType names a@(Narrow b _)     = maybe (ownType names a) (Just . type) (typeNamed names b)
rangedType names (Range a b)        = common names a b
rangedType names a                  = maybe (ownType names a) (Just . type) (typeNamed names a)

------------------------------------------------------------------------------------------------------------ values: 4.4

||| What is known before the program runs has no value if finding it would raise something, and that is a mistake: 4.9 (34). But where nobody ever
||| gets to it, such as to the 1 / 0 in (if True then 2 else 1 / 0), it doesn't matter what it is: 4.9 (32 and 33)
matters : Names s -> AdaType -> String -> Refused (Found s)
matters names type why = if names.idle then Right (known type (min (max 0 type.low) type.high)) else Left why

||| Whether what is known is something that its type can count: 4.9 (35)
settled : Names s -> Found s -> Refused ()
settled names x = case x.value of
  Nothing => Right ()
  Just n  => if names.idle || x.type.sort == Universal || (n >= x.type.low && n <= x.type.high) then Right () else Left "a number that its type can't count"

||| The type fits, or it can: a number takes the type that it has to have.
takes : AdaType -> Found s -> Refused (Found s)
takes wanted x =
  if x.type.sort == Universal && wanted.sort == Counting then Right ({ type := wanted } x)
  else if fitsType x.type wanted then Right x else Left "a value of another type"

needsNumber : Found s -> Refused ()
needsNumber x = if x.type.sort == Counting || x.type.sort == Universal then Right () else Left "something else where a number has to be"

||| Integer (x), and Integer'(x): both have to be in the range of the type. 4.6 and 4.7
inRangeOf : Names s -> Subtype -> Found s -> Refused (Found s)
inRangeOf names is x = { nominal := Just is } <$> case x.value of
  Nothing => Right (between is.type (max x.low is.low) (min x.high is.high) (coded is.type (checked is.low is.high x) (toTruth x)))
  Just n  => if n >= is.low && n <= is.high then Right (known is.type n) else matters names is.type "a value outside of a range"

||| An operator of a type that is in a package can only be seen where that is used: 8.4
canSee : Names s -> AdaType -> Refused ()
canSee names type = if maybe True (\package => elem package names.uses) type.package then Right () else Left "an operator of a package that isn't used"

||| Where a value is only found if somebody gets there
unless : Bool -> Names s -> Names s
unless never names = { idle $= (|| never) } names

||| A range or a value in the choices after `in` and `when`: if it is known, its numbers are from low to high.
data Ranged : Shape -> Type where
  Numbers : (type : AdaType) -> (low, high : Integer) -> Ranged s
  Ends    : (low, high : Found s) -> Ranged s
  One     : Found s -> Ranged s

chosen : Ranged s -> Choice s
chosen (Numbers _ low high) = Between low high
chosen (Ends a b)           = case (a.value, b.value) of
  (Just low, Just high) => Between low high
  _                     => Within (toNumber a) (toNumber b)
chosen (One x)              = maybe (Same (toNumber x)) (\n => Between n n) x.value

||| The numbers, if they are known
ends : Ranged s -> Maybe (Integer, Integer)
ends (Numbers _ low high) = Just (low, high)
ends (Ends a b)           = [| MkPair a.value b.value |]
ends (One x)              = (\n => (n, n)) <$> x.value

mutual
  ||| Finds the type of a value, and what else there is to find about it. If its name has several meanings, the wanted type counts. Whoever
  ||| needs that type has to look whether it has it.
  value : Names s -> (wanted : Maybe AdaType) -> Raw -> Refused (Found s)
  value names wanted (Figure n)       = Right (known universal n)
  value names wanted (Called name)    = named names wanted (Called name)
  value names wanted (Dot a name)     = named names wanted (Dot a name)
  value names wanted (Tick a "first" []) = (\is => known is.type is.low) <$> typeMark names a
  value names wanted (Tick a "last" [])  = (\is => known is.type is.high) <$> typeMark names a
  value names wanted (Tick a "pos" [Arrow "arg" b])  = position names a b
  value names wanted (Tick a "pos" [b])              = position names a b
  value names wanted (Tick a "succ" [Arrow "arg" b]) = step names 1 a b
  value names wanted (Tick a "succ" [b])             = step names 1 a b
  value names wanted (Tick a "pred" [Arrow "arg" b]) = step names (-1) a b
  value names wanted (Tick a "pred" [b])             = step names (-1) a b
  value names wanted (Tick a "val" [Arrow "arg" b])  = step names 0 a b
  value names wanted (Tick a "val" [b])              = step names 0 a b
  value names wanted (Apply a [b])     = do
    is <- typeMark names a
    x  <- if is.type.sort == Counting then valueOfNumber names b else valueOf names is.type b
    inRangeOf names is x
  value names wanted (Qualified a [b]) = do
    is <- typeMark names a
    x  <- value names (Just is.type) b >>= takes is.type
    inRangeOf names is x
  value names wanted (Brackets a)      = { nominal := Nothing } <$> value names wanted a
  value names wanted (Unary "not" a)   = do
    x <- valueOf names truth a
    Right (maybe (deciding (Opposite (toTruth x))) (\n => known truth (1 - n)) x.value)
  value names wanted (Unary op a)      = do
    x <- value names (Just (numberType names a wanted)) a
    needsNumber x
    let turned = op == "-"
        far    = op == "abs"
    case x.value of
      Just n  => let n = if turned || (far && n < 0) then negate n else n in if fits n then Right (known x.type n) else matters names x.type "a number that is too large"
      Nothing =>
        let (low, high) = if turned || (far && x.high <= 0) then (clamp (negate x.high), clamp (negate x.low))
                          else if far && x.low < 0 then (0, max x.high (clamp (negate x.low))) else (x.low, x.high)
            y           = toNumber x
        in Right (between x.type low high (Numeric (if turned then With (Do NegateInteger []) y else if far then With (Do AbsInteger []) y else y)))
  value names wanted (Binary "&" _ _)  = Left "a text where a value has to be"
  value names wanted (Binary "**" a b) = do
    x <- value names (Just (numberType names a wanted)) a
    y <- valueOf names integer b
    needsNumber x
    case (x.value, y.value) of
      (Just n, Just times) =>
        let times = if n >= -1 && n <= 1 && times > 2 then 2 - times `mod` 2 else times
            power = product (replicate (cast (min times 64)) n)
        in if times < 0 then matters names x.type "a power below 0"
           else if times > 63 || not (fits power) then matters names x.type "a number that is too large" else Right (known x.type power)
      _                    => Left "a power that isn't known"
  value names wanted (Binary op a b)   =
    if joining op then do
      x <- valueOf names truth a
      y <- valueOf names truth b
      Right (joined op x y (case op of
        "and" => Both (Do And []) (toTruth x) (toTruth y)
        "or"  => Both (Do Or []) (toTruth x) (toTruth y)
        _     => Both (Do Xor []) (toTruth x) (toTruth y)))
    else if comparing op then do
      (x, y) <- two names (common names a b) a b
      canSee names x.type
      Right (case (x.value, y.value) of
        (Just m, Just n) => known truth (if compares op m n then 1 else 0)
        _                => deciding (comparison op x y))
    else do
      (x, y) <- two names (Just (numberType names (Binary op a b) wanted)) a b
      needsNumber x
      let (low, high, card) = calculated op x y
      case (x.value, y.value) of
        (Just m, Just n) => maybe (matters names x.type "nothing that can be calculated") (Right . known x.type) (calculate op m n)
        _                => Right (between x.type low high (Numeric (Both card (toNumber x) (toNumber y))))
  value names wanted (Short over a b)  = do
    x <- valueOf names truth a
    y <- valueOf (unless (x.value == Just (if over then 1 else 0)) names) truth b
    Right (joined (if over then "or" else "and") x y (Short over (toTruth x) (toTruth y)))
  value names wanted (Within is a choices) = do
    let type = foldl (\type, c => if maybe True ((== Universal) . sort) type then rangedType names c <|> type else type) (ownType names a) choices
    x             <- value names type a
    x             <- takes (fromMaybe x.type type) x
    (all, choices) <- choicesOf names x.type x.value False choices
    let among = all && any id (map (contains x.value . ends) choices)
        no    = if is then id else With (Do Not [])
    case (x.value, all) of
      (Just _, True) => Right (known truth (if among == is then 1 else 0))
      _              => do
        settled names x
        case map chosen choices of
          []                           => Left "no choice"
          choice@(Between low high) :: [] =>
            Right (deciding (no (if low <= high then With (Do InInteger [low, high]) (toNumber x) else Among (toNumber x) choice [])))
          choice :: others             => Right (deciding (no (Among (toNumber x) choice others)))
  value names wanted (IfThen a b Nothing)  = do
    x <- valueOf names truth a
    let type = maybe truth (\wanted => if wanted.sort /= Universal then wanted else truth) wanted
    y <- value (unless (x.value == Just 0) names) (Just type) b >>= takes type
    when (y.type /= truth) (Left "an if without else that isn't a truth")
    Right (case (x.value, y.value) of
      (Just m, Just n) => known truth (if m == 0 || n /= 0 then 1 else 0)
      _                => deciding (Choose (toTruth x) (toTruth y) (Known (T True))))
  value names wanted (IfThen a b (Just c)) = do
    let type = case wanted of
          Just wanted => if wanted.sort /= Universal then wanted else fromMaybe integer (common names b c)
          Nothing     => fromMaybe integer (common names b c)
    x <- valueOf names truth a
    y <- value (unless (x.value == Just 0) names) (Just type) b >>= takes type
    z <- value (unless (x.value == Just 1) names) (Just type) c >>= takes type
    case (x.value, y.value, z.value) of
      (Just m, Just yes, Just no) => Right (known type (if m /= 0 then yes else no))
      _                           => do
        when (x.value /= Just 0) (settled names y)
        when (x.value /= Just 1) (settled names z)
        Right (between type (min y.low z.low) (max y.high z.high)
                 (coded type (Choose (toTruth x) (toNumber y) (toNumber z)) (Choose (toTruth x) (toTruth y) (toTruth z))))
  value names wanted _                 = Left "something else where a value has to be"

  joined : String -> Found s -> Found s -> Value s Truth -> Found s
  joined op x y code = case (x.value, y.value) of
    (Just m, Just n) => known truth (if op == "and" then min m n else if op == "or" then max m n else if m == n then 0 else 1)
    _                => deciding code

  calculate : String -> Integer -> Integer -> Maybe Integer
  calculate op x y = (\n => if fits n then Just n else Nothing) =<< (case op of
    "+"   => Just (x + y)
    "-"   => Just (x - y)
    "*"   => Just (x * y)
    "/"   => quotient x y
    "rem" => remainder x y
    _     => modulus x y)

  contains : Maybe Integer -> Maybe (Integer, Integer) -> Bool
  contains (Just n) (Just (low, high)) = n >= low && n <= high
  contains _        _                  = False

  named : Names s -> Maybe AdaType -> Raw -> Refused (Found s)
  named names wanted a = resolve names a (Any wanted) >>= \case
    ANumber n          => Right (known universal n)
    AValue type n      => Right ({ nominal := Just (whole type) } (known type n))
    Settled is n       => Right ({ nominal := Just is } (known is.type n))
    Variable is plain v => Right (fromStack is plain v)
    Constant is plain v => Right (fromStack is plain v)
    Counter is v       => Right ({ nominal := Just is } (between is.type is.low is.high (if is.type.sort == Deciding then Logical (fromNumber (Get v)) (Get v) else Numeric (Get v))))
    Asks is card       => Right ({ nominal := Just is } (between is.type is.low is.high (
      if is.type.sort == Deciding then aTruth (Both (Do NotEqualsInteger []) (Ask card) (Known (N 0))) else Numeric (Ask card))))
    _                  => Left "a name of something else where a value has to be"
    where
      fromStack : Subtype -> Plain ty -> Var s ty -> Found s
      fromStack is AsNumber v = { nominal := Just is } (between is.type is.low is.high (Numeric (Get v)))
      fromStack is AsTruth  v = { nominal := Just is } (between is.type is.low is.high (aTruth (Get v)))

  ||| A value of this type
  valueOf : Names s -> AdaType -> Raw -> Refused (Found s)
  valueOf names wanted a = do
    x <- value names (Just wanted) a >>= takes wanted
    x <$ settled names x

  ||| A value of any integer type, or without one
  valueOfNumber : Names s -> Raw -> Refused (Found s)
  valueOfNumber names a = do
    x <- value names (Just (fromMaybe integer (ownType names a))) a
    x <$ needsNumber x

  ||| 'Pos is the number itself.
  position : Names s -> Raw -> Raw -> Refused (Found s)
  position names a b = do
    is <- typeMark names a
    x  <- valueOf names is.type b
    Right (maybe (between universal x.low x.high (Numeric (toNumber x))) (known universal) x.value)

  ||| 'Val is what has this number. The other two are the next one and the one before. 3.5 (22 to 27) and 3.5.5
  step : Names s -> Integer -> Raw -> Raw -> Refused (Found s)
  step names by a b = do
    is <- typeMark names a
    x  <- if by == 0 then valueOfNumber names b >>= \x => x <$ settled names x else valueOf names is.type b
    let type = is.type
        y    = if by > 0 then With (Do Increment []) (toNumber x) else if by < 0 then With (Do Decrement []) (toNumber x) else toNumber x
        safe = (if by < 0 then x.low > type.low else x.low >= type.low) && (if by > 0 then x.high < type.high else x.high <= type.high)
        z    = if safe then y else With (Do CheckRange [type.low, type.high]) y
    case x.value of
      Just n  => if n + by >= type.low && n + by <= type.high then Right (known type (n + by)) else matters names type "a value that isn't there"
      Nothing => Right (between type (max (clamp (x.low + by)) type.low) (min (clamp (x.high + by)) type.high) (coded type z (fromNumber z)))

  ||| Both sides of an operator, which have the same type. If they don't say themselves which, only Integer comes into question.
  two : Names s -> Maybe AdaType -> Raw -> Raw -> Refused (Found s, Found s)
  two names type a b = do
    let type = fromMaybe integer type
    x <- value names (Just type) a
    y <- value names (Just type) b
    x <- takes type x
    y <- takes type y
    when (isJust x.value /= isJust y.value) (settled names x *> settled names y)
    Right (x, y)

  ||| A range or a value of this type
  rangeOf : Names s -> AdaType -> Raw -> Refused (Ranged s)
  rangeOf names type (Range a b)        = [| Ends (valueOf names type a) (valueOf names type b) |]
  rangeOf names type (Tick a "range" _) = typeMark names a >>= numbers type
  rangeOf names type a                  = if isJust (typeNamed names a) then typeMark names a >>= numbers type else One <$> valueOf names type a

  numbers : AdaType -> Subtype -> Refused (Ranged s)
  numbers type is = if fitsType is.type type then Right (Numbers is.type is.low is.high) else Left "a range of another type"

  ||| The choices of an `in`, and whether all of them are known. After the first that is right nobody gets to the others: 4.9 (32.6)
  choicesOf : Names s -> AdaType -> Maybe Integer -> (found : Bool) -> List Raw -> Refused (Bool, List (Ranged s))
  choicesOf names type x found []        = Right (True, [])
  choicesOf names type x found (c :: cs) = do
    choice      <- rangeOf (unless found names) type c
    (all, more) <- choicesOf names type x (found || contains x (ends choice)) cs
    Right (isJust (ends choice) && all, choice :: more)

------------------------------------------------------------------------------------------------------------------- texts

||| 'Image, for a value of any type. The name of a value is in capital letters: 4.10 (12)
imageOf : Found s -> Piece s
imageOf x = case (x.type.names, x.value) of
  ([], _)          => Figure (checked x.type.low x.type.high x)
  (these, Just n)  => Text (toUpper (fromMaybe "" (getAt (cast n) these)))
  (these, Nothing) => Named x.low (map toUpper (take (cast (x.high - x.low + 1)) (drop (cast x.low) these))) (checked x.type.low x.type.high x)

||| What Put and Put_Line take: texts, and images of values, with & between them
text : Names s -> Raw -> Refused (List (Piece s))
text names (Quoted words)                   = Right [Text words]
text names (Brackets a)                     = text names a
text names (Binary "&" a b)                 = [| text names a ++ text names b |]
text names (Tick a "image" [])              = do
  when (isJust (typeNamed names a)) (Left "an image of nothing")
  x <- value names Nothing a
  [imageOf x] <$ settled names x
text names (Tick a "image" [Arrow "arg" b]) = typeMark names a >>= \is => (\x => [imageOf x]) <$> valueOf names is.type b
text names (Tick a "image" [b])             = typeMark names a >>= \is => (\x => [imageOf x]) <$> valueOf names is.type b
text names _                                = Left "no text where there has to be one"

------------------------------------------------------------------------------------------------------------ declarations: 3

||| From here on it can be seen. In one region a name is there once, unless all that have it can share it.
declare : Names s -> String -> Entity s -> Refused (Names s)
declare names name e =
    if any clashes (takeWhile (\(_, region, _) => region == names.region) names.visible) then Left "a name that is declared already"
    else Right ({ visible $= ((name, names.region, e) ::) } names)
  where
    clashes : (String, Nat, Entity s) -> Bool
    clashes (other, _, o) = other == name && not (shares o && shares e && typeOf o /= typeOf e)

||| What is declared inside of something can't be seen after it.
enter : Names s -> Names s
enter names = { region $= S } names

||| The declaration of these is over, and this is what they stand for.
settle : List String -> Entity s -> Names s -> Names s
settle these e (MkNames visible region has uses idle brought) = MkNames (map finished visible) region has uses idle brought
  where
    finished : (String, Nat, Entity s) -> (String, Nat, Entity s)
    finished (name, where', Begun) = (name, where', if where' == region && elem name these then e else Begun)
    finished other                 = other

||| A type, or a range of one. In a loop the range doesn't have to be known. 3.2.2
subtypeOf : Names s -> (inLoop : Bool) -> Raw -> Refused (Subtype, Maybe (Ranged s))
subtypeOf names inLoop (Narrow a b) = do
  is     <- typeMark names a
  ranged <- case b of
    Range _ _        => rangeOf names is.type b
    Tick _ "range" _ => rangeOf names is.type b
    _                => Left "no range where there has to be one"
  when (is.type == truth && not inLoop) (Left "a range of Boolean")
  case (ends ranged, ranged) of
    (Just (low, high), _) =>
      if low <= high && (low < is.low || high > is.high) then Left "a range that is outside of its type" else Right (MkSubtype is.type low high True, Just ranged)
    (Nothing, Ends a b)   =>
      if not inLoop then Left "a range that isn't known"
      else if a.low < is.low || a.high > is.high || b.low < is.low || b.high > is.high then Left "a range that can be outside of its type"
      else Right (MkSubtype is.type a.low b.high False, Just ranged)
    _                     => Left "no range where there has to be one"
subtypeOf names _ a                 = (, Nothing) <$> typeMark names a

||| with and use: 10.1.2 and 8.4
clause : (use : Bool) -> Names s -> List Raw -> Refused (Names s)
clause use names []        = Right names
clause use names (a :: as) = if use
  then maybe (Left "a package that the program doesn't have") (\package => clause use ({ uses $= (package ::) } names) as) (packageOf names a)
  else maybe (Left "a package that isn't in this part of Ada") (\package => clause use ({ has $= (package ::) } names) as) (packageCalled names a)

||| The smallest base range that a range of numbers fits into: 3.5.4
baseRange : (low, high : Integer) -> (Integer, Integer)
baseRange low high = fromMaybe (lowest, highest) (find fitting [(-128, 127), (-32768, 32767), (-2147483648, 2147483647)])
  where
    fitting : (Integer, Integer) -> Bool
    fitting (least, most) = min low high >= least && max low high <= most

||| What a variable is on the stack, and what is there as long as it has no value
plain : AdaType -> (a : Ty ** (Plain a, Literal a))
plain type = if type.sort == Deciding then (_ ** (AsTruth, T False)) else (_ ** (AsNumber, N 0))

||| The declarations, one after the other, and then what comes after them. Every variable is one more thing on the stack: `above` is what they
||| have put there, and `put` and `late` say how that is written down.
declarations : {0 made : Shape -> Type} -> {s : Shape} ->
               (put : {s : Shape} -> {a : Ty} -> Value s a -> made (a :: s) -> made s) -> (late : {s : Shape} -> {a : Ty} -> Literal a -> made (a :: s) -> made s) ->
               (above : Shape) -> Names (above ++ s) -> List Declared -> ((above : Shape) -> Names (above ++ s) -> Refused (made (above ++ s))) ->
               Refused (made (above ++ s))
declarations put late above names []            after = after above names
declarations put late above names (Use as :: more) after = clause True names as >>= \names => declarations put late above names more after
declarations put late above names (Subtype name a :: more) after = do
  names   <- declare names name Begun
  (is, _) <- subtypeOf names False a
  declarations put late above (settle [name] (AType is) names) more after
declarations put late above names (Listed n name these :: more) after = do
  let type = MkType (cast n) Listing 0 (cast (length these) - 1) these Nothing
  names <- declare names name (AType (whole type))
  names <- foldlM (\names, (n, value) => declare names value (AValue type (cast n))) names (zip [0 .. length these] these)
  declarations put late above names more after
declarations put late above names (Counted n name a :: more) after = do
  names       <- declare names name Begun
  (a, b)      <- the (Refused (Raw, Raw)) (case a of { Range a b => Right (a, b); _ => Left "no range where there has to be one" })
  a           <- valueOfNumber names a
  b           <- valueOfNumber names b
  (low, high) <- maybe (Left "a range that isn't known") Right [| MkPair a.value b.value |]
  let (least, most) = baseRange low high
      type          = MkType (cast n) Counting least most [] Nothing
  declarations put late above (settle [name] (AType (MkSubtype type low high True)) names) more after
declarations put late above names (Object these constant Nothing value :: more) after = do
  names <- foldlM (\names, name => declare names name Begun) names these
  a     <- maybe (Left "a constant without a value") Right value
  x     <- valueOfNumber names a
  n     <- maybe (Left "a number that isn't known") Right x.value
  declarations put late above (settle these (ANumber n) names) more after
declarations put late above names (Object these constant (Just a) value :: more) after = do
    names   <- foldlM (\names, name => declare names name Begun) names these
    (is, _) <- subtypeOf names False a
    when (constant && isNothing value) (Left "a constant without a value")
    x       <- traverse (valueOf names is.type) value
    case (constant, x >>= \x => x.value) of
      (True, Just n) => if n >= is.low && n <= is.high then declarations put late above (settle these (Settled is n) names) more after else object above names is these
      _              => object above names is these
  where
    ||| One variable after the other: each gets a value of its own. 3.3.1 (7)
    object : (above : Shape) -> Names (above ++ s) -> Subtype -> List String -> Refused (made (above ++ s))
    object above names is []              = declarations put late above names more after
    object above names is (name :: these) =
      let (ty ** (plain, empty)) = plain is.type
          rest = object (ty :: above) (settle [name] (if constant then Constant is plain Top else Variable is plain Top) (another names)) is these
      in case value of
        Just b  => valueOf names is.type b >>= \x => put (inStack plain is x) <$> rest
        Nothing => late empty <$> rest

-------------------------------------------------------------------------------------------------------------- statements: 5

||| The loops around something, each with its name, with what is on the stack where it is over, and with how much more there is here. And the same
||| for the program.
record Place (loops : List Shape) (end, s : Shape) where
  constructor MkPlace
  around : List (Maybe String, (t : Shape ** (Goal loops t, Down s t)))
  whole  : Down s end

under : {a : Ty} -> Place loops end s -> Place loops end (a :: s)
under (MkPlace around whole) = MkPlace (map (\(name, (t ** (loop, down))) => (name, (t ** (loop, Past down)))) around) (Past whole)

lifted : (above : Shape) -> Place loops end s -> Place loops end (above ++ s)
lifted []           place = place
lifted (_ :: above) place = under (lifted above place)

inLoop : {s : Shape} -> Maybe String -> Place loops end s -> Place (s :: loops) end s
inLoop name (MkPlace around whole) =
  MkPlace ((name, (s ** (Nearest, Here))) :: map (\(name, (t ** (loop, down))) => (name, (t ** (Further loop, down)))) around) whole

mutual
  ||| The names of loops, with True, and of blocks. With `deep` also those in a block, which are declared there.
  labels : (deep : Bool) -> List Does -> List (String, Bool)
  labels deep []                        = []
  labels deep (Loop who _ body :: more) = maybe id (\name => ((name, True) ::)) who (labels deep body) ++ labels deep more
  labels deep (Block who _ body :: more) = maybe id (\name => ((name, False) ::)) who (if deep then labels deep body else []) ++ labels deep more
  labels deep (If arms body :: more)    = inArms deep arms ++ labels deep body ++ labels deep more
  labels deep (Case _ whens :: more)    = inWhens deep whens ++ labels deep more
  labels deep (_ :: more)               = labels deep more

  inArms : (deep : Bool) -> List (Raw, List Does) -> List (String, Bool)
  inArms deep []                  = []
  inArms deep ((_, body) :: more) = labels deep body ++ inArms deep more

  inWhens : (deep : Bool) -> List (Maybe (List Raw), List Does) -> List (String, Bool)
  inWhens deep []                  = []
  inWhens deep ((_, body) :: more) = labels deep body ++ inWhens deep more

||| The names of loops and blocks are declared where the block that they are in begins: 5.1
named' : Names s -> List Does -> Refused (Names s)
named' names all = foldlM (\names, (name, loop) => declare names name (Labels loop)) names (labels False all)

||| Whether what a loop or a block is called still means it where it stands. In a loop whose counter has the same name it doesn't: 5.1 (10)
callable : Names s -> Maybe String -> Refused ()
callable names Nothing     = Right ()
callable names (Just name) = case (mean names Nothing name (Any Nothing)).is of { Just (Labels _) => Right (); _ => Left "a name that means something else here" }

||| Every value that there can be has to be in one of the choices, and only in one: 5.4
cover : Found s -> List (Integer, Integer) -> (others : Bool) -> Refused ()
cover x choices others = do
    when (any (\(a, b) => a < low || b > high) choices) (Left "a choice that can't be")
    after <- apart low (sort choices)
    unless others (when (x.type.sort == Universal || after <= high) (Left "a value without a \"when\""))
  where
    low, high : Integer
    low  = case x.nominal of { Just is => if is.known then is.low else x.type.low; Nothing => x.type.low }
    high = case x.nominal of { Just is => if is.known then is.high else x.type.high; Nothing => x.type.high }

    ||| The first value that isn't in any of them, or if there are others, the one after the last
    apart : Integer -> List (Integer, Integer) -> Refused Integer
    apart next []                  = Right next
    apart next ((a, b) :: choices) = if a < next then Left "a value with two \"when\"" else if a > next && not others then Left "a value without a \"when\"" else apart (b + 1) choices

    unless : Bool -> Refused () -> Refused ()
    unless is other = if is then Right () else other

||| The loop with this name, or the innermost one
leaving : Names s -> Place loops end s -> Maybe String -> Refused (t : Shape ** (Goal loops t, Down s t))
leaving names place Nothing     = maybe (Left "an exit without a loop") (Right . snd) (head' place.around)
leaving names place (Just name) = resolve names (Called name) (Any Nothing) >>= \case
  Labels True => maybe (Left "an exit from a loop that isn't around it") (Right . snd) (find ((== Just name) . fst) place.around)
  _           => Left "an exit from something else"

mutual
  statements : {s : Shape} -> Names s -> Place loops end s -> List Does -> Refused (List (Statement loops end s))
  statements names place []           = Right []
  statements names place (one :: all) = [| statement names place one :: statements names place all |]

  statement : {s : Shape} -> Names s -> Place loops end s -> Does -> Refused (Statement loops end s)
  statement names place Null         = Right (Print [] False)
  statement names place Return       = Right (Return place.whole)
  statement names place (Raise a)    = resolve names a (Any Nothing) >>= \case { Raises e => Right (Raise e); _ => Left "no exception where there has to be one" }
  statement names place (Assign a b) = resolve names a (Any Nothing) >>= \case
    Variable is AsNumber v => Assign v . inStack AsNumber is <$> valueOf names is.type b
    Variable is AsTruth  v => Assign v . inStack AsTruth is <$> valueOf names is.type b
    _                      => Left "no variable where there has to be one"
  statement names place (Call (Apply a [Arrow name b])) = call names a (Just (Just name, b))
  statement names place (Call (Apply a [b]))            = call names a (Just (Nothing, b))
  statement names place (Call (Apply a _))              = Left "a call with more than one value"
  statement names place (Call a)                        = call names a Nothing
  statement names place (If arms otherwise)             = [| If (armsOf names place arms) (statements names place otherwise) |]
  statement names place (Case a whens)                  = do
    x     <- value names (ownType names a) a
    settled names x
    whens <- whensOf names place x.type whens
    let choices = concat (mapMaybe fst whens)
        others  = any (isNothing . fst) whens
    cover x choices others
    let left   = filter (maybe True isCons . fst) whens
        tested = if x.type.sort == Counting then checked x.type.low x.type.high x else toNumber x
    Right (Case tested (mapMaybe one (fromMaybe [] (init' left))) (snd <$> last' left))
    where
      one : (Maybe (List (Integer, Integer)), List (Statement loops end s)) -> Maybe (Choice s, List (Choice s), List (Statement loops end s))
      one (Just ((a, b) :: more), body) = Just (Between a b, map (uncurry Between) more, body)
      one _                             = Nothing
  statement names place (Loop who scheme body) = callable names who *> (case scheme of
    Forever           => While Nothing <$> statements (enter names) (inLoop who place) body
    While a           => [| While (Just . toTruth <$> valueOf (enter names) truth a) (statements (enter names) (inLoop who place) body) |]
    For counter down a => do
      names        <- declare (enter names) counter Begun
      (is, ranged) <- counted names a
      let (low, high, first, last) = the (Integer, Integer, Value s Number, Value s Number) (case ranged of
            Ends a b => (a.low, b.high, checked is.type.low is.type.high a, checked is.type.low is.type.high b)
            _        => let (low, high) = fromMaybe (0, 0) (ends ranged) in (low, high, Known (N low), Known (N high)))
          once = is.known && low <= high
          wide = if down then low == lowest else high == highest
      For down once wide (if down then first else last) (if down then last else first) <$>
        statements (settle [counter] (Counter is Top) (another (another names))) (inLoop who (under (under place))) body)
  statement names place (Block who declares body) = do
    callable names who
    Block <$> declarations {made = Body loops end} Declare Late [] (enter names) declares
      (\above, names => named' names body >>= \names => Begin <$> statements names (lifted above place) body)
  statement names place (Exit who condition) =
    leaving names place who >>= \(_ ** (loop, down)) => Exit loop down <$> traverse (map toTruth . valueOf names truth) condition

  ||| A procedure, and what it takes, if there is something
  call : {s : Shape} -> Names s -> Raw -> Maybe (Maybe String, Raw) -> Refused (Statement loops end s)
  call names a taken = resolve names a AProcedure >>= \case
      Does Taps         => takes "where" >>= \b => Give (Do Tap []) . inStack AsNumber (whole side) <$> valueOf names side b
      Does Waits        => takes "ticks" >>= \b => Give (Do Wait []) . inStack AsNumber natural <$> valueOf names integer b
      Does (Puts line)  => takes "item" >>= \b => (\pieces => Print pieces line) <$> text names b
      Does EndsLine     => if isJust taken then Left "a call with a value that isn't taken" else Right (Print [] True)
      Does (Tells n (Just (what, is))) => takes what >>= \b => Give (Do Tell [n]) . inStack AsNumber is <$> valueOf names is.type b
      Does (Tells n Nothing)           => if isJust taken then Left "a call with a value that isn't taken" else Right (Give (Do Tell [n]) (Known (N 0)))
      _                 => Left "no procedure where there has to be one"
    where
      takes : String -> Refused Raw
      takes called = case taken of
        Nothing             => Left "a call without its value"
        Just (Nothing, b)   => Right b
        Just (Just name, b) => if name == called then Right b else Left "a value with another name"

  armsOf : {s : Shape} -> Names s -> Place loops end s -> List (Raw, List Does) -> Refused (List (Value s Truth, List (Statement loops end s)))
  armsOf names place []                  = Right []
  armsOf names place ((a, body) :: arms) = [| [| MkPair (toTruth <$> valueOf names truth a) (statements names place body) |] :: armsOf names place arms |]

  ||| Each `when` with the numbers of its choices. `others` is for all the rest, so it comes last.
  whensOf : {s : Shape} -> Names s -> Place loops end s -> AdaType -> List (Maybe (List Raw), List Does) ->
            Refused (List (Maybe (List (Integer, Integer)), List (Statement loops end s)))
  whensOf names place type []                            = Right []
  whensOf names place type ((Nothing, body) :: [])       = (\body => [(Nothing, body)]) <$> statements names place body
  whensOf names place type ((Nothing, _) :: _)           = Left "others before the end"
  whensOf names place type ((Just choices, body) :: more) =
    [| [| MkPair (Just . filter (uncurry (<=)) <$> traverse (choiceOf names type) choices) (statements names place body) |] :: whensOf names place type more |]

  choiceOf : {s : Shape} -> Names s -> AdaType -> Raw -> Refused (Integer, Integer)
  choiceOf names type (Narrow a b) = do
    (is, _) <- subtypeOf names False (Narrow a b)
    if fitsType is.type type then Right (is.low, is.high) else Left "a range of another type"
  choiceOf names type a            = rangeOf names type a >>= maybe (Left "a choice that isn't known") Right . ends

  ||| The counter has the type of its range, and that is Integer if this has none: 3.6 (18) and 5.5
  counted : {s : Shape} -> Names s -> Raw -> Refused (Subtype, Ranged s)
  counted names a@(Narrow _ _) = subtypeOf names True a >>= \case
    (is, Just ranged) => Right (is, ranged)
    (is, Nothing)     => Right (is, Numbers is.type is.low is.high)
  counted names a              = do
    let type = case rangedType names a of
          Just type => if type.sort == Universal then integer else type
          Nothing   => integer
        isRange = the Bool (case a of { Range _ _ => True; Tick _ "range" _ => True; _ => isJust (typeNamed names a) })
    ranged <- the (Refused (Ranged s)) (if isRange then rangeOf names type a else Left "one value where a range has to be")
    Right (case ranged of
      Ends a b => (MkSubtype type (max a.low type.low) (min b.high type.high) (isJust (ends ranged)), ranged)
      _        => let (low, high) = fromMaybe (0, 0) (ends ranged) in (MkSubtype type (max low type.low) (min high type.high) True, ranged))

------------------------------------------------------------------------------------------------------------- the program: 10

||| The program with types, or what is wrong with it. It can be one for a game that brings a package of its own.
export
check : Maybe Brought -> Source -> Refused (Whole [])
check brought (MkSource context name declares does) = do
    names <- foldlM (\names, (use, packages) => clause use names packages) (MkNames standard 0 [] [] False brought) context
    when (elem name (maybe ["whaley"] (\its => [its.package]) brought ++ ["ada", "interfaces", "system"])) (Left "a program that has the name of a package")
    names <- declare names name Itself
    let called = map fst (labels True does)
    when (length (nub called) /= length called) (Left "a name that two loops or blocks have")
    declarations {made = Whole} First Empty [] (enter names) declares
      (\above, names => named' names does >>= \names => Does <$> statements names (MkPlace [] Here) does)
