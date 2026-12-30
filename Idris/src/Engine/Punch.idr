||| The translator's last step: cards for a program whose names and types have been found out
|||
||| Ada/engine/ada_punch.c does the same, and has to come to the same cards. There a test says whether these fit. Here it is the types: a value
||| leaves one thing on the stack, a statement leaves nothing, and whoever goes somewhere brings what is on the stack there. Every value of
||| Engine.Tree has cards, so there is nothing that could go wrong.
module Engine.Punch

import Engine.Tree

%default total

card : {s, t : Shape} -> ({0 places : List Shape} -> Card [Itself] Itself places s t) -> To goals s t
card one = onward (One one)

nothing : To goals s s
nothing = onward None

||| These cards, or none
provided : Bool -> Lazy (To goals s s) -> To goals s s
provided is cards = if is then force cards else nothing

literal : {s : Shape} -> {a : Ty} -> Literal a -> To goals s (a :: s)
literal x = card (Do LoadLiteral [x])

pop : {s : Shape} -> {a : Ty} -> To goals (a :: s) s
pop = card (Do PopStack [])

||| The same variable when there is more on the stack
lift : (above : Shape) -> Var s a -> Var (above ++ s) a
lift []           v = v
lift (_ :: above) v = Under (lift above v)

------------------------------------------------------------------------------------------------------------------ values

parameters {s : Shape}

  mutual
    ||| Leaves a value on the stack. `above` is what is there already of the same statement.
    value : (above : Shape) -> {a : Ty} -> Value s a -> To goals (above ++ s) (a :: above ++ s)
    value above (Known x)               = literal x
    value above (Get v)                 = onward (Load (lift above v))
    value above (Ask step)              = card step
    value above (With step x)           = value above x >> card step
    value above (Both {a} step x y)     = value above x >> value (a :: above) y >> card step
    value above (Opposite x)            = value above x >> card (Do Not [])
    value above (Short over x y)        = ahead (ahead (jump above x over Nearest >> value above y >> done) >> literal (T over))
    value above (Choose condition x y)  = ahead (ahead (jump above condition False Nearest >> value above x >> done) >> value above y)
    value above (Among x choice [])     = value above x >> alone above choice >> card (Do Swap []) >> pop
    value above (Among x choice others) = value above x >> ahead (ahead (tests above choice others) >> literal (T True)) >> card (Do Swap []) >> pop

    ||| Goes to the end of what this is in
    done : {t : Shape} -> To (other :: t :: goals) t u
    done = over (Go (Further Nearest))

    ||| Goes to a place if a condition is `this`, and on if it isn't
    jump : (above : Shape) -> Value s Truth -> (this : Bool) -> Goal goals (above ++ s) -> To goals (above ++ s) (above ++ s)
    jump above (Known (T x))    this goal = if x == this then over (Go goal) else nothing
    jump above (Opposite x)     this goal = jump above x (not this) goal
    jump above (Short over x y) this goal =
      if over == this then jump above x this goal >> jump above y this goal
                      else ahead (jump above x over Nearest >> jump above y this (Further goal))
    jump above x                this goal = value above x >> onward (GoIf this goal)

    ||| Whether the number on top is one of these
    alone : (above : Shape) -> Choice s -> To goals (Number :: above ++ s) (Truth :: Number :: above ++ s)
    alone above (Between low high) =
      if low > high then literal (T False) else onward (Load Top) >>
      (if low == high then literal (N low) >> card (Do EqualsInteger []) else card (Do InInteger [low, high]))
    alone above (Within low high)  =
      onward (Load Top) >> value (Number :: Number :: above) low >> card (Do GreaterThanOrEqualsInteger []) >>
      onward (Load (Under Top)) >> value (Number :: Truth :: Number :: above) high >> card (Do LessThanOrEqualsInteger []) >> card (Do And [])
    alone above (Same x)           = onward (Load Top) >> value (Number :: Number :: above) x >> card (Do EqualsInteger [])

    ||| The first that is right is enough
    tests : (above : Shape) -> Choice s -> List (Choice s) -> To ((Number :: above ++ s) :: (Truth :: Number :: above ++ s) :: goals) (Number :: above ++ s) (Number :: above ++ s)
    tests above choice []              = alone above choice >> done
    tests above choice (next :: later) = alone above choice >> onward (GoIf True Nearest) >> tests above next later

------------------------------------------------------------------------------------------------------------------- texts

||| What is on the stack for the rest of a text. All values of it are found before anything is printed, the last one first.
held : List (Piece s) -> Shape
held []                    = []
held (Text _ :: more)      = held more
held (Figure _ :: more)    = Number :: held more
held (Named _ _ _ :: more) = Number :: held more

||| Finds them
found : {s : Shape} -> (pieces : List (Piece s)) -> To goals s (held pieces ++ s)
found []                    = nothing
found (Text _ :: more)      = found more
found (Figure x :: more)    = found more >> value (held more) x
found (Named _ _ x :: more) = found more >> value (held more) x

||| Prints the name of the number on top. The last one needs no question.
named : {s : Shape} -> Integer -> List String -> To goals (Number :: s) (Number :: s)
named _ []              = nothing
named _ [name]          = card (Do PutText [name])
named n (name :: names) = ahead $
  ahead (onward (Load Top) >> literal (N n) >> card (Do EqualsInteger []) >> onward (GoIf False Nearest) >> card (Do PutText [name]) >>
         over (Go (Further Nearest))) >>
  onward None >> named (n + 1) names

||| Prints them
said : {s : Shape} -> (pieces : List (Piece s)) -> To goals (held pieces ++ s) s
said []                            = nothing
said (Text "" :: more)             = said more
said (Text text :: more)           = card (Do PutText [text]) >> said more
said (Figure _ :: more)            = card (Do PutInteger []) >> said more
said (Named first names _ :: more) = named first names >> pop >> said more

