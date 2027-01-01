||| The cards of Ada's machine
|||
||| This is where they are written down. `Ada/engine/cards.h`, which the machine in C goes by, is written from here, and the types in
||| Engine.Machine go by the same list. So the two machines can't be of two minds about what a card takes and leaves.
|||
||| The names are those of L. J. Groves and W. J. Rogers, "The Design of a Virtual Machine for Ada" (1980), as far as it gives them. It
||| has no closures. The cards for these do what the machines for ML do, and beside them is what the first of these calls it: Luca Cardelli,
||| "The Functional Abstract Machine" (1983). POTSLOP/ADA-TEACHES-ADA.md has the others.
module Engine.Cards

import public Data.List
import Data.String
import Language.Reflection

%default total
%language ElabReflection

||| What can be on the stack. Whatever Ada counts is a number there: characters, days of the week, and the sides of a whale.
public export
data Ty = Number | Truth
        | Reference Ty                               -- to something in the heap, which can change
        | Closure (List Ty) (List Ty)                -- something that can be done: what it takes, and what it leaves, with the top first

||| What can go wrong
public export
data Exception = ConstraintError | ProgramError | StorageError | Burnt

public export
data Kind
  = LoadLiteral | LoadValue | StoreValue | PopStack | Swap
  | AddInteger | SubtractInteger | MultiplyInteger | DivideInteger | RemInteger | ModInteger | NegateInteger | AbsInteger
  | EqualsInteger | NotEqualsInteger | LessThanInteger | GreaterThanInteger | LessThanOrEqualsInteger | GreaterThanOrEqualsInteger
  | And | Or | Xor | Not
  | CheckRange | InInteger
  | Branch | BranchIfTrue | BranchIfFalse | Increment | Decrement | BranchGreaterThan | BranchLessThan
  | Raise
  | Subprogram | MakeClosure | LoadCaptured | LoadSelf | CallClosure | Return
  | AllocateReference | LoadIndirectValue | StoreIndirectValue
  | PutInteger | PutText | NewLine
  | Tap | Wait | Across | Height | Coins
  | Ask | Tell

||| What is written on a card beside its name
public export
data Operand
  = ALiteral                                         -- a number, or TRUE or FALSE
  | AVariable                                        -- where it is: so far up from the bottom of the frame
  | ACaptured                                        -- which of them, and the first is 0
  | ANumber
  | APlace                                           -- the card to go to
  | ASubprogram
  | ASignature                                       -- what a subprogram captures, takes and leaves
  | AnException
  | AText

||| What stands for the things on the stack in the list below. For Engine.Machine these are types of Ada's, and for C they are letters.
||| There is a number, a truth, an a and a b, which are anything, and a reference to an a. Then comes the closure that a card is about, with
||| all that this captures, takes and leaves, and then the one whose cards are being done, with all that this has to leave.
public export
data Things : Type -> Type where
  MkThings : (number, truth, a, b, reference : ty) -> (closure : ty) -> (captures, takes, leaves : List ty) ->
             (self : ty) -> (owes : List ty) -> Things ty

