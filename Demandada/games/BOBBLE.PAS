{$r-,s-,i-,q-,g+,f+}
program bobble;

uses
  dos, polygons, sprites;

const
  delayset = 25;
  fadewait = 0;
  sq = 16;
  sqtimessq = sq * sq;
  sqdiv2 = sq div 2;
  sqtimes2 = sq * 2;
  sqtimes3 = sq * 3;
  xpmax = 15;
  ypmax = 15;
  bubblemax = 20;
  rnummax = 3;
  rtmmax = 24;
  maxqueue = 10;
  bfrmspd = 4;
  bspd = 2;
  slowspd = 1;
  normspd = 2;
  fastspd = 3;
  scrymin = 0;
  scrxmin = 0;
  scrymax = 199;
  scrxmax = 319;
  scryconmax = 11;
  scrxconmax = 19;
  vgascreen = $a000;
  textscreen = $b800;
  scrnseg = 64000;
  vgamode = $13;
  textmode = $3;
  clscolor1 = 0;
  clscolor2 = 0;
  clscolor3 = 0;
  fadestart = 0;
  fadeend = 63;
  fadecycle1 = 0;
  fadecycle2 = 2;
  fadecon1 = 245;
  fadecon2 = 245;
  fadeconw = 6;
  fadecone = 0;
  b1 = 1;
  a1 = 2;
  ti = 5;
  pc = 2;
  bu = 1;
  be = 2;
  bl = 16;
  rb = 11;
  rw = 8;
  sh = 7;
  sp = 15;
  yup = 1;
  noway = 0;
  haltvalue = 1;
  ktab = 15;
  kesc = 1;
  kenter = 28;
  kup = 72;
  kdown = 80;
  kleft = 75;
  kright = 77;
  kjump = 29;
  kbubble = 56;
  k2jump = 31;
  k2left = 30;
  k2right = 32;
  cmax = 255;
  intromsg1 = 'hit a key to begin.';
  curs1 = $20;
  curs2 = $20;
  curs3 = $20;
  curs4 = $20;
  ctback = 0;
  cbback = 0;
  backchr = chr(4);
  titley = 1;
  titlex = 32;
  cttitle = 0;
  cbtitle = 5;
  titlemsg = '[bobble]';
  phrasey = titley + 4;
  phrasex = 32;
  ctphrase = 7;
  cbphrase = 0;
  phrasemsg = '-options-';
  phrase2y = phrasey + 3;
  phrase2x = 6;
  ctphrase2 = 7;
  cbphrase2 = 0;
  ph2msg = 'tab to cycle + right key to change + enter to begin + esc to quit';
  opy = phrase2y + 3;
  optionx = 20;
  ctopt = 7;
  cbopt = 0;
  optmsg1 = 'game speed:';
  optmsg2 = 'players:';
  ctsel = 15;
  cbsel = 0;
  selx = optionx + 27;
  casespd1 = 'regular';
  casespd2 = 'quicker';
  caseplr1 = 'two';
  caseplr2 = 'one';
  opinc = 2;
  opt1val = 0;
  opt2val = 1;
  cursorx = optionx - 2;
  startoptspeed = true;
  startoptplayer = false;
  optplayr1 = 1;
  ctarrow = 5;
  cbarrow = 0;
  chrtab = chr(16);
  cttabdel = ctback;
  cbtabdel = cbback;
  chrtabdel = backchr;

type
  ictpe = array[1..sqtimessq] of byte;
  scryconr = 0..scryconmax;
  scrxconr = 0..scrxconmax;
  levtype = array[scryconr, scrxconr] of byte;
  virtual = array[1..scrnseg] of byte;
  virptr = ^virtual;
  scryr = scrymin..scrymax;
  scrxr = scrxmin..scrxmax;
  spdr = 1..fastspd;
  posadd = -fastspd..fastspd;
  tcolor = array[fadecycle1..fadecycle2] of byte;
  tpalette = array[0..cmax] of tcolor;
  keypos = 0..127;
  pdirtype = (left, right);
  bubblerange = 1..bubblemax;
  qelt = (rpause, rrght, rleft, rjmpup, rjmpleft, rjmpright, rfall);
  indextype = 1..maxqueue;
  queuet = record
    elements : array[indextype] of qelt;
    front, rear : indextype;
  end;
  robottype = record
    rypos, rgroundpos : scryr;
    rxpos : scrxr;
    rmove, rtmpmove : qelt;
    rdir : pdirtype;
    rtimer : byte;
    ractive, renclosed, rrisin, rgrounded : boolean;
    rear : 0..maxqueue;
  end;
  robotrange = 1..rnummax;
  bproperties = record
    bplayerpop, bpop, bstart, bexist, bactive, benemy : boolean;
    bypos : scryr;
    bxpos : scrxr;
    btimer : word;
    bdir : pdirtype;
    brobotnum : robotrange;
  end;

