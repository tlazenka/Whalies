#!/usr/bin/env python3
"""Revision 3, milestone 1: the first demonstration, drawn in Field from the library's figures.

One spectator in the first row receives a hot-dog delivery beside a neighbour who uses the same artwork. The sheet
follows the thought, the miniature, the receiving hand, the four waves, the grip, the complete pile at age 48, the
first lasting marks and a later visit from another camera; the neighbour stays clean.

    python3 -I delivery_review.py sheet --out DIR     the review sheet (delivery.jpg) and its notes
    python3 -I delivery_review.py film --out DIR      the delivery as a short film (delivery.mp4)

Everything about the people, slots, grip, marks, piece states and paths comes from FieldConstruction (fcfig); the
cloud is a stand-in of the app's ThoughtCloud layout (centre, radii and trail), drawn as flat shapes.
"""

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

HEAD_TARGET = 1.4
PERSON = "f-adult-cap-body"
GRIP = 1
LIFT_TO_SHOT = 150  # ticks from the hand lift (the incident beep) to the delivery, for the miniature's motion


def v(*a): return np.array(a, dtype=float)
def unit(a): n = np.linalg.norm(a); return a / n if n > 1e-9 else v(0, 1, 0)


class Frame:
    """PersonFrame: figure-local x right, y up, z back, placed in scene coordinates."""

    def __init__(self, origin, right, up, back):
        self.o, self.r, self.u, self.b = origin, right, up, back

    def world(self, p): return self.o + self.r * p[0] + self.u * p[1] + self.b * p[2]
    def dir(self, d): return self.r * d[0] + self.u * d[1] + self.b * d[2]


def seat_frame(s, row, arc, build, yaw=0.0):
    """Seat a person on the logical head target at `arc` along a row, facing the field (PersonFrame.seated)."""
    rw = s["bowl"]["rows"][row]
    cx, cz = s["field"]["centre"]
    t = s["bowl"]["startTurns"] - arc / (R.TAU * rw["radius"])
    a = t * R.TAU
    x, z = cx + rw["radius"] * math.sin(a), cz + rw["radius"] * math.cos(a)
    head = v(x, rw["floor"] + HEAD_TARGET, -z)
    forward = unit(v(cx - x, 0, -(cz - z)))
    if yaw:
        k = v(0, 1, 0)
        forward = forward * math.cos(yaw) + np.cross(k, forward) * math.sin(yaw) + k * np.dot(k, forward) * (1 - math.cos(yaw))
    up = v(0, 1, 0)
    right = np.cross(forward, up)
    back = -forward
    rest = F.seated(build, "seated", HEAD_TARGET)
    origin = head - right * rest.head[0] - up * rest.head[1] - back * rest.head[2]
    return Frame(origin, right, up, back)


def fmt(a): return " ".join(f"{x:.5f}" for x in a)


def part_line(p, frame, rgb, scale=1.0, origin=None, axes=None):
    """One library part placed by a person frame (or a placement), as a renderer primitive."""
    c = v(*p.centre) * scale
    ax, ay, az = v(*p.ax), v(*p.ay), v(*p.az)
    if axes is not None:
        c = origin + axes[0] * c[0] + axes[1] * c[1] + axes[2] * c[2]
        ax, ay, az = (axes[0] * w[0] + axes[1] * w[1] + axes[2] * w[2] for w in (ax, ay, az))
    else:
        c, ax, ay, az = frame.world(c), frame.dir(ax), frame.dir(ay), frame.dir(az)
    r = v(*p.radii) * scale
    kind = "box" if p.shape == 1 else "ellipsoid"
    return f"{kind} {fmt(c)} {fmt(ax)} {fmt(ay)} {fmt(az)} {fmt(r)} {fmt(rgb)}"