-------------------------------------------------------------------------------------------------------------- statements

||| Where the loops around here are over, and the program
record Around (goals, loops : List Shape) (end : Shape) where
  constructor MkAround
  ends  : All (Goal goals) loops
  whole : Goal goals end

||| The same for what is inside of something with a place of its own
deeper : Around goals loops end -> Around (g :: goals) loops end
deeper (MkAround ends whole) = MkAround (mapProperty Further ends) (Further whole)

||| Goes to the end of something. The variables that aren't there any more are taken off the stack.
leave : {s : Shape} -> Down s t -> Goal goals t -> To goals s u
leave Here        goal = over (Go goal)
leave (Past down) goal = pop >> leave down goal

mutual
  statements : {s : Shape} -> Around goals loops end -> List (Statement loops end s) -> To goals s s
  statements around []           = nothing
  statements around (one :: all) = statement around one >> statements around all

  statement : {s : Shape} -> Around goals loops end -> Statement loops end s -> To goals s s
  statement around (Assign v x)              = value [] x >> onward (Store v)
  statement around (Give step x)             = value [] x >> card step
  statement around (Print pieces line)       = found pieces >> said pieces >> provided line (card (Do NewLine []))
  statement around (If arms otherwise)       = ahead (choose (deeper around) arms otherwise)
  statement around (Case x whens rest)       = ahead (value [] x >> among (deeper around) whens rest)
  statement around (While condition body)    =
    ahead (behind (maybe nothing (\x => jump [] x False (Further Nearest)) condition >> statements (loop (deeper (deeper around)) (Further Nearest)) body >>
                   over (Go Nearest)))
  statement around (For down once wide limit first body) =
    value [] limit >> value [Number] first >>
    ahead (behind (onward (GoPast (not down) once (Further Nearest)) >> statements (loop (deeper (deeper around)) (Further Nearest)) body >>
                   provided once (onward (Sooner (Further Nearest))) >>
                   provided wide (onward (Load (Under Top)) >> onward (Load (Under Top)) >> card (Do EqualsInteger []) >> onward (GoIf True (Further Nearest))) >>
                   (if down then card (Do Decrement []) else card (Do Increment [])) >> over (Go Nearest))) >>
    pop >> pop
  statement around (Block block)             = body around block
  statement around (Exit loop down Nothing)  = leave down (out loop around.ends)
  statement around (Exit loop Here (Just x)) = jump [] x True (out loop around.ends)
  statement around (Exit loop down (Just x)) = ahead (jump [] x False Nearest >> leave down (Further (out loop around.ends)))
  statement around (Return down)             = leave down around.whole
  statement around (Raise e)                 = over (Stop e)

  ||| The place where a loop is over
  out : Goal loops t -> All (Goal goals) loops -> Goal goals t
  out Nearest        (goal :: _)  = goal
  out (Further loop) (_ :: goals) = out loop goals

  loop : Around goals loops end -> Goal goals s -> Around goals (s :: loops) end
  loop (MkAround ends whole) goal = MkAround (goal :: ends) whole

  ||| The arms of an `if`, one after the other. The nearest place is where it is over.
  choose : {s : Shape} -> Around (s :: goals) loops end -> List (Value s Truth, List (Statement loops end s)) -> List (Statement loops end s) -> To (s :: goals) s s
  choose around []                []        = nothing
  choose around []                otherwise = statements around otherwise
  choose around [(x, body)]       []        = jump [] x False Nearest >> statements around body
  choose around ((x, body) :: more) otherwise =
    ahead (jump [] x False Nearest >> statements (deeper around) body >> over (Go (Further Nearest))) >> choose around more otherwise

  ||| The choices of a `case`. What it is about stays on the stack until it is clear which of them it is.
  among : {s : Shape} -> Around (s :: goals) loops end -> List (Choice s, List (Choice s), List (Statement loops end s)) ->
          Maybe (List (Statement loops end s)) -> To (s :: goals) (Number :: s) s
  among around []                              Nothing     = over (Stop ConstraintError)
  among around []                              (Just body) = pop >> statements around body
  among around ((choice, others, body) :: more) rest       =
    ahead (ahead (oneOf choice others) >> pop >> statements (deeper around) body >> over (Go (Further Nearest))) >> among around more rest

  ||| Goes on if it is one of these, or else to the next `when`
  oneOf : {s : Shape} -> Choice s -> List (Choice s) -> To ((Number :: s) :: (Number :: s) :: goals) (Number :: s) (Number :: s)
  oneOf choice []             = alone [] choice >> onward (GoIf False (Further Nearest))
  oneOf choice (next :: more) = alone [] choice >> onward (GoIf True Nearest) >> oneOf next more

  body : {s : Shape} -> Around goals loops end -> Body loops end s -> To goals s s
  body around (Declare x rest) = value [] x >> body around rest >> pop
  body around (Late x rest)    = onward (New x) >> body around rest >> pop
  body around (Begin all)      = statements around all

||| The program, and what is on the stack when it is over
whole : {s : Shape} -> Whole s -> (t : Shape ** To goals s t)
whole (First x rest) = let (t ** cards) = whole rest in (t ** value [] x >> cards)
whole (Empty x rest) = let (t ** cards) = whole rest in (t ** onward (New x) >> cards)
whole (Does all)     = (s ** ahead (statements (MkAround [] Nearest) all))

||| The program as a `Program`, or the variable that somebody may read before it has a value: so far up it is from the bottom of the stack.
export
punch : Whole [] -> Either Nat Program
punch all = let (_ ** cards) = whole all in maybe (Right (program cards)) Left (tooSoon cards)
