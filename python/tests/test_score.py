"""The MIDI file of a score: it is what the score says, and a bar that is too short or too long is found."""
from pathlib import Path
import struct
import unittest

from whaley_tools import score

ROOT = Path(__file__).resolve().parents[2]
SONG = ROOT / "Cullen/deep-river.ly"

SHORT = r"""
\version "2.24.0"
right = { \key e \major \time 4/4 %(right)s
}
left = { \key e \major \time 4/4 %(left)s
}
loudness = { %(loudness)s }
pace = { \tempo "Lento" 4 = 60 s1*%(bars)d }
pedal = { s1*%(bars)d }
\score { }
"""


def read(data):
    """Every track of a MIDI file: (tick, bytes) for each event, without its running status, as this writer has none"""
    if data[:4] != b"MThd":
        raise ValueError("no header")
    _, tracks, per_quarter = struct.unpack(">HHH", data[8:14])
    at, found = 14, []
    for _ in range(tracks):
        if data[at:at + 4] != b"MTrk":
            raise ValueError("no track")
        end = at + 8 + struct.unpack(">I", data[at + 4:at + 8])[0]
        at, tick, events = at + 8, 0, []
        while at < end:
            wait = 0
            while True:
                wait = wait << 7 | data[at] & 0x7f
                at += 1
                if not data[at - 1] & 0x80:
                    break
            tick += wait
            length = 3 + data[at + 2] if data[at] == 0xff else 3
            events.append((tick, data[at:at + length]))
            at += length
        found.append(events)
    return per_quarter, found


def struck(events, channel=0):
    return [(tick, event[1], event[2]) for tick, event in events if event[0] == 0x90 | channel]


class ScoreTests(unittest.TestCase):
    def build(self, right, left="r1 | % 1", loudness="s1\\mf", bars=1):
        return read(score.build(SHORT % {"right": right, "left": left, "loudness": loudness, "bars": bars}))

    def test_the_file_is_what_the_score_says(self):
        self.assertEqual(score.build(SONG.read_text(encoding="utf-8")), SONG.with_suffix(".mid").read_bytes(), "make deep-river makes it again")

    def test_the_song(self):
        per_quarter, tracks = read(SONG.with_suffix(".mid").read_bytes())
        self.assertEqual((per_quarter, len(tracks)), (480, 2))
        self.assertEqual([len(struck(tracks[0])), len(struck(tracks[0], 1)), len(struck(tracks[1]))], [858, 126, 1139])
        self.assertEqual(max(tick for track in tracks for tick, _ in track), 67 * 1920)
        # The tune begins in the second bar: G#4 F#4 E4 F#4 C#4.
        tune = [pitch for tick, pitch, _ in struck(tracks[0]) if 1920 <= tick < 2 * 1920]
        self.assertEqual(tune[:5], [68, 66, 64, 66, 61])
        keys = [(tick // 1920 + 1, struct.unpack(">b", event[3:4])[0]) for tick, event in tracks[0] if event[:2] == b"\xff\x59"]
        self.assertEqual(keys, [(1, 4), (20, 0), (43, -4), (49, 4)])

    def test_a_bar_that_is_too_short_or_too_long(self):
        for right, says in (("e'2 e'4 | % 1", "bar 1 is not over, only 3/4 of it"), ("e'2 e'4. e'4 | % 1", "bar 2 is not over, only 1/8 of it"),
                            ("e'2 e'2 | % 2", "this is the end of bar 1, and not of 2"),
                            ("\\tuplet 3/2 { e'8 e'8 } e'2. | % 1", "bar 1 is not over, only 11/12 of it"),
                            ("e'1 | % 1\ne'1 | % 2", "the parts are not equally long: right 2, left 1, loudness 1, pace 1, pedal 1")):
            with self.subTest(right=right), self.assertRaises(ValueError) as wrong:
                self.build(right)
            self.assertIn(says, str(wrong.exception))

    def test_what_it_does_not_read(self):
        for right, says in (("e'1 ! | % 1", "'! | % 1"), ("\\relative { e'1 } | % 1", "\\relative is not read here"), ("e' | % 1", "a note has no length"),
                            ("<gis' e'>1 | % 1", "a chord is written from the bottom up"), ("e'1 ~ | % 1", "bar 1: a tie leads to nothing"),
                            ("\\acciaccatura dis'8 e'1 | % 1", "bar 1: there is no time for a small note")):
            with self.subTest(right=right), self.assertRaises(ValueError) as wrong:
                self.build(right)
            self.assertIn(says, str(wrong.exception))

    def test_ties_small_notes_and_rolled_chords(self):
        _, (right, _) = self.build("r1 | % 1\n\\acciaccatura dis'8 e'4 ~ e'8 r8 <e' gis'>2\\arpeggio | % 2", "r1 | % 1\nr1 | % 2", "s1\\mf s1", 2)
        self.assertEqual([(tick, pitch) for tick, pitch, _ in struck(right)],
                         [(1920 - score.GRACE, 63), (1920, 64), (1920 + 960, 64), (1920 + 960, 68)])
        self.assertEqual([tick for tick, event in right if event[0] == 0x80 and event[1] == 64], [1920 + 720, 2 * 1920])
        self.assertEqual([tick for tick, event in right if event[:2] == b"\xff\x01"], [1920 + 960])

    def test_loudness(self):
        _, (right, _) = self.build("e'4 e'4 e'4 e'4 | % 1", loudness="s4\\p s4\\< s4 s4\\f")
        level = [loud for _, _, loud in struck(right)]
        self.assertEqual(level[0], score.LEVELS["p"])
        self.assertEqual(level[3], score.LEVELS["f"])
        self.assertEqual(level, sorted(level))
        self.assertLess(level[1], level[2])


if __name__ == "__main__":
    unittest.main()