class Person:
    """A Field person posed at one tick: parts, mouth, anchors and placements from the library."""

    def __init__(self, name, frame, pose, signal, gaze=(0.0, 0.0), holding=False):
        self.b, self.look, self.colours = F.figure(name)
        self.face, self.face_colours = F.faces()
        hands = None
        if holding:
            h, w = self.b.head, self.b.width * self.b.head
            # PortraitContext.collectibleTarget: in front of the chest, a little to the left.
            hands = F.targets(left=(-0.25 * self.b.shoulders * w, 0.2 * h + 0.55 * self.b.torso * h,
                                    -(0.35 * self.b.thigh * h + 0.55 * self.b.chest * h)))
        self.sk = F.seated(self.b, pose, HEAD_TARGET, hands=hands)
        self.parts = F.parts(self.b, self.look, self.face, self.sk, gaze)
        self.anchors = F.anchors(self.parts, self.b, self.sk)
        self.frame = frame
        self.signal = signal

    def colour(self, paint):
        name = F.PAINTS[paint]
        return self.colours.get(name) or self.face_colours[name]

    def lines(self):
        out = [part_line(p, self.frame, self.colour(p.slot)) for p in self.parts]
        for strip in F.mouth(self.b, self.face, self.sk, self.signal):
            up = [self.frame.world(v(*q)) for q in list(strip.upper)[:strip.upperCount]]
            lo = [self.frame.world(v(*q)) for q in list(strip.lower)[:strip.lowerCount]]
            out.append(f"strip {len(up)} {len(lo)} " + " ".join(fmt(q) for q in up + lo) + " " + fmt(self.colour(strip.paint)))
        return out

    def placement(self, p):
        return (self.frame.world(v(*p.centre)), self.frame.dir(v(*p.ax)), self.frame.dir(v(*p.ay)), self.frame.dir(v(*p.az)))

    def slot(self, i): return self.placement(F.slot(i, self.b, self.sk))
    def grip(self): return self.placement(F.grip(self.parts, self.sk))

    def world_placement(self, p):
        """A figure-local placement in world coordinates, as an fcfig Placement."""
        c, ax, ay, az = self.placement(p)
        out = F.Placement()
        for name, val in zip(["centre", "ax", "ay", "az"], (c, ax, ay, az)):
            setattr(out, name, F.F3(*val))
        return out

    def resting(self, muzzle, wave, position, grip=False):
        """Where a piece rests, end for end as it arrived from the muzzle (DeliveryArt.slot and DeliveryArt.grip)."""
        local = F.grip(self.parts, self.sk) if grip else F.slot(wave * 4 + position, self.b, self.sk)
        return F.rest(muzzle, self.world_placement(local), wave, position)


def placed_parts(parts, centre, ax, ay, az, colour_of):
    return [part_line(p, None, colour_of(p), origin=centre, axes=(ax, ay, az)) for p in parts]


HOT_DOG = None
PACKAGE_COLOURS = None


def package_colour(prop_recipe, part):
    """FieldGeometry.propParts' colouring: the slot's name looked up in the prop's own recipe, the hot dog's and the home
    team's colours, else the library's default for the slot (the Field package's lit rim is its own red)."""
    global PACKAGE_COLOURS
    if PACKAGE_COLOURS is None:
        PACKAGE_COLOURS = {n: F.recipe(n)["parameters"].get("colors", {}) for n in ("field-collectible", "field-hot-dog", "field-home")}
        F.lib().fc_slot_name.restype = C.c_char_p
        F.lib().fc_slot_name.argtypes = [C.c_int]
    name = (F.lib().fc_slot_name(part.slot) or b"").decode()
    for recipe in (prop_recipe, "field-hot-dog", "field-home"):
        if name in PACKAGE_COLOURS[recipe]:
            return tuple(PACKAGE_COLOURS[recipe][name])
    return F.slot_colour(part.slot)


def hot_dog_lines(centre, ax, ay, az):
    global HOT_DOG
    if HOT_DOG is None:
        HOT_DOG = F.prop_parts("hotDog")
    return placed_parts(HOT_DOG, centre, ax, ay, az, lambda p: package_colour("field-hot-dog", p))


