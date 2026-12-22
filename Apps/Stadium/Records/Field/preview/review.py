#!/usr/bin/env python3
"""Revision 2 review renders: build scene files for the FieldConstruction preview renderer and compose sheets.

The renderer links the same C library the app links, so every mesh here is the mesh the app builds. People,
occupants and the delivery mount are stand-ins marked as such; the board shows a plain test surface.

    python3 -I Apps/Stadium/Records/Field/preview/review.py SHEET [--out DIR]

Sheets are defined at the bottom of this file. Ride views mirror TurretCamera exactly (eye 9 m behind the cart,
3.2 m up, aimed at the board with the accepted 10 degree yaw offset and pitch rule) on the standard 390 x 844
portrait picture.
"""

import json
import math
import os
import subprocess
import sys

import cv2
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
STADIUM = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
SURVEY = os.path.join(HERE, "..", "survey.json")
TAU = 2 * math.pi
BUILD = os.environ.get("FC_BUILD", "/tmp/fc-review")


def build_renderer():
    os.makedirs(BUILD, exist_ok=True)
    exe = os.path.join(BUILD, "render")
    sources = [os.path.join(STADIUM, "Sources", "FieldConstruction", f) for f in sorted(os.listdir(os.path.join(STADIUM, "Sources", "FieldConstruction"))) if f.endswith(".c")]
    sources.append(os.path.join(HERE, "render.c"))
    cmd = ["gcc", "-std=c11", "-O3", "-march=native", "-ffast-math", "-Wall", "-Wextra", "-Wno-unused-parameter",
           "-I" + os.path.join(STADIUM, "Sources", "FieldConstruction", "include"), "-I" + os.path.join(STADIUM, "Sources", "FieldConstruction"),
           *sources, "-lm", "-o", exe]
    subprocess.run(cmd, check=True)
    return exe


def survey():
    with open(SURVEY, encoding="utf-8") as f:
        return json.load(f)


def library_params(s, extra=None):
    """The accepted-build values the app passes to the library, from the survey."""
    p = {
        "field.cx": s["field"]["centre"][0], "field.cz": s["field"]["centre"][1], "field.edge": s["field"]["fieldEdge"],
        "field.diamondZ": s["field"]["diamondCentre"][1], "field.dirtHalfDiagonal": s["field"]["dirtDiamondHalfDiagonal"],
        "field.grassHalfDiagonal": s["field"]["infieldGrassHalfDiagonal"], "field.moundZ": s["field"]["mound"][2],
        "field.moundY": s["field"]["mound"][1],
        "route.radius": s["route"]["ringRadius"], "route.half": s["route"]["roadHalf"], "rail.half": s["route"]["railHalf"],
        "rows": len(s["bowl"]["rows"]), "seats": s["bowl"]["seatsPerRow"], "start": s["bowl"]["startTurns"],
        "aisle.every": 8, "aisle.half": s["bowl"]["aisleHalfWidth"], "bay.count": len(s["bowl"]["accessibleSeats"]),
        "bay.clear": s["bowl"]["bayClear"], "garden.first": s["bowl"]["garden"]["firstSeat"], "garden.seats": s["bowl"]["garden"]["seats"],
        "A": s["people"]["A"],
        "board.x": s["board"]["centre"][0], "board.y": s["board"]["centre"][1], "board.z": s["board"]["centre"][2],
        "board.width": s["board"]["width"], "board.height": s["board"]["height"], "board.facing": s["board"]["facingTurns"],
        "board.faceOffset": s["board"]["faceOffset"],
        "car.wheelBack": s["car"]["wheels"]["back"], "car.wheelFront": s["car"]["wheels"]["front"], "car.wheelSide": s["car"]["wheels"]["side"],
        "car.wheelRadius": s["car"]["wheels"]["radius"], "car.wheelHeight": s["car"]["wheels"]["centreHeight"], "car.rideHeight": s["car"]["rideHeight"],
    }
    for i, row in enumerate(s["bowl"]["rows"]):
        p[f"row{i}.radius"] = row["radius"]
        p[f"row{i}.floor"] = row["floor"]
    # The home club's name for the clubhouse lettering, as the app passes it from the team recipe.
    name = "PAPER LANTERNS"
    p["fascia.text.length"] = len(name)
    for i, ch in enumerate(name):
        p[f"fascia.text.{i}"] = ord(ch)
    for i, seat in enumerate(s["bowl"]["accessibleSeats"]):
        p[f"bay{i}.seat"] = seat
    if extra:
        p.update(extra)
    return p


def bearing(dx, dz):
    a = math.atan2(dx, dz) / TAU
    return a + 1 if a < 0 else a


def ride_camera(s, x, z, zoom=1.0):
    """TurretCamera in scene coordinates for a cart at stadium (x, z)."""
    cam = s["camera"]
    jx, jy, jz = s["board"]["centre"]
    yaw = (bearing(jx - x, jz - z) + cam["yawOffsetDegrees"] / 360) % 1
    fx, fz = math.sin(yaw * TAU), math.cos(yaw * TAU)
    eye = (x - fx * cam["behind"], cam["up"], z - fz * cam["behind"])
    d = (jx - eye[0], jy - eye[1], jz - eye[2])
    elev = math.atan2(d[1], math.hypot(d[0], d[2])) / TAU
    lo, hi = cam["pitchRangeDegrees"]
    pitch = min(hi / 360, max(lo / 360, elev - cam["pitchBelowDegrees"] / 360))
    cp = math.cos(pitch * TAU)
    look = (cp * math.sin(yaw * TAU), math.sin(pitch * TAU), cp * math.cos(yaw * TAU))
    target = tuple(eye[i] + look[i] * 10 for i in range(3))
    fov = 2 * math.degrees(math.atan(cam["tanHalfV"] * zoom))
    return (eye[0], eye[1], -eye[2]), (target[0], target[1], -target[2]), fov


def ring_point(s, turns_from_start, offset=0.0):
    """A cart position on the route: turns travelled from the start, positive along the direction of travel."""
    r = s["route"]["ringRadius"] + offset
    cx, cz = s["field"]["centre"]
    a = (s["route"]["startTurns"] - turns_from_start) * TAU
    x, z = cx + r * math.sin(a), cz + r * math.cos(a)
    heading = (s["route"]["startTurns"] - turns_from_start - 0.25) % 1  # tangent along decreasing bearing
    return x, z, heading


def seat_xyz(s, row, k, arc=0.0):
    r = s["bowl"]["rows"][row]["radius"]
    cx, cz = s["field"]["centre"]
    t = s["bowl"]["startTurns"] - k / s["bowl"]["seatsPerRow"] - arc / (TAU * r)
    a = t * TAU
    return cx + r * math.sin(a), s["bowl"]["rows"][row]["floor"], cz + r * math.cos(a), (t + 0.5) % 1


