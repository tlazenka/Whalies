{ What DOS has to offer }
unit dos;

interface

  { Which subprogram answers to an interrupt }
  procedure getintvec(number : byte; var vector : pointer);
  procedure setintvec(number : byte; vector : pointer);

  procedure gettime(var hour, minute, second, hundredth : word);

implementation

  procedure getintvec(number : byte; var vector : pointer); assembler;
    asm
      mov ah, 35h
      mov al, [number]
      int 21h
      mov dx, es
      les di, [vector]
      mov es:[di], bx
      mov es:[di + 2], dx
    end;

  procedure setintvec(number : byte; vector : pointer); assembler;
    asm
      push ds
      mov ah, 25h
      mov al, [number]
      lds dx, [vector]
      int 21h
      pop ds
    end;

  procedure gettime(var hour, minute, second, hundredth : word);
    var
      a, b : word;
    begin
      asm
        mov ah, 2ch
        int 21h
        mov [a], cx
        mov [b], dx
      end;
      hour := hi(a);
      minute := lo(a);
      second := hi(b);
      hundredth := lo(b);
    end;

end.
