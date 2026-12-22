#!/usr/bin/env python3
"""Revision 3, milestone 2: people and seating studies (chapters 21, 23 and 24), drawn from the library's figures.

    python3 -I people_study.py measure                 the chapter 21 measurements for the cast and the trials
    python3 -I people_study.py proportions --out DIR   the compact-adult study sheet (proportions.jpg)

A trial works on a duplicate of an approved figure: the stature stays, the bare head grows to the trial's share, and
every body length shrinks in proportion while breadths, depths and limb thickness keep their size in metres. The
logical targets never move: the seat height is refitted so the head centre stays on its target.
"""

import copy
import ctypes as C
import math
import os
import subprocess
import sys

import cv2
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fcfig as F  # noqa: E402
import review as R  # noqa: E402

sys.path.insert(0, os.path.join(HERE, "..", "..", "Skins"))
import make_skins as S  # noqa: E402  (the studies the packages are generated from)

HEAD_TARGET = 1.4   # StandsParameters.stadium.headHeight: the logical head centre above the row floor
TORSO_TARGET = 0.8  # StandsParameters.stadium.torsoHeight
LENGTHS = ["neck", "torso", "thigh", "shin", "foot", "upperArm", "forearm"]
ATHLETES = ("batter", "catcher", "infielder", "official", "outfielder", "pitcher", "runner")


def v(*a): return np.array(a, dtype=float)
def fmt(a): return " ".join(f"{x:.5f}" for x in a)
def unit(a): n = np.linalg.norm(a); return a / n if n > 1e-9 else v(0, 1, 0)


def names():
    return sorted(n[:-5] for n in os.listdir(F.RECIPES) if n.startswith("f-") and n.endswith("-body.json"))


def is_athlete(name): return any(name.startswith("f-" + k) for k in ATHLETES)


# Each refitted adult's approved Revision 2 study (make_skins.STUDIES); the package now holds its four-head refit.
APPROVED = {"f-adult-cap-body": "adult", "f-adult-hat-body": "adult", "f-adult-panel-body": "adult", "f-adult-scarf-body": "broad-adult",
            "f-older-bald-body": "older-adult", "f-older-specs-body": "older-adult", "f-older-hat-body": "upright-older"}


def approved(name):
    """The approved Revision 2 build a compact adult was refitted from, as a library Build: the duplicate both trials
    start from (chapter 21)."""
    b = S.STUDIES[APPROVED[name]]
    return F.Build(**{k: b[k] for k in F.BUILD_KEYS})


def copy_build(b):
    out = F.Build()
    C.memmove(C.byref(out), C.byref(b), C.sizeof(F.Build))
    return out


def stature(b):
    """Floor to bare crown standing straight, metres: the rig's leg, trunk and neck lengths plus one head."""
    return (b.foot + b.shin + b.thigh + b.torso + b.neck + 1.0) * b.head


def trial(b, heads, shin_shift=0.0):
    """The same stature at `heads` heads (chapter 04's construction variable). Every proportion stays in head units,
    so the shoulders keep their head widths and the limbs their thickness; only the body lengths shrink together to fit
    the stature. `shin_shift` moves that much length, in heads, from thigh to shin, so the soles can still reach the
    floor from the refitted seat."""
    t = copy_build(b)
    s = stature(b)
    t.head = s / heads
    k = (heads - 1) / (s / b.head - 1)
    for key in LENGTHS:
        setattr(t, key, getattr(b, key) * k)
    t.thigh -= shin_shift
    t.shin += shin_shift
    return t


def planted_trial(b, heads):
    """The trial with the least thigh-to-shin shift, in steps of 0.01 head, that keeps the soles planted."""
    face, _ = F.faces()
    for step in range(0, 13):
        t = trial(b, heads, 0.01 * step)
        if F.seated(t, "seated", HEAD_TARGET).planted:
            return t, 0.01 * step
    return trial(b, heads), None


# MARK: Measures (chapter 21's table)

def ray_hits_ellipsoid(origin, direction, p):
    """Whether a ray meets a library ellipsoid part."""
    c, axes, r = v(*p.centre), [v(*p.ax), v(*p.ay), v(*p.az)], v(*p.radii)
    o = np.array([np.dot(origin - c, a) / r[i] for i, a in enumerate(axes)])
    d = np.array([np.dot(direction, a) / r[i] for i, a in enumerate(axes)])
    A, B, Cc = np.dot(d, d), 2 * np.dot(o, d), np.dot(o, o) - 1
    disc = B * B - 4 * A * Cc
    if disc < 0:
        return None
    t = (-B - math.sqrt(disc)) / (2 * A)
    return t if t > 0 else None


