||| Ada's machine as Idris has it: writes the list of the cards for C, goes through the same programs as the machine in C, and translates the
||| same programs in Ada
module Engine.Main

import Data.IORef
import Data.Maybe
import Data.String
import Engine.Check
import Engine.Grammar
import Engine.Look
import Engine.Machine
import Engine.Punch
import Engine.Tree
import System
import System.File

%default covering

--------------------------------------------------------------------------------------------------- cards in a line each

||| A text in quotes, in which a quote is there twice
quoted : List Char -> Maybe String
quoted ('"' :: cs) = go [] cs
  where
    go : List Char -> List Char -> Maybe String
    go text ['"']              = Just (pack (reverse text))
    go text ('"' :: '"' :: cs) = go ('"' :: text) cs
    go text ('"' :: _)         = Nothing
    go text (c :: cs)          = go (c :: text) cs
    go _    []                 = Nothing
quoted _           = Nothing

||| Things on a stack: N, T, ^N, or (N T -> N), from the first one to the last, which is on top. The rest is what comes after them.
things : (stack : Shape) -> List Char -> Maybe (Shape, List Char)
thing  : List Char -> Maybe (Ty, List Char)

things stack (' ' :: cs) = things stack cs
things stack cs          = case thing cs of
  Just (a, cs) => things (a :: stack) cs
  Nothing      => Just (stack, cs)

thing ('N' :: cs) = Just (Number, cs)
thing ('T' :: cs) = Just (Truth, cs)
thing ('^' :: cs) = mapFst Reference <$> thing cs
thing ('(' :: cs) = do
  (takes, '-' :: '>' :: cs) <- things [] cs | _ => Nothing
  (leaves, ')' :: cs)       <- things [] cs | _ => Nothing
  Just (Closure takes leaves, cs)
thing _           = Nothing

||| What a subprogram captures, takes and leaves: [^N] N -> T
signature : List Char -> Maybe Signature
signature ('[' :: cs) = do
  (captures, ']' :: cs)     <- things [] cs | _ => Nothing
  (takes, '-' :: '>' :: cs) <- things [] cs | _ => Nothing
  (leaves, [])              <- things [] cs | _ => Nothing
  Just (MkSignature captures takes leaves)
signature cs          = signature ('[' :: ']' :: cs)

||| What is after the name of a card. The machine in C writes it like this, with a blank between two things.
readOperands : (ops : List Operand) -> (line : String) -> Maybe (All Raw ops)
readOperands []                  ""   = Just []
readOperands []                  _    = Nothing
readOperands (AText :: ops)      line = [| quoted (unpack line) :: readOperands ops "" |]
readOperands (ASignature :: ops) line = [| signature (unpack line) :: readOperands ops "" |]
readOperands (op :: ops)         line = let (word, rest) = break (== ' ') line in [| one op word :: readOperands ops (ltrim rest) |]
  where
    number : String -> Maybe Integer
    number word = parseInteger word >>= \n => toMaybe (fits n) n

    one : (op : Operand) -> String -> Maybe (Raw op)
    one ALiteral    "TRUE"  = Just (_ ** T True)
    one ALiteral    "FALSE" = Just (_ ** T False)
    one ALiteral    word    = (\n => (_ ** N n)) <$> number word
    one AVariable   word    = parsePositive word
    one ACaptured   word    = parsePositive word
    one ANumber     word    = number word
    one APlace      word    = parsePositive word
    one ASubprogram word    = parsePositive word
    one AnException word    = find (\e => called e == word) exceptions
    one _           _       = Nothing

readCard : (line : String) -> Maybe RawCard
readCard line = do
  let (word, rest) = break (== ' ') line
  kind <- find (\kind => name kind == word) kinds
  MkRaw kind <$> readOperands (operands kind) (ltrim rest)

readCards : List String -> Maybe (List RawCard)
readCards = traverse readCard