class Scene:
    def __init__(self, s, size=(390, 844), ss=2):
        self.s = s
        self.lines = [f"size {size[0]} {size[1]}", f"ss {ss}"]
        # Daylight from high on the first-base side of the outfield (chapter 15).
        self.lines.append("sun 0.42 0.78 -0.46")
        self.lines.append("shadow 0 -45 175")
        self.lines.append("fog 1100")

    def params(self, p):
        for k, v in p.items():
            self.lines.append(f"param {k} {v}")

    def add(self, line):
        self.lines.append(line)

    def crowd(self, rows=None, bearing_range=None):
        """Stand-ins for every interactive seat and their companions, with fitted seat slots (see layout())."""
        for person in layout(self.s):
            if rows is not None and person["row"] not in rows:
                continue
            if bearing_range is not None:
                b = ((person["heading"] + 0.5) % 1 + 0.5) % 1 - 0.5
                if not (bearing_range[0] <= b <= bearing_range[1]):
                    continue
            x, fl, z, h = person["x"], person["floor"], person["z"], person["heading"]
            if person["kind"] == 2:
                self.add(f"wheelchair {x:.3f} {fl} {z:.3f} {h:.5f}")
                self.add(f"figure seated {x:.3f} {fl} {z:.3f} {h:.5f} {person['look']} 0.48")
                self.add(f"seat {x:.3f} {fl} {z:.3f} {h:.5f} 0.48 2")
            else:
                self.add(f"figure seated {x:.3f} {fl} {z:.3f} {h:.5f} {person['look']} {person['contact']:.3f}")
                self.add(f"seat {x:.3f} {fl} {z:.3f} {h:.5f} {person['contact']:.3f} 1")

    def write(self, path, out):
        self.lines.append(f"out {out}")
        self.lines.append("render")
        with open(path, "w", encoding="utf-8") as f:
            f.write("\n".join(self.lines) + "\n")


def layout(s):
    """A stand-in family layout: every interactive seat, plus one to three neighbours at the accepted pitch on
    either side, skipping aisles, accessible bays and other groups (the app uses its own seeded VenueLayout)."""
    out = []
    rows = s["bowl"]["rows"]
    n = s["bowl"]["seatsPerRow"]
    pitch_c = 0.62
    for row, rw in enumerate(rows):
        L = TAU * rw["radius"]
        P = L / n
        reserved = []
        for k in range(3, n, 8):
            mid = (k + 0.5) * P
            reserved.append((mid - 0.85, mid + 0.85))
        if row == 0:
            for k in s["bowl"]["accessibleSeats"]:
                reserved.append((k * P - 0.4, k * P + 0.45 + s["bowl"]["bayClear"] + 0.05))
        taken = []
        for k in range(n):
            arc = k * P
            wheel = row == 0 and k in s["bowl"]["accessibleSeats"]
            child = (k * 7 + row * 3) % 9 == 0
            look = (row * 64 + k) % 6 + (100 if child else 0)
            contact = 0.66 if child else 0.48
            out.append(dict(row=row, arc=arc, kind=2 if wheel else 1, contact=contact, look=look))
            taken.append((arc - 0.31, arc + 0.31))
            if wheel:
                continue
            size = 1 + (k + row) % 3
            side = 1 if (k + row) % 2 == 0 else -1
            placed = 0
            for step in range(1, 5):
                if placed >= size:
                    break
                for sgn in (side, -side):
                    if placed >= size:
                        break
                    a = arc + sgn * step * pitch_c
                    span = (a - 0.31, a + 0.31)
                    if any(span[0] < r1 and span[1] > r0 for r0, r1 in reserved + taken):
                        continue
                    if abs(a - arc) > 3.0:
                        continue
                    kid = (k + step + row) % 4 == 0
                    out.append(dict(row=row, arc=a, kind=1, contact=0.64 if kid else 0.48, look=(look + step) % 6 + (100 if kid else 0)))
                    taken.append(span)
                    placed += 1
    cx, cz = s["field"]["centre"]
    for person in out:
        rw = rows[person["row"]]
        t = s["bowl"]["startTurns"] - person["arc"] / (TAU * rw["radius"])
        a = t * TAU
        person["x"], person["z"] = cx + rw["radius"] * math.sin(a), cz + rw["radius"] * math.cos(a)
        person["floor"] = rw["floor"]
        person["heading"] = (t + 0.5) % 1
    return out


def render(exe, scene, name, outdir):
    os.makedirs(outdir, exist_ok=True)
    txt = os.path.join(BUILD, name + ".txt")
    ppm = os.path.join(BUILD, name + ".ppm")
    scene.write(txt, ppm)
    subprocess.run([exe, txt], check=True)
    img = cv2.imread(ppm, cv2.IMREAD_COLOR)
    return img


def label(img, text, sub=None):
    out = img.copy()
    h = 30 if not sub else 48
    bar = np.full((h, out.shape[1], 3), 24, np.uint8)
    cv2.putText(bar, text, (8, 21), cv2.FONT_HERSHEY_SIMPLEX, 0.55, (235, 235, 235), 1, cv2.LINE_AA)
    if sub:
        cv2.putText(bar, sub, (8, 41), cv2.FONT_HERSHEY_SIMPLEX, 0.42, (175, 175, 175), 1, cv2.LINE_AA)
    return np.vstack([bar, out])


def sheet_rows(rows, title, path, gap=8):
    width = max(sum(i.shape[1] for i in row) + gap * (len(row) + 1) for row in rows)
    height = sum(max(i.shape[0] for i in row) + gap for row in rows) + 56
    canvas = np.full((height, width, 3), 245, np.uint8)
    cv2.putText(canvas, title, (10, 36), cv2.FONT_HERSHEY_SIMPLEX, 0.9, (30, 30, 30), 2, cv2.LINE_AA)
    y = 56
    for row in rows:
        x = gap
        for img in row:
            canvas[y:y + img.shape[0], x:x + img.shape[1]] = img
            x += img.shape[1] + gap
        y += max(i.shape[0] for i in row) + gap
    cv2.imwrite(path, canvas, [cv2.IMWRITE_JPEG_QUALITY, 88])
    return path