def first_hit(origin, direction, parts):
    best = None
    for p in parts:
        t = ray_hits_ellipsoid(origin, direction, p)
        if t is not None and (best is None or t < best[0]):
            best = (t, p.name.decode())
    return best


def surface_points(p, n=36):
    c, axes, r = v(*p.centre), [v(*p.ax), v(*p.ay), v(*p.az)], v(*p.radii)
    us, ws = np.meshgrid(np.linspace(0, math.pi, n), np.linspace(0, 2 * math.pi, n))
    x = np.sin(us) * np.cos(ws) * r[0]
    y = np.cos(us) * r[1]
    z = np.sin(us) * np.sin(ws) * r[2]
    pts = c + np.outer(x.ravel(), axes[0]) + np.outer(y.ravel(), axes[1]) + np.outer(z.ravel(), axes[2])
    return pts


def inside(points, p):
    """Normalised radius of points in an ellipsoid part (below 1 is inside)."""
    c, axes, r = v(*p.centre), [v(*p.ax), v(*p.ay), v(*p.az)], v(*p.radii)
    d = points - c
    q = np.stack([d @ axes[i] / r[i] for i in range(3)], axis=1)
    return np.sqrt((q * q).sum(axis=1))


def clearance(a, b):
    """Smallest gap between two parts' surfaces, metres; negative when they overlap."""
    pa, pb = surface_points(a), surface_points(b)
    if (inside(pa, b) < 1).any() or (inside(pb, a) < 1).any():
        return -1.0
    d = pa[:, None, :] - pb[None, :, :]
    return float(np.sqrt((d * d).sum(axis=2)).min())


def elbow_angle(sk, side):
    s, e, h = v(*sk.shoulders[side]), v(*sk.elbows[side]), v(*sk.hands[side])
    a, b = unit(s - e), unit(h - e)
    return math.degrees(math.acos(max(-1.0, min(1.0, float(np.dot(a, b))))))


def holding_targets(b):
    """PortraitContext.collectibleTarget: the miniature held in front of the chest, a little to the left."""
    h, w = b.head, b.width * b.head
    return F.targets(left=(-0.25 * b.shoulders * w, 0.2 * h + 0.55 * b.torso * h, -(0.35 * b.thigh * h + 0.55 * b.chest * h)))


def measure(b, look, face):
    """Chapter 21's measures for one build, seated on the logical targets."""
    h, w = b.head, b.width * b.head
    out = {"head": h, "stature": stature(b), "heads": stature(b) / h, "shoulderWidths": b.shoulders,
           "shoulders": b.shoulders * w, "arm": (b.upperArm + b.forearm) * h, "leg": (b.thigh + b.shin + b.foot) * h,
           "seat": F.seat_height(b, HEAD_TARGET)}
    rest = F.seated(b, "seated", HEAD_TARGET)
    out["planted"] = bool(rest.planted)
    sole = min(v(*rest.toes[0])[1], v(*rest.ankles[0])[1] - b.foot * h)
    out["soleAboveFloor"] = sole + rest.seatHeight  # floor is at -seatHeight; negative means the sole would sink
    out["kneeForward"] = -float(v(*rest.knees[0])[2])
    # Seat to crown: rays from an ordinary front view through the logical centres meet the head and the torso.
    parts = F.parts(b, look, face, rest)
    head_c = v(*rest.head)
    torso_c = head_c - v(0, HEAD_TARGET - TORSO_TARGET, 0)
    eye = v(0, 0.2, -6.0)
    # The visible head includes the jaw and the nose the refit adds to it.
    for key, point, want in (("headHit", head_c, {"head", "jaw", "nose"}), ("torsoHit", torso_c, {"chest", "belly", "stripe", "side-band"})):
        hit = first_hit(eye + v(point[0], point[1] - 0.2, 0), unit(point - (eye + v(point[0], point[1] - 0.2, 0))), parts)
        out[key] = hit[1] if hit else "miss"
        out[key + "Ok"] = bool(hit and hit[1] in want)
    # Shoulder to grip: the elbow bends in every grip pose and the hand reaches its target.
    bends = {}
    for pose, hands in (("lap", None), ("chest", holding_targets(b)), ("phone", None), ("catch", None), ("ask", None)):
        rig = {"lap": "seated", "chest": "seated", "phone": "phone", "catch": "receiving", "ask": "request"}[pose]
        sk = F.seated(b, rig, HEAD_TARGET, hands=hands)
        side = 0 if pose in ("chest", "catch") else 1
        bends[pose] = 180 - elbow_angle(sk, side)
    out["elbowBend"] = bends
    # Face to collar: the head and jaw clear the chest and the neckline in rest, the phone glance and the flinch.
    gaps = {}
    for rig in ("seated", "phone", "struck"):
        sk = F.seated(b, rig, HEAD_TARGET)
        ps = {}
        for q in F.parts(b, look, face, sk):
            ps.setdefault(q.name.decode(), q)
        gaps[rig] = min(clearance(ps[a], ps[c]) for a in ("head", "jaw") if a in ps for c in ("chest", "collar") if c in ps)
    out["chinGap"] = gaps
    # The sole's underside on the floor where the feet are planted (the floor is at -seatHeight).
    soles = [q for q in F.parts(b, look, face, rest) if q.name == b"sole"]
    if soles:
        out["soleUnderside"] = min(min(pt[1] for pt in surface_points(q)) for q in soles) + rest.seatHeight
    return out


