"""Prepare the Scala port's art and data from Assets.

The files are read by the C core's own reader (C/tools/bake_assets.py), so the two ports have the same levels, frames
and letters. Nothing generated is committed.
"""
from argparse import Namespace
import hashlib
import importlib.util
import json
from pathlib import Path
import re

# The look of 2026, over the images the core names (C/presentation/whaley_look.c has the same list).
LOOK_IMAGES = (
    "whaleland-tileset.png", "whaleland-tileset2.png", "whaleland-tileset3.png",
    "whaleland-flame01.png", "whaleland-flame02.png", "whaleland-spout.png",
    "whaley-expressions.png", "whaley-win-expressions.png",
)
SOUNDS = (
    "A.mp3", "B.mp3", "bg01.mp3", "knock.mp3", "bounce01.wav",
    "coin01.wav", "flame01.wav", "goal01.wav", "jump01.wav", "pause01.wav",
)
# On the core's list, but nothing draws them.
UNUSED_IMAGES = ("meta_tileset.png", "credits.png")
# How a PNG file asks for its colours to be changed for the display.
COLOR_CHUNKS = (b"iCCP", b"cHRM", b"gAMA", b"sRGB")

IMAGE_NAMES = {
    "BUBBLE_INF": "InfiniteBubble", "COIN": "CoinSheet", "PLAYER": "PlayerSheet", "PLAYER_WIN": "PlayerWinSheet",
    "SPOUT": "SpoutSheet", "GAME_FONT": "GameFontSheet", "TITLE_FONT": "TitleFontSheet",
    "TITLE_FONT2": "TitleFont2Sheet", "SCANLINES_568H": "TallScanlines",
}


def read_game(root: Path) -> dict:
    path = root / "C" / "tools" / "bake_assets.py"
    spec = importlib.util.spec_from_file_location("bake_assets", path)
    baker = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(baker)
    return baker.read_game(str(root / "Assets"))


def camel(name: str) -> str:
    return "".join(part[:1].upper() + part[1:].lower() for part in re.split(r"[^A-Za-z0-9]+", name))


def image_name(ident: str) -> str:
    painting = re.fullmatch(r"LEVEL(\d)(_568H)?", ident)
    if painting:
        return ("TallPainting" if painting.group(2) else "Painting") + painting.group(1)
    return IMAGE_NAMES.get(ident, camel(ident))


def decimal(value) -> str:
    return repr(float(value))


def digits(cells) -> str:
    if any(not 0 <= cell <= 9 for cell in cells):
        raise ValueError("A tile id has more than one digit; Tables.digits reads one a tile")
    return "".join(map(str, cells))


def wrapped(text: str, indent: str) -> str:
    """A Scala string over several lines, so that the generated file can be read."""
    width = 110 - len(indent)
    pieces = [text[i:i + width] for i in range(0, len(text), width)] or [""]
    return (' +\n' + indent).join('"' + piece + '"' for piece in pieces)