||| The cards up to the next SUBPROGRAM, and the subprograms from there on
sections : List RawCard -> (List RawCard, List RawBody)
sections []                                  = ([], [])
sections (MkRaw Subprogram [mine] :: cards)  = let (its, others) = sections cards in ([], MkRawBody mine its :: others)
sections (card :: cards)                     = mapFst (card ::) (sections cards)

----------------------------------------------------------------------------------------------------- a game to try it on

||| There is no whale in this one, only what a program can get to know of it. A tap on the left lifts it by three tiles and takes it to
||| the right by one. One on the right lifts it by two, and takes it to the left by one, and to a coin. In half a second it sinks by one.
||| There is a flame at the twentieth tile, and one for whoever waits too long. Asked for, it says the way, whether it is high up, and how
||| high. Told something, it goes a tile to the right or to the left, comes down, or pays coins. Ada/engine/tests/same.c has the same.
pretend : IORef (Integer, Integer, Integer) -> Game IO
pretend whale = MkGame put tap wait (fst <$> readIORef whale) (fst . snd <$> readIORef whale) (snd . snd <$> readIORef whale) answer tell
  where
    put : String -> IO ()
    put "\n" = putStrLn "  ends the line"
    put text = putStrLn ("  puts " ++ text)

    tap : Integer -> IO (Maybe Exception)
    tap side = do
      putStrLn ("  taps " ++ show side)
      (across, up, coins) <- readIORef whale
      let new = if side == 0 then up + 3 else up + 2
      writeIORef whale (if side == 0 then (across + 1, new, coins) else (across - 1, new, max 0 (coins - 1)))
      pure (toMaybe (new >= 20) Burnt)

    wait : Integer -> IO (Maybe Exception)
    wait ticks = do
      putStrLn ("  waits " ++ show ticks)
      modifyIORef whale (mapSnd (mapFst (\up => max 0 (up - ticks `div` 30))))
      pure (toMaybe (ticks > 1000) Burnt)

    answer : Integer -> IO (Either Exception Integer)
    answer which = do
      putStrLn ("  is asked " ++ show which)
      (across, up, _) <- readIORef whale
      pure (case which of
        0 => Right (across `mod` 2)
        1 => Right (if up > 4 then 1 else 0)
        2 => Right up
        _ => Left ProgramError)

    tell : Integer -> Integer -> IO (Maybe Exception)
    tell which what = do
      putStrLn ("  is told " ++ show which ++ " " ++ show what)
      (across, up, coins) <- readIORef whale
      case which of
        0 => Nothing <$ writeIORef whale (if what == 0 then across + 1 else across - 1, up, coins)
        1 => Nothing <$ writeIORef whale (across, 0, coins)
        2 => if what > coins then pure (Just Burnt) else Nothing <$ writeIORef whale (across, up, coins - what)
        _ => pure (Just ProgramError)

||| Runs a program, and says what is on the stack after every card, and how it has ended.
runs : Limits -> List String -> IO ()
runs limits lines = do
    let Just cards    = readCards lines | Nothing => putStrLn "a card that can't be read"
    let (own, others) = sections cards
    let Right program = look own others | Left (which, n) => putStrLn "refused at \{show which}.\{show n}"
    let card          = \which, n => "\{show which}.\{show n} " ++
          maybe "" (name . kind) (getAt n =<< getAt which (own :: map (\raw => raw.cards) others))
    whale         <- newIORef (1, 3, 5)
    (ended, left) <- run (pretend whale) (\which, n, stack => putStrLn (unwords (card which n :: stack))) limits program
    putStrLn $ (case ended of
      Done               => "done"
      Uncaught e which n => called e ++ " at " ++ card which n
      OutOfSteam         => "out of steam") ++ ", " ++ show left ++ " left"

