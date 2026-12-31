\version "2.24.0"

% Samuel Coleridge-Taylor, "Deep River", no. 10 of Twenty-Four Negro Melodies, op. 59.
% Written out from the first print: Oliver Ditson, Boston 1905, pages 50 to 55, https://archive.org/details/carner_15_706
%
% The notation is LilyPond's, with its Dutch names: c' is the middle C, fis is F sharp, bes is B flat. The number after a % is the bar.
% `make deep-river` makes deep-river.mid of it. python/whaley_tools/score.py reads as much of the notation as there is here.
%
% `right`, `left` and `loudness` have what is printed, without the slurs. In the right hand "tune" is the voice that has the melody.
% `pace` has the words of the print. Its numbers are not from there, as it has none, and neither is `pedal`.

\header {
  title = "Deep River"
  composer = "S. Coleridge-Taylor"
  opus = "Op. 59, No. 10"
}

right = {
  \key e \major \time 4/4
  % page 50
  \new Voice = "under" { <e gis b>4\arpeggio <e gis b>4\arpeggio <e gis b>4\arpeggio <e gis b>4\arpeggio } | % 1
  << \new Voice = "tune" { \voiceOne
      gis'4 ~ gis'16 fis'16 e'8 fis'8 cis'4 e'8 | % 2
      e'8-- e'8-- e''8. cis''16 b'8 gis'8 ~ gis'16 fis'16 e'8 | % 3
      gis'4 ~ gis'16 fis'16 e'8 fis'8 cis'8 e'8. cis'16 | % 4
    }
    \new Voice = "under" { \voiceTwo
      <b e'>4\arpeggio <b e'>4\arpeggio <a cis'>4\arpeggio <a cis'>4\arpeggio | % 2
      <gis b>4\arpeggio <e' gis'>4\arpeggio <dis' gis'>4\arpeggio <cis' e'>4\arpeggio | % 3
      <gis dis'>4\arpeggio <gis d'>4\arpeggio <a cis'>4\arpeggio <gis cis'>4\arpeggio | % 4
    } >>
  cis'16\arpeggio e'16 e'8 ~ e'16 cis'16 b16 cis'16 e'8 e'8 ~ e'16 fis'16 gis'8 | % 5
  cis'16 e'16 e'8-> ~ e'16 dis'16 cis'16 bis16 cis'4 ~ cis'8 ~ cis'32 dis'32 e'32 gis'32 | % 6
  \grace { e'16 gis'16 } cis''4 ~ cis''16 b'16 gis'8 \grace { dis'16 gis'16 } b'8-> gis'4 b'8 | % 7
  \grace { e'16 gis'16 } cis''8 gis''16 fisis''16 fis''16 e''16-- dis''16-- cis''16-- \grace { dis'16 gis'16 } b'8-> gis'4 b'8 | % 8
  <gis' cis''~ e''~ gis''>8-> <fis' cis'' e'' fis''>4 <gis' b' dis'' gis''>8 <dis' gis'~ b'~ dis''>8-> <cis' gis' b' cis''>4 <dis' dis''>8 | % 9
  % page 51
  \grace { dis'16 gis'16 } b'4-> ~ b'16 ais'16 gis'16 ais'16 \grace { dis'16 gis'16 } b'4. b'8 | % 10
  <gis' cis''~ e''~ gis''>8-> <fis' cis'' e'' fis''>4 <gis' b' dis'' gis''>8 <dis' gis' b' dis''>8-> <cis' gis' b' cis''>4 <dis' dis''>8 | % 11
  \grace { b16 d'16 } gis'4 ~ gis'16 fis'16 e'16 fis'16 \grace { cis'16 e'16 } gis'8-> fis'4 e'8 | % 12
  \grace { ais16 cis'16 e'16 } gis'4 ~ gis'16 fis'16 e'16 fis'16 \grace { a16 dis'16 } gis'8 b'4. | % 13
  << \new Voice = "under" { \voiceOne
      <e' b'>4 bis'4 cis''4 fis''4 | % 14
      b'4 gis''2 e''4 | % 15
      <dis' dis''>4 <d' d''>4 <cis' cis''>2 | % 16
      a'4 b'4 gis'4 <b' e''>4 | % 17
      cis''4 fis''4 e''4 s4 | % 18
    }
    \new Voice = "tune" { \voiceTwo
      gis'4 ~ gis'16 fis'16 e'8 fis'8 cis'4 dis'8 | % 14
      e'8 e'8 e''8. cis''16 b'8 gis'8 ~ gis'16 fis'16 e'8 | % 15
      gis'4 ~ gis'16 fis'16 e'8 fis'8 cis'8 e'8. cis'16 | % 16
      cis'16 e'16 e'8 ~ e'16 cis'16 b16 cis'16 e'8 e'8 ~ e'16 fis'16 gis'8 | % 17
      cis'16 e'16 e'8 ~ e'16 cis'16 b16 cis'16 e'8 e'8 ~ <e' e''>16 cis''16 b'16 cis''16 | % 18
    } >>
  <e' gis' b' e''>8-> e''8 ~ e''16 cis''16 b'16 cis''16 <e' g' b' e''>8-> e''8 ~ e''16 c''16 b'16 c''16 | % 19
  \key c \major
  % page 52
  <e' g' b' e''>16 <g' g''>16 <g' g''>8-> ~ <g' g''>16 <e' e''>16 <d' d''>16 <e' e''>16
    <b b'>16 <d' d''>16 <d' d''>8-> ~ <d' d''>16 <b b'>16 <a a'>16 <b b'>16 | % 20
  <g g'>16 <b b'>16 <b b'>8 ~ <b b'>16 <g g'>16 <fis fis'>16 <g g'>16 <e e'>16 <g g'>16 <g g'>8 ~ <g g'>16 e'16 d'16 e'16 | % 21
  r8 <c' e' g' c''>8-> << \new Voice = "tune" { \voiceOne <c'' f'' a'' c'''>8.-> a''16 <c'' e'' g''>2-^ }
    \new Voice = "under" { \voiceTwo <c' f' a'>4 <c' e' g'>2 } >> | % 22
  r8 <c' e' g' c''>8-> << \new Voice = "tune" { \voiceOne <c'' f'' a'' c'''>8.-> a''16 <c'' e'' g''>2-> }
    \new Voice = "under" { \voiceTwo <c' f' a'>4 <c' e' g'>2 } >> | % 23
  << \new Voice = "tune" { \voiceOne
      c'8-> e'''8 ~ \tuplet 3/2 { e'''8 d'''8 c'''8 } e'''8 c'''8 ~ \tuplet 3/2 { c'''8 b''8 a''8 } | % 24
      c'''8 a''8 ~ \tuplet 3/2 { a''8 g''8 f''8 } a''8 f''8 ~ \tuplet 3/2 { f''8 e''8 d''8 } | % 25
    }
    \new Voice = "under" { \voiceTwo
      s8 e''8 ~ e''4 ~ e''8 c''8 ~ c''4 ~ | % 24
      c''8 a'8 ~ a'4 ~ a'8 f'8 ~ f'4 | % 25
    } >>
  <a' d'' f''>16\arpeggio a''16 a''8 ~ a''16 g''16 f''16 g''16 a''4 <f a d'>8-- e'8-- | % 26
  <aes c' f'>16-> aes'16 aes'8 ~ aes'16 g'16 f'16 g'16 aes'4 d'8-- e'8-- | % 27
  <aes c' f'>16-> aes'16 aes'8 d'8-- e'8-- <b d' f'>16-> aes'16 aes'8 c'8-- d'8-- | % 28
  e'4 ~ e'16 d'16 c'8 d'8 a4 b8 | % 29
  c'8 c'8 c''8. a'16 g'8 e'8 ~ e'16 d'16 c'8 | % 30
  % page 53
  e'8-> e'8 e''8 b'16 a'16 g'8 g'8 ~ <g' g''>8 fis''16 e''16 | % 31
  c''8 c''8 <c'' c'''>8. <a' a''>16 <g' c'' g''>8-> <fis' c'' fis''>4-> <g' g''>8 | % 32
  <e' g' b' e''>16 <g' g''>16 <g' g''>8-> ~ <g' g''>16 <e' e''>16 <d' d''>16 <e' e''>16
    <b b'>16 <d' d''>16 <d' d''>8-> ~ <d' d''>16 <b b'>16 <a a'>16 <b b'>16 | % 33
  <g g'>16 <b b'>16 <b b'>8-> ~ <b b'>16 <g g'>16 <fis fis'>16 <g g'>16 <e e'>16-> <g g'>16 <g g'>8 ~ <g g'>16 e'16 d'16 e'16 | % 34
  r8 <c' e' g' c''>8-> << \new Voice = "tune" { \voiceOne <c'' f'' a'' c'''>8.-> a''16 <c'' e'' g''>2-> }
    \new Voice = "under" { \voiceTwo <c' f' a'>4 <c' e' g'>2 } >> | % 35
  r8 <c' e' g' c''>8-> << \new Voice = "tune" { \voiceOne <c'' f'' a'' c'''>8.-> a''16 <c'' e'' g''>2-> }
    \new Voice = "under" { \voiceTwo <c' f' a'>4 <c' e' g'>2 } >> | % 36
  << \new Voice = "tune" { \voiceOne
      c8-> e'''8 ~ \tuplet 3/2 { e'''8 d'''8 c'''8 } e'''8 c'''8-> ~ \tuplet 3/2 { c'''8 bes''8 aes''8 } | % 37
      c'''8-> aes''8 ~ \tuplet 3/2 { aes''8 g''8 f''8 } aes''8 f''8 ~ \tuplet 3/2 { f''8 ees''8 des''8 } | % 38
    }
    \new Voice = "under" { \voiceTwo
      s8 e''8 ~ e''4 ~ e''8 c''8 ~ c''4 ~ | % 37
      c''8 aes'8 ~ aes'4 ~ aes'8 f'8 ~ f'4 | % 38
    } >>
  <aes' des'' f''>16 aes''16 aes''8 ~ aes''16 g''16 f''16 g''16 aes''4 <f aes des'>8-- ees'8-- | % 39
  <aes des' f'>16 aes'16 aes'8 ~ aes'16 g'16 f'16 g'16 aes'4 <f aes des'>8-> <f aes ees'>8-> | % 40
  % The print has no flat before the third bes', so there it is a B. The left hand plays B flat at the same moment.
  <aes des' f'>16-> aes'16 aes'8 <aes des' f'>8-> <c' ees' g'>8-> <des' f' aes'>16-> des''16 des''8 <des' f' bes'>8-> <des' f' c''>8-> | % 41
  <f' bes' des''>16-> f''16 f''8 <bes' des'' f''>16 bes''16 bes''8 <des'' aes'' bes''>16 des'''16 des'''8 <des'' g'' bes''>16-> ees'''16 ees'''8 | % 42
  \key aes \major
  % page 54
  <c'' ees'' aes'' c'''>16 <ees'' ees'''>16 <ees'' ees'''>8 ~ <ees'' ees'''>16 <c'' c'''>16 <bes' bes''>16 <c'' c'''>16
    <aes' aes''>16 <c'' c'''>16 <c'' c'''>8-> ~ <c'' c'''>16 <aes' aes''>16 <g' g''>16 <aes' aes''>16 | % 43
  <f' f''>16 <aes' aes''>16 <aes' aes''>8-> ~ <aes' aes''>16 <f' f''>16 <ees' ees''>16 <f' f''>16
    <c' c''>16 <f' f''>16 <f' f''>8-> ~ <f' f''>16 <c' c''>16 <bes bes'>16 <c' c''>16 | % 44
  <aes aes'>8 <aes c' f' aes'>8 <aes' c'' f'' aes''>8.-> <f' f''>16 <ees' g' c'' ees''>4-> ~ <ees' g' c'' ees''>16 <c' c''>16-> <bes bes'>16-> <c' c''>16-> | % 45
  <aes c' f' aes'>8-> <aes aes'>8-> <aes' c'' f'' aes''>8. <f' f''>16 <ees'~ aes' ees''~>4-^ <ees' g' ees''>16 <c' c''>16-> <bes bes'>16-> <c' c''>16-> | % 46
  <aes c' ees' aes'>8-> <aes aes'>8 <aes' c'' ees'' aes''>4-> ~ <aes' c'' ees'' aes''>8 <aes aes'>8 <aes' c'' ees'' aes''>4-> ~ | % 47
  <aes' c'' ees'' aes''>8 <aes, c ees aes>8 <aes c' ees' aes'>4-> ~ <aes c' ees' aes'>8 <aes, c aes>8 <aes c' aes'>4-> | % 48
  \key e \major
  << \new Voice = "tune" { \voiceOne
      gis'4 ~ gis'16 fis'16 e'8 fis'8 cis'4 e'8 | % 49
      e'8 e'8 e''8. cis''16 b'8 gis'8 ~ gis'16 fis'16 e'8 | % 50
      gis'4-> ~ gis'16 fis'16 e'8 fis'8 cis'8 e'8. cis'16 | % 51
    }
    \new Voice = "under" { \voiceTwo
      <b e'>4 <gis b>4\arpeggio <a cis'>4\arpeggio <a cis'>4\arpeggio | % 49
      <gis b>4\arpeggio <e' gis'>4\arpeggio <dis' gis'>4\arpeggio <cis' e'>4\arpeggio | % 50
      <gis dis'>4\arpeggio <gis d'>4\arpeggio <a cis'>4\arpeggio <gis cis'>4\arpeggio | % 51
    } >>
  cis'16 e'16 e'8 ~ e'16 cis'16 b16 cis'16 e'8 e'8 ~ e'16 fis'16 gis'8 | % 52
  cis'16 e'16 e'8 ~ e'16 dis'16 cis'16 bis16 cis'4 ~ cis'8 ~ cis'32 dis'32 e'32 gis'32 | % 53
  \grace { e'16 gis'16 } cis''4 ~ cis''16 b'16 gis'8 \grace { dis'16 gis'16 } b'8 gis'4 b'8 | % 54
  % page 55
  \grace { e'16 gis'16 } cis''8 gis''16 fisis''16 fis''16-. e''16-. dis''16-. cis''16-. \grace { dis'16 gis'16 } b'8 gis'4 b'8 | % 55
  <gis' cis'' e'' gis''>8-> <fis' cis'' e'' fis''>4 <gis' b' dis'' gis''>8 <dis' gis' b' dis''>8-> <cis' gis' b' cis''>4 <dis' dis''>8 | % 56
  \grace { dis'16 gis'16 } b'4-> ~ b'16 ais'16 gis'16 ais'16 \grace { dis'16 gis'16 } b'4. b'8 | % 57
  <gis' cis''~ e''~ gis''>8-> <fis' cis'' e'' fis''>4 <gis' b' dis'' gis''>8 <dis' gis' b' dis''>8-> <cis' gis' b' cis''>4 <dis' dis''>8 | % 58
  \grace { b16 d'16 } gis'4 ~ gis'16 fis'16 e'16 fis'16 \grace { cis'16 e'16 } gis'8-> fis'4 e'8 | % 59
  \grace { ais16 cis'16 e'16 } gis'4-> ~ gis'16 fis'16 e'16 fis'16 \grace { a16 dis'16 } gis'8 b'4. | % 60
  << \new Voice = "under" { \voiceOne
      <e' b'>4 bis'4 << { cis''4 fis''4 } { a'2 } >> | % 61
    }
    \new Voice = "tune" { \voiceTwo
      gis'4 ~ gis'16 fis'16 e'8 fis'8 cis'4 dis'8 | % 61
    } >>
  << \new Voice = "tune" { \voiceOne
      <e' gis' b' e''>4 gis''8 fis''16 e''16 fis''8 cis''8 r8 dis''8 | % 62
    }
    \new Voice = "under" { \voiceTwo
      s4 <gis' b'>4 <fis' ais'>4 <fis' a'>4 | % 62
    } >>
  <e' gis' b' e''>4 <b' dis'' fis'' b''>16 <a' a''>16 <gis' gis''>8 <b' e'' b''>4-> <e'' g'' e'''>16 <d'' d'''>16 <c'' c'''>8 | % 63
  <e'' ais'' cis''' e'''>4-> <gis'' c''' e''' gis'''>16 <fis'' fis'''>16 <fis'' fis'''>16-- <e'' e'''>16
    <gis'' b'' dis''' gis'''>4-- <gis'' cis''' e''' gis'''>16 <fis'' fis'''>16 <e'' a'' cis''' e'''>8 | % 64
  <b'' e''' gis''' b'''>2\arpeggio <b' e'' gis'' b''>2\arpeggio | % 65
  e''''4 r4 <gis b e'>4\arpeggio r4 | % 66
  <gis b e'>1 | % 67
}

