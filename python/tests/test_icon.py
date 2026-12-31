"""The icons of the apps: every size that a catalog names is there, and the App Store's have no transparency."""
import json
from pathlib import Path
import struct
import unittest

ROOT = Path(__file__).resolve().parents[2]
OF_2010 = ROOT / "Objective-C/Whaley2010/AppIcons.xcassets/AppIcon.appiconset"
ON_RAYLIB = sorted((ROOT / "Apps/Icons").glob("*.xcassets/AppIcon.appiconset"))


def entries(catalog):
    """What it names: for which device, the file, and the pixels that this has to have"""
    for entry in json.loads((catalog / "Contents.json").read_text())["images"]:
        width, height = map(float, entry["size"].split("x"))
        scale = int(entry.get("scale", "1x").rstrip("x"))
        yield entry["idiom"], entry["filename"], (int(width * scale), int(height * scale))


class IconTests(unittest.TestCase):
    def test_every_app_on_raylib_has_one(self):
        self.assertEqual([c.parent.name for c in ON_RAYLIB], ["WhaleyAda.xcassets", "WhaleyClooney.xcassets", "WhaleyRaylib.xcassets"])
        project = (ROOT / "Whaley.xcodeproj/project.xcproj").read_text()
        for catalog in ON_RAYLIB:
            app = catalog.parent.stem
            self.assertIn(f'"path": "{app}.xcassets", "target-membership": [ "{app}/resources" ]', project)

    def test_the_files_are_as_large_as_the_catalog_says(self):
        for catalog in [OF_2010, *ON_RAYLIB]:
            for _, name, size in entries(catalog):
                with self.subTest(icon=f"{catalog.parent.name}/{name}"):
                    data = (catalog / name).read_bytes()
                    self.assertEqual(data[:8], b"\x89PNG\r\n\x1a\n")
                    self.assertEqual(data[12:16], b"IHDR")
                    self.assertEqual(struct.unpack(">II", data[16:24]), size)

    def test_no_size_is_missing(self):
        self.assertEqual({size[0] for _, _, size in entries(OF_2010)}, {76, 120, 152, 167, 180, 1024})
        for catalog in ON_RAYLIB:
            with self.subTest(catalog=catalog.parent.name):
                # Xcode makes those for a phone of the large one. Those for a Mac have to be there.
                self.assertEqual([size[0] for idiom, _, size in entries(catalog) if idiom == "universal"], [1024])
                self.assertEqual({size[0] for idiom, _, size in entries(catalog) if idiom == "mac"}, {16, 32, 64, 128, 256, 512, 1024})

    def test_those_of_a_mac_have_round_corners(self):
        for path in [icon for catalog in ON_RAYLIB for icon in catalog.glob("AppIcon-mac-*.png")]:
            with self.subTest(icon=path.relative_to(ROOT)):
                self.assertEqual(path.read_bytes()[24:26], bytes([8, 6]))

    def test_those_of_a_phone_are_rgb_without_transparency(self):
        for path in [*OF_2010.glob("*.png"), *(catalog / "AppIcon.png" for catalog in ON_RAYLIB)]:
            with self.subTest(icon=path.relative_to(ROOT)):
                data = path.read_bytes()
                self.assertEqual(data[24:26], bytes([8, 2]))
                offset = 8
                while offset < len(data):
                    length = struct.unpack(">I", data[offset:offset + 4])[0]
                    self.assertNotEqual(data[offset + 4:offset + 8], b"tRNS")
                    offset += length + 12