||| Programs come one after the other: "program" with what each may use of the steam, the heap and the calls, and then its cards.
programs : (limits : Maybe Limits) -> (cards : List String) -> IO ()
programs limits cards = do
    line <- getLine
    let done = traverse_ (\limits => runs limits (reverse cards)) limits
    if !(fEOF stdin) && line == "" then done else case words line of
      ["program", steam, heap, calls] =>
        done *> putStrLn line *> programs [| MkLimits (parsePositive steam) (parsePositive heap) (parsePositive calls) |] []
      _                               => programs limits (line :: cards)

--------------------------------------------------------------------------------------------------------- the translator

||| From a program in Ada to one for the machine, whose type says that every card finds what it takes. Or what is wrong with it.
translate : Maybe Brought -> String -> Refused Program
translate brought text = grown text >>= check brought >>= mapFst (const "a variable that may have no value yet") . punch

||| The package that the game above brings along
errand : Brought
errand = MkBrought "errand"
  [("ways", ["east", "west"]), ("places", ["here", "there", "west"])]
  [("way", "ways"), ("high", "boolean"), ("steps", "natural")]
  [("go", Just ("to", "ways")), ("land", Nothing), ("pay", Just ("coins", "positive"))]

||| What is on a card
onCard : (ops : List Operand) -> All (Written signatures places captured a other rest after) ops -> List String
onCard []                  []             = []
onCard (ALiteral :: ops)   (N n :: xs)    = show n :: onCard ops xs
onCard (ALiteral :: ops)   (T t :: xs)    = (if t then "TRUE" else "FALSE") :: onCard ops xs
onCard (AVariable :: ops)  ((n ** _) :: xs) = show n :: onCard ops xs
onCard (ACaptured :: ops)  ((n ** _) :: xs) = show n :: onCard ops xs
onCard (ANumber :: ops)    (n :: xs)      = show n :: onCard ops xs
onCard (APlace :: ops)     ((n ** _) :: xs) = show n :: onCard ops xs
onCard (ASubprogram :: ops) ((n ** _) :: xs) = show n :: onCard ops xs
onCard (ASignature :: _)   (no :: _)      = void no
onCard (AnException :: ops) (e :: xs)     = called e :: onCard ops xs
onCard (AText :: ops)      (text :: xs)   = pack ('"' :: concatMap (\c => if c == '"' then ['"', '"'] else [c]) (unpack text) ++ ['"']) :: onCard ops xs

cardsOf : Code signatures mine places here -> List String
cardsOf []                  = []
cardsOf (Do kind on :: code) = unwords (name kind :: onCard (operands kind) on) :: cardsOf code

||| The cards of a program that has no others in it
write : Program -> IO ()
write (MkProgram _ (MkBody code :: _)) = traverse_ putStrLn (cardsOf code)

||| The programs in Ada come one after the other: "ada" with how many lines it has, and then these. With "errand" it is one that has the
||| package above. The machine in C writes them, and goes through them in the same way: Ada/engine/tests/same.c.
translations : (n : Nat) -> IO ()
translations n = do
    line <- getLine
    let [which, many] = words line | _ => pure ()
    lines <- traverse (const getLine) (replicate (fromMaybe 0 (parsePositive many)) ())
    putStrLn "program \{show n}"
    either (const (putStrLn "refused")) write (translate (toMaybe (which == "errand") errand) (unlines lines))
    translations (S n)

||| One program, and what is wrong with it if something is
translateFile : String -> IO ()
translateFile path = do
  Right text <- readFile path | Left e => die (path ++ ": " ++ show e)
  either (\why => die (path ++ ": " ++ why ++ ".")) write (translate Nothing text)

main : IO ()
main = getArgs >>= \case
  [_, "header"]          => traverse_ putStrLn header
  [_, "programs"]        => programs Nothing []
  [_, "translate"]       => translations 1
  [_, "translate", path] => translateFile path
  _                      => die "usage: ada-engine-idris header | programs < PROGRAMS | translate < SOURCES | translate PROGRAM.adb"
