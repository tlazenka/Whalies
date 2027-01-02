{$r-,s-,i-,q-,g+,f+}
program bubble;

uses
  dos, polygons, sprites;

type
  pmoves = (vertu, vertd, horr, horl, none);
  qelt = (up, down, left, right, nope);

const
  delayset = 25;
  fadewait = 0;
  sq = 16;
  sqtimessq = sq * sq;
  sqdiv2 = sq div 2;
  xpmax = 15;
  ypmax = 15;
  ytmax = 9;
  xtmax = 18;
  tydf = 0;
  txdf = 0;
  swbncwhlup = 1;
  swbncwhldn = 15;
  ybnup = 3;
  ybndn = 7;
  d1y = 1;
  d1x = 1;
  d2y = 1;
  d2x = 18;
  d3y = 9;
  d3x = 18;
  d4y = 9;
  d4x = 1;
  hlv = 1;
  holeswitch = 3;
  ydivv = 5;
  xdivv = 9;
  wfleey = 5;
  wfleex = 10;
  yhole = 10;
  xhole = 9;
  z1 = 5;
  z2 = 10;
  z3 = 11;
  z4 = 12;
  ttmpyposstart = 5;
  ttmpxposstart = 10;
  at = -1;
  t1 = 4;
  t2 = 5;
  t3 = 6;
  t4 = 7;
  t5 = 8;
  t6 = 9;
  t7 = 10;
  t8 = 11;
  t9 = 12;
  t10 = 13;
  swhl = 2;
  twhl = 1;
  dwhl = 3;
  hwhl = 4;
  maxloopnum = 2;
  trapy = 5;
  trapx = 11;
  blinkyinc = 2;
  blinkc1 = 16;
  blinkc2 = 145;
  blinktime = 100;
  startdtime = 300;
  scryconmax = 10;
  scrxconmax = 19;
  scrymin = 0;
  scrxmin = 0;
  scrymax = 199;
  scrxmax = 319;
  vgascreen = $a000;
  textscreen = $b800;
  scrnseg = 64000;
  vgamode = $13;
  textmode = $3;
  startlevel = 0;
  levnum = 4;
  starttime = 0;
  timeinc = 1000;
  timertest = 0;
  maxtime = 7 * timeinc;
  timerloc = sq * 11;
  ctimerblock = sq * 13;
  timermax = 4;
  maxtimeblock = 6;
  clscolor1 = 0;
  clscolor2 = 0;
  clscolor3 = 0;
  maxqueue = 20;
  pstartypos = 5;
  pstartxpos = 1;
  p2startypos = 5;
  p2startxpos = 10;
  p1startscore = 0;
  p2startscore = 0;
  pstartyadd = 0;
  pstartxadd = 0;
  pstartcmve = none;
  pstartnmve = none;
  p2std = nope;
  p1scoreypos = 0;
  p1scorexpos = 0;
  p2scoreypos = 0;
  p2scorexpos = 19;
  p2speed = 4;
  maxpspeed = 4;
  whlspdfactor = 2;
  whldiv = 2;
  startdots = 0;
  fadestart = 0;
  fadeend = 63;
  fadecycle1 = 0;
  fadecycle2 = 2;
  fadecon1 = 245;
  fadecon2 = 245;
  fadeconw = 6;
  fadecone = 0;
  b = 1;
  e = 16;
  d = 15;
  dot = 2;
  p = 14;
  n = 135;
  bw = 16;
  te = 5;
  tw = 1;
  bu = 1;
  startcol = 170;
  colinc = 10;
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
  k2up = 17;
  k2dw = 31;
  k2lt = 30;
  k2rt = 32;
  maxscore = 4;
  ratio2 = 5;
  ratio1 = 6;
  maxwhlnum = 4;
  cmax = 255;
  pc = 2;
  swc1 = 7;
  swc2 = 21;
  swc3 = 137;
  swc4 = 110;
  swcp2 = 120;
  wf = 15;
  w1start1ypos = 5;
  w1start1xpos = 10;
  w2start1ypos = 5;
  w2start1xpos = 10;
  w3start1ypos = 5;
  w3start1xpos = 10;
  w4start1ypos = 5;
  w4start1xpos = 10;
  w1std = right;
  w2std = right;
  w3std = right;
  w4std = right;
  w1speed = 1;
  w2speed = 1;
  w3speed = 2;
  w4speed = 2;
  rndseed1 = 2;
  rndseed2 = 4;
  rndpick1 = 0;
  rndpick2 = 1;
  rndpick3 = 2;
  rndpick4 = 3;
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
  cbtitle = 3;
  titlemsg = '[bubble]';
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
  optpspeed1 = 2;
  optpspeed2 = 2;
  optplayr1 = 1;
  ctarrow = 3;
  cbarrow = 0;
  chrtab = chr(16);
  cttabdel = ctback;
  cbtabdel = cbback;
  chrtabdel = backchr;

