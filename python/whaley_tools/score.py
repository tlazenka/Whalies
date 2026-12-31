"""Make a MIDI file of a score that is written down in LilyPond's notation.

It reads as much of the notation as Cullen/deep-river.ly has, and stops at anything else. What it expects are the variables right, left,
loudness, pace and pedal. Every bar has to be as long as it should be, and has to have the number that stands behind it.

The notes are where they are written, so that somebody can count bars and beats in the file. A chord that is rolled is struck at once
there, and the text "arpeggio" says that it is rolled. Ada/lovelace/core/music.c does that when it plays the file. Channel 1 has the
voice with the melody, channel 2 what the right hand has besides, and the left hand is a track of its own.
"""
from argparse import Namespace
from dataclasses import dataclass, field
from fractions import Fraction
from pathlib import Path
import re
import struct

WHOLE = 1920  # ticks
GRACE = 40    # so long is a small note, and it comes before the beat

TOKEN = re.compile(r'''\s+
    | (?P<bar>\|) (?:[ \t]*%[^\n]*?(?P<number>\d+)[ \t]*(?=\n))?
    | (?P<comment>%[^\n]*)
    | (?P<text>"[^"]*")
    | (?P<mark>->|-\^|--|-\.|~|\\[<>!])
    | (?P<sign><<|>>|\\\\|[{}<>=])
    | (?P<command>\\[A-Za-z]+)
    | (?P<note>(?:[a-g](?:is|es)*|as|[rs])(?![A-Za-z])[',]*)
    | (?P<name>[A-Za-z]+)
    | (?P<amount>\d+(?:/\d+)?\.*(?:\*\d+)?)
''', re.X)

LEVELS = {'pp': 46, 'p': 54, 'mp': 62, 'mf': 74, 'f': 88, 'ff': 100}
STEP = 10     # how much louder a hairpin gets that doesn't lead to a mark
ACCENT = {'->': 9, '-^': 12, '--': 3}
SIGNS = {'\\arpeggio', '\\sf', '\\cresc', '\\dim', '\\sustainOn', '\\sustainOff'} | {'\\' + level for level in LEVELS}   # after a note
SMALL, OTHERS, LEFT = -14, -11, -9   # than the melody


@dataclass
class Struck:
    """Notes that a voice strikes at once"""
    voice: str
    start: Fraction
    length: Fraction
    pitches: list[int]
    marks: set[str] = field(default_factory=set)
    tied: set[int] = field(default_factory=set)
    small: int = 0            # a small note: so many places before the one that it belongs to


def pitch_of(name: str) -> int:
    letters = name.rstrip("',")
    letters = {'as': 'aes', 'es': 'ees'}.get(letters, letters)
    pitch = 48 + {'c': 0, 'd': 2, 'e': 4, 'f': 5, 'g': 7, 'a': 9, 'b': 11}[letters[0]]
    pitch += letters[1:].count('is') - letters[1:].count('es')
    return pitch + 12 * (name.count("'") - name.count(','))


def length_of(amount: str) -> Fraction:
    number, _, times = amount.partition('*')
    dots = number.count('.')
    return Fraction(1, int(number.rstrip('.'))) * (2 - Fraction(1, 2 ** dots)) * int(times or 1)


class Reader:
    def __init__(self, source: str):
        self.tokens = []
        at = 0
        while at < len(source):
            found = TOKEN.match(source, at)
            if not found:
                raise ValueError(f'line {source.count(chr(10), 0, at) + 1}: {source[at:at + 20]!r} is not read here')
            if found.lastgroup and found.lastgroup != 'comment':
                kind = 'bar' if found['bar'] else found.lastgroup
                self.tokens.append((kind, found['number'] if kind == 'bar' else found[kind], source.count('\n', 0, at) + 1))
            at = found.end()
        self.at = 0
        self.variables = {}

    def wrong(self, what: str):
        line = self.tokens[min(self.at, len(self.tokens) - 1)][2]
        raise ValueError(f'line {line}: {what}')

    def peek(self) -> str | None:
        return self.tokens[self.at][1] if self.at < len(self.tokens) else None

    def kind(self) -> str | None:
        return self.tokens[self.at][0] if self.at < len(self.tokens) else None

    def take(self, expected: str | None = None) -> str:
        found = self.peek()
        if found is None or expected not in (None, found):
            self.wrong(f'{expected or "more"} is missing')
        self.at += 1
        return found

    def block(self) -> tuple[int, int]:
        """What stands between braces: where it begins, and where it ends"""
        self.take('{')
        first, depth = self.at, 1
        while depth:
            depth += {'{': 1, '}': -1}.get(self.take(), 0)
        return first, self.at - 1

    def read_variables(self):
        while self.kind():
            if self.peek() == '\\version':
                self.at += 2
            elif self.peek() == '\\header':
                self.take()
                self.block()
            elif self.kind() in ('name', 'note'):
                name = self.take()
                self.take('=')
                self.variables[name] = self.block()
            else:
                self.wrong(f'{self.peek()} is not read here')


