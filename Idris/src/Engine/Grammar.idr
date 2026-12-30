||| The words of a program in Ada, and the tree that they make
|||
||| This takes the same part of Ada as Ada/engine/ada_scan.c and ada_parse.c, and goes by the same clauses of the Reference Manual: 2 for the words,
||| 3.1, 4.4, 5.1 and 10.1.1 for the rest. The names in it can stand for anything still.
module Engine.Grammar

import Data.List
import Data.Maybe
import Data.String
import Engine.Machine

%default total

||| What is wrong with a program, in a few words. The translator in C has the better ones, and the place.
public export
Refused : Type -> Type
Refused = Either String

------------------------------------------------------------------------------------------------------------------- words

||| Capitals don't matter in a name, so there are none.
public export
data Word = Name String | Number Integer | Text String | Sign String        -- a reserved word is a sign, too

reserved : List String
reserved = words """
  abort abs abstract accept access aliased all and array at begin body case constant declare delay delta digits do else elsif end entry
  exception exit for function generic goto if in interface is limited loop mod new not null of or others out overriding package parallel
  pragma private procedure protected raise range record rem renames requeue return reverse select separate some subtype synchronized tagged
  task terminate then type until use when while with xor
  """

letter, digit, endsLine : Char -> Bool
letter c   = ('a' <= c && c <= 'z') || ('A' <= c && c <= 'Z')
digit c    = '0' <= c && c <= '9'
endsLine c = elem c ['\n', '\r', '\v', '\f']

||| A _ stands between two of them.
digits : List Char -> (List Char, List Char)
digits ('_' :: cs@(c :: _)) = if digit c then digits cs else ([], '_' :: cs)
digits (c :: cs)            = if digit c then mapFst (c ::) (digits cs) else ([], c :: cs)
digits []                   = ([], [])

number : List Char -> Integer
number = foldl (\n, c => n * 10 + cast (ord c - ord '0')) 0

||| 10, 1_000 or 1E3
aNumber : List Char -> Refused (Integer, List Char)
aNumber cs = do
    let (these, rest) = digits cs
        (tens, rest)  = exponent rest
        n             = number these * product (replicate (cast (min tens 100)) 10)
    case rest of
      '#' :: _      => Left "a number with a #"
      '.' :: c :: _ => when (digit c) (Left "a number with a point")
      c :: _        => when (letter c || c == '_') (Left "neither a number nor a name")
      []            => Right ()
    if fits n then Right (n, rest) else Left "a number that is too large"
  where
    exponent : List Char -> (Integer, List Char)
    exponent all@(e :: '+' :: c :: cs) = if toLower e == 'e' && digit c then mapFst number (digits (c :: cs)) else (0, all)
    exponent all@(e :: c :: cs)        = if toLower e == 'e' && digit c then mapFst number (digits (c :: cs)) else (0, all)
    exponent all                       = (0, all)

||| What is up to the next quote. A quote in a text is there twice.
aText : List Char -> List Char -> Refused (String, List Char)
aText so ('"' :: '"' :: cs) = aText ('"' :: so) cs
aText so ('"' :: cs)        = Right (pack (reverse so), cs)
aText so (c :: cs)          = if c < ' ' || c == '\DEL' then Left "a text with a sign that nobody can see" else aText (c :: so) cs
aText _  []                 = Left "a text without an end"

aName : List Char -> Refused Word
aName cs = if isInfixOf "__" name || isSuffixOf "_" name then Left "a _ that isn't between two letters"
           else Right (if elem name reserved then Sign name else Name name)
  where
    name : String
    name = toLower (pack cs)

