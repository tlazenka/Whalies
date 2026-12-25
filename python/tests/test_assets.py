from argparse import Namespace
import hashlib
import json
from pathlib import Path
import re
import struct
import tempfile
import unittest
import zlib

from whaley_tools import assets
from whaley_tools.assets import make_game_source, read_game, run, stage_assets, staged_names, without_color_profile

ROOT = Path(__file__).resolve().parents[2]
SCALA = ROOT / "Scala" / "shared" / "src" / "main" / "scala" / "whaley" / "core"


def chunk(kind: bytes, content: bytes) -> bytes:
    return struct.pack(">I", len(content)) + kind + content + struct.pack(">I", zlib.crc32(kind + content))


def png(*extra: bytes, color=(10, 20, 30)) -> bytes:
    """One pixel."""
    header = chunk(b"IHDR", struct.pack(">IIBBBBB", 1, 1, 8, 2, 0, 0, 0))
    return b"\x89PNG\r\n\x1a\n" + header + b"".join(extra) + chunk(b"IDAT", zlib.compress(b"\0" + bytes(color))) + chunk(b"IEND", b"")


class GameDataTests(unittest.TestCase):
    """The tables of the Scala port, from the files of the game."""

    @classmethod
    def setUpClass(cls):
        cls.game = read_game(ROOT)
        cls.source = make_game_source(cls.game)

    def test_the_c_core_has_the_same_tables(self):
        # Its baker is the reader of both; what it wrote is checked in.
        listing = (ROOT / "C/core/wy_data.c").read_text(encoding="utf-8")
        for texture in self.game["textures"]:
            self.assertIn(f'"{texture["file"]}"', listing)
            self.assertIn(f'"{texture["file"]}", {texture["width"]}, {texture["height"]})', self.source)

    def test_every_level_is_there_for_both_screens(self):
        self.assertEqual(len(self.game["levels"]), 12)
        self.assertEqual(len(re.findall(r"private def level\d+: LevelMap", self.source)), 12)
        for index, level in enumerate(self.game["levels"]):
            with self.subTest(level=index):
                self.assertEqual(len(level["background"]), level["width"] * level["height"])
                self.assertEqual(len(level["meta"]), level["width"] * level["height"])
                self.assertTrue(level["flames"])
                self.assertTrue(any(kind == "COIN" for _, _, kind in level["objects"]))

    def test_names_are_the_ones_the_port_uses(self):
        for name in ("Bubble", "PlayerSheet", "TitleFont2", "TallPainting1", "TallScanlines", "MenuBack", "Dust"):
            self.assertRegex(self.source, rf"val {name}: \w+ = ")

    def test_an_unreadable_tile_is_refused(self):
        with self.assertRaisesRegex(ValueError, "more than one digit"):
            assets.digits([1, 2, 10])

    def test_lists_that_are_written_twice_agree(self):
        look = (ROOT / "C/presentation/whaley_look.c").read_text(encoding="utf-8")
        scala_look = (SCALA / "Look.scala").read_text(encoding="utf-8")
        listed = re.search(r"newImages = Vector\((.*?)\)", scala_look, re.S).group(1)
        self.assertEqual(tuple(re.findall(r'"([^"]+)"', listed)), assets.LOOK_IMAGES)
        for name in assets.LOOK_IMAGES:
            self.assertIn(f'"{name}"', look)
        for name in assets.UNUSED_IMAGES:
            self.assertIn(f'images(index) != "{name}"', scala_look)
        sounds = (SCALA / "Sounds.scala").read_text(encoding="utf-8")
        self.assertEqual(set(re.findall(r'extends Sound\("([^"]+)"\)', sounds)), set(assets.SOUNDS))


class ColorProfileTests(unittest.TestCase):
    def test_only_the_color_chunks_go(self):
        text = chunk(b"tEXt", b"Comment\0kept")
        profiles = [chunk(b"gAMA", struct.pack(">I", 45455)), chunk(b"cHRM", bytes(32)), chunk(b"sRGB", b"\0"), chunk(b"iCCP", b"x\0\0" + zlib.compress(b"p"))]
        self.assertEqual(without_color_profile(png(*profiles, text)), png(text))
        self.assertEqual(without_color_profile(png(text)), png(text))

    def test_other_files_are_left_alone(self):
        for content in (b"", b"RIFF....WAVE", b"ID3 sound"):
            self.assertEqual(without_color_profile(content), content)


class StagingTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.source = self.root / "Assets"
        self.source.mkdir(parents=True)
        self.output = self.root / "staged"

    def manifest(self) -> dict:
        return json.loads((self.output / "provenance.json").read_text(encoding="utf-8"))

    def test_files_are_staged_with_where_they_came_from(self):
        (self.source / "painting.png").write_bytes(png(chunk(b"sRGB", b"\0")))
        (self.source / "coin.wav").write_bytes(b"a sound")
        stage_assets(self.output, ["coin.wav", "painting.png"], root=self.root)
        self.assertEqual((self.output / "coin.wav").read_bytes(), b"a sound")
        self.assertEqual((self.output / "painting.png").read_bytes(), png())
        for name, entry in self.manifest().items():
            self.assertEqual(entry["source"], f"Assets/{name}")
            self.assertEqual(entry["sha256"], hashlib.sha256((self.output / name).read_bytes()).hexdigest())
        before = {path: path.stat().st_mtime_ns for path in self.output.iterdir()}
        stage_assets(self.output, ["coin.wav", "painting.png"], root=self.root)
        self.assertEqual({path: path.stat().st_mtime_ns for path in self.output.iterdir()}, before, "nothing is written twice")

    def test_only_what_was_staged_before_is_cleared_away(self):
        for name in ("old.png", "new.png"):
            (self.source / name).write_bytes(png())
        stage_assets(self.output, ["old.png"], root=self.root)
        (self.output / "somebody else's.png").write_bytes(b"not ours")
        with self.assertRaises(FileNotFoundError):
            stage_assets(self.output, ["missing.png"], root=self.root)
        self.assertTrue((self.output / "old.png").is_file(), "a failure takes nothing away")
        stage_assets(self.output, ["new.png"], root=self.root)
        self.assertEqual({path.name for path in self.output.iterdir()}, {"new.png", "somebody else's.png", "provenance.json"})

    def test_an_empty_file_is_refused(self):
        (self.source / "empty.wav").write_bytes(b"")
        with self.assertRaisesRegex(ValueError, "Empty asset"):
            stage_assets(self.output, ["empty.wav"], root=self.root)

    def test_a_broken_manifest_clears_nothing_away(self):
        self.output.mkdir()
        outside = self.root / "keep.png"
        outside.write_bytes(b"keep")
        invalid = ["{broken", "[]", "null"] + [json.dumps({name: {"sha256": "unused"}})
            for name in ("../keep.png", "..\\keep.png", "subdir/keep.png", "C:keep.png", "", "..")]
        for content in invalid:
            with self.subTest(manifest=content):
                (self.output / "provenance.json").write_text(content)
                with self.assertRaises(ValueError):
                    stage_assets(self.output, [], root=self.root)
                self.assertEqual(outside.read_bytes(), b"keep")

    def test_the_whole_game(self):
        generated = self.root / "generated"
        generated.mkdir()
        (generated / "LevelData.scala").write_text("// of an earlier version\n")
        run(Namespace(source_output=generated, asset_output=self.output), ROOT)
        self.assertEqual({path.name for path in generated.iterdir()}, {"GameData.scala"})
        names = staged_names(read_game(ROOT))
        self.assertEqual(set(self.manifest()), set(names))
        self.assertTrue({"level1-568h.png", "level6.png", "whaley-expressions.png", "A.mp3", "coin01.wav"} <= set(names))
        self.assertTrue(set(names).isdisjoint(assets.UNUSED_IMAGES))
        for name in names:
            if name.endswith(".png"):
                content = (self.output / name).read_bytes()
                self.assertFalse(any(kind in content[:4096] for kind in assets.COLOR_CHUNKS), name)

    def test_something_has_to_be_asked_for(self):
        with self.assertRaisesRegex(ValueError, "--source-output or --asset-output"):
            run(Namespace(source_output=None, asset_output=None), ROOT)


if __name__ == "__main__":
    unittest.main()
