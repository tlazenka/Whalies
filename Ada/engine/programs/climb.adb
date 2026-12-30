--  Up, until the whale is ten tiles high. Its cards are those of climb.cards.

with Whaley;      use Whaley;
with Ada.Text_IO; use Ada.Text_IO;

procedure Climb is
   Taps : Natural := 0;
begin
   while Height < 10 loop
      Tap (Left);
      Wait (30);
      Taps := Taps + 1;
   end loop;
   Put_Line (Taps'Image);
end Climb;