# MARK: The marks: one red streak and a pair of yellow drops (MarkStyle.arranged, the first committed set)

KETCHUP, MUSTARD = (0.78, 0.1, 0.08), (0.98, 0.78, 0.08)


def mark_outline(size, streak):
    if streak:
        along, across = size * 1.6, size * 0.45
        return [(math.cos(a) * along * (1 + 0.12 * math.sin(a * 3 + 1)), math.sin(a) * across * (1 + 0.12 * math.sin(a * 3 + 1)))
                for a in (n * R.TAU / 12 for n in range(12))]
    pts = []
    for n in range(14):
        a = n * R.TAU / 14
        c = max(0.0, math.cos(a))
        tail = 1 + 0.75 * c ** 4
        pts.append((math.cos(a) * size * tail, math.sin(a) * size * 0.82))
    return pts


def marks_lines(person):
    """The first mark set: a red streak on the cheek, a pair of yellow drops on the shirt (fixed review values)."""
    out = []
    face_u, face_v, face_angle, face_size = 0.25, -0.2, 0.3, 0.04
    chest_u, chest_v, chest_angle, chest_size = -0.2, 0.15, 0.6, 0.085
    # MarkStyle.arranged: a cheek streak stays short and near vertical.
    streak_size = face_size * 0.7
    streak_angle = math.pi / 2 + (face_angle / math.pi - 0.5) * math.pi / 3
    marks = [("leftCheek", face_u, face_v, streak_angle, streak_size, True, KETCHUP)]
    for k in (-1, 1):
        marks.append(("chestRight", chest_u + k * 0.2 * math.cos(chest_angle), chest_v + k * 0.2 * math.sin(chest_angle),
                      chest_angle + k * 0.5, chest_size * 0.4, False, MUSTARD))
    for region, u, vv, angle, size, streak, rgb in marks:
        p = F.mark(region, u, vv, angle, person.parts, person.b, person.sk)
        if p is None:
            continue
        c, ax, ay, az = person.placement(p)
        pts = [c + ax * x + ay * y for x, y in mark_outline(size, streak)]
        out.append(f"poly {len(pts)} " + " ".join(fmt(q) for q in pts) + f" {fmt(az)} {fmt(rgb)}")
    return out


# MARK: The miniature on the palm (chapter 26)

def tilt_at(ticks_since_lift, reduced=False):
    """The chapter 18 study the app now uses: 0, 7, -3 and 0 degrees at 0, 4, 10 and 18 ticks after the hand lift."""
    if reduced:
        return 0.0
    keys = [(0, 0.0), (4, 7.0), (10, -3.0), (18, 0.0)]
    t = ticks_since_lift
    if t <= 0 or t >= 18:
        return 0.0
    for (t0, a0), (t1, a1) in zip(keys, keys[1:]):
        if t0 <= t <= t1:
            k = (t - t0) / (t1 - t0)
            k = k * k * (3 - 2 * k)
            return math.radians(a0 + (a1 - a0) * k)
    return 0.0


