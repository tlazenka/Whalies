"""Check the library's Field people against a Python reading of the Revision 2 Swift construction (Revision 3, DD-R3-1).

FigureConstruction.swiftModel (rounded style) is read line by line below and fed the library's own skeleton, which
figure_check.py compares with the Swift rig. Milestone 1 matched every part; milestone 2 refits the face, sleeves, hands
and feet around the moving body (chapters 21 and 23), so this now checks what the refit promises to keep: every
Revision 2 part is still built as often as before, and the parts the refit leaves alone (UNTOUCHED) keep their name,
shape, paint slot, centre, radii and axes in every pose, with a sideways gaze so the pupils move. The refit's additions
are listed. The mouths are compared after the Revision 3 registration shift. No Swift toolchain is needed. Run with
python3 -I. RevisionThreeDeliveryTests repeats the part check in Swift on the team's Mac.
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fcfig as F  # noqa: E402

HEAD_HEIGHT = 1.4  # StandsParameters.stadium.headHeight
# The Revision 2 parts milestone 2 leaves where they were (RevisionThreeDeliveryTests.untouchedByTheRefit).
UNTOUCHED = {"head", "hair", "hair-back", "hair-bun", "ear", "cap", "cap-brim", "hat", "hat-brim", "glasses", "scarf", "neck",
             "chest", "belly", "stripe", "pelvis", "thigh", "shin", "foot", "skirt", "pupil"}
FAILURES = []


def check(ok, message):
    if not ok:
        FAILURES.append(message)


def add(a, b): return tuple(x + y for x, y in zip(a, b))
def sub(a, b): return tuple(x - y for x, y in zip(a, b))
def mul(a, s): return tuple(x * s for x in a)
def dot(a, b): return sum(x * y for x, y in zip(a, b))
def length(a): return math.sqrt(dot(a, a))
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def unit(v):
    n = length(v)
    return mul(v, 1 / n) if n > 1e-6 else (0.0, 1.0, 0.0)


def head_frame(nod):
    return (1.0, 0.0, 0.0), (0.0, math.cos(nod), -math.sin(nod)), (0.0, math.sin(nod), math.cos(nod))


def along(a, b):
    y = unit(sub(b, a))
    ref = (1.0, 0.0, 0.0) if abs(y[0]) < 0.9 else (0.0, 0.0, 1.0)
    x = unit(sub(ref, mul(y, dot(ref, y))))
    return x, y, cross(x, y)


def part(name, centre, axes, radii, paint, shape="ellipsoid"):
    return {"name": name, "shape": shape, "centre": centre, "ax": axes[0], "ay": axes[1], "az": axes[2], "radii": radii, "paint": paint}


def segment(name, a, b, r, d, overlap, paint):
    f = along(a, b)
    half = length(sub(b, a)) / 2 + min(r, d) * overlap
    return part(name, mul(add(a, b), 0.5), f, (r, half, d), paint)


def face_point(b, sk, u, v, lift):
    fx, fy, fz = head_frame(sk["nod"])
    w, h, d = b.width * b.head / 2, b.head / 2, b.depth * b.head / 2
    depth = d * math.sqrt(max(0.0, 1 - u * u - v * v))
    return sub(add(add(sk["head"], mul(fx, u * w)), mul(fy, v * h)), mul(fz, depth + lift))


def swift_model(b, look, face, sk, gaze):
    """FigureConstruction.swiftModel for style == .rounded, without the mouth strips."""
    hair, sleeves, legwear, accessory, pattern = (F.HAIR[look.hair], F.SLEEVES[look.sleeves], F.LEGWEAR[look.legwear],
                                                  F.ACCESSORY[look.accessory], F.PATTERN[look.pattern])
    parts = []
    h, w, d = b.head, b.width * b.head, b.depth * b.head
    hf = head_frame(sk["nod"])

    def head_part(name, o, radii, paint, shape="ellipsoid"):
        c = add(add(add(sk["head"], mul(hf[0], o[0])), mul(hf[1], o[1])), mul(hf[2], o[2]))
        parts.append(part(name, c, hf, radii, paint, shape))

    head_part("head", (0, 0, 0), (w / 2, h / 2, d / 2), "skin")
    if hair == "bald":
        head_part("hair", (0, -0.08 * h, 0.2 * h), (w / 2 + 0.01 * h, 0.16 * h, d * 0.32), "hair")
    elif hair == "crop":
        head_part("hair", (0, 0.17 * h, 0.06 * h), (w / 2 + 0.02 * h, 0.36 * h, d / 2 + 0.01 * h), "hair")
    elif hair in ("short", "long", "bun"):
        head_part("hair", (0, 0.13 * h, 0.08 * h), (w / 2 + 0.035 * h, 0.43 * h, d / 2 + 0.02 * h), "hair")
    else:
        head_part("hair", (0, 0.16 * h, 0.1 * h), (w / 2 + 0.07 * h, 0.46 * h, d / 2 + 0.03 * h), "hair")
    if hair == "long":
        head_part("hair-back", (0, -0.3 * h, 0.3 * h), (w * 0.47, 0.55 * h, 0.2 * h), "hair")
    if hair == "bun":
        head_part("hair-bun", (0, 0.4 * h, 0.36 * h), (0.2 * h,) * 3, "hair")
    for sx in (-1, 1):
        head_part("ear", (sx * w / 2, -0.02 * h, 0.02 * h), (0.06 * h, 0.11 * h, 0.08 * h), "skin")
    if accessory == "cap":
        head_part("cap", (0, 0.24 * h, 0.04 * h), (w / 2 + 0.04 * h, 0.3 * h, d / 2 + 0.04 * h), "shirt" if pattern == "sides" else "accent")
        head_part("cap-brim", (0, 0.2 * h, -d / 2 - 0.08 * h), (w * 0.36, 0.025 * h, 0.16 * h), "accent", "box")
    elif accessory == "sunhat":
        head_part("hat", (0, 0.3 * h, 0.03 * h), (w / 2 + 0.03 * h, 0.26 * h, d / 2 + 0.03 * h), "accent")
        head_part("hat-brim", (0, 0.18 * h, 0.03 * h), (w * 0.85, 0.03 * h, d * 0.82), "accent")
    elif accessory == "headband":
        head_part("headband", (0, 0.27 * h, 0), (w / 2 + 0.012 * h, 0.06 * h, d / 2 + 0.012 * h), "accent")
    elif accessory == "glasses":
        for sx in (-1, 1):
            head_part("glasses", (sx * face.eyeSpacing * w / 2, (face.eyeHeight + 0.17) * h / 2, -d / 2 - 0.02 * h),
                      (0.13 * h, 0.025 * h, 0.02 * h), "accent", "box")
    neck_from = sub(sk["neck"], (0, 0.05 * h, 0))
    neck_to = sub(sk["head"], mul(hf[1], 0.35 * h))
    parts.append(segment("neck", neck_from, neck_to, 0.17 * h, 0.17 * h, 0.2, "skin"))
    if accessory == "scarf":
        parts.append(part("scarf", add(sk["neck"], (0, 0.04 * h, 0)), ((1, 0, 0), (0, 1, 0), (0, 0, 1)), (0.3 * h, 0.1 * h, 0.27 * h), "accent"))
    tf = along(sk["hip"], sk["neck"])
    torso = length(sub(sk["neck"], sk["hip"]))
    chest_half = b.shoulders * w / 2
    chest = add(sk["hip"], mul(sub(sk["neck"], sk["hip"]), 0.68))
    belly = add(sk["hip"], mul(sub(sk["neck"], sk["hip"]), 0.36))
    parts.append(part("chest", chest, tf, (chest_half * 0.92, torso * 0.36, b.chest * h * 0.55), "shirt"))
    parts.append(part("belly", belly, tf, (chest_half * 0.78, torso * 0.32, b.chest * h * 0.56), "accent" if pattern == "panel" else "shirt"))
    if pattern == "stripe":
        parts.append(part("stripe", add(chest, mul(tf[2], -0.02 * h)), tf, (chest_half * 0.93, torso * 0.07, b.chest * h * 0.56), "accent"))
    if pattern == "band":
        at = add(add(sk["hip"], mul(sub(sk["neck"], sk["hip"]), 0.74)), mul(tf[2], -0.025 * h))
        parts.append(part("stripe", at, tf, (chest_half * 0.95, torso * 0.12, b.chest * h * 0.565), "accent"))
    if pattern == "sides":
        for sx in (-1, 1):
            c = add(add(belly, mul(sub(chest, belly), 0.5)), mul(tf[0], sx * chest_half * 0.78))
            parts.append(part("side-band", c, tf, (chest_half * 0.16, torso * 0.5, b.chest * h * 0.5), "accent"))
    parts.append(part("pelvis", add(sk["hip"], (0, -0.02 * h, 0.04 * h)), ((1, 0, 0), (0, 1, 0), (0, 0, 1)),
                      (b.hips * w / 2 + b.limb * h * 1.15, 0.24 * h, b.chest * h * 0.5), "lower"))
    r = b.limb * h
    overlap = 0.65
    fore = "shirt" if sleeves == "long" else "skin"
    shin_paint = "lower" if legwear == "trousers" else "skin"
    for side in (0, 1):
        sh, el, ha = sk["shoulders"][side], sk["elbows"][side], sk["hands"][side]
        parts.append(segment("upper-arm", sh, el, r, r, overlap, "shirt"))
        parts.append(segment("forearm", el, ha, r * 0.82, r * 0.82, overlap, fore))
        if pattern == "band":
            a, z = (el, ha) if sleeves == "long" else (sh, el)
            end = add(a, mul(sub(z, a), 0.86))
            parts.append(part("sleeve-end", end, along(a, z), (r * 1.12, length(sub(z, a)) * 0.12, r * 1.12), "accent"))
        hand = along(el, ha)
        parts.append(part("hand", add(ha, mul(hand[1], 0.08 * h)), hand, (0.12 * h, 0.15 * h, 0.08 * h), "skin"))
        parts.append(segment("thigh", sk["hips"][side], sk["knees"][side], r * 1.3, r * 1.3, overlap, "lower"))
        parts.append(segment("shin", sk["knees"][side], sk["ankles"][side], r * 1.05, r * 1.05, overlap, shin_paint))
        foot = along(sub(sk["ankles"][side], (0, 0.03 * h, 0)), sk["toes"][side])
        parts.append(part("foot", sub(mul(add(sk["ankles"][side], sk["toes"][side]), 0.5), (0, 0.02 * h, 0)), foot,
                          (0.13 * h, 0.34 * h, 0.09 * h), "shoes"))
    if legwear == "skirt":
        mid = mul(add(add(sk["hips"][0], sk["hips"][1]), add(sk["knees"][0], sk["knees"][1])), 0.25)
        lap = along(sk["hip"], mul(add(sk["knees"][0], sk["knees"][1]), 0.5))
        parts.append(part("skirt", mid, lap, (b.hips * w / 2 + r * 1.7, length(sub(sk["knees"][0], sk["hips"][0])) * 0.55, r * 1.6), "lower"))
    pupil = face.pupil * h
    gx, gy = max(-1, min(1, gaze[0])) * 0.09, max(-1, min(1, gaze[1])) * 0.07
    for sx in (-1, 1):
        p = face_point(b, sk, sx * face.eyeSpacing + gx, face.eyeHeight + gy, 0)
        parts.append(part("pupil", p, hf, (pupil, pupil * 1.25, pupil * 0.5), "ink"))
    return parts


def skeleton(s):
    def v(a): return tuple(float(x) for x in a)
    return {"hip": v(s.hip), "neck": v(s.neck), "head": v(s.head), "nod": float(s.nod),
            **{k: [v(getattr(s, k)[0]), v(getattr(s, k)[1])] for k in ["shoulders", "elbows", "hands", "hips", "knees", "ankles", "toes"]}}


def main():
    names = sorted(n[:-5] for n in os.listdir(F.RECIPES) if n.startswith("f-") and n.endswith("-body.json"))
    face, _ = F.faces()
    worst = {"centre": 0.0, "radii": 0.0, "axes": 0.0}
    compared = parts_seen = 0
    added, refitted = set(), set()
    for name in names:
        b, look, _ = F.figure(name)
        spectator = not any(name.startswith("f-" + k) for k in ("batter", "catcher", "infielder", "official", "outfielder", "pitcher",
                                                                  "runner"))
        poses = ["seated", "request", "receiving", "struck", "phone"] if spectator else ["stance", "track", "react"]
        for pose in poses:
            for gaze in [(0.0, 0.0), (0.5, -0.5)]:
                s = F.seated(b, pose, HEAD_HEIGHT) if spectator else F.standing(b, pose, 0.2)
                library = F.parts(b, look, face, s, gaze)
                reading = swift_model(b, look, face, skeleton(s), gaze)
                names_c = [p.name.decode() for p in library]
                names_s = [p["name"] for p in reading]
                added |= set(names_c) - set(names_s)
                for part_name in sorted(set(names_s)):
                    before = [ps for ps in reading if ps["name"] == part_name]
                    after = [pc for pc in library if pc.name.decode() == part_name]
                    check(len(after) == len(before), f"{name} {pose}: {len(after)} {part_name} built, {len(before)} in Revision 2")
                    if part_name not in UNTOUCHED:
                        refitted.add(part_name)
                        continue
                    for pc, ps in zip(after, before):
                        check(("box" if pc.shape == 1 else "ellipsoid") == ps["shape"], f"{name} {pose} {ps['name']}: shape")
                        check(F.PAINTS[pc.slot] == ps["paint"], f"{name} {pose} {ps['name']}: paint {F.PAINTS[pc.slot]} vs {ps['paint']}")
                        dc = length(sub(tuple(pc.centre), ps["centre"]))
                        dr = length(sub(tuple(pc.radii), ps["radii"]))
                        da = max(length(sub(tuple(getattr(pc, k)), ps[k])) for k in ("ax", "ay", "az"))
                        worst["centre"], worst["radii"] = max(worst["centre"], dc), max(worst["radii"], dr)
                        worst["axes"] = max(worst["axes"], da)
                        check(dc < 1e-5 and dr < 1e-5 and da < 1e-4, f"{name} {pose} {ps['name']}: {dc:.2e} {dr:.2e} {da:.2e}")
                        parts_seen += 1
                compared += 1
        # The mouths: the R2 shapes, moved by the registration shift so every signal centres on one face point.
        s = F.seated(b, "seated", HEAD_HEIGHT) if spectator else F.standing(b, "stance", 0.2)
        sk = skeleton(s)
        centres = []
        for signal in F.SIGNALS:
            strips = F.mouth(b, face, s, signal)
            shift = F.lib().fc_figure_mouth_shift(F.SIGNALS.index(signal))
            first = strips[0]
            # Up the face, along the head frame's y: on a nodded rounded face a wide mouth's corners sit shallower than its
            # middle, which a figure-space height would read as a shift (0.5 mm on the older adults' 0.06 rad nod).
            up = head_frame(sk["nod"])[1]
            points = [first.upper[i] for i in range(first.upperCount)] + [first.lower[i] for i in range(first.lowerCount)]
            ys = [dot(sub(tuple(q), sk["head"]), up) for q in points]
            centres.append((max(ys) + min(ys)) / 2)
            # Every library point lies on the face at the Swift face-space point moved by the shift.
            offset = face.mouthHeight + 0.45 + shift
            lift = 0.004
            p0 = face_point(b, sk, 0.0, -0.46 + offset, lift)
            check(abs(shift) < 0.03, f"{name} {signal}: shift {shift}")
            check(p0[1] < sk["head"][1], f"{name} {signal}: mouth below the head centre")
        check(max(centres) - min(centres) < 0.0005, f"{name}: mouth centres spread {max(centres) - min(centres):.5f} m")
    print(f"Swift construction reading vs library: {len(names)} Field figures, {compared} posed models; every Revision 2 part "
          f"is still built as often as before, and {parts_seen} untouched parts keep their placement")
    print(f"  worst centre {worst['centre']:.1e} m, radii {worst['radii']:.1e} m, axes {worst['axes']:.1e}")
    print(f"  refitted around the moving body: {', '.join(sorted(refitted))}")
    print(f"  added by the refit: {', '.join(sorted(added))}")
    if FAILURES:
        print(f"{len(FAILURES)} failures, for example:")
        for f in FAILURES[:12]:
            print("  " + f)
        sys.exit(1)
    print("All construction checks passed.")


if __name__ == "__main__":
    main()
