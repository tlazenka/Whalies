#!/usr/bin/env python3
"""Revision 3, milestone 2: review sheets and checks for the refitted Field people (chapters 21 and 23).

    python3 -I garment_study.py check                 the construction checks, printed (check.txt in the reviews)
    python3 -I garment_study.py SHEET --out DIR       one sheet: heads, bodies, seated, sleeves, grips, kits, sweep,
                                                      masked or distance; "all" makes every sheet

Every figure is the library's own construction (fcfig: the C the app links), posed by the library's rig on the app's
own targets: the phone visitor's hands on the hold PortraitContext.depiction still gives them, the miniature at
PortraitContext.collectibleTarget, the delivered item in the library's grip, the batter's palms on the handle
(FieldCast.batGrip) and the glove at the fielding wrist (FieldCast.glove). Props come from the library's prop builders
in the package's colours.
"""

import json
import math
import os
import random
import sys

import cv2
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fcfig as F  # noqa: E402
import people_study as P  # noqa: E402
import review as R  # noqa: E402

T = P.HEAD_TARGET
v, fmt, unit = P.v, P.fmt, P.unit
SPECTATORS = [n for n in P.names() if not P.is_athlete(n)]
ATHLETES = [n for n in P.names() if P.is_athlete(n)]
PHONE_TILT = 0.6               # RideRig.phoneTilt
BAT_UNIT = 0.84 / 181.5        # FieldCast.batUnit
BAT_DIRECTION = unit(v(0.25, 0.9, 0.45))
POSE_NAMES = {"seated": "rest", "phone": "phone", "request": "reach (ask)", "receiving": "receipt (catch)", "holding": "miniature",
              "stance": "stance", "track": "track", "react": "react"}


# MARK: Props and their package colours

_COLOURS = {}


def package_colours(recipe):
    if recipe not in _COLOURS:
        _COLOURS[recipe] = F.recipe(recipe)["parameters"].get("colors", {})
    return _COLOURS[recipe]


def prop_colour(recipe, part):
    """FieldGeometry.propParts: the slot's name in the prop's own recipe, then the hot dog's and the home team's."""
    import ctypes as C
    F.lib().fc_slot_name.restype = C.c_char_p
    F.lib().fc_slot_name.argtypes = [C.c_int]
    name = (F.lib().fc_slot_name(part.slot) or b"").decode()
    for r in (recipe, "field-hot-dog", "field-home"):
        if name in package_colours(r):
            return tuple(package_colours(r)[name])
    return F.slot_colour(part.slot)


def prop(name, unit_m=None):
    values = {"prop.detail": 0, "collectible.lit": 0, "prop.rings": 8, "prop.segments": 14}
    if unit_m is not None:
        values["prop.unit"] = unit_m
    return F.prop_parts(name, values)


def placed(parts, recipe, origin, ax, ay, az, frame, grey=False):
    """Prop parts in a figure-local placement, carried into the world by `frame`."""
    out = []
    for p in parts:
        c = origin + ax * p.centre[0] + ay * p.centre[1] + az * p.centre[2]
        axes = [ax * w[0] + ay * w[1] + az * w[2] for w in (p.ax, p.ay, p.az)]
        rgb = prop_colour(recipe, p)
        if grey:
            g = 0.299 * rgb[0] + 0.587 * rgb[1] + 0.114 * rgb[2]
            rgb = (g, g, g)
        kind = "box" if p.shape == 1 else "ellipsoid"
        out.append(f"{kind} {fmt(frame.world(c))} {fmt(unit(frame.dir(axes[0])))} {fmt(unit(frame.dir(axes[1])))} "
                   f"{fmt(unit(frame.dir(axes[2])))} {fmt(v(*p.radii))} {fmt(rgb)}")
    return out


def turn_about(vec, axis, a):
    """RideRig.turn: Rodrigues rotation about a unit axis."""
    k = unit(axis)
    return vec * math.cos(a) + np.cross(k, vec) * math.sin(a) + k * np.dot(k, vec) * (1 - math.cos(a))


# MARK: Poses on the app's targets

FIELD_PHONE_SPREAD = 0.2  # PortraitContext.fieldPhoneSpread: Field wrists this many head heights either side of the hold


def phone_hold(b):
    """RideRig.phoneInHand from the legacy fan pose, in figure-local space: the hold 0.32 m ahead of and 0.16 m above the
    logical torso point, Field's wrists 0.2 head heights either side of it and 0.05 m lower, so the palms take the phone's
    edges (PortraitContext.depiction)."""
    rest = F.seated(b, "seated", T)
    phone = v(rest.head[0], P.TORSO_TARGET - rest.seatHeight + 0.16, rest.head[2] - 0.32)
    side, up, back = v(1, 0, 0), v(0, 1, 0), v(0, 0, 1)
    ay = turn_about(up, side, -PHONE_TILT)
    az = turn_about(back, side, -PHONE_TILT)
    spread = FIELD_PHONE_SPREAD * b.head
    return phone, (side, ay, az), F.targets(left=tuple(phone - side * spread - up * 0.05), right=tuple(phone + side * spread - up * 0.05))


