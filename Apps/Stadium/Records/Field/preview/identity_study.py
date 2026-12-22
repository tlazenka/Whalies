#!/usr/bin/env python3
"""Revision 2 identity study (chapter 17): uniform fronts and backs for home, visitor and official in colour and in
grayscale, the home and visitor devices at three sizes, and the broadcast badge. A flat drawing of the same rules the
app's figure generator applies (FigureModel band/sides patterns, FieldCast numbers); not a render of the app.

    python3 -I Apps/Stadium/Records/Field/preview/identity_study.py OUT.jpg
"""

import sys

import cv2
import numpy as np

BONE, MARINE, VIOLET, LILAC, SLATE, DUSK = (0.965, 0.937, 0.843), (0.086, 0.243, 0.314), (0.349, 0.294, 0.502), (0.902, 0.878, 0.933), (0.455, 0.506, 0.553), (0.17, 0.19, 0.22)
SKIN, SHOE, FIELD = (0.80, 0.60, 0.46), (0.10, 0.10, 0.11), (0.30, 0.57, 0.42)

SEG = {"a": (0.5, 4.1, 2.5, 5), "b": (2.1, 2.5, 3, 4.5), "c": (2.1, 0.5, 3, 2.5), "d": (0.5, 0, 2.5, 0.9), "e": (0, 0.5, 0.9, 2.5),
       "f": (0, 2.5, 0.9, 4.5), "g": (0.5, 2.05, 2.5, 2.95)}
DIGITS = {0: "abcdef", 2: "abged", 3: "abgcd", 4: "fgbc", 5: "afgcd", 6: "afgecd", 7: "abc", 8: "abcdefg", 9: "abcdfg"}


def bgr(c):
    return tuple(int(round(255 * v)) for v in (c[2], c[1], c[0]))


def poly(img, pts, colour):
    cv2.fillPoly(img, [np.array(pts, np.int32)], bgr(colour), cv2.LINE_AA)


def numeral(img, n, cx, cy, height, colour):
    unit = height / 5
    digits = [int(d) for d in str(n)]
    total = len(digits) * 3 * unit + (len(digits) - 1) * 0.8 * unit
    for k, d in enumerate(digits):
        x0 = cx - total / 2 + k * 3.8 * unit
        segs = [(1.05, 0, 1.95, 5), (0.3, 3.8, 1.05, 4.6)] if d == 1 else [SEG[s] for s in DIGITS[d]]
        for (a, b, c, e) in segs:
            poly(img, [(x0 + a * unit, cy + (2.5 - b) * unit), (x0 + c * unit, cy + (2.5 - b) * unit), (x0 + c * unit, cy + (2.5 - e) * unit),
                       (x0 + a * unit, cy + (2.5 - e) * unit)], colour)


def player(img, cx, top, shirt, lower, accent, pattern, back=False, number=None, cap_crown=None):
    head_r = 22
    poly(img, [(cx - 16, top + 50), (cx + 16, top + 50), (cx + 14, top + 64), (cx - 14, top + 64)], SKIN)
    cv2.circle(img, (int(cx), int(top + 30)), head_r, bgr(SKIN), -1, cv2.LINE_AA)
    crown = cap_crown or accent
    cv2.ellipse(img, (int(cx), int(top + 22)), (24, 18), 0, 180, 360, bgr(crown), -1, cv2.LINE_AA)
    if not back:
        poly(img, [(cx - 6, top + 22), (cx + 30, top + 22), (cx + 30, top + 28), (cx - 6, top + 28)], accent)
        # The club device on the cap front: the home tab in bone, or the visitors' paired panels in the light accent.
        if pattern == "band":
            home_mark(img, cx, top + 13, 15, shirt, shirt)
            poly(img, [(cx - 7.5, top + 12), (cx + 7.5, top + 12), (cx + 7.5, top + 14), (cx - 7.5, top + 14)], crown)
        elif pattern == "sides":
            visitor_mark(img, cx, top + 12, 13, accent, accent)
    # torso
    torso = [(cx - 46, top + 64), (cx + 46, top + 64), (cx + 40, top + 170), (cx - 40, top + 170)]
    poly(img, torso, shirt)
    if pattern == "band" and not back:
        poly(img, [(cx - 46, top + 78), (cx + 46, top + 78), (cx + 45, top + 104), (cx - 45, top + 104)], accent)
    if pattern == "band" and back:
        # The band stops at the side seams, leaving the panel between the shoulder blades for the number.
        for sx in (-1, 1):
            poly(img, [(cx + sx * 46, top + 78), (cx + sx * 41, top + 78), (cx + sx * 40, top + 104), (cx + sx * 45, top + 104)], accent)
    if pattern == "sides":
        for sx in (-1, 1):
            poly(img, [(cx + sx * 30, top + 70), (cx + sx * 41, top + 70), (cx + sx * 37, top + 168), (cx + sx * 27, top + 168)], accent)
    # arms with sleeve ends
    for sx in (-1, 1):
        poly(img, [(cx + sx * 46, top + 64), (cx + sx * 66, top + 72), (cx + sx * 72, top + 120), (cx + sx * 56, top + 124)], shirt)
        if pattern == "band":
            poly(img, [(cx + sx * 54, top + 110), (cx + sx * 71, top + 108), (cx + sx * 72, top + 120), (cx + sx * 56, top + 124)], accent)
        poly(img, [(cx + sx * 57, top + 124), (cx + sx * 71, top + 120), (cx + sx * 74, top + 170), (cx + sx * 62, top + 172)], SKIN)
    # legs
    for sx in (-1, 1):
        poly(img, [(cx + sx * 4, top + 170), (cx + sx * 40, top + 170), (cx + sx * 34, top + 262), (cx + sx * 12, top + 262)], lower)
        poly(img, [(cx + sx * 10, top + 262), (cx + sx * 38, top + 262), (cx + sx * 44, top + 276), (cx + sx * 8, top + 276)], SHOE)
    if back and number is not None:
        # Between the shoulder blades: centred 0.64 of the way from hip to neck, a third of the back's height.
        numeral(img, number, cx, top + 170 - 0.64 * 106, 106 / 3, accent)