var
  keys : array[0..$80 - 1] of boolean;
  oldint9, oldintr6handler : procedure;
  oldintr1B, oldintr23 : pointer;
  virscr1, virscr2, textscr1 : virptr;
  maindval, fadedval, vaddr1, vaddr2, taddr1, bcount, counttmp : word;
  blackpal : tpalette;
  keepmoving, jumping, grounded, moveforwardjump, rising, falling : boolean;
  pdir, jumpdir : pdirtype;
  rtmpy, tpy3, tpy4, tmpy : scryconr;
  rtmpx, tpx1, tpx2, tpx3, tpx4, tmpx, tmpx2 : scrxconr;
  pypos, groundpos, tmpbypos, ytmp : scryr;
  pxpos, xtmp, tmpbxpos : scrxr;
  blist : array[bubblerange] of bproperties;
  bubblenum : bubblerange;
  level : levtype;
  pxadd : -normspd..normspd;
  pyadd : slowspd..fastspd;
  pbub1, pbub2, picon : ictpe;
  bub1, bub2, bub3, bub4, tile1, tile2, rob1, rob2 : ictpe;
  dot1, pop1, jump1, benem1 : ictpe;
  p2escape, rgone, switch, restart, tmpxok, ate, valop, begame : boolean;
  pl2poptimer : byte;
  pxspd : spdr;
  tmppdir, tmpjmppdir, pleft, pright, p2lt, p2rt, esc, exitgame : boolean;
  moved, jumpbubble, testcollide, bubblepause, bubblefull, jumppause : boolean;
  drawjump, boffright, boffleft, boffdown, boffup, waitretraceok, pl2 : boolean;
  rnum, rcnt, rbtmpcnt : robotrange;
  robots : array[robotrange] of robottype;
  rmoves : queuet;

procedure createqueue(var queue : queuet);
  begin
    with queue do
      begin
        front := maxqueue;
        rear := maxqueue;
      end;
  end;

function emptyqueue(queue : queuet) : boolean;
  begin
    with queue do
      emptyqueue := rear = front;
  end;

procedure enqueue(var queue : queuet; newelement : qelt);
  begin
    with queue do
      begin
        rear := (rear mod maxqueue) + 1;
        elements[rear] := newelement;
      end;
  end;

procedure dequeue(var queue : queuet; var deqelement : qelt);
  begin
    with queue do
      begin
        front := (front mod maxqueue) + 1;
        deqelement := elements[front];
      end;
  end;

procedure clearbuffer;
  begin
    asm
      mov es, seg0040;
      mov di, $1c;
      mov al, es : [di];
      mov di, $1a;
      mov es : [di], al;
    end;
  end;

procedure newint9; interrupt;
  begin
    memw[seg0040 : $17] := 0;
    inline($9c);
    oldint9;
    port[$20] := $20;
    keys[port[$60] mod $80] := port[$60] < $80;
    clearbuffer;
  end;

procedure initkeys;
  begin
    fillchar(keys, sizeof(keys), 0);
    getintvec(9, @oldint9);
    setintvec(9, @newint9);
  end;

procedure donekeys;
  begin
    setintvec(9, @oldint9);
  end;

function keydown : byte;
  var
    answer : byte;
  begin
    asm
      mov ah, 1;
      int 16h;
      mov al, 0;
      jz @keyfalse;
      @keytrue :
      mov al, true;
      jmp @keyexit;
      @keyfalse :
      mov al, false;
      @keyexit :
      mov [answer], al;
    end;
    keydown := lo(answer);
  end;

procedure newintr1b(flags, cs, ip, ax, bx, cx, dx, si, di, ds, es, bp : word);
  interrupt;
  begin end;

procedure newintr23(flags, cs, ip, ax, bx, cx, dx, si, di, ds, es, bp : word);
  interrupt;
  begin end;

procedure checkbreakfalse;
  begin
    getintvec($1b, oldintr1b);
    setintvec($1b, @newintr1b);
    getintvec($23, oldintr23);
    setintvec($23, @newintr23);
  end;

procedure nospeaker;
  begin
    asm
      in al, 61h;
      and al, 0fch;
      out 61h, al;
    end;
  end;

procedure delay(ms : word);
  begin
    asm
      mov ax, 1000;
      mul ms;
      mov cx, dx;
      mov dx, ax;
      mov ah, $86;
      int $15;
    end;
  end;

procedure intr6handler; interrupt;
  begin
    valop := false;
    asm
      add word ptr ss : [bp + 18], 3;
    end;
  end;

function isa8088 : boolean;
  var
    sp1, sp2 : word;
  begin
    asm
      mov [sp1], sp;
      push sp;
      pop [sp2];
    end;
    isa8088 := sp1 <> sp2;
  end;

function isa386 : boolean;
  begin
    if isa8088 then isa386 := false else
      begin
        valop := true;
        getintvec(6, @oldintr6handler);
        setintvec(6, addr(intr6handler));
        inline($0f / $20 / $c2);
        setintvec(6, @oldintr6handler);
        isa386 := valop;
      end;
  end;

procedure waitretrace;
  begin
    if waitretraceok then
      begin
        asm
          mov dx, 3dah;
          @waitret1 :
          in al, dx;
          and al, 08h;
          jnz @waitret1;
          @waitret2 :
          in al, dx;
          and al, 08h;
          jz @waitret2;
        end;
      end;
  end;

function checkvgamode : byte;
  var
    ok : word;
  begin
    asm
      mov ax, 1a00h;
      int 10h;
      cmp al, 1ah;
      jne @novga;
      mov ax, 0;
      mov [ok], ax;
      jmp @yesvga;
      @novga :
      mov ax, 1;
      mov [ok], ax;
      @yesvga :
      xor ax, ax;
    end;
    checkvgamode := lo(ok);
  end;

procedure videomode(mode : byte);
  begin
    waitretrace;
    asm
      xor ax, ax;
      mov al, [mode];
      int 10h;
    end;
  end;

