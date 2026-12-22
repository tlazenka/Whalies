"""Revision 3, milestone 5 (chapters 30 and 32): mock-ups of the board's overlays and the ride's bubbles, drawn from the
app's own layout numbers (RideRig.BoardLayout, ringStyle, finalUseRing) for review. The app draws these with SwiftUI in
the system's rounded face; this sheet substitutes Montserrat (wider than the system face, so a fit here is conservative)
and approximates SwiftUI's antialiasing by drawing at four times the size.

    python3 -I Apps/Stadium/Records/Field/preview/display_study.py [--out DIR]
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FONT = "/usr/share/fonts/truetype/google-fonts/ofl/montserrat/Montserrat[wght].ttf"
SS = 4

# RideRig.BoardLayout
FACE = (480, 270)
MARGIN, BADGE_REACH, GAP = 8, 112, 6
DEVICE = (32, 22.5)
BADGE_SPACING, BADGE_FONT, BADGE_PAD = 5, 15, (8, 3)
CAPTION_FONT, CAPTION_PAD, CAPTION_MIN, CAPTION_TOP = 22, (10, 4), 0.5, 6
CALLS = ["UNOCCUPIED BASE", "ILLEGAL PITCH", "NO BALL ON THE RUBBER", "DROPPED BALL"]   # ThrowOutcome.headline, balks
BADGES = {"field": ("LAN", (0.965, 0.937, 0.843), (0.086, 0.243, 0.314), True),
          "shapes": ("SQ", (0.98, 0.44, 0.36), (0.96, 0.96, 0.98), False)}

# Overlays.swift
FILM = [(1, 0.18, 0.33), (1, 0.58, 0), (1, 0.84, 0.04), (0.2, 0.78, 0.35), (0.2, 0.68, 0.9), (0, 0.48, 1), (0.69, 0.32, 0.87),
        (1, 0.18, 0.33)]      # SwiftUI's pink, orange, yellow, green, cyan, blue, purple, pink
PURPLE, RED = (0.72, 0.48, 1.0), (1.0, 0.32, 0.36)
FINAL_RING, FINAL_BREAK = 0.62, (-45.0, 34.0)


def font(size, weight):
    f = ImageFont.truetype(FONT, size)
    f.set_variation_by_axes([weight])
    return f


def rgb(c, a=1.0):
    return tuple(int(round(255 * v)) for v in c) + (int(round(255 * a)),)


def ring_style(aim, locked, glow, reduced):
    """RideRig.ringStyle."""
    if locked:
        return 6.0, 1.0, 0.0
    if reduced:
        return 2 + 4 * (0.4 + 0.6 * min(1, max(0, aim))), 1.0, 0.0
    return 2 + 4 * glow * (0.4 + 0.6 * aim), 0.35 + 0.65 * glow, 2.0


def over(base, layer):
    return Image.alpha_composite(base, layer)


def conic(size, centre, turn_deg):
    """SwiftUI's conic gradient: angle 0 to the right, turning clockwise on screen, the colours spread evenly."""
    yy, xx = np.mgrid[0:size[1], 0:size[0]].astype(np.float32)
    a = (np.degrees(np.arctan2(yy - centre[1], xx - centre[0])) - turn_deg) % 360 / 360 * (len(FILM) - 1)
    k = np.floor(a).astype(int)
    t = (a - k)[..., None]
    cols = np.array(FILM, np.float32)
    out = cols[k] * (1 - t) + cols[np.minimum(k + 1, len(FILM) - 1)] * t
    return (out * 255).astype(np.uint8)


