{ Sprites that a small language model writes: the same as in Sprites/sprites.c, to the last sign }
unit sprites;

interface

  { What goes in is a text such as 'small whale', and a number that chooses one of many. What comes out are polygons, for the unit POLYGONS. It is empty
    if there is no model in this PC, or if it can't read the text. }
  procedure imagine(what : string; which : longint; var shape : string);

  { The number for a text. Of 12 that is 12. }
  function chosen(name : string) : longint;

implementation

  { The model is in a ROM. What is where in it is in Sprites/sprites.h. }
  const
    rom = $d000;
    head = 16;
    mostmind = 127;
    mostcorners = 32;

  type
    minds = array[0..mostmind - 1] of shortint;

  var
    mind, seen, stays : minds;
    size, canread, canwrite : integer;
    luck, brings, stayrow, lookrow, newrow, fits, often : word;

  { A row of the ROM times what is in mind, all added up. That is more than 16 bits have room for, so BP has the upper half for a while. }
  function total(row : word; var mind; count : word) : longint; assembler;
    asm
      push ds
      push bp
      les di, [mind]
      mov si, [row]
      mov cx, [count]
      mov ax, rom
      mov ds, ax
      xor bx, bx
      xor bp, bp
      cld
    @next:
      lodsb
      imul byte ptr es:[di]
      inc di
      cwd
      add bx, ax
      adc bp, dx
      loop @next
      mov ax, bx
      mov dx, bp
      pop bp
      pop ds
    end;

  { Down by a power of 2, and always to the smaller number }
  function down(n : longint; by : word) : integer; assembler;
    asm
      mov ax, word ptr [n]
      mov dx, word ptr [n + 2]
      mov cx, [by]
    @next:
      sar dx, 1
      rcr ax, 1
      loop @next
    end;

  function between(n, low, high : integer) : integer;
    begin
      if n < low then between := low else
        if n > high then between := high else between := n;
    end;

  function short(offset : word) : shortint;
    begin
      short := shortint(mem[rom : offset]);
    end;

  { One sign is read, and that changes what is in mind. }
  procedure think(sign : integer);
    var
      i, looks, new : integer;
      row : word;
    begin
      row := brings + sign * 3 * size;
      for i := 0 to size - 1 do
        begin
          looks := between(down(down(total(lookrow + i * size, mind, size) + 32, 6) + short(row + size + i) * 4, 2) + 64, 0, 128);
          stays[i] := between(down(down(total(stayrow + i * size, mind, size) + 32, 6) + short(row + i) * 4, 2) + 64, 0, 128) - 64;
          seen[i] := down(looks * mind[i] + 64, 7);
        end;
      for i := 0 to size - 1 do
        begin
          new := between(down(total(newrow + i * size, seen, size) + 32, 6) + short(row + 2 * size + i) * 4, -127, 127);
          mind[i] := down((stays[i] + 64) * mind[i] + (64 - stays[i]) * new + 64, 7);
        end;
    end;

  function signat(i : integer) : char;
    begin
      signat := chr(mem[rom : head + i]);
    end;

  function found(sign : char) : integer;
    var
      i : integer;
    begin
      found := -1;
      for i := 0 to canread - 1 do
        if signat(i) = sign then found := i;
    end;

  { What can come next. A polygon begins with its colour, and has at least three corners, and a corner has two digits. }
  function cancome(sign : char; begun : boolean; digits : integer) : boolean;
    begin
      if sign in ['0'..'9', 'a'..'g'] then cancome := begun and (odd(digits) or (digits < mostcorners * 2)) else
        cancome := not odd(digits) and ((digits >= 6) or (not begun and (sign <> '.')));
    end;

  { Each sign that can come gets some luck, and the one that has the most then is written. }
  function choose(begun : boolean; digits : integer; var number : longint) : integer;
    var
      i, best : integer;
      n, most : longint;
    begin
      best := -1;
      most := 0;
      for i := 0 to canwrite - 1 do
        begin
          number := number * 134775813 + 1;
          if cancome(signat(i), begun, digits) then
            begin
              n := (total(fits + i * size, mind, size) + longint(short(often + i)) * 512) * 2 + integer(memw[rom : luck + (number shr 24) * 2]);
              if (best < 0) or (n > most) then
                begin
                  best := i;
                  most := n;
                end;
            end;
        end;
      choose := best;
    end;

  { False: there is no model. }
  function opened : boolean;
    const
      name : string[8] = 'SPRITES1';
    var
      i : integer;
    begin
      opened := true;
      for i := 1 to 8 do
        if mem[rom : i - 1] <> ord(name[i]) then opened := false;
      size := mem[rom : 8];
      canread := mem[rom : 9];
      canwrite := mem[rom : 10];
      luck := head + canread;
      brings := luck + 512;
      stayrow := brings + canread * 3 * size;
      lookrow := stayrow + size * size;
      newrow := lookrow + size * size;
      fits := newrow + size * size;
      often := fits + canwrite * size;
    end;

  procedure imagine(what : string; which : longint; var shape : string);
    var
      i, sign, digits : integer;
      begun : boolean;
      c : char;
    begin
      shape := '';
      if not opened then exit;
      fillchar(mind, sizeof(mind), 0);
      what := what + ':';
      for i := 1 to length(what) do
        begin
          sign := found(what[i]);
          if sign < 0 then exit;
          think(sign);
        end;
      begun := false;
      digits := 0;
      repeat
        sign := choose(begun, digits, which);
        c := signat(sign);
        if c <> '.' then
          begin
            if length(shape) > 197 then
              begin
                shape := '';
                exit;
              end;
            if c in ['A'..'C'] then
              begin
                begun := true;
                digits := 0;
              end else inc(digits);
            if (length(shape) > 0) and (odd(digits) or (digits = 0)) then shape := shape + ' ';
            shape := shape + c;
            think(sign);
          end;
      until c = '.';
    end;

  function chosen(name : string) : longint;
    var
      i : integer;
      n, letters : longint;
      digits : boolean;
    begin
      n := 0;
      letters := 0;
      digits := length(name) > 0;
      for i := 1 to length(name) do
        begin
          letters := letters * 31 + ord(name[i]);
          digits := digits and (name[i] in ['0'..'9']);
          n := n * 10 + ord(name[i]) - ord('0');
        end;
      if digits then chosen := n else chosen := letters;
    end;

end.
