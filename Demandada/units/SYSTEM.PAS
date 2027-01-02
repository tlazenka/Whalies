{ What every program has without asking for it. The translator calls some of this by itself: for strings, for Write, and for Halt. }
unit system;

interface

  const
    seg0040 : word = $0040;
    sega000 : word = $a000;
    segb000 : word = $b000;
    segb800 : word = $b800;
    prefixseg : word = $0ff0;

  var
    randseed : longint;

  procedure fillchar(var x; count : word; value : byte);
  procedure move(var source, dest; count : word);

  function random(range : word) : word;
  procedure randomize;

  procedure getmem(var p : pointer; size : word);
  procedure freemem(var p : pointer; size : word);

  function copy(s : string; index, count : integer) : string;
  function pos(wanted, s : string) : byte;

  { What comes after the name of the program, where it is started }
  function paramcount : word;
  function paramstr(which : word) : string;

  procedure copytext(dest, source : pointer; most : word);
  procedure jointext(dest, source : pointer);
  function comparetexts(a, b : pointer) : integer;

  procedure writeletter(letter : char; wide : integer);
  procedure writetext(text : pointer; wide : integer);
  procedure writenumber(n : longint; wide : integer);
  procedure writetruth(truth : boolean; wide : integer);
  procedure writeline;

  procedure finish(code : word);

