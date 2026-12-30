#!/usr/bin/env python3
"""Makes both pictures of the billboard beside the Jumbotron, Assets/billboard: a film poster with Ada Lovelace and Countee Cullen.

    python3 Whale-Clooney/Records/billboard.py            writes them
    python3 Whale-Clooney/Records/billboard.py --check    says whether they still are what it writes

poster.png is on the billboard. closer.png is the same with ten times as many dots across, for the way from there to the desks. The two
are put onto each other on that way, so everything in them is at the same place.

What is in them comes from the desks: Margaret Carpenter's painting of Ada Lovelace of 1836, of which this is a part, Carl Van Vechten's
photograph of Countee Cullen of 1941, and the font "Xerox Star" by Saphina. LICENSE-THIRD-PARTY says whose they are. The photograph is
always there as a whole, and without a colour. Both are a little lighter than they were, as they are seen from across a field. Whose they
are is written below them in closer.png. poster.png has no room for that, so it is below the ride while a bubble is held over it.

It needs Pillow.
"""
import io
import sys
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFont

TOP = Path(__file__).resolve().parents[2]
OUT = TOP / "Whale-Clooney/Assets/billboard"
ADA = Image.open(TOP / "Ada/lovelace/assets/art/ada-lovelace.png").convert("L")
COUNTEE = Image.open(TOP / "Cullen/countee-cullen.png").convert("L")
STAR = TOP / "Ada/lovelace/assets/fonts/xerox-star/xerox-star.otf"

WIDE, HIGH = 96, 72                                # dots of poster.png: four to three, as British film posters are
PICTURE = 41, 48                                   # either portrait, in the shape of his photograph
LEFT, APART, TOP_OF = 5, 45, 4                     # where hers is, how much further his is, and how far below the edge both are
GROUND, EDGE, BRIGHT, QUIET = 14, 96, 240, 165     # greys


def tones(picture, black, white, light):
    """Greys from black to white, with what is between them lighter than it was"""
    return picture.point([round(255 * max(0, min(1, (v - black) / (white - black))) ** light) for v in range(256)])


def portraits(size, light):
    """Her head and shoulders, and all of his photograph"""
    w, h = size
    part = 104, 56, 404, 56 + 300 * h // w
    return (tones(ADA.crop(part).resize(size, Image.LANCZOS), 10, 225, light),
            tones(COUNTEE.resize(size, Image.LANCZOS), 8, 235, light))


def words(on, text, x, y, dot, grey, space=3, less=0):
    """Text in the font of the desks, of which every dot is `dot` wide. Returns where it ends."""
    font = ImageFont.truetype(str(STAR), 12)
    for letter in text:
        if letter != " ":
            cell = Image.new("1", (16, 20))
            draw = ImageDraw.Draw(cell)
            draw.fontmode = "1"
            draw.text((1, 0), letter, font=font, fill=1)
            on.paste(grey, (x - dot, y), cell.resize((16 * dot, 20 * dot), Image.NEAREST))
        x += dot * ((space if letter == " " else round(font.getlength(letter))) - less)
    return x


def names(on, k):
    """ADA & COUNTEE, in the middle"""
    text = "ADA & COUNTEE"
    wide = words(Image.new("L", (1, 1)), text, 0, 0, 1, 0, space=5, less=1) - 1
    words(on, text, (WIDE - wide + 1) // 2 * k, (TOP_OF + PICTURE[1] + 4) * k, k, BRIGHT, space=5, less=1)


def poster():
    on = Image.new("L", (WIDE, HIGH), GROUND)
    draw = ImageDraw.Draw(on)
    for i, one in enumerate(portraits(PICTURE, 0.78)):
        x = LEFT + APART * i
        draw.rectangle((x - 1, TOP_OF - 1, x + PICTURE[0], TOP_OF + PICTURE[1]), fill=EDGE)
        on.paste(one, (x, TOP_OF))
    names(on, 1)
    return on


def closer(k=10):
    on = Image.new("L", (WIDE * k, HIGH * k), GROUND)
    draw = ImageDraw.Draw(on)
    w, h = PICTURE[0] * k, PICTURE[1] * k
    below = (("Margaret Carpenter, 1836", "Ada Lovelace teaches SQL"), ("Carl Van Vechten, 1941", "Counter and Countee"))
    for i, one in enumerate(portraits((w, h), 0.84)):
        x, y = (LEFT + APART * i) * k, TOP_OF * k
        draw.rectangle((x - 5, y - 5, x + w + 4, y + h + 4), fill=GROUND, outline=EDGE, width=2)
        on.paste(one, (x, y))
        words(on, below[i][0], x, y + h + 10, 2, QUIET, space=4)
        words(on, below[i][1], x, y + h + 152, 2, BRIGHT, space=4)
    names(on, k)
    # Fewer greys than there could be, which nobody sees, and it is much smaller
    return on.point([min(255, round(v / 5) * 5 - 1) if v > 2 else 0 for v in range(256)])


def main():
    good = True
    for name, picture in (("poster.png", poster()), ("closer.png", closer())):
        path = OUT / name
        if "--check" in sys.argv[1:]:
            same = path.exists() and ImageChops.difference(Image.open(path).convert("L"), picture).getbbox() is None
            print(f"{path.relative_to(TOP)}: {'as it is written here' if same else 'something else'}")
            good = good and same
        else:
            file = io.BytesIO()
            picture.save(file, "PNG", optimize=True)
            path.write_bytes(file.getvalue())
            print(f"{path.relative_to(TOP)}: {picture.width} x {picture.height}, {len(file.getvalue())} bytes")
    return 0 if good else 1


if __name__ == "__main__":
    sys.exit(main())