def sheet(images, cols, title, path):
    h = max(i.shape[0] for i in images)
    w = max(i.shape[1] for i in images)
    rows = (len(images) + cols - 1) // cols
    canvas = np.full((rows * (h + 8) + 56, cols * (w + 8) + 8, 3), 245, np.uint8)
    cv2.putText(canvas, title, (10, 36), cv2.FONT_HERSHEY_SIMPLEX, 0.9, (30, 30, 30), 2, cv2.LINE_AA)
    for i, img in enumerate(images):
        r, c = divmod(i, cols)
        y, x = 56 + r * (h + 8), 8 + c * (w + 8)
        canvas[y:y + img.shape[0], x:x + img.shape[1]] = img
    cv2.imwrite(path, canvas, [cv2.IMWRITE_JPEG_QUALITY, 88])
    return path


# MARK: Sheets


def sheet_overview(exe, s, outdir, extra=None, tag="overview"):
    shots = []
    p = library_params(s, extra)
    # An inspection aerial (development camera only) and the ride views around one lap.
    sc = Scene(s, size=(760, 560))
    sc.params(p)
    sc.add("camera persp 150 140 120 0 0 -45 46")
    sc.add("build venue")
    shots.append(label(render(exe, sc, tag + "-aerial", outdir), "Inspection camera, from behind first base", "development view only"))
    for i, (turns, title) in enumerate([(0.0, "Opening (ride view)"), (0.125, "Toward right field"), (0.30, "Closest display pass"), (0.6, "Third-base side")]):
        x, z, heading = ring_point(s, turns)
        eye, tgt, fov = ride_camera(s, x, z)
        sc = Scene(s)
        sc.params(p)
        sc.add(f"camera persp {eye[0]:.3f} {eye[1]:.3f} {eye[2]:.3f} {tgt[0]:.3f} {tgt[1]:.3f} {tgt[2]:.3f} {fov:.3f}")
        sc.add("build venue")
        sc.crowd()
        sc.add("build seating")
        sc.add("board")
        sc.add(f"car {x:.3f} {z:.3f} {heading:.5f} 0 0 0 0 {heading:.5f} 1 0")
        img = render(exe, sc, f"{tag}-ride{i}", outdir)
        shots.append(label(img, title, f"cart at ({x:.1f}, {z:.1f}), 390x844 portrait"))
    return shots


def car_scene(s, size, camera, lifts=(0, 0, 0, 0), turret=0.0, paint=0, silhouette=False, extra=None, ground=True, roll=0.0):
    sc = Scene(s, size=size, ss=3)
    sc.params(library_params(s, extra))
    sc.add("sun 0.45 0.80 -0.40")
    sc.add("shadow 0 0 6")
    if camera.startswith("camera ortho"):
        sc.add("fog 1000000")
    if silhouette:
        sc.add("silhouette 1")
    sc.add(camera)
    if ground and not silhouette:
        sc.add("plane 0 30 0.30 0.42 0.33")
    l = " ".join(f"{v:.4f}" for v in lifts)
    sc.add(f"car 0 0 0 {l} {turret:.4f} 1 {paint} {roll:.4f}")
    return sc


CAR_VIEWS = [
    ("Left side", (620, 300), "camera ortho 0 1.05 0 1 0 0 0 1 0 1.35"),
    ("Right side", (620, 300), "camera ortho 0 1.05 0 -1 0 0 0 1 0 1.35"),
    ("Front", (300, 300), "camera ortho 0 1.2 0 0 0 1 0 1 0 1.45"),
    ("Rear", (300, 300), "camera ortho 0 1.2 0 0 0 -1 0 1 0 1.45"),
    ("Top", (300, 520), "camera ortho 0 1 0 0 -1 0 0 0 -1 2.1"),
    ("Front three-quarter", (420, 300), "camera persp -4.2 2.3 -4.8 0 0.8 0 34"),
    ("Rear three-quarter", (420, 300), "camera persp 4.4 2.6 5.2 0 0.8 0 34"),
]


def sheet_car(exe, s, outdir, paint=0, tag="car", lifts=(0, 0, 0, 0), turret=0.0, title="Car"):
    tiles = []
    for name, size, camera in CAR_VIEWS:
        for sil in (False, True):
            if sil and name not in ("Left side", "Front", "Rear", "Top"):
                continue
            sc = car_scene(s, size, camera, lifts=lifts, turret=turret, paint=paint, silhouette=sil)
            img = render(exe, sc, f"{tag}-{name.replace(' ', '-').lower()}{'-sil' if sil else ''}", outdir)
            tiles.append(label(img, name + (" (unlit silhouette)" if sil else ""), None))
    return tiles


def ride_scene(s, turns, extra=None, paint=0, lifts=(0, 0, 0, 0), turret=None, crowd=True, size=(390, 844), zoom=1.0):
    x, z, heading = ring_point(s, turns)
    eye, tgt, fov = ride_camera(s, x, z, zoom)
    sc = Scene(s, size=size)
    sc.params(library_params(s, extra))
    sc.add(f"camera persp {eye[0]:.3f} {eye[1]:.3f} {eye[2]:.3f} {tgt[0]:.3f} {tgt[1]:.3f} {tgt[2]:.3f} {fov:.3f}")
    sc.add("build venue")
    if crowd:
        sc.crowd()
        sc.add("build seating")
    sc.add("board")
    l = " ".join(f"{v:.4f}" for v in lifts)
    sc.add(f"car {x:.3f} {z:.3f} {heading:.5f} {l} {heading if turret is None else turret:.5f} 1 {paint} 0")
    return sc, (x, z, heading)


def sheet_first(exe, s, outdir, extra=None, paint=0, tag="first", positions=None):
    """The first review (README): a roof bay, a seated group and the unpainted ride car in the player view."""
    tiles = []
    positions = positions or [(0.0, "Opening loop, start"), (0.04, "Leaving the infield"), (0.30, "Closest display pass"),
                              (0.5, "Far side of the loop")]
    for i, (turns, title) in enumerate(positions):
        sc, (x, z, h) = ride_scene(s, turns, extra, paint=paint)
        tiles.append(label(render(exe, sc, f"{tag}-ride{i}", outdir), title, f"accepted ride view, cart at ({x:.1f}, {z:.1f})"))
    return tiles