def report_line(name, m):
    bend = " ".join(f"{k} {m['elbowBend'][k]:3.0f}" for k in ("lap", "chest", "phone", "catch", "ask"))
    gap = " ".join(f"{k[:5]} {m['chinGap'][k] * 1000:5.1f}" for k in ("seated", "phone", "struck"))
    return (f"{name:24s} {m['heads']:5.2f} heads  head {m['head'] * 1000:4.0f} mm  stature {m['stature']:5.3f}  shoulders "
            f"{m['shoulders'] * 1000:4.0f} mm ({m['shoulderWidths']:4.2f} hw)  arm {m['arm'] * 1000:4.0f}  leg {m['leg'] * 1000:4.0f}  "
            f"seat {m['seat'] * 1000:4.0f}  {'planted' if m['planted'] else 'hanging'} {m['soleAboveFloor'] * 1000:6.1f}  "
            f"knee {m['kneeForward'] * 1000:4.0f}  aim {m['headHit']}/{m['torsoHit']}  elbow bend {bend}  chin gap mm {gap}"
            + (f"  sole underside {m['soleUnderside'] * 1000:+5.1f} mm" if "soleUnderside" in m else ""))


def cmd_measure():
    face, _ = F.faces()
    rows = []
    for name in names():
        b, look, _ = F.figure(name)
        if is_athlete(name):
            continue
        rows.append(report_line(name[2:-5], measure(b, look, face)))
    # The trials, each on a duplicate of the approved Revision 2 build; the cast above already wears trial A.
    for name in ("f-adult-cap-body", "f-adult-scarf-body", "f-older-specs-body", "f-older-hat-body"):
        _, look, _ = F.figure(name)
        b = approved(name)
        rows.append(report_line(f"{name[2:-5]} approved R2", measure(b, look, face)))
        for heads in (4.0, 3.75):
            rows.append(report_line(f"{name[2:-5]} at {heads:g}", measure(trial(b, heads), look, face)))
            t, shift = planted_trial(b, heads)
            rows.append(report_line(f"  planted (+{shift:.2f} shin)" if shift is not None else "  cannot plant", measure(t, look, face)))
    print("\n".join(rows))


# MARK: Drawing

class Frame:
    def __init__(self, origin, right=v(1, 0, 0), up=v(0, 1, 0), back=v(0, 0, 1)):
        self.o, self.r, self.u, self.b = v(*origin), right, up, back

    def world(self, p): return self.o + self.r * p[0] + self.u * p[1] + self.b * p[2]
    def dir(self, d): return self.r * d[0] + self.u * d[1] + self.b * d[2]


HEAD_PARTS = {"head", "hair", "hair-back", "hair-bun", "ear", "cap", "cap-brim", "hat", "hat-brim", "headband", "glasses", "pupil",
              "nose", "cheek", "jaw", "hair-side", "hair-top", "cap-band", "cap-button"}


