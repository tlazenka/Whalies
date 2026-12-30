"""The libraries in Vendor are all there, and what was changed in them is known. `make hub-check` holds the rest of that folder to its records."""
import hashlib
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[2]
RAYLIB = ROOT / "Vendor/raylib"
S2D = ROOT / "Vendor/S2D"
TOMLC17 = ROOT / "Vendor/tomlc17"
NATIVE = S2D / "src/main/resources/scala-native"
RECORD = "UPSTREAM.sha256"

# What differs from S2D 0.4.0, as in hub.toml.
CHANGED = {
    "Readme.md",
    "src/main/resources/scala-native/stb_impl.c",
    "src/main/scala/s2d/core/Drawing.scala",
    "src/main/scala/s2d/core/Input.scala",
    "src/main/scala/s2d/core/Window.scala",
    "src/main/scala/s2d/textures/TextureRenderer.scala",
    "src/main/scala/s2d/textures/Textures.scala",
}
# What Git calls these files in https://github.com/nothings/stb at 2c980bb59875b0d32144a71867fbdebb2f77cd20.
STB = {
    "stb_image.h": "9eedabedc45b3e6fd88fae6f14a160b4d53272ec",
    "stb_truetype.h": "90a5c2e2b3fe563c98585294ca7a949876aec94c",
    "LICENSE": "a77ae91f3ec0abb0028c9d9bd8d34d880b454d38",
}


def recorded(folder: Path) -> dict[str, str]:
    """What the files of a vendored library were when they came in: their names, and the SHA-256 of each."""
    lines = (folder / RECORD).read_text(encoding="utf-8").splitlines()
    return {name: digest for digest, name in (line.split("  ", 1) for line in lines)}


def changed(folder: Path) -> set[str]:
    return {name for name, digest in recorded(folder).items()
            if hashlib.sha256((folder / name).read_bytes()).hexdigest() != digest}


def words(path: Path) -> str:
    return " ".join(path.read_text(encoding="utf-8").split())


class VendoredTests(unittest.TestCase):
    def test_raylib_is_complete_and_unchanged(self):
        self.assertEqual(changed(RAYLIB), set())
        present = {path.relative_to(RAYLIB).as_posix() for path in RAYLIB.rglob("*")
                   if path.is_file() and path.name != ".DS_Store"}
        self.assertEqual(present - {RECORD}, set(recorded(RAYLIB)))

    def test_s2d_is_complete_and_changed_only_where_it_is_said(self):
        self.assertEqual(changed(S2D), CHANGED)

    def test_stb_is_unchanged(self):
        for name, blob in STB.items():
            content = (NATIVE / "stb" / name).read_bytes()
            self.assertEqual(hashlib.sha1(b"blob %d\0" % len(content) + content).hexdigest(), blob, name)

    def test_the_scala_ports_c_code_has_its_headers_beside_it(self):
        for source in [*(ROOT / "Scala").glob("**/src/main/resources/scala-native/*.c"), *NATIVE.glob("*.c")]:
            for header in re.findall(r'^\s*#\s*include\s+"([^"]+)"', source.read_text(encoding="utf-8"), re.M):
                self.assertTrue((source.parent / header).is_file(), f"{source.name} includes {header}")

    def test_their_licences_are_listed(self):
        listed = words(ROOT / "LICENSE-THIRD-PARTY")
        for licence in (RAYLIB / "LICENSE", RAYLIB / "src/external/glfw/LICENSE.md", S2D / "LICENSE", NATIVE / "stb/LICENSE", TOMLC17 / "LICENSE"):
            for paragraph in re.split(r"\n\s*\n", licence.read_text(encoding="utf-8")):
                self.assertTrue(" ".join(paragraph.split()) in listed, f"{licence} is not listed: {paragraph[:60]}")
        for library in (RAYLIB / "src/external").iterdir():
            if library.name != ".DS_Store":
                self.assertTrue(library.name in listed, f"{library.name} is not listed")


if __name__ == "__main__":
    unittest.main()