||| A card: its name, what is written on it, what it takes from the stack, with the top first, and what it leaves there
public export
card : {0 ty : Type} -> Things ty -> Kind -> (String, List Operand, List ty, List ty)
card (MkThings n t a b r f cs xs ys s zs) = \case
  LoadLiteral                => ("LOAD_LITERAL",                   [ALiteral],         [],      [a])
  LoadValue                  => ("LOAD_VALUE",                     [AVariable],        [],      [a])
  StoreValue                 => ("STORE_VALUE",                    [AVariable],        [a],     [])
  PopStack                   => ("POP_STACK",                      [],                 [a],     [])
  Swap                       => ("SWAP",                           [],                 [a, b],  [b, a])
  AddInteger                 => ("ADD_INTEGER",                    [],                 [n, n],  [n])
  SubtractInteger            => ("SUBTRACT_INTEGER",               [],                 [n, n],  [n])
  MultiplyInteger            => ("MULTIPLY_INTEGER",               [],                 [n, n],  [n])
  DivideInteger              => ("DIVIDE_INTEGER",                 [],                 [n, n],  [n])
  RemInteger                 => ("REM_INTEGER",                    [],                 [n, n],  [n])
  ModInteger                 => ("MOD_INTEGER",                    [],                 [n, n],  [n])
  NegateInteger              => ("NEGATE_INTEGER",                 [],                 [n],     [n])
  AbsInteger                 => ("ABS_INTEGER",                    [],                 [n],     [n])
  EqualsInteger              => ("EQUALS_INTEGER",                 [],                 [n, n],  [t])
  NotEqualsInteger           => ("NOT_EQUALS_INTEGER",             [],                 [n, n],  [t])
  LessThanInteger            => ("LESS_THAN_INTEGER",              [],                 [n, n],  [t])
  GreaterThanInteger         => ("GREATER_THAN_INTEGER",           [],                 [n, n],  [t])
  LessThanOrEqualsInteger    => ("LESS_THAN_OR_EQUALS_INTEGER",    [],                 [n, n],  [t])
  GreaterThanOrEqualsInteger => ("GREATER_THAN_OR_EQUALS_INTEGER", [],                 [n, n],  [t])
  And                        => ("AND",                            [],                 [t, t],  [t])
  Or                         => ("OR",                             [],                 [t, t],  [t])
  Xor                        => ("XOR",                            [],                 [t, t],  [t])
  Not                        => ("NOT",                            [],                 [t],     [t])
  CheckRange                 => ("CHECK_RANGE",                    [ANumber, ANumber], [n],     [n])     -- or Constraint_Error
  InInteger                  => ("IN_INTEGER",                     [ANumber, ANumber], [n],     [t])
  Branch                     => ("BRANCH",                         [APlace],           [],      [])
  BranchIfTrue               => ("BRANCH_IF_TRUE",                 [APlace],           [t],     [])
  BranchIfFalse              => ("BRANCH_IF_FALSE",                [APlace],           [t],     [])
  Increment                  => ("INCREMENT",                      [],                 [n],     [n])
  Decrement                  => ("DECREMENT",                      [],                 [n],     [n])
  BranchGreaterThan          => ("BRANCH_GREATER_THAN",            [APlace],           [n, n],  [n, n])  -- if the top one is
  BranchLessThan             => ("BRANCH_LESS_THAN",               [APlace],           [n, n],  [n, n])
  Raise                      => ("RAISE",                          [AnException],      [],      [])
  Subprogram                 => ("SUBPROGRAM",                     [ASignature],       [],      [])      -- where one begins
  MakeClosure                => ("MAKE_CLOSURE",                   [ASubprogram],      cs,      [f])     -- Closure
  LoadCaptured               => ("LOAD_CAPTURED",                  [ACaptured],        [],      [a])     -- GetGlobal
  LoadSelf                   => ("LOAD_SELF",                      [],                 [],      [s])     -- what DumClosure and RecClosure are for
  CallClosure                => ("CALL_CLOSURE",                   [],                 f :: xs, ys)      -- SaveFrame, ApplFrame, RestFrame
  Return                     => ("RETURN",                         [],                 zs,      [])      -- Return
  AllocateReference          => ("ALLOCATE_REFERENCE",             [],                 [a],     [r])     -- Ref
  LoadIndirectValue          => ("LOAD_INDIRECT_VALUE",            [],                 [r],     [a])     -- At
  StoreIndirectValue         => ("STORE_INDIRECT_VALUE",           [],                 [r, a],  [])      -- Assign
  PutInteger                 => ("PUT_INTEGER",                    [],                 [n],     [])
  PutText                    => ("PUT_TEXT",                       [AText],            [],      [])
  NewLine                    => ("NEW_LINE",                       [],                 [],      [])
  Tap                        => ("TAP",                            [],                 [n],     [])      -- 0 is left, 1 right
  Wait                       => ("WAIT",                           [],                 [n],     [])      -- 60 are a second
  Across                     => ("ACROSS",                         [],                 [],      [n])     -- where the whale is, in tiles
  Height                     => ("HEIGHT",                         [],                 [],      [n])
  Coins                      => ("COINS",                          [],                 [],      [n])     -- that are left
  Ask                        => ("ASK",                            [ANumber],          [],      [n])     -- a game of one's own: which question
  Tell                       => ("TELL",                           [ANumber],          [n],     [])      -- what it is to do, and with what

