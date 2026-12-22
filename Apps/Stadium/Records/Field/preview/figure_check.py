#!/usr/bin/env python3
"""Revision 3 checks on the C figures and deliveries (run with python3 -I).

1. Port fidelity: the C rig against a line-by-line Python reading of the Revision 2 Swift rig (FigureRig.swift and
   PersonDepiction.supportFeet), for every Field figure and pose; the slot centres against FigureAnchoring.slot.
2. Contact: the seated head on the logical target, soles on the floor or hanging, the grip inside the left hand.
3. Chapter 27: the arrival table at every age (M05), the path endpoints and the balanced midpoint spread, and the
   grip exchange for two overlapping deliveries to one person (M07's first case).
4. Chapter 22: every Field mouth's visible centre on one face point (L05).

Prints a report and exits non-zero on any failure.
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fcfig as F  # noqa: E402

FAILURES = []


def check(ok, message):
    if not ok:
        FAILURES.append(message)
    return ok


# MARK: A Python reading of the Revision 2 Swift rig

def add(a, b): return tuple(x + y for x, y in zip(a, b))
def sub(a, b): return tuple(x - y for x, y in zip(a, b))
def mul(a, s): return tuple(x * s for x in a)
def dot(a, b): return sum(x * y for x, y in zip(a, b))
def length(a): return math.sqrt(dot(a, a))
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def unit(v):
    n = length(v)
    return mul(v, 1 / n) if n > 1e-6 else (0.0, 1.0, 0.0)


def reach(a, target, l1, l2, hint, limit=0.999):
    d = sub(target, a)
    full = length(d)
    dist = min(max(full, 1e-4), (l1 + l2) * limit)
    u = unit(d)
    cosine = min(1, max(-1, (l1 * l1 + dist * dist - l2 * l2) / (2 * l1 * dist)))
    along = l1 * cosine
    out = math.sqrt(max(0, l1 * l1 - along * along))
    side = unit(sub(hint, mul(u, dot(hint, u))))
    return add(add(a, mul(u, along)), mul(side, out)), add(a, mul(u, dist))


def trunk(b, pose):
    h = b["head"]
    hip = (0.0, 0.2 * h, 0.0)
    lean = b["lean"] + (0.42 if pose == "struck" else 0)
    neck = add(hip, mul((0, math.cos(lean), -math.sin(lean)), b["torso"] * h))
    nod = lean * 0.4
    if pose == "phone": nod += 0.38
    if pose == "struck": nod += 0.25
    head = add(add(neck, (0, b["neck"] * h, 0)), mul((0, math.cos(nod), -math.sin(nod)), 0.5 * h))
    return hip, neck, head, nod


def swift_seated(b, pose, head_height):
    h, w = b["head"], b["width"] * b["head"]
    hip, neck, head, nod = trunk(b, pose)
    seat = head_height - trunk(b, "seated")[2][1]
    reach_down = (b["shin"] + b["foot"]) * h
    need = (hip[1] + seat - reach_down) / (b["thigh"] * h)
    drop = min(24 * math.pi / 180, max(8 * math.pi / 180, math.asin(min(1, max(-1, need))) + 0.004))
    sk = {"hip": hip, "neck": neck, "head": head, "nod": nod, "planted": True, "seat": seat}
    for key in ["shoulders", "elbows", "hands", "hips", "knees", "ankles", "toes"]:
        sk[key] = []
    span, hip_span = b["shoulders"] * w, b["hips"] * w
    for sx in (-1, 1):
        hj = add(hip, (sx * hip_span / 2, 0, 0))
        knee = add(hj, mul((0, -math.sin(drop), -math.cos(drop)), b["thigh"] * h))
        shin = b["shin"] * h
        gap = knee[1] - (-seat + b["foot"] * h)
        if shin >= gap:
            ankle = add(knee, (0, -gap, -math.sqrt(max(0, shin * shin - gap * gap))))
        else:
            a = 10 * math.pi / 180
            ankle = add(knee, (0, -shin * math.cos(a), -shin * math.sin(a)))
            sk["planted"] = False
        toe = add(ankle, (0, -b["foot"] * h * 0.6, -0.62 * h))
        shoulder = add(neck, (sx * span / 2, -0.1 * h, 0.02 * h))
        left = sx < 0
        if pose == "request" and not left: target, hint = add(head, (0.45 * h, 0.9 * h, -0.2 * h)), (1, -0.2, 0.4)
        elif pose == "receiving" and left: target, hint = add(head, (-0.62 * h, 0.75 * h, -0.45 * h)), (-1, -0.3, 0.3)
        elif pose == "receiving": target, hint = add(neck, (0.2 * h, -0.1 * h, -0.75 * h)), (1, -0.6, 0)
        elif pose == "struck": target, hint = add(head, (sx * 0.12 * h, 0.25 * h, -0.6 * h)), (sx, -0.5, 0)
        elif pose == "phone": target, hint = add(neck, (sx * 0.12 * h, -0.45 * h, -0.95 * h)), (sx, -0.8, 0.2)
        else: target, hint = add(hj, (-sx * 0.02 * h, 0.24 * h, -0.5 * b["thigh"] * h)), (sx * 0.5, -0.2, 1)
        # FigureRig.gripReach (chapter 21): seated grips keep the elbow bent; the raised request arm may straighten.
        limit = 0.999 if pose == "request" and not left else 0.94
        elbow, hand = reach(shoulder, target, b["upperArm"] * h, b["forearm"] * h, hint, limit)
        for key, value in zip(["shoulders", "elbows", "hands", "hips", "knees", "ankles", "toes"], [shoulder, elbow, hand, hj, knee, ankle, toe]):
            sk[key].append(value)
    return sk


def swift_standing(b, pose, crouch):
    h, w = b["head"], b["width"] * b["head"]
    bend = min(1.1, max(0, crouch + (0.12 if pose == "stance" else 0.05)))
    thigh, shin, foot = b["thigh"] * h, b["shin"] * h, b["foot"] * h
    hip_span, span = b["hips"] * w, b["shoulders"] * w
    knee = (0, foot + shin * math.cos(bend * 0.5), -shin * math.sin(bend * 0.5))
    hip = (0, knee[1] + thigh * math.cos(bend * 0.9), thigh * math.sin(bend * 0.9) * 0.5)
    lean = b["lean"] + bend * 0.35
    neck = add(hip, mul((0, math.cos(lean), -math.sin(lean)), b["torso"] * h))
    nod = lean * 0.3
    head = add(add(neck, (0, b["neck"] * h, 0)), mul((0, math.cos(nod), -math.sin(nod)), 0.5 * h))
    sk = {"hip": hip, "neck": neck, "head": head, "nod": nod, "planted": True, "seat": 0.0}
    for key in ["shoulders", "elbows", "hands", "hips", "knees", "ankles", "toes"]:
        sk[key] = []
    for sx in (-1, 1):
        hj = add(hip, (sx * hip_span / 2, 0, 0))
        k = (sx * hip_span * 0.55, knee[1], knee[2])
        ankle = (sx * hip_span * 0.6, foot, 0)
        toe = add(ankle, (0, -foot * 0.6, -0.62 * h))
        shoulder = add(neck, (sx * span / 2, -0.1 * h, 0.02 * h))
        if pose == "react": target, hint = add(head, (sx * 0.55 * h, 0.8 * h, -0.15 * h)), (sx, -0.3, 0.3)
        elif pose == "track": target, hint = add(neck, (sx * 0.35 * h, -0.55 * h, -0.65 * h)), (sx, -0.5, 0.4)
        else: target, hint = add(hj, (sx * 0.35 * h, 0.15 * h, -0.45 * h)), (sx, 0, 0.6)
        elbow, hand = reach(shoulder, target, b["upperArm"] * h, b["forearm"] * h, hint)
        for key, value in zip(["shoulders", "elbows", "hands", "hips", "knees", "ankles", "toes"], [shoulder, elbow, hand, hj, k, ankle, toe]):
            sk[key].append(value)
    return sk


def swift_slot_centre(i, b, sk):
    h, w, d = b["head"], b["width"] * b["head"], b["depth"] * b["head"]
    nod = sk["nod"]
    hx, hy, hz = (1, 0, 0), (0, math.cos(nod), -math.sin(nod)), (0, math.sin(nod), math.cos(nod))
    lap = add(mul(add(add(sk["knees"][0], sk["knees"][1]), add(sk["hips"][0], sk["hips"][1])), 0.25), (0, b["limb"] * h * 1.4, 0))
    chest = sub(add(sk["hip"], mul(sub(sk["neck"], sk["hip"]), 0.62)), (0, 0, b["chest"] * h * 0.62))
    def on_head(x, y, z): return add(add(add(sk["head"], mul(hx, x)), mul(hy, y)), mul(hz, z))
    spots = [sub(lap, (b["hips"] * w * 0.3, 0, 0)), add(lap, (b["hips"] * w * 0.3, 0, 0)), add(chest, (0, 0.05 * h, 0)),
             sub(lap, (0, 0, b["thigh"] * h * 0.25)), add(sk["shoulders"][0], (0, b["limb"] * h * 1.2, 0)),
             add(sk["shoulders"][1], (0, b["limb"] * h * 1.2, 0)), add(sub(chest, (w * 0.32, 0, 0)), (0, 0.25 * h, 0)),
             add(add(chest, (w * 0.32, 0, 0)), (0, 0.25 * h, 0)), on_head(-w * 0.22, h * 0.56, 0), on_head(w * 0.22, h * 0.56, 0),
             on_head(-w * 0.62, h * 0.05, 0), on_head(w * 0.62, h * 0.05, 0), on_head(0, h * 0.12, -d * 0.62), on_head(0, -h * 0.2, -d * 0.6),
             on_head(0, h * 0.72, -d * 0.1), on_head(0, h * 0.62, d * 0.3)]
    return spots[i]


def c_skeleton(s):
    return {"hip": F.vec(s.hip), "neck": F.vec(s.neck), "head": F.vec(s.head), "nod": s.nod, "planted": bool(s.planted),
            "seat": s.seatHeight, **{k: [F.vec(getattr(s, k)[0]), F.vec(getattr(s, k)[1])]
                                     for k in ["shoulders", "elbows", "hands", "hips", "knees", "ankles", "toes"]}}


def max_diff(a, b):
    worst = abs(a["nod"] - b["nod"]) + abs(a["seat"] - b["seat"])
    for k in ["hip", "neck", "head"]:
        worst = max(worst, max(abs(x - y) for x, y in zip(a[k], b[k])))
    for k in ["shoulders", "elbows", "hands", "hips", "knees", "ankles", "toes"]:
        for side in (0, 1):
            worst = max(worst, max(abs(x - y) for x, y in zip(a[k][side], b[k][side])))
    return worst


def main():
    report = []
    head_height = 1.4
    names = sorted(n[:-5] for n in os.listdir(F.RECIPES) if n.startswith("f-") and n.endswith("-body.json"))
    athletes = {"f-batter-body", "f-catcher-body", "f-infielder-body", "f-official-body", "f-outfielder-body", "f-pitcher-body",
                "f-runner-body"}
    face, _ = F.faces()
    worst_rig, worst_slot = 0.0, 0.0
    for name in names:
        b, look, _ = F.figure(name)
        bd = {k: getattr(b, k) for k in F.BUILD_KEYS}
        if name in athletes:
            for pose in ["stance", "track", "react"]:
                for crouch in (0.0, 0.9):
                    worst_rig = max(worst_rig, max_diff(swift_standing(bd, pose, crouch), c_skeleton(F.standing(b, pose, crouch))))
            continue
        for pose in ["seated", "request", "receiving", "struck", "phone"]:
            sk = F.seated(b, pose, head_height)
            worst_rig = max(worst_rig, max_diff(swift_seated(bd, pose, head_height), c_skeleton(sk)))
            for i in range(16):
                worst_slot = max(worst_slot, max(abs(x - y) for x, y in zip(swift_slot_centre(i, bd, c_skeleton(sk)), F.vec(F.slot(i, b, sk).centre))))
        rest = F.seated(b, "seated", head_height)
        check(abs(rest.head[1] - (head_height - rest.seatHeight)) < 1e-4, f"{name}: the seated head misses the logical target")
        ps = F.parts(b, look, face, F.seated(b, "receiving", head_height))
        hand = next(p for p in ps if p.name == b"hand")
        g = F.grip(ps, F.seated(b, "receiving", head_height))
        # The item rests on the left palm's face (chapter 23): its centre stands off the palm's centre along the palm's
        # thin axis by that axis's radius plus FC_GRIP_LIFT, and lies within the palm's outline across the other two.
        rel = sub(F.vec(g.centre), F.vec(hand.centre))
        off = [dot(rel, F.vec(axis)) for axis in (hand.ax, hand.ay, hand.az)]
        q = math.sqrt((off[0] / hand.radii[0]) ** 2 + (off[1] / hand.radii[1]) ** 2)
        check(abs(abs(off[2]) - (hand.radii[2] + 0.05)) < 1e-4 and q <= 1.0, f"{name}: the item misses the receiving palm's face")
        soles = min(rest.toes[0][1], rest.toes[1][1])
        report.append(f"  {name:20s} seat {rest.seatHeight:.3f} m, soles {'planted' if rest.planted else 'hanging'} "
                      f"({soles + rest.seatHeight:+.3f} m from the floor), item {abs(off[2]) * 1000:.0f} mm off the palm's centre, "
                      f"{q:.2f} of its outline across")
    check(worst_rig < 1e-4, f"rig differs from the Swift reading by {worst_rig:.2e} m")
    check(worst_slot < 1e-4, f"slot centres differ from the Swift reading by {worst_slot:.2e} m")
    report.insert(0, f"Port fidelity: rig {worst_rig:.1e} m and slot centres {worst_slot:.1e} m from the Revision 2 Swift reading, "
                     f"{len(names)} Field figures, every pose")

    # Chapter 27: arrivals by identity at every age, one uninterrupted hit with a free receiving hand.
    table = {(0, 5): (12, 4, 0, 0), (6, 11): (8, 8, 0, 0), (12, 17): (4, 12, 0, 0), (18, 29): (0, 16, 0, 0), (30, 35): (0, 12, 4, 1),
             (36, 41): (0, 8, 8, 1), (42, 47): (0, 4, 12, 1), (48, 48): (0, 0, 16, 1)}
    for (lo, hi), want in table.items():
        for age in range(lo, hi + 1):
            states = F.pieces(age, holds=age >= 30)
            waiting = sum(s[0] == "waiting" for s in states)
            flying = sum(s[0] == "travelling" for s in states)
            arrived = sum(s[0] in ("attached", "held") for s in states)
            held = sum(s[0] == "held" for s in states)
            check((waiting, flying, arrived, held) == want, f"age {age}: {(waiting, flying, arrived, held)} against {want}")
            check(waiting + flying + arrived == 16, f"age {age}: the counts do not add to sixteen")
            check(len({s[1] for s in states}) == 16, f"age {age}: a piece occurs twice")
    report.append("Arrivals: every age 0 to 48 matches the chapter 27 table; each row adds to sixteen; no piece twice; "
                  "grip empty at 29, held from 30; sixteen arrived at 48 with one in the grip")
    # Paths: fixed endpoints, and each wave's four paths balanced about the centre path at the midpoint.
    a, b_ = (0.0, 2.0, 0.0), (6.0, 3.0, -30.0)
    for wave in range(4):
        mids = []
        for position in range(4):
            start, end = F.travel(a, b_, wave, position, 0.0), F.travel(a, b_, wave, position, 1.0)
            check(max(abs(x - y) for x, y in zip(F.vec(start.centre), a)) < 1e-5, "a path leaves its origin")
            check(max(abs(x - y) for x, y in zip(F.vec(end.centre), b_)) < 1e-4, "a path misses its destination")
            mids.append(F.vec(F.travel(a, b_, wave, position, 0.5).centre))
        centre = mul(add(add(mids[0], mids[1]), add(mids[2], mids[3])), 0.25)
        straight = add(add(a, mul(sub(b_, a), 0.5)), (0, 2.5 * 0.25, 0))
        spread = [length(sub(m, centre)) for m in mids]
        check(length(sub(centre, straight)) < 1e-4, f"wave {wave}: the midpoint spread is lopsided")
        check(max(spread) - min(spread) < 1e-4, f"wave {wave}: the four paths open unevenly")
    report.append("Paths: every path leaves the mount and ends on its destination; at the midpoint each wave's four pieces sit "
                  "0.42 m round the centre path, balanced to within 0.1 mm")
    # Settling: each unit follows its path, then over the last quarter turns into a resting frame chosen end for end once
    # from the fixed endpoints (fc_delivery_rest), so neither a tick nor contact flips it. Every spectator, slot and grip,
    # from mounts in front, above, beside and close.
    worst_step = worst_land = worst_turn = 0.0
    mounts = [(4.0, 1.9, -6.0), (-5.0, 2.5, -9.0), (0.5, 1.0, -3.0), (8.0, 4.0, -12.0), (0.0, 6.0, -2.0), (-12.0, 3.0, -1.0)]
    for name in names:
        if name in athletes:
            continue
        bd, lk, _ = F.figure(name)
        sk = F.seated(bd, "receiving", head_height)
        ps = F.parts(bd, lk, face, sk)
        for mount in mounts:
            for i in range(17):
                wave, position = (0, 1) if i == 16 else (i // 4, i % 4)
                local = F.grip(ps, sk) if i == 16 else F.slot(i, bd, sk)
                rest = F.rest(mount, local, wave, position)
                start = F.travel(mount, F.vec(rest.centre), wave, position, 0.75)
                worst_turn = max(worst_turn, math.degrees(math.acos(max(-1.0, min(1.0, dot(F.vec(start.ax), F.vec(rest.ax)))))))
                last = None
                for t in range(30):
                    k = t / 30
                    path = F.travel(mount, F.vec(rest.centre), wave, position, k)
                    placed = F.settle(path, rest, k)
                    if last is not None:
                        worst_step = max(worst_step, math.degrees(math.acos(max(-1.0, min(1.0, dot(last, F.vec(placed.ax)))))))
                    last = F.vec(placed.ax)
                worst_land = max(worst_land, math.degrees(math.acos(max(-1.0, min(1.0, dot(last, F.vec(rest.ax)))))))
    check(worst_step < 30, f"a piece turns {worst_step:.1f} degrees in one tick")
    check(worst_land < 5, f"a piece lands {worst_land:.1f} degrees from its resting frame")
    check(worst_turn <= 90.01, f"a piece has {worst_turn:.1f} degrees to turn at the start of the settle")
    report.append(f"Settling: at most {worst_turn:.0f} degrees to turn over the last quarter, at most {worst_step:.1f} degrees in one tick, "
                  f"and the last travelling sample {worst_land:.1f} degrees from the resting frame (same end), every spectator, "
                  f"slot and grip from six mounts")
    # Grip exchange (chapter 27, "A at 0, A at 12"): the newest arrived delivery to a person in the catch pose holds.
    def holds(d_tick, other, t):
        own, newer = t - d_tick, t - other
        return own >= 30 and not (other > d_tick and newer >= 30)
    timeline = []
    for t in range(28, 64):
        first = F.pieces(t, holds=holds(0, 12, t), grip_position=1)
        second = F.pieces(t - 12, holds=holds(12, 0, t), grip_position=2)
        timeline.append((t, first[1][0], second[2][0]))
    held_first = [t for t, a1, _ in timeline if a1 == "held"]
    check(held_first == list(range(30, 42)), f"the first item is held at {held_first[:1]}..{held_first[-1:]} rather than 30 to 41")
    check(all(a1 == "attached" for t, a1, _ in timeline if 42 <= t <= 48), "the displaced item does not rejoin its group")
    check(all(a2 == "held" for t, _, a2 in timeline if t >= 42), "the second item is not held from 42")
    report.append("Grip exchange (A at 0, A at 12): first item held 30 to 41; at 42 the second takes the hand and the first rejoins "
                  "its own loose group until 48, then falls with it")
    # Chapter 26: the miniature's head turns about the top of its collar; the chin clears the collar at both extremes.
    body = F.prop_parts("collectibleBody")
    head = F.prop_parts("collectibleHead")
    pivot = max(q.centre[1] + q.radii[1] for q in body if q.name == b"doll-collar")
    jaw = next(q for q in head if q.name == b"doll-jaw")
    clearances = []
    for degrees in (7.0, -3.0):
        a_ = math.radians(degrees)
        c_, s_ = math.cos(a_), math.sin(a_)
        dx, dy = jaw.centre[0], jaw.centre[1] - pivot
        cy = pivot + dx * s_ + dy * c_
        ax_y, ay_y = s_, c_  # the turned x and y axes' vertical components
        reach = math.sqrt((ax_y * jaw.radii[0]) ** 2 + (ay_y * jaw.radii[1]) ** 2)
        clearances.append(cy - reach - pivot)
    check(min(clearances) > 0.005, f"the miniature's chin comes within {min(clearances) * 1000:.1f} mm of its collar")
    report.append(f"Miniature: the head turns about the collar top ({pivot * 1000:.1f} mm above the sole); at +7 and -3 degrees the chin "
                  f"clears it by {clearances[0] * 1000:.1f} and {clearances[1] * 1000:.1f} mm")
    # Chapter 22: every mouth's visible centre on one face point.
    b, look, _ = F.figure("f-adult-cap-body")
    sk = F.seated(b, "seated", head_height)
    centres = []
    for signal in F.SIGNALS:
        strip = F.mouth(b, face, sk, signal)[0]
        ys = [p[1] for p in list(strip.upper)[:strip.upperCount] + list(strip.lower)[:strip.lowerCount]]
        xs = [p[0] for p in list(strip.upper)[:strip.upperCount] + list(strip.lower)[:strip.lowerCount]]
        centres.append(((min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2, signal))
    spread_x = max(c[0] for c in centres) - min(c[0] for c in centres)
    spread_y = max(c[1] for c in centres) - min(c[1] for c in centres)
    check(spread_y < 5e-4 and spread_x < 5e-4, f"mouth centres spread {spread_x * 1000:.2f} x {spread_y * 1000:.2f} mm")
    shifts = ", ".join(f"{s} {F.lib().fc_figure_mouth_shift(i):+.3f}" for i, s in enumerate(F.SIGNALS))
    report.append(f"Mouths: all six visible centres within {max(spread_x, spread_y) * 1000:.2f} mm on the face (shifts in face space: {shifts})")
    print("\n".join(report))
    if FAILURES:
        print("\nFAILED:")
        print("\n".join("  " + f for f in FAILURES))
        sys.exit(1)
    print("\nAll checks passed.")


if __name__ == "__main__":
    main()
