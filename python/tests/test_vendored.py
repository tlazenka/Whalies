"""The libraries in Vendor are all there, and what was changed in them is known. `make hub-check` holds the rest of that folder to its records."""
import hashlib
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[2]
RAYLIB = ROOT / "Vendor/raylib"
S2D = ROOT / "Vendor/S2D"
TOMLC17 = ROOT / "Vendor/tomlc17"
FOSSIL = ROOT / "Vendor/fossil"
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


def present(folder: Path) -> set[str]:
    return {path.relative_to(folder).as_posix() for path in folder.rglob("*") if path.is_file() and path.name != ".DS_Store"} - {RECORD}


def words(path: Path) -> str:
    return " ".join(path.read_text(encoding="utf-8").split())


class VendoredTests(unittest.TestCase):
    def test_raylib_is_complete_and_unchanged(self):
        self.assertEqual(changed(RAYLIB), set())
        self.assertEqual(present(RAYLIB), set(recorded(RAYLIB)))

    def test_s2d_is_complete_and_changed_only_where_it_is_said(self):
        self.assertEqual(changed(S2D), CHANGED)

    def test_stb_is_unchanged(self):
        for name, blob in STB.items():
            content = (NATIVE / "stb" / name).read_bytes()
            self.assertEqual(hashlib.sha1(b"blob %d\0" % len(content) + content).hexdigest(), blob, name)

    def test_fossil_is_as_its_own_check_in_has_it(self):
        """A check-in of Fossil is a list of its files, with a hash of each, and is called by the hash of that list. The last line is only there
        in the file, as it says itself. What isn't needed to build Fossil is not here."""
        self.assertEqual(changed(FOSSIL), set())
        self.assertEqual(present(FOSSIL), set(recorded(FOSSIL)))
        manifest = (FOSSIL / "manifest").read_bytes()
        cards = manifest[:manifest.index(b"# Remove this line")]
        name = hashlib.sha3_256(cards).hexdigest()
        self.assertEqual((FOSSIL / "manifest.uuid").read_text().strip(), name)
        with open(ROOT / "hub.toml", encoding="utf-8") as hub:
            self.assertIn(f'commit  = "{name}"', hub.read())
        files = {}
        for card in cards.decode("utf-8").splitlines():
            if card.startswith("F "):
                file, digest = card.split(" ")[1:3]
                files[file.replace("\\s", " ")] = digest
        for file in present(FOSSIL) - {"manifest", "manifest.uuid"}:
            content = (FOSSIL / file).read_bytes()
            digest = hashlib.sha1(content) if len(files[file]) == 40 else hashlib.sha3_256(content)
            self.assertEqual(digest.hexdigest(), files[file], file)

    def test_the_scala_ports_c_code_has_its_headers_beside_it(self):
        for source in [*(ROOT / "Scala").glob("**/src/main/resources/scala-native/*.c"), *NATIVE.glob("*.c")]:
            for header in re.findall(r'^\s*#\s*include\s+"([^"]+)"', source.read_text(encoding="utf-8"), re.M):
                self.assertTrue((source.parent / header).is_file(), f"{source.name} includes {header}")

    def test_their_licences_are_listed(self):
        listed = words(ROOT / "LICENSE-THIRD-PARTY")
        for licence in (RAYLIB / "LICENSE", RAYLIB / "src/external/glfw/LICENSE.md", S2D / "LICENSE", NATIVE / "stb/LICENSE", TOMLC17 / "LICENSE",
                        FOSSIL / "COPYRIGHT-BSD2.txt"):
            for paragraph in re.split(r"\n\s*\n", licence.read_text(encoding="utf-8")):
                self.assertTrue(" ".join(paragraph.split()) in listed, f"{licence} is not listed: {paragraph[:60]}")
        for library in (RAYLIB / "src/external").iterdir():
            if library.name != ".DS_Store":
                self.assertTrue(library.name in listed, f"{library.name} is not listed")
        for library in ("extsrc/linenoise.c", "extsrc/cson_amalgamation.c", "extsrc/pikchr.c", "extsrc/sqlite3.c", "src/sha1hard.c", "src/md5.c"):
            self.assertTrue((FOSSIL / library).is_file() and library in listed, f"{library} is not listed")


if __name__ == "__main__":
    unittest.main()
