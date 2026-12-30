--  The same as climb.adb, but with its taps on the right. There is a flame that way, and nothing handles the exception.
--  Its cards are those of burnt.cards.

with Whaley; use Whaley;

procedure Burnt is
begin
   while Height < 10 loop
      Tap (Right);
      Wait (30);
   end loop;
end Burnt;
