{ What a story of Snow Nose can ask of the game, and what it can tell it. All of it is done by the game: see story.c.

  The commands and the places are those of the description, ../SnowNose.scala, and the texts are in Localizable.xcstrings, at the top of the repository.
  The numbers of the texts go into the log, so a new one comes last. If a list here is not as the game has it, no story is told. }
unit story;

interface

  type
    commands = (start, look, inventory, north, east, south, west, take, stand, mark, call, wait);
    plants = (unnamed, west_plant, east_plant, island_plant);
    places = (island, north_of_island, west_of_island, east_of_island, west_bank, north_bank, east_bank, inside);
    texts = (begins,
             at_island, at_north_of_island, at_west_of_island, at_east_of_island, at_west_bank, at_north_bank, at_east_bank,
             toy_here, toy_below, stands_on_toy, is_marked, west_is_marked, east_is_marked, shakes, drifts, too_high, no_way,
             shut, taken, has_it, not_here, carries_toy, carries_nothing, time_passes, marked, which_plant, goes_in,
             visitor_comes, nobody_comes, no_answer, over);

  { What has been typed, and which plant if one was named. The first command is start, which nobody types. }
  function command : commands;
  function plant : plants;

  { Where Whaley is, and the toy. If Whaley has it, both are in the same place. }
  function place : places;
  function toy_place : places;
  function has_toy : boolean;
  function on_toy : boolean;                    { Whaley stands on it }

  { What has happened so far }
  function west_plant_marked : boolean;
  function east_plant_marked : boolean;
  function island_plant_marked : boolean;
  function visited : boolean;                   { a visitor has come }

  { A line for whoever plays }
  procedure tell(what : texts);

  { Orders. Each goes on until it is done and everything lies still again. If there is no way, Whaley stays, and the questions above say so. }
  procedure go(where : places);
  procedure take_toy;
  procedure stand_on_toy;
  procedure mark_plant(which : plants);
  procedure call_at_door;                       { with the toy. That is the end of the game. }
  procedure let_pass(ticks : word);             { 60 of them are a second }

implementation

  function command; external 'STORY';
  function plant; external 'STORY';
  function place; external 'STORY';
  function toy_place; external 'STORY';
  function has_toy; external 'STORY';
  function on_toy; external 'STORY';
  function west_plant_marked; external 'STORY';
  function east_plant_marked; external 'STORY';
  function island_plant_marked; external 'STORY';
  function visited; external 'STORY';
  procedure tell; external 'STORY';
  procedure go; external 'STORY';
  procedure take_toy; external 'STORY';
  procedure stand_on_toy; external 'STORY';
  procedure mark_plant; external 'STORY';
  procedure call_at_door; external 'STORY';
  procedure let_pass; external 'STORY';

end.
