--  Counts down, and then the whale jumps. Its cards are those of countdown.cards.

with Whaley;      use Whaley;
with Ada.Text_IO; use Ada.Text_IO;

procedure Countdown is
begin
   for I in reverse 1 .. 3 loop
      Put_Line (I'Image);
      Wait (60);
   end loop;
   Tap (Left);
end Countdown;
