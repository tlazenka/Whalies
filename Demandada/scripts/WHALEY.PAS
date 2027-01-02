{ What a script can use }
unit whaley;

interface

  type side = (left, right);

  { A bubble comes up under this end of the whale. }
  procedure tap(where : side);

  { There are 60 ticks in a second. }
  procedure wait(ticks : word);

  { Where the whale is, in tiles }
  function across : integer;
  function height : integer;

  { How many are left }
  function coins : integer;

  { A flame has the whale. }
  function burnt : boolean;

implementation

  procedure wait; external 'WHALEY';
  function across; external 'WHALEY';
  function height; external 'WHALEY';
  function coins; external 'WHALEY';
  function burnt; external 'WHALEY';
  procedure touch(where : side); external 'WHALEY';
  procedure lift; external 'WHALEY';

  procedure tap(where : side);
    begin
      touch(where);
      wait(6);
      lift;
    end;

end.