def sheet_bay(exe, s, outdir, extra=None):
    """Inspection views (development camera only) of one covered bay, a seated group and the car."""
    tiles = []
    p = library_params(s, extra)
    cx, cz = s["field"]["centre"]
    # (bearing of the camera, its radius and height, bearing and height looked at, field of view, title)
    shots = [(0.335, 36, 4.0, 0.31, 9.0, 50, "Covered bay, seated groups and the unpainted car", True),
             (0.31, 20, 9.0, 0.31, 14.0, 60, "Bays, roof bearings and trusses", False),
             (0.392, 60, 4.2, 0.402, 2.6, 34, "Accessible bay, landing and aisle (seat 6)", False)]
    for i, (bc, rc, hc, bt, ht, fov, title, car) in enumerate(shots):
        ex, ez = cx + rc * math.sin(bc * TAU), cz + rc * math.cos(bc * TAU)
        rt = 80 if i < 2 else 70
        tx, tz = cx + rt * math.sin(bt * TAU), cz + rt * math.cos(bt * TAU)
        sc = Scene(s, size=(760, 520))
        sc.params(p)
        sc.add(f"camera persp {ex:.2f} {hc:.2f} {-ez:.2f} {tx:.2f} {ht:.2f} {-tz:.2f} {fov}")
        sc.add("build venue")
        sc.crowd()
        sc.add("build seating")
        if car:
            b = 0.322
            rx, rz = cx + 50 * math.sin(b * TAU), cz + 50 * math.cos(b * TAU)
            sc.add(f"car {rx:.2f} {rz:.2f} {(b + 0.25) % 1:.4f} 0 0 0 0 {(b + 0.25) % 1:.4f} 1 0 0")
        tiles.append(label(render(exe, sc, f"bay{i}", outdir), title, "inspection camera (development only)"))
    sc = Scene(s, size=(760, 520))
    sc.params(p)
    sc.add("camera persp 120 170 -150 0 0 -40 48")
    sc.add("build venue")
    sc.add("board")
    tiles.append(label(render(exe, sc, "bay-aerial", outdir), "Whole roof outline", "inspection camera (development only)"))
    return tiles


def project(eye, tgt, fov, size, point):
    """Screen position of a scene point in a ride picture, or None when behind the eye."""
    f = np.array(tgt) - np.array(eye)
    f /= np.linalg.norm(f)
    r = np.cross(f, [0, 1, 0]); r /= np.linalg.norm(r)
    u = np.cross(r, f)
    v = np.array(point) - np.array(eye)
    d = v @ f
    if d <= 0.1:
        return None
    t = math.tan(math.radians(fov) / 2)
    x = (v @ r) / d / (t * size[0] / size[1])
    y = (v @ u) / d / t
    return (size[0] / 2 * (1 + x), size[1] / 2 * (1 - y))


def sightlines(exe, s, outdir, extra=None, step_deg=6, size=(390, 844)):
    """G02/G03/I01 evidence: rays from every ride eye to the board's corners and centre, to every visible head and
    torso target, and along each delivery lob from the muzzle to visible heads. Stand-ins never block."""
    rays = []
    people = [q for q in layout(s) if True]
    interactive = []
    rows = s["bowl"]["rows"]
    n = s["bowl"]["seatsPerRow"]
    cx, cz = s["field"]["centre"]
    for row, rw in enumerate(rows):
        for k in range(n):
            t = s["bowl"]["startTurns"] - k / n
            a = t * TAU
            x, z = cx + rw["radius"] * math.sin(a), cz + rw["radius"] * math.cos(a)
            interactive.append((row, k, x, rw["floor"], z))
    corners = [(32.332, 30.75, 125.0223), (53.1181, 30.75, 113.025), (53.1181, 17.25, 113.025), (32.332, 17.25, 125.0223)]
    centre = tuple(s["board"]["centre"])
    for deg in range(0, 360, step_deg):
        x, z, h = ring_point(s, deg / 360)
        eye, tgt, fov = ride_camera(s, x, z)
        # Board rays do not depend on the picture's aspect; the people tested do (wider pictures show more of them).
        for i, c in enumerate(corners + [centre]):
            # Corners are tested 0.25 m inside the active plane so the housing never counts.
            cc = np.array(c, dtype=float)
            if i < 4:
                cc = cc + (np.array(centre) - cc) * (0.25 / np.linalg.norm(np.array(centre) - cc))
            rays.append((f"board:{deg}:{i}", eye, (cc[0], cc[1], -cc[2])))
        muzzle = (x, 1.9, -z)
        for (row, k, px, fl, pz) in interactive:
            for part, hgt in (("head", 1.4), ("torso", 0.8)):
                pt = (px, fl + hgt, -pz)
                scr = project(eye, tgt, fov, size, pt)
                if scr is None or not (0 <= scr[0] <= size[0] and 92 <= scr[1] <= size[1]):
                    continue
                rays.append((f"{part}:{deg}:{row}-{k}", eye, pt))
                if part == "head" and deg % 12 == 0:
                    prev = muzzle
                    for j in range(1, 5):
                        kk = j / 4
                        q = (muzzle[0] + (pt[0] - muzzle[0]) * kk, muzzle[1] + (pt[1] - muzzle[1]) * kk + 2.5 * kk * (1 - kk), muzzle[2] + (pt[2] - muzzle[2]) * kk)
                        rays.append((f"lob:{deg}:{row}-{k}:{j}", prev, q))
                        prev = q
    path = os.path.join(BUILD, "sightlines.txt")
    with open(path, "w", encoding="utf-8") as f:
        for label_, a, b in rays:
            f.write(f"{label_} {a[0]:.3f} {a[1]:.3f} {a[2]:.3f} {b[0]:.3f} {b[1]:.3f} {b[2]:.3f}\n")
    sc = Scene(s, size=(16, 16))
    sc.params(library_params(s, extra))
    sc.add("build venue")
    for person in layout(s):
        sc.add(f"seat {person['x']:.3f} {person['floor']} {person['z']:.3f} {person['heading']:.5f} {person['contact']:.3f} {person['kind']}")
    sc.add("build seating")
    sc.add("board")
    sc.add(f"rays {path}")
    txt = os.path.join(BUILD, "sightlines-scene.txt")
    with open(txt, "w", encoding="utf-8") as f:
        f.write("\n".join(sc.lines) + "\n")
    out = subprocess.run([exe, txt], check=True, capture_output=True, text=True).stdout.splitlines()
    summary = {}
    blocked = []
    for line in out:
        lab = line.split()[0]
        kind = lab.split(":")[0]
        tot, bad = summary.get(kind, (0, 0))
        ok = line.endswith("clear")
        summary[kind] = (tot + 1, bad + (0 if ok else 1))
        if not ok:
            blocked.append(line)
    return summary, blocked


