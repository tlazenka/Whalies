#!/usr/bin/env python3
"""The model once more in Python, and whether everybody writes the same by it.

    python3 test.py sprites.rom SPRITES [DEMANDADA]

SPRITES is the command in C, and DEMANDADA the one that runs programs in our variant of Pascal, with the unit SPRITES.PAS. Each of them gets the same
texts and numbers, and has to write the same as this. Then it is looked at whether what they write can be a sprite. This takes no NumPy.
"""
import os, struct, subprocess, sys, tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import random, shapes

WHAT = [' '.join(p for p in (size, kind) if p) for kind in shapes.KINDS for size in ('', 'small')]
DIGITS = shapes.DIGITS


class Model:
    def __init__(self, path):
        f = self.file = open(path, 'rb').read()
        n, r, w = f[8], f[9], f[10]
        assert f[:8] == b'SPRITES1' and struct.unpack_from('<HH', f, 12) == (len(f), sum(f[16:]) & 65535), 'this is not a model'
        self.n, self.signs, self.write, self.at = n, f[16:16 + r].decode(), w, 16 + r
        self.luck = struct.unpack_from('<256h', f, self.at)
        self.at += 512
        self.brings = self.rows(r, 3 * n)
        self.stays, self.looks, self.new = (self.rows(n, n) for _ in range(3))
        self.fits, (self.often,) = self.rows(w, n), self.rows(1, w)
        assert self.at == len(f)

    def rows(self, count, wide):
        out = [struct.unpack_from(f'{wide}b', self.file, self.at + i * wide) for i in range(count)]
        self.at += count * wide
        return out

    def think(self, mind, sign):
        n, brings = self.n, self.brings[sign]
        total = lambda row, m: sum(a * b for a, b in zip(row, m))
        gate = lambda rows, k: [min(max(((total(rows[i], mind) + 32 >> 6) + brings[k * n + i] * 4 >> 2) + 64, 0), 128) for i in range(n)]
        stays, looks = gate(self.stays, 0), gate(self.looks, 1)
        seen = [a * b + 64 >> 7 for a, b in zip(looks, mind)]
        new = [min(max((total(self.new[i], seen) + 32 >> 6) + brings[2 * n + i] * 4, -127), 127) for i in range(n)]
        return [s * m + (128 - s) * x + 64 >> 7 for s, m, x in zip(stays, mind, new)]

    def writes(self, what, number):
        mind, out, digits = [0] * self.n, '', 0
        for c in what + ':': mind = self.think(mind, self.signs.index(c))
        while True:
            best = None
            for i in range(self.write):
                number = (number * 134775813 + 1) & 0xFFFFFFFF
                c = self.signs[i]
                if digits % 2: can = c in DIGITS
                elif c in DIGITS: can = out != '' and digits < 64
                else: can = digits >= 6 or (out == '' and c != '.')
                if not can: continue
                n = (sum(a * b for a, b in zip(self.fits[i], mind)) + self.often[i] * 512) * 2 + self.luck[number >> 24]
                if best is None or n > best[0]: best = n, i
            c = self.signs[best[1]]
            if c == '.': return out
            digits = digits + 1 if c in DIGITS else 0
            out += (' ' if out and digits % 2 == (digits > 0) else '') + c
            mind = self.think(mind, best[1])


def polygons(text):
    out = []
    for word in text.split():
        if len(word) == 1: out.append([])
        else: out[-1].append((DIGITS.index(word[0]), DIGITS.index(word[1])))
    return out


def crosses(p):
    """Whether two edges of a polygon go through one another"""
    def side(a, b, c): return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    n = len(p)
    for i in range(n):
        for j in range(i + 1, n):
            a, b, c, d = p[i], p[(i + 1) % n], p[j], p[(j + 1) % n]
            if side(a, b, c) * side(a, b, d) < 0 and side(c, d, a) * side(c, d, b) < 0: return True
    return False


def program(asked):
    """What Demandada has to run: all of these, one after the other"""
    return 'program test; uses sprites; var s : string;\nprocedure w(what : string; n : longint); begin imagine(what, n, s); writeln(s) end;\nbegin\n' \
        + ''.join(f"  w('{what}', {number});\n" for what, number in asked) + 'end.\n'


def main():
    model, command = Model(sys.argv[1]), sys.argv[2]
    asked = [(what, number) for what in WHAT for number in range(1, 4)] + [('', 1), ('dinosaur', 2000000000), ('whale robot', 5), ('a', 3), ('small', 12)]
    wanted = [model.writes(*a) for a in asked]
    for a, text in zip(asked, wanted):
        written = subprocess.run([command, '--model', sys.argv[1], '--text', a[0], str(a[1])], capture_output=True, text=True).stdout.strip()
        if written != text: sys.exit(f'{a}: in C it is\n{written}\nand here\n{text}')
    print(f'C writes the same {len(asked)} sprites')
    if len(sys.argv) > 3:
        with tempfile.NamedTemporaryFile('w', suffix='.PAS') as file:
            file.write(program(asked)), file.flush()
            done = subprocess.run([sys.argv[3], '--print', file.name], capture_output=True, text=True)
        written = done.stdout.split('\n')[:-1]
        for a, text, other in zip(asked, wanted, written):
            if other != text: sys.exit(f'{a}: in Demandada it is\n{other}\nand here\n{text}')
        if len(written) != len(wanted): sys.exit(f'Demandada has written {len(written)} of them. {done.stderr}')
        print(f'Demandada writes the same {len(asked)} sprites')

    many = [(what, t) for what in WHAT for t in subprocess.run([command, '--model', sys.argv[1], '--text', '--many', '300', what], capture_output=True, text=True).stdout.split('\n')[:-1]]
    r = random.Random(1000)
    learned = {shapes.sprite(r)[1] for _ in range(30000)}
    wrong = [t for _, t in many if any(len(p) < 3 or crosses(p) for p in polygons(t))]
    counts = {kind: {len(polygons(shapes.sprite(r, kind)[1])) for _ in range(300)} for kind in shapes.KINDS}
    other = [t for what, t in many if len(polygons(t)) not in counts[what.split()[-1]]]
    print(f'{len(many)} sprites: {len(set(t for _, t in many))} different ones, {sum(t in learned for _, t in many)} are among 30,000 made-up ones, '
          f'{len(wrong)} have an edge that crosses another, {len(other)} have another number of polygons')
    if len(wrong) * 20 > len(many) or len(other) * 50 > len(many): sys.exit('That is too many.')


if __name__ == '__main__': main()
