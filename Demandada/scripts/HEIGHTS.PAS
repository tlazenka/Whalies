{ Looks on while another script moves the whale, and writes how high it is whenever it gets higher than before }
program heights;

uses whaley;

var
  highest : integer;

begin
  highest := height;
  while (highest < 10) and not burnt do
    begin
      wait(1);
      if height > highest then
        begin
          highest := height;
          writeln(highest, ' tiles up, and ', coins, ' coins are left');
        end;
    end;
end.