def framing(s, size=(390, 844), steps=3600):
    """I01 evidence: where the active plane and the housing envelope fall in the accepted ride picture round the lap."""
    cx, cy, cz = s["board"]["centre"]
    W, H = s["board"]["width"], s["board"]["height"]
    a = s["board"]["facingTurns"] * TAU
    n = np.array([math.sin(a), 0, math.cos(a)])
    right = np.cross([0, 1, 0], -n)
    right /= np.linalg.norm(right)
    centre = np.array([cx, cy, cz]) + n * s["board"]["faceOffset"]

    def pt(u, v, w=0.0):
        q = centre + right * u + np.array([0, 1, 0]) * v + n * w
        return (q[0], q[1], -q[2])
    band, lip, header, reach = 0.025 * H, 0.035 * H, 0.14 * H, 0.035 * H
    ox = W / 2 + band + lip
    active = [pt(sx * W / 2, sy * H / 2) for sx in (-1, 1) for sy in (-1, 1)]
    edges = {"left": pt(-ox, 0), "right": pt(ox, 0), "top": pt(0, H / 2 + header + 0.1, reach), "bottom": pt(0, -H / 2 - band - lip)}
    lines, rows = [], []
    for k in range(steps):
        t = k / steps
        x, z, _ = ring_point(s, t)
        eye, tgt, fov = ride_camera(s, x, z)

        def inside(p_):
            q = project(eye, tgt, fov, size, p_)
            return q is not None and 0 <= q[0] <= size[0] and 0 <= q[1] <= size[1]
        rows.append((t, math.dist((x, z), (cx, cz)), all(inside(q) for q in active), {k_: inside(q) for k_, q in edges.items()}))
    near = min(rows, key=lambda r_: r_[1])
    full = [r_ for r_ in rows if r_[2]]
    lines.append(f"picture {size[0]} x {size[1]}, {steps} ride positions")
    lines.append(f"closest pass: turns {near[0]:.4f}, {near[1]:.1f} m from the board centre; active plane fully in frame: {near[2]}; "
                 + ", ".join(f"housing {k_} in frame: {v_}" for k_, v_ in near[3].items()))
    lines.append(f"active plane fully in frame at {len(full)} positions (all at least {min(r_[1] for r_ in full):.0f} m away); "
                 f"housing left side in frame at {sum(1 for r_ in rows if r_[3]['left'])}, top at {sum(1 for r_ in rows if r_[3]['top'])}, "
                 f"bottom at {sum(1 for r_ in rows if r_[3]['bottom'])}, right at {sum(1 for r_ in rows if r_[3]['right'])}")
    lines.append("The accepted yaw offset puts the board's left edge at the frame edge from afar; the housing's left side follows it.")
    return lines


def sheet_plates(exe, s, outdir, extra=None, row=0, aisle_after=11):
    """I04 evidence: the seat-end plates at one aisle, seen from the aisle on either side and from the field."""
    rw = s["bowl"]["rows"][row]
    L = TAU * rw["radius"]
    cx, cz = s["field"]["centre"]

    def P(arc, rad, y):
        a = TAU * (s["bowl"]["startTurns"] - arc / L)
        return (cx + rad * math.sin(a), y, -(cz + rad * math.cos(a)))
    mid = (aisle_after + 0.5) * L / s["bowl"]["seatsPerRow"]
    r0, f0 = rw["radius"], rw["floor"]
    tiles = []
    for name, eye, tgt, fov, title in [
            ("right", P(mid + 0.6, r0 + 0.6, f0 + 1.0), P(mid - 0.95, r0, f0 + 0.25), 38, "Plate on the run's right end, from the aisle"),
            ("left", P(mid - 0.6, r0 + 0.6, f0 + 1.0), P(mid + 0.95, r0, f0 + 0.25), 38, "Plate on the run's left end, from the aisle"),
            ("aisle", P(mid, r0 - 4.0, f0 + 1.6), P(mid, r0 + 0.5, f0 + 0.4), 40, "Both plates from the field side")]:
        sc = Scene(s, size=(520, 400))
        sc.params(library_params(s, extra))
        sc.add("camera persp %.3f %.3f %.3f %.3f %.3f %.3f %d" % (eye + tgt + (fov,)))
        sc.add("build venue")
        sc.crowd()
        sc.add("build seating")
        tiles.append(label(render(exe, sc, f"plate-{name}", outdir), title, "inspection camera (development only)"))
    return tiles


PROP = {"hot dog": 0, "bun": 1, "mustard": 2, "ball": 3, "glove": 4, "bat": 5, "collectible body": 6, "collectible head": 7, "phone": 8}


def prop_scene(s, size, camera, props, detail=0, extra=None, lit=0, smooth=True, ground=-0.07, colors=None):
    """A prop study on a neutral ground: each entry of props is (name, x, y, z, yaw, pitch)."""
    sc = Scene(s, size=size, ss=3)
    sc.params(library_params(s, extra))
    for slot, rgb in (colors or {}).items():
        sc.add(f"color {slot} {rgb[0]} {rgb[1]} {rgb[2]}")
    sc.add("sky 0.80 0.83 0.86 0.93 0.93 0.92")
    sc.add("sun 0.35 0.85 0.40")
    sc.add("shadow 0 0 2")
    sc.add("fog 100000")
    sc.add(camera)
    sc.add(f"param prop.detail {detail}")
    sc.add(f"param prop.rings {14 if smooth else 6}")
    sc.add(f"param prop.segments {24 if smooth else 10}")
    sc.add(f"param collectible.lit {lit}")
    if ground is not None:
        sc.add(f"plane {ground} 3 0.74 0.74 0.72")
    for name, x, y, z, yaw, pitch in props:
        sc.add(f"prop {PROP[name]} {x} {y} {z} {yaw} {pitch} 1")
    return sc


def face_markers(sc, lift=0.0):
    """Review-only stand-ins for the collectible's eyes and mouth, which the app draws on its head."""
    u = 0.34 / 70
    cx, cy, cz, rx, ry, rz = 0, 49 * u, 0, 11.5 * u, 12.5 * u, 10.5 * u
    def face(a, b):
        d = math.sqrt(max(0.0, 1 - a * a - b * b))
        return (cx + a * rx, cy + b * ry + lift, cz - d * rz)
    for sx in (-1, 1):
        x, y, z = face(sx * 0.36, 0.12)
        sc.add(f"marker {x:.4f} {y:.4f} {z - 0.002:.4f} 0.0045 0.04 0.04 0.05")
    for k in range(-3, 4):
        x, y, z = face(k * 0.07, -0.42 - 0.03 * (1 - (k / 3) ** 2))
        sc.add(f"marker {x:.4f} {y:.4f} {z - 0.002:.4f} 0.0032 0.04 0.04 0.05")


