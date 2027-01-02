{ The first four coins of level 1 }
program fourcoin;

uses whaley;

begin

  { When the whale lies still and the flames above it go out, tap on its upper left. }
  wait(242);
  tap(left);

  { When the whale lies still and the flames above it to the left go out, tap on its upper right. }
  wait(234);
  tap(right);

  { At the top of its second jump, tap on its upper right. }
  wait(226);
  tap(right);

  { When the whale lies still and the flames above it go out, tap on its upper left. }
  wait(242);
  tap(left);

  { At the top of its jump, tap on its upper left. }
  wait(35);
  tap(left);

  { When the whale lies still and the flames above it to the left go out, tap on its upper left. }
  wait(433);
  tap(left);

  { At the top of its jump, tap on its upper left. }
  wait(35);
  tap(left);

  { At the top of its second jump, tap on its upper right. }
  wait(108);
  tap(right);

  { At the top of its jump, tap on its upper left. }
  wait(36);
  tap(left);

  wait(598);
end.