type
  ictpe = array[1..sqtimessq] of byte;
  virtual = array[1..scrnseg] of byte;
  virptr = ^virtual;
  scryconr = 0..scryconmax;
  scrxconr = 0..scrxconmax;
  levtype = array[scryconr, scrxconr] of byte;
  levrange = 1..levnum;
  tvalrng = -1..256;
  tyrange = 1..ytmax;
  txrange = 1..xtmax;
  tarrt = array[tyrange, txrange] of tvalrng;
  tvadd = -1..1;
  levelvals = record
    levelnum : levtype;
    leveltracknum, level2tracknum, level3tracknum : tarrt;
  end;
  scryr = scrymin..scrymax;
  scrxr = scrxmin..scrxmax;
  spdr = 1..maxpspeed;
  posadd = -whlspdfactor * maxpspeed..whlspdfactor * maxpspeed;
  scorerange = 0..maxscore;
  tcolor = array[fadecycle1..fadecycle2] of byte;
  tpalette = array[0..cmax] of tcolor;
  keypos = 0..127;
  indextype = 1..maxqueue;
  queuet = record
    elements : array[indextype] of qelt;
    front, rear : indextype;
  end;
  whlr = 1..maxwhlnum;
  whaletype = record
    wyp : scryr;
    wxp : scrxr;
    wd, dir : qelt;
    wcol : byte;
    wspeed : posadd;
    wshiny, wate, wbool : boolean;
  end;

var
  randdir, bc, dots, totdots, ttempy1, ttempx1, ttempy2, ttempx2 : byte;
  keys : array[0..$80 - 1] of boolean;
  oldint9, oldintr6handler : procedure;
  oldintr1B, oldintr23 : pointer;
  virscr1, virscr2, textscr1 : virptr;
  maindval, fadedval, vaddr1, vaddr2, taddr1, count, dtime : word;
  blackpal : tpalette;
  waitretraceok, pl2, dtimeok, blinky, godown, goup, bounce : boolean;
  tarray, t2arr, t3arr : tarrt;
  countxright, countyup, cntx2, cnty2, numloops, blinkyval : byte;
  counttemp, ttest, trackval : tvalrng;
  ytpos, ttmpypos : tyrange;
  xtpos, ttmpxpos : txrange;
  trackok, lookbounce : boolean;
  pypos, ytmp : scryr;
  pxpos, xtmp, timerblock : scrxr;
  pyadd, pxadd : -maxpspeed..maxpspeed;
  p1score, p2score : scorerange;
  picon, pat1, whl1 : ictpe;
  bub1, bub2, dot1, dot2, blank1, timer1, whlicon : ictpe;
  num0, num1, num2, num3, num4 : ictpe;
  switch, restart, tmpyok, tmpxok, moved, ate, valop, begame : boolean;
  tmr : 0..maxtime;
  timerpos : 0..timermax;
  tpy1, tpy2, tpy3, tpy4, tmpy, wtmpy : scryconr;
  tpx1, tpx2, tpx3, tpx4, tmpx, wtmpx : scrxconr;
  level : levtype;
  cmve, nmve : pmoves;
  wyadd, wxadd : posadd;
  pspeed : spdr;
  dy : -scryconmax..scryconmax;
  dx : -scrxconmax..scrxconmax;
  wmoves : queuet;
  pup, pdown, pleft, pright, p2up, p2dw, p2lt, p2rt, esc, exitgame : boolean;
  whlnum, wcnt : whlr;
  whales : array[whlr] of whaletype;
  levels : array[levrange] of levelvals;
  levcount : levrange;
  thelev : 0..levnum;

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
          pspeed := optpspeed1;
          maindval := delayset;
          fadedval := fadewait;
        end;
      false :
        begin
          pspeed := optpspeed2;
          maindval := 0;
          fadedval := 0;
        end;
    end;
    waitretraceok := optspd;
    case optplayr of
      true : whlnum := optplayr1;
      false : whlnum := maxwhlnum;
    end;
    pl2 := optplayr;
  end;

