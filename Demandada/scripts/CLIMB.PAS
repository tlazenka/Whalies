{ Up, until the whale is ten tiles high }
program climb;

uses whaley;

var
  taps : integer;

begin
  taps := 0;
  while height < 10 do
    begin
      tap(left);
      wait(30);
      inc(taps);
    end;
  writeln(taps, ' taps');
end.