def figure_lines(b, look, colours, face, face_colours, frame, sk, signal="happy", gaze=(0.0, 0.0), hide_head=False, grey=False,
                 head_mask=None, radii_scale=1.0, keep=None, look_override=None):
    """A posed figure as renderer primitives. `keep` filters parts by name (the distant version keeps the non-fine ones);
    `look_override` draws another look, such as one with its optional accessory removed."""
    out = []
    look = look_override or look

    def colour(paint):
        name = F.PAINTS[paint]
        rgb = colours.get(name) or face_colours[name]
        if grey:
            g = 0.299 * rgb[0] + 0.587 * rgb[1] + 0.114 * rgb[2]
            rgb = (g, g, g)
        return rgb

    for p in F.parts(b, look, face, sk, gaze):
        name = p.name.decode()
        if hide_head and name in HEAD_PARTS:
            continue
        if keep is not None and not keep(name):
            continue
        c = frame.world(v(*p.centre))
        ax, ay, az = (unit(frame.dir(v(*p.ax))), unit(frame.dir(v(*p.ay))), unit(frame.dir(v(*p.az))))
        kind = "box" if p.shape == 1 else "ellipsoid"
        out.append(f"{kind} {fmt(c)} {fmt(ax)} {fmt(ay)} {fmt(az)} {fmt(v(*p.radii) * radii_scale)} {fmt(colour(p.slot))}")
    if hide_head:
        if head_mask is not None:
            # A plain grey disc stands in for the head, at its centre and size (the masked review of chapter 04).
            hc = frame.world(v(*sk.head))
            out.append(f"ellipsoid {fmt(hc)} 1 0 0 0 1 0 0 0 1 {b.width * b.head / 2:.4f} {b.head / 2:.4f} {b.depth * b.head / 2:.4f} "
                       f"{fmt(head_mask)}")
        return out
    for strip in F.mouth(b, face, sk, signal):
        up = [frame.world(v(*q)) for q in list(strip.upper)[:strip.upperCount]]
        lo = [frame.world(v(*q)) for q in list(strip.lower)[:strip.lowerCount]]
        out.append(f"strip {len(up)} {len(lo)} " + " ".join(fmt(q) for q in up + lo) + " " + fmt(colour(strip.paint)))
    return out


def chair_lines(frame, contact, back=True):
    """A stand-in chair: a pan whose top is the seat contact and a back behind it (the bowl's chairs in miniature)."""
    out = []
    grey = (0.32, 0.36, 0.4)
    pan = frame.world(v(0, -0.03, 0.06))
    out.append(f"box {fmt(pan)} 1 0 0 0 1 0 0 0 1 0.23 0.03 0.22 {fmt(grey)}")
    leg = frame.world(v(0, -(contact + 0.06) / 2 - 0.03, 0.1))
    out.append(f"box {fmt(leg)} 1 0 0 0 1 0 0 0 1 0.05 {max(0.01, (contact - 0.06) / 2):.4f} 0.05 {fmt(grey)}")
    if back:
        b = frame.world(v(0, 0.28, 0.27))
        out.append(f"box {fmt(b)} 1 0 0 0 0.97 0.24 0 -0.24 0.97 0.22 0.27 0.025 {fmt(grey)}")
    return out


def studio(size, camera_line, extra, floor=0.0, ss=2, grey=False):
    lines = [f"size {size[0]} {size[1]}", f"ss {ss}", "sun 0.35 0.8 -0.5", "shadow 0 0 4", "fog 4000",
             "sky 0.86 0.88 0.9 0.94 0.95 0.96", f"plane {floor:.4f} 40 0.78 0.78 0.76", camera_line]
    if grey:
        lines.insert(2, "grey 1")
    return lines + extra


def render(exe, lines, name, outdir):
    os.makedirs(outdir, exist_ok=True)
    path = os.path.join(outdir, name + ".txt")
    out = os.path.join(outdir, name + ".ppm")
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines + [f"out {out}", "render"]) + "\n")
    subprocess.run([exe, path], check=True, stdout=subprocess.DEVNULL)
    return cv2.imread(out)


def ortho(centre, direction, half_height, up=(0, 1, 0)):
    return f"camera ortho {fmt(centre)} {fmt(direction)} {fmt(up)} {half_height:.4f}"