def home_mark(img, cx, cy, size, main, ret):
    s = size
    def pt(u, v):
        return (cx + u * s, cy - v * s)
    poly(img, [pt(-0.5, -0.31), pt(0.5, -0.31), pt(0.42, -0.45), pt(-0.58, -0.45)], ret)
    poly(img, [pt(-0.5, -0.31), pt(0.5, -0.31), pt(0.5, 0.12), pt(0.31, 0.31), pt(-0.5, 0.31)], main)
    poly(img, [pt(-0.5, -0.06), pt(0.5, -0.06), pt(0.5, 0.07), pt(-0.5, 0.07)], ret)


def visitor_mark(img, cx, cy, size, main, accent):
    s = size
    def pt(u, v):
        return (cx + u * s, cy - v * s)
    for side in (-1, 1):
        x0, x1 = side * 0.05, side * 0.33
        poly(img, [pt(x0, -0.5), pt(x1, -0.5), pt(x1, 0.42), pt(x0, 0.5)], main)
        poly(img, [pt(side * 0.25, -0.46), pt(side * 0.30, -0.46), pt(side * 0.30, 0.38), pt(side * 0.25, 0.38)], accent)


def label(img, text, x, y, colour=(0.15, 0.15, 0.15), scale=0.55):
    cv2.putText(img, text, (int(x), int(y)), cv2.FONT_HERSHEY_SIMPLEX, scale, bgr(colour), 1, cv2.LINE_AA)


def main(out):
    W, H = 1500, 1100
    img = np.full((H, W, 3), 238, np.uint8)
    cv2.putText(img, "Field r2 identity study: uniforms, devices and badge (I03, I04)", (16, 36), cv2.FONT_HERSHEY_SIMPLEX, 0.9, (30, 30, 30), 2, cv2.LINE_AA)
    panel = np.full((330, W - 32, 3), 0, np.uint8)
    panel[:] = bgr(FIELD)
    roles = [("Home (pitcher, number 21)", BONE, BONE, MARINE, "band", 21, None),
             ("Visitor (batter, number 25)", VIOLET, LILAC, LILAC, "sides", 25, VIOLET),
             ("Official (no team device)", SLATE, DUSK, DUSK, "plain", None, None)]
    for k, (name, shirt, lower, accent, pattern, num, crown) in enumerate(roles):
        x = 120 + k * 480
        player(panel, x, 22, shirt, lower, accent, pattern, back=False, cap_crown=crown)
        player(panel, x + 190, 22, shirt, lower, accent, pattern, back=True, number=num, cap_crown=crown)
        label(panel, name + ": front, back", x - 70, 318, (0.97, 0.97, 0.97))
    img[56:386, 16:W - 16] = panel
    grey = cv2.cvtColor(cv2.cvtColor(panel, cv2.COLOR_BGR2GRAY), cv2.COLOR_GRAY2BGR)
    img[396:726, 16:W - 16] = grey
    label(img, "The same in grayscale: light centre with one break; dark centre with two vertical breaks; unbroken mid value.", 24, 748)
    # Devices at three scales, on both seating backgrounds and in one colour.
    y = 760
    for k, (bg, name) in enumerate([((0.204, 0.482, 0.522), "seating"), ((0.765, 0.761, 0.686), "structure")]):
        x0 = 30 + k * 740
        img[y:y + 300, x0:x0 + 700] = bgr(bg)
        home_mark(img, x0 + 110, y + 110, 150, MARINE, BONE)
        home_mark(img, x0 + 250, y + 110, 70, MARINE, BONE)
        home_mark(img, x0 + 320, y + 110, 30, MARINE, BONE)
        visitor_mark(img, x0 + 470, y + 110, 150, VIOLET, LILAC)
        visitor_mark(img, x0 + 590, y + 110, 70, VIOLET, LILAC)
        home_mark(img, x0 + 110, y + 230, 110, (0.1, 0.1, 0.1), (0.1, 0.1, 0.1))
        visitor_mark(img, x0 + 300, y + 230, 110, (0.1, 0.1, 0.1), (0.1, 0.1, 0.1))
        # Broadcast badge as HomeBadge draws it: the solid device, then the short identifier in a capsule.
        bx, by = x0 + 470, y + 230
        home_mark(img, bx, by, 42, MARINE, BONE)
        cv2.ellipse(img, (bx + 50, by), (14, 14), 0, 90, 270, bgr(BONE), -1, cv2.LINE_AA)
        cv2.rectangle(img, (bx + 50, by - 14), (bx + 100, by + 14), bgr(BONE), -1)
        cv2.ellipse(img, (bx + 100, by), (14, 14), 0, -90, 90, bgr(BONE), -1, cv2.LINE_AA)
        cv2.putText(img, "LAN", (bx + 52, by + 7), cv2.FONT_HERSHEY_SIMPLEX, 0.6, bgr(MARINE), 2, cv2.LINE_AA)
        label(img, f"devices at three sizes on {name}; one-colour silhouettes; broadcast badge", x0 + 10, y + 292, (0.98, 0.98, 0.98), 0.5)
    cv2.imwrite(out, img, [cv2.IMWRITE_JPEG_QUALITY, 90])
    print(out)


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "identity-study.jpg")
