--  The first 4 coins of level 1. Idris has found out how to get them, and has proven that it works, with a tenth of a second
--  to spare for every tap. `gray-whale-idris lessons` says the same to players. Idris has written this, too: make -C Idris gen

with Whaley; use Whaley;

procedure Four_Coins is
begin
   --  When the whale lies still and the flames above it go out, tap on its upper left.
   Wait (242);
   Tap (Left);

   --  When the whale lies still and the flames above it to the left go out, tap on its upper right.
   Wait (234);
   Tap (Right);

   --  At the top of its second jump, tap on its upper right.
   Wait (226);
   Tap (Right);

   --  When the whale lies still and the flames above it go out, tap on its upper left.
   Wait (242);
   Tap (Left);

   --  At the top of its jump, tap on its upper left.
   Wait (35);
   Tap (Left);

   --  When the whale lies still and the flames above it to the left go out, tap on its upper left.
   Wait (433);
   Tap (Left);

   --  At the top of its jump, tap on its upper left.
   Wait (35);
   Tap (Left);

   --  At the top of its second jump, tap on its upper right.
   Wait (108);
   Tap (Right);

   --  At the top of its jump, tap on its upper left.
   Wait (36);
   Tap (Left);

   Wait (598);
end Four_Coins;