# FaceArt.mouths for the rounded style (the library's table): (fill, upper points, lower points) in face space.
MOUTHS = {
    "pensive": [("ink", [(-0.22, -0.42), (0, -0.43), (0.22, -0.42)], [(-0.22, -0.48), (0, -0.49), (0.22, -0.48)])],
    "happy": [("ink", [(-0.32, -0.34), (-0.16, -0.46), (0, -0.49), (0.16, -0.46), (0.32, -0.34)],
               [(-0.3, -0.39), (-0.16, -0.55), (0, -0.59), (0.16, -0.55), (0.3, -0.39)])],
    "alarmed": [("open", [(-0.15, -0.44), (-0.1, -0.36), (0, -0.33), (0.1, -0.36), (0.15, -0.44)],
                 [(-0.15, -0.5), (-0.1, -0.58), (0, -0.62), (0.1, -0.58), (0.15, -0.5)])],
    "whistling": [("ink", [(-0.075, -0.46), (-0.05, -0.41), (0, -0.39), (0.05, -0.41), (0.075, -0.46)],
                   [(-0.075, -0.46), (-0.05, -0.51), (0, -0.53), (0.05, -0.51), (0.075, -0.46)])],
    "tongueOut": [("ink", [(-0.24, -0.4), (0, -0.41), (0.24, -0.4)], [(-0.24, -0.46), (0, -0.47), (0.24, -0.46)]),
                  ("tongue", [(0.02, -0.46), (0.09, -0.46), (0.17, -0.46)], [(0.03, -0.56), (0.1, -0.63), (0.16, -0.56)])],
    "exasperated": [("ink", [(-0.27, -0.5), (-0.14, -0.42), (0, -0.39), (0.14, -0.42), (0.27, -0.5)],
                     [(-0.27, -0.56), (-0.14, -0.48), (0, -0.45), (0.14, -0.48), (0.27, -0.56)])],
}
MINIATURE_PAINT = {"ink": (0.06, 0.06, 0.08), "open": (0.36, 0.1, 0.1), "tongue": (0.88, 0.38, 0.48)}


def collectible_lines(person, lit, signal, tilt):
    """CollectibleArt.constructedModel in the world: the body stays with the pedestal in the palm; the visible neck, head,
    jaw, hair, cap and brim turn together about the top of the collar; the eyes and the holder's mouth sit on the head."""
    body = F.prop_parts("collectibleBody", {"collectible.lit": 1 if lit else 0})
    head = F.prop_parts("collectibleHead")
    grip = v(*person.anchors.leftGrip) + v(0, 0.025, 0)
    base = person.frame.world(grip)
    ax, ay, az = person.frame.r, person.frame.u, person.frame.b
    colour = lambda p: package_colour("field-collectible", p)
    pivot_y = max(p.centre[1] + p.radii[1] for p in body if p.name == b"doll-collar")
    c, s_ = math.cos(tilt), math.sin(tilt)
    hx, hy = ax * c + ay * s_, ay * c - ax * s_
    origin = base + ay * pivot_y - hy * pivot_y
    out = placed_parts([p for p in body if p.name != b"doll-neck"], base, ax, ay, az, colour)
    out += placed_parts([p for p in body if p.name == b"doll-neck"] + list(head), origin, hx, hy, az, colour)
    skull = next(p for p in head if p.name == b"doll-head")
    centre = origin + hx * skull.centre[0] + hy * skull.centre[1] + az * skull.centre[2]
    r = v(*skull.radii)

    def face(u, w, lift):
        depth = math.sqrt(max(0.0, 1 - u * u - w * w))
        return centre + hx * (u * r[0]) + hy * (w * r[1]) - az * (depth * r[2] + lift)

    ink = MINIATURE_PAINT["ink"]
    for sx in (-1, 1):
        q = face(sx * 0.36, 0.12, 0)
        out.append(f"ellipsoid {fmt(q)} {fmt(hx)} {fmt(hy)} {fmt(az)} {0.15 * r[0]:.5f} {0.188 * r[0]:.5f} {0.06 * r[0]:.5f} "
                   f"{fmt(ink)}")
    shift = F.lib().fc_figure_mouth_shift(F.SIGNALS.index(signal))
    for fill, upper, lower in MOUTHS[signal]:
        lift = 0.003 if fill == "tongue" else 0.002
        up = [face(x, y + shift, lift) for x, y in upper]
        lo = [face(x, y + shift, lift) for x, y in lower]
        out.append(f"strip {len(up)} {len(lo)} " + " ".join(fmt(q) for q in up + lo) + " " + fmt(MINIATURE_PAINT[fill]))
    return out


# MARK: The thought cloud (stand-in of ThoughtCloud.layout)