const
  level1 : levtype =
    ((b,b,b,b,b,b,b,b,b,d,b,b,b,b,b,b,b,b,b,b),
     (b,p,2,2,2,2,2,2,b,2,b,2,2,2,2,2,2,2,p,b),
     (b,2,b,2,b,b,b,2,b,2,b,2,b,b,b,2,b,b,2,b),
     (b,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,b,b,2,b),
     (b,2,b,2,b,b,2,b,2,b,b,b,2,b,b,2,2,2,2,b),
     (b,2,b,2,b,b,2,b,2,b,0,e,2,b,b,2,b,b,2,b),
     (b,2,b,2,b,b,2,b,2,b,b,b,2,b,b,2,2,2,2,b),
     (b,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,b,b,2,b),
     (b,2,b,2,b,b,b,2,b,2,b,2,b,b,b,2,b,b,2,b),
     (b,p,2,2,2,2,2,2,b,2,b,2,2,2,2,2,2,2,p,b),
     (b,b,b,b,b,b,b,b,b,d,b,b,b,b,b,b,b,b,b,b));
  tarrc1 : tarrt =
    ((0,0,0,0,0,0,0,at,0,at,0,0,0,0,0,0,0,0),
     (0,at,0,at,at,at,0,at,0,at,0,at,at,at,0,at,at,0),
     (0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,at,at,0),
     (0,at,0,at,at,0,at,0,at,at,at,0,at,at,0,0,0,0),
     (0,at,0,at,at,0,at,0,at,0,0,0,at,at,0,at,at,0),
     (0,at,0,at,at,0,at,0,at,at,at,0,at,at,0,0,0,0),
     (0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,at,at,0),
     (0,at,0,at,at,at,0,at,0,at,0,at,at,at,0,at,at,0),
     (0,0,0,0,0,0,0,at,0,at,0,0,0,0,0,0,0,0));
  t2arrc1 : tarrt =
    ((t7,0,t1,0,0,0,t8,0,0,0,t8,0,t9,0,t5,0,0,t8),
     (0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0),
     (t10,0,t1,0,0,t7,t7,t7,t7,0,t7,t7,0,0,t6,0,0,0),
     (0,0,0,0,0,0,0,0,0,0,0,0,0,0,t8,0,0,t8),
     (0,0,0,0,0,0,0,0,0,t7,t7,0,0,0,0,0,0,0),
     (0,0,0,0,0,0,0,0,0,0,0,0,0,0,t1,0,0,t8),
     (t10,0,t2,0,0,t3,t9,t9,t9,0,t9,t9,0,0,t2,0,0,0),
     (0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0),
     (t10,0,t9,0,0,0,0,0,0,0,t10,0,0,0,t9,0,0,t9));
  t3arrc1 : tarrt =
    ((t8,0,0,0,0,0,t9,0,0,0,0,0,0,0,t7,0,0,t8),
     (0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0),
     (t7,0,0,0,0,0,t10,0,0,0,0,0,0,0,0,0,0,0),
     (0,0,0,0,0,0,0,0,0,0,0,0,0,0,t10,0,0,t9),
     (0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0),
     (0,0,0,0,0,0,0,0,0,0,0,0,0,0,t7,0,0,t8),
     (t7,0,0,0,0,0,t8,0,0,0,0,0,0,0,0,0,0,0),
     (0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0),
     (t10,0,0,0,0,0,t9,0,0,0,0,0,0,0,t10,0,0,t9));

{ The dinosaur and the whale as the model writes them, if there is a number or a word for them }
procedure imagineicons;
  var
    which : longint;
    shape : string;
  begin
    which := chosen(paramstr(1));
    imagine('dinosaur', which, shape);
    draw(bub1, shape, pc, bw, 0);
    walk(shape);
    draw(bub2, shape, pc, bw, 0);
    imagine('whale', which, shape);
    draw(whlicon, shape, wf, bw, 0);
  end;

procedure makeicons;
  begin
    draw(bub1, 'A 09 46 86 a5 b2 c1 f2 f4 d4 d8 cb cf af ac 7c 7f 5f 5b 2a' +
      'B d2 e2 e3 d3', pc, bw, 0);
    draw(bub2, 'A 07 46 86 a5 b2 c1 f2 f4 d4 d8 cb bf 9f 9c 5c 4f 2f 3b 29' +
      'B d2 e2 e3 d3', pc, bw, 0);
    draw(dot1, 'A 84 c8 8c 48 B 86 a8 8a 68', bu, 0, 0);
    draw(dot2, 'A 62 a2 e6 ea ae 6e 2a 26', bu, 0, 0);
    draw(blank1, 'A 00 g0 gg 0g', bw, 0, 0);
    draw(timer1, 'A 00 g0 gg 0g B 11 f1 ff 1f', te, tw, 0);
    draw(whlicon, 'A 09 24 73 b4 d7 e5 c2 f3 g1 g6 f9 dc 9e 3d' +
      'B 36 56 58 38', wf, bw, 0);
    draw(num0, 'A 31 d1 f3 fd df 3f 1d 13 B 54 b4 bc 5c', n, 0, 0);
    draw(num1, 'A 44 81 b1 bc ec ef 2f 2c 7c 75 46', n, 0, 0);
    draw(num2, 'A 13 31 d1 f3 f7 6c fc ff 1f 1b b6 b4 54 55 15', n, 0, 0);
    draw(num3, 'A 13 31 d1 f3 f6 e8 fa fd df 3f 1d 1b 5b 5c bc b9 59 57 b7 b4 54 55 15',
      n, 0, 0);
    draw(num4, 'A 21 61 67 97 91 d1 df 9f 9b 2b', n, 0, 0);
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

