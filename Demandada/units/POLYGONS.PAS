{ Sprites that are made of polygons }
unit polygons;

interface

  { A sprite has 16 by 16 points, a byte each. Where that is 0, nobody sees anything.

    What a sprite looks like is a text. A capital letter begins a polygon, and says which of three colours it has: A, B or C. Two digits are
    a corner, across and down. They go from 0 to 9 and from a to g, which is 16, and count the lines between the points. So this is a square
    with a hole:

      draw(icon, 'A 00 g0 gg 0g B 44 c4 cc 4c', 5, 0, 0); }

  procedure draw(var icon; shape : string; a, b, c : byte);

  { The same sprite from the other side }
  procedure mirror(var icon, mirrored);

  { One step further: what stands on the ground, which is the last row or the one before, goes two points back. }
  procedure walk(var shape : string);

implementation

  const
    wide = 16;
    most = 32;

  var
    count : integer;
    across, down, crossings : array[1..most] of integer;

  { The points of a row from the first up to the last, without that }
  procedure fillrow(var icon; row, first, last : integer; colour : byte); assembler;
    asm
      les di, [icon]
      mov ax, [row]
      shl ax, 4
      add ax, [first]
      add di, ax
      mov cx, [last]
      sub cx, [first]
      jle @done
      mov al, [colour]
      cld
      rep stosb
    @done:
    end;

  procedure sort(crossed : integer);
    var
      i, j, n : integer;
    begin
      for i := 2 to crossed do
        begin
          n := crossings[i];
          j := i - 1;
          while (j > 0) and (crossings[j] > n) do
            begin
              crossings[j + 1] := crossings[j];
              dec(j);
            end;
          crossings[j + 1] := n;
        end;
    end;

  { Through the middle of every row goes a line, and where that crosses the edges the inside begins and ends. A crossing is counted in
    sixteenths of a point. }
  procedure fill(var icon; colour : byte);
    var
      row, i, next, crossed : integer;
    begin
      for row := 0 to wide - 1 do
        begin
          crossed := 0;
          for i := 1 to count do
            begin
              next := i mod count + 1;
              if (down[i] <= row) <> (down[next] <= row) then
                begin
                  inc(crossed);
                  crossings[crossed] := across[i] * 16 +
                    (across[next] - across[i]) * (2 * row + 1 - 2 * down[i]) * 8 div (down[next] - down[i]);
                end;
            end;
          sort(crossed);
          i := 1;
          while i < crossed do
            begin
              fillrow(icon, row, (crossings[i] + 7) div 16, (crossings[i + 1] + 7) div 16, colour);
              inc(i, 2);
            end;
        end;
    end;

  function digit(letter : char) : integer;
    begin
      if letter <= '9' then digit := ord(letter) - ord('0') else
        digit := ord(letter) - ord('a') + 10;
    end;

  procedure draw(var icon; shape : string; a, b, c : byte);
    var
      i : integer;
      colour : byte;
    begin
      fillchar(icon, wide * wide, 0);
      count := 0;
      colour := 0;
      i := 1;
      while i <= length(shape) do
        begin
          case shape[i] of
            'A'..'C' :
              begin
                fill(icon, colour);
                count := 0;
                case shape[i] of
                  'A' : colour := a;
                  'B' : colour := b;
                  'C' : colour := c;
                end;
              end;
            '0'..'9', 'a'..'g' :
              begin
                inc(count);
                across[count] := digit(shape[i]);
                inc(i);
                down[count] := digit(shape[i]);
              end;
          end;
          inc(i);
        end;
      fill(icon, colour);
    end;

  procedure walk(var shape : string);
    var
      i, x : integer;
    begin
      for i := 1 to length(shape) - 1 do
        if (shape[i] in ['0'..'9', 'a'..'g']) and (shape[i + 1] >= 'f') then
          begin
            x := digit(shape[i]) - 2;
            if x < 0 then x := 0;
            if x < 10 then shape[i] := chr(ord('0') + x) else shape[i] := chr(ord('a') + x - 10);
          end;
    end;

  procedure mirror(var icon, mirrored); assembler;
    asm
      push ds
      lds si, [icon]
      les di, [mirrored]
      add di, 15
      cld
      mov dx, 16
    @row:
      mov cx, 16
    @point:
      lodsb
      mov es:[di], al
      dec di
      loop @point
      add di, 32
      dec dx
      jnz @row
      pop ds
    end;

end.