class Part:
    """One variable from its beginning to its end, with what is struck in it, and with the marks that stand at a time"""
    def __init__(self, reader: Reader, name: str):
        self.reader, self.struck, self.marks, self.paces, self.keys = reader, [], [], [], []
        if name not in reader.variables:
            raise ValueError(f'there is no variable {name}')
        self.end = self.play(*reader.variables[name], Fraction(0), 'tune', Fraction(1))

    def play(self, first: int, last: int, now: Fraction, voice: str, factor: Fraction) -> Fraction:
        kept, self.reader.at = self.reader.at, first
        while self.reader.at < last:
            now = self.element(now, voice, factor)
        self.reader.at = kept
        return now

    def braces(self, now: Fraction, voice: str, factor: Fraction = Fraction(1)) -> Fraction:
        return self.play(*self.reader.block(), now, voice, factor)

    def element(self, now: Fraction, voice: str, factor: Fraction) -> Fraction:
        r = self.reader
        kind, what = r.kind(), r.peek()
        if kind == 'bar':
            r.take()
            if now.denominator != 1:
                r.wrong(f'bar {int(now) + 1} is not over, only {now - int(now)} of it')
            if what and int(what) != now:
                r.wrong(f'this is the end of bar {now}, and not of {what}')
        elif kind == 'note' or what == '<':
            return self.note(now, voice, factor)
        elif what == '<<':
            return self.together(now, voice, factor)
        elif what == '{':
            return self.braces(now, voice, factor)
        elif what == '\\new':
            r.take()
            r.take('Voice')
            r.take('=')
            return self.braces(now, r.take().strip('"'), factor)
        elif what in ('\\grace', '\\acciaccatura'):
            r.take()
            before, self.struck = self.struck, []
            if what == '\\grace':
                self.braces(now, voice)
            else:
                self.note(now, voice, factor)
            small, self.struck = self.struck, before
            for i, s in enumerate(small):
                s.start, s.small = now, len(small) - i
            self.struck += small
        elif what == '\\repeat':
            r.take()
            if r.take() not in ('tremolo', 'unfold'):
                r.wrong('only tremolo and unfold are repeated here')
            times = int(r.take())
            first, last = r.block()
            for _ in range(times):
                now = self.play(first, last, now, voice, factor)
        elif what == '\\tuplet':
            r.take()
            return self.braces(now, voice, factor / Fraction(r.take()))
        elif what == '\\key':
            r.take()
            self.keys.append((now, pitch_of(r.take()) % 12, r.take() == '\\minor'))
        elif what == '\\time':
            r.take()
            r.take('4/4')
        elif what == '\\clef':
            r.take()
            r.take()
        elif what == '\\tempo':
            r.take()
            if r.kind() == 'text':
                r.take()
            r.take('4')
            r.take('=')
            self.paces.append((now, int(r.take())))
        elif what in ('\\voiceOne', '\\voiceTwo'):
            r.take()
        elif kind == 'command' and what[1:] in r.variables:
            r.take()
            return self.play(*r.variables[what[1:]], now, voice, factor)
        else:
            r.wrong(f'{what} is not read here')
        return now

    def together(self, now: Fraction, voice: str, factor: Fraction) -> Fraction:
        """Voices at the same time. All of them are equally long."""
        r = self.reader
        r.take('<<')
        ends = []
        while r.peek() != '>>':
            if r.peek() == '\\\\':
                r.take()
            else:
                ends.append(self.element(now, voice, factor))
        r.take('>>')
        if len(set(ends)) != 1:
            r.wrong(f'these voices end at different times: {", ".join(map(str, ends))}')
        return ends[0]

    def note(self, now: Fraction, voice: str, factor: Fraction) -> Fraction:
        r = self.reader
        pitches, tied, marks = [], set(), set()
        silent = r.peek() in ('r', 's')
        if r.peek() == '<':
            r.take()
            while r.peek() != '>':
                pitches.append(pitch_of(r.take()))
                if r.peek() == '~':
                    r.take()
                    tied.add(pitches[-1])
            r.take('>')
        else:
            name = r.take()
            pitches = [] if silent else [pitch_of(name)]
        if r.kind() != 'amount':
            r.wrong('a note has no length')
        length = length_of(r.take()) * factor
        while r.kind() == 'mark' or r.peek() in SIGNS:
            mark = r.take()
            if mark == '~':
                tied |= set(pitches)
            elif silent:
                self.marks.append((now, mark))
            else:
                marks.add(mark)
        if pitches != sorted(set(pitches)):
            r.wrong('a chord is written from the bottom up')
        if pitches:
            self.struck.append(Struck(voice, now, length, pitches, marks, tied))
        return now + length