procedure virtualmode;
  begin
    getmem(virscr1, scrnseg);
    vaddr1 := seg(virscr1^);
    getmem(virscr2, scrnseg);
    vaddr2 := seg(virscr2^);
  end;

procedure shutdown;
  begin
    freemem(virscr1, scrnseg);
    freemem(virscr2, scrnseg);
  end;

procedure assigncursor(cursor1, cursor2 : byte);
  begin
    asm
      mov ah, 01h;
      mov ch, [cursor1];
      mov cl, [cursor2];
      int 10h;
    end;
  end;

procedure cls(co : byte; whre : word);
  begin
    asm
      push es;
      mov cx, 32000;
      mov es, [whre];
      xor di, di;
      mov al, [co];
      mov ah, al;
      rep stosw;
      pop es;
    end;
  end;

procedure fillscreen(chr : char; co : byte; whre : word);
  begin
    asm
      mov es, [whre];
      xor di, di;
      mov al, [chr];
      mov ah, [co];
      mov cx, 80 * 25 * 2;
      rep stosw;
    end;
  end;

function getco(co, back : byte) : byte; assembler;
  asm
    mov al, [co];
    mov bl, [back];
    shl bl, 4;
    or al, bl;
  end;

procedure charyx(y, x : word; txt : char; co : byte; whre : word);
  begin
    asm
      mov es, [whre];
      mov ax, [y];
      mov bx, ax;
      shl ax, 7;
      shl bx, 5;
      add ax, bx;
      mov di, ax;
      mov ax, [x];
      shl ax, 1;
      add di, ax;
      mov al, [txt];
      mov ah, [co];
      stosw;
    end;
  end;

procedure switchscreen(source, dest : word);
  begin
    asm
      push ds;
      mov ax, [dest];
      mov es, ax;
      mov ax, [source];
      mov ds, ax;
      xor si, si;
      xor di, di;
      mov cx, 32000;
      rep movsw;
      pop ds;
    end;
  end;

procedure drawicon(var icon : ictpe; y, x, whre : word);
  begin
    asm
      push ds;
      push es;
      lds si, [icon];
      mov bx, [y];
      mov ax, [x];
      @icoredraw :
      push ax;
      mov ax, [whre];
      mov es, ax;
      mov ax, bx;
      mov bh, bl;
      xor bl, bl;
      shl ax, 1;
      shl ax, 1;
      shl ax, 1;
      shl ax, 1;
      shl ax, 1;
      shl ax, 1;
      add bx, ax;
      pop ax;
      add ax, bx;
      mov di, ax;
      mov dl, sq;
      xor ch, ch;
      mov cl, sq;
      cld;
      push ax;
      mov ax, cx;
      @icodrawloop :
      push di;
      mov cx, ax;
      @icolineloop :
      mov bl, byte ptr [si];
      or bl, bl;
      jnz @icostore;
      @iconopaint :
      inc si;
      inc di;
      loop @icolineloop;
      jmp @iconextline;
      @icostore :
      movsb;
      loop @icolineloop;
      @iconextline :
      pop di;
      dec dl;
      jz @icoexit;
      add di, 320;
      jmp @icodrawloop;
      @icoexit :
      pop ax;
      pop es;
      pop ds;
    end;
  end;

procedure getallpals(var palette);
  begin
    asm
      mov al, $ff;
      mov dx, $c6;
      out dx, al;
      mov dx, $3c7;
      mov al, 0;
      out dx, al;
      mov dx, $3c9;
      les di, [palette];
      mov cx, 768;
      @pals1 :
      in al, dx;
      mov [es : di], al;
      inc di;
      loop @pals1;
    end;
  end;

procedure setallpals(var palette);
  begin
    asm
      push ds;
      lds si, [palette];
      mov dx, $3c8;
      mov al, 0;
      out dx, al;
      inc dx;
      mov cx, 768;
      rep outsb;
      pop ds;
    end;
  end;

procedure fadeupon(var pal : tpalette; co1, co2 : byte);
  var
    tmp2, tmp3 : byte;
    cp : tpalette;
  begin
    getallpals(cp);
    for tmp2 := co1 to co2 do
      for tmp3 := fadecycle1 to fadecycle2 do
        if cp[tmp2, tmp3] > pal[tmp2, tmp3] then dec(cp[tmp2, tmp3]);
        if cp[tmp2, tmp3] < pal[tmp2, tmp3] then inc(cp[tmp2, tmp3]);
    setallpals(cp);
  end;

procedure fade(var pal : tpalette; co1, co2 : byte);
  var
    tmp1, tmp2, tmp3 : byte;
    cp : tpalette;
  begin
    for tmp1 := fadestart to fadeend do
      begin
        getallpals(cp);
        for tmp2 := co1 to co2 do
          begin
            for tmp3 := fadecycle1 to fadecycle2 do
              if cp[tmp2, tmp3] > pal[tmp2, tmp3] then dec(cp[tmp2, tmp3]);
              if cp[tmp2, tmp3] < pal[tmp2, tmp3] then inc(cp[tmp2, tmp3]);
          end;
        fadeupon(pal, co1, co2);
        delay(fadedval);
        waitretrace;
        setallpals(cp);
      end;
  end;

procedure prt(y, x : word; msg : string; co : byte; whre : word);
  var
    loop1 : byte;
    strlen : byte absolute msg;
  begin
    for loop1 := 1 to strlen do
      charyx(y, x + loop1, msg[loop1], co, whre);
  end;

type
  optyr = 0..(opt2val * opinc) + opinc;