def bubble(bg, radius, final, state, glow=0.62, tick=40):
    """One bubble as BubblesOverlay draws it; state is ('frozen',), ('aim', a, reduced) or ('locked',)."""
    side = int(radius * 2 + 36)
    W = side * SS
    c = (W / 2, W / 2)
    r = radius * SS
    img = Image.new("RGBA", (W, W), rgb(bg))
    tint = RED if final else PURPLE
    layer = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    d.ellipse([c[0] - r, c[1] - r, c[0] + r, c[1] + r], fill=rgb(tint, 0.18))
    img = over(img, layer)
    if state[0] in ("aim", "locked"):
        aim = 1.0 if state[0] == "locked" else state[1]
        width, level, turn = ring_style(aim, state[0] == "locked", glow, state[0] == "aim" and state[2])
        w = width * SS
        mask = Image.new("L", (W, W), 0)
        md = ImageDraw.Draw(mask)
        md.ellipse([c[0] - r, c[1] - r, c[0] + r, c[1] + r], fill=255)
        md.ellipse([c[0] - r + w, c[1] - r + w, c[0] + r - w, c[1] + r - w], fill=0)
        film = Image.fromarray(conic((W, W), c, tick * turn), "RGB").convert("RGBA")
        img = Image.composite(film, img, mask)
        layer = Image.new("RGBA", (W, W), (0, 0, 0, 0))
        ImageDraw.Draw(layer).ellipse([c[0] - r, c[1] - r, c[0] + r, c[1] + r], fill=rgb((1, 1, 1), 0.06 + 0.12 * level * aim))
        img = over(img, layer)
        if state[0] == "locked":
            layer = Image.new("RGBA", (W, W), (0, 0, 0, 0))
            d = ImageDraw.Draw(layer)
            for a, b in (((c[0] - 0.35 * r, c[1]), (c[0] + 0.35 * r, c[1])), ((c[0], c[1] - 0.35 * r), (c[0], c[1] + 0.35 * r))):
                d.line([a, b], fill=rgb((1, 1, 1), 0.9), width=int(1.5 * SS))
            img = over(img, layer)
    else:
        layer = Image.new("RGBA", (W, W), (0, 0, 0, 0))
        ImageDraw.Draw(layer).ellipse([c[0] - r, c[1] - r, c[0] + r, c[1] + r], outline=rgb(tint, 0.95), width=2 * SS)
        img = over(img, layer)
    layer = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    ImageDraw.Draw(layer).ellipse([c[0] - 0.55 * r, c[1] - 0.62 * r, c[0] - 0.13 * r, c[1] - 0.34 * r], fill=rgb((1, 1, 1), 0.55))
    img = over(img, layer)
    if final:
        start, sweep = FINAL_BREAK[0] + FINAL_BREAK[1] / 2, 360 - FINAL_BREAK[1]
        pts = [(c[0] + FINAL_RING * r * math.cos(math.radians(start + sweep * k / 96)),
                c[1] + FINAL_RING * r * math.sin(math.radians(start + sweep * k / 96))) for k in range(97)]
        line = min(3, max(1.5, radius * 0.045))
        for colour, alpha, wpx in (((0, 0, 0), 0.45, line + 1.5), ((1, 1, 1), 0.9, line)):
            layer = Image.new("RGBA", (W, W), (0, 0, 0, 0))
            d = ImageDraw.Draw(layer)
            d.line(pts, fill=rgb(colour, alpha), width=int(round(wpx * SS)), joint="curve")
            for p in (pts[0], pts[-1]):
                q = wpx * SS / 2
                d.ellipse([p[0] - q, p[1] - q, p[0] + q, p[1] + q], fill=rgb(colour, alpha))
            img = over(img, layer)
    return img.resize((side, side), Image.LANCZOS).convert("RGB")


def home_mark(d, x, y, w, h, primary, secondary):
    """HomeMarkShape: back, tab and stripe in the device's box."""
    s = min(w / 1.08, h / 0.76)

    def pt(u, v):
        return (x + (u + 0.58) * s, y + (0.31 - v) * s)
    d.polygon([pt(-0.5, -0.31), pt(0.5, -0.31), pt(0.42, -0.45), pt(-0.58, -0.45)], fill=rgb(primary))
    d.polygon([pt(-0.5, -0.31), pt(0.5, -0.31), pt(0.5, 0.12), pt(0.31, 0.31), pt(-0.5, 0.31)], fill=rgb(secondary))
    d.polygon([pt(-0.5, -0.06), pt(0.5, -0.06), pt(0.5, 0.07), pt(-0.5, 0.07)], fill=rgb(primary))


