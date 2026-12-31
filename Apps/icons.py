#!/usr/bin/env python3
"""The icons of the apps on raylib: Apps/Icons, with a catalog for each of them.

An iPhone and an iPad have theirs made by Xcode from AppIcon.png, which is 1024 by 1024 pixels, square and opaque. A Mac needs every size as
a file, with the corners already round. Whenever an AppIcon.png has changed, this makes those files again, for every catalog:

    python3 Apps/icons.py

    python3 Apps/icons.py --draw       draws the AppIcon.png that WhaleyAda has now before that

It needs Pillow.
"""
import json
import sys
from pathlib import Path

from PIL import Image, ImageDraw

ICONS = Path(__file__).resolve().parent / "Icons"
LARGE = 1024
MAC = [(16, 1), (16, 2), (32, 1), (32, 2), (128, 1), (128, 2), (256, 1), (256, 2), (512, 1), (512, 2)]     # points, and pixels to each
MAC_WIDE, MAC_ROUND = 824, 185.4                             # Apple's template for a Mac: so wide on the 1024 pixels, and with such corners

# Two sheets as they are on the desks, out of line, with the first letters of Countee and Ada: 32 by 32 dots. The blue is that of Countee's desktop.
BLUE, WHITE, BLACK = (0x4A, 0x78, 0xC8), (255, 255, 255), (0, 0, 0)
C = (".######.", "########", "##....##", "##......", "##......", "##......", "##......", "##....##", "########", ".######.")
A = ("...##...", "..####..", ".##..##.", "##....##", "##....##", "########", "########", "##....##", "##....##", "##....##")


def sheet(dots, x, y, wide, high, corner, letter, at):
    """With its corner turned down, and a letter on it"""
    fold = wide - 1 - corner
    for j in range(high):
        for i in range(wide):
            beyond = i - fold - j
            if beyond > 0:
                continue
            line = i in (0, wide - 1) or j in (0, high - 1) or beyond == 0 or (j == corner and i >= fold) or (i == fold and j <= corner)
            dots[x + i, y + j] = BLACK if line else WHITE
    for j, row in enumerate(letter):
        for i, dot in enumerate(row):
            if dot == "#":
                dots[x + at[0] + i, y + at[1] + j] = BLACK


def draw():
    icon = Image.new("RGB", (32, 32), BLUE)
    dots = icon.load()
    sheet(dots, 3, 4, 15, 19, 4, C, (2, 6))
    sheet(dots, 14, 9, 15, 19, 4, A, (3, 6))
    return icon.resize((LARGE, LARGE), Image.Resampling.NEAREST)


def for_a_mac(large):
    """Smaller, in the middle, and round at the corners. The mask is drawn four times as large, for smooth edges."""
    mask = Image.new("L", (MAC_WIDE * 4, MAC_WIDE * 4))
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, MAC_WIDE * 4 - 1, MAC_WIDE * 4 - 1), MAC_ROUND * 4, fill=255)
    icon = large.resize((MAC_WIDE, MAC_WIDE), Image.Resampling.LANCZOS)
    icon.putalpha(mask.resize(icon.size, Image.Resampling.BOX))
    whole = Image.new("RGBA", large.size)
    whole.paste(icon, ((LARGE - MAC_WIDE) // 2,) * 2)
    return whole


def write(path, document):
    path.write_text(json.dumps(document, indent=2) + "\n")


def fill(catalog):
    large = Image.open(catalog / "AppIcon.png")
    if large.size != (LARGE, LARGE) or large.mode != "RGB":
        sys.exit(f"{catalog / 'AppIcon.png'} has to be {LARGE} by {LARGE} pixels in RGB, and is {large.size[0]} by {large.size[1]} in {large.mode}.")
    images = [{"filename": "AppIcon.png", "idiom": "universal", "platform": "ios", "size": f"{LARGE}x{LARGE}"}]
    mac = for_a_mac(large)
    for points, scale in MAC:
        name = f"AppIcon-mac-{points * scale}.png"
        mac.resize((points * scale,) * 2, Image.Resampling.BOX).save(catalog / name, optimize=True)
        images.append({"filename": name, "idiom": "mac", "scale": f"{scale}x", "size": f"{points}x{points}"})
    about = {"author": "xcode", "version": 1}
    write(catalog / "Contents.json", {"images": images, "info": about})
    write(catalog.parent / "Contents.json", {"info": about})


def main(arguments):
    if arguments not in ([], ["--draw"]):
        sys.exit(__doc__)
    if arguments:
        draw().save(ICONS / "WhaleyAda.xcassets/AppIcon.appiconset/AppIcon.png", optimize=True)
    for catalog in sorted(ICONS.glob("*.xcassets/AppIcon.appiconset")):
        fill(catalog)


if __name__ == "__main__":
    main(sys.argv[1:])