procedure drawtimer(whre : word);
  var
    xcount : word;
  begin
    for xcount := timerpos to maxtimeblock do
      drawicon(timer1, timerloc, ctimerblock + (xcount * sq), whre);
  end;

procedure drawscore(score : scorerange; y : scryr; x : scrxr; whre : word);
  var
    scoreicon : ictpe;
  begin
    case score of
      0 : scoreicon := num0;
      1 : scoreicon := num1;
      2 : scoreicon := num2;
      3 : scoreicon := num3;
      4 : scoreicon := num4;
    end;
    drawicon(scoreicon, y * sq, x * sq, whre);
  end;

procedure switchdino;
  begin
    case switch of
      true : picon := bub1;
      false : picon := bub2;
    end;
  end;

procedure setlevat(num : levrange; tlnum : levtype; ttrn, t2trn, t3trn : tarrt);
  begin
    with levels[num] do
      begin
        levelnum := tlnum;
        leveltracknum := ttrn;
        level2tracknum := t2trn;
        level3tracknum := t3trn;
      end;
  end;

procedure setupscreenobj(var lev : levtype);
  var
    ycount, xcount : word;
  begin
    totdots := 0;
    lev[pstartypos, pstartxpos] := 0;
    for ycount := 0 to scryconmax do
      for xcount := 0 to scrxconmax do
        if (lev[ycount, xcount] = dot) or (lev[ycount, xcount] = p) then
          inc(totdots);
  end;

function abletomoveupdown(val : byte) : boolean;
  begin
    abletomoveupdown :=
      (level[tpy1, tpx3] <> val) and
      (level[tpy2, tpx3] <> val) and
      (level[tpy1, tpx4] <> val) and
      (level[tpy2, tpx4] <> val);
  end;

function abletomoveleftright(val : byte) : boolean;
  begin
    abletomoveleftright :=
      (level[tpy3, tpx1] <> val) and
      (level[tpy3, tpx2] <> val) and
      (level[tpy4, tpx1] <> val) and
      (level[tpy4, tpx2] <> val);
  end;

procedure assigntp(y, ymax, x, xmax : word; yadd, xadd : posadd; v1, v2 : byte);
  begin
    tpy1 := (y + yadd + ymax) div sq;
    tpy2 := (y + yadd) div sq;
    tpy3 := (y + ymax) div sq;
    tpy4 := y div sq;
    tpx1 := (x + xadd + xmax) div sq;
    tpx2 := (x + xadd) div sq;
    tpx3 := (x + xmax) div sq;
    tpx4 := x div sq;
    tmpyok := abletomoveupdown(v1) and abletomoveupdown(v2);
    tmpxok := abletomoveleftright(v1) and abletomoveleftright(v2);
  end;

procedure setwhl(whl : whlr; yp, xp : word; co : byte; dirc : qelt; spd : spdr);
  begin
    if whl <= whlnum then
      with whales[whl] do
        begin
          wyp := sq * yp;
          wxp := sq * xp;
          wspeed := (spd * pspeed) div whldiv;
          wcol := co;
          wd := dirc;
          dir := nope;
          wshiny := false;
          wate := false;
          wbool := true;
        end;
  end;

procedure rndwmoves1(var wm : queuet; dirc1, dirc2 : qelt);
  begin
    randdir := trunc(random(rndseed1));
    case randdir of
      rndpick1 : enqueue(wm, dirc1);
      rndpick2 : enqueue(wm, dirc2);
    end;
  end;

procedure rndwmoves2(var wm : queuet; dirc1, dirc2, dirc3, dirc4 : qelt);
  begin
    randdir := trunc(random(rndseed2));
    case randdir of
      rndpick1 : enqueue(wm, dirc1);
      rndpick2 : enqueue(wm, dirc2);
      rndpick3 : enqueue(wm, dirc3);
      rndpick4 : enqueue(wm, dirc4);
    end;
  end;

procedure whlqueue(var wm : queuet; dir1, dir2, dir3, dir4, dir5, dir6 : qelt);
  begin
    enqueue(wm, dir1);
    enqueue(wm, dir2);
    enqueue(wm, dir3);
    enqueue(wm, dir4);
    enqueue(wm, dir5);
    enqueue(wm, dir6);
  end;

procedure mvwhl(var y : scryr; var x : scrxr; yamt, xamt : posadd);
  begin
    inc(y, yamt);
    inc(x, xamt);
    moved := true;
    with whales[wcnt] do
      wd := dir;
  end;

procedure mvplr;
  begin
    cmve := nmve;
    nmve := none;
  end;