left = {
  \clef bass \key e \major \time 4/4
  % page 50
  <e, b,>4\arpeggio <e, b,>4\arpeggio <e, b,>4\arpeggio <e, b,>4\arpeggio | % 1
  <e, b, gis>4\arpeggio <e, b, gis>4\arpeggio <e, a, e>4\arpeggio <e, a, e>4\arpeggio | % 2
  <e, b, e>4\arpeggio <cis, gis, e>4\arpeggio <gis, dis gis>4\arpeggio <cis, gis, cis>4\arpeggio | % 3
  <b,, e, b,>4\arpeggio <b,, e, b,>4\arpeggio <a,, e, a,>4\arpeggio <cis, gis, cis>4\arpeggio | % 4
  << { <fis a>4\arpeggio <fis a>4\arpeggio <gis b>4\arpeggio <gis cis'>8\arpeggio <gis b d'>8 }
    \\ { <fis, cis>4\arpeggio <b,, fis, b,>4\arpeggio <e, b,>4\arpeggio <e,, e,>4\arpeggio } >> | % 5
  << { <fis a>4\arpeggio <fis a>8\arpeggio <fis gis>8\arpeggio <e gis>8 <fis a>8 <e gis>4 }
    \\ { <a,, a,>4\arpeggio <fis,, fis,>8\arpeggio <gis,, gis,>8\arpeggio <cis, cis>2 } >> | % 6
  <cis, cis>8-> <a cis' e'>8 <gis cis' e'>8 r8 <gis,, gis,>8-> <gis b e'>8 <gis b dis'>8 r8 | % 7
  <cis, gis, cis>8-> <a cis' e'>8 <gis cis' e'>8 r8 <gis,, gis,>8-> <gis b e'>8 <gis b dis'>8 r8 | % 8
  <a,, a,>8-> <a cis' e'>8 <b,, b,>8-> <a b dis'>8 <e,, e,>8-> <b, e gis>8 <e gis b>8 r8 | % 9
  % page 51
  <dis gis b>8 <dis,, dis,>8 <dis fisis cis'>8 <dis,, dis,>8 <gis,, gis,>8-> <dis gis b>8 <gis b dis'>8 r8 | % 10
  <a,, a,>8-> <a cis' e'>8 <b,, b,>8-> <a b dis'>8 <e,, e,>8-> <b, e gis>8 <e gis b>8 r8 | % 11
  <a,, e, a,>8-> <e gis b>8-- <e gis cis'>8-- <e gis d'>8-- <a,, a,>8-> <cis fis a>8 <fis a cis'>8 r8 | % 12
  <fis,, fis,>8 <e ais cis'>8-- <e ais b>8-- <e ais cis'>8-- <b,, b,>8-> <fis a dis'>8-- <e a cis'>8-- <dis a b>8 | % 13
  <e,, e,>8-> <e gis b>8 <e gis bis>4 <e,, e,>16 e,16 cis16 e16 a4 | % 14
  <e, b,>16-> e16 gis16 b16 <cis, gis, cis>16-> gis16 cis'16 e'16 <gis,, gis,>16-> dis16 gis16 b16 <cis, gis,>16-> e16 gis16 cis'16 | % 15
  <b,, e, b,>16-> e16 gis16 b16 <e, b,>16-> e16 gis16 b16 <a,, a,>16-> cis16 e16 a16 <cis, gis,>16-> cis16 e16 gis16 | % 16
  <fis,, fis,>16-> cis16 e16 a16 <b,, b,>8-> <b, fis a>8 <e,, e,>8-> <e gis b>8 <e gis cis'>8 <e gis d'>8 | % 17
  <a,, a,>8-> <fis a cis'>8 <b,, fis, b,>8 <b, fis a>8 <e,, e,>16 b,16 e16 gis16 << { b4 } \\ { b8-> <dis' fis' a'>8 } >> | % 18
  <e,, e,>16-> b,16 e16 gis16 << { b4-> } \\ { b8 <dis' fis' a'>8 } >> <e,, e,>16-> b,16 e16 g16 << { b4-> } \\ { b8 <dis' fis' a'>8 } >> | % 19
  \key c \major
  % page 52
  \acciaccatura <e,, e,>8 e16 g16 g8 ~ g16 e16 d16 e16 b,16 d16 d8-> ~ d16 b,16 a,16 b,16 | % 20
  g,16 b,16 b,8 ~ b,16 g,16 fis,16 g,16 e,16 g,16 g,8-> ~ g,16 <e, e>16 <d, d>16 <e, e>16 | % 21
  <c, c c'>2-^ r4 r16 <e, e e'>16-> <d, d d'>16-> <e, e e'>16-> | % 22
  <c, c c'>2-^ r4 r16 <e, e e'>16-> <d, d d'>16-> <e, e e'>16-> | % 23
  <c, g, c>4 \clef treble <c' e' gis'>4\arpeggio <c' e' a'>4\arpeggio <b c' e' g'>4\arpeggio | % 24
  \clef bass <a c' e'>4\arpeggio <g a c' e'>4\arpeggio <f a c'>4\arpeggio <e a c'>4\arpeggio | % 25
  <d f a d'>8\arpeggio a'8 ~ a'16 g'16 f'16 g'16 a'4 <d, d>8 <e, e>8 | % 26
  <f, c f>8 aes8 ~ aes16 g16 f16 g16 aes4 d8-- e8-- | % 27
  <g, d f>4-> d8 e8 <g, d f>4-> c8-- d8-- | % 28
  \acciaccatura <c, g, c>8 \repeat tremolo 8 { g32 bes32 } \acciaccatura <f,, f,>8 \repeat tremolo 8 { d32 f32 } | % 29
  \acciaccatura <a,, a,>8 \repeat tremolo 8 { e32 a32 } \acciaccatura <ais,, ais,>8 \repeat tremolo 8 { e32 g32 } | % 30
  % page 53
  \acciaccatura <b,, b,>8 \repeat tremolo 8 { <b, e>32 g32 } \acciaccatura <cis, cis>8 \repeat tremolo 8 { <g b>32 e'32 } | % 31
  \acciaccatura <d, a, d>8 \repeat tremolo 8 { <fis a>32 c'32 } \acciaccatura <dis, dis>8 \repeat tremolo 8 { <fis a>32 c'32 } | % 32
  \acciaccatura <e, b, e>8 e16 g16 g8 ~ g16 e16 d16 e16 b,16 d16 d8-> ~ d16 b,16 a,16 b,16 | % 33
  g,16 b,16 b,8-> ~ b,16 g,16 fis,16 g,16 e,16 g,16 g,8 ~ g,16 <e, e>16 <d, d>16 <e, e>16 | % 34
  <c, c c'>2-> r4 r16 <e,, e, e>16-> <d,, d, d>16-> <e,, e, e>16-> | % 35
  <c,, c, c>2-^ r4 r16 <e,, e, e>16-> <d,, d, d>16-> <e,, e, e>16-> | % 36
  <c,, c,>4-> \clef treble <c' e' gis'>4\arpeggio <c' e' a'>4\arpeggio <bes c' e' g'>4\arpeggio | % 37
  <aes c' ees'>4\arpeggio \clef bass <g c' ees'>4\arpeggio <f aes c'>4\arpeggio <ees f aes c'>4\arpeggio | % 38
  <des f aes des'>8 aes'8 ~ aes'16 g'16 f'16 g'16 aes'4 <des, aes, des>8 <ees, ees>8 | % 39
  <f, f>8-> aes8 ~ aes16 g16 f16 g16 aes4 <des, des>8-> <c, c>8-> | % 40
  <bes,, bes,>4-> <des, des>8 <c, c>8-> <bes,, bes,>4-> <bes,, bes,>8-> <aes,, aes,>8-> | % 41
  <g,, g,>8 <g bes des'>8 <f,, f,>8-> <f bes des'>8 <fes,, fes,>8-> <fes aes bes des'>8 <ees,, ees,>8-> <ees g bes des'>8 | % 42
  \key aes \major
  % page 54
  <aes,, aes,>8 ees'8 ~ ees'16 c'16 bes16 c'16 aes16 c'16 c'8-> ~ c'16 aes16 g16 aes16 | % 43
  f16 aes16 aes8-> ~ aes16 f16 ees16 f16 c16 f16 f8-> ~ f16 c16 bes,16 c16 | % 44
  aes,8 <aes,, aes,>8 <f,, f,>4-> <c, g, c>4 ~ <c, g, c>16 <c, c>16-> <bes,, bes,>16-> <c, c>16-> | % 45
  <f,, f,>4-> <aes,, aes,>4-> <bes,, bes,>4-> <ees,, ees,>4-> | % 46
  <aes,, aes,>4-> ~ <aes,, aes,>16 <c, c>16 <bes,, bes,>16 <c, c>16 <g,, g,>4-> ~ <g,, g,>16 <c, c>16 <bes,, bes,>16 <c, c>16 | % 47
  <ges,, ges,>4 ~ <ges,, ges,>16 <c, c>16 <b,, b,>16 <c, c>16 <f,, f,>4-> ~ <f,, f,>16 <c, c>16 <b,, b,>16 <c, c>16 | % 48
  \key e \major
  <e,, e,>8 r8 <e, b, e>4\arpeggio <e, cis e>4\arpeggio <e, cis e>4\arpeggio | % 49
  <e, b, e>4\arpeggio <cis, gis, e>4\arpeggio <gis, dis gis>4\arpeggio <cis, gis, cis>4\arpeggio | % 50
  <b,, e, b,>4\arpeggio <b,, e, b,>4\arpeggio <a,, e, a,>4\arpeggio <cis, gis, cis>4\arpeggio | % 51
  << { <fis a>4\arpeggio <fis a>4\arpeggio <gis b>4\arpeggio <gis cis'>8\arpeggio <gis d'>8 }
    \\ { <fis, cis>4\arpeggio <b,, b,>4\arpeggio <e, b,>4\arpeggio <e,, e,>4\arpeggio } >> | % 52
  << { <fis a>4\arpeggio <fis a>8\arpeggio <fis gis>8\arpeggio <e gis>8 <fis a>8 <e gis>4 }
    \\ { <a,, a,>4\arpeggio <fis,, fis,>8\arpeggio <gis,, gis,>8\arpeggio <cis, cis>2 } >> | % 53
  <cis, gis, cis>8-> <a cis' e'>8 <gis cis' e'>8 r8 <gis,, gis,>8-> <gis b e'>8 <gis b dis'>8 r8 | % 54
  % page 55
  <cis, gis, cis>8-> <a cis' e'>8 <gis cis' e'>8 r8 <gis,, gis,>8-> <gis b e'>8 <gis b dis'>8 r8 | % 55
  <a,, a,>8-> <a cis' e'>8 <b,, b,>8-> <a b dis'>8 <e,, e,>8-> <b, e gis>8 <e gis b>8 r8 | % 56
  <dis gis b>8-> <dis,, dis,>8 <dis fisis cis'>8-> <dis,, dis,>8 <gis,, gis,>8-> <dis gis b>8 <gis b dis'>8 r8 | % 57
  <a,, a,>8-> <a cis' e'>8 <b,, b,>8-> <a b dis'>8 <e,, e,>8-> <b, e gis>8 <e gis b>8 r8 | % 58
  <a,, e, a,>8-> <e gis b>8-- <e gis cis'>8-- <e gis d'>8-- <a,, a,>8-> <cis fis a>8 <fis a cis'>8 r8 | % 59
  <fis,, fis,>8-> <e ais cis'>8-- <e ais b>8-- <e ais cis'>8-- <b,, b,>8-> <fis a dis'>8-- <e a cis'>8-- <dis a b>8-- | % 60
  <e,, e,>16-> e16 gis16 b16 bis4 <e,, e,>16 cis16 e16 fis16 a4 | % 61
  <e, b,>16-> e16 gis16 b16 d,16-> gis16 b16 e'16 cis,16-> fis16 ais16 e'16 c,16-> fis16 a16 dis'16 | % 62
  b,,16-> gis16 b16 e'16 <a,, a,>16-> fis16 b16 dis'16 <gis,, gis,>16-> gis16 b16 e'16 <g,, g,>16-> g16 c'16 e'16 | % 63
  <fis,, fis,>16 ais16 cis'16 e'16 <c, c>16 a16 c'16 e'16 <b,, b,>16 gis16 b16 dis'16 <b,,, b,,>16 a16 cis'16 e'16 | % 64
  \tuplet 3/2 { r16 e,,16 e,16 } \tuplet 3/2 { b,16 e16 gis16 } \tuplet 3/2 { b16 e'16 gis'16 } \tuplet 3/2 { b'16 e''16 gis''16 }
    % The rest is a sixteenth in the print, and then the bar would be too long.
    r32 e,,32 e,32 b,32 e32 gis32 b32 e'32 gis'32 b'32 e''32 gis''32 b''32 e'''32 gis'''32 b'''32 | % 65
  r2 <e, b, e>4\arpeggio r4 | % 66
  \acciaccatura <e,, e,>8 <e, b, e>1 | % 67
}

loudness = {
  s1\pp | % 1
  s4 s2.\< | % 2
  s2.\> s4\! | % 3
  s1\< | % 4
  s4.\> s8\! s4\pp s4\< | % 5
  s8 s4.\! s2\> | % 6
  s4.\mp\< s8\! s4.\> s8\! | % 7
  s4\< s8\! s4\> s8\! s4\< | % 8
  s4.\f s8\dim s2 | % 9
  s2\> s8\! s4.\< | % 10
  s4.\f s8\> s2 | % 11
  s8 s4.\! s2\dim | % 12
  s4 s2.\> | % 13
  s4\pp s2.\< | % 14
  s4\! s2.\> | % 15
  s2\< s4\! s4\f | % 16
  s8 s4.\dim s8 s4.\< | % 17
  s2 s4\pp s8\< s8\> | % 18
  s4\< s4\> s4\< s4\> | % 19
  s8\mf s8\cresc s2. | % 20
  s1 | % 21
  % The print only has "pesante" here, after the crescendo. The same goes for bar 35.
  s4\ff s4\sf s2 | % 22
  s4\< s4\sf s4 s4\> | % 23
  s8 s8\mp s4 s2\< | % 24
  s4\! s2.\> | % 25
  s2.\p s4\< | % 26
  s2 s2\! | % 27
  s1\> | % 28
  s2\pp s2\cresc | % 29
  s1 | % 30
  s1 | % 31
  s1 | % 32
  s2\f s2\< | % 33
  s2. s4\! | % 34
  s4\ff s4\sf s2 | % 35
  s4 s4\sf s2 | % 36
  s8 s8\mp s2.\< | % 37
  s4\! s2.\> | % 38
  s1\! | % 39
  s2\< s2\! | % 40
  s2.\< s4\cresc | % 41
  s1 | % 42
  s1\f | % 43
  s1 | % 44
  s4\< s4\sf s2 | % 45
  s4\< s4\sf\> s2 | % 46
  s4\! s4\> s2\dim | % 47
  s1 | % 48
  s4\pp s8 s8\< s2 | % 49
  s4 s8\! s8\> s2 | % 50
  s4\! s2.\< | % 51
  s2.\> s4\pp | % 52
  s4\< s4\! s2\> | % 53
  s4.\mf\< s8\! s4.\> s8\! | % 54
  s8 s4.\> s2 | % 55
  s2\f s2\dim | % 56
  s1\> | % 57
  s8\f s4.\> s2 | % 58
  s4\! s2.\dim | % 59
  s2\pp\< s4.\> s8\! | % 60
  s2\pp s2\< | % 61
  s4\! s2\> s4\dim | % 62
  s2\! s2\< | % 63
  s1\mf\> | % 64
  s1\pp | % 65
  s1 | % 66
  s1 | % 67
}

pace = {
  \tempo "Lento" 4 = 50 s1*5 | % 1 to 5
  s4 \tempo "poco rit." 4 = 48 s4 \tempo 4 = 45 s4 \tempo 4 = 41 s4 | % 6
  \tempo 4 = 50 s1 | % 7
  \tempo "poco rit." 4 = 49 s4 \tempo 4 = 47 s4 \tempo 4 = 45 s4 \tempo 4 = 42 s4 | % 8
  \tempo "a tempo" 4 = 50 s1*4 | % 9 to 12
  \tempo "poco rit." 4 = 49 s4 \tempo 4 = 47 s4 \tempo 4 = 45 s4 \tempo 4 = 42 s4 | % 13
  \tempo "a tempo" 4 = 50 s1*5 | % 14 to 18
  s4 \tempo "rall." 4 = 48 s4 \tempo 4 = 44 s4 \tempo 4 = 39 s4 | % 19
  \tempo 4 = 54 s1*4 | % 20 to 23
  \tempo "poco tranquillo" 4 = 50 s1*5 | % 24 to 28
  \tempo "Meno mosso (più tranquillo)" 4 = 46 s1*2 | % 29, 30
  \tempo "accel." 4 = 48 s4 \tempo 4 = 50 s4 \tempo 4 = 52 s4 \tempo 4 = 54 s4 | % 31
  \tempo 4 = 56 s4 \tempo 4 = 58 s4 \tempo 4 = 60 s4 \tempo 4 = 62 s4 | % 32
  \tempo "Più mosso" 4 = 64 s1*2 | % 33, 34
  \tempo "pesante" 4 = 58 s1*2 | % 35, 36
  \tempo "poco tranquillo" 4 = 54 s1*5 | % 37 to 41
  \tempo "rall." 4 = 52 s4 \tempo 4 = 49 s4 \tempo 4 = 46 s4 \tempo 4 = 42 s4 | % 42
  \tempo "Più mosso" 4 = 64 s1*2 | % 43, 44
  \tempo "largamente" 4 = 54 s1*2 | % 45, 46
  s2 \tempo "rall." 4 = 50 s4 \tempo 4 = 48 s4 | % 47
  \tempo 4 = 46 s4 \tempo 4 = 44 s4 \tempo 4 = 41 s4 \tempo 4 = 38 s4 | % 48
  \tempo "Tempo primo" 4 = 50 s1*4 | % 49 to 52
  s4 \tempo "poco rit." 4 = 48 s4 \tempo 4 = 45 s4 \tempo 4 = 41 s4 | % 53
  \tempo 4 = 50 s1 | % 54
  s4. \tempo "poco rit." 4 = 48 s8 \tempo 4 = 46 s4 \tempo 4 = 42 s4 | % 55
  \tempo "a tempo" 4 = 50 s1*4 | % 56 to 59
  \tempo "poco rit." 4 = 49 s4 \tempo 4 = 47 s4 \tempo 4 = 45 s4 \tempo 4 = 41 s4 | % 60
  \tempo "più tranquillo" 4 = 46 s1*2 | % 61, 62
  \tempo "morendo" 4 = 45 s4 \tempo 4 = 44 s4 \tempo 4 = 42 s4 \tempo 4 = 40 s4 | % 63
  \tempo 4 = 42 s1 | % 64
  \tempo 4 = 40 s1*3 | % 65 to 67
}

% New with every beat, with every half of a bar, or where the left hand has a rest after its chords
beats = { s4\sustainOff\sustainOn s4\sustainOff\sustainOn s4\sustainOff\sustainOn s4\sustainOff\sustainOn }
halves = { s2\sustainOff\sustainOn s2\sustainOff\sustainOn }
lifted = { s4.\sustainOff\sustainOn s8\sustainOff s4.\sustainOn s8\sustainOff }
stepping = { s4\sustainOff\sustainOn s4\sustainOff\sustainOn s4.\sustainOff\sustainOn s8\sustainOff }

pedal = {
  \beats \beats \beats \beats \beats | % 1 to 5
  s4\sustainOff\sustainOn s8\sustainOff\sustainOn s8\sustainOff\sustainOn s4\sustainOff\sustainOn s4\sustainOff\sustainOn | % 6
  \lifted \lifted | % 7, 8
  \stepping \stepping \stepping | % 9 to 11
  s4\sustainOff\sustainOn s4\sustainOff\sustainOn s4.\sustainOff\sustainOn s8\sustainOff | % 12
  \halves | % 13
  s2\sustainOff\sustainOn s2\sustainOff\sustainOn | % 14
  \beats \beats \beats \beats \beats | % 15 to 19
  \beats \beats | % 20, 21
  s4\sustainOff\sustainOn s4\sustainOff\sustainOn s4\sustainOff\sustainOn s4\sustainOff | % 22
  s4\sustainOn s4\sustainOff\sustainOn s4\sustainOff\sustainOn s4\sustainOff | % 23
  s4\sustainOn s4\sustainOff\sustainOn s4\sustainOff\sustainOn s4\sustainOff\sustainOn | % 24
  \beats \beats \beats \beats | % 25 to 28
  \halves \halves \halves \halves | % 29 to 32
  \beats \beats | % 33, 34
  s4\sustainOff\sustainOn s4\sustainOff\sustainOn s4\sustainOff\sustainOn s4\sustainOff | % 35
  s4\sustainOn s4\sustainOff\sustainOn s4\sustainOff\sustainOn s4\sustainOff | % 36
  s4\sustainOn s4\sustainOff\sustainOn s4\sustainOff\sustainOn s4\sustainOff\sustainOn | % 37
  \beats \beats \beats | % 38 to 40
  s4\sustainOff\sustainOn s8\sustainOff\sustainOn s8\sustainOff\sustainOn s4\sustainOff\sustainOn s8\sustainOff\sustainOn s8\sustainOff\sustainOn | % 41
  \beats \beats \beats | % 42 to 44
  s8\sustainOff s8\sustainOn s4\sustainOff\sustainOn s4\sustainOff\sustainOn s4\sustainOff | % 45
  s4\sustainOn s4\sustainOff\sustainOn s4\sustainOff\sustainOn s4\sustainOff\sustainOn | % 46
  \beats \beats | % 47, 48
  \beats \beats \beats \beats | % 49 to 52
  s4\sustainOff\sustainOn s8\sustainOff\sustainOn s8\sustainOff\sustainOn s4\sustainOff\sustainOn s4\sustainOff\sustainOn | % 53
  \lifted \lifted | % 54, 55
  \stepping \stepping \stepping | % 56 to 58
  s4\sustainOff\sustainOn s4\sustainOff\sustainOn s4.\sustainOff\sustainOn s8\sustainOff | % 59
  \halves \halves | % 60, 61
  \beats \beats \beats | % 62 to 64
  s1\sustainOff\sustainOn | % 65
  s4 s4\sustainOff s4\sustainOn s4\sustainOff | % 66
  s1\sustainOn | % 67
}

\score {
  \new PianoStaff \with { connectArpeggios = ##t } <<
    \new Staff << \pace \right >>
    \new Dynamics \loudness
    \new Staff \with { \consists "Span_arpeggio_engraver" connectArpeggios = ##t } \left
    \new Dynamics \pedal
  >>
  \layout { }
  \midi { }
}
