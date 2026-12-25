||| The whale of the C version, moved by `move` in Whale/Moves.idr, which can't take it into a wall. The game is a library here, and
||| calls this program back once in each frame: see inside/inside.c.
module Inside

import Data.String
import System
import System.FFI
import Whale.Moves

%default total

||| whaley_whale in C/core/whaley.h
Body : Type
Body = Struct "whaley_whale"
  [ ("x", Double), ("y", Double), ("target_x", Double), ("takeoff_y", Double), ("ceiling", Double)
  , ("air_mode", Int), ("sideways", Int), ("dead", Int), ("speed_x", Int), ("speed_y", Int) ]

%foreign "C:inside_run,libwhaley_inside"
prim__run : (arguments : String) -> (move : Int -> Int -> Body -> PrimIO ()) -> PrimIO Int

%foreign "C:inside_moves,libwhaley_inside"
prim__moves : PrimIO Int

%foreign "C:inside_width,libwhaley_inside"
width : (level : Int) -> Int

%foreign "C:inside_height,libwhaley_inside"
height : (level : Int) -> Int

%foreign "C:inside_tile,libwhaley_inside"
tile : (level, column, row : Int) -> Int

||| A level as the game has it
theirs : (level : Int) -> Level
theirs level = MkLevel (cast (width level)) (cast (height level)) (\column, row => case tile level (cast column) (cast row) of
  2 => Wall
  1 => Platform
  _ => Air)

||| The game's whale, if it is in no wall
read : (l : Level) -> Body -> Maybe (Whale l)
read l body = do
    x     <- whole (getField body "x")
    y     <- whole (getField body "y")
    place <- position l (at x) (at y)
    Just (MkWhale place (mode (getField body "air_mode")) (yes (getField body "sideways"))
                  (many (getField body "speed_x")) (many (getField body "speed_y")) (pixels (getField body "target_x"))
                  (pixels (getField body "takeoff_y")) (getField body "ceiling") (yes (getField body "dead")))
  where
    pixels : Double -> Integer
    pixels = cast

    whole : Double -> Maybe Integer
    whole n = if cast (pixels n) == n then Just (pixels n) else Nothing

    many : Int -> Nat
    many = cast

    yes : Int -> Bool
    yes = (/= 0)

    mode : Int -> Mode
    mode 0 = Grounded
    mode 1 = Rising
    mode 2 = Sinking
    mode _ = Falling

write : Body -> Whale l -> IO ()
write body w = do
    setField body "x" (the Double (cast w.across))
    setField body "y" (the Double (cast w.up))
    setField body "air_mode" (the Int (case w.mode of { Grounded => 0; Rising => 1; Sinking => 2; Falling => 3 }))
    setField body "sideways" (the Int (if w.sideways then 1 else 0))
    setField body "speed_x" (the Int (cast w.speedX))
    setField body "speed_y" (the Int (cast w.speedY))
    setField body "target_x" (the Double (cast w.target))
    setField body "takeoff_y" (the Double (cast w.takeoff))
    setField body "ceiling" w.ceiling

||| What the game calls once in every frame
moved : (level, water : Int) -> Body -> IO ()
moved level water body = case read (theirs level) body of
  Just w  => write body (move (water /= 0) w)
  Nothing => die "The game has its whale in a wall."

main : IO ()
main = do
  _ :: arguments <- getArgs | [] => pure ()
  result <- primIO (prim__run (joinBy "\n" arguments) (\level, water, body => toPrim (moved level water body)))
  n      <- primIO prim__moves
  putStrLn ("Idris has moved the whale " ++ show n ++ " times.")
  when (result /= 0) exitFailure