def seated_pose(b, pose):
    """The skeleton for a spectator pose and what the hands hold: ('phone', centre, axes), ('item', placement) or
    ('miniature',) for the props drawn with it. The phone visitor's hands reach for the legacy hold and the phone lies
    on the palms where they arrive (FigureAnchoring.phoneHold)."""
    if pose == "phone":
        _, _, targets = phone_hold(b)
        return F.seated(b, "phone", T, hands=targets), ("phone-on-palms",)
    if pose == "holding":
        return F.seated(b, "seated", T, hands=P.holding_targets(b)), ("miniature",)
    sk = F.seated(b, pose, T)
    return sk, (("item",) if pose == "receiving" else None)


def bat_targets(b, pose, crouch):
    """FieldCast.batGrip: both palms on the handle 25 study units apart in front of the rear shoulder."""
    sk = F.standing(b, pose, crouch)
    h = b.head
    mid = v(*sk.shoulders[1]) + v(-0.16 * h, -0.32 * h, -0.58 * h)
    lower = mid - BAT_DIRECTION * (12.5 * BAT_UNIT)
    upper = mid + BAT_DIRECTION * (12.5 * BAT_UNIT)
    left = lower - unit(lower - v(*sk.shoulders[0])) * (0.14 * h)
    right = upper - unit(upper - v(*sk.shoulders[1])) * (0.14 * h)
    return F.targets(left=tuple(left), right=tuple(right))


def standing_pose(name, b, pose, crouch=0.2):
    hands = bat_targets(b, pose, crouch) if name.startswith("f-batter") else None
    return F.standing(b, pose, crouch, hands=hands)


def palms(parts):
    return [p for p in parts if p.name == b"hand"]


def held_lines(name, b, look, face, sk, held, frame, grey=False):
    """The props a pose holds, placed as the app places them."""
    if not held:
        return []
    parts = F.parts(b, look, face, sk)
    if held[0] == "phone":
        _, centre, (ax, ay, az) = held
        return placed(prop("phone"), "field-phone", centre, ax, ay, az, frame, grey)
    if held[0] == "phone-on-palms":
        hold = F.phone_hold(parts)
        return placed(prop("phone"), "field-phone", v(*hold.centre), v(*hold.ax), v(*hold.ay), v(*hold.az), frame, grey)
    if held[0] == "item":
        g = F.grip(parts, sk)
        return placed(prop("hotDog"), "field-hot-dog", v(*g.centre), v(*g.ax), v(*g.ay), v(*g.az), frame, grey)
    if held[0] == "miniature":
        # PortraitContext.collectibleBase: the pedestal on the holding palm, upright in the person's frame.
        base = v(*palms(parts)[0].centre) + v(0, 0.025, 0)
        return placed(list(prop("collectibleBody")) + list(prop("collectibleHead")), "field-collectible", base, v(1, 0, 0),
                      v(0, 1, 0), v(0, 0, 1), frame, grey)
    return []


def equipment_lines(name, b, look, face, sk, frame, grey=False, flip=True):
    """FieldCast.equipment for the constructed props: the bat through both palms, the glove at the fielding wrist."""
    parts = F.parts(b, look, face, sk)
    hands = palms(parts)
    if name.startswith("f-batter"):
        lower, upper = v(*hands[0].centre), v(*hands[-1].centre)
        span = upper - lower
        along = unit(span) if np.linalg.norm(span) > 0.02 else BAT_DIRECTION
        knob = (lower + upper) / 2 - along * (28.5 * BAT_UNIT)
        ref = v(0, 0, 1) if abs(along[2]) < 0.9 else v(1, 0, 0)
        x = unit(np.cross(along, ref))
        z = np.cross(x, along)
        return placed(prop("bat", BAT_UNIT), "field-bat", knob, x, along, z, frame, grey)
    if name.startswith(("f-official", "f-runner")):
        return []
    h = hands[0]
    x, y, z = v(*h.ax), v(*h.ay), v(*h.az)
    if flip and z[2] > 0:
        # FieldCast.gloveFrame: half a turn about the hand when the pocket would open toward the wearer (Revision 3).
        x, z = -x, -z
    return placed(prop("glove", 0.4 * b.head / 43), "field-glove", v(*sk.hands[0]), x, y, z, frame, grey)


# MARK: Scenes

def frame_at(x=0.0, y=0.0, z=0.0, turn=0.0, k=1.0):
    c, s = math.cos(turn), math.sin(turn)
    return P.Frame((x, y, z), right=v(c, 0, -s) * k, up=v(0, 1, 0) * k, back=v(s, 0, c) * k)


def person(name, sk, frame, signal="happy", grey=False, keep=None, look=None, held=None, k=1.0, hide_face=False):
    b, lk, colours = F.figure(name)
    face, fc = F.faces()
    lines = P.figure_lines(b, lk, colours, face, fc, frame, sk, signal=signal, grey=grey, keep=keep, look_override=look,
                           radii_scale=k)
    if hide_face:
        lines = [ln for ln in lines if not ln.startswith("strip")]
    if held is not None:
        lines += held_lines(name, b, look or lk, face, sk, held, frame, grey)
    if P.is_athlete(name) and held is None:
        lines += equipment_lines(name, b, look or lk, face, sk, frame, grey)
    return lines


