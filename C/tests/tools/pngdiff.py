#!/usr/bin/env python3
"""Compare two screenshots of the same frame made by two graphics back ends.

    pngdiff.py A.png B.png [--mean M] [--far PERCENT]

Prints the mean absolute difference of the colour channels (0-255) and the
share of pixels in which a channel differs by more than 32, and fails when
the mean is above M (default 3) or that share above PERCENT (default 5).
Two back ends never agree to the bit (they filter and round differently);
a picture that is missing, black or shifted is far outside these limits.

Only what raylib's ExportImage writes is understood: 8-bit RGB or RGBA,
not interlaced.  Python's standard library is all it needs.
"""
import struct
import sys
import zlib


def read_png(path):
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise SystemExit(f"{path}: not a PNG file")
    pos, idat, header = 8, [], None
    while pos < len(data):
        length, kind = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if kind == b"IHDR":
            header = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            idat.append(body)
        elif kind == b"IEND":
            break
    width, height, depth, colour, _, _, interlace = header
    if depth != 8 or colour not in (2, 6) or interlace:
        raise SystemExit(f"{path}: only 8-bit RGB(A), not interlaced, is understood")
    bpp = 4 if colour == 6 else 3
    raw = zlib.decompress(b"".join(idat))
    stride = width * bpp
    rows, prev = [], bytearray(stride)
    for y in range(height):
        start = y * (stride + 1)
        kind, line = raw[start], bytearray(raw[start + 1:start + 1 + stride])
        if kind == 1:                                   # Sub
            for i in range(bpp, stride):
                line[i] = (line[i] + line[i - bpp]) & 255
        elif kind == 2:                                 # Up
            for i in range(stride):
                line[i] = (line[i] + prev[i]) & 255
        elif kind == 3:                                 # Average
            for i in range(stride):
                left = line[i - bpp] if i >= bpp else 0
                line[i] = (line[i] + ((left + prev[i]) >> 1)) & 255
        elif kind == 4:                                 # Paeth
            for i in range(stride):
                a = line[i - bpp] if i >= bpp else 0
                b = prev[i]
                c = prev[i - bpp] if i >= bpp else 0
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        elif kind != 0:
            raise SystemExit(f"{path}: unknown filter {kind}")
        rows.append(line)
        prev = line
    return width, height, bpp, rows


def main(argv):
    limits = {"--mean": 3.0, "--far": 5.0}
    files = []
    i = 1
    while i < len(argv):
        if argv[i] in limits and i + 1 < len(argv):
            limits[argv[i]] = float(argv[i + 1])
            i += 2
        else:
            files.append(argv[i])
            i += 1
    if len(files) != 2:
        raise SystemExit(__doc__)
    wa, ha, ba, a = read_png(files[0])
    wb, hb, bb, b = read_png(files[1])
    if (wa, ha) != (wb, hb):
        raise SystemExit(f"sizes differ: {wa}x{ha} and {wb}x{hb}")
    total = far = lit = 0
    for ra, rb in zip(a, b):
        for x in range(wa):
            worst = 0
            for ch in range(3):
                va, vb = ra[x * ba + ch], rb[x * bb + ch]
                d = abs(va - vb)
                total += d
                worst = max(worst, d)
                lit += va > 24 or vb > 24
            far += worst > 32
    pixels = wa * ha
    mean = total / (pixels * 3)
    far_pct = 100.0 * far / pixels
    lit_pct = 100.0 * lit / (pixels * 3)
    print(f"{files[0]} vs {files[1]}: {wa}x{ha}, mean difference {mean:.2f} of 255, "
          f"{far_pct:.2f}% of pixels far apart, {lit_pct:.0f}% of the picture lit")
    if lit_pct < 5:
        raise SystemExit("both pictures are all but black: nothing was compared")
    if mean > limits["--mean"] or far_pct > limits["--far"]:
        raise SystemExit("the pictures differ by more than two renderings of one frame should")


if __name__ == "__main__":
    main(sys.argv)