def sheet_props(exe, s, outdir):
    """J evidence: every hand prop in close-up and at its working size, the collectible lit and unlit, the phone's
    face and back, and the serving-dish housing on the car."""
    tiles = []
    half = math.pi / 2
    shots = [
        ("Hot dog, side", (420, 260), "camera persp 0 0.01 0.95 0 0 0 26", [("hot dog", 0, 0, 0, 0, 0)], 0, 0),
        ("Hot dog, three-quarter", (420, 260), "camera persp 0.42 0.42 0.62 0 0 0 30", [("hot dog", 0, 0, 0, 0, 0)], 0, 0),
        ("Bun and mustard, standalone", (420, 260), "camera persp 0.3 0.42 0.82 0.02 -0.01 0 32",
         [("bun", -0.12, 0, 0, 0.3, 0), ("mustard", 0.2, -0.02, 0.06, 0, 0)], 0, 0),
        ("Ball, close", (300, 260), "camera persp 0.32 0.28 0.62 0 0 0 30", [("ball", 0, 0, 0, 0.4, 0.3)], 0, 0),
        ("Glove, pocket side", (300, 260), "camera persp 0.05 0.12 0.52 0 0.085 0 30", [("glove", 0, 0, 0, 0, 0)], 0, 0),
        ("Bat", (560, 200), "camera persp -0.48 0.18 1.25 -0.48 0 0 30", [("bat", 0, 0, 0, -half, half)], 0, 0),
        ("Collectible", (300, 300), "camera persp 0.18 0.24 -0.62 0 0.15 0 30",
         [("collectible body", 0, 0, 0, 0, 0), ("collectible head", 0, 0, 0, 0, 0)], 0, 0),
        ("Collectible, cue lit", (300, 300), "camera persp -0.18 0.24 -0.62 0 0.15 0 30",
         [("collectible body", 0, 0, 0, 0, 0), ("collectible head", 0, 0, 0, 0, 0)], 0, 1),
        ("Phone, screen and back", (420, 300), "camera persp 0.0 0.12 0.62 0 0.09 0 30",
         [("phone", -0.07, 0.09, 0, 0.35, -0.3), ("phone", 0.07, 0.09, 0, 3.14159 - 0.35, -0.3)], 0, 0),
    ]
    for i, (title, size, cam, props, detail, lit) in enumerate(shots):
        # The cue takes the package's colour (prop.collectible "lit").
        sc = prop_scene(s, size, cam, props, detail=detail, lit=lit, colors={"lit": (1, 0.231, 0.188)})
        if title.startswith("Collectible"):
            face_markers(sc)
        tiles.append(label(render(exe, sc, f"prop-{i}", outdir), title, "close study, detail 0"))
    # Working sizes: the hot dog at about 19 px long and the ball as the ride sees it, magnified with square pixels.
    # The ride picture resolves 844 px over its 60-degree height; these tiles keep that angular resolution.
    for i, (title, prop, dist) in enumerate([("Hot dog at about 19 px", "hot dog", 13.5), ("Ball at the ride's distance", "ball", 30.0)]):
        fov = 2 * math.degrees(math.atan(0.57735 * 26 / 844))
        sc = prop_scene(s, (40, 26), f"camera persp 0 0.0 {dist} 0 0 0 {fov:.4f}", [(prop, 0, 0, 0, 0, 0)], detail=1, smooth=False, ground=None)
        img = render(exe, sc, f"prop-far-{i}", outdir)
        tiles.append(label(cv2.resize(img, (img.shape[1] * 7, img.shape[0] * 7), interpolation=cv2.INTER_NEAREST), title, "far detail, pixels x 7"))
    sc = car_scene(s, (420, 300), "camera persp -1.9 3.1 -1.6 0 1.85 0.3 32", paint=1)
    tiles.append(label(render(exe, sc, "prop-dish", outdir), "Dispenser as a covered dish", "ride car, painted"))
    sc = car_scene(s, (420, 300), "camera persp -2.6 2.15 0.45 0 1.8 0.25 20", paint=1)
    tiles.append(label(render(exe, sc, "prop-dish-side", outdir), "Dispenser from the side", "rolled edge, scallops and knob"))
    return tiles


def distance_report(s, car_length=3.618):
    """K01 evidence: chapter 19's bands as switch distances per view, and the stadium display's marks per fixed cut on
    its smaller rendition. Sizes are longest projected dimensions in physical pixels; band 6 % either side."""
    A = s["people"]["A"]
    fine, coarse, band = 96.0, 24.0, 0.06
    tan_ride = s["camera"]["tanHalfV"]
    lines = [f"Distance treatment (chapter 19 bands: fine {fine:.0f} px, coarse {coarse:.0f} px; a switch holds within {band:.0%} of its cutoff)", ""]
    # The board's smallest and largest rendition round the lap in the accepted ride view.
    cx, cy, cz = s["board"]["centre"]
    a = s["board"]["facingTurns"] * TAU
    n = np.array([math.sin(a), 0, math.cos(a)])
    right = np.cross([0, 1, 0], -n)
    right /= np.linalg.norm(right)
    centre = np.array([cx, cy, cz]) + n * s["board"]["faceOffset"]
    H = s["board"]["height"]
    top, bottom = centre + np.array([0, H / 2, 0]), centre - np.array([0, H / 2, 0])
    size = (390, 844)
    tall = []
    for k in range(3600):
        x, z, _ = ring_point(s, k / 3600)
        eye, tgt, fov = ride_camera(s, x, z)
        qt = project(eye, tgt, fov, size, (top[0], top[1], -top[2]))
        qb = project(eye, tgt, fov, size, (bottom[0], bottom[1], -bottom[2]))
        if qt is not None and qb is not None:
            tall.append((abs(qb[1] - qt[1]), k / 3600, math.dist(eye, (centre[0], centre[1], -centre[2]))))
    lo, hi = min(tall), max(tall)
    scale = lo[0] * 3 / 270
    lines.append("Stadium display (board active plane, 480 x 270 feed) in the accepted ride view, iPhone portrait at 3x:")
    lines.append(f"  smallest rendition {lo[0]:.1f} pt tall at turns {lo[1]:.4f}, {lo[2]:.1f} m from the eye: {scale:.3f} physical px per feed px (DetailBands.feedScale)")
    lines.append(f"  largest rendition {hi[0]:.1f} pt tall at turns {hi[1]:.4f}, {hi[2]:.1f} m: {hi[0] * 3 / 270:.3f} px per feed px; the feed keeps the smaller scale")
    lines.append("")
    lines.append("World view: distance at which each switch turns on (shrinking: off a further 12 % or so out)")
    views = [("iPhone portrait 390 x 844 pt @3x", 2532), ("iPad 11-inch portrait 834 x 1194 pt @2x", 2388),
             ("iPad 11-inch landscape 1194 x 834 pt @2x", 1668), ("iPad mini landscape 1133 x 744 pt @2x", 1488)]
    for name, px in views:
        for zoom in (1.0, s["camera"]["zoomMax"]):
            t = tan_ride / zoom
            on_marks = A * px / (2 * t * fine * (1 + band))
            on_car = car_length * px / (2 * t * fine * (1 + band))
            lines.append(f"  {name}, zoom {zoom:g}: athletes' numbers and cap devices within {on_marks:5.1f} m; car fine paint within {on_car:5.1f} m")
    lines.append("")
    # Fixed press-box cuts (Cameras.fromPressBox): picture height at the target, athletes at their survey spots.
    press = (0.0, 14.0, -30.0)
    f = s["fielders"]
    spots = {"pitcher": (0.0, s["field"]["mound"][2])}
    for k_ in ("batter", "catcher", "umpire", "first", "second", "short", "third", "left", "centre", "right"):
        spots[k_] = tuple(f[k_])
    cuts = [("pitcher (mound)", (0.0, 1.0, s["field"]["mound"][2]), 3.5), ("plate", (-0.3, 0.85, -0.3), 3.5),
            ("first", (18.45, 1.0, 19.7), 4.5), ("second", (0.0, 1.0, 35.0), 8.0), ("third", (-18.4, 1.0, 18.3), 4.5)]
    feed_px = 270 * scale
    lines.append(f"Stadium display, fixed cuts on the smaller rendition ({feed_px:.1f} physical px tall): athletes in the picture, size in px.")
    lines.append("  A cut decides each mark by the cutoff alone; while the program runs, a switch holds inside its band.")
    for name, target, picture in cuts:
        D = math.dist(press, target)
        tan_h = picture / 2 / D
        fwd = np.subtract(target, press) / D
        r = np.cross(fwd, [0, 1, 0]); r /= np.linalg.norm(r)
        up = np.cross(r, fwd)
        shown, hidden = [], []
        for who, (x, z) in spots.items():
            mid = np.array([x, A / 2, z]) - press
            depth = float(np.dot(mid, fwd))
            if depth <= 0.5:
                continue
            u, v = float(np.dot(mid, r)) / depth / (tan_h * 16 / 9), float(np.dot(mid, up)) / depth / tan_h
            if abs(u) > 1.05 or abs(v) > 1.2:
                continue
            px = A * feed_px / (2 * depth * tan_h)
            near = " (inside the band)" if abs(px - fine) < fine * band else ""
            (shown if px >= fine else hidden).append(f"{who} {px:.0f}{near}")
        lines.append(f"  {name:16s} marks on: {', '.join(shown) or '-'}; off: {', '.join(hidden) or '-'}")
    ball = 2 * 0.2 * feed_px / 6
    lines.append(f"  ball shot: the display ball spans {ball:.0f} px at a constant 6 m picture, under the coarse band, so it shows no seam arcs;"
                 f" athletes at the ball's depth span {A * feed_px / 6:.0f} px, so marks show only for those much nearer the press box")
    lines.append(f"  pitcher and plate cuts: the display ball spans {2 * 0.2 * feed_px / 3.5:.0f} px at the target, so its seam arcs show there")
    return lines