def face(package, caption=None, result=False):
    """One 480 by 270 board face: plain coverage ground, the badge where RideRig.overlays shows it, the caption in the
    room beside it, or the result strip alone."""
    short, primary, secondary, folded = BADGES[package]
    W, H = FACE[0] * SS, FACE[1] * SS
    img = Image.new("RGBA", (W, H), rgb((0.62, 0.47, 0.33)))
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, W, int(H * 0.38)], fill=rgb((0.24, 0.52, 0.24)))
    d.ellipse([W / 2 - 18 * SS, H / 2 - 52 * SS, W / 2 + 18 * SS, H / 2 + 62 * SS], fill=rgb((0.92, 0.92, 0.9)))   # a subject mid-picture
    d.ellipse([W / 2 - 13 * SS, H / 2 - 82 * SS, W / 2 + 13 * SS, H / 2 - 56 * SS], fill=rgb((0.85, 0.7, 0.58)))
    notes = {}
    if result:
        h = 57 * SS
        d.rectangle([0, H - h, W, H], fill=rgb((0.86, 0.2, 0.18), 0.85))
        d.ellipse([W / 2 - 0.4 * h, H - h + 0.1 * h, W / 2 + 0.4 * h, H - 0.1 * h], fill=rgb((1, 1, 1)))
        k = 0.17 * h
        for a, b in (((W / 2 - k, H - h / 2 - k), (W / 2 + k, H - h / 2 + k)), ((W / 2 - k, H - h / 2 + k), (W / 2 + k, H - h / 2 - k))):
            d.line([a, b], fill=rgb((0.86, 0.2, 0.18)), width=int(0.09 * h))
    else:
        x = MARGIN
        if folded:
            home_mark(d, x * SS, MARGIN * SS, DEVICE[0] * SS, DEVICE[1] * SS, primary, secondary)
            x += DEVICE[0] + BADGE_SPACING
        f = font(BADGE_FONT * SS, 800)
        tw = f.getlength(short) / SS
        bh = BADGE_FONT * 1.2 + 2 * BADGE_PAD[1]
        y0 = MARGIN + (DEVICE[1] - bh) / 2 if folded else MARGIN
        box = [x * SS, y0 * SS, (x + tw + 2 * BADGE_PAD[0]) * SS, (y0 + bh) * SS]
        d.rounded_rectangle(box, radius=bh * SS / 2, fill=rgb(primary), outline=rgb(secondary), width=2 * SS)
        d.text(((x + BADGE_PAD[0]) * SS, (y0 + bh / 2) * SS), short, font=f, fill=rgb(secondary), anchor="lm")
        notes["badge"] = x + tw + 2 * BADGE_PAD[0]
        if caption:
            room = FACE[0] - 2 * (BADGE_REACH + GAP) - 2 * CAPTION_PAD[0]
            full = font(CAPTION_FONT, 900).getlength(caption)
            scale = min(1, room / full)
            notes["scale"], notes["full"] = scale, full
            size = CAPTION_FONT * scale
            f = font(int(round(size * SS)), 900)
            tw = f.getlength(caption) / SS
            ch = size * 1.2 + 2 * CAPTION_PAD[1]
            x0 = FACE[0] / 2 - tw / 2 - CAPTION_PAD[0]
            d2 = ImageDraw.Draw(img)
            layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
            ImageDraw.Draw(layer).rounded_rectangle([x0 * SS, CAPTION_TOP * SS, (FACE[0] - x0) * SS, (CAPTION_TOP + ch) * SS],
                                                     radius=ch * SS / 2, fill=(0, 0, 0, int(0.7 * 255)))
            img = over(img, layer)
            ImageDraw.Draw(img).text((FACE[0] / 2 * SS, (CAPTION_TOP + ch / 2) * SS), caption, font=f, fill=rgb((1, 1, 0)), anchor="mm")
            notes["caption"] = (x0, FACE[0] - x0)
    return img.resize(FACE, Image.LANCZOS).convert("RGB"), notes


def label(img, title, sub=""):
    f, g = font(15, 700), font(12, 500)
    w = img.width
    head = Image.new("RGB", (w, 44), (24, 24, 24))
    d = ImageDraw.Draw(head)
    d.text((8, 5), title, font=f, fill=(255, 255, 255))
    d.text((8, 25), sub, font=g, fill=(200, 200, 200))
    out = Image.new("RGB", (w, img.height + 44), (24, 24, 24))
    out.paste(head, (0, 0))
    out.paste(img, (0, 44))
    return out