def persp(eye, target, fov):
    return f"camera persp {fmt(eye)} {fmt(target)} {fov:.3f}"


def scene(size, camera, lines, floor=0.0, grey=False, ss=2):
    return P.studio(size, camera, lines, floor=floor, ss=ss, grey=grey)


def shoot(exe, size, camera, lines, name, outdir, floor=0.0, grey=False, label=None, sub=None):
    name = "".join(ch if ch.isalnum() or ch in "-_" else "-" for ch in name)
    img = P.render(exe, scene(size, camera, lines, floor=floor, grey=grey), name, outdir)
    return R.label(img, label, sub) if label else img


def chair(frame, contact):
    return P.chair_lines(frame, contact)


# MARK: Sheet: heads at one face scale

HEAD_CAST = ["f-child-bun-body", "f-child-stripe-body", "f-teen-curl-body", "f-teen-band-body", "f-adult-cap-body",
             "f-adult-hat-body", "f-adult-panel-body", "f-adult-scarf-body", "f-older-specs-body", "f-older-hat-body",
             "f-older-bald-body", "f-catcher-body", "f-batter-body", "f-official-body"]
ANGLES = [(0.0, "front"), (math.pi / 4, "three-quarter"), (math.pi / 2, "profile"), (math.pi * 0.75, "rear three-quarter"),
          (math.pi, "back")]


def sheet_heads(exe, outdir):
    """Chapter 21's face and chapter 23's hair and cap, every head at the same face scale (0.45 m bare head)."""
    size_h, spacing, half = 0.45, 0.62, 0.36
    rows = []
    for chunk in (HEAD_CAST[:7], HEAD_CAST[7:]):
        for turn, label in ANGLES:
            lines, x = [], 0.0
            for name in chunk:
                b, look, _ = F.figure(name)
                sk = P.standing_neutral(b)
                k = size_h / b.head
                lines += person(name, sk, frame_at(x, -sk.head[1] * k, 0, turn, k), k=k, held=[])
                x -= spacing
            width = spacing * len(chunk)
            size = (1400, int(1400 * 2 * half / width))
            cam = P.ortho((-spacing * (len(chunk) - 1) / 2, -0.04, -6), (0, 0, 1), half)
            img = shoot(exe, size, cam, lines, f"heads-{len(rows)}", outdir, floor=-40)
            rows.append([R.label(img, f"{label}: " + ", ".join(n[2:-5] for n in chunk))])
    return R.sheet_rows(rows, "Chapters 21 and 23: heads at one face scale (bare head 0.45 m)", os.path.join(outdir, "heads.jpg"))


# MARK: Sheet: whole bodies from four sides

BODY_GROUPS = [
    ("children and teens", ["f-child-bun-body", "f-child-cap-body", "f-child-stripe-body", "f-teen-band-body", "f-teen-curl-body",
                            "f-teen-specs-body"]),
    ("adults and older adults", ["f-adult-cap-body", "f-adult-hat-body", "f-adult-panel-body", "f-adult-scarf-body",
                                 "f-older-bald-body", "f-older-hat-body", "f-older-specs-body"]),
    ("athletes and the official", ["f-batter-body", "f-runner-body", "f-catcher-body", "f-infielder-body", "f-outfielder-body",
                                   "f-pitcher-body", "f-official-body"]),
]
VIEWS4 = [(0.0, "front"), (math.pi / 2, "profile"), (math.pi, "back"), (math.pi * 0.75, "rear three-quarter")]


def sheet_bodies(exe, outdir):
    rows = []
    for title, names in BODY_GROUPS:
        for turn, label in VIEWS4:
            lines, x = [], 0.0
            for name in names:
                b, look, _ = F.figure(name)
                sk = standing_pose(name, b, "stance") if P.is_athlete(name) else P.standing_neutral(b)
                lines += person(name, sk, frame_at(x, 0, 0, turn))
                x -= 0.78
            size = (1400, 470)
            img = shoot(exe, size, P.line_up_camera(len(names), 0.78, size), lines, f"bodies-{len(rows)}", outdir)
            rows.append([R.label(img, f"{title}, {label}")])
    return R.sheet_rows(rows, "Chapter 23: dressed from the body outward (standing, four sides)", os.path.join(outdir, "bodies.jpg"))


# MARK: Sheet: a seated person through the phone approach

SEATED_VIEWS = [("front", lambda c, h, k: ((c + h) / 2 + v(0, 0.25, -2.6), (c + h) / 2 + v(0, 0.05, 0), 38), 0.0),
                ("right side", lambda c, h, k: ((c + h) / 2 + v(2.6, 0.2, -0.1), (c + h) / 2 + v(0, 0.05, 0), 38), 0.0),
                ("from below", lambda c, h, k: (c + v(0.35, -0.5, -1.15), c + v(0, 0.12, -0.08), 50), -40.0),
                ("over the shoulder", lambda c, h, k: (h + v(1.3, 0.75, 0.9) * k, c + v(0, 0.1, -0.22), 50), 0.0)]
