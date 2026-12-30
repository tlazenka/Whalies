--  The case has forgotten one of the operations. The translator says so, and nothing runs.

with Whaley; use Whaley;

procedure Forgotten is

   type Operation is (Tap_Left, Tap_Right, Pause);

begin
   for Op in Operation loop
      case Op is
         when Tap_Left  => Tap (Left);
         when Tap_Right => Tap (Right);
      end case;
   end loop;
end Forgotten;