def row(images, gap=10, bg=(245, 245, 245)):
    h = max(i.height for i in images)
    w = sum(i.width for i in images) + gap * (len(images) - 1)
    out = Image.new("RGB", (w, h), bg)
    x = 0
    for i in images:
        out.paste(i, (x, 0))
        x += i.width + gap
    return out


def column(images, gap=14, bg=(245, 245, 245)):
    w = max(i.width for i in images)
    h = sum(i.height for i in images) + gap * (len(images) - 1)
    out = Image.new("RGB", (w, h), bg)
    y = 0
    for i in images:
        out.paste(i, (0, y))
        y += i.height + gap
    return out


def sheet(out_dir):
    lines = []
    longest = max(CALLS, key=lambda s: font(CAPTION_FONT, 900).getlength(s))
    faces = []
    for package in ("field", "shapes"):
        alone, n1 = face(package)
        beside, n2 = face(package, caption=longest)
        lines.append(f"{package}: the badge reaches {n1['badge']:.1f} of {BADGE_REACH} points; {longest} is {n2['full']:.1f} points "
                     f"at full size in the substitute face and draws at {n2['scale']:.2f} beside it, its capsule from "
                     f"{n2['caption'][0]:.1f} to {n2['caption'][1]:.1f}")
        faces += [label(alone, f"{package.title()}: coverage, no call", "the badge alone"),
                  label(beside, f"{package.title()}: the longest call", f"beside the badge at {n2['scale']:.2f} of full size")]
    cross, _ = face("field", result=True)
    faces.append(label(cross, "Any visible result", "the mark alone: no caption, no badge"))
    board = column([row(faces[:3]), row(faces[3:])])
    states = [("Frozen", ("frozen",)), ("Aiming 30%", ("aim", 0.3, False)), ("30%, reduced", ("aim", 0.3, True)),
              ("90%, reduced", ("aim", 0.9, True)), ("Locked", ("locked",))]
    rows = []
    for final in (False, True):
        for bg_name, bg in (("sky", (0.62, 0.77, 0.92)), ("stands", (0.45, 0.42, 0.40))):
            tiles = [label(bubble(bg, 64, final, st), name, f"{'final use' if final else 'two uses'}, {bg_name}") for name, st in states]
            small = bubble(bg, 22, final, ("locked",))
            tiles.append(label(small.resize((small.width * 2, small.height * 2), Image.LANCZOS), "Small, locked", "22 points, shown 2x"))
            rows.append(row(tiles))
    colour = column(rows)
    grey = Image.fromarray(np.repeat(np.asarray(colour.convert("L"))[..., None], 3, axis=2))
    title_font = font(20, 800)
    parts = [board, colour, grey]
    heads = ["Chapter 30 (N04): the badge beside a call, the result alone (mock-up; Montserrat stands in for the system's rounded face)",
             "Chapter 32 (N07): the final use's broken ring; aim from a still ring with reduced motion; lock's steady cross",
             "The same without colour: two uses and the final use differ by shape alone"]
    blocks = []
    for head, part in zip(heads, parts):
        bar = Image.new("RGB", (max(part.width, 1400), 40), (245, 245, 245))
        ImageDraw.Draw(bar).text((6, 8), head, font=title_font, fill=(20, 20, 20))
        blocks.append(column([bar, part], gap=0))
    final_img = column(blocks, gap=24)
    os.makedirs(out_dir, exist_ok=True)
    path = os.path.join(out_dir, "display.jpg")
    final_img.save(path, quality=90)
    lines.append("bubble radii: 64 points (normal), 22 points (small); the broken ring at 0.62 of the radius, its break 34 degrees "
                 "at the upper right")
    for r in (22.0, 64.0):
        line = min(3, max(1.5, r * 0.045))
        half = (line + 1.5) / 2
        lines.append(f"  radius {r:.0f}: broken ring {FINAL_RING * r - half:.2f} to {FINAL_RING * r + half:.2f}; cross to {0.35 * r + 0.75:.2f}; "
                     f"aiming ring from {r - 6:.2f}")
    return path, lines


if __name__ == "__main__":
    args = sys.argv[1:]
    out = args[args.index("--out") + 1] if "--out" in args else os.path.join(HERE, "..", "reviews", "r3-display")
    path, lines = sheet(out)
    print("\n".join(lines))
    print(path)
