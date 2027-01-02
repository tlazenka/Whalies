#!/usr/bin/env python3
"""Makes programs up that calculate, and works out here what they have to write.

    python3 made_up.py DEMANDADA [--seed N] [--programs N]

How Turbo Pascal calculates is in its Language Guide, in the chapter on expressions: two numbers are brought to the smallest type that has room
for all numbers of both types. Of a constant only the number itself counts. What has 8 bits is calculated with 16. What doesn't fit goes round.
"""
import random, subprocess, sys, tempfile

RANGES = dict(byte=(0, 255), shortint=(-128, 127), integer=(-32768, 32767), word=(0, 65535), longint=(-2**31, 2**31 - 1))
NAMES = {t: [t[0] + n for n in '12'] for t in RANGES}
NAMES['longint'] = ['g1', 'g2']


def fits(low, high): return next(t for t in ('integer', 'word', 'longint') if RANGES[t][0] <= low and high <= RANGES[t][1])


def round_to(n, t):
    low, high = RANGES[t]
    return (n - low) % (high - low + 1) + low


class Impossible(Exception): pass


class Maker:
    def __init__(self, seed):
        self.random = random.Random(seed)
        self.values = {}

    def number(self):
        edge = self.random.choice([0, 1, 2, 7, 10, 127, 128, 255, 256, 1000, 32767, 32768, 40000, 65535, 65536, 100000, 2**31 - 1])
        return self.random.choice([edge, edge, -edge, self.random.randint(0, 300)])

    def value(self, deep):
        """A value as it is written, what it is, and what its type has room for: (text, number, low, high, whether it is a constant)"""
        r = self.random
        if deep == 0 or r.random() < 0.2:
            if r.random() < 0.3:
                n = self.number()
                return (str(n) if n >= 0 else f'({n})'), n, n, n, True
            t = r.choice(list(RANGES))
            name = r.choice(NAMES[t])
            return (name, self.values[name], *RANGES[t], False)
        kind = r.random()
        if kind < 0.08:
            a = self.value(deep - 1)
            if a[4]: return a
            t = fits(a[2], a[3])
            return f'(not {a[0]})', (~a[1] if t != 'word' else 65535 - a[1]), *RANGES[t], False
        if kind < 0.16:
            a = self.value(deep - 1)
            t = r.choice(list(RANGES))
            n = round_to(a[1], t)
            return (f'{t}({a[0]})', n, n, n, True) if a[4] else (f'{t}({a[0]})', n, *RANGES[t], False)
        if kind < 0.22:
            a = self.value(deep - 1)
            if a[4]: return a
            t = fits(a[2], a[3])
            return f'abs({a[0]})', round_to(abs(a[1]), t), *RANGES[t], False
        a, b = self.value(deep - 1), self.value(deep - 1)
        sign = r.choice(['+', '+', '-', '-', '*', '*', 'div', 'mod', 'and', 'or', 'xor', 'shl', 'shr'])
        if sign in ('shl', 'shr'):
            n = r.randint(0, 15)
            b = str(n), n, n, n, True
            t = fits(a[2], a[3])
        else: t = fits(min(a[2], b[2]), max(a[3], b[3]))
        if sign in ('div', 'mod') and (b[1] == 0 or (b[1] == -1 and a[1] == RANGES[t][0])): raise Impossible
        x, y = a[1], b[1]
        size = RANGES[t][1] - RANGES[t][0]
        n = {'+': lambda: x + y, '-': lambda: x - y, '*': lambda: x * y, 'div': lambda: abs(x) // abs(y) * (1 if (x < 0) == (y < 0) else -1),
             'mod': lambda: abs(x) % abs(y) * (-1 if x < 0 else 1), 'and': lambda: x & y, 'or': lambda: x | y, 'xor': lambda: x ^ y,
             'shl': lambda: x << y, 'shr': lambda: (x & size) >> y}[sign]()
        text = f'({a[0]} {sign} {b[0]})'
        if a[4] and b[4]:
            if sign == 'shl': n = round_to(n, 'longint')
            if not RANGES['longint'][0] <= n <= RANGES['longint'][1]: raise Impossible
            return text, n, n, n, True
        return text, round_to(n, t), *RANGES[t], False

    def any_value(self, deep):
        while True:
            try: return self.value(deep)
            except Impossible: pass

    def program(self, lines):
        out = ['program made_up;', 'var'] + [f'  {", ".join(n)} : {t};' for t, n in NAMES.items()] + ['begin']
        written = []
        for t, names in NAMES.items():
            for name in names:
                self.values[name] = self.random.randint(*self.random.choice([RANGES[t], (RANGES[t][0], RANGES[t][0]), (RANGES[t][1], RANGES[t][1]), (1, 9)]))
                less = self.values[name] < 0                                           # The smallest Longint can't be written as one number.
                out.append(f'  {name} := {self.values[name] + less}{" - 1" if less else ""};')
        for _ in range(lines):
            what, deep = self.random.random(), self.random.randint(1, 4)
            a = self.any_value(deep)
            if what < 0.5:
                t = self.random.choice(list(RANGES))
                name = self.random.choice(NAMES[t])
                if a[4] and not RANGES[t][0] <= a[1] <= RANGES[t][1]: continue        # That would be refused.
                if what < 0.1:
                    self.values[name] = round_to(self.values[name] + a[1], t)
                    out.append(f'  inc({name}, {a[0]}); writeln({name});')
                else:
                    self.values[name] = round_to(a[1], t)
                    out.append(f'  {name} := {a[0]}; writeln({name});')
                written.append(self.values[name])
            elif what < 0.75:
                out.append(f'  writeln({a[0]});')
                written.append(a[1])
            else:
                b, sign = self.any_value(deep), self.random.choice(['=', '<>', '<', '<=', '>', '>='])
                out.append(f'  writeln({a[0]} {sign} {b[0]});')
                written.append(str({'=': a[1] == b[1], '<>': a[1] != b[1], '<': a[1] < b[1], '<=': a[1] <= b[1], '>': a[1] > b[1], '>=': a[1] >= b[1]}[sign]).upper())
        return '\n'.join(out + ['end.', '']), [str(w) for w in written]


def option(name, otherwise): return int(sys.argv[sys.argv.index(name) + 1]) if name in sys.argv else otherwise


def main():
    first, programs, lines = option('--seed', 1), option('--programs', 20), 0
    for seed in range(first, first + programs):
        source, wanted = Maker(seed).program(500)
        with tempfile.NamedTemporaryFile('w', suffix='.PAS') as file:
            file.write(source), file.flush()
            done = subprocess.run([sys.argv[1], '--print', file.name], capture_output=True, text=True)
        written = done.stdout.split('\n')[:-1]
        if done.returncode or written != wanted:
            statements = [s.strip() for s in source.split('\n') if 'writeln' in s]
            at = next((i for i, (a, b) in enumerate(zip(written, wanted)) if a != b), len(written))
            sys.exit(f'program {seed}: {done.stderr}{statements[at] if at < len(statements) else ""}\n  writes {written[at] if at < len(written) else "nothing"}, and should write {wanted[at] if at < len(wanted) else "nothing"}')
        lines += len(wanted)
    print(f'{programs} programs have written {lines} lines, and all of them are right')


if __name__ == '__main__': main()