SEATED_POSES = ["seated", "phone", "request", "receiving", "holding"]


def seated_scene(name, pose, grey=False, keep=None):
    b, look, _ = F.figure(name)
    sk, held = seated_pose(b, pose)
    fr = frame_at(0, sk.seatHeight, 0)
    lines = person(name, sk, fr, signal="pensive" if pose == "phone" else "happy", grey=grey, keep=keep, held=held)
    lines += chair(fr, sk.seatHeight)
    return lines, sk, fr


def sheet_seated(exe, outdir, name):
    b, _, _ = F.figure(name)
    rows = []
    for pose in SEATED_POSES:
        lines, sk, fr = seated_scene(name, pose)
        lap = fr.world(v(0, 0.25 * b.thigh * b.head + 0.12, -0.35 * b.thigh * b.head))
        head = fr.world(v(*sk.head))
        row = []
        for label, cam, floor in SEATED_VIEWS:
            eye, target, fov = cam(lap, head, b.head)
            row.append(shoot(exe, (330, 330), persp(eye, target, fov), lines, f"seated-{name[2:-5]}-{pose}-{label}", outdir,
                             floor=floor, label=f"{POSE_NAMES[pose]}: {label}"))
        rows.append(row)
    return R.sheet_rows(rows, f"Chapter 23 on a seated person ({name[2:-5]}): inner elbow, lap, knees and grips",
                        os.path.join(outdir, f"seated-{name[2:-5]}.jpg"))


# MARK: Sheet: the sleeve and palm study

def hand_views(sk, parts, side, frame):
    """Close cameras on one hand: outside, inside and below."""
    hand = frame.world(v(*palms(parts)[side].centre))
    sx = -1 if side == 0 else 1
    return [("outside", hand + v(sx * 0.45, 0.12, -0.12), hand, 30), ("inside", hand + v(-sx * 0.4, 0.2, -0.3), hand, 30),
            ("below", hand + v(sx * 0.12, -0.42, -0.25), hand, 30)]


def sheet_sleeves(exe, outdir):
    """Chapter 23's study: a sleeve ending partway down the upper arm against one finishing just above the wrist, the palm
    turned from the phone grip to the open catch."""
    rows = []
    for name in ("f-adult-cap-body", "f-adult-scarf-body", "f-teen-curl-body", "f-child-bun-body"):
        b, look, _ = F.figure(name)
        for pose, side in (("phone", 1), ("receiving", 0)):
            lines, sk, fr = seated_scene(name, pose)
            face, _ = F.faces()
            parts = F.parts(b, look, face, sk)
            row = []
            for label, eye, target, fov in hand_views(sk, parts, side, fr):
                row.append(shoot(exe, (300, 300), persp(eye, target, fov), lines, f"sleeve-{name[2:-5]}-{pose}-{label}", outdir,
                                 floor=-40,
                                 label=f"{name[2:-5]} ({'long' if look.sleeves == 1 else 'short'}), {POSE_NAMES[pose]}",
                                 sub=f"{'left' if side == 0 else 'right'} hand, {label}"))
            rows.append(row)
    return R.sheet_rows(rows, "Chapter 23 study: sleeve length and the palm from phone grip to open catch",
                        os.path.join(outdir, "sleeves.jpg"))


# MARK: Sheet: L07, grips on their eligible wearers

def sleeve_radius(name):
    """The widest radius of a figure's sleeve fabric (fc_figure_parts): a long sleeve's upper arm at 1.06 limb radii, a
    short sleeve's opening ring at 1.17 (its body is 1.1). The shoulder crown, 1.12 to 1.16, is the same in both."""
    b, look, _ = F.figure(name)
    r = b.limb * b.head
    return r * (1.06 if look.sleeves == 1 else 1.17)


def l07_subjects():
    spectators = sorted(SPECTATORS, key=sleeve_radius, reverse=True)
    thickest = spectators[0]
    fullest = max(SPECTATORS, key=lambda n: F.figure(n)[0].head)
    return thickest, fullest


