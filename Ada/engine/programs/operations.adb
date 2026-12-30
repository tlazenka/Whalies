--  Three operations, one after the other and again, until the whale is ten tiles high.

with Whaley;      use Whaley;
with Ada.Text_IO; use Ada.Text_IO;

procedure Operations is

   type Operation is (Tap_Left, Tap_Right, Pause);

   subtype Moment is Natural range 0 .. 300;

   Second : constant Moment := 60;
   Count  : Natural := 0;

begin
   Climb : loop
      for Op in Operation loop
         exit Climb when Height >= 10;
         case Op is
            when Tap_Left  => Tap (Left);
            when Tap_Right => Tap (Right);
            when Pause     => Wait (Second);
         end case;
         Count := Count + 1;
         Put_Line (Count'Image & ". " & Op'Image);
      end loop;
   end loop Climb;
end Operations;