var
  cursory : optyr;
  optwait, optspd, optplayr : boolean;

procedure opts(opchc : boolean; whcop : optyr; stt, stf : string; whre : word);
  begin
    case opchc of
      true : prt(opy + (opinc * whcop), selx, stt, getco(ctsel, cbsel), whre);
      false : prt(opy + (opinc * whcop), selx, stf, getco(ctsel, cbsel), whre);
    end;
  end;

procedure drawoptions(whre : word);
  begin
    opts(optspd, opt1val, casespd1, casespd2, whre);
    opts(optplayr, opt2val, caseplr1, caseplr2, whre);
  end;

procedure drawsubtitle(subtitle : string; whcop : optyr; whre : word);
  begin
    prt(opy + (opinc * whcop), optionx, subtitle, getco(ctopt, cbopt), whre);
  end;

procedure menu;
  var
    ytmp : opt1val + opy..(opt2val * opinc) + opy;
    xtmp : cursorx..cursorx;
  begin
    videomode(textmode);
    assigncursor(curs3, curs4);
    fillscreen(backchr, getco(ctback, cbback), textscreen);
    cursory := opt1val;
    prt(titley, titlex, titlemsg, getco(cttitle, cbtitle), textscreen);
    prt(phrasey, phrasex, phrasemsg, getco(ctphrase, cbphrase), textscreen);
    prt(phrase2y, phrase2x, ph2msg, getco(ctphrase2, cbphrase2), textscreen);
    drawsubtitle(optmsg1, opt1val, textscreen);
    drawsubtitle(optmsg2, opt2val, textscreen);
    clearbuffer;
    repeat
      drawoptions(textscreen);
      ytmp := cursory + opy;
      xtmp := cursorx;
      prt(cursory + opy, cursorx, chrtab, getco(ctarrow, cbarrow), textscreen);
      if keys[ktab] then
        begin
          keys[ktab] := false;
          inc(cursory, opinc);
          if cursory > opt2val * opinc then cursory := opt1val;
          prt(ytmp, xtmp, chrtabdel, getco(cttabdel, cbtabdel), textscreen);
        end;
      if keys[kright] then
        begin
          keys[kright] := false;
          case cursory of
            opt1val * opinc : optspd := not optspd;
            opt2val * opinc : optplayr := not optplayr;
          end;
        end;
      exitgame := keys[kesc];
      begame := keys[kenter];
    until exitgame or begame;
  end;

procedure assignoptions;
  begin
    case optspd of
      true :
        begin
          maindval := delayset;
          fadedval := fadewait;
        end;
      false :
        begin
          maindval := 0;
          fadedval := 0;
        end;
    end;
    waitretraceok := optspd;
    case optplayr of
      true : rnum := optplayr1;
      false : rnum := rnummax;
    end;
    pl2 := optplayr;
  end;

const
  level1 : levtype =
    ((b1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,b1),
     (b1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,b1),
     (b1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,b1),
     (b1,0,0,0,0,0,0,0,0,a1,a1,0,0,0,0,0,0,0,0,b1),
     (b1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,b1),
     (b1,0,0,0,0,0,0,0,0,a1,a1,0,0,0,0,0,0,0,0,b1),
     (b1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,b1),
     (b1,0,0,0,0,0,0,a1,a1,a1,a1,a1,a1,0,0,0,0,0,0,b1),
     (b1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,b1),
     (b1,0,0,0,a1,a1,a1,a1,a1,a1,a1,a1,a1,a1,a1,a1,0,0,0,b1),
     (b1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,b1),
     (b1,b1,b1,b1,b1,b1,b1,b1,b1,b1,b1,b1,b1,b1,b1,b1,b1,b1,b1,b1));

{ The dinosaur, the robot and the bubble as the model writes them, if there is a number or a word for them }
procedure imagineicons;
  var
    which : longint;
    shape : string;
  begin
    which := chosen(paramstr(1));
    imagine('dinosaur', which, shape);
    draw(bub1, shape, pc, bl, 0);
    mirror(bub1, bub3);
    walk(shape);
    draw(bub2, shape, pc, bl, 0);
    mirror(bub2, bub4);
    imagine('robot', which, shape);
    draw(rob1, shape, rb, rw, bl);
    mirror(rob1, rob2);
    imagine('bubble', which, shape);
    draw(dot1, shape, bu, 0, sh);
    draw(benem1, copy(shape, 1, pos('C', shape) - 1) +
      'C 54 b4 b8 58 C 69 a9 bc 5c', be, 0, rb);
  end;

procedure makeicons;
  begin
    draw(bub1, 'A 09 46 86 a5 b2 c1 f2 f4 d4 d8 cb cg ag ac 7c 7g 5g 5b 2a' +
      'B d2 e2 e3 d3', pc, bl, 0);
    draw(bub2, 'A 07 46 86 a5 b2 c1 f2 f4 d4 d8 cb bg 9g 9c 5c 4g 2g 3b 29' +
      'B d2 e2 e3 d3', pc, bl, 0);
    mirror(bub1, bub3);
    mirror(bub2, bub4);
    draw(tile1, 'A 00 g0 g6 06', ti, 0, 0);
    draw(tile2, 'A 00 g0 gg 0g', ti, 0, 0);
    draw(rob1, 'A 70 90 92 72 A 32 d2 d7 37 A 48 c8 ec 2c' +
      'B 2c ec fe fg 1g 1e C 53 73 75 55', rb, rw, bl);
    mirror(rob1, rob2);
    draw(dot1, 'A 50 b0 g5 gb bg 5g 0b 05 B 61 a1 f6 fa af 6f 1a 16' +
      'C 34 53 63 35', bu, 0, sh);
    draw(pop1, 'A 70 90 84 A g7 g9 c8 A 9g 7g 8c A 09 07 48' +
      'B 21 65 56 12 B e1 f2 b6 a5 B fe ef ab ba B 1e 2f 6b 5a', sh, sp, 0);
    draw(jump1, 'A 00 20 11 A 41 61 54 A 70 90 83 A a1 c1 b4 A e0 g0 f1',
      sh, 0, 0);
    draw(benem1, 'A 50 b0 g5 gb bg 5g 0b 05 B 61 a1 f6 fa af 6f 1a 16' +
      'C 54 b4 b8 58 C 69 a9 bc 5c', be, 0, rb);
    if paramcount > 0 then imagineicons;
  end;