def joined(struck: list[Struck]) -> list[Struck]:
    """Notes that are tied are one, and are struck once."""
    done = []
    open_ties = {}
    for s in sorted(struck, key=lambda s: (s.start, -s.small)):
        going = {p: open_ties.pop((s.voice, p)) for p in s.pitches if (s.voice, p) in open_ties} if not s.small else {}
        for p, first in going.items():
            if first.start + first.length != s.start:
                raise ValueError(f'bar {int(s.start) + 1}: a tie leads to nothing')
            first.length += s.length
            if p in s.tied:
                open_ties[s.voice, p] = first
        for p in s.pitches:
            if p not in going:
                one = Struck(s.voice, s.start, s.length, [p], s.marks | ({'top'} if p == s.pitches[-1] else set()), set(), s.small)
                done.append(one)
                if p in s.tied:
                    open_ties[s.voice, p] = one
    if open_ties:
        raise ValueError(f'bar {int(min(s.start for s in open_ties.values())) + 1}: a tie leads to nothing')
    return done


def loudness(marks: list[tuple[Fraction, str]]):
    """How loud it is at a time. A hairpin goes on until the next mark, and leads to that if it says how loud."""
    marks = [(at, mark[1:]) for at, mark in marks if mark != '\\sf']
    curve, level = [], LEVELS['mp']
    for i, (at, mark) in enumerate(marks):
        if mark in LEVELS:
            level = LEVELS[mark]
        if mark in ('<', '>', 'cresc', 'dim'):
            later = [(when, name) for when, name in marks[i + 1:] if when > at]
            until, to = later[0] if later else (at, '')
            to = next((name for when, name in later if when == until and name in LEVELS), to)
            up = 1 if mark in ('<', 'cresc') else -1
            target = LEVELS[to] if to in LEVELS and (LEVELS[to] - level) * up > 0 else level + STEP * up
            curve += [(at, level), (until, target)]
            level = target
        else:
            curve.append((at, level))

    def at_time(when: Fraction) -> float:
        before = [(at, y) for at, y in curve if at <= when]
        after = [(at, y) for at, y in curve if at > when]
        if not before or not after:
            return (before or after)[-1 if before else 0][1]
        (a, y), (b, z) = before[-1], after[0]
        # Between two marks it stays as it is, unless a hairpin goes from the one to the other.
        return y + (z - y) * float((when - a) / (b - a)) if (a, y) in ramps and ramps[a, y] == (b, z) else y

    ramps = {curve[i]: curve[i + 1] for i in range(len(curve) - 1) if curve[i][0] < curve[i + 1][0] and curve[i][1] != curve[i + 1][1]}
    return at_time


def variable(number: int) -> bytes:
    parts = [number & 0x7f]
    while number := number >> 7:
        parts.append(number & 0x7f | 0x80)
    return bytes(reversed(parts))


def track(events: list[tuple[int, int, bytes]]) -> bytes:
    """Events are (tick, order, bytes): of those at the same tick the lowest order comes first."""
    out, last = b'', 0
    for tick, _, event in sorted(events):
        out += variable(tick - last) + event
        last = tick
    out += variable(0) + b'\xff\x2f\x00'
    return b'MTrk' + struct.pack('>I', len(out)) + out


def meta(kind: int, content: bytes) -> bytes:
    return bytes((0xff, kind)) + variable(len(content)) + content