def sheet_grips(exe, outdir):
    thickest, fullest = l07_subjects()
    rows = []
    cases = [(thickest, "phone", "thickest sleeve, phone"), (fullest, "phone", "fullest palm, phone"),
             ("f-child-bun-body", "phone", "smallest hands, phone"), (thickest, "holding", "thickest sleeve, miniature"),
             ("f-child-cap-body", "holding", "smallest hands, miniature"), (thickest, "receiving", "thickest sleeve, delivered item"),
             ("f-child-cap-body", "receiving", "smallest hands, delivered item")]
    for name, pose, title in cases:
        b, look, _ = F.figure(name)
        lines, sk, fr = seated_scene(name, pose)
        face, _ = F.faces()
        parts = F.parts(b, look, face, sk)
        side = 1 if pose == "phone" else 0
        row = []
        for label, eye, target, fov in hand_views(sk, parts, side, fr):
            row.append(shoot(exe, (300, 300), persp(eye, target, fov), lines, f"grip-{name[2:-5]}-{pose}-{label}", outdir,
                             floor=-40, label=f"{title}: {name[2:-5]}", sub=label))
        if pose == "phone":
            other = hand_views(sk, parts, 0, fr)[2]
            row.append(shoot(exe, (300, 300), persp(other[1], other[2], other[3]), lines, f"grip-{name[2:-5]}-{pose}-left", outdir,
                             floor=-40, label=f"{title}: {name[2:-5]}", sub="left hand, below"))
        rows.append(row)
    for name in ("f-batter-body", "f-catcher-body", "f-infielder-body", "f-outfielder-body", "f-pitcher-body"):
        b, look, _ = F.figure(name)
        sk = standing_pose(name, b, "stance")
        fr = frame_at()
        lines = person(name, sk, fr)
        face, _ = F.faces()
        parts = F.parts(b, look, face, sk)
        row = []
        for side in ((0, 1) if name.startswith("f-batter") else (0,)):
            for label, eye, target, fov in hand_views(sk, parts, side, fr):
                row.append(shoot(exe, (300, 300), persp(eye, target, fov), lines, f"grip-{name[2:-5]}-{side}-{label}", outdir,
                                 floor=-40, label=f"{'bat' if name.startswith('f-batter') else 'glove'}: {name[2:-5]}",
                                 sub=f"{'left' if side == 0 else 'right'} hand, {label}"))
        rows.append(row[:4])
    return R.sheet_rows(rows, "L07: the thickest sleeve, the fullest palm and the smallest hands on every grip",
                        os.path.join(outdir, "grips.jpg"))


# MARK: Sheet: L08, kits in grayscale

def bare(look):
    out = F.Look(look.hair, look.sleeves, look.legwear, 0, look.pattern)
    return out


def sheet_kits(exe, outdir):
    names = ["f-pitcher-body", "f-catcher-body", "f-batter-body", "f-runner-body", "f-official-body", "f-adult-cap-body",
             "f-older-hat-body"]
    rows = []
    for turn, label, strip_accessory in ((0.0, "front", False), (math.pi, "camera reversed", False),
                                          (math.pi, "camera reversed, optional accessory removed", True),
                                          (math.pi * 0.75, "rear three-quarter, accessory removed", True)):
        lines, x = [], 0.0
        for name in names:
            b, look, _ = F.figure(name)
            sk = standing_pose(name, b, "stance") if P.is_athlete(name) else P.standing_neutral(b)
            lines += person(name, sk, frame_at(x, 0, 0, turn), grey=True, look=bare(look) if strip_accessory else None)
            x -= 0.8
        size = (1400, 470)
        img = shoot(exe, size, P.line_up_camera(len(names), 0.8, size), lines, f"kits-{len(rows)}", outdir, grey=True)
        rows.append([R.label(img, f"{label}: home band (pitcher, catcher), visitor sides (batter, runner), plain official; "
                                  "two spectators", "lettering hidden (numbers and cap devices are drawn by the app, not here)")])
    return R.sheet_rows(rows, "L08: kits in grayscale", os.path.join(outdir, "kits.jpg"))


# MARK: Sheet: L04, every revised body through its poses

def sheet_sweep(exe, outdir):
    rows = []
    groups = [SPECTATORS[:7], SPECTATORS[7:]]
    for gi, names in enumerate(groups):
        for pose in ("seated", "phone", "request", "receiving"):
            for turn, label in VIEWS4:
                lines, x = [], 0.0
                for name in names:
                    b, look, _ = F.figure(name)
                    sk, held = seated_pose(b, pose)
                    fr = frame_at(x, sk.seatHeight, 0, turn)
                    lines += person(name, sk, fr, held=held) + chair(fr, sk.seatHeight)
                    x -= 0.85
                size = (1400, 380)
                cam = P.ortho((-0.85 * (len(names) - 1) / 2, 0.83, -6), (0, 0, 1), 0.9)
                img = shoot(exe, size, cam, lines, f"sweep-{gi}-{pose}-{len(rows)}", outdir)
                rows.append([R.label(img, f"{POSE_NAMES[pose]}, {label}: " + ", ".join(n[2:-5] for n in names))])
    for pose in ("stance", "track", "react"):
        for turn, label in VIEWS4:
            lines, x = [], 0.0
            for name in ATHLETES:
                b, look, _ = F.figure(name)
                lines += person(name, standing_pose(name, b, pose), frame_at(x, 0, 0, turn))
                x -= 0.85
            size = (1400, 470)
            img = shoot(exe, size, P.line_up_camera(len(ATHLETES), 0.85, size, top=2.2), lines, f"sweep-a-{pose}-{len(rows)}", outdir)
            rows.append([R.label(img, f"{POSE_NAMES[pose]}, {label}: athletes and the official")])
    half = len(rows) // 2
    a = R.sheet_rows(rows[:half], "L04: every revised body through its poses (1 of 2)", os.path.join(outdir, "sweep-1.jpg"))
    b = R.sheet_rows(rows[half:], "L04: every revised body through its poses (2 of 2)", os.path.join(outdir, "sweep-2.jpg"))
    return a, b