def sheet_qualify(exe, s, outdir):
    """K01 evidence: the accepted ride view round the lap in colour and grayscale, the deepest seating shade, the bright
    opening, and the car's fine paint on either side of its detail switch (24 m with a 6 % band each way)."""
    tiles = {"colour": [], "grey": [], "other": []}
    for turns in (0.05, 0.25, 0.4167, 0.70):
        for grey in (False, True):
            sc, _ = ride_scene(s, turns, paint=1)
            if grey:
                sc.add("grey 1")
            img = render(exe, sc, f"k-ride-{turns}-{int(grey)}", outdir)
            img = cv2.resize(img, (img.shape[1] * 2 // 3, img.shape[0] * 2 // 3), interpolation=cv2.INTER_AREA)
            tiles["grey" if grey else "colour"].append(label(img, f"Ride view, turns {turns:.2f}" + (" (grayscale)" if grey else "")))
    shade = Scene(s, size=(520, 360))
    shade.params(library_params(s))
    shade.add("camera persp 0 4.2 -10 0 7.5 32 40")
    shade.add("build venue")
    shade.crowd()
    shade.add("build seating")
    shade.add("board")
    tiles["other"].append(label(render(exe, shade, "k-shade", outdir), "Deepest shade: behind home plate", "inspection camera (development only)"))
    bright = Scene(s, size=(520, 360))
    bright.params(library_params(s))
    bright.add("camera persp 12 2.2 -70 30 12 -120 52")
    bright.add("build venue")
    bright.crowd()
    bright.add("build seating")
    bright.add("board")
    tiles["other"].append(label(render(exe, bright, "k-bright", outdir), "Bright opening: the open end and the board", "inspection camera (development only)"))
    # The car where its length spans the fine band in the reference view (3.618 m over 96 physical px of 2532 at a
    # 60-degree lens: 82.6 m), through one telephoto camera with the fine paint on and off: what changes when it flips.
    dist, fov = 82.6, 4.0
    frames = []
    for shown in (1, 0):
        sc = car_scene(s, (300, 360), f"camera persp {-dist * 0.6:.2f} {dist * 0.25:.2f} {-dist * 0.75:.2f} 0 0.9 0 {fov}", paint=1,
                       extra={"car.detail": shown})
        frames.append(render(exe, sc, f"k-detail-{shown}", outdir))
        tiles["other"].append(label(frames[-1], f"Car at 82.6 m, fine paint {'on' if shown else 'off'}",
                                    "96 px long in the ride view; band 6 %"))
    wheel = car_scene(s, (300, 360), "camera persp -2.4 0.55 -1.9 -0.85 0.34 -1.1 24", paint=1)
    tiles["other"].append(label(render(exe, wheel, "k-wheel", outdir), "Wheel: metal ring, brushed spokes",
                                "preview shading; RealityKit finishes on device"))
    changed = cv2.absdiff(frames[0], frames[1]).max(axis=2) > 24
    # This camera shows 360 px over 4 degrees; the reference ride view 2532 physical px over 60. Areas shrink by the square.
    scale = (360.0 / fov) / (2532.0 / 60.0)
    tiles["note"] = (f"detail switch: {int(changed.sum())} of {changed.size} telephoto pixels change "
                     f"(about {changed.sum() / scale ** 2:.0f} physical pixels of the reference ride view)")
    return tiles


def sheet_identity(exe, s, outdir, extra=None, grey=False):
    """I01, I03, I04 evidence: the board housing at the closest pass and obliquely, the clubhouse lettering and an
    entrance plate. Inspection cameras are development views only."""
    tiles = []
    p = library_params(s, extra)
    tag = "idg" if grey else "id"
    def scene(size, camera, crowd=False, hide=()):
        sc = Scene(s, size=size)
        sc.params(p)
        if grey:
            sc.add("grey 1")
        for slot in hide:
            sc.add(f"hide {slot}")
        sc.add(camera)
        sc.add("build venue")
        if crowd:
            sc.crowd()
            sc.add("build seating")
        sc.add("board")
        return sc
    # The closest display pass in the accepted ride view.
    sc, (x, z, h) = ride_scene(s, 0.30, extra, paint=1)
    if grey:
        sc.add("grey 1")
    tiles.append(label(render(exe, sc, f"{tag}-ride", outdir), "Closest display pass (ride view)", "housing inside the frame; active plane clear"))
    shots = [((760, 520), "camera persp 20 14 -70 43 22 -119.5 42", "Board housing, oblique from the third-base side"),
             ((760, 520), "camera persp 52 20 -86 43 23 -119.5 40", "Board housing, from below right"),
             ((760, 520), "camera persp 18.3 9 -79.4 39.3 10.5 -118.9 26", "Clubhouse lettering and mark (large treatment)"),
             ((760, 520), "camera persp 57.13 8.0 -16.14 72.37 9.3 -8.44 16", "Entrance plate on a lintel (small treatment)")]
    for i, (size, cam, title) in enumerate(shots):
        tiles.append(label(render(exe, scene(size, cam, crowd=(i == 3)), f"{tag}-shot{i}", outdir), title, "inspection camera (development only)"))
    # I04: the same clubhouse with the identity paint layer disabled; the sign underneath must read as finished.
    tiles.append(label(render(exe, scene(shots[2][0], shots[2][1], hide=("lettering", "home", "homeAccent")), f"{tag}-bare", outdir),
                       "Clubhouse with the identity layer disabled", "lettering and marks hidden; the fascia panel is complete"))
    return tiles


if __name__ == "__main__":
    which = sys.argv[1] if len(sys.argv) > 1 else "overview"
    outdir = sys.argv[sys.argv.index("--out") + 1] if "--out" in sys.argv else os.path.join(BUILD, "out")
    exe = build_renderer()
    s = survey()
    if which == "overview":
        shots = sheet_overview(exe, s, outdir)
        aerial, rides = shots[0], shots[1:]
        top = sheet([aerial], 1, "Field r2 venue (work in progress)", os.path.join(outdir, "overview-aerial.jpg"))
        sheet(rides, 4, "Ride views", os.path.join(outdir, "overview-rides.jpg"))
        print(top)
    elif which == "sightlines":
        size = (int(sys.argv[sys.argv.index("--size") + 1]), int(sys.argv[sys.argv.index("--size") + 2])) if "--size" in sys.argv else (390, 844)
        summary, blocked = sightlines(exe, s, outdir, size=size)
        for kind, (tot, bad) in sorted(summary.items()):
            print(f"{kind}: {tot} rays, {bad} blocked")
        for line in blocked[:40]:
            print("  ", line)
        name = "sightlines.txt" if size == (390, 844) else f"sightlines-{size[0]}x{size[1]}.txt"
        with open(os.path.join(outdir, name), "w", encoding="utf-8") as f:
            f.write(f"picture {size[0]} x {size[1]}\n")
            for kind, (tot, bad) in sorted(summary.items()):
                f.write(f"{kind}: {tot} rays, {bad} blocked\n")
            f.writelines(line + "\n" for line in blocked)
    elif which == "props":
        t = sheet_props(exe, s, outdir)
        print(sheet_rows([[t[0], t[1], t[2]], [t[3], t[4], t[6], t[7]], [t[5], t[8]], [t[9], t[10], t[11], t[12]]],
                         "Field r2 props: food, ball, equipment, collectible, phone and dispenser (J)", os.path.join(outdir, "props.jpg")))
    elif which == "qualify":
        t = sheet_qualify(exe, s, outdir)
        print(t["note"])
        with open(os.path.join(outdir, "feed.txt"), "w", encoding="utf-8") as fh:
            fh.write("\n".join(distance_report(s) + ["", t["note"]]) + "\n")
        print(sheet_rows([t["colour"], t["grey"], t["other"]], "Field r2 qualification: ride views, grayscale, shade, opening and a detail switch (K01)",
                         os.path.join(outdir, "qualify.jpg")))
    elif which == "plates":
        print(sheet(sheet_plates(exe, s, outdir), 3, "Field r2 seat-end plates at an aisle (I04, small treatment)",
                    os.path.join(outdir, "seat-plates.jpg")))
    elif which == "framing":
        lines = framing(s)
        print("\n".join(lines))
        with open(os.path.join(outdir, "framing.txt"), "w", encoding="utf-8") as f:
            f.write("\n".join(lines) + "\n")
    elif which == "car":
        t = sheet_car(exe, s, outdir)
        # left, left-sil, right, front, front-sil, rear, rear-sil, top, top-sil, 3/4 front, 3/4 rear
        rows = [[t[0], t[1]], [t[2], t[10]], [t[3], t[4], t[5], t[6]], [t[7], t[8], t[9]]]
        print(sheet_rows(rows, "Field r2 car: unpainted fit study (H01)", os.path.join(outdir, "car-unpainted.jpg")))
    elif which == "identity":
        t = sheet_identity(exe, s, outdir)
        print(sheet_rows([[t[0], t[1]], [t[2], t[3]], [t[4], t[5]]], "Field r2 identity: board housing, clubhouse and entrance marks (I01, I04)",
                         os.path.join(outdir, "identity.jpg")))
        g = sheet_identity(exe, s, outdir, grey=True)
        print(sheet_rows([[g[0], g[1]], [g[2], g[3]], [g[4], g[5]]], "Field r2 identity in grayscale (I03, I04)",
                         os.path.join(outdir, "identity-grey.jpg")))
    elif which == "ridepaint":
        tiles = sheet_first(exe, s, outdir, paint=1, tag="ridepaint",
                            positions=[(0.0, "Opening loop, start"), (0.17, "Right field"), (0.30, "Closest display pass"), (0.62, "Third-base side")])
        print(sheet(tiles, 4, "Field r2 car in the accepted ride view", os.path.join(outdir, "ride-paint.jpg")))
    elif which == "carpaint":
        t = sheet_car(exe, s, outdir, paint=1, tag="carpaint")
        rows = [[t[0], t[2]], [t[9], t[10]], [t[3], t[5], t[7]]]
        print(sheet_rows(rows, "Field r2 car: paint, insignia and seams (H03)", os.path.join(outdir, "car-paint.jpg")))
    elif which == "first":
        tiles = sheet_first(exe, s, outdir)
        print(sheet(tiles, 4, "First review: roof, seated groups and the unpainted car in the accepted ride view", os.path.join(outdir, "first-ride.jpg")))
        tiles = sheet_bay(exe, s, outdir)
        print(sheet(tiles, 2, "First review: covered bay, seated group, car and roof outline (inspection)", os.path.join(outdir, "first-bay.jpg")))