procedure icfx(ti, ai : ictpe; y, x, whre : word; var co : byte; f1, f2 : byte);
  var
    count : word;
  begin
    ai := ti;
    for count := 1 to sqtimessq do
      if ti[count] = f1 then ai[count] := co;
    drawicon(ai, y, x, whre);
    with whales[wcnt] do
      if wshiny then
        begin
          if co = f2 then co := f1;
          inc(co);
          if blinky then
            if (wyp mod blinkyval = 0) and (wxp mod blinkyval = 0) then
              co := blinkc1 else
                co := blinkc2;
        end;
  end;

procedure dokey(var ku, kd, kl, kr : boolean; k1, k2, k3, k4 : keypos);
  begin
    ku := keys[k1];
    kd := keys[k2];
    kl := keys[k3];
    kr := keys[k4];
  end;

procedure srchtest(var tarrval : tarrt; var y, x : byte; iny, inx : tvadd);
  begin
    if tarrval[y, x] = 0 then tarrval[y, x] := counttemp;
    inc(counttemp);
    inc(y, iny);
    inc(x, inx);
  end;

procedure foursrchtest(var tarrval : tarrt; testval : byte);
  begin
    counttemp := tarrval[countyup, countxright];
    cntx2 := countxright;
    cnty2 := countyup;
    if counttemp <> 0 then
      case testval of
        1 :
          while (cntx2 <= xtmax) and (tarrval[countyup, cntx2] <> at) do
            srchtest(tarrval, countyup, cntx2, 0, 1);
        2 :
          while (cnty2 <= ytmax) and (tarrval[cnty2, countxright] <> at) do
            srchtest(tarrval, cnty2, countxright, 1, 0);
        3 :
          while (cntx2 >= 1) and (tarrval[countyup, cntx2] <> at) do
            srchtest(tarrval, countyup, cntx2, 0, -1);
        4 :
          while (cnty2 >= 1) and (tarrval[cnty2, countxright] <> at) do
            srchtest(tarrval, cnty2, countxright, -1, 0);
      end;
  end;

procedure maintest(var tarrval : tarrt);
  begin
    foursrchtest(tarrval, 1);
    foursrchtest(tarrval, 2);
    foursrchtest(tarrval, 3);
    foursrchtest(tarrval, 4);
  end;

procedure mainloop(var tarrval : tarrt);
  begin
    for countxright := xtpos to xtmax do
      for countyup := ytpos to ytmax do
        maintest(tarrval);
    for countxright := xtpos downto 1 do
      for countyup := ytpos to ytmax do
        maintest(tarrval);
    for countxright := xtpos to xtmax do
      for countyup := ytpos downto 1 do
        maintest(tarrval);
    for countxright := xtpos downto 1 do
      for countyup := ytpos downto 1 do
        maintest(tarrval);
  end;

function boundcheck(num : byte) : boolean;
  begin
    case num of
      1 : boundcheck := ttempy2 <= ytmax;
      2 : boundcheck := ttempy2 >= 1;
      3 : boundcheck := ttempx2 <= xtmax;
      4 : boundcheck := ttempx2 >= 1;
    end;
  end;

procedure proc(arrval : tarrt; num : byte; tyvi, txvi : tvadd; dirc : qelt);
  begin
    ttempy2 := ttempy1 + tyvi;
    ttempx2 := ttempx1 + txvi;
    if boundcheck(num) then
      begin
        ttest := arrval[ttempy2, ttempx2];
        if (ttest < trackval) and (ttest <> at) then
          begin
            whales[wcnt].wd := dirc;
            trackval := arrval[ttempy2, ttempx2];
          end;
      end;
  end;

function sqck(y : scryr; x : scrxr) : boolean;
  begin
    sqck := (y mod sq = 0) and (x mod sq = 0);
  end;

function whlck(num : byte) : boolean;
  begin
    whlck := wcnt = num;
  end;

function tarck(arval : tarrt; y : scryr; x : scrxr) : tvalrng;
  begin
    tarck := arval[(y div sq) + tydf, (x div sq) + txdf];
  end;

procedure asstpos(y : scryconr; x : scrxconr);
  begin
    ytpos := y;
    xtpos := x;
  end;

procedure dgrb(yp1, yp2 : scryconr; xp1, xp2 : scrxconr);
  begin
    if tmpx < xdivv then asstpos(yp1, xp1) else
      asstpos(yp2, xp2);
  end;

procedure dotrackwhale(arrayval : tarrt);
  begin
    with whales[wcnt] do
      begin
        arrayval[ytpos, xtpos] := 1;
        for numloops := 1 to maxloopnum do
          mainloop(arrayval);
        ttempy1 := (wyp div sq) + tydf;
        ttempx1 := (wxp div sq) + txdf;
        trackval := arrayval[ttempy1, ttempx1];
        proc(arrayval, 1, 1, 0, down);
        proc(arrayval, 2, -1, 0, up);
        proc(arrayval, 3, 0, 1, right);
        proc(arrayval, 4, 0, -1, left);
      end;
  end;

