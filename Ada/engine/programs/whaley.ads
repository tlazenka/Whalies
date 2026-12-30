--  What a program can ask of the game. The translator knows this package by itself. The file is for whoever reads a program, and for
--  GNAT, whose option -gnatc checks one against it without building anything.

package Whaley is

   type Side is (Left, Right);

   procedure Tap (Where : Side);        --  a bubble comes up under this end of the whale
   procedure Wait (Ticks : Natural);    --  there are 60 in a second

   function Across return Natural;      --  where the whale is, in tiles
   function Height return Natural;
   function Coins  return Natural;      --  how many are left

   Burnt : exception;                   --  from Tap and Wait, when a flame has the whale

end Whaley;
