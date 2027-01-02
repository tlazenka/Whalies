#!/usr/bin/env python3
"""What the model learns from: sprites that are made up here, one after the other, each with its name.

    python3 shapes.py [--seed N] [--count N]

Each kind has a few measures, such as how long a neck is, and every sprite has others. Nothing is taken from anywhere. What a sprite looks like is a
text, as Demandada's unit POLYGONS reads it: a capital letter begins a polygon and says which colour it has, and two digits are a corner.
"""
import random, sys

DIGITS = '0123456789abcdefg'


def text(polygons):
    """[('A', [(x, y), ...]), ...] as a text. What comes to the same place twice, or is in the middle of a straight line, is left out."""
    out = []
    for colour, corners in polygons:
        points = [(min(max(round(x), 0), 16), min(max(round(y), 0), 16)) for x, y in corners]
        changed = True
        while changed:
            changed = False
            for i in range(len(points)):
                (ax, ay), (bx, by), (cx, cy) = points[i - 1], points[i], points[(i + 1) % len(points)]
                if (bx - ax) * (cy - by) == (by - ay) * (cx - bx):
                    del points[i]
                    changed = True
                    break
        if len(points) < 3: return None
        out.append(colour + ''.join(' ' + DIGITS[x] + DIGITS[y] for x, y in points))
    return ' '.join(out)


def sized(r, polygons, small, ground):
    """Small ones are about two thirds as large, and stand on the same ground, or are in the middle."""
    if not small: return polygons
    f = r.uniform(0.64, 0.74)
    return [(c, [(8 + (x - 8) * f, 16 + (y - 16) * f if ground else 8 + (y - 8) * f) for x, y in p]) for c, p in polygons]


def square(x, y, wide, high=None): return [(x, y), (x + wide, y), (x + wide, y + (high or wide)), (x, y + (high or wide))]


def dinosaur(r, small):
    """From the side, with a long neck and a long tail, and it looks to the right."""
    u = r.uniform
    back = u(6, 8.2)
    belly = back + u(4, 5.2)
    rump, chest = u(3.4, 5), u(11, 12.4)
    neck, top = u(1.8, 2.6), u(0, 2)
    head, snout = chest + u(-0.6, 1), u(15, 16)
    tail_x, tail_y = u(0, 1), back + u(1.6, 4.6)
    leg, step = u(1.8, 2.6), u(-1, 1)
    hind, fore = rump + u(0, 1.2), chest - u(1.8, 2.8)
    body = [(tail_x, tail_y), (rump - 1, back + u(0.4, 1.4)), (rump + 1.4, back), (chest - neck - 0.6, back), (head - neck + 1, top + 3), (head - 0.6, top), (head + 1.4, top),
            (snout, top + 1.4), (snout, top + 2.8), (head + 1.6, top + 3.2), (chest + 1, back + 1.6), (chest, belly - 0.8),
            (fore + leg, belly), (fore + leg + step, 16), (fore + step, 16), (fore, belly),
            (hind + leg, belly), (hind + leg - step, 16), (hind - step, 16), (hind - 0.4, belly - 0.6), (rump - 1, back + 4)]
    return sized(r, [('A', body), ('B', square(round(head + 0.6), max(round(top + 1), 1), 1.5 if small else 1))], small, True)


def whale(r, small):
    """From the side, with its tail up, and it swims to the left."""
    u = r.uniform
    middle = u(8, 9.4)
    top, bottom = middle - u(4.2, 5.6), middle + u(4, 5.4)
    front, back = u(0, 1), u(12.4, 13.6)
    tail = u(0.6, 3)
    brow = u(2, 3.4)
    body = [(front, middle + u(-0.5, 1)), (front + brow, top + u(0.6, 1.6)), (u(6, 7.4), top), (u(9.6, 11), top + u(0.4, 1.4)), (back, middle - u(1.4, 2.4)),
            (back + 0.8, tail + 3), (back - u(1, 2), tail + u(0, 1)), (back + 1.6, tail + 1.8), (16, tail), (16, tail + u(4, 5)), (back + 1.6, middle + u(0, 1.6)),
            (u(10.6, 12), bottom - u(0.6, 1.6)), (u(8, 9.4), bottom), (u(4, 5.4), bottom - u(0, 0.8))]
    x, y = front + brow + u(0, 0.8), middle - u(1.6, 2.6)
    return sized(r, [('A', body), ('B', square(x, y, 2))], small, False)


def robot(r, small):
    """A head like a box, a body, and something to roll on. It looks to the left."""
    u, i = r.uniform, r.randint
    left, right, top = i(2, 4), i(12, 14), i(2, 3)
    neck = top + i(4, 5)
    shoulder, waist = i(0, 2), i(-1, 1)
    roll = i(12, 13)
    eye, eye_top = left + i(1, 2), top + i(1, 2)
    wide = i(2, 3) if r.random() < 0.7 else right - left - 3
    out = []
    if top and r.random() < 0.8:
        a = i(6, 9)
        out.append(('A', square(a, 0, 2, top)))
    out.append(('A', square(left, top, right - left, neck - top)))
    out.append(('A', [(left + shoulder, neck + 1), (right - shoulder, neck + 1), (right + waist, roll), (left - waist, roll)]))
    out.append(('B', [(left - 1, roll), (right + 1, roll), (right + 2, roll + 2), (right + 1, 16), (left - 1, 16), (left - 2, roll + 2)]))
    out.append(('C', square(eye, eye_top, wide, 2)))
    return sized(r, out, small, True)


def bubble(r, small):
    """A ring, and a light on it"""
    u = r.uniform
    radius = u(7, 8)
    cut, thick = radius * u(0.36, 0.48), 1.5 if small else u(0.9, 1.4)
    def ring(a, c): return [(8 - c, 8 - a), (8 + c, 8 - a), (8 + a, 8 - c), (8 + a, 8 + c), (8 + c, 8 + a), (8 - c, 8 + a), (8 - a, 8 + c), (8 - a, 8 - c)]
    x, y = 8 - radius * u(0.4, 0.62), 8 - radius * u(0.4, 0.62)
    light = [(x, y), (x + u(1, 2), y - 1), (x + 2, y), (x + 1, y + u(1, 2))]
    return sized(r, [('A', ring(radius, cut)), ('B', ring(radius - thick, cut - thick * 0.4)), ('C', light)], small, False)


KINDS = dict(dinosaur=dinosaur, whale=whale, robot=robot, bubble=bubble)


def sprite(r, kind=None):
    """(what it is, the text)"""
    while True:
        what, small = kind or r.choice(list(KINDS)), r.random() < 0.3
        made = text(KINDS[what](r, small))
        if made: return 'small ' * small + what, made


def option(name, otherwise): return int(sys.argv[sys.argv.index(name) + 1]) if name in sys.argv else otherwise


if __name__ == '__main__':
    r = random.Random(option('--seed', 1))
    for _ in range(option('--count', 20)): print(*sprite(r), sep=': ')