procedure arraywhale(arrayval : tarrt);
  begin
    with whales[wcnt] do
      case tarck(arrayval, wyp, wxp) of
        t1 : rndwmoves1(wmoves, right, down);
        t2 : rndwmoves1(wmoves, left, down);
        t3 : rndwmoves1(wmoves, left, up);
        t4 : rndwmoves1(wmoves, right, up);
        t5 : rndwmoves1(wmoves, right, left);
        t6 : rndwmoves1(wmoves, up, down);
        t7 : wd := right;
        t8 : wd := down;
        t9 : wd := left;
        t10 : wd := up;
        at : rndwmoves2(wmoves, right, left, up, down);
      end;
  end;

procedure trpwhl(dir1 : qelt);
  begin
    with whales[wcnt] do
      if (wtmpy = z1) and (wtmpx = z4) and (wd = dir1) then
        begin
          case wcnt of
            1 : wd := up;
            2 : wd := up;
            3 : wd := down;
            4 : wd := down;
          end;
        end;
  end;

function whalerangechk : boolean;
  begin
    with whales[wcnt] do
      whalerangechk :=
        (pypos < wyp + sqdiv2) and
        (wyp + sqdiv2 < pypos + sq) and
        (pxpos < wxp + sqdiv2) and
        (wxp + sqdiv2 < pxpos + sq);
  end;

procedure blankdot;
  var
    bytemp, bxtemp : byte;
  begin
    bytemp := ytmp div sq;
    bxtemp := xtmp div sq;
    if (level[bytemp, bxtemp] = dot) or (level[bytemp, bxtemp] = p) then
      begin
        drawicon(blank1, ytmp, xtmp, vaddr2);
        level[bytemp, bxtemp] := 0;
        inc(dots);
      end;
  end;

procedure switchdir;
  begin
    with whales[wcnt] do
      if wshiny then
        case wd of
          right : wd := left;
          left : wd := right;
          up : wd := down;
          down : wd := up;
        end;
  end;

procedure restorecolor(num : byte);
  begin
    with whales[num] do
      if not wate then
        begin
          case num of
            1 : wcol := swc1;
            2 : wcol := swc2;
            3 : wcol := swc3;
            4 : wcol := swc4;
          end;
          wshiny := false;
        end;
  end;

procedure switchbouncewhale;
  begin
    if (wtmpx = swbncwhlup) or (wtmpx = swbncwhldn) then bounce := not bounce;
  end;

procedure gowhere(val1, val2 : boolean);
  begin
    godown := val1;
    goup := val2;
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
    setlevat(1, level1, tarrc1, t2arrc1, t3arrc1);
    setlevat(2, level1, tarrc1, t2arrc1, t3arrc1);
    setlevat(3, level1, tarrc1, t2arrc1, t3arrc1);
    setlevat(4, level1, tarrc1, t2arrc1, t3arrc1);
    optspd := startoptspeed;
    optplayr := startoptplayer;
    waitretraceok := true;
    exitgame := false;
    begame := false;
    virtualmode;
  end;