||| `n` is how many signs there are at most.
wordsIn : (n : Nat) -> List Char -> Refused (List Word)
wordsIn _     []                 = Right []
wordsIn Z     _                  = Left "more than there is"
wordsIn (S n) ('-' :: '-' :: cs) = wordsIn n (dropWhile (not . endsLine) cs)
wordsIn (S n) ('"' :: cs)        = aText [] cs >>= \(text, cs) => (Text text ::) <$> wordsIn n cs
wordsIn (S n) (c :: cs)          =
  if c == ' ' || c == '\t' || endsLine c then wordsIn n cs
  else if letter c then let (name, rest) = span (\c => letter c || digit c || c == '_') (c :: cs) in [| aName name :: wordsIn n rest |]
  else if digit c  then aNumber (c :: cs) >>= \(it, rest) => (Number it ::) <$> wordsIn n rest
  else case cs of
    d :: more => if elem (pack [c, d]) [":=", "=>", "..", "/=", "<=", ">=", "**", "<<"] then (Sign (pack [c, d]) ::) <$> wordsIn n more else single
    []        => single
  where
    single : Refused (List Word)
    single = if elem c (unpack ";:,.'()=<>+-*/&|") then (Sign (singleton c) ::) <$> wordsIn n cs else Left "a sign that isn't in this part of Ada"

------------------------------------------------------------------------------------------------------------------ the tree

public export
data Raw
  = Figure Integer | Quoted String | Called String
  | Dot Raw String                                   -- a.name
  | Tick Raw String (List Raw)                       -- a'name (b)
  | Apply Raw (List Raw)                             -- a (b, ...)
  | Qualified Raw (List Raw)                         -- a'(b)
  | Arrow String Raw                                 -- name => a
  | Brackets Raw
  | Unary String Raw | Binary String Raw Raw
  | Short Bool Raw Raw                               -- a and then b, and with True: a or else b
  | Within Bool Raw (List Raw)                       -- a in b | ..., and with False: a not in
  | IfThen Raw Raw (Maybe Raw)                       -- if a then b else c, as a value
  | Range Raw Raw                                    -- a .. b
  | Narrow Raw Raw                                   -- a range b

public export
data Scheme = Forever | While Raw | For String Bool Raw        -- with True: in reverse

mutual
  public export
  data Does
    = Null | Return | Assign Raw Raw | Call Raw | Raise Raw
    | If (List (Raw, List Does)) (List Does)
    | Case Raw (List (Maybe (List Raw), List Does))  -- Nothing: others
    | Loop (Maybe String) Scheme (List Does)
    | Block (Maybe String) (List Declared) (List Does)
    | Exit (Maybe String) (Maybe Raw)

  public export
  data Declared
    = Object (List String) Bool (Maybe Raw) (Maybe Raw)        -- a, ... : [constant] b := c
    | Listed Nat String (List String) | Counted Nat String Raw -- types, each with a number of its own
    | Subtype String Raw
    | Use (List Raw)

public export
record Source where
  constructor MkSource
  context  : List (Bool, List Raw)                   -- with, or with True: use
  name     : String
  declares : List Declared
  does     : List Does

--------------------------------------------------------------------------------------------------------- how it is read

||| Takes some of the words, and leaves the others.
record Reader a where
  constructor Reads
  read : List Word -> Refused (a, List Word)

Functor Reader where
  map f (Reads r) = Reads (map (mapFst f) . r)

Applicative Reader where
  pure x = Reads (\ws => Right (x, ws))
  Reads f <*> Reads r = Reads (\ws => f ws >>= \(g, ws) => mapFst g <$> r ws)

Monad Reader where
  Reads r >>= f = Reads (\ws => r ws >>= \(x, ws) => read (f x) ws)

refuse : String -> Reader a
refuse why = Reads (const (Left why))