def make_game_source(game: dict) -> str:
    """GameData.scala: every table the game goes by."""
    images = [image_name(t["ident"]) for t in game["textures"]]
    by_ident = {t["ident"]: name for t, name in zip(game["textures"], images)}
    first = {tall: images.index(("TallPainting" if tall else "Painting") + "1") for tall in (False, True)}
    out = ["""// Generated from Assets by python/whaley_tools/assets.py. Edit the files there.
package whaley.core

import whaley.cocos.*

/** The game's images, frames, fonts and maps. */
object GameData:
"""]
    w = out.append
    for index, (texture, name) in enumerate(zip(game["textures"], images)):
        w(f'  val {name}: Texture = Texture({index}, "{texture["file"]}", {texture["width"]}, {texture["height"]})\n')
    w("  /** By Texture.index. */\n  val textures: Vector[Texture] = Vector(\n    " + ",\n    ".join(images) + ")\n\n")
    w(f"""  /** The picture behind a level: 320 by 568 points for the tall screen, by 480 for the other and for the menu. */
  def painting(level: Int, isTall: Boolean): Texture = textures((if isTall then {first[True]} else {first[False]}) + level - 1)
  def scanlines(isTall: Boolean): Texture = if isTall then TallScanlines else Scanlines

""")
    for frame in game["frames"]:
        numbers = ", ".join(decimal(frame[k]) for k in ("x", "y", "w", "h", "ox", "oy"))
        w(f'  val {camel(frame["name"][:-4])}: SpriteFrame = '
          f'SpriteFrame("{frame["name"]}", {by_ident[frame["tex"]]}, {numbers}, {frame["ow"]}, {frame["oh"]})\n')
    w("\n")
    for font in game["fonts"]:
        name = {"GAME": "GameFont", "TITLE": "TitleFont", "TITLE2": "TitleFont2"}[font["ident"]]
        text = " ".join(str(value) for glyph in font["glyphs"] for value in glyph)
        w(f'  val {name}: BitmapFont = BitmapFont({by_ident[font["tex"]]}, {font["height"]}, readGlyphs(\n'
          f'    {wrapped(text, "    ")}))\n')
    w("""
  private def readGlyphs(text: String): Vector[Glyph] =
    Tables.numbers(text).grouped(8).map(n => Glyph(n(0), n(1), n(2), n(3), n(4), n(5), n(6), n(7))).toVector

  private val levels: Vector[LevelMap] = Vector(
    """ + ", ".join(f"level{index}" for index in range(len(game["levels"]))) + """)

  /** Levels are numbered from 1. The sideways ones, 2 and 5, are two tiles higher on the tall screen. */
  def level(number: Int, isTall: Boolean): LevelMap = levels((if isTall then 6 else 0) + number - 1)
""")
    kinds = {"BUBBLE": 1, "COIN": 2}
    for index, level in enumerate(game["levels"]):
        objects = " ".join(f"{x} {y} {kinds[kind]}" for x, y, kind in level["objects"] if kind in kinds)
        flames = " ".join(f"{x} {y} {phase}" for x, y, phase in level["flames"])
        w(f"""
  private def level{index}: LevelMap = LevelMap(
    TileLayer({index}, {level["width"]}, {level["height"]}, {level["tile_width"]}, {level["tile_height"]}, Tables.digits(
      {wrapped(digits(level["background"]), "      ")}),
      {by_ident[level["tex"]]}, {level["first"]}, {level["spacing"]}, {level["margin"]}),
    Tables.digits(
      {wrapped(digits(level["meta"]), "      ")}),
    {level["wall"]}, {level["ground"]},
    Tables.numbers(
      {wrapped(objects, "      ")}),
    Tables.numbers(
      {wrapped(flames, "      ")}),
    {level["player"][0]}, {level["player"][1]}, {level["goal"][0]}, {level["goal"][1]})
""")
    return "".join(out)


def write_changed(path: Path, content: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists() or path.read_text(encoding="utf-8") != content:
        path.write_text(content, encoding="utf-8")


def staged_names(game: dict) -> list:
    images = [t["file"] for t in game["textures"] if t["file"] not in UNUSED_IMAGES]
    return sorted({*images, *LOOK_IMAGES, *SOUNDS})


def without_color_profile(content: bytes) -> bytes:
    """Browsers paint a PNG by its colour profile. The game of 2010 and the C and native ports take the numbers as they
    are, and three of the paintings would come out lighter in the browser."""
    if not content.startswith(b"\x89PNG\r\n\x1a\n"):
        return content
    pieces, place = [content[:8]], 8
    while place < len(content):
        end = place + int.from_bytes(content[place:place + 4], "big") + 12
        if content[place + 4:place + 8] not in COLOR_CHUNKS:
            pieces.append(content[place:end])
        place = end
    return b"".join(pieces)


def stage_assets(output: Path, names, *, root: Path) -> None:
    """Copy the images and sounds, and record where each came from (provenance.json)."""
    source_directory = root / "Assets"
    output.mkdir(parents=True, exist_ok=True)
    provenance = output / "provenance.json"
    previous = json.loads(provenance.read_text(encoding="utf-8")) if provenance.is_file() else {}
    if not isinstance(previous, dict) or any(
            not name or name in (".", "..") or Path(name).name != name or "\\" in name or ":" in name
            for name in previous):
        raise ValueError(f"Invalid staged asset manifest: {provenance}")
    manifest = {}
    for name in names:
        source = source_directory / name
        content = without_color_profile(source.read_bytes())
        if not content:
            raise ValueError(f"Empty asset: {source}")
        target = output / name
        if not target.is_file() or target.read_bytes() != content:
            target.write_bytes(content)
        manifest[name] = {"source": source.relative_to(root).as_posix(), "sha256": hashlib.sha256(content).hexdigest()}
    # Files that were staged once and are not any more go; other files in there are not ours to delete.
    for name in previous.keys() - manifest.keys():
        retired = output / name
        if retired.is_file():
            retired.unlink()
    write_changed(provenance, json.dumps(manifest, indent=2) + "\n")


def run(args: Namespace, root: Path) -> None:
    if not (args.source_output or args.asset_output):
        raise ValueError("Specify --source-output or --asset-output")
    game = read_game(root)
    if args.source_output:
        write_changed(args.source_output / "GameData.scala", make_game_source(game))
        for retired in ("LevelData", "SpriteData", "PresentationData", "GalleryData"):
            (args.source_output / f"{retired}.scala").unlink(missing_ok=True)
    if args.asset_output:
        stage_assets(args.asset_output, staged_names(game), root=root)
