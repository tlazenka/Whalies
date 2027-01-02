{ Snow Nose, told

  This is run once for each command. It finds out what the command means where Whaley is, gives an order if there is one to give, and tells what has
  come of it. Between two commands the game is in the tables of its file, and what an order leads to is for the rules to say. The unit STORY has all
  that can be asked and told. }
program snow_nose;

uses story;

var
  before, goal : places;
  had, shows : boolean;

  { Where Whaley is, and what is there }
  procedure show;
    begin
      case place of
        island :          tell(at_island);
        north_of_island : tell(at_north_of_island);
        west_of_island :  tell(at_west_of_island);
        east_of_island :  tell(at_east_of_island);
        west_bank :       tell(at_west_bank);
        north_bank :      tell(at_north_bank);
        east_bank :       tell(at_east_bank);
      end;
      if (place = island) and island_plant_marked then tell(is_marked);
      if place = north_bank then
        begin
          if west_plant_marked then tell(west_is_marked);
          if east_plant_marked then tell(east_is_marked);
        end;
      if on_toy then tell(stands_on_toy) else
        if not had and not has_toy then
          begin
            if toy_place = place then tell(toy_here) else
              if (place = west_bank) and (toy_place = west_of_island) then tell(toy_below);
          end;
    end;

  { A plant that has been marked stays so. }
  procedure mark_once(which : plants; is_it : boolean);
    begin
      if is_it then tell(is_marked) else
        begin
          mark_plant(which);
          tell(marked);
        end;
    end;

begin
  before := place;
  had := has_toy;
  goal := before;
  shows := false;

  if before = inside then
    begin
      tell(over);
      exit;
    end;

  case command of

    start :
      begin
        tell(begins);
        shows := true;
      end;

    look :
      shows := true;

    inventory :
      if had then tell(carries_toy) else tell(carries_nothing);

    wait :
      begin
        let_pass(60);
        tell(time_passes);
      end;

    { A bank can only be reached from the toy. }

    north :
      case before of
        island, west_of_island, east_of_island : goal := north_of_island;
        north_of_island :                        tell(too_high);
        west_bank :                              goal := north_bank;
        north_bank :                             tell(shut);
        east_bank :                              goal := east_of_island;
      end;

    east :
      case before of
        island, north_of_island : goal := east_of_island;
        west_of_island :          goal := island;
        west_bank :               goal := west_of_island;
        east_of_island :          if on_toy then goal := east_bank else tell(too_high);
        else                      tell(no_way);
      end;

    south :
      case before of
        north_of_island : goal := island;
        north_bank :      goal := north_of_island;
        east_bank :       goal := east_of_island;
        else              tell(no_way);
      end;

    west :
      case before of
        island, north_of_island : goal := west_of_island;
        east_of_island :          goal := island;
        north_bank :              goal := west_bank;
        east_bank :               goal := east_of_island;
        west_of_island :          if on_toy then goal := west_bank else tell(too_high);
        else                      tell(no_way);
      end;

    take :
      if had then tell(has_it) else
        if on_toy then tell(stands_on_toy) else
          if (toy_place = before) or ((toy_place = west_of_island) and (before = west_bank)) then
            begin
              take_toy;
              if has_toy then tell(taken) else tell(no_way);
            end else tell(not_here);

    stand :
      if had then tell(carries_toy) else
        if toy_place = before then
          begin
            stand_on_toy;
            if on_toy then tell(stands_on_toy) else tell(no_way);
          end else tell(not_here);

    mark :
      if (before = island) and (plant in [unnamed, island_plant]) then mark_once(island_plant, island_plant_marked) else
        if before <> north_bank then tell(not_here) else
          case plant of
            unnamed :    tell(which_plant);
            west_plant : mark_once(west_plant, west_plant_marked);
            east_plant : mark_once(east_plant, east_plant_marked);
            else         tell(not_here);
          end;

    call :
      if (before = north_bank) and had then
        begin
          call_at_door;
          tell(goes_in);
          if visited then tell(visitor_comes) else tell(nobody_comes);
        end else tell(no_answer);

  end;

  if goal <> before then
    begin
      go(goal);
      if place = before then tell(no_way) else shows := true;
    end;

  if shows then show;

  { Whoever comes out of the water with the toy on his back shakes himself. In the current it does not stay there. }
  if had and not has_toy then
    begin
      tell(shakes);
      if toy_place = west_of_island then tell(drifts);
    end;
end.
