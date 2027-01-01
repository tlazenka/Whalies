#!/usr/bin/env python3
"""The dots on WhaleyAda's launch screen: those of the desktop, as the desks draw them first.

Every other one is black, and they are as large as stipple() in Ada/lovelace/frontend/raylib/paint.c makes them on that screen. So nothing
changes behind the windows when they come. iOS shows a black launch screen if its pictures take more than 25 MB, which one for the whole screen
of a large phone or an iPad would. So Apps/WhaleyAdaLaunch/LaunchScreen.storyboard has the same picture nine times, three across and three down.
On a Mac, with its windows of every size, Apps/UIKit/host.m lays small ones side by side.

    python3 Apps/launch.py

It needs Pillow.
"""
import json
from pathlib import Path

from PIL import Image

TO = Path(__file__).resolve().parent / "Icons" / "WhaleyAda.xcassets" / "Launch.imageset"
PICTURES = [                                                 # for what, pixels to a point, pixels to a dot, and how many points wide and high
    ("iphone", 2, 2, 336),                                   # Three of these are 1008: the longest phone has 956.
    ("iphone", 3, 3, 336),
    ("ipad", 2, 3, 462),                                     # 1386, and the longest has 1376
    ("mac", 1, 1, 12),
    ("mac", 2, 3, 12),
]


def dots(size, dot):
    pair = Image.new("L", (2, 2), 255)
    pair.putpixel((1, 0), 0)
    pair.putpixel((0, 1), 0)
    few = pair.resize((2 * dot, 2 * dot), Image.Resampling.NEAREST)
    whole = Image.new("L", (size, size))
    for y in range(0, size, 2 * dot):
        for x in range(0, size, 2 * dot):
            whole.paste(few, (x, y))
    return whole


def main():
    TO.mkdir(parents=True, exist_ok=True)
    images = []
    for idiom, scale, dot, points in PICTURES:
        name = f"Launch-{idiom}@{scale}x.png"
        dots(points * scale, dot).save(TO / name, optimize=True)
        images.append({"filename": name, "idiom": idiom, "scale": f"{scale}x"})
    contents = {"images": images, "info": {"author": "xcode", "version": 1}}
    (TO / "Contents.json").write_text(json.dumps(contents, indent=2) + "\n")


if __name__ == "__main__":
    main()