def events_of(part: Part, name: str, channels: dict[str, int], loud, sharp: set[Fraction], balance: int) -> list[tuple[int, int, bytes]]:
    notes = {}
    for s in joined(part.struck):
        channel, pitch = channels[s.voice], s.pitches[0]
        start = int(s.start * WHOLE) - s.small * GRACE
        if start < 0:
            raise ValueError('bar 1: there is no time for a small note before the beginning')
        end = start + GRACE if s.small else int((s.start + s.length) * WHOLE)
        if '-.' in s.marks:
            end = start + (end - start) // 2
        level = loud(s.start) + balance + sum(ACCENT.get(mark, 0) for mark in s.marks) + (ACCENT['-^'] if s.start in sharp and not s.small else 0)
        if s.small:
            level += SMALL
        elif balance == 0 and (channel or 'top' not in s.marks):
            level += OTHERS
        # Two voices of a hand on the same key are one note.
        other = notes.get((channel, pitch, start))
        notes[channel, pitch, start] = (max(end, other[0]), max(level, other[1])) if other else (end, level)
    events = [(0, 0, meta(3, name.encode()))]
    for (channel, pitch, start), (end, level) in notes.items():
        again = min((at for c, p, at in notes if (c, p) == (channel, pitch) and at > start), default=end)
        events.append((start, 3, bytes((0x90 | channel, pitch, max(1, min(127, round(level)))))))
        events.append((min(end, again), 1, bytes((0x80 | channel, pitch, 0))))
    events += [(tick, 2, meta(1, b'arpeggio')) for tick in sorted({int(s.start * WHOLE) for s in part.struck if '\\arpeggio' in s.marks})]
    return events


def build(source: str) -> bytes:
    reader = Reader(source.split('\\score')[0])
    reader.read_variables()
    right, left, marks, pace, pedal = (Part(reader, name) for name in ('right', 'left', 'loudness', 'pace', 'pedal'))
    ends = {name: part.end for name, part in (('right', right), ('left', left), ('loudness', marks), ('pace', pace), ('pedal', pedal))}
    if len(set(ends.values())) != 1:
        raise ValueError(f'the parts are not equally long: {", ".join(f"{name} {end}" for name, end in ends.items())}')
    if [at for at, *_ in right.keys] != [at for at, *_ in left.keys]:
        raise ValueError('the hands change to another key at different times')

    loud = loudness(marks.marks)
    sharp = {at for at, mark in marks.marks if mark == '\\sf'}
    first = events_of(right, 'right hand', {'tune': 0, 'under': 1}, loud, sharp, 0)
    second = events_of(left, 'left hand', {'tune': 0}, loud, sharp, LEFT)
    first.append((0, 0, meta(0x58, bytes((4, 2, 24, 8)))))
    for at, tonic, minor in right.keys:
        fifths = (tonic * 7 + (3 if minor else 0) + 5) % 12 - 5     # from five flats to six sharps
        first.append((int(at * WHOLE), 0, meta(0x59, struct.pack('>bB', fifths, minor))))
    for at, quarters in pace.paces:
        first.append((int(at * WHOLE), 0, meta(0x51, struct.pack('>I', round(60_000_000 / quarters))[1:])))
    # The pedal goes with the small notes before a beat, and down again a moment after it was up.
    early = {s.start: s.small * GRACE for s in left.struck if s.small}
    for at, mark in pedal.marks:
        tick = int(at * WHOLE) - early.get(at, 0)
        down = mark == '\\sustainOn'
        first.append((tick + 10 if down else tick, 4, bytes((0xb0, 64, 127 if down else 0))))
    last = int(right.end * WHOLE)
    first.append((last, 5, bytes((0xb0, 64, 0))))
    return b'MThd' + struct.pack('>IHHH', 6, 1, 2, WHOLE // 4) + track(first) + track(second)


def run(args: Namespace, root: Path) -> int:
    source, target = args.score, args.midi or args.score.with_suffix('.mid')
    data = build(source.read_text(encoding='utf-8'))
    if args.check:
        if not target.is_file() or target.read_bytes() != data:
            raise ValueError(f'{target} is not what {source} says. This makes it again: whaley.py score {source}')
        print(f'{target} is what {source} says.')
    else:
        target.write_bytes(data)
        print(f'{target}: {len(data)} bytes')
    return 0