def cloud_lines(origin, cam_eye, symbol):
    to_cam = unit(cam_eye - origin)
    right = unit(np.cross(v(0, 1, 0), to_cam))
    up = np.cross(to_cam, right)
    centre = origin + right * 0.12 + up * 0.42
    out = []

    def ellipse(c, rx, ry, rgb, lift, n=32):
        pts = [c + right * (rx * math.cos(a)) + up * (ry * math.sin(a)) + to_cam * lift for a in np.linspace(0, R.TAU, n, endpoint=False)]
        out.append(f"poly {n} " + " ".join(fmt(q) for q in pts) + f" {fmt(to_cam)} {fmt(rgb)}")

    ellipse(centre, 0.515, 0.315, (0.08, 0.08, 0.1), 0.0)
    ellipse(centre, 0.5, 0.3, (0.98, 0.98, 0.97), 0.003)
    bottom = v(0.12 * 0.55, 0.42 - 0.3 * 0.92)
    for (x, y, r) in [(0, 0.025, 0.025), (bottom[0] * 0.45, bottom[1] * 0.48 + 0.02, 0.038)]:
        c = origin + right * x + up * y
        ellipse(c, r + 0.01, r + 0.01, (0.08, 0.08, 0.1), 0.0, 16)
        ellipse(c, r, r, (0.98, 0.98, 0.97), 0.003, 16)
    if symbol == "hotDog":
        out += hot_dog_lines(centre + to_cam * 0.04, right * 1.0, up, np.cross(right, up))
    else:
        # The reel: symbols sliding through the cloud's interior.
        for k, dy in enumerate((-0.14, 0.0, 0.14)):
            c = centre + up * dy + to_cam * 0.01
            rgb = [(0.85, 0.85, 0.82), (0.95, 0.7, 0.2), (0.35, 0.5, 0.85)][k]
            ellipse(c, 0.07, 0.05, rgb, 0.006, 16)
    return out


# MARK: The scene

def scene_base(s, size, pick):
    sc = R.Scene(s, size=size)
    sc.params(R.library_params(s))
    sc.add("build venue")
    for person in pick["seats"]:
        sc.add(person)
    sc.add("build seating")
    return sc


def setup(s):
    row = 0
    P = R.TAU * s["bowl"]["rows"][row]["radius"] / s["bowl"]["seatsPerRow"]
    arc = 6 * P
    b, _, _ = F.figure(PERSON)
    recipient = seat_frame(s, row, arc, b)
    neighbour = seat_frame(s, row, arc + 0.62, b, yaw=-0.08)
    seats = []
    rw = s["bowl"]["rows"][row]
    cx, cz = s["field"]["centre"]
    for a in (arc, arc + 0.62):
        t = s["bowl"]["startTurns"] - a / (R.TAU * rw["radius"])
        x, z = cx + rw["radius"] * math.sin(t * R.TAU), cz + rw["radius"] * math.cos(t * R.TAU)
        seats.append(f"seat {x:.3f} {rw['floor']} {z:.3f} {(t + 0.5) % 1:.5f} {F.seat_height(b, HEAD_TARGET):.3f} 1")
    # The cart on the route, a little before its closest pass, so the flight crosses the view diagonally.
    best = None
    for k in range(3600):
        x, z, heading = R.ring_point(s, k / 3600)
        d = math.hypot(x - recipient.o[0], -z - recipient.o[2])
        if best is None or d < best[0]:
            best = (d, k / 3600)
    x, z, heading = R.ring_point(s, best[1] - 0.035)
    return dict(recipient=recipient, neighbour=neighbour, seats=seats, car=(x, z, heading), muzzle=v(x, 1.9, -z))