procedure drawscr(lev : levtype; picon : ictpe; fl : byte; whre : word);
  var
    ycount, xcount : word;
  begin
    for ycount := 0 to scryconmax do
      for xcount := 0 to scrxconmax do
        if lev[ycount, xcount] = fl then
          drawicon(picon, ycount * sq, xcount * sq, whre);
  end;

procedure switchdir;
  begin
    case pdir of
      left :
        begin
          pbub1 := bub3;
          pbub2 := bub4;
        end;
      right :
        begin
          pbub1 := bub1;
          pbub2 := bub2;
        end;
    end;
  end;

procedure switchdino;
  begin
    case switch of
      true : picon := pbub1;
      false : picon := pbub2;
    end;
  end;

function abletomoveleftright(val : byte) : boolean;
  begin
    abletomoveleftright :=
      (level[tpy3, tpx1] <> val) and
      (level[tpy3, tpx2] <> val) and
      (level[tpy4, tpx1] <> val) and
      (level[tpy4, tpx2] <> val);
  end;

procedure assigntp(y, ymax, x, xmax : word; xadd : posadd; v1, v2 : byte);
  begin
    tpy3 := (y + ymax) div sq;
    tpy4 := y div sq;
    tpx1 := (x + xadd + xmax) div sq;
    tpx2 := (x + xadd) div sq;
    tpx3 := (x + xmax) div sq;
    tpx4 := x div sq;
    tmpxok := abletomoveleftright(v1) and abletomoveleftright(v2);
  end;

procedure dokey(var kl, kr : boolean; k1, k2 : keypos);
  begin
    kl := keys[k1];
    kr := keys[k2];
  end;

function sqcky(y : scryr) : boolean;
  begin
    case pyadd of
      slowspd : sqcky := y mod sq = 0;
      normspd : sqcky := (y mod sq = 0) or ((y + 1) mod sq = 0);
      fastspd : sqcky := (y mod sq = 0) or ((y + 1) mod sq = 0) or
        ((y + 2) mod sq = 0);
    end;
  end;

function tilerng(yp1, yp2 : scryr; xp1, xp2 : scrxr) : boolean;
  begin
    tilerng :=
      (yp1 <= yp2 + sqdiv2) and
      (yp2 + sqdiv2 <= yp1 + sq) and
      (xp1 <= xp2 + sqdiv2) and
      (xp2 + sqdiv2 <= xp1 + sq);
  end;

function bnear(diff : scryr; chkbubble : boolean) : boolean;
  begin
    with blist[bcount] do
      begin
        if chkbubble then
          begin
            tmpbypos := blist[counttmp].bypos;
            tmpbxpos := blist[counttmp].bxpos;
          end else
            begin
              tmpbypos := pypos;
              tmpbxpos := pxpos;
            end;
        boffdown := ((tmpbypos - bypos) <= diff) and ((tmpbypos - bypos) >= 0);
        boffup := ((bypos - tmpbypos) <= diff) and ((bypos - tmpbypos) >= 0);
        boffright := ((tmpbxpos - bxpos) <= diff) and ((tmpbxpos - bxpos) >= 0);
        boffleft := ((bxpos - tmpbxpos) <= diff) and ((bxpos - tmpbxpos) >= 0);
        bnear := (boffup and (boffright or boffleft)) or
          (boffdown and (boffright or boffleft)) or (boffleft and (boffup or
            boffdown)) or (boffright and (boffup or boffdown));
      end;
  end;

procedure collidetiles(chkbubble : boolean);
  begin
    with blist[bcount] do
      begin
        if boffup then
          begin
            if bypos < 198 - sq then inc(bypos, bspd);
            if chkbubble and (blist[counttmp].bypos > 1) then
              dec(blist[counttmp].bypos, bspd);
          end;
        if boffdown then
          begin
            if bypos > 1 then dec(bypos, bspd);
            if chkbubble and (blist[counttmp].bypos < 198 - sq) then
              inc(blist[counttmp].bypos, bspd);
          end;
        if boffleft then
          begin
            if bxpos < 318 - sq then inc(bxpos, bspd);
            if chkbubble and (blist[counttmp].bxpos > 1) then
              dec(blist[counttmp].bxpos, bspd);
          end;
        if boffright then
          begin
            if bxpos > 1 then dec(bxpos, bspd);
            if chkbubble and (blist[counttmp].bxpos < 318 - sq) then
            inc(blist[counttmp].bxpos, bspd);
          end;
      end;
  end;

function rsqcky(y : scryr) : boolean;
  begin
    rsqcky := y mod sq = 0;
  end;