# MARK: Sheet: L03, ten masked child and adult pairs (for two reviewers)

def masked_lines(name, pose, x):
    b, look, _ = F.figure(name)
    sk, _ = seated_pose(b, pose)
    fr = frame_at(x, sk.seatHeight, 0, 0.35)
    keep = lambda n: n not in ("pupil", "glasses", "cap", "cap-band", "cap-brim", "hat", "hat-brim", "headband", "scarf")
    lines = person(name, sk, fr, grey=True, keep=keep, look=bare(look), held=[], hide_face=True)
    return lines + chair(fr, sk.seatHeight)


def sheet_masked(exe, outdir):
    """C01's protocol on the refit: faces, accessories and colour hidden, sides randomized from a fixed seed. The key goes
    to a separate file so a reviewer never sees it with the sheet."""
    rng = random.Random(20261219)
    children = [n for n in SPECTATORS if "child" in n]
    adults = [n for n in SPECTATORS if "adult" in n or "older" in n]
    poses = ["seated", "phone", "request", "receiving", "holding"]
    pairs, key = [], []
    for i in range(10):
        child, adult, pose = rng.choice(children), rng.choice(adults), poses[i % len(poses)]
        left_is_child = rng.random() < 0.5
        pairs.append((child, adult, pose, left_is_child))
    images = []
    for i, (child, adult, pose, left_is_child) in enumerate(pairs):
        a, b = (child, adult) if left_is_child else (adult, child)
        lines = masked_lines(a, pose, 0.45) + masked_lines(b, pose, -0.45)
        img = shoot(exe, (420, 340), P.ortho((0, 0.78, -6), (0, 0, 1), 0.86), lines, f"masked-{i}", outdir, grey=True,
                    label=f"pair {i + 1}: which is the child, A (left) or B (right)?")
        images.append(img)
        key.append({"pair": i + 1, "pose": pose, "A": a[2:-5], "B": b[2:-5], "child": "A" if left_is_child else "B"})
    path = R.sheet(images, 5, "L03 / C01: ten masked pairs (identify the child in each)", os.path.join(outdir, "masked-pairs.jpg"))
    # The compact adult against the child separately: the closest pair, the older child and the compact adult.
    rows = []
    for pose in ("seated", "phone", "receiving"):
        lines = masked_lines("f-child-stripe-body", pose, 0.45) + masked_lines("f-adult-cap-body", pose, -0.45)
        rows.append(shoot(exe, (420, 340), P.ortho((0, 0.78, -6), (0, 0, 1), 0.86), lines, f"masked-compact-{pose}", outdir,
                          grey=True, label=f"compact adult check, {POSE_NAMES[pose]}"))
    compact = R.sheet(rows, 3, "L03: the compact adult against the older child (key: the child is on the left)",
                      os.path.join(outdir, "masked-compact.jpg"))
    os.makedirs(os.path.join(outdir, "key"), exist_ok=True)
    with open(os.path.join(outdir, "key", "masked-key.json"), "w", encoding="utf-8") as f:
        json.dump(key, f, indent=2)
    return path, compact


# MARK: Sheet: the distant version (chapter 19 bands)

def sheet_distance(exe, outdir):
    """Each person near and in its distant version, drawn at the sizes chapter 19's bands name (a standing adult of
    1.832 m that many pixels tall), then enlarged with whole pixels so the sheet shows what the display shows."""
    names = ["f-child-bun-body", "f-teen-band-body", "f-adult-cap-body", "f-adult-scarf-body", "f-older-hat-body"]
    coarse = lambda n: not F.fine_part(n)
    rows = []
    half, spacing = 0.9, 0.9
    for px in (300, 96, 48):
        row = []
        for label, keep in (("near version", None), ("distant version", coarse)):
            lines, x = [], 0.0
            for name in names:
                b, look, _ = F.figure(name)
                sk, held = seated_pose(b, "seated")
                fr = frame_at(x, sk.seatHeight, 0, 0.3)
                lines += person(name, sk, fr, keep=keep, held=held) + chair(fr, sk.seatHeight)
                x -= spacing
            per_metre = px / 1.832
            size = (max(8, round(spacing * len(names) * per_metre)), max(8, round(2 * half * per_metre)))
            cam = P.ortho((-spacing * (len(names) - 1) / 2, 0.82, -6), (0, 0, 1), half)
            img = P.render(exe, scene(size, cam, lines, ss=2), f"distance-{px}-{label[:4]}", outdir)
            k = max(1, round(300 / px))
            big = cv2.resize(img, (img.shape[1] * k, img.shape[0] * k), interpolation=cv2.INTER_NEAREST)
            row.append(R.label(big, f"{label}, {px} px adult", f"enlarged {k}x" if k > 1 else "actual size"))
        rows.append(row)
    return R.sheet_rows(rows, "Chapter 19 bands: the near and the distant version at their sizes", os.path.join(outdir, "distance.jpg"))


# MARK: Checks

def ellipsoid_points(p, n=24):
    return P.surface_points(p, n)