def frame_lines(s, pick, age, cam_eye, phase=None, first_person=False):
    """Everything in the demonstration at one delivery age (negative ages are before the shot). In first person the
    recipient's own body and cloud are left out, as the eye sits inside the head."""
    out = []
    x, z, heading = pick["car"]
    out.append(f"car {x:.3f} {z:.3f} {heading:.5f} 0 0 0 0 0 1 1 0")
    if phase is None:
        phase = "rest" if age < -LIFT_TO_SHOT else ("reel" if age < -60 else ("request" if age < 0 else "catch"))
    catching = 0 <= age < 90
    # The chapter 22 table: at rest happy and facing the field; the reel pensive with the gaze up; the request whistling
    # with the reach; the catch happy.
    gaze = (0, 0)
    if phase == "rest":
        pose, signal, holding = "seated", "happy", False
    elif phase == "reel":
        pose, signal, holding, gaze = "seated", "pensive", True, (0, 0.3)
    elif phase == "request":
        pose, signal, holding = "request", "whistling", False
    else:
        pose, signal, holding = ("receiving", "happy", False) if catching else ("seated", "happy", False)
        gaze = (0, 0.4) if catching else (0, 0)
    person = Person(PERSON, pick["recipient"], pose, signal, gaze=gaze, holding=holding)
    if not first_person:
        out += person.lines()
    neighbour = Person(PERSON, pick["neighbour"], "seated", "happy")
    out += neighbour.lines()
    if age >= 48 and not first_person:
        out += marks_lines(person)
    if phase in ("reel", "request"):
        # The rim and the head share the incident cue: it flashes every 15 ticks from the hand lift while live.
        lit = ((LIFT_TO_SHOT + age) // 15) % 2 == 0
        out += collectible_lines(person, lit, signal, tilt_at(LIFT_TO_SHOT + age))
    if (age < 60 or phase in ("reel", "request")) and phase != "rest" and not first_person:
        out += cloud_lines(pick["recipient"].world(v(*person.anchors.thought)), cam_eye, "reel" if phase == "reel" else "hotDog")
    if age >= 0:
        states = F.pieces(age, grip_position=GRIP, holds=catching and age >= 30)
        for wave in range(4):
            for position in range(4):
                kind, slot, progress = states[wave * 4 + position]
                if kind in ("waiting", "cleared"):
                    continue
                to_hand = wave == 0 and position == GRIP and catching
                if kind == "held":
                    rest = person.resting(pick["muzzle"], wave, position, grip=True)
                    c, ax, ay, az = (v(*rest.centre), v(*rest.ax), v(*rest.ay), v(*rest.az))
                elif kind == "travelling":
                    # The grip piece flies to the receiving hand; the others to their slots (DeliveryArt.rest).
                    rest = person.resting(pick["muzzle"], wave, position, grip=to_hand)
                    flight = F.travel(pick["muzzle"], tuple(rest.centre), wave, position, progress)
                    settled = F.settle(flight, rest, progress)
                    c, ax, ay, az = (v(*settled.centre), v(*settled.ax), v(*settled.ay), v(*settled.az))
                else:
                    rest = person.resting(pick["muzzle"], wave, position)
                    c, ax, ay, az = (v(*rest.centre), v(*rest.ax), v(*rest.ay), v(*rest.az))
                    if kind == "falling":
                        t = progress * (72 - 48) / 60
                        c = c - v(0, min(1.6, 0.5 * 9.8 * t * t), 0)
                        spin = progress * math.pi * 0.8
                        ax, ay = ax * math.cos(spin) + ay * math.sin(spin), ay * math.cos(spin) - ax * math.sin(spin)
                out += hot_dog_lines(c, ax, ay, az)
    return out, person


def camera(eye, target, fov):
    return f"camera persp {fmt(eye)} {fmt(target)} {fov}"


def wave_centre(pick, age):
    """The mean position of the wave halfway through its travel at this age (ages 15, 21, 27 and 33)."""
    wave = (age - 15) // 6
    person = Person(PERSON, pick["recipient"], "receiving", "happy")
    points = []
    for position in range(4):
        rest = person.resting(pick["muzzle"], wave, position, grip=wave == 0 and position == GRIP)
        points.append(v(*F.travel(pick["muzzle"], tuple(rest.centre), wave, position, 0.5).centre))
    return sum(points) / 4


def views(pick, age=None):
    r, n = pick["recipient"], pick["neighbour"]
    head = r.world(v(0, 1.0, 0))
    between = (r.o + n.o) / 2
    front = r.b * -1
    close_eye = between + front * 3.9 + v(0, 1.45, 0) + (n.o - r.o) * 0.2
    close_target = between + v(0, 1.05, 0)
    seat_eye = head + r.b * 0.35 + v(0, 0.25, 0)
    mid = (pick["muzzle"] + head) / 2
    path = unit(head - pick["muzzle"])
    side = unit(np.cross(path, v(0, 1, 0)))
    side_eye = mid + side * 11 + v(0, 1.5, 0)
    later_eye = between + front * 4.5 + r.r * -2.6 + v(0, 1.9, 0)
    # The miniature on the holder's palm, from the field side, close enough to read its face and tilt: held up in
    # front of the chest while the reel spins, on the lap hand while the other arm reaches.
    requesting = age is not None and -60 <= age < 0
    holder = Person(PERSON, r, "request" if requesting else "seated", "pensive", holding=not requesting)
    mini_target = r.world(v(*holder.anchors.leftGrip) + v(0, 0.025 + 0.15, 0))
    mini_eye = mini_target + front * 0.95 + v(0, 0.1, 0) + r.r * 0.12
    out = {"close": (close_eye, close_target, 36), "seat": (seat_eye, pick["muzzle"] + v(0, 0.5, 0), 52),
           "side": (side_eye, mid + v(0, 0.6, 0), 58), "later": (later_eye, between + v(0, 0.8, 0), 26),
           "mini": (mini_eye, mini_target, 20)}
    if age is not None and 15 <= age <= 33:
        # The wave in flight, from the recipient's eyes and from beside its path.
        c = wave_centre(pick, age)
        eye = r.world(v(*Person(PERSON, r, "receiving", "happy").anchors.gaze))
        out["seat"] = (eye, c, 22)
        out["side"] = (c + side * 3.2 + v(0, 0.35, 0), c, 42)
    return out


def shot(s, exe, pick, age, view, size, name, outdir, phase=None):
    eye, target, fov = views(pick, age)[view]
    sc = scene_base(s, size, pick)
    sc.add(camera(eye, target, fov))
    lines, _ = frame_lines(s, pick, age, eye, phase, first_person=view == "seat")
    for line in lines:
        sc.add(line)
    return R.render(exe, sc, name, outdir)


def sheet(outdir):
    s = R.survey()
    exe = R.build_renderer()
    pick = setup(s)
    size = (420, 320)
    lift = -LIFT_TO_SHOT
    story = [("At rest: happy, facing the field", lift - 20, None), ("Reel spinning: pensive, miniature on the palm", -120, None),
             ("Food requested: whistling, reaching arm", -20, None), ("Age 0: catch pose, hand free, happy", 0, None),
             ("Age 30: first wave lands, one in the grip", 30, None), ("Age 42: twelve arrived", 42, None),
             ("Age 48: sixteen, one in the grip; marks committed", 48, None), ("Age 60: loose pieces fall; marks show", 60, None)]
    rows = [[], []]
    for i, (text, age, phase) in enumerate(story):
        img = shot(s, exe, pick, age, "close", size, f"m1-close-{i}", outdir, phase)
        rows[0 if i < 4 else 1].append(R.label(img, text, "recipient right, neighbour (same artwork) left"))
    mini = []
    for ticks, degrees in ((0, "0"), (4, "+7"), (10, "-3"), (18, "0")):
        img = shot(s, exe, pick, lift + ticks, "mini", (320, 320), f"m1-mini-{ticks}", outdir)
        mini.append(R.label(img, f"Hand lift +{ticks}: head {degrees} degrees", "pensive like its holder; rim on the cue"))
    img = shot(s, exe, pick, -20, "mini", (320, 320), "m1-mini-request", outdir)
    mini.append(R.label(img, "Request: whistling like its holder", "the head upright again"))
    rows.append(mini)
    seat = []
    for age in (15, 21, 27, 33):
        img = shot(s, exe, pick, age, "seat", (320, 320), f"m1-seat-{age}", outdir)
        seat.append(R.label(img, f"Age {age}: wave {(age - 15) // 6 + 1} halfway", "from the recipient's eyes"))
    rows.append(seat)
    side = []
    for age in (15, 21, 27, 33):
        img = shot(s, exe, pick, age, "side", (320, 320), f"m1-side-{age}", outdir)
        side.append(R.label(img, f"Age {age}: wave {(age - 15) // 6 + 1} from beside its path", "four paths a quarter turn apart"))
    rows.append(side)
    end = shot(s, exe, pick, 90, "close", size, "m1-close-90", outdir)
    later = shot(s, exe, pick, 600, "later", size, "m1-later", outdir, phase="after")
    rows.append([R.label(end, "Age 90: catch over, marks stay", "food gone; the neighbour clean"),
                 R.label(later, "Later visit, another camera: same person marked", "neighbour clean; no food left")])
    path = os.path.join(outdir, "delivery.jpg")
    print(R.sheet_rows(rows, "Revision 3, milestone 1: one delivery in Field (thought, miniature, receiving hand, waves, grip, first marks)", path))


def film(outdir, fps=30):
    """The first demonstration as one clip: the hand lift and the miniature's study up close, the reel and the request,
    the waves arriving, a cut to beside the path mid-flight and back, the first marks, then a later visit."""
    s = R.survey()
    exe = R.build_renderer()
    pick = setup(s)
    os.makedirs(outdir, exist_ok=True)
    fixed = views(pick)
    lift = -LIFT_TO_SHOT
    segments = [("mini", range(lift - 6, lift + 24), "the hand lift: the miniature's head study, rim on the cue"),
                ("close", range(lift + 24, 0, 4), "reel spinning, then the request"),
                ("close", range(0, 36), "the catch: hand free, then the first waves and the grip"),
                ("cut", range(36, 48), "cut: another camera during the last wave"),
                ("close", range(48, 100), "back: the full pile at 48, the fall, the first marks"),
                ("later", [600] * 24, "a later visit")]
    frames = []
    for view, ages, caption in segments:
        for age in ages:
            name = f"m1-film-{len(frames):03d}"
            if view == "cut":
                eye, target, fov = fixed["later"]
                sc = scene_base(s, (640, 400), pick)
                sc.add(camera(eye, target, fov))
                lines, _ = frame_lines(s, pick, age, eye)
                for line in lines:
                    sc.add(line)
                img = R.render(exe, sc, name, outdir)
            elif view == "later":
                img = frames[-1][1] if frames and frames[-1][0] == "later" else shot(s, exe, pick, age, "later", (640, 400), name, outdir, "after")
            else:
                img = shot(s, exe, pick, age, view, (640, 400), name, outdir)
            when = f"age {age:+d} ticks" if age >= 0 else f"{-age} ticks before the delivery"
            frames.append((view, img, R.label(img, when, caption)))
    h, w = frames[0][2].shape[:2]
    path = os.path.join(outdir, "delivery.mp4")
    proc = subprocess.Popen(["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "bgr24", "-s", f"{w}x{h}", "-r", str(fps),
                             "-i", "-", "-c:v", "libx264", "-preset", "veryfast", "-crf", "20", "-pix_fmt", "yuv420p", path],
                            stdin=subprocess.PIPE)
    for _, _, img in frames:
        proc.stdin.write(np.ascontiguousarray(img[:h, :w]).tobytes())
    proc.stdin.close()
    proc.wait()
    print(path, len(frames), "frames")


if __name__ == "__main__":
    args = sys.argv[1:]
    out = args[args.index("--out") + 1] if "--out" in args else os.path.join(R.BUILD, "out")
    {"sheet": sheet, "film": film}[args[0] if args else "sheet"](out)
