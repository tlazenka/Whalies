--  Snow Nose, told
--
--  This is run once for each command. It finds out what the command means where Whaley is, gives an order if there is
--  one to give, and tells what has come of it. Between two commands the game is in the tables of its file, and what an
--  order leads to is for the rules to say. Package Story is the game's own: story.c has it.

with Story; use Story;

procedure Snow_Nose is

   Before : constant Places  := Place;
   Had    : constant Boolean := Has_Toy;
   To     : Places  := Before;                      --  where to go
   Shows  : Boolean := False;                       --  where that is, and what is there, is told at the end

begin
   if Before = Inside then
      Tell (Over);
      return;
   end if;

   case Command is

      when Start =>
         Tell (Begins);
         Shows := True;

      when Look =>
         Shows := True;

      when Inventory =>
         if Had then
            Tell (Carries_Toy);
         else
            Tell (Carries_Nothing);
         end if;

      when Wait =>
         Wait (Ticks => 60);
         Tell (Time_Passes);

      --  A bank can only be reached from the toy.

      when North =>
         case Before is
            when Island | West_Of_Island | East_Of_Island => To := North_Of_Island;
            when North_Of_Island                          => Tell (Too_High);
            when West_Bank                                => To := North_Bank;
            when North_Bank                               => Tell (Shut);
            when East_Bank                                => To := East_Of_Island;
            when Inside                                   => null;
         end case;

      when East =>
         case Before is
            when Island | North_Of_Island => To := East_Of_Island;
            when West_Of_Island           => To := Island;
            when West_Bank                => To := West_Of_Island;
            when East_Of_Island           =>
               if On_Toy then
                  To := East_Bank;
               else
                  Tell (Too_High);
               end if;
            when others                   => Tell (No_Way);
         end case;

      when South =>
         case Before is
            when North_Of_Island => To := Island;
            when North_Bank      => To := North_Of_Island;
            when East_Bank       => To := East_Of_Island;
            when others          => Tell (No_Way);
         end case;

      when West =>
         case Before is
            when Island | North_Of_Island => To := West_Of_Island;
            when East_Of_Island           => To := Island;
            when North_Bank               => To := West_Bank;
            when East_Bank                => To := East_Of_Island;
            when West_Of_Island           =>
               if On_Toy then
                  To := West_Bank;
               else
                  Tell (Too_High);
               end if;
            when others                   => Tell (No_Way);
         end case;

      when Take =>
         if Had then
            Tell (Has_It);
         elsif On_Toy then
            Tell (Stands_On_Toy);
         elsif Toy_Place = Before or else (Toy_Place = West_Of_Island and then Before = West_Bank) then
            Take;
            Tell (if Has_Toy then Taken else No_Way);
         else
            Tell (Not_Here);
         end if;

      when Stand =>
         if Had then
            Tell (Carries_Toy);
         elsif Toy_Place = Before then
            Stand;
            Tell (if On_Toy then Stands_On_Toy else No_Way);
         else
            Tell (Not_Here);
         end if;

      when Mark =>
         if Before = Island and then Plant in Unnamed | Island_Plant then
            if Island_Plant_Marked then
               Tell (Is_Marked);
            else
               Mark (Island_Plant);
               Tell (Marked);
            end if;
         elsif Before = North_Bank and then Plant = Unnamed then
            Tell (Which_Plant);
         elsif Before = North_Bank and then Plant in West_Plant | East_Plant then
            if (if Plant = West_Plant then West_Plant_Marked else East_Plant_Marked) then
               Tell (Is_Marked);
            else
               Mark (Plant);
               Tell (Marked);
            end if;
         else
            Tell (Not_Here);
         end if;

      when Call =>
         if Before = North_Bank and then Had then
            Call;
            Tell (Goes_In);
            Tell (if Visited then Visitor_Comes else Nobody_Comes);
         else
            Tell (No_Answer);
         end if;
   end case;

   if To /= Before then
      Go (To);
      if Place = Before then
         Tell (No_Way);
      else
         Shows := True;
      end if;
   end if;

   if Shows then
      case Place is
         when Island          => Tell (Island);
         when North_Of_Island => Tell (North_Of_Island);
         when West_Of_Island  => Tell (West_Of_Island);
         when East_Of_Island  => Tell (East_Of_Island);
         when West_Bank       => Tell (West_Bank);
         when North_Bank      => Tell (North_Bank);
         when East_Bank       => Tell (East_Bank);
         when Inside          => null;
      end case;
      if Place = Island and then Island_Plant_Marked then
         Tell (Is_Marked);
      elsif Place = North_Bank then
         if West_Plant_Marked then
            Tell (West_Is_Marked);
         end if;
         if East_Plant_Marked then
            Tell (East_Is_Marked);
         end if;
      end if;
      if On_Toy then
         Tell (Stands_On_Toy);
      elsif Had = Has_Toy and then not Has_Toy then
         if Toy_Place = Place then
            Tell (Toy_Here);
         elsif Place = West_Bank and then Toy_Place = West_Of_Island then
            Tell (Toy_Below);
         end if;
      end if;
   end if;

   --  Whoever comes out of the water with the toy on his back shakes himself. In the current it does not stay there.

   if Had and then not Has_Toy then
      Tell (Shakes);
      if Toy_Place = West_Of_Island then
         Tell (Drifts);
      end if;
   end if;
end Snow_Nose;