def overlaps(a, b):
    """Whether two ellipsoid parts share volume (a sample of either's surface lies inside the other)."""
    return bool((P.inside(ellipsoid_points(a, 48), b) < 1).any() or (P.inside(ellipsoid_points(b, 48), a) < 1).any())


PARENTS = {"jaw": ("head",), "nose": ("head",), "collar": ("neck", "chest"), "fingers": ("hand",), "thumb": ("hand",),
           "cuff": ("forearm", "upper-arm"), "sleeve-end": ("forearm", "upper-arm"), "hem": ("shin",), "sole": ("foot",),
           "hair-side": ("hair", "head"), "hair-top": ("hair",), "cap-band": ("cap",), "wrist": ("hand", "forearm"),
           "shoulder": ("chest",), "arm": ("shoulder",), "upper-arm": ("shoulder",), "forearm": ("upper-arm", "arm"),
           "hand": ("wrist", "forearm")}


def poses_for(name):
    return ["seated", "phone", "request", "receiving", "holding", "struck"] if not P.is_athlete(name) else ["stance", "track", "react"]


def skeleton_for(name, b, pose):
    if P.is_athlete(name):
        return standing_pose(name, b, pose), None
    if pose == "struck":
        return F.seated(b, "struck", T), None
    return seated_pose(b, pose)


def nearest_same_side(parts, i, names):
    """The parts a part hangs from: the nearest earlier part with one of the names (same arm or leg)."""
    out = []
    for j in range(i - 1, -1, -1):
        if parts[j].name.decode() in names:
            out.append(parts[j])
            if len(out) >= 2:
                break
    return out


def check():
    face, _ = F.faces()
    lines, failures = [], []
    detached, cuffs, soles, phones, thumbs = 0, [], [], [], []
    for name in P.names():
        b, look, _ = F.figure(name)
        h = b.head
        plane_by_pose = {}
        for pose in poses_for(name):
            sk, held = skeleton_for(name, b, pose)
            parts = list(F.parts(b, look, face, sk))
            names_ = [p.name.decode() for p in parts]
            # Every dressed part joins what it belongs to.
            for i, p in enumerate(parts):
                n = names_[i]
                if n not in PARENTS:
                    continue
                parents = nearest_same_side(parts, i, PARENTS[n])
                if not any(overlaps(p, q) for q in parents):
                    detached += 1
                    failures.append(f"{name} {pose}: {n} is detached from {PARENTS[n]}")
            # A cuff follows its arm without crossing the palm.
            for i, n in enumerate(names_):
                if n in ("cuff", "sleeve-end") and look.sleeves == 1:
                    hand = next(parts[j] for j in range(i, len(parts)) if names_[j] == "hand")
                    cuffs.append(P.clearance(parts[i], hand))
            # Planted soles lie on their support: the underside on the plane the toes stand over.
            if sk.planted:
                for p in (q for q in parts if q.name == b"sole"):
                    under = min(pt[1] for pt in ellipsoid_points(p, 30))
                    plane = min(sk.toes[0][1], sk.toes[1][1]) - 0.4 * b.foot * h
                    soles.append(abs(under - plane))
                    plane_by_pose.setdefault(pose, []).append(tuple(round(c, 6) for c in p.centre))
            # The phone visitor's palms hold the phone: the gap from each palm and its fingers to the phone's shell.
            if held and held[0] == "phone-on-palms":
                hold = F.phone_hold(F.parts(b, look, face, sk))
                centre, ax, ay, az = v(*hold.centre), v(*hold.ax), v(*hold.ay), v(*hold.az)
                shell = []
                for q in prop("phone"):
                    c = centre + ax * q.centre[0] + ay * q.centre[1] + az * q.centre[2]
                    shell.append((c, [ax * w[0] + ay * w[1] + az * w[2] for w in (q.ax, q.ay, q.az)], v(*q.radii), q.shape))
                gap = {0: 1e9, 1: 1e9}
                for p in parts:
                    if p.name not in (b"hand", b"fingers", b"thumb"):
                        continue
                    side = 0 if p.centre[0] < 0 else 1
                    pts = ellipsoid_points(p, 24)
                    for c, axes, r, shape in shell:
                        d = pts - c
                        q = np.stack([d @ axes[k] / max(r[k], 1e-6) for k in range(3)], axis=1)
                        m = np.abs(q).max(axis=1) if shape == 1 else np.sqrt((q * q).sum(axis=1))
                        gap[side] = min(gap[side], float(m.min()))
                phones.append((name, max(gap.values())))
                # Nothing of either hand comes through the live screen (40 by 80 mm half sizes, its face 2.9 mm in front).
                for p in parts:
                    if p.name not in (b"hand", b"fingers", b"thumb"):
                        continue
                    d = ellipsoid_points(p, 30) - centre
                    inside_screen = (np.abs(d @ ax) < 0.04) & (np.abs(d @ ay) < 0.08) & (d @ az > 0.0029)
                    if inside_screen.any():
                        failures.append(f"{name}: the {p.name.decode()} comes through the phone's screen")
            # The thumb stays on its own side of a held item: outside it, beside the palm.
            if held and held[0] == "item":
                g = F.grip(F.parts(b, look, face, sk), sk)
                thumb = [p for p in parts if p.name == b"thumb"][0]
                item = prop("hotDog")
                gc, gax, gay, gaz = v(*g.centre), v(*g.ax), v(*g.ay), v(*g.az)
                tc = v(*thumb.centre)
                inside_any = False
                for q in item:
                    c = gc + gax * q.centre[0] + gay * q.centre[1] + gaz * q.centre[2]
                    axes = [unit(gax * w[0] + gay * w[1] + gaz * w[2]) for w in (q.ax, q.ay, q.az)]
                    d = tc - c
                    qq = [np.dot(d, axes[k]) / max(q.radii[k], 1e-6) for k in range(3)]
                    if math.sqrt(sum(x * x for x in qq)) < 1:
                        inside_any = True
                thumbs.append((name, inside_any))
        if plane_by_pose:
            ref = next(iter(plane_by_pose.values()))
            for pose, cs in plane_by_pose.items():
                if cs != ref:
                    failures.append(f"{name}: the planted soles move between poses ({pose})")
    lines.append(f"Dressing: every jaw, nose, neckline, finger, thumb, cuff, sleeve end, hem, sole, hair mass, cap band, wrist and "
                 f"sleeve joins its part in every pose of all {len(P.names())} figures ({detached} detached)")
    if cuffs:
        lines.append(f"Cuffs: a long sleeve's opening clears the palm by {min(cuffs) * 1000:.1f} mm at least (it never crosses it)")
        if min(cuffs) <= 0:
            failures.append("a cuff crosses the palm")
    if soles:
        lines.append(f"Soles: every planted sole's underside lies on its support to {max(soles) * 1000:.2f} mm and keeps its place "
                     f"through every pose")
        if max(soles) > 0.0005:
            failures.append("a planted sole is off its support")
    if phones:
        worst = max(phones, key=lambda t: t[1])
        lines.append(f"Phone: both of the visitor's hands meet the phone's shell, every spectator (each hand's nearest point "
                     f"lies at {min(t[1] for t in phones):.2f} to {worst[1]:.2f} of a shell radius; 1.00 touches)")
        for n, gq in phones:
            if gq > 1.0:
                failures.append(f"{n}: the phone floats clear of the hands ({gq:.2f})")
    if thumbs:
        lines.append(f"Thumbs: the receiving thumb stays outside the delivered item in {sum(not t[1] for t in thumbs)} of {len(thumbs)}")
        for n, inside in thumbs:
            if inside:
                failures.append(f"{n}: the thumb is buried in the delivered item")
    thickest, fullest = l07_subjects()
    lines.append(f"L07 subjects: thickest sleeve {thickest[2:-5]} ({sleeve_radius(thickest) * 1000:.0f} mm radius), fullest palm "
                 f"{fullest[2:-5]} ({0.115 * F.figure(fullest)[0].head * 2000:.0f} mm across)")
    fine = sorted({p.name.decode() for n in P.names() for p in F.parts(*F.figure(n)[:2], face, P.standing_neutral(F.figure(n)[0]))
                   if F.fine_part(p.name.decode())})
    lines.append("Fine parts (left out of the distant version): " + ", ".join(fine))
    lines.append("")
    lines.append("All checks passed." if not failures else "FAILURES:\n  " + "\n  ".join(failures[:40]))
    print("\n".join(lines))
    return not failures


