module Main

import Controls
import Data.String
import HowToPlay
import Recordings
import System
import Whale.Museum
import Whale.Solutions

usage : String
usage = """
  usage: gray-whale-idris ...

    check RECORDING.trace.gz ...   does the whale go the way that is on record, frame by frame?
    replay RECORDING.trace.gz ...  does the model, when it is told no more than what fingers do?
    lessons                        the lessons for players, in words
    scenario [LATE ...]            the lessons as taps for the original game, each so many frames late
    cards                          the lessons as cards for Ada's machine
    ada                            ... as a program in Ada
    steps                          ... and as rows of a table in Ada's log

  At the controls of a game that COMMAND starts, on levels 1 to 6.

    pilot LEVEL COMMAND            finds a way to the goal, proves that the whale survives it, and goes it
    guard LEVEL COMMAND            lets somebody play in the game's window, and sees to it that the whale survives
    monkeys LEVEL HOW-MANY FRAMES COMMAND
                                   the same with players who don't look where they tap, and without Idris too
    people LEVEL HOW-MANY FRAMES COMMAND
                                   the same with players who know the way, but aren't that exact
  """

covering
main : IO ()
main = getArgs >>= \case
  _ :: "check" :: paths                           => check paths
  _ :: "replay" :: paths                          => replay paths
  [_, "lessons"]                                  => putStr howToPlay
  _ :: "scenario" :: late                         => putStr (scenario (map stringToNatOrZ late))
  [_, "cards"]                                    => putStr cards
  [_, "ada"]                                      => putStr inAda
  [_, "steps"]                                    => putStr steps
  [_, "pilot", level, command]                    => pilot level command
  [_, "guard", level, command]                    => guard level command
  [_, "monkeys", level, howMany, frames, command] => monkeys level howMany frames command
  [_, "people", level, howMany, frames, command]  => people level howMany frames command
  [_, "Games", "=", "Art"]                        => putStr (sign gamesAreNotArt)
  _                                               => die usage