||| Whether the next card can come after this one. After these it never does.
public export
goesOn : Kind -> Bool
goesOn Branch     = False
goesOn Raise      = False
goesOn Return     = False
goesOn Subprogram = False
goesOn _          = True

public export
name : Kind -> String
name = fst . card (MkThings () () () () () () [] [] [] () [])

public export
operands : Kind -> List Operand
operands = fst . snd . card (MkThings () () () () () () [] [] [] () [])

||| What a card takes from the stack, and what it leaves there
public export
takes, leaves : {0 ty : Type} -> Things ty -> Kind -> List ty
takes  things = fst . snd . snd . card things
leaves things = snd . snd . snd . card things

public export
called : Exception -> String
called ConstraintError = "CONSTRAINT_ERROR"
called ProgramError    = "PROGRAM_ERROR"
called StorageError    = "STORAGE_ERROR"
called Burnt           = "BURNT"

||| Everything that is of a type, in the order in which it says so. Idris looks that up, so nothing can be missing.
everything : (type : Name) -> Elab (List a)
everything type = do
  names <- getCons type
  check (foldr (\one, others => `(~(IVar EmptyFC one) :: ~others)) `([]) names)

export
kinds : List Kind
kinds = %runElab everything `{Engine.Cards.Kind}

export
exceptions : List Exception
exceptions = %runElab everything `{Engine.Cards.Exception}

||| cards.h, line by line
export
header : List String
header =
    [ "/*"
    , " * The cards of Ada's machine, and what they can raise."
    , " *"
    , " * Idris has written this, from Idris/src/Engine/Cards.idr. To change something, change it there, and then: make -C Idris gen"
    , " *"
    , " *     CARD (name, what is written on it, what it takes from the stack, what it leaves there, whether the next card can follow)"
    , " *     RAISES (name)"
    , " *"
    , " * On a card are an L for a literal, a V for a variable, a C for something that has been captured, an N for a number, a P for a place,"
    , " * an F for a subprogram, a G for what one captures, takes and leaves, an X for an exception, and an S for a text."
    , " *"
    , " * On the stack, with the top first, N is a number, T is a truth, a and b are anything, r is a reference to an a, and f is a closure."
    , " * c stands for all that it captures, x for all that it takes, and y for all that it leaves. s is the closure whose cards are being done,"
    , " * and z is all that it has to leave."
    , " *"
    , " * Whoever includes this says before what CARD or RAISES is to be, and gets a line of that for each."
    , " */"
    , "#ifndef CARD"
    , "#define CARD(name, written, takes, leaves, follows)"
    , "#endif"
    , "#ifndef RAISES"
    , "#define RAISES(name)"
    , "#endif"
    , "" ]
    ++ map line kinds ++ [ "" ] ++ map (\e => "RAISES (" ++ called e ++ ")") exceptions ++
    [ ""
    , "#undef CARD"
    , "#undef RAISES" ]
  where
    quoted : List Char -> String
    quoted cs = "\"" ++ pack cs ++ "\""

    letter : Operand -> Char
    letter = \case
      ALiteral    => 'L'
      AVariable   => 'V'
      ACaptured   => 'C'
      ANumber     => 'N'
      APlace      => 'P'
      ASubprogram => 'F'
      ASignature  => 'G'
      AnException => 'X'
      AText       => 'S'

    line : Kind -> String
    line kind =
      let (name, written, takes, leaves) = card (MkThings 'N' 'T' 'a' 'b' 'r' 'f' ['c'] ['x'] ['y'] 's' ['z']) kind
      in "CARD (" ++ padRight 32 ' ' (name ++ ",") ++ padRight 6 ' ' (quoted (map letter written) ++ ",")
         ++ padRight 6 ' ' (quoted takes ++ ",") ++ padRight 6 ' ' (quoted leaves ++ ",") ++ (if goesOn kind then "1)" else "0)")