||| The next word, which stays
next : Reader (Maybe Word)
next = Reads (\ws => Right (head' ws, ws))

||| Whether the next word is this one. Then it is taken.
accept : String -> Reader Bool
accept sign = Reads $ \case
  ws@(Sign s :: more) => Right (if s == sign then (True, more) else (False, ws))
  ws                  => Right (False, ws)

isHere : String -> Reader Bool
isHere sign = (\case { Just (Sign s) => s == sign; _ => False }) <$> next

||| The first of these signs that is here, if it is one of them
oneOf : List String -> Reader (Maybe String)
oneOf signs = Reads $ \case
  ws@(Sign s :: more) => Right (if elem s signs then (Just s, more) else (Nothing, ws))
  ws                  => Right (Nothing, ws)

expect : String -> Reader ()
expect sign = accept sign >>= \is => if is then pure () else refuse ("no \{sign} where there has to be one")

aNameHere : Reader String
aNameHere = Reads $ \case
  Name name :: ws => Right (name, ws)
  _               => Left "no name where there has to be one"

||| How many words there are still, which is a number that no other place has
place : Reader Nat
place = Reads (\ws => Right (length ws, ws))

||| One, and another after each of these signs
separated : (n : Nat) -> (sign : String) -> Reader a -> Reader (List a)
separated n sign one = one >>= more n
  where
    more : Nat -> a -> Reader (List a)
    more Z     _ = refuse "too long"
    more (S n) x = accept sign >>= \is => if is then (x ::) <$> (one >>= more n) else pure [x]

names : Nat -> Reader (List String)
names n = separated n "," aNameHere

comparing : List String
comparing = ["=", "/=", "<", "<=", ">", ">="]

----------------------------------------------------------------------------------------------------------- values: 4.4

-- `n` gets less with every bracket and every operator, so all of this comes to an end.
mutual
  export
  expression : (n : Nat) -> Reader Raw
  expression n = relation n >>= joined n Nothing

  ||| and, or, xor, and then, or else. Only the same can follow one another without brackets.
  joined : (n : Nat) -> Maybe (String, Bool) -> Raw -> Reader Raw
  joined Z     _    _ = refuse "too deep"
  joined (S n) last a = oneOf ["and", "or", "xor"] >>= \case
    Nothing   => pure a
    Just sign => do
      short <- if sign == "and" then accept "then" else if sign == "or" then accept "else" else pure False
      if maybe False (/= (sign, short)) last then refuse "two that need brackets" else do
        b <- relation n
        joined n (Just (sign, short)) (if short then Short (sign == "or") a b else Binary sign a b)

  relation : (n : Nat) -> Reader Raw
  relation n = do
    a    <- simple n
    sign <- oneOf (["in", "not"] ++ comparing)
    case sign of
      Nothing    => pure a
      Just "in"  => Within True a <$> separated n "|" (range n)
      Just "not" => expect "in" *> (Within False a <$> separated n "|" (range n))
      Just sign  => Binary sign a <$> simple n

  ||| low .. high, or something else that has a range
  range : (n : Nat) -> Reader Raw
  range n = do
    a  <- simple n
    is <- accept ".."
    if is then Range a <$> simple n else pure a

  ||| A sign at the beginning is for all of the first term.
  simple : (n : Nat) -> Reader Raw
  simple n = oneOf ["+", "-"] >>= \case
    Nothing   => term n >>= sums n
    Just sign => term n >>= sums n . Unary sign

  sums, products : (n : Nat) -> Raw -> Reader Raw
  sums Z _         = refuse "too deep"
  sums (S n) a     = oneOf ["+", "-", "&"] >>= maybe (pure a) (\sign => term n >>= sums n . Binary sign a)
  products Z _     = refuse "too deep"
  products (S n) a = oneOf ["*", "/", "mod", "rem"] >>= maybe (pure a) (\sign => factor n >>= products n . Binary sign a)

  term : (n : Nat) -> Reader Raw
  term n = factor n >>= products n

  factor : (n : Nat) -> Reader Raw
  factor n = oneOf ["abs", "not"] >>= \case
    Just sign => Unary sign <$> primary n
    Nothing   => do
      a  <- primary n
      is <- accept "**"
      if is then Binary "**" a <$> primary n else pure a

  primary : (n : Nat) -> Reader Raw
  primary Z     = refuse "too deep"
  primary (S n) = next >>= \case
    Just (Number x) => Figure x <$ skip
    Just (Text x)   => Quoted x <$ skip
    Just (Name _)   => name n
    Just (Sign "(") => skip *> (Brackets <$> inBrackets n) <* expect ")"
    _               => refuse "no value where there has to be one"
    where
      skip : Reader ()
      skip = Reads (Right . ((),) . drop 1)

  ||| A value, or an `if`, which needs brackets around it, but not more than these
  inBrackets : (n : Nat) -> Reader Raw
  inBrackets n = accept "if" >>= \is => if is then choice n else expression n

  choice : (n : Nat) -> Reader Raw
  choice Z     = refuse "too deep"
  choice (S n) = do
    a <- expression n
    b <- expect "then" *> expression n
    IfThen a b <$> (oneOf ["elsif", "else"] >>= \case
      Nothing     => pure Nothing
      Just "else" => Just <$> expression n
      Just _      => Just <$> choice n)

  ||| A name, and whatever is behind it: .name, 'attribute, '(value) or (values). 4.1
  export
  name : (n : Nat) -> Reader Raw
  name n = aNameHere >>= behind n . Called

  behind : (n : Nat) -> Raw -> Reader Raw
  behind Z     _ = refuse "too deep"
  behind (S n) a = oneOf [".", "'", "("] >>= \case
    Nothing  => pure a
    Just "." => aNameHere >>= behind n . Dot a
    Just "(" => arguments n >>= behind n . Apply a
    Just _   => accept "(" >>= \is => if is then arguments n >>= behind n . Qualified a else do
      ranged    <- accept "range"
      attribute <- if ranged then pure "range" else aNameHere
      taking    <- accept "("
      (if taking then arguments n else pure []) >>= behind n . Tick a attribute

  arguments : (n : Nat) -> Reader (List Raw)
  arguments n = separated n "," (Reads $ \case
    Name name :: Sign "=>" :: ws => mapFst (Arrow name) <$> read (expression n) ws
    ws                           => read (inBrackets n) ws) <* expect ")"

||| As for a loop, or in the choices of a case: there can be a type before the range, too. 3.6.1
ranged : (n : Nat) -> Reader Raw
ranged n = range n >>= \a => accept "range" >>= \is => if is then Narrow a <$> range n else pure a

----------------------------------------------------------------------------------------------------- declarations: 3.1

subtype : (n : Nat) -> Reader Raw
subtype n = name n >>= \a => accept "range" >>= \is => if is then Narrow a <$> range n else pure a

object : (n : Nat) -> Reader Declared
object n = do
  these    <- names n
  constant <- expect ":" *> accept "constant"
  untyped  <- isHere ":="
  type     <- if constant && untyped then pure Nothing else Just <$> subtype n
  valued   <- accept ":="
  value    <- if valued then Just <$> expression n else pure Nothing
  Object these constant type value <$ expect ";"

type : (n : Nat) -> Reader Declared
type n = do
  which <- place
  this  <- aNameHere <* expect "is"
  lists <- accept "("
  (if lists then Listed which this <$> (names n <* expect ")") else expect "range" *> (Counted which this <$> range n)) <* expect ";"

declarations : (n : Nat) -> Reader (List Declared)
declarations Z     = refuse "too long"
declarations (S n) = next >>= \case
  Just (Name _)         => [| object n :: declarations n |]
  Just (Sign "type")    => expect "type" *> [| type n :: declarations n |]
  Just (Sign "subtype") => expect "subtype" *> [| (Subtype <$> (aNameHere <* expect "is") <*> (subtype n <* expect ";")) :: declarations n |]
  Just (Sign "use")     => expect "use" *> [| (Use <$> (separated n "," (name n) <* expect ";")) :: declarations n |]
  _                     => pure []

------------------------------------------------------------------------------------------------------- statements: 5.1

||| What has a name has it at its end as well, and what has none hasn't.
endName : Maybe String -> Reader ()
endName Nothing     = pure ()
endName (Just name) = aNameHere >>= \is => if is == name then pure () else refuse "another name at the end"

mutual
  ||| As many as there are until a word comes that belongs to what is around them, and at least one
  statements : (n : Nat) -> Reader (List Does)
  statements n = statement n >>= more n

  more : (n : Nat) -> Does -> Reader (List Does)
  more Z     _   = refuse "too long"
  more (S n) one = next >>= \case
    Nothing       => pure [one]
    Just (Sign s) => if elem s ["end", "else", "elsif", "when"] then pure [one] else (one ::) <$> (statement n >>= more n)
    _             => (one ::) <$> (statement n >>= more n)

  statement : (n : Nat) -> Reader Does
  statement Z     = refuse "too deep"
  statement (S n) = Reads $ \case
    Name a :: Sign ":" :: ws => read (named n (Just a)) ws
    ws@(Name _ :: _)         => read (named' n) ws
    ws                       => read (named n Nothing) ws

  ||| An assignment, or a call
  named' : (n : Nat) -> Reader Does
  named' n = do
    a  <- name n
    is <- accept ":="
    (if is then Assign a <$> expression n else pure (Call a)) <* expect ";"

  ||| A loop or a block, which can have a name, or any other statement, which can't
  named : (n : Nat) -> Maybe String -> Reader Does
  named n who = oneOf ["loop", "while", "for", "declare", "begin", "if", "case", "exit", "null", "return", "raise"] >>= \case
    Just "loop"    => Loop who Forever <$> body
    Just "while"   => [| Loop (pure who) (While <$> (expression n <* expect "loop")) body |]
    Just "for"     => do
      counter <- aNameHere <* expect "in"
      reverse <- accept "reverse"
      range   <- ranged n <* expect "loop"
      Loop who (For counter reverse range) <$> body
    Just "declare" => [| Block (pure who) (declarations n <* expect "begin") block |]
    Just "begin"   => Block who [] <$> block
    Just other     => if isJust who then refuse "a name for what can't have one" else plain other
    Nothing        => refuse "no statement where there has to be one"
    where
      body, block : Reader (List Does)
      body  = statements n <* expect "end" <* expect "loop" <* endName who <* expect ";"
      block = statements n <* expect "end" <* endName who <* expect ";"

      plain : String -> Reader Does
      plain "if"     = [| If (arms n) (accept "else" >>= \is => if is then statements n else pure []) |] <* expect "end" <* expect "if" <* expect ";"
      plain "case"   = [| Case (expression n <* expect "is" <* expect "when") (whens n) |] <* expect "end" <* expect "case" <* expect ";"
      plain "exit"   = do
        loop <- Reads $ \case { Name a :: ws => Right (Just a, ws); ws => Right (Nothing, ws) }
        is   <- accept "when"
        (Exit loop <$> if is then Just <$> expression n else pure Nothing) <* expect ";"
      plain "null"   = Null <$ expect ";"
      plain "return" = Return <$ expect ";"
      plain _        = Raise <$> name n <* expect ";"

  arms : (n : Nat) -> Reader (List (Raw, List Does))
  arms Z     = refuse "too long"
  arms (S n) = do
    arm <- [| MkPair (expression n <* expect "then") (statements n) |]
    is  <- accept "elsif"
    if is then (arm ::) <$> arms n else pure [arm]

  whens : (n : Nat) -> Reader (List (Maybe (List Raw), List Does))
  whens Z     = refuse "too long"
  whens (S n) = do
    others  <- accept "others"
    choices <- if others then pure Nothing else Just <$> separated n "|" (ranged n)
    body    <- expect "=>" *> statements n
    is      <- accept "when"
    if is then ((choices, body) ::) <$> whens n else pure [(choices, body)]

---------------------------------------------------------------------------------------------------- the program: 10.1.1

clauses : (n : Nat) -> Reader (List (Bool, List Raw))
clauses Z     = refuse "too long"
clauses (S n) = oneOf ["with", "use"] >>= maybe (pure []) (\which => [| ((which == "use",) <$> (separated n "," (name n) <* expect ";")) :: clauses n |])

program : (n : Nat) -> Reader Source
program n = do
  context  <- clauses n
  name     <- expect "procedure" *> aNameHere <* expect "is"
  declared <- declarations n <* expect "begin"
  does     <- statements n <* expect "end"
  Reads $ \case
    Name a :: ws => if a == name then Right ((), ws) else Left "another name at the end"
    ws           => Right ((), ws)
  expect ";"
  Nothing <- next | _ => refuse "more after the program"
  pure (MkSource context name declared does)

||| The tree of a program, if it is one
export
grown : String -> Refused Source
grown text = do
  let signs = unpack text
  words <- wordsIn (length signs) signs
  fst <$> read (program (length words + 2)) words