procedure initgame;
  begin
    if not isa386 or (checkvgamode <> noway) then halt(haltvalue);
    assigncursor(curs1, curs2);
    nospeaker;
    makeicons;
    writeln(intromsg1);
    repeat until keydown = yup;
    initkeys;
    randomize;
    optspd := startoptspeed;
    optplayr := startoptplayer;
    waitretraceok := true;
    exitgame := false;
    begame := false;
    virtualmode;
  end;

procedure initvars;
  begin
    assignoptions;
    restart := begame;
  end;

procedure initlevel;
  begin
    videomode(vgamode);
    waitretrace;
    cls(clscolor1, vgascreen);
    cls(clscolor2, vaddr1);
    cls(clscolor3, vaddr2);
    level := level1;
    pypos := 160;
    pxpos := 16;
    pxspd := normspd;
    grounded := true;
    jumping := false;
    falling := false;
    keepmoving := false;
    pdir := right;
    switch := false;
    drawscr(level, tile2, b1, vaddr2);
    drawscr(level, tile1, a1, vaddr2);
    ate := false;
    jumppause := false;
    bubblepause := false;
    jumpbubble := false;
    clearbuffer;
    drawjump := false;
    p2escape := true;
    for bcount := 1 to bubblemax do
      blist[bcount].bexist := false;
    for rcnt := 1 to rnum do
      with robots[rcnt] do
        begin
          rypos := 160;
          rxpos := 320 - sqtimes2;
          rmove := rleft;
          rdir := left;
          rgrounded := true;
          if pl2 then rmove := rpause else
            case rcnt of
              1 :
                begin
                  rypos := 0;
                  rxpos := sq;
                  rmove := rfall;
                  rdir := right;
                  rgrounded := false;
                end;
              2 :
                begin
                  rypos := 0;
                  rxpos := 160 - sqdiv2;
                  rmove := rfall;
                  rdir := left;
                  rgrounded := false;
                end;
              3 :
                begin
                  rypos := 0;
                  rxpos := 320 - sqtimes2;
                  rmove := rfall;
                  rdir := left;
                  rgrounded := false;
                end;
            end;
          rtimer := 0;
          ractive := true;
          renclosed := false;
        end;
  end;

