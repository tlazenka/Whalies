--  What a story of Snow Nose can ask of the game, and what it can tell it
--
--  story.c has the same as tables for the translator, and a test holds the two together: snow-nose --package prints what
--  is there. The commands and the places are those of the description, ../SnowNose.scala, and the texts are in
--  Localizable.xcstrings, at the top of the repository.

package Story is

   type Commands is
     (Start, Look, Inventory, North, East, South, West, Take, Stand, Mark, Call, Wait);

   type Plants is
     (Unnamed, West_Plant, East_Plant, Island_Plant);

   type Places is
     (Island, North_Of_Island, West_Of_Island, East_Of_Island, West_Bank, North_Bank, East_Bank, Inside);

   type Texts is
     (Begins, Island, North_Of_Island, West_Of_Island, East_Of_Island, West_Bank, North_Bank, East_Bank,
      Toy_Here, Toy_Below, Stands_On_Toy, Is_Marked, West_Is_Marked, East_Is_Marked, Shakes, Drifts, Too_High, No_Way,
      Shut, Taken, Has_It, Not_Here, Carries_Toy, Carries_Nothing, Time_Passes, Marked, Which_Plant, Goes_In,
      Visitor_Comes, Nobody_Comes, No_Answer, Over);

   --  What has been typed, and which plant if one was named. The first command is Start, which nobody types.

   function Command return Commands;
   function Plant return Plants;

   --  Where Whaley is, and the toy. If Whaley has it, both are in the same place.

   function Place return Places;
   function Toy_Place return Places;
   function Has_Toy return Boolean;
   function On_Toy return Boolean;                  --  Whaley stands on it

   --  What has happened so far

   function West_Plant_Marked return Boolean;
   function East_Plant_Marked return Boolean;
   function Island_Plant_Marked return Boolean;
   function Visited return Boolean;                 --  a visitor has come

   --  A line for whoever plays

   procedure Tell (What : Texts);

   --  Orders. Each goes on until it is done and everything lies still again. If there is no way, Whaley stays, and the
   --  questions above say so.

   procedure Go (To : Places);
   procedure Take;                                  --  the toy
   procedure Stand;                                 --  on the toy
   procedure Mark (The : Plants);
   procedure Call;                                  --  at the door, with the toy. That is the end of the game.
   procedure Wait (Ticks : Natural);                --  60 of them are a second

end Story;