implementation

  procedure fillchar(var x; count : word; value : byte); assembler;
    asm
      les di, [x]
      mov cx, [count]
      mov al, [value]
      cld
      rep stosb
    end;

  { What is copied can be where it is going to. So it begins with the end that nothing gets onto before it has been read. }
  procedure move(var source, dest; count : word); assembler;
    asm
      push ds
      lds si, [source]
      les di, [dest]
      mov cx, [count]
      cld
      cmp si, di
      jae @copy
      add si, cx
      add di, cx
      dec si
      dec di
      std
    @copy:
      rep movsb
      cld
      pop ds
    end;

  { The next number comes from the one before. It is taken as a part of 1, in 4294967296ths, and the result is that part of the range. }
  function random(range : word) : word;
    begin
      randseed := randseed * 134775813 + 1;
      random := ((randseed shr 16) * range + (randseed and $ffff) * range shr 16) shr 16;
    end;

  { What time it is, as DOS says it }
  procedure randomize; assembler;
    asm
      mov ah, 2ch
      int 21h
      mov word ptr [randseed], cx
      mov word ptr [randseed + 2], dx
    end;

  { ---- the heap ---- }

  { It is counted in pieces of 16 bytes, so each pointer has an offset of 0. A piece that is free has the segment of the next one in its first
    word, or 0, and how long it is in the second. They are in the order in which they are in the store. }
  const
    firstfree : word = 0;
    heaptop : word = $3500;
    heapend = $a000;

  function pieces(size : word) : word;
    begin
      pieces := size div 16 + ord(size mod 16 > 0);
    end;

  procedure getmem(var p : pointer; size : word);
    var
      wanted, before, free, next : word;
    begin
      wanted := pieces(size);
      before := 0;
      free := firstfree;
      while (free <> 0) and (memw[free : 2] < wanted) do
        begin
          before := free;
          free := memw[free : 0];
        end;
      if free = 0 then
        begin
          if heapend - heaptop < wanted then halt(203);
          p := ptr(heaptop, 0);
          inc(heaptop, wanted);
          exit;
        end;
      next := memw[free : 0];
      if memw[free : 2] > wanted then
        begin
          memw[free + wanted : 0] := next;
          memw[free + wanted : 2] := memw[free : 2] - wanted;
          next := free + wanted;
        end;
      if before = 0 then firstfree := next else memw[before : 0] := next;
      p := ptr(free, 0);
    end;

  { Two free pieces that touch become one. }
  procedure join(a, b : word);
    begin
      if (a <> 0) and (b <> 0) and (a + memw[a : 2] = b) then
        begin
          memw[a : 2] := memw[a : 2] + memw[b : 2];
          memw[a : 0] := memw[b : 0];
        end;
    end;

  procedure freemem(var p : pointer; size : word);
    var
      free, before, next : word;
    begin
      free := seg(p^);
      if (size = 0) or (p = nil) then exit;
      before := 0;
      next := firstfree;
      while (next <> 0) and (next < free) do
        begin
          before := next;
          next := memw[next : 0];
        end;
      memw[free : 0] := next;
      memw[free : 2] := pieces(size);
      if before = 0 then firstfree := free else memw[before : 0] := free;
      join(free, next);
      join(before, free);
      p := nil;
    end;

  { ---- strings ---- }

  { The first byte says how long a string is. What there is no room for stays behind. }
  procedure copytext(dest, source : pointer; most : word); assembler;
    asm
      push ds
      lds si, [source]
      les di, [dest]
      cld
      lodsb
      cmp al, byte ptr [most]
      jbe @fits
      mov al, byte ptr [most]
    @fits:
      stosb
      mov cl, al
      xor ch, ch
      rep movsb
      pop ds
    end;

  { The second one goes behind the first, as long as there is room. }
  procedure jointext(dest, source : pointer); assembler;
    asm
      push ds
      lds si, [source]
      les di, [dest]
      cld
      lodsb
      mov bl, es:[di]
      mov ah, 255
      sub ah, bl
      cmp al, ah
      jbe @fits
      mov al, ah
    @fits:
      add es:[di], al
      xor bh, bh
      lea di, [bx + di + 1]
      mov cl, al
      xor ch, ch
      rep movsb
      pop ds
    end;

  { -1 if the first one comes before the second, 0 if they are the same, and otherwise 1 }
  function comparetexts(a, b : pointer) : integer; assembler;
    asm
      push ds
      lds si, [a]
      les di, [b]
      cld
      lodsb
      mov ah, es:[di]
      inc di
      mov bx, ax
      mov cl, al
      cmp al, ah
      jbe @shorter
      mov cl, ah
    @shorter:
      xor ch, ch
      jcxz @lengths
      repe cmpsb
      jne @different
    @lengths:
      cmp bl, bh
    @different:
      mov ax, 0
      je @done
      mov ax, 1
      ja @done
      mov ax, 0ffffh
    @done:
      pop ds
    end;

  function copy(s : string; index, count : integer) : string;
    var
      i : integer;
      part : string;
    begin
      if index < 1 then index := 1;
      if count > length(s) - index + 1 then count := length(s) - index + 1;
      if count < 0 then count := 0;
      part[0] := chr(count);
      for i := 1 to count do part[i] := s[index + i - 1];
      copy := part;
    end;

  { Where the first text is in the second one, or 0 }
  function pos(wanted, s : string) : byte;
    var
      i : integer;
    begin
      pos := 0;
      for i := length(s) - length(wanted) + 1 downto 1 do
        if copy(s, i, length(wanted)) = wanted then pos := i;
    end;

  { ---- what the program is given ---- }

  { DOS puts it behind the 128th byte of the segment that is before the program. The first byte says how long it is. }
  function word_of(which : word; var all : word) : string;
    var
      i : word;
      c : char;
      inside : boolean;
      part : string;
    begin
      all := 0;
      inside := false;
      part := '';
      for i := 1 to mem[prefixseg : $80] do
        begin
          c := chr(mem[prefixseg : $80 + i]);
          if (c > ' ') and not inside then inc(all);
          inside := c > ' ';
          if inside and (all = which) then part := part + c;
        end;
      word_of := part;
    end;

  function paramcount : word;
    var
      all : word;
      part : string;
    begin
      part := word_of(0, all);
      paramcount := all;
    end;

  function paramstr(which : word) : string;
    var
      all : word;
    begin
      paramstr := word_of(which, all);
    end;

  { ---- writing ---- }

  procedure put(letter : char); assembler;
    asm
      mov ah, 2
      mov dl, [letter]
      int 21h
    end;

  procedure blanks(count : integer);
    begin
      while count > 0 do
        begin
          put(' ');
          dec(count);
        end;
    end;

  procedure writeletter(letter : char; wide : integer);
    begin
      blanks(wide - 1);
      put(letter);
    end;

  procedure writetext(text : pointer; wide : integer);
    var
      i, long, segment, offset : word;
    begin
      segment := seg(text^);
      offset := ofs(text^);
      long := mem[segment : offset];
      blanks(wide - long);
      for i := 1 to long do put(chr(mem[segment : offset + i]));
    end;

  procedure writenumber(n : longint; wide : integer);
    var
      digits : string[12];
      i : integer;
      less : boolean;
    begin
      digits[0] := chr(12);
      less := n < 0;
      i := 12;
      repeat
        digits[i] := chr(ord('0') + abs(n mod 10));
        n := n div 10;
        dec(i);
      until n = 0;
      if less then
        begin
          digits[i] := '-';
          dec(i);
        end;
      blanks(wide - (12 - i));
      for i := i + 1 to 12 do put(digits[i]);
    end;

  const
    yes : string[4] = 'TRUE';
    no : string[5] = 'FALSE';

  procedure writetruth(truth : boolean; wide : integer);
    begin
      if truth then writetext(@yes, wide) else writetext(@no, wide);
    end;

  procedure writeline;
    begin
      put(#13);
      put(#10);
    end;

  { ---- the end ---- }

  procedure finish(code : word); assembler;
    asm
      mov al, byte ptr [code]
      mov ah, 4ch
      int 21h
    end;

end.