def main():
    args = sys.argv[1:]
    if not args:
        print(__doc__)
        return 2
    if args[0] == "check":
        return 0 if check() else 1
    outdir = args[args.index("--out") + 1] if "--out" in args else os.path.join(HERE, "..", "reviews", "r3-people")
    os.makedirs(outdir, exist_ok=True)
    exe = R.build_renderer()
    work = os.path.join(R.BUILD, "r3-people")
    os.makedirs(work, exist_ok=True)
    which = args[0]
    made = []
    if which in ("heads", "all"):
        made.append(sheet_heads(exe, work))
    if which in ("bodies", "all"):
        made.append(sheet_bodies(exe, work))
    if which in ("seated", "all"):
        for name in ("f-adult-cap-body", "f-adult-scarf-body", "f-child-bun-body"):
            made.append(sheet_seated(exe, work, name))
    if which in ("sleeves", "all"):
        made.append(sheet_sleeves(exe, work))
    if which in ("grips", "all"):
        made.append(sheet_grips(exe, work))
    if which in ("kits", "all"):
        made.append(sheet_kits(exe, work))
    if which in ("sweep", "all"):
        made += list(sheet_sweep(exe, work))
    if which in ("masked", "all"):
        made += list(sheet_masked(exe, work))
    if which in ("distance", "all"):
        made.append(sheet_distance(exe, work))
    for path in made:
        target = os.path.join(outdir, os.path.relpath(path, work))
        os.makedirs(os.path.dirname(target), exist_ok=True)
        os.replace(path, target)
        print(target)
    key = os.path.join(work, "key", "masked-key.json")
    if os.path.exists(key):
        print("answer key (keep apart from the sheet):", key)
    return 0


if __name__ == "__main__":
    sys.exit(main())