def standing_neutral(b):
    """Standing straight with the arms hanging, a little bent, just outside the hips: for line-ups only."""
    rest = F.standing(b, "track", -0.05)
    h = b.head
    arm = (b.upperArm + b.forearm) * h
    ends = []
    for side in (0, 1):
        sx = -1 if side == 0 else 1
        sh = v(*rest.shoulders[side])
        ends.append(tuple(sh + v(sx * 0.05 * h, -0.93 * arm, -0.06 * h)))
    return F.standing(b, "track", -0.05, hands=F.targets(left=ends[0], right=ends[1]))


def standing_line_up(cast, face, face_colours, spacing=0.75, hide_head=False, turn=0.0, scale_to=None):
    """Figures standing straight side by side on the floor, in order from the viewer's left, facing the camera. With
    `scale_to` each figure is scaled so its bare head is that tall: the same face scale."""
    out, x = [], 0.0
    for b, look, colours in cast:
        sk = standing_neutral(b)
        c, s = math.cos(turn), math.sin(turn)
        k = scale_to / b.head if scale_to else 1.0
        frame = Frame((x, 0, 0), right=v(c, 0, -s) * k, up=v(0, 1, 0) * k, back=v(s, 0, c) * k)
        out += figure_lines(b, look, colours, face, face_colours, frame, sk, hide_head=hide_head, radii_scale=k)
        x -= spacing
    return out


def line_up_camera(count, spacing, size, top=2.0, margin=0.45, side=False):
    """An orthographic camera that fits `count` figures `spacing` apart and `top` metres tall into `size`."""
    width = spacing * (count - 1) + 2 * margin
    half_h = max(top / 2 + 0.12, width / 2 * size[1] / size[0])
    centre = (-spacing * (count - 1) / 2, half_h - 0.06, -6 if not side else 0)
    direction = (0, 0, 1) if not side else (-1, 0, 0)
    return ortho(centre if not side else (6, half_h - 0.06, 0), direction, half_h)


# MARK: The proportion study sheet

