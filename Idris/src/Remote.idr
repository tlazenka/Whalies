||| A game that runs in another program, at the other end of two pipes. It is told what to do in the language of the scenarios, and
||| says what comes of it in that of the recordings, so this can be the original game. Objective-C/Harness/src/driver.m has both languages.
module Remote

import Data.String
import Recordings
import System
import System.File

%default covering

||| The game, and the state that it was in when it was last heard of. The type says which level it is in when it has done all that it
||| has been told, if it does what the model does.
export
data Remote : {c : Course} -> World c -> Type where
  MkRemote : SubProcess -> State -> Remote w

send : SubProcess -> (commands : String) -> IO Bool
send game commands = do
  Right () <- fPutStr game.input (commands ++ "\nask\n") | Left _ => pure False
  fflush game.input
  pure True

||| Whose finger it is: that of whoever plays, or Idris' own
public export
data Whose = Players | Own

command : Touch -> String
command (Press (x, y)) = "down " ++ show x ++ " " ++ show y ++ "\n"
command (Slide (x, y)) = "move " ++ show x ++ " " ++ show y ++ "\n"
command Lift           = "up\n"

||| Tells the game what the finger does before the next frame, and to go on for a frame. It can only be told what a finger can do in that
||| level. Nothing if the game isn't there any more.
export
tell : Remote w -> Whose -> (did : Touches) -> (0 can : inTurn did w = True) -> IO (Maybe (Remote (after did w)))
tell (MkRemote game s) whose did can = do
    True <- send game (by ++ concatMap command did ++ "wait 1") | False => pure Nothing
    pure (Just (MkRemote game s))
  where
    by : String
    by = if null did then "" else case whose of { Players => "by player\n"; Own => "by Idris\n" }

||| Tells the game what a player has wanted to do, so many frames ago, who isn't in its window. It is nothing to the game, but there may
||| be somebody who keeps a record of it.
export
wished : Remote w -> (ago : Nat) -> Touches -> IO ()
wished (MkRemote game _) ago = ignore . fPutStr game.input . concatMap (\touch => "wish " ++ show ago ++ " " ++ command touch)

||| Hears what has come of a frame, and what a player's finger has done in the window, if there is a player. A question mark says that
||| this is all.
export
hear : Remote w -> IO (Maybe (Remote w, Touches))
hear (MkRemote game s) = go s []
  where
    go : State -> (player : Touches) -> IO (Maybe (Remote w, Touches))
    go s player = do
      Right line <- fGetLine game.output | Left _ => pure Nothing
      case strM line of
        StrNil           => pure Nothing
        StrCons '?' _    => pure (Just (MkRemote game s, reverse player))
        StrCons 'P' rest => go s (maybe player (:: player) (finger (words rest)))
        StrCons 'S' rest =>
          let (name, value) = cut '=' (trim rest)
              (part, key)   = cut '.' name in
          if isPrefixOf "-" part then go (unset (snd (cut '-' part)) key s) player
          else if wanted part key then go (set part key value s) player
          else go s player
        _ => go s player

||| Starts a game, and a level in it that should be like this one. The first frame of a level only shows it. Whoever keeps a record of
||| the game may want to know who plays: "player Idris" for instance, and who looks after the whale: "guard Idris".
export
begin : (who : List String) -> (command, level : String) -> (0 w : World c) -> IO (Maybe (Remote w))
begin who command level w = do
  Right game     <- popen2 command | Left e => die (command ++ ": " ++ show e)
  True           <- send game (unlines who ++ "level " ++ level ++ " 0") | False => pure Nothing
  Just (now, _)  <- hear (MkRemote {w} game empty)        | Nothing => pure Nothing
  let MkRemote _ s = now
  True           <- send game "wait 1"                    | False => pure Nothing
  map fst <$> hear (MkRemote {w} game s)

||| There is something to see when the whale has got to the goal.
export
celebrate : Remote w -> IO ()
celebrate remote@(MkRemote game _) = ignore (send game "wait 150") >> ignore (hear remote)

||| Tells the game that there is nothing more to come, and waits until it is gone. It may still have something to say, and somebody may
||| have a record to finish.
export
over : Remote w -> IO ()
over (MkRemote game _) = closeFile game.input >> rest >> ignore (popen2Wait game) >> closeFile game.output
  where
    rest : IO ()
    rest = do
      Right line <- fGetLine game.output | Left _ => pure ()
      if null line then pure () else rest

||| What in the game wasn't as in this level when it was last heard of, if there was something
export
wrongIn : Remote v -> World c -> Maybe String
wrongIn (MkRemote _ s) w = case levels False s of
  [Just level] => wrong w level
  _            => Just "it isn't in a level"