begin
  checkbreakfalse;
  initgame;
  repeat
    menu;
    initvars;
    while restart do
      begin
        initlevel;
        repeat
          tmpy := (pypos + sqdiv2) div sq;
          tmpx := (pxpos + sqdiv2) div sq;
          switchscreen(vaddr2, vaddr1);
          switch := not switch;
          switchdir;
          switchdino;
          rgone := true;
          for rcnt := 1 to rnum do
            with robots[rcnt] do
              begin
                if ractive and not renclosed then
                  if rdir = left then drawicon(rob1, rypos, rxpos, vaddr1) else
                    drawicon(rob2, rypos, rxpos, vaddr1);
                rgone := rgone and not robots[rcnt].ractive;
              end;
          for bcount := 1 to bubblemax do
            with blist[bcount] do
              if bexist then
                begin
                  if bpop then
                    begin
                      bexist := false;
                      drawicon(pop1, bypos, bxpos, vaddr1);
                    end else
                      if benemy then drawicon(benem1, bypos, bxpos, vaddr1) else
                        drawicon(dot1, bypos, bxpos, vaddr1);
                end;
          drawicon(picon, pypos, pxpos, vaddr1);
          if drawjump then
            begin
              drawicon(jump1, pypos + sq, pxpos, vaddr1);
              drawjump := false;
            end;
          waitretrace;
          switchscreen(vaddr1, vgascreen);
          esc := keys[kesc];
          dokey(pleft, pright, kleft, kright);
          if pright then pdir := right;
          if pleft then pdir := left;
          if jumppause and grounded then jumppause := keys[kjump];
          if bubblepause then bubblepause := keys[kbubble];
          if pdir = right then pxadd := pxspd else pxadd := -pxspd;
          assigntp(pypos, ypmax, pxpos, xpmax, pxadd, b1, b1);
          tmppdir := (pright and (pdir = right)) or (pleft and (pdir = left));
          if tmpxok and ((tmppdir and not jumping) or (jumping and keepmoving))
            then inc(pxpos, pxadd);
          if (keys[kjump] and grounded and not jumppause) or jumpbubble then
            begin
              drawjump := true;
              jumppause := true;
              pyadd := fastspd;
              if tmppdir then
                begin
                  pxadd := normspd;
                  moveforwardjump := true;
                  keepmoving := true;
                end;
              jumpbubble := false;
              groundpos := pypos;
              grounded := false;
              rising := true;
              jumping := true;
              jumpdir := pdir;
            end;
          if jumping then
            begin
              tmpjmppdir := (pright and (jumpdir = right)) or (pleft and
                (jumpdir = left));
              moveforwardjump := moveforwardjump and tmpjmppdir;
              if not moveforwardjump then pxspd := slowspd;
              if tmpjmppdir then keepmoving := true;
              if rising then dec(pypos, pyadd) else inc(pypos, pyadd);
              if (pleft and (jumpdir = right)) or (pright and (jumpdir = left))
                then keepmoving := false;
              case groundpos - pypos of
                0 :
                  begin
                    jumping := false;
                    pxspd := normspd;
                    grounded := true;
                    keepmoving := false;
                  end;
                15 : pyadd := fastspd;
                16 : pyadd := normspd;
                29 : pyadd := normspd;
                30 : pyadd := slowspd;
                32 : rising := false;
              end;
              if pypos <= 3 then
                begin
                  falling := true;
                  jumping := false;
                  grounded := false;
                  pxspd := slowspd;
                  pyadd := slowspd;
                end;
              if sqcky(pypos) and ((level[tmpy + 1, tmpx] = a1) or
                (level[tmpy + 1, tmpx] = b1)) then
                  begin
                    grounded := true;
                    groundpos := pypos;
                    jumping := false;
                    keepmoving := false;
                    pxspd := normspd;
                  end;
            end;
          if not jumping and (pypos = groundpos) and
            (level[tmpy + 1, tmpx] = 0) then
              begin
                falling := true;
                grounded := false;
                jumping := false;
                pyadd := slowspd;
                pxspd := slowspd;
              end;
          if falling then
            begin
              inc(pypos, pyadd);
              if sqcky(pypos) and ((level[tmpy + 1, tmpx] = b1) or
                (level[tmpy + 1, tmpx] = a1)) then
                  begin
                    keepmoving := false;
                    grounded := true;
                    groundpos := pypos;
                    falling := false;
                    pxspd := normspd;
                  end;
            end;
          if keys[kbubble] and not bubblepause then
            begin
              bubblepause := true;
              bubblefull := true;
              for bcount := 1 to bubblemax do
                with blist[bcount] do
                  begin
                    if bexist = false then bubblenum := bcount;
                    bubblefull := (bubblefull and bexist)
                      or (bexist and bactive);
                  end;
                if not bubblefull then
                  with blist[bubblenum] do
                    begin
                      bplayerpop := false;
                      bstart := false;
                      bexist := true;
                      bactive := true;
                      bypos := pypos;
                      bdir := pdir;
                      if bdir = right then bxpos := pxpos + sqdiv2
                        else bxpos := pxpos - sqdiv2;
                      btimer := 0;
                      benemy := false;
                      if ((pxpos < sqtimes2 - 8) and (pdir = left)) or
                        ((pxpos > 327 - sqtimes3) and (pdir = right)) then
                          begin
                            if pdir = left then bxpos := sq
                              else bxpos := 319 - sqtimes2;
                            bpop := true
                          end else bpop := false;
                    end;
            end;
          for bcount := 1 to bubblemax do
            with blist[bcount] do
              begin
                if bexist and not bpop then
                  begin
                    inc(btimer);
                    if bactive and bstart then
                      begin
                        for rbtmpcnt := 1 to rnum do
                          with robots[rbtmpcnt] do
                            if tilerng(rypos, bypos, rxpos, bxpos) and ractive
                              and not renclosed and not benemy then
                                begin
                                  brobotnum := rbtmpcnt;
                                  benemy := true;
                                  renclosed := true;
                                  if pl2 then pl2poptimer := 0;
                                end;
                        case bdir of
                          right : if bxpos < 319 - sq then inc(bxpos, bfrmspd);
                          left : if bxpos > sq then dec(bxpos, bfrmspd);
                        end;
                      end;
                    if (btimer = sq) or ((bdir = right) and
                      (bxpos >= 319 - sqtimes2)) or ((bdir = left)
                        and (bxpos <= sq)) then bactive := false;
                    if not bactive then
                      begin
                        if (bypos - pypos <= sq) and (bypos - pypos >= 0)
                          and (abs(bxpos - pxpos) < sqdiv2) and keys[kjump] and
                            not falling then
                              begin
                                jumpbubble := true;
                                keepmoving := false;
                              end;
                        if bnear(sqdiv2, false) then collidetiles(false);
                        if bypos > sq then dec(bypos) else
                          if bxpos <= 160 - sqdiv2 then inc(bxpos)
                            else dec(bxpos);
                        testcollide := true;
                        for counttmp := 1 to bubblemax do
                          if (bcount <> counttmp) and blist[counttmp].bexist
                            and testcollide then
                              case blist[counttmp].bpop of
                                true :
                                  if bnear(sq - 3, true) then
                                    begin
                                      bpop := true;
                                      if benemy then
                                        if blist[counttmp].bplayerpop then
                                          robots[brobotnum].ractive := false
                                            else bpop := false;
                                      testcollide := false;
                                    end;
                                false :
                                  if bnear(sqdiv2, true) then
                                    begin
                                      collidetiles(true);
                                      testcollide := false;
                                    end;
                              end;
                        if tilerng(pypos, bypos, pxpos, bxpos) then
                          begin
                            bpop := true;
                            bplayerpop := true;
                            if benemy then robots[brobotnum].ractive := false;
                          end else if (btimer >= 1000) or
                            (pl2 and (pl2poptimer >= 10) and benemy) then
                              begin
                                bpop := true;
                                if benemy then with robots[brobotnum] do
                                  begin
                                    rypos := bypos;
                                    rxpos := bxpos;
                                    rmove := rfall;
                                    rgrounded := false;
                                    renclosed := false;
                                  end;
                              end;
                      end;
                    bstart := true;
                  end;
              end;
          for rcnt := 1 to rnum do
            with robots[rcnt] do if ractive and not renclosed then
              begin
                if not ate then ate := tilerng(pypos, rypos, pxpos, rxpos);
                rtmpy := (rypos + sqdiv2) div sq;
                rtmpx := (rxpos + sqdiv2) div sq;
                if (rypos = rgroundpos) and (level[rtmpy + 1, rtmpx] = 0) then
                  begin
                    rmove := rfall;
                    rgrounded := false;
                  end;
                if rgrounded then
                  begin
                    if rtimer = rtmmax then
                      begin
                        if not pl2 then
                          begin
                            createqueue(rmoves);
                            if (level[rtmpy - 1, rtmpx] = a1) and
                              (pypos < rypos) then enqueue(rmoves, rjmpup);
                            if pxpos > rxpos then
                              begin
                                enqueue(rmoves, rjmpright);
                                enqueue(rmoves, rrght);
                              end else
                                begin
                                  enqueue(rmoves, rjmpleft);
                                  enqueue(rmoves, rleft);
                                end;
                            moved := false;
                            repeat
                              dequeue(rmoves, rtmpmove);
                              if (trunc(random(2)) = 1) and not moved then
                                begin
                                  rmove := rtmpmove;
                                  moved := true;
                                end;
                            until emptyqueue(rmoves) or moved;
                            if not moved then rmove := rpause;
                          end else
                            begin
                              rmove := rpause;
                              if keys[k2jump] and (level[rtmpy - 1, rtmpx] = a1)
                                then rmove := rjmpup;
                              if keys[k2right] then
                                if keys[k2jump] then rmove := rjmpright else
                                  rmove := rrght;
                              if keys[k2left] then
                                if keys[k2jump] then rmove := rjmpleft else
                                  rmove := rleft;
                            end;
                        if (rmove = rjmpup) or (rmove = rjmpleft) or
                          (rmove = rjmpright) then
                            begin
                              rgroundpos := rypos;
                              rrisin := true;
                              rgrounded := false;
                            end;
                        if (rmove = rleft) or (rmove = rjmpleft) then
                          rdir := left;
                        if (rmove = rrght) or (rmove = rjmpright) then
                          rdir := right;
                        rtimer := 0;
                      end;
                    if not pl2 then
                      begin
                        if (level[rtmpy, rtmpx - 1] = b1) and (rdir = left) and
                          (rmove <> rjmpleft) then
                            begin
                              if (trunc(random(2)) = 1) then rmove := rrght else
                                begin
                                  rmove := rjmpright;
                                  rgroundpos := rypos;
                                  rrisin := true;
                                  rgrounded := false;
                                end;
                              rdir := right;
                              rtimer := 0;
                            end;
                        if (level[rtmpy, rtmpx + 1] = b1) and (rdir = right) and
                          (rmove <> rjmpright) then
                            begin
                              if (trunc(random(2)) = 1) then rmove := rleft else
                                begin
                                  rmove := rjmpleft;
                                  rgroundpos := rypos;
                                  rrisin := true;
                                  rgrounded := false;
                                end;
                              rdir := left;
                              rtimer := 0;
                            end;
                      end;
                  end;
                case rmove of
                  rrght :
                    if rxpos < 319 - sqtimes2 then
                      begin
                        inc(rxpos, normspd);
                        inc(rtimer);
                        if pl2 then rtimer := rtmmax;
                      end else rtimer := rtmmax;
                  rleft :
                    if rxpos > sq then
                      begin
                        dec(rxpos, normspd);
                        inc(rtimer);
                        if pl2 then rtimer := rtmmax;
                      end else rtimer := rtmmax;
                  rjmpup :
                    begin
                      dec(rypos, slowspd);
                      if rgroundpos - rypos = sqtimes2 then
                        begin
                          rrisin := false;
                          rtimer := rtmmax;
                          rgrounded := true;
                          rgroundpos := rypos;
                          if not pl2 then
                            begin
                              rmove := rpause;
                              rtimer := 0;
                            end;
                        end;
                    end;
                  rfall :
                    begin
                      inc(rypos, slowspd);
                      if rsqcky(rypos) and ((level[rtmpy + 1, rtmpx] = b1) or
                        (level[rtmpy + 1, rtmpx] = a1)) then
                          begin
                            rgrounded := true;
                            rtimer := rtmmax;
                            rgroundpos := rypos;
                          end;
                    end;
                  rpause :
                    begin
                      if rtimer < rtmmax then inc(rtimer) else rtimer := 0;
                      if pl2 then rtimer := rtmmax;
                    end;
                end;
                if (rmove = rjmpright) or (rmove = rjmpleft) then
                  begin
                    if (rmove = rjmpleft) and (rxpos > sq)
                      then dec(rxpos, normspd);
                    if (rmove = rjmpright) and (rxpos < 319 - sqtimes2)
                      then inc(rxpos, normspd);
                    if rrisin then dec(rypos, normspd) else inc(rypos, normspd);
                    case rgroundpos - rypos of
                      0 :
                        begin
                          rtimer := rtmmax;
                          rgrounded := true;
                        end;
                      sq : rrisin := false;
                    end;
                  end;
              end else if pl2 and renclosed and not keys[k2jump] then
                begin
                  if keys[k2left] and not keys[k2right] and p2escape then
                    begin
                      p2escape := false;
                      inc(pl2poptimer);
                    end;
                  if keys[k2right] and not keys[k2left] and not p2escape then
                    begin
                      p2escape := true;
                      inc(pl2poptimer);
                    end;
                end;
          delay(maindval);
        until esc or ate or rgone;
        restart := false;
        if not esc and not ate then
          fade(blackpal, fadeconw, fadecon1) else
            fade(blackpal, fadecone, fadecon2);
      end;
  until exitgame;
  shutdown;
  videomode(textmode);
  donekeys;
end.