def cmd_proportions(outdir):
    exe = R.build_renderer()
    face, face_colours = F.faces()
    # The cast as packaged (its adults wear trial A); the trials start from the approved Revision 2 adult.
    packaged_b, base_look, base_colours = F.figure("f-adult-cap-body")
    base_b = approved("f-adult-cap-body")
    cast_names = ["f-child-bun-body", "f-child-stripe-body", "f-teen-band-body", "f-older-specs-body", "f-adult-scarf-body",
                  "f-adult-cap-body", "f-batter-body"]
    cast = [F.figure(n) for n in cast_names]
    b_build, b_shift = planted_trial(base_b, 3.75)
    trials = [("Approved adult (Revision 2), %.2f heads" % (stature(base_b) / base_b.head), base_b),
              ("Trial A, 4 heads (selected, as packaged)", packaged_b), (f"Trial B, 3.75 heads (+{b_shift:.2f} shin)", b_build)]
    rows = []
    size = (560, 520)
    # 1. The selected cast at true scale, front and profile; a seated adult beside an athlete at the same face scale.
    wide = (1320, 520)
    img = render(exe, studio(wide, line_up_camera(len(cast), 0.75, wide), standing_line_up(cast, face, face_colours)), "m2-cast-front",
                 outdir)
    rows.append([R.label(img, "The selected cast at true scale: younger and older child, teen, older adult, broad adult, adult, athlete",
                         "standing straight on one floor, front")])
    profile = standing_line_up(cast, face, face_colours, spacing=0.75, turn=math.pi / 2)
    img = render(exe, studio((900, 520), line_up_camera(len(cast), 0.75, (900, 520)), profile), "m2-cast-profile", outdir)
    # Chapter 21 compares the seated adult and the athlete at one face scale before changing either: the approved adult.
    adult = F.seated(base_b, "seated", HEAD_TARGET)
    pair = chair_lines(Frame((0, adult.seatHeight, 0)), adult.seatHeight) + figure_lines(
        base_b, base_look, base_colours, face, face_colours, Frame((0, adult.seatHeight, 0)), adult)
    ath_b, ath_look, ath_colours = cast[-1]
    sk = standing_neutral(ath_b)
    ka = base_b.head / ath_b.head
    pair += figure_lines(ath_b, ath_look, ath_colours, face, face_colours, Frame((-0.9, 0, 0), right=v(1, 0, 0) * ka, up=v(0, 1, 0) * ka,
                         back=v(0, 0, 1) * ka), sk, radii_scale=ka)
    img2 = render(exe, studio((420, 520), ortho((-0.45, 1.05, -6), (0, 0, 1), 1.12), pair), "m2-face-scale", outdir)
    rows.append([R.label(img, "The same cast in profile", "faces to the viewer's right"),
                 R.label(img2, "Seated adult and athlete at the same face scale", "before changing either: athlete scaled to the adult's head")])
    # 2. Trials at true scale beside the children and the athlete, then with every head hidden.
    group = [cast[0], cast[1]] + [(b, base_look, base_colours) for _, b in trials] + [cast[-1]]
    for hide in (False, True):
        lines = standing_line_up(group, face, face_colours, hide_head=hide)
        img = render(exe, studio(wide, line_up_camera(len(group), 0.75, wide), lines), f"m2-trials-{'hidden' if hide else 'front'}", outdir)
        title = "Heads hidden: shoulder breadth, reach and leg support alone" if hide else \
            "Younger child, older child, approved adult 4.58 (Revision 2), trial A 4.0 (selected), trial B 3.75, athlete"
        rows.append([R.label(img, title, "the three adults share one stature; every proportion but length stays in head units")])
    # 3. Seated on the logical targets, in profile, with the head and torso aim points.
    seated = []
    for title, b in trials:
        sk = F.seated(b, "seated", HEAD_TARGET)
        frame = Frame((0, sk.seatHeight, 0))
        lines = chair_lines(frame, sk.seatHeight) + figure_lines(b, base_look, base_colours, face, face_colours, frame, sk)
        head = frame.world(v(*sk.head))
        torso = head - v(0, HEAD_TARGET - TORSO_TARGET, 0)
        for point, colour in ((head, (0.95, 0.2, 0.2)), (torso, (0.2, 0.45, 0.95))):
            lines.append(f"marker {point[0]:.4f} {point[1]:.4f} {point[2] - 0.32:.4f} 0.03 {fmt(colour)}")
        img = render(exe, studio(size, ortho((0, 0.85, 0), (-1, 0, 0), 0.95), lines), f"m2-seated-{len(seated)}", outdir)
        m = measure(b, base_look, face)
        seated.append(R.label(img, title + f": seat {m['seat'] * 1000:.0f} mm, {'feet planted' if m['planted'] else 'feet hanging'}",
                              f"aim points: head (red) on {m['headHit']}, torso (blue) on {m['torsoHit']}"))
    rows.append(seated)
    # 4. Grips: lap, chest hold, phone and catch for each trial, front three-quarter.
    for title, b in trials:
        poses = []
        for pose, rig, hands in (("lap", "seated", None), ("chest hold", "seated", holding_targets(b)), ("phone", "phone", None),
                                 ("catch", "receiving", None)):
            sk = F.seated(b, rig, HEAD_TARGET, hands=hands)
            frame = Frame((0, sk.seatHeight, 0))
            lines = chair_lines(frame, sk.seatHeight) + figure_lines(b, base_look, base_colours, face, face_colours, frame, sk)
            cam = f"camera persp {fmt(v(-1.9, 1.35, -2.6))} {fmt(v(0, 0.95, 0))} 34"
            img = render(exe, studio((300, 340), cam, lines), f"m2-grip-{title[:7].strip().replace(' ', '')}-{pose.replace(' ', '')}", outdir)
            side = 0 if pose in ("chest hold", "catch") else 1
            poses.append(R.label(img, f"{title.split(',')[0]}: {pose}", f"elbow bend {180 - elbow_angle(sk, side):.0f} degrees"))
        rows.append(poses)
    path = os.path.join(outdir, "proportions.jpg")
    print(R.sheet_rows(rows, "Revision 3, chapter 21: the compact adult study (one approved adult, two trials at the same stature)", path))


if __name__ == "__main__":
    args = sys.argv[1:]
    outdir = args[args.index("--out") + 1] if "--out" in args else "/tmp/fc-review/m2"
    if args and args[0] == "measure":
        cmd_measure()
    elif args and args[0] == "proportions":
        cmd_proportions(outdir)
    else:
        print(__doc__)