procedure initvars;
  begin
    bc := startcol;
    timerpos := starttime;
    thelev := startlevel;
    p1score := p1startscore;
    p2score := p2startscore;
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
    pypos := sq * pstartypos;
    pxpos := sq * pstartxpos;
    pyadd := pstartyadd;
    pxadd := pstartxadd;
    dots := startdots;
    switch := false;
    if timerpos < timermax then inc(timerpos);
    tmr := maxtime - (timerpos * timeinc);
    inc(thelev);
    inc(bc, colinc);
    with levels[thelev] do
      begin
        level := levelnum;
        t2arr := level2tracknum;
        t3arr := level3tracknum;
      end;
    setupscreenobj(level);
    setwhl(1, w1start1ypos, w1start1xpos, swc1, w1std, w1speed);
    setwhl(2, w2start1ypos, w2start1xpos, swc2, w2std, w2speed);
    setwhl(3, w3start1ypos, w3start1xpos, swc3, w3std, w3speed);
    setwhl(4, w4start1ypos, w4start1xpos, swc4, w4std, w4speed);
    for count := 1 to sqtimessq do
      pat1[count] := bc;
    drawscr(level, pat1, b, vaddr2);
    drawscr(level, dot1, dot, vaddr2);
    drawscr(level, dot2, p, vaddr2);
    if pl2 then
      begin
        drawscore(p1score, p1scoreypos, p1scorexpos, vaddr2);
        drawscore(p2score, p2scoreypos, p2scorexpos, vaddr2);
        setwhl(1, p2startypos, p2startxpos, swcp2, p2std, p2speed);
      end;
    drawtimer(vaddr2);
    timerblock := ctimerblock + (timerpos * sq) - sq;
    cmve := pstartcmve;
    nmve := pstartnmve;
    ate := false;
    ttmpypos := ttmpyposstart;
    ttmpxpos := ttmpxposstart;
    dtimeok := false;
    blinky := false;
    blinkyval := pspeed * blinkyinc;
    bounce := true;
    godown := false;
    goup := false;
    clearbuffer;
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
          tmpy := pypos div sq;
          tmpx := pxpos div sq;
          ytmp := ((pypos + sqdiv2) div sq) * sq;
          xtmp := ((pxpos + sqdiv2) div sq) * sq;
          if sqck(pypos, pxpos) then
            begin
              if (level[ytmp div sq, xtmp div sq] = p) and not pl2 then
                begin
                  for wcnt := 1 to whlnum do
                    with whales[wcnt] do
                      if (wtmpy <> z1) or ((wtmpx <> z2) and (wtmpx <> z3)) then
                        wshiny := not wate;
                  blinky := false;
                  dtime := startdtime;
                end;
              blankdot;
            end;
          if dtimeok then
            begin
              dec(dtime);
              case dtime of
                0 :
                  begin
                    for count := 1 to whlnum do
                      restorecolor(count);
                    blinky := false;
                  end;
                blinktime : blinky := true;
              end;
            end;
          dtimeok := false;
          dec(tmr);
          if tmr mod timeinc = timertest then
            begin
              inc(timerblock, sq);
              drawicon(blank1, timerloc, timerblock, vaddr2);
            end;
          switchscreen(vaddr2, vaddr1);
          switch := not switch;
          switchdino;
          drawicon(picon, pypos, pxpos, vaddr1);
          for count := 0 to 1 do
            drawicon(blank1, (sq * yhole) * count, sq * xhole, vaddr1);
          for wcnt := 1 to whlnum do
            with whales[wcnt] do
              begin
                dokey(pup, pdown, pleft, pright, kup, kdown, kleft, kright);
                esc := keys[kesc];
                dtimeok := dtimeok or wshiny;
                wtmpy := wyp div sq;
                wtmpx := wxp div sq;
                icfx(whlicon, whl1, wyp, wxp, vaddr1, wcol, wf, cmax);
                if whalerangechk then
                  begin
                    if not ate then ate := (not wshiny and not wate) or pl2;
                    if wshiny then
                      begin
                        wate := true;
                        wcol := 0;
                      end;
                  end;
                createqueue(wmoves);
                moved := false;
                if pl2 then
                  begin
                    enqueue(wmoves, wd);
                    dokey(p2up, p2dw, p2lt, p2rt, k2up, k2dw, k2lt, k2rt);
                    if p2up then dir := up;
                    if p2dw then dir := down;
                    if p2lt then dir := left;
                    if p2rt then dir := right;
                    enqueue(wmoves, dir);
                  end else
                  begin
                    if wate then wshiny := false else
                      if not wshiny then restorecolor(wcnt);
                    if sqck(wyp, wxp) then
                      begin
                        tarray := levels[thelev].leveltracknum;
                        dir := wd;
                        if wate then
                          begin
                            ytpos := wfleey;
                            xtpos := wfleex;
                            dotrackwhale(tarray);
                            if (wtmpy = z1) and (wtmpx = z2) then wate := false;
                          end else
                          begin
                            trpwhl(w1std);
                            trackok := false;
                            lookbounce := false;
                            if (pypos >= sq) and (pypos <= sq * yhole) then
                              asstpos(tmpy + tydf, tmpx + txdf);
                            if whlck(swhl) and not wshiny then trackok := true;
                            if whlck(twhl) then arraywhale(t2arr);
                            if whlck(dwhl) then
                              begin
                                if tmpy < ydivv then
                                  dgrb(d1y, d2y, d1x, d2x) else
                                    dgrb(d4y, d3y, d4x, d3x);
                                if (wtmpy + tydf = ytpos) and
                                  (wtmpx + txdf = xtpos) then
                                    begin
                                      ttmpypos := ytpos;
                                      ttmpxpos := xtpos;
                                    end;
                                if (level[d1y, d1x] = 0) and
                                  (level[d2y, d2x] = 0) and
                                  (level[d3y, d3x] = 0) and
                                  (level[d4y, d4x] = 0) then t3arr := t2arr;
                                if ((ytpos <> ttmpypos) or (xtpos <> ttmpxpos))
                                  and (level[ytpos, xtpos] = p) then
                                    trackok := true else
                                      arraywhale(t3arr);
                              end;
                            if whlck(hwhl) then
                              begin
                                if (pypos < sq) and (cmve = vertu) then
                                  begin
                                    asstpos((yhole - hlv) + tydf, xhole + txdf);
                                    gowhere(true, false);
                                  end;
                                if (pypos > (yhole - hlv) * sq) and
                                  (cmve = vertd) then
                                    begin
                                      asstpos(hlv + tydf, xhole + txdf);
                                      gowhere(false, true);
                                    end;
                                if ((pypos < holeswitch * sq) and goup and
                                  (cmve = vertd)) or
                                    ((pypos > (yhole - holeswitch) * sq) and
                                      godown and (cmve = vertu)) then
                                        trackok := true else
                                          begin
                                            xtpos := xhole;
                                            if ((wtmpy <> ybnup) and
                                              (wtmpy <> ybndn)) or
                                                (((wtmpy = ybnup) and
                                                  (tmpy < ydivv)) or
                                                    ((wtmpy = ybndn) and
                                                      (tmpy > ydivv))) then
                                                        begin
                                                          lookbounce := true;
                                                          if tmpy > ydivv then
                                                            ytpos := ybnup else
                                                              ytpos := ybndn;
                                                        end else
                                                        begin
                                                          switchbouncewhale;
                                                          case bounce of
                                                            true : wd := left;
                                                            false : wd := right;
                                                          end;
                                                        end;
                                          end;
                              end;
                            if trackok or lookbounce then
                              dotrackwhale(tarray);
                            enqueue(wmoves, wd);
                            enqueue(wmoves, dir);
                            dy := wtmpy - tmpy;
                            dx := wtmpx - tmpx;
                            if abs(dy) > abs(dx) then
                              if dy > 0 then wd := up else
                                wd := down else
                                  if dx > 0 then wd := left else
                                    wd := right;
                            if (wcnt = swhl) then switchdir;
                          end;
                      end;
                    whlqueue(wmoves, wd, dir, right, left, up, down);
                  end;
                repeat
                  dequeue(wmoves, dir);
                  wyadd := 0;
                  wxadd := 0;
                  case dir of
                    up : wyadd := -wspeed;
                    down : wyadd := wspeed;
                    left : wxadd := -wspeed;
                    right : wxadd := wspeed;
                  end;
                  assigntp(wyp, ypmax, wxp, xpmax, wyadd, wxadd, b, d);
                  if tmpyok then
                    case dir of
                      up : mvwhl(wyp, wxp, -wspeed, 0);
                      down : mvwhl(wyp, wxp, wspeed, 0);
                    end;
                  if tmpxok then
                    case dir of
                      right : mvwhl(wyp, wxp, 0, wspeed);
                      left : mvwhl(wyp, wxp, 0, -wspeed);
                    end;
                until emptyqueue(wmoves) or moved;
              end;
          waitretrace;
          switchscreen(vaddr1, vgascreen);
          if pup or (cmve = vertu) then
            begin
              pyadd := -pspeed;
              if pup then nmve := vertu;
            end;
          if pdown or (cmve = vertd) then
            begin
              pyadd := pspeed;
              if pdown then nmve := vertd;
            end;
          if pleft or (cmve = horl) then
            begin
              pxadd := -pspeed;
              if pleft then nmve := horl;
            end;
          if pright or (cmve = horr) then
            begin
              pxadd := pspeed;
              if pright then nmve := horr;
            end;
          assigntp(pypos, ypmax, pxpos, xpmax, pyadd, pxadd, b, e);
          if sqck(pypos, pxpos) then
            begin
              if (not tmpyok and ((cmve = vertu) or (cmve = vertd))) or
                (not tmpxok and ((cmve = horr) or (cmve = horl))) then
                  cmve := nmve;
              if tmpyok then
                begin
                  if pup then cmve := vertu;
                  if pdown then cmve := vertd;
                end;
              if tmpxok then
                begin
                  if pright then cmve := horr;
                  if pleft then cmve := horl;
                end;
              if (tmpyok and ((nmve = vertu) or (nmve = vertd))) or
                (tmpxok and ((nmve = horr) or (nmve = horl))) then mvplr;
            end;
          if tmpyok then
            begin
              if (cmve = vertu) then dec(pypos, pspeed);
              if (cmve = vertd) then inc(pypos, pspeed);
            end;
          if tmpxok then
            begin
              if (cmve = horr) then inc(pxpos, pspeed);
              if (cmve = horl) then dec(pxpos, pspeed);
            end;
          if pypos <= 0 then pypos := (sq * yhole) - pspeed;
          if pypos >= sq * yhole then pypos := pspeed;
          delay(maindval);
        until esc or (dots = totdots) or (tmr = 0) or ate;
        restart := false;
        if not esc and (tmr > 0) and ((dots = totdots) or (pl2 and ate)) then
          begin
            if pl2 then
              case dots * ratio1 > totdots * ratio2 of
                true : if p1score < maxscore then inc(p1score);
                false : if p2score < maxscore then inc(p2score);
              end;
            if thelev < levnum then restart := true;
            fade(blackpal, fadeconw, fadecon1);
          end else
            fade(blackpal, fadecone, fadecon2);
      end;
  until exitgame;
  shutdown;
  videomode(textmode);
  donekeys;
end.