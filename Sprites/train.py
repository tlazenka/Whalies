#!/usr/bin/env python3
"""Makes the model that writes sprites: learns from what shapes.py makes up, and leaves sprites.rom.

    python3 train.py [--steps N] [--state N] [--seed N] [--rom FILE]

It takes NumPy, and no network. Whoever only uses the model takes neither this nor NumPy.

The model reads a text letter by letter, as in "small whale:", and then writes one: which sign comes next. What it keeps in mind are numbers from -127 to
127, and everything that it calculates with is a whole number. So it writes the same in C, in Demandada and here, to the last sign. It already learns with
these numbers, rounded as they are in the file, and only what is added up on the way has a point.

    mind    a gated recurrent unit, after K. Cho and others, 2014: how much of what was there stays, and how much of it is looked at for what is new.
            Both are straight lines with two corners instead of curves, so that a shift and a comparison are enough.
    choice  the sign with the largest number, after each has got a random one from a table: E. J. Gumbel's distribution. That is the same as to choose
            by the probabilities, and needs neither powers nor a sum.
"""
import math, random, struct, sys, time

import numpy as np

import shapes

SIGNS = '0123456789abcdefgABC.hijklmnopqrstuvwxyz :'              # The first 21 can be written, and all can be read.
WRITTEN, LONGEST = 21, 72


def option(name, otherwise): return type(otherwise)(sys.argv[sys.argv.index(name) + 1]) if name in sys.argv else otherwise


def lesson(what, text): return [SIGNS.index(c) for c in f'{what}:{text.replace(" ", "")}.']


def batch(r, size):
    """Sentences as columns: what is read at each step, and what should be written then, or -1 where nobody asks"""
    read, wanted = np.zeros((LONGEST, size), np.int64), np.full((LONGEST, size), -1)
    longest = 0
    for i in range(size):
        what, text = shapes.sprite(r)
        signs = lesson(what, text)
        read[:len(signs) - 1, i] = signs[:-1]
        wanted[len(what):len(signs) - 1, i] = signs[len(what) + 1:]
        longest = max(longest, len(signs) - 1)
    return read[:longest], wanted[:longest]


class Model:
    """The numbers are kept with a point, in units of those in the file. To calculate they are rounded, and what is learned goes to those with a point."""
    def __init__(self, state, seed):
        r = np.random.default_rng(seed)
        self.state = state
        turned = lambda: np.linalg.qr(r.normal(size=(state, state)))[0] * 64
        self.p = dict(read=r.normal(0, 8, (len(SIGNS), 3 * state)), stays=r.normal(0, 4, (state, state)), looks=r.normal(0, 4, (state, state)), new=turned(),
                      write=r.normal(0, 8, (WRITTEN, state)), often=np.zeros(WRITTEN))
        self.p = {k: v.astype(np.float32) for k, v in self.p.items()}
        self.m, self.v, self.steps = {k: np.zeros_like(v) for k, v in self.p.items()}, {k: np.zeros_like(v) for k, v in self.p.items()}, 0

    def rounded(self): return {k: np.clip(np.rint(v), -127, 127) for k, v in self.p.items()}

    def learn(self, read, wanted, speed):
        """One step. Returns how surprised the model is by a sign, on average, in bits."""
        q, n, size = self.rounded(), self.state, read.shape[1]
        h, kept = np.zeros((size, n), np.float32), []
        for t in range(len(read)):
            row = q['read'][read[t]] * 4
            a = np.floor((h @ q['stays'] + 32) / 64) + row[:, :n]
            b = np.floor((h @ q['looks'] + 32) / 64) + row[:, n:2 * n]
            stays, looks = np.clip(np.floor(a / 4) + 64, 0, 128), np.clip(np.floor(b / 4) + 64, 0, 128)
            seen = np.floor((looks * h + 64) / 128)
            c = np.floor((seen @ q['new'] + 32) / 64) + row[:, 2 * n:]
            new = np.clip(c, -127, 127)
            after = np.floor((stays * h + (128 - stays) * new + 64) / 128)
            kept.append((h, a, b, c, stays, looks, seen, new, after))
            h = after
        after = np.stack([k[8] for k in kept])
        says = (after @ q['write'].T + q['often'] * 512) / 4096
        says -= says.max(2, keepdims=True)
        chance = np.exp(says)
        chance /= chance.sum(2, keepdims=True)
        asked = wanted >= 0
        count = asked.sum()
        t, i = np.nonzero(asked)
        loss = -np.log(chance[t, i, wanted[t, i]] + 1e-9).sum() / count / math.log(2)
        chance[t, i, wanted[t, i]] -= 1
        d = chance * asked[:, :, None] / count / 4096                                  # by how much each of these should be less

        g = dict(write=d.reshape(-1, WRITTEN).T @ after.reshape(-1, n), often=d.sum((0, 1)) * 512, read=np.zeros_like(self.p['read']))
        back, parts = np.zeros((size, n), np.float32), []
        from_says = d @ q['write']
        for t in reversed(range(len(read))):
            h, a, b, c, stays, looks, seen, new, _ = kept[t]
            back = back + from_says[t]
            d_new = back * (128 - stays) / 128
            d_c = np.where(np.abs(c) < 127, d_new, d_new * 0.05)                       # A little goes through even where the line is flat.
            d_stays = back * (h - new) / 128
            d_a = np.where(np.abs(a) < 256, d_stays, d_stays * 0.05) / 4
            d_seen = d_c @ q['new'].T / 64
            d_looks = d_seen * h / 128
            d_b = np.where(np.abs(b) < 256, d_looks, d_looks * 0.05) / 4
            parts.append((h, seen, d_a, d_b, d_c))
            back = back * stays / 128 + d_seen * looks / 128 + (d_a @ q['stays'].T + d_b @ q['looks'].T) / 64
            np.add.at(g['read'], read[t], np.concatenate([d_a, d_b, d_c], 1) * 4)
        h, seen, d_a, d_b, d_c = (np.concatenate([p[i] for p in parts]) for i in range(5))
        g['stays'], g['looks'], g['new'] = h.T @ d_a / 64, h.T @ d_b / 64, seen.T @ d_c / 64
        self.adjust(g, speed)
        return loss

    def adjust(self, g, speed):
        """Adam, by D. P. Kingma and J. Ba, 2015, with a limit for how much one lesson can change"""
        self.steps += 1
        scale = dict(read=32, stays=64, looks=64, new=64, write=32, often=8)
        size = math.sqrt(sum(float(((g[k] * scale[k]) ** 2).sum()) for k in g))
        for k in g:
            x = g[k] * scale[k] * min(1, 1 / (size + 1e-9))
            self.m[k] += 0.1 * (x - self.m[k])
            self.v[k] += 0.002 * (x * x - self.v[k])
            step = self.m[k] / (1 - 0.9 ** self.steps) / (np.sqrt(self.v[k] / (1 - 0.998 ** self.steps)) + 1e-8)
            self.p[k] = np.clip(self.p[k] - speed * scale[k] * step, -127, 127).astype(np.float32)

    def rom(self):
        """What is in the file: see sprites.h"""
        q = {k: v.astype(np.int8) for k, v in self.rounded().items()}
        luck = [round(-math.log(-math.log((i + 0.5) / 256)) * 4096) for i in range(256)]
        head = b'SPRITES1' + bytes([self.state, len(SIGNS), WRITTEN, 0]) + bytes(4)
        body = SIGNS.encode() + struct.pack('<256h', *luck) + q['read'].tobytes() + b''.join(q[k].T.tobytes() for k in ('stays', 'looks', 'new')) + q['write'].tobytes() + q['often'].tobytes()
        return head[:12] + struct.pack('<HH', len(head + body), sum(body) & 65535) + body


def main():
    steps, state, seed = option('--steps', 10000), option('--state', 96), option('--seed', 1)
    r, model, begun, loss = random.Random(seed), Model(state, seed), time.time(), 0
    for i in range(1, steps + 1):
        speed = 0.004 * min(1, i / 200) * (0.5 + 0.5 * math.cos(math.pi * i / steps)) + 0.00002
        loss += model.learn(*batch(r, 96), speed)
        if i % 250 == 0:
            print(f'{i:6} lessons, {loss / 250:.4f} bits a sign, {time.time() - begun:.0f} s', flush=True)
            loss = 0
    with open(option('--rom', 'sprites.rom'), 'wb') as file: file.write(model.rom())


if __name__ == '__main__': main()
