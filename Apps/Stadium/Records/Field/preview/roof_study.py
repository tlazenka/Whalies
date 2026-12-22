#!/usr/bin/env python3
"""Chapter 29 study (Revision 3 milestone 4): the roof, the glass and the outfield opening, N01 and N02 evidence.

Builds the venue the app builds (the same C library, with the survey's measurements and the package's study values)
and measures it: the ridge in plan against the 80 A study, the glazing bay against its study, the venue's seams,
support and canopy gaps (venue_check.c), the board's four active corners from every ride eye, and the long view: low
roofs over the near parapet, the opening's middle third, towers against the ball's path and the display, and posts
crossing distant forms during a pass. N02's subjects are followed against glazing, skyline and dark entrances at the
smallest final display size.

    python3 -I Apps/Stadium/Records/Field/preview/roof_study.py check            prints the checks; exits 1 on a failure
    python3 -I Apps/Stadium/Records/Field/preview/roof_study.py sheets [--out DIR] writes the review sheets (the N02
                                                                                    sheet uses the last check's results)
    python3 -I Apps/Stadium/Records/Field/preview/roof_study.py variants [--baseline STADIUM_DIR]
        measures the last check's N02 placements again: against another build (an Apps/Stadium tree, for example the
        milestone 3 branch from git archive), with darker glass and with an unlit ball
"""

import json
import math
import os
import subprocess
import sys

import cv2
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fcfig  # noqa: E402
import review as R  # noqa: E402

STADIUM = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
RECIPES = os.path.join(STADIUM, "Sources", "StadiumKit", "Resources", "Skins", "field", "recipes")
BUILD = R.BUILD
TAU = 2 * math.pi
S = R.survey()
A = S["people"]["A"]
# The smallest final display: a Mac Catalyst window at its 420 x 820 pt minimum on a 1x screen is 820 px tall; the
# review frames are 390 x 844 at one pixel per point (3 % taller), so a feature at least one pixel wide here is at least
# that on every supported display (a portrait iPhone shows the same frame at 1170 x 2532).
SMALL = (390, 844)
SMALL_PX_PER_TAN = SMALL[1] / 2 / S["camera"]["tanHalfV"]


# MARK: Inputs


def package_size():
    """The study values the app passes from the package, in the order FieldGeometry.venueParameters applies them."""
    out = {}
    for name in ["field-shell", "field-tiers", "field-seat-row", "field-aisle", "field-bay", "field-garden", "field-turf", "field-board"]:
        path = os.path.join(RECIPES, name + ".json")
        if os.path.exists(path):
            with open(path, encoding="utf-8") as f:
                out.update(json.load(f)["parameters"].get("size", {}))
    return out


def params():
    return R.library_params(S, package_size())


def geometry(p):
    """The venue's derived measurements (fc_venue.c read_venue and roof)."""
    rows = S["bowl"]["rows"]
    conc = rows[-1]["floor"]
    wallR = rows[-1]["radius"] + 0.4 + p.get("shell.walk", 1.5) * A
    T = p.get("shell.thickness", 0.6)
    piers = int(p.get("shell.piers", 94))
    cap = conc + p.get("shell.cap", 2.8) * A
    Rb = wallR + T / 2 + 0.2
    cz = S["field"]["centre"][1]
    dz = p.get("roof.referenceZ", 0.0) - cz
    W = 2 * math.sqrt(Rb * Rb - dz * dz)
    fold = W / 2 - p.get("roof.fold", 0.40) * W
    g = dict(conc=conc, wallR=wallR, T=T, piers=piers, cap=cap, Rb=Rb, W=W, fold=fold, cz=cz,
             rise=p.get("roof.rise", 0.08) * W, depth=p.get("roof.depth", 0.05) * W, yb=cap + 0.7,
             lintel=conc + p.get("shell.lintelHigh", 1.6) * A, glassTop=conc + p.get("shell.glassTop", 2.6) * A,
             pier=p.get("shell.pier", 0.2) * A, parapet=conc + p.get("shell.parapet", 0.62) * A)
    trusses = []
    for k in range(int(p.get("roof.firstPier", 24)), int(p.get("roof.lastPier", 44)) + 1, int(p.get("roof.everyPier", 2))):
        a = k / piers * TAU
        x, z = Rb * math.sin(a), cz + Rb * math.cos(a)
        trusses.append(dict(pier=k, z=z, first=x, third=-x))
    g["trusses"] = trusses
    return g


# MARK: N01 · roof in plan


def roof_plan(p, mesh):
    g = geometry(p)
    lines, ok = [], True
    lines.append("Roof alignment (chapter 29 study, fitted to the accepted bay; A = %.3f m):" % A)
    span80 = 80
    f1, f2 = 0.40 * span80, 0.60 * span80
    lines.append(f"  study: span 80 A, fold {f1:.0f} A from the first-base bearing and {f2:.0f} A from the other; both bearings "
                 f"4 A inward at the next bay leave {f1 - 4:.0f} A and {f2 - 4:.0f} A, the fold unmoved: a straight ridge")
    lines.append(f"  this venue: reference span W {g['W']:.2f} m ({g['W'] / A:.1f} A) at home plate, fold at x = {g['fold']:.2f} m, "
                 f"{0.40 * g['W'] / A:.1f} A from the first-base bearing and {0.60 * g['W'] / A:.1f} A from the other")
    lines.append("  truss  pier   z (m)   span (A)  first-base offset (A)  other offset (A)  bearings moved in (A)")
    prev = None
    for t in g["trusses"]:
        span, o1, o2 = (t["first"] - t["third"]) / A, (t["first"] - g["fold"]) / A, (g["fold"] - t["third"]) / A
        step = "" if prev is None else f"{(prev['first'] - t['first']) / A:6.2f} / {(t['third'] - prev['third']) / A:6.2f}"
        lines.append(f"  {g['trusses'].index(t):5d} {t['pier']:5d} {t['z']:8.2f} {span:9.2f} {o1:14.2f} {o2:18.2f}        {step}")
        # The study's rule: the offsets fall by exactly the bearings' inward steps.
        if prev is not None:
            d1 = (prev["first"] - g["fold"]) / A - o1 - (prev["first"] - t["first"]) / A
            d2 = (g["fold"] - prev["third"]) / A - o2 - (t["third"] - prev["third"]) / A
            ok &= abs(d1) < 1e-9 and abs(d2) < 1e-9
        prev = t
    # The built ridge: the crest of the deck's top surface at every station along it (the deck's own plan only, not the
    # canopies or the fall behind the last truss).
    pos, tri = mesh["roof"]
    v = pos[np.unique(tri)]
    r = np.hypot(v[:, 0], v[:, 2] - g["cz"])
    keep = (r < g["Rb"] + 0.5) & (v[:, 2] <= g["trusses"][0]["z"] + 2.5) & (v[:, 2] >= g["trusses"][-1]["z"] - 0.01)
    v = v[keep]
    zs, counts = np.unique(np.round(v[:, 2], 3), return_counts=True)
    zs = zs[counts >= 8]   # stations carry a corner on every purlin line; eave cuts carry one or two
    dev, level = 0.0, []
    for z in zs:
        row = v[np.abs(v[:, 2] - z) < 1e-3]
        top = row[np.argmax(row[:, 1])]
        dev = max(dev, abs(top[0] - g["fold"]))
        level.append(top[1])
    level = np.array(level)
    ok &= dev < 0.002 and level.max() - level.min() < 0.002
    lines.append(f"  built ridge: the deck's crest at {len(zs)} stations from the end overhang to the last truss lies {dev * 1000:.2f} mm or "
                 f"less off x = {g['fold']:.2f} m and level to {(level.max() - level.min()) * 1000:.2f} mm "
                 f"({level.mean():.2f} m up): straight in plan")
    return ok, lines


def glazing_fit(p, mesh):
    """Measure one covered bay's frames from the mesh against the chapter 29 study."""
    g = geometry(p)
    pos, tri = mesh["mullion"]
    k = 30  # a covered bay on the first-base side under the roof
    t0, t1 = k / g["piers"], (k + 1) / g["piers"]
    tm = (t0 + t1) / 2
    cx, cz = 0.0, g["cz"]
    out = np.array([math.sin(tm * TAU), math.cos(tm * TAU)])
    along = np.array([out[1], -out[0]])
    c = pos[tri].mean(axis=1)
    rel = c[:, [0, 2]] - np.array([cx, cz])
    r = rel @ out
    mid = (c[:, 1] > g["lintel"] + 0.2) & (c[:, 1] < g["glassTop"] - 0.2)
    halfBay = g["wallR"] * math.sin(math.pi / g["piers"])
    sel = mid & (np.abs(rel @ along) < halfBay) & (r > g["wallR"] - 0.5) & (r < g["wallR"] + 0.5)
    pts = pos[np.unique(tri[sel])]
    s = (pts[:, [0, 2]] - np.array([cx, cz])) @ along
    # Vertical members: cluster the along-wall coordinates of their corners (a member's two sides lie within 0.1 m).
    s = np.sort(np.unique(np.round(s, 4)))
    members, start = [], s[0]
    for a, b in zip(s[:-1], s[1:]):
        if b - a > 0.5:
            members.append((start, a))
            start = b
    members.append((start, s[-1]))
    widths = [b - a for a, b in members]
    gaps = [members[i + 1][0] - members[i][1] for i in range(len(members) - 1)]
    # The glass plane's distance behind the wall face, on this bay.
    gpos, gtri = mesh["wallGlass"]
    gc = gpos[gtri].mean(axis=1)
    grel = gc[:, [0, 2]] - np.array([cx, cz])
    gsel = (np.abs(grel @ along) < halfBay) & (grel @ out > g["wallR"] - 1) & (grel @ out < g["wallR"] + 1) & (gc[:, 1] > g["lintel"])
    recess = float(np.median(grel[gsel] @ out)) - g["wallR"] * math.cos(math.pi / g["piers"])
    # The clear opening between the pier faces on the bay's chord.
    opening = 2 * g["wallR"] * math.sin(math.pi * (1 / g["piers"] - 2 * (g["pier"] / 2 / g["wallR"] / TAU)))
    lines = ["Glazing (chapter 29 study across a 2.80 A opening; this bay measured from the mesh):"]
    lines.append(f"  clear opening {opening / A:.3f} A ({opening:.3f} m) between pier faces; the accepted 94-pier shell gives "
                 f"{opening / A:.2f} A, so the panes take the difference")
    lines.append(f"  members across the opening, metres: " + ", ".join(f"{w:.3f}" for w in widths))
    lines.append(f"  clear panes between them, metres: " + ", ".join(f"{w:.3f}" for w in gaps))
    jambs = [widths[0] - 0.02, widths[-1] - 0.02]   # each jamb runs 2 cm into its pier
    mulls = widths[1:-1]
    ok = len(gaps) == 4 and len(mulls) == 3
    ok &= all(abs(j / A - 0.02) < 0.002 for j in jambs) and all(abs(m / A - 0.04) < 0.002 for m in mulls)
    ok &= all(abs(gp - gaps[0]) < 0.002 for gp in gaps) and abs(recess / A - 0.12) < 0.01
    lines.append(f"  four panes of {np.mean(gaps) / A:.3f} A (study 0.66 A), three mullions of {np.mean(mulls) / A:.3f} A (0.04 A), "
                 f"two jambs of {np.mean(jambs) / A:.3f} A (0.02 A), glass {recess / A:.3f} A behind the wall face (0.12 A)")
    lines.append("  one sheet of glass per bay, held between the piers: each bay keeps its own reflection and the piers break it")
    return ok, lines


def venue_checks(p):
    exe = os.path.join(BUILD, "venue_check")
    lib = os.path.join(STADIUM, "Sources", "FieldConstruction")
    sources = sorted(os.path.join(lib, f) for f in os.listdir(lib) if f.endswith(".c"))
    subprocess.run(["gcc", "-std=c11", "-O3", "-march=native", "-w", "-I" + os.path.join(lib, "include"), *sources,
                    os.path.join(HERE, "venue_check.c"), "-lm", "-o", exe], check=True)
    path = os.path.join(BUILD, "venue-params.txt")
    with open(path, "w", encoding="utf-8") as f:
        f.write("".join(f"param {k} {v}\n" for k, v in p.items()))
    text = subprocess.run([exe, path, "all"], check=True, capture_output=True, text=True).stdout
    lines = text.splitlines()
    coincident = int(next(l for l in lines if l.startswith("seams:")).split("(")[1].split()[0])
    floating = int(next(l for l in lines if l.startswith("support:")).split(";")[-1].split()[0])
    canopy = [l for l in lines if l.strip().startswith("canopy")]
    separate = all("from the next canopy" in l or "no canopy" in l for l in canopy)
    clear = []
    for l in canopy:
        for part in l.split(":")[1].split(","):
            if " m from" in part:
                clear.append(float(part.split()[0]))
    ok = coincident == 0 and floating == 0 and separate and min(clear) > 1.0
    return ok, text.rstrip().splitlines()


def corner_rays(exe, p, step_deg=2):
    """The board's four active corners (0.25 m inside the plane) and its centre from every ride eye and home plate,
    against the venue, seating and board housing."""
    corners = [tuple(c) for c in S["board"]["corners"]["stadium"]]
    centre = tuple(S["board"]["centre"])
    eyes = []
    for deg in range(0, 360, step_deg):
        x, z, _ = R.ring_point(S, deg / 360)
        eye, _, _ = R.ride_camera(S, x, z)
        eyes.append((f"ride{deg}", eye))
    eyes.append(("home", (0.0, 1.7, -0.0)))
    rays = []
    for name, eye in eyes:
        for i, c in enumerate(corners + [centre]):
            cc = np.array(c, dtype=float)
            if i < 4:
                cc = cc + (np.array(centre) - cc) * (0.25 / np.linalg.norm(np.array(centre) - cc))
            rays.append((f"{name}:{i}", eye, (cc[0], cc[1], -cc[2])))
    path = os.path.join(BUILD, "corner-rays.txt")
    with open(path, "w", encoding="utf-8") as f:
        for lab, a, b in rays:
            f.write(f"{lab} {a[0]:.3f} {a[1]:.3f} {a[2]:.3f} {b[0]:.3f} {b[1]:.3f} {b[2]:.3f}\n")
    sc = R.Scene(S, size=(16, 16))
    sc.params(p)
    sc.add("build venue")
    for person in R.layout(S):
        sc.add(f"seat {person['x']:.3f} {person['floor']} {person['z']:.3f} {person['heading']:.5f} {person['contact']:.3f} {person['kind']}")
    sc.add("build seating")
    sc.add("board")
    sc.add(f"rays {path}")
    txt = os.path.join(BUILD, "corner-rays-scene.txt")
    with open(txt, "w", encoding="utf-8") as f:
        f.write("\n".join(sc.lines) + "\n")
    out = subprocess.run([exe, txt], check=True, capture_output=True, text=True).stdout.splitlines()
    blocked = [l for l in out if not l.endswith("clear")]
    lines = [f"Board corners: {len(out)} rays from {len(eyes)} eyes (every {step_deg} degrees of the ride and home plate) "
             f"to the four active corners 0.25 m inside the plane and its centre: {len(blocked)} blocked"]
    lines += ["  " + b for b in blocked[:10]]
    return not blocked, lines


def ride_sightlines(exe, p):
    summary, blocked = R.sightlines(exe, S, BUILD, extra=package_size())
    lines = ["Ride sight lines (G02, I01, as Revision 2 measured them): " +
             "; ".join(f"{k} {tot} rays, {bad} blocked" for k, (tot, bad) in sorted(summary.items()))]
    lines += ["  " + b for b in blocked[:10]]
    return not blocked, lines


# MARK: N02 and the long view · cameras, distant forms and lines of sight


def ride_eye(turns):
    x, z, _ = R.ring_point(S, turns)
    eye, tgt, fov = R.ride_camera(S, x, z)
    return np.array([eye[0], eye[1], -eye[2]]), np.array([tgt[0], tgt[1], -tgt[2]]), fov


def basis(eye, target):
    f = target - eye
    f = f / np.linalg.norm(f)
    r = np.cross(f, [0, 1, 0])
    r = r / np.linalg.norm(r)
    return f, r, np.cross(r, f)


def to_screen(eye, target, fov, pts, size=SMALL):
    """Stadium points to pixels in a picture (y down); points behind the eye come back as nan."""
    f, r, u = basis(eye, target)
    # Stadium coordinates are left-handed against the scene: mirror z before the scene's right-handed basis.
    def scene(v):
        v = np.array(v, dtype=float)
        v[..., 2] *= -1
        return v
    e, t = scene(eye), scene(target)
    f, r, u = basis(e, t)
    d = scene(pts) - e
    depth = d @ f
    k = math.tan(math.radians(fov) / 2)
    x = (d @ r) / depth / (k * size[0] / size[1])
    y = (d @ u) / depth / k
    out = np.stack([size[0] / 2 * (1 + x), size[1] / 2 * (1 - y)], axis=-1)
    out[depth <= 0.1] = np.nan
    return out


def distant_forms(mesh):
    """Distant blocks, towers and the ridge from the mesh. Faces sharing corners make one box; boxes stacked on one plan
    centre make one form (a block with its slab, a tower with its band and cap)."""
    tris = []
    for slot in ("distant", "distantFar", "ridge", "recess"):
        if slot not in mesh:
            continue
        pos, tri = mesh[slot]
        c = pos[tri].mean(axis=1)
        far = np.hypot(c[:, 0], c[:, 2] - 45) > 120
        tris += [pos[t] for t in tri[far]]
    tris = np.array(tris)
    ridge = np.hypot(tris.mean(axis=1)[:, 0], tris.mean(axis=1)[:, 2] - 45) > 600
    parent = list(range(len(tris)))

    def find(x):
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x
    corner = {}
    for i in np.where(~ridge)[0]:
        for q in np.round(tris[i] * 1000).astype(np.int64):
            key = tuple(q)
            if key in corner:
                a, b = find(i), find(corner[key])
                if a != b:
                    parent[a] = b
            else:
                corner[key] = i
    boxes = {}
    for i in np.where(~ridge)[0]:
        boxes.setdefault(find(i), []).append(i)
    boxes = [np.array(v) for v in boxes.values()]
    centres = [tris[b].reshape(-1, 3).mean(axis=0) for b in boxes]
    forms = []
    for b, c in zip(boxes, centres):
        for f in forms:
            if np.hypot(f["centre"][0] - c[0], f["centre"][2] - c[2]) < 0.5:
                f["members"] = np.concatenate([f["members"], b])
                break
        else:
            forms.append(dict(centre=c, members=b))
    out = []
    for f in forms:
        pts = tris[f["members"]].reshape(-1, 3)
        l, h = pts.min(axis=0), pts.max(axis=0)
        foot = math.hypot(h[0] - l[0], h[2] - l[2])
        out.append(dict(kind="tower" if h[1] > 22 and foot < 12 else "roof", lo=l, hi=h, pts=pts, tris=tris[f["members"]]))
    return out, tris[ridge]


class Sight:
    """Lines of sight against the venue (venue_check) and the board housing's outline (a rectangle in the board plane)."""

    def __init__(self, p):
        self.params = os.path.join(BUILD, "venue-params.txt")
        with open(self.params, "w", encoding="utf-8") as f:
            f.write("".join(f"param {k} {v}\n" for k, v in p.items()))
        self.exe = os.path.join(BUILD, "venue_check")
        b = S["board"]
        a = b["facingTurns"] * TAU
        self.n = np.array([math.sin(a), 0, math.cos(a)])
        self.right = np.cross([0, 1, 0], -self.n)
        self.right /= np.linalg.norm(self.right)
        self.centre = np.array(b["centre"]) + self.n * b["faceOffset"]
        H, W = b["height"], b["width"]
        self.half = (W / 2 + (0.025 + 0.035) * H, H / 2 + 0.14 * H, H / 2 + (0.025 + 0.035) * H)  # sides, top, bottom

    def board_outline(self):
        w, top, bottom = self.half
        c, r, up = self.centre, self.right, np.array([0, 1.0, 0])
        return np.array([c - r * w + up * top, c + r * w + up * top, c + r * w - up * bottom, c - r * w - up * bottom])

    def through_board(self, a, b):
        d = b - a
        den = d @ self.n
        if abs(den) < 1e-9:
            return False
        t = ((self.centre - a) @ self.n) / den
        if not 0 < t < 1:
            return False
        q = a + d * t - self.centre
        w, top, bottom = self.half
        return abs(q @ self.right) <= w and -bottom <= q[1] <= top

    def first(self, pairs):
        """The first face each line meets: (slot, distance), the board as ("board", distance), or None for open sky."""
        path = os.path.join(BUILD, "sight-rays.txt")
        with open(path, "w", encoding="utf-8") as f:
            for i, (a, b) in enumerate(pairs):
                f.write(f"r{i} {a[0]:.3f} {a[1]:.3f} {a[2]:.3f} {b[0]:.3f} {b[1]:.3f} {b[2]:.3f}\n")
        out = subprocess.run([self.exe, self.params, "rays", path], check=True, capture_output=True, text=True).stdout.splitlines()
        res = []
        for line, (a, b) in zip([l for l in out if l.startswith("r")], pairs):
            parts = line.split()
            hit = None if parts[1] == "clear" else (parts[2], float(parts[3]))
            a, b = np.array(a), np.array(b)
            d = b - a
            den = d @ self.n
            if abs(den) > 1e-9:
                t = ((self.centre - a) @ self.n) / den
                if 0 < t < 1 and self.through_board(a, b) and (hit is None or t * np.linalg.norm(d) < hit[1]):
                    hit = ("board", float(t * np.linalg.norm(d)))
            res.append(hit)
        return res

    def clear(self, pairs):
        path = os.path.join(BUILD, "sight-rays.txt")
        with open(path, "w", encoding="utf-8") as f:
            for i, (a, b) in enumerate(pairs):
                f.write(f"r{i} {a[0]:.3f} {a[1]:.3f} {a[2]:.3f} {b[0]:.3f} {b[1]:.3f} {b[2]:.3f}\n")
        out = subprocess.run([self.exe, self.params, "rays", path], check=True, capture_output=True, text=True).stdout.splitlines()
        res = [l.endswith("clear") for l in out if l.startswith("r")]
        return [ok and not self.through_board(np.array(a), np.array(b)) for ok, (a, b) in zip(res, pairs)]


def throws(eye, target, release=(-0.25, 2.15, 18.44)):
    """The ball's usual paths from the ride (Game.flick and releaseBall): thrown away from the camera along its compass,
    a little to either side, at the core's launch angle and every speed up to the cap; flown until it lands."""
    pz = dict(launch=math.radians(25), g=9.8, vmax=32.0)
    f = target - eye
    way0 = math.atan2(f[0], f[2])
    paths = []
    for side in (-30, -15, 0, 15, 30):
        way = way0 + math.radians(side)
        for v in range(8, 33, 4):
            run, up = v * math.cos(pz["launch"]), v * math.sin(pz["launch"])
            vel = np.array([run * math.sin(way), up, run * math.cos(way)])
            p = np.array(release, dtype=float)
            pts = []
            for _ in range(360):
                p = p + vel / 60
                vel[1] -= pz["g"] / 60
                if p[1] < 0.04 or math.hypot(p[0], p[2] - 45) > 80:
                    break
                pts.append(p.copy())
            paths.append(np.array(pts))
    return paths


def opening_azimuths(p, eye):
    g = geometry(p)
    def az(deg):
        a = math.radians(deg)
        x, z = g["wallR"] * math.sin(a), g["cz"] + g["wallR"] * math.cos(a)
        return math.degrees(math.atan2(x - eye[0], z - eye[2]))
    return az(p.get("gap.from", -8 / 360) * 360), az(p.get("gap.to", 48 / 360) * 360)


def long_view(p, mesh):
    g = geometry(p)
    sight = Sight(p)
    forms, ridge = distant_forms(mesh)
    roofs = [f for f in forms if f["kind"] == "roof"]
    towers = [f for f in forms if f["kind"] == "tower"]
    lines, ok = [f"Long view: {len(roofs)} low roofs and {len(towers)} stair towers beyond the near parapet, a ridge of {len(ridge)} panels "
                 f"{np.hypot(ridge[:, :, 0], ridge[:, :, 2] - 45).mean():.0f} m out"], True
    home = np.array([0.0, 1.7, 0.0])
    a0, a1 = opening_azimuths(p, home)
    third = (a1 - a0) / 3
    m0, m1 = a0 + third, a0 + 2 * third

    def az_el(eye, pts):
        d = pts - eye
        return np.degrees(np.arctan2(d[..., 0], d[..., 2])), np.degrees(np.arctan2(d[..., 1], np.hypot(d[..., 0], d[..., 2])))

    # Low roofs over the near parapet: each block's roof edge facing home plate, seen over the parapet.
    def roof_edge(f, eye):
        lo, hi = f["lo"], f["hi"]
        c = (lo + hi) / 2
        toward = eye - c
        toward[1] = 0
        toward /= np.linalg.norm(toward)
        half = (hi - lo) / 2
        reach = abs(toward[0]) * half[0] + abs(toward[2]) * half[2]
        side = np.cross([0, 1, 0], toward)
        e = c + toward * (reach * 0.8)
        return [np.array([e[0], hi[1] - 0.2, e[2]]) + side * s * (0.35 * min(half[0], half[2])) for s in (-1, 0, 1)]
    edges = [roof_edge(f, home) for f in roofs]
    vis = sight.clear([(home, q) for e in edges for q in e])
    seen = [any(vis[3 * i:3 * i + 3]) for i in range(len(roofs))]
    def parapet_el(eye, az):
        # Where the line toward az meets the shell, and the parapet's elevation there.
        s, c = math.sin(math.radians(az)), math.cos(math.radians(az))
        ox, oz = eye[0], eye[2] - g["cz"]
        bq = ox * s + oz * c
        t = -bq + math.sqrt(bq * bq - (ox * ox + oz * oz - g["wallR"] ** 2))
        return math.degrees(math.atan2(g["parapet"] - eye[1], t))
    bands = []
    for f, s, e in zip(roofs, seen, edges):
        if s:
            az, el = az_el(home, np.array(e[1]))
            bands.append((float(el) - parapet_el(home, float(az))) * SMALL_PX_PER_TAN * math.pi / 180)
    par_el = parapet_el(home, 0.0)
    lines.append(f"  from home plate {sum(seen)} of {len(roofs)} low roofs show over the near parapet (its top {par_el:.2f} degrees up), "
                 f"each by {min(bands):.0f} to {max(bands):.0f} px at the smallest display")
    ok &= sum(seen) >= 4 and min(bands) >= 3
    # The middle third of the opening from home plate.
    taz = [az_el(home, t["pts"])[0] for t in towers]
    tower_in_middle = [bool(((a > m0) & (a < m1)).any()) for a in taz]
    raz, rel = az_el(home, ridge.reshape(-1, 3))
    mid = (raz > m0) & (raz < m1)
    club = math.degrees(math.atan2(g["conc"] + p.get("fascia.height", 2.6) * A - home[1], g["wallR"] + g["T"] + p.get("fascia.setback", 2.5) + 45))
    lines.append(f"  the opening spans {a0:.1f} to {a1:.1f} degrees from home plate; its middle third, {m0:.1f} to {m1:.1f}, holds no tower "
                 f"(towers at {', '.join(f'{a.min():.1f} to {a.max():.1f}' for a in taz)}) and the ridge's saddle tops out at "
                 f"{rel[mid].max():.2f} degrees there, under the clubhouse line ({club:.2f}); the flanks rise to {rel.max():.2f}")
    ok &= not any(tower_in_middle) and rel[mid].max() <= club + 0.05
    # Towers against the ball's usual path and the display, round the lap.
    outline = sight.board_outline()
    worst_ball, worst_board, frames, shown = 1e9, 1e9, 0, 0
    for deg in range(360):
        eye, tgt, fov = ride_eye(deg / 360)
        board = to_screen(eye, tgt, fov, outline)
        bx0, by0, bx1, by1 = np.nanmin(board[:, 0]), np.nanmin(board[:, 1]), np.nanmax(board[:, 0]), np.nanmax(board[:, 1])
        balls = np.concatenate([to_screen(eye, tgt, fov, path) for path in throws(eye, tgt) if len(path)])
        balls = balls[np.isfinite(balls).all(axis=1) & (balls[:, 0] >= 0) & (balls[:, 0] <= SMALL[0]) & (balls[:, 1] >= 0) & (balls[:, 1] <= SMALL[1])]
        for t in towers:
            sc = to_screen(eye, tgt, fov, t["pts"])
            if not np.isfinite(sc).all():
                continue
            x0, y0, x1, y1 = sc[:, 0].min(), sc[:, 1].min(), sc[:, 0].max(), sc[:, 1].max()
            if x1 < 0 or x0 > SMALL[0] or y1 < 0 or y0 > SMALL[1]:
                continue
            top = np.array([(t["lo"][0] + t["hi"][0]) / 2, t["hi"][1] - 0.5, (t["lo"][2] + t["hi"][2]) / 2])
            if not sight.clear([(eye, top)])[0]:
                continue
            shown += 1
            frames += 1
            dx = max(bx0 - x1, x0 - bx1, 0)
            dy = max(by0 - y1, y0 - by1, 0)
            worst_board = min(worst_board, math.hypot(dx, dy))
            if len(balls):
                ex = np.maximum(np.maximum(x0 - balls[:, 0], balls[:, 0] - x1), 0)
                ey = np.maximum(np.maximum(y0 - balls[:, 1], balls[:, 1] - y1), 0)
                worst_ball = min(worst_ball, float(np.hypot(ex, ey).min()))
    lines.append(f"  round the lap a tower is in the ride picture and visible in {frames} of 720 tower-positions; it stays "
                 + (f"{worst_board:.0f} px from the display's housing and {worst_ball:.0f} px from the ball's usual paths at the smallest display"
                    if frames else "out of the picture"))
    ok &= frames == 0 or (worst_board >= 12 and worst_ball >= 12)
    return ok, lines


def ray_hits(origins, dirs, tris):
    """Nearest hit distance of each ray with a set of triangles (Moller-Trumbore, vectorised); inf where none."""
    a, b, c = tris[:, 0], tris[:, 1], tris[:, 2]
    e1, e2 = b - a, c - a
    out = np.full(len(origins), np.inf)
    for i in range(0, len(origins), 256):
        o, d = origins[i:i + 256, None, :], dirs[i:i + 256, None, :]
        p = np.cross(d, e2)
        det = (e1 * p).sum(-1)
        with np.errstate(divide="ignore", invalid="ignore"):
            inv = 1 / det
            s = o - a
            u = (s * p).sum(-1) * inv
            q = np.cross(s, e1)
            w = (d * q).sum(-1) * inv
            t = (e2 * q).sum(-1) * inv
        hit = (np.abs(det) > 1e-12) & (u >= 0) & (u <= 1) & (w >= 0) & (u + w <= 1) & (t > 0)
        t = np.where(hit, t, np.inf)
        out[i:i + 256] = t.min(axis=1)
    return out


def near_posts(p, mesh):
    """Upright posts near the opening, as (name, x, z, radius, y0, y1): the display's two columns between the clubhouse
    and the case, the overlooks' rail posts and the garden's tree stems."""
    g = geometry(p)
    b = S["board"]
    a = b["facingTurns"] * TAU
    n = np.array([math.sin(a), 0, math.cos(a)])
    right = np.cross([0, 1, 0], -n)
    right /= np.linalg.norm(right)
    c = np.array(b["centre"])
    H, W = b["height"], b["width"]
    back = 0.10 * H - b["faceOffset"] + 0.45
    bottom = b["centre"][1] - H / 2 - (0.025 + 0.035) * H - 0.2
    club = g["conc"] + p.get("fascia.height", 2.6) * A
    posts = []
    for s in (-1, 1):
        foot = c - n * back + right * s * W / 4
        posts.append(("display column", foot[0], foot[2], 0.45, club, bottom))
    for slot, name, rmin, hmin in (("rail", "overlook rail post", 80, 0.9), ("stem", "garden stem", 82, 6)):
        pos, tri = mesh[slot]
        c3 = pos[tri].mean(axis=1)
        sel = np.hypot(c3[:, 0], c3[:, 2] - 45) > rmin
        pts = pos[np.unique(tri[sel])]
        # Cluster by plan position: each upright is a column of corners.
        keys = {}
        for q in pts:
            k = (round(q[0] / 0.3), round(q[2] / 0.3))
            keys.setdefault(k, []).append(q)
        for k, qs in keys.items():
            qs = np.array(qs)
            if qs[:, 1].max() - qs[:, 1].min() < hmin:
                continue
            bear = math.degrees(math.atan2(qs[:, 0].mean(), qs[:, 2].mean() - 45))
            if not -30 <= bear <= 70:
                continue
            x, z = qs[:, 0].mean(), qs[:, 2].mean()
            if any(o[0] == name and math.hypot(o[1] - x, o[2] - z) < 0.6 for o in posts):
                continue
            posts.append((name, x, z, 0.02 if slot == "rail" else 0.12, qs[:, 1].min(), qs[:, 1].max()))
    return posts


def posts_cross(p, mesh, step=0.002, examples=None):
    """Round the lap, where nearby posts stand in front of distant forms, how wide they draw at the smallest display and
    how fast they cross what lies behind them. With a dict for examples, each kind's longest crossing is noted there:
    the ride position at its middle and the post's point on screen."""
    sight = Sight(p)
    forms, ridge = distant_forms(mesh)
    far = np.concatenate([f["tris"] for f in forms] + [ridge])
    posts = near_posts(p, mesh)
    speed = S["route"]["cruiseSpeed"]
    dt = step * TAU * S["route"]["ringRadius"] / speed
    turns_list = np.arange(0, 1, step)
    samples, meta = [], []
    for i, turns in enumerate(turns_list):
        eye, tgt, fov = ride_eye(turns)
        for j, (name, x, z, rad, y0, y1) in enumerate(posts):
            for h in np.linspace(y0 + 0.1, y1 - 0.1, 3):
                q = np.array([x, h, z])
                d = q - eye
                dist = np.linalg.norm(d)
                d /= dist
                front = q - d * (rad + 0.05)
                sc = to_screen(eye, tgt, fov, front[None])[0]
                if not (np.isfinite(sc).all() and 0 <= sc[0] <= SMALL[0] and 0 <= sc[1] <= SMALL[1]):
                    continue
                width = 2 * rad / dist * SMALL_PX_PER_TAN
                samples.append((eye, front, q + d * (rad + 0.6), d))
                meta.append((i, j, sc, tgt, fov, width))
    eyes = np.array([s[0] for s in samples])
    dirs = np.array([s[3] for s in samples])
    hit = ray_hits(eyes, dirs, far)
    pairs, keep = [], []
    for k, (s, t) in enumerate(zip(samples, hit)):
        if np.isfinite(t):
            pairs.append((s[0], s[1]))
            pairs.append((s[2], s[0] + s[3] * (t - 0.5)))
            keep.append(k)
    vis = sight.clear(pairs) if pairs else []
    by_kind = {}
    for n, k in enumerate(keep):
        if not (vis[2 * n] and vis[2 * n + 1]):
            continue
        i, j, sc, tgt, fov, width = meta[k]
        by_kind.setdefault(posts[j][0], {}).setdefault(j, []).append((i, sc[0], eyes[k] + dirs[k] * hit[k], tgt, fov, width))
    lines = [f"Posts in front of distant forms round the lap ({len(posts)} uprights near the opening, a sample every "
             f"{dt * 1000:.0f} ms at the cruise speed; widths and speeds at the smallest display):"]
    ok = False
    for kind, per in sorted(by_kind.items()):
        widths, motion, positions = [], [], set()
        runs = []
        longest = (0, None, None)
        for j, seen in per.items():
            idx = sorted(set(s[0] for s in seen))
            positions |= set(idx)
            run = best = 1
            end = idx[0]
            for a, b in zip(idx, idx[1:]):
                run = run + 1 if b == a + 1 else 1
                if run > best:
                    best, end = run, b
            runs.append(best)
            if best > longest[0]:
                mid = end - best // 2
                longest = (best, mid, next(s[2] for s in seen if s[0] == mid))
            for (i0, x0, p0, _, _, w0), (i1, x1, _, t1, f1, _) in zip(seen, seen[1:]):
                widths.append(w0)
                if i1 != i0 + 1:
                    continue
                eye1, _, _ = ride_eye(turns_list[i1])
                motion.append(abs(x1 - to_screen(eye1, t1, f1, p0[None])[0][0]) / dt)
        w, m = (np.median(widths) if widths else 0), (np.median(motion) if motion else 0)
        lap = len(positions) / len(turns_list)
        if examples is not None and longest[1] is not None:
            examples[kind] = (float(turns_list[longest[1]]), longest[2])
        lines.append(f"  {kind}s: {len(per)} in front of distant forms over {lap:.0%} of the lap, the longest unbroken crossing "
                     f"{max(runs) * dt:.1f} s; {w:.1f} px wide; crossing at {m:.0f} px/s")
        ok |= w >= 1.0 and m >= 4 and max(runs) >= 10
    lines.append("  a post at least 1 px wide crossing at 4 px/s or more for half a second reads as a post passing in front of the forms")
    return ok, lines


# MARK: N02 · the ball, the spray and a request cloud against glazing, skyline and dark entrances

BALL = (0.965, 0.937, 0.843)                  # the ball slot (prop recipe); the world ball's radius is FieldCast.worldBall
WORLD_BALL = 0.12
WATER = (0.08, 0.55, 1.0)                     # the spray's unlit water (StadiumScene)


def recipe_colour(name, key):
    with open(os.path.join(RECIPES, name + ".json"), encoding="utf-8") as f:
        return tuple(json.load(f)["parameters"]["colors"][key])


def scene_v(p):
    return np.array([p[0], p[1], -p[2]])


def cloud_polys(anchor, eye, tgt):
    """ThoughtCloud.shapes (rounded, the Field style) in the camera-facing plane: each outline 0.03 m proud of its fill,
    drawn 1 cm behind it; unlit fill and ink from the package."""
    f, r, u = basis(scene_v(eye), scene_v(tgt))
    a = scene_v(anchor)
    centre = np.array([0.12, 0.42])
    radii = np.array([0.5, 0.3])
    bottom = np.array([centre[0] * 0.55, centre[1] - radii[1] * 0.92])
    fills = [(centre, radii, 32)]
    for px, py, pr in [(-0.32, 0.12, 0.16), (-0.1, 0.22, 0.17), (0.15, 0.22, 0.17), (0.36, 0.1, 0.15), (-0.4, -0.08, 0.13), (0.4, -0.1, 0.13)]:
        fills.append((centre + np.array([px, py]), np.array([pr, pr]), 20))
    fills += [(np.array([0.0, 0.025]), np.array([0.025, 0.025]), 16), (np.array([bottom[0] * 0.45, bottom[1] * 0.48 + 0.02]), np.array([0.038, 0.038]), 16)]
    fill, ink = recipe_colour("field-thought", "fill"), recipe_colour("field-thought", "ink")
    lines = []
    for grow, colour, back in ((0.03, ink, 0.01), (0.0, fill, 0.0)):
        for c, rr, n in fills:
            pts = []
            for k in range(n):
                t = TAU * k / n
                q = c + np.array([math.cos(t) * (rr[0] + grow), math.sin(t) * (rr[1] + grow)])
                pts.append(a + r * q[0] + u * q[1] + f * back)
            lines.append("poly %d " % n + " ".join(f"{x:.4f} {y:.4f} {z:.4f}" for x, y, z in pts) +
                         f" {-f[0]:.4f} {-f[1]:.4f} {-f[2]:.4f} {colour[0] / 1.1:.4f} {colour[1] / 1.1:.4f} {colour[2] / 1.1:.4f} 1 5")
    return lines


def drops(eye, tgt, cart, age):
    """WaterArtwork.drops for one tick of a spray: from Whaley's blowhole to the lens, in scene coordinates."""
    e, t = scene_v(eye), scene_v(tgt)
    f = (t - e) / np.linalg.norm(t - e)
    right = np.cross(f, [0, 1, 0]); right /= np.linalg.norm(right)
    up = np.cross(right, f)
    g = np.array([f[0], 0, f[2]]); g /= np.linalg.norm(g)
    origin = scene_v((cart[0], 0, cart[1])) - g * 0.6 + np.array([0, 1.9 + 0.3 + 0.332, 0])
    out = []
    for slot in range((45 + 2 - 1) // 2):
        emitted, flying = slot * 2, age - slot * 2
        if not (emitted < 45 and 0 <= flying <= 18):
            continue
        k = flying / 18
        ang = slot * 2.3999632
        side, vert = math.sin(ang), math.cos(ang)
        start = origin + np.array([side * 0.012, 0, vert * 0.008])
        control = start + np.array([0, 1 + (slot % 3) * 0.1, 0]) + right * (side * 0.12)
        end = e + f * 0.12 + right * (side * 0.035) + up * (vert * 0.025)
        pos = start * (1 - k) ** 2 + control * 2 * (1 - k) * k + end * k * k
        tan = (control - start) * (1 - k) + (end - control) * k
        tan /= np.linalg.norm(tan)
        taper = 1 - 0.7 * k * k
        out.append((pos, tan, np.array([0.025 + (slot % 3) * 0.004, 0.075 + (slot % 3) * 0.012, 0.025 + (slot % 3) * 0.004]) * taper))
    return out


def drop_lines(ds):
    lines = []
    for pos, tan, rad in ds:
        ay = tan
        ax = np.cross(ay, [0, 0, 1.0]) if abs(ay[2]) < 0.9 else np.cross(ay, [1.0, 0, 0])
        ax /= np.linalg.norm(ax)
        az = np.cross(ax, ay)
        lines.append("ellipsoid " + " ".join(f"{v:.5f}" for v in (*pos, *ax, *ay, *az, *rad)) +
                     f" {WATER[0] / 1.1:.4f} {WATER[1] / 1.1:.4f} {WATER[2] / 1.1:.4f} 1 5")
    return lines


def background_class(hit, p):
    """What lies behind a subject along the line of sight: glazing, a dark entrance, the skyline, or something else."""
    if hit is None:
        return "skyline"
    slot, dist, at = hit
    if slot in ("wallGlass", "mullion"):
        return "glazing"
    if slot in ("distant", "distantFar", "ridge"):
        return "skyline"
    g = geometry(p)
    r = math.hypot(at[0], at[2] - g["cz"])
    if slot in ("recess", "lit") or (slot == "structureShade" and r > g["wallR"] + g["T"] + 0.1 and at[1] < g["conc"] + 1.4 * A + 0.5):
        return "entrance"
    return "other"


def n02_candidates(p, step_deg=4):
    """Subjects round the lap, each with what lies behind it: request clouds over every interactive fan, the ball along
    its usual paths, and the drops of a spray."""
    sight = Sight(p)
    rows = S["bowl"]["rows"]
    n = S["bowl"]["seatsPerRow"]
    cands = []
    for deg in range(0, 360, step_deg):
        turns = deg / 360
        eye, tgt, fov = ride_eye(turns)
        x, z, _ = R.ring_point(S, turns)
        subjects = []
        for row, rw in enumerate(rows):
            for k in range(n):
                t = S["bowl"]["startTurns"] - k / n
                a = t * TAU
                anchor = np.array([rw["radius"] * math.sin(a), rw["floor"] + 1.65, 45 + rw["radius"] * math.cos(a)])
                subjects.append(("cloud", (row, k), anchor + np.array([0, 0.42, 0]), 0.55, anchor))
        for j, path in enumerate(throws(eye, tgt)):
            for i in range(0, len(path), 6):
                subjects.append(("ball", (j, i), path[i], WORLD_BALL, path[i]))
        for age in range(0, 60, 4):
            for q, (pos, tan, rad) in enumerate(drops(eye, tgt, (x, z), age)):
                s = np.array([pos[0], pos[1], -pos[2]])
                if np.linalg.norm(s - eye) > 1.5:
                    subjects.append(("spray", (age, q), s, rad[1], s))
        pts = np.array([s[2] for s in subjects])
        sc = to_screen(eye, tgt, fov, pts)
        inside = np.isfinite(sc).all(axis=1) & (sc[:, 0] > 8) & (sc[:, 0] < SMALL[0] - 8) & (sc[:, 1] > 8) & (sc[:, 1] < SMALL[1] - 8)
        idx = np.where(inside)[0]
        if not len(idx):
            continue
        lines_of_sight = []
        for i in idx:
            kind, key, c, rad, anchor = subjects[i]
            d = (c - eye) / np.linalg.norm(c - eye)
            lines_of_sight.append((eye, c - d * (rad + 0.05)))
            lines_of_sight.append((c + d * (rad + 0.05), c + d * 1500))
        hits = sight.first(lines_of_sight)
        for n_, i in enumerate(idx):
            if hits[2 * n_] is not None:
                continue   # the subject itself is hidden
            kind, key, c, rad, anchor = subjects[i]
            h = hits[2 * n_ + 1]
            d = (c - eye) / np.linalg.norm(c - eye)
            hit = None if h is None else (h[0], h[1], c + d * (rad + 0.05 + h[1]))
            if h is not None and h[0] == "board":
                continue
            cls = background_class(hit, p)
            if cls == "other":
                continue
            px = 2 * rad / np.linalg.norm(c - eye) * SMALL_PX_PER_TAN
            cands.append(dict(kind=kind, key=key, turns=turns, centre=c, anchor=anchor, cls=cls, px=px, dist=float(np.linalg.norm(c - eye))))
    return cands


def lab(img):
    return cv2.cvtColor(img.astype(np.float32) / 255, cv2.COLOR_BGR2Lab)


CLASS_COLOURS = {"glazing": (1, 0, 0), "entrance": (0, 1, 0), "skyline": (0, 0, 1)}
CLASS_SLOTS = (("wallGlass", "glazing"), ("mullion", "glazing"), ("recess", "entrance"), ("lit", "entrance"),
               ("distant", "skyline"), ("distantFar", "skyline"), ("ridge", "skyline"))
COVER = (1.0, 0.0, 1.0)


def subject_lines(c, eye, tgt, cart, colour=None):
    """The subject's primitives: the ball, one drop of the spray (measured against what lies behind it rather than
    against its neighbours) or a request cloud; drawn in one flat colour for the coverage frame."""
    if c["kind"] == "cloud":
        lines = cloud_polys(c["anchor"], eye, tgt)
        if colour:
            lines = [" ".join(l.split()[:-5] + [f"{colour[0]} {colour[1]} {colour[2]}"] + l.split()[-2:]) for l in lines]
        return lines
    if c["kind"] == "ball":
        q = scene_v(c["centre"])
        rgb = colour or BALL
        return [f"ellipsoid {q[0]:.4f} {q[1]:.4f} {q[2]:.4f} 1 0 0 0 1 0 0 0 1 {WORLD_BALL} {WORLD_BALL} {WORLD_BALL} "
                f"{rgb[0]} {rgb[1]} {rgb[2]} 1 1"]
    lines = drop_lines([drops(eye, tgt, cart, c["key"][0])[c["key"][1]]])
    if colour:
        lines = [" ".join(l.split()[:-5] + [f"{colour[0]} {colour[1]} {colour[2]}"] + l.split()[-2:]) for l in lines]
    return lines


def n02_scene(p, c, eye, tgt, fov, mode):
    """One N02 frame at the smallest display: plain; with the subject; the backgrounds by class (glazing red, entrances
    green, sky and distant forms blue, everything else in its own flat colour); or that with the subject in magenta,
    which gives the subject's coverage of each pixel."""
    x, z, h = R.ring_point(S, c["turns"])
    sc = R.Scene(S, size=SMALL, ss=2)
    sc.params(p)
    e, t = scene_v(eye), scene_v(tgt)
    sc.add(f"camera persp {e[0]:.4f} {e[1]:.4f} {e[2]:.4f} {t[0]:.4f} {t[1]:.4f} {t[2]:.4f} {fov:.4f}")
    flat = mode in ("classes", "cover")
    if flat:
        sc.add("sky 0 0 1 0 0 1")
        sc.add("flat 1")
        for slot, cls in CLASS_SLOTS:
            sc.add(f"color {slot} {CLASS_COLOURS[cls][0]} {CLASS_COLOURS[cls][1]} {CLASS_COLOURS[cls][2]}")
    sc.add("build venue")
    if flat:
        for slot, _ in CLASS_SLOTS:
            sc.add(f"uncolor {slot}")   # the car's hubs and the crowd keep their own colours
    sc.crowd()
    sc.add("build seating")
    sc.add("board")
    sc.add(f"car {x:.3f} {z:.3f} {h:.5f} 0 0 0 0 {h:.5f} 1 0")
    if mode in ("subject", "cover"):
        for l in subject_lines(c, eye, tgt, (x, z), COVER if mode == "cover" else None):
            sc.add(l)
    return sc


def classify(img):
    """Background class of each pixel of a class map: 0 other, 1 glazing, 2 entrance, 3 skyline."""
    out = np.zeros(img.shape[:2], np.uint8)
    for i, cls in enumerate(("glazing", "entrance", "skyline")):
        col = np.array(CLASS_COLOURS[cls][::-1]) * 255   # BGR
        out[(np.abs(img.astype(np.int16) - col).max(axis=2) < 60)] = i + 1
    return out


CLASS_INDEX = {"glazing": 1, "entrance": 2, "skyline": 3}


def n02_measure_one(p, c, exe, n):
    """Render one placement four ways and measure the subject pixel by pixel against what lies directly behind it: the
    colour difference between the frame with and without the subject at every pixel it covers, grouped by that pixel's
    background class. None when no pixel of the subject lies over the placement's background."""
    eye, tgt, fov = ride_eye(c["turns"])
    plain, shown, classes, cover = [R.render(exe, n02_scene(p, c, eye, tgt, fov, m), f"n02-{n}-{m}", os.path.join(BUILD, "n02"))
                                    for m in ("plain", "subject", "classes", "cover")]
    # Coverage: how far each pixel moved from the class map toward magenta (antialiased edges cover part of a pixel).
    cls_f, cov_f = classes.astype(np.float32), cover.astype(np.float32)
    toward = np.array(COVER[::-1], np.float32) * 255 - cls_f
    alpha = np.clip(((cov_f - cls_f) * toward).sum(axis=2) / np.maximum((toward * toward).sum(axis=2), 1.0), 0, 1)
    covered = alpha >= 0.25
    if not covered.any():
        return None
    back = classify(classes)
    want = CLASS_INDEX[c["cls"]]
    on = covered & (back == want)
    if not (on & (alpha >= 0.5)).any():
        return None
    de = np.linalg.norm(lab(shown) - lab(plain), axis=2)
    ys, xs = np.where(covered)
    peak = float(de[on].max())
    return dict(c, n=n, de=peak, de_median=float(np.median(de[on])), de_any=float(de[covered].max()), on=int(on.sum()),
                area=int(covered.sum()), share=float(on.sum() / covered.sum()),
                box=(int(xs.min()), int(ys.min()), int(xs.max()), int(ys.max())))


def n02_measure(p, cands, exe, per=3, kinds=("ball", "spray", "cloud"), tries=6):
    """The smallest, a middle and the largest placement of each subject against each background with any pixel of the
    subject over that background as drawn (crowd and car included), measured by n02_measure_one."""
    results = []
    for kind in kinds:
        for cls in ("glazing", "skyline", "entrance"):
            pool = sorted([c for c in cands if c["kind"] == kind and c["cls"] == cls], key=lambda c: c["px"])
            got, tried = [], set()
            order = []
            for frac in (0.0, 0.5, 1.0):
                i = int(round(frac * (len(pool) - 1)))
                order += [pool[j] for j in sorted(range(len(pool)), key=lambda j: abs(j - i))[:tries]]
            for c in order:
                if len(got) >= per or (c["turns"], c["key"]) in tried:
                    continue
                tried.add((c["turns"], c["key"]))
                if any(abs(g["px"] - c["px"]) < 0.2 * max(1, c["px"]) for g in got):
                    continue
                r = n02_measure_one(p, c, exe, len(results))
                if r is not None:
                    got.append(r)
                    results.append(r)
            if not got:
                results.append(dict(kind=kind, cls=cls, missing=True, pool=len(pool), tried=len(tried)))
    return results


FOUND = 15   # CIE 1976 colour difference at a subject's strongest pixel over the background


def n02_report(results, cands=None):
    lines = [f"N02 subjects at the smallest display ({SMALL[0]} x {SMALL[1]} px, one pixel per point), followed round the lap from the "
             f"ride: each placement drawn with and without its subject and measured pixel by pixel against what lies directly "
             f"behind it (the background as drawn, crowd and car included); the smallest, a middle and the largest placement "
             f"of each pairing:"]
    ok, lost = True, []
    for kind in ("ball", "spray", "cloud"):
        for cls in ("glazing", "skyline", "entrance"):
            got = [r for r in results if r["kind"] == kind and r["cls"] == cls and not r.get("missing")]
            if not got:
                miss = next((r for r in results if r["kind"] == kind and r["cls"] == cls and r.get("missing")), {})
                pool = miss.get("pool", 0)
                lines.append(f"  {kind} against {cls}: " + (f"no ride position puts the {kind} in front of it" if not pool else
                             f"{pool} lines of sight pass the {kind} to it, but in the {miss.get('tried', 0)} placements drawn no pixel of "
                             f"the {kind} lies over it"))
                continue
            lines.append(f"  {kind} against {cls}: " + "; ".join(
                f"{r['area']} px at {r['dist']:.0f} m, {r['on']} over {cls}: difference {r['de']:.0f} at the strongest "
                f"(median {r['de_median']:.0f})" for r in got))
            for r in got:
                if r["de"] < FOUND:
                    lost.append(f"{kind} against {cls} at {r['dist']:.0f} m ({r['area']} px): difference {r['de']:.1f}")
    lines.append(f"  a subject reads against a background when its strongest pixel there differs by {FOUND} or more (CIE 1976)")
    if lost:
        ok = False
        lines.append("  below that: " + "; ".join(lost))
    return ok, lines


def n02_compare(results, exe, p, label, scene=None, subject=None):
    """The cached placements measured again with another build or look: another renderer (exe), a scene edit
    (scene(sc, mode)) or a subject edit (subject(lines, c, colour))."""
    out = {}
    base_scene, base_subject = n02_scene, subject_lines
    g = globals()
    try:
        if scene:
            g["n02_scene"] = lambda p_, c, eye, tgt, fov, mode: scene(base_scene(p_, c, eye, tgt, fov, mode), mode)
        if subject:
            g["subject_lines"] = lambda c, eye, tgt, cart, colour=None: subject(base_subject(c, eye, tgt, cart, colour), c, colour)
        for r in results:
            if r.get("missing"):
                continue
            c = {k: r[k] for k in ("kind", "key", "turns", "centre", "anchor", "cls", "px", "dist")}
            m = n02_measure_one(p, c, exe, f"{label}{r['n']}")
            out[r["n"]] = None if m is None else m["de"]
    finally:
        g["n02_scene"], g["subject_lines"] = base_scene, base_subject
    return out


def n02_variants(results, exe, p, base=None):
    """N02's weak pairings measured again: against a baseline build (another FieldConstruction tree and its package's
    recipes), with the glass two tones darker, and with the ball keeping its own colour in shade (unlit)."""
    rows = []
    if base:
        lib = os.path.join(base, "Sources", "FieldConstruction")
        bexe = os.path.join(BUILD, "render-baseline")
        subprocess.run(["gcc", "-std=c11", "-O3", "-march=native", "-ffast-math", "-w", "-I" + os.path.join(lib, "include"), "-I" + lib,
                        *sorted(os.path.join(lib, f) for f in os.listdir(lib) if f.endswith(".c")), os.path.join(HERE, "render.c"),
                        "-lm", "-o", bexe], check=True)
        global RECIPES
        keep = RECIPES
        RECIPES = os.path.join(base, "Sources", "StadiumKit", "Resources", "Skins", "field", "recipes")
        try:
            bp = params()
        finally:
            RECIPES = keep
        rows.append(("baseline build", n02_compare(results, bexe, bp, "base")))
    for hexv in ("8AA69C", "6F8A82"):
        rgb = [int(hexv[i:i + 2], 16) / 255 for i in (0, 2, 4)]
        def darker(sc, mode, rgb=rgb):
            if mode in ("plain", "subject"):
                sc.lines.insert(3, f"color wallGlass {rgb[0]:.4f} {rgb[1]:.4f} {rgb[2]:.4f}")
            return sc
        rows.append((f"glass #{hexv}", n02_compare(results, exe, p, "g" + hexv, scene=darker)))
    def unlit(lines, c, colour):
        return [l[:-1] + "5" for l in lines] if c["kind"] == "ball" and colour is None else lines
    rows.append(("ball unlit", n02_compare(results, exe, p, "unlit", subject=unlit)))
    lines = ["N02 placements measured again (difference at the strongest pixel over the background; 'as built' is this build):"]
    for r in results:
        if r.get("missing"):
            continue
        cells = [f"as built {r['de']:.1f}"] + [f"{name} " + ("n/a" if v.get(r["n"]) is None else f"{v[r['n']]:.1f}") for name, v in rows]
        lines.append(f"  {r['kind']} against {r['cls']} at {r['dist']:.0f} m ({r['area']} px): " + ", ".join(cells))
    return lines


def n02(p, exe, cache=None):
    cands = n02_candidates(p)
    results = n02_measure(p, cands, exe)
    if cache:
        import pickle
        with open(cache, "wb") as f:
            pickle.dump(results, f)
    ok, lines = n02_report(results)
    return ok, lines, results


# MARK: Sheets


def persp(eye, target, fov):
    """A perspective camera from stadium coordinates (the renderer works in scene coordinates, z negated)."""
    return f"camera persp {eye[0]:.3f} {eye[1]:.3f} {-eye[2]:.3f} {target[0]:.3f} {target[1]:.3f} {-target[2]:.3f} {fov:.3f}"


def shoot(exe, p, size, camera, name, work, crowd=True, car=None, extra=(), ss=2):
    sc = R.Scene(S, size=size, ss=ss)
    sc.params(p)
    sc.add(camera)
    sc.add("build venue")
    if crowd:
        sc.crowd()
    sc.add("build seating")
    sc.add("board")
    if car is not None:
        x, z, h = R.ring_point(S, car)
        sc.add(f"car {x:.3f} {z:.3f} {h:.5f} 0 0 0 0 {h:.5f} 1 0")
    for line in extra:
        sc.add(line)
    return R.render(exe, sc, name, work)


def ride_frame(exe, p, turns, name, work):
    sc, (x, z, h) = R.ride_scene(S, turns, package_size())
    return R.render(exe, sc, name, work), (x, z)


def at(bearing_deg, r, y):
    a = math.radians(bearing_deg)
    return (r * math.sin(a), y, 45 + r * math.cos(a))


def turns_at(bearing_deg):
    return (S["route"]["startTurns"] - bearing_deg / 360) % 1


def sheet_roof(exe, p, work):
    rows = []
    home = (0.0, 1.7, 0.0)
    rows.append([
        R.label(shoot(exe, p, (760, 540), persp(home, (4, 22, 60), 74), "roof-home", work),
                "From home plate: the fold over the infield toward the exposed outfield truss", "inspection camera at the plate, eye 1.7 m"),
        R.label(shoot(exe, p, (760, 540), persp(home, (34, 24, 22), 74), "roof-home-first", work),
                "From home plate toward first base: chords, bearing seats and the edge where the roof stops", "inspection camera at the plate"),
    ])
    ride = []
    for bearing, title in ((160, "First-base side, near home"), (120, "First-base side, leaving the roof"),
                           (-120, "Third-base side, entering the roof"), (-160, "Third-base side, near home")):
        img, (x, z) = ride_frame(exe, p, turns_at(bearing), f"roof-ride{bearing}", work)
        ride.append(R.label(img, title, f"accepted ride view, 390 x 844, cart at ({x:.0f}, {z:.0f})"))
    rows.append(ride)
    rows.append([
        R.label(shoot(exe, p, (620, 440), persp((10, 1.7, 40), (80, 17, 46), 62), "roof-end-first", work),
                "The open end, first-base side: thickness, underside and the end truss", "inspection camera on the infield grass"),
        R.label(shoot(exe, p, (620, 440), persp((-10, 1.7, 40), (-80, 17, 46), 62), "roof-end-third", work),
                "The open end, third-base side", "inspection camera on the infield grass"),
        R.label(shoot(exe, p, (620, 440), persp((0, 85, 205), (0, 12, 22), 42), "roof-aerial", work, crowd=False),
                "The whole roof from beyond centre field", "development view only"),
    ])
    return R.sheet_rows(rows, "Chapter 29 (N01): the roof from home plate, both sides of the route and the open end",
                        os.path.join(work, "roof.jpg"))


def text_panel(lines, width, size=0.42, line_h=17):
    h = line_h * len(lines) + 16
    img = np.full((h, width, 3), 250, np.uint8)
    for i, l in enumerate(lines):
        cv2.putText(img, l, (10, 18 + i * line_h), cv2.FONT_HERSHEY_SIMPLEX, size, (30, 30, 30), 1, cv2.LINE_AA)
    return img


def sheet_plan(exe, p, mesh, work):
    g = geometry(p)
    H = W = 900
    half = 104.0
    img = shoot(exe, p, (W, H), f"camera ortho 0 60 -45 0 -1 0 0 0 -1 {half}", "plan", work, crowd=False, extra=["fog 1000000"])
    img = img.copy()

    def px(x, z):
        return (int(round(W / 2 + x * H / (2 * half))), int(round(H / 2 - (z - 45) * H / (2 * half))))
    ridge_z0, ridge_z1 = g["trusses"][0]["z"] + p.get("roof.endOverhang", 2.0), g["trusses"][-1]["z"]
    cv2.line(img, px(g["fold"], ridge_z0), px(g["fold"], ridge_z1), (0, 0, 220), 2, cv2.LINE_AA)
    cv2.putText(img, "ridge x = %.2f m" % g["fold"], (px(g["fold"], ridge_z0)[0] + 8, px(g["fold"], ridge_z0)[1] + 30),
                cv2.FONT_HERSHEY_SIMPLEX, 0.5, (0, 0, 220), 1, cv2.LINE_AA)
    for t in g["trusses"]:
        a, b = px(t["third"], t["z"]), px(t["first"], t["z"])
        cv2.line(img, a, b, (200, 90, 0), 1, cv2.LINE_AA)
        for q in (a, b):
            cv2.circle(img, q, 4, (200, 90, 0), -1, cv2.LINE_AA)
        cv2.putText(img, str(t["pier"]), (b[0] + 6, b[1] + 4), cv2.FONT_HERSHEY_SIMPLEX, 0.4, (200, 90, 0), 1, cv2.LINE_AA)
    cv2.circle(img, px(0, 0), 5, (20, 20, 20), -1, cv2.LINE_AA)
    cv2.putText(img, "home", (px(0, 0)[0] + 8, px(0, 0)[1] + 4), cv2.FONT_HERSHEY_SIMPLEX, 0.45, (20, 20, 20), 1, cv2.LINE_AA)
    plan = R.label(img, "Plan from above: trusses on every second pier (blue, pier numbers), the ridge in red",
                   "orthographic, 0.23 m per pixel; first base to the right, centre field up")
    _, roof_lines = roof_plan(p, mesh)
    _, glass_lines = glazing_fit(p, mesh)
    panel = text_panel([l.replace("\u2014", "-") for l in roof_lines + [""] + glass_lines], 1040, size=0.45, line_h=19)
    return R.sheet_rows([[plan], [panel]], "Chapter 29 (N01): the ridge in plan against the 80 A study, and the glazing bay",
                        os.path.join(work, "plan.jpg"))


def sheet_details(exe, p, work):
    g = geometry(p)
    tiles = []
    k = 30
    seat_b = k / g["piers"] * 360
    seat = at(seat_b, g["Rb"], g["yb"] - 0.2)
    tiles.append(R.label(shoot(exe, p, (560, 420), persp(at(seat_b - 3.0, g["Rb"] - 4.5, g["yb"] + 0.4), seat, 40), "seat", work, crowd=False),
                         f"Bearing seat on pier {k}", "concrete head, dark pad, steel sole plate, shoe and end post; development view"))
    bay_b = (k + 0.5) / g["piers"] * 360
    tiles.append(R.label(shoot(exe, p, (560, 420), persp(at(bay_b, g["wallR"] - 8.5, (g["lintel"] + g["glassTop"]) / 2),
                                                          at(bay_b, g["wallR"], (g["lintel"] + g["glassTop"]) / 2), 34), "bay", work, crowd=False),
                         "One glazed bay over an entrance", "four panes, three mullions, two jambs, glass 0.12 A behind the wall face"))
    aisle = (S["bowl"]["startTurns"] - (11 + 0.5) / S["bowl"]["seatsPerRow"]) * 360
    tiles.append(R.label(shoot(exe, p, (560, 420), persp(at(aisle, 74.5, 8.6), at(aisle, g["wallR"] + 4.5, 8.0), 52), "entrance", work),
                         "An entrance at the top of an aisle", "open through the wall to the lit edge, closed at its sides; from the aisle stair"))
    tiles.append(R.label(shoot(exe, p, (560, 420), persp(at(-55, 62, 14), at(-62, 97, 23.5), 46), "canopy", work, crowd=False),
                         "Two flights' canopies at -62 degrees", "closed slabs, their ends shown, the lips 3.75 m apart"))
    return R.sheet_rows([tiles[:2], tiles[2:]], "Chapter 29 (N01): a bearing seat, a glazed bay, an entrance and two canopy lips",
                        os.path.join(work, "details.jpg"))


def sheet_long(exe, p, mesh, work):
    home = np.array([0.0, 1.7, 0.0])
    a0, a1 = opening_azimuths(p, home)
    mid = (a0 + a1) / 2
    size, fov = (900, 560), 30.0
    tgt = home + np.array([math.sin(math.radians(mid)) * 100, 6.5, math.cos(math.radians(mid)) * 100])
    img = shoot(exe, p, size, persp(home, tgt, fov), "long-home", work).copy()
    forms, ridge = distant_forms(mesh)
    for k, a in enumerate((a0, a0 + (a1 - a0) / 3, a0 + 2 * (a1 - a0) / 3, a1)):
        q = home + np.array([math.sin(math.radians(a)) * 300, 0, math.cos(math.radians(a)) * 300])
        u = to_screen(home, tgt, fov, np.array([q + [0, 40, 0], q + [0, -10, 0]]), size)
        colour = (0, 0, 200) if k in (1, 2) else (60, 60, 60)
        cv2.line(img, tuple(int(v) for v in u[0]), tuple(int(v) for v in u[1]), colour, 1, cv2.LINE_AA)
    for f in forms:
        if f["kind"] != "tower":
            continue
        top = np.array([(f["lo"][0] + f["hi"][0]) / 2, f["hi"][1] + 1.5, (f["lo"][2] + f["hi"][2]) / 2])
        u = to_screen(home, tgt, fov, top[None], size)[0]
        cv2.putText(img, "tower", (int(u[0]) - 18, int(u[1]) - 4), cv2.FONT_HERSHEY_SIMPLEX, 0.4, (0, 0, 200), 1, cv2.LINE_AA)
    rows = [[R.label(img, f"From home plate: the opening ({a0:.1f} to {a1:.1f} degrees), its middle third between the red lines",
                     "low roofs over the near parapet, two stair towers in the left third, the pale ridge's saddle behind the middle")]]
    examples = {}
    posts_cross(p, mesh, examples=examples)
    ride = []
    for kind in ("display column", "garden stem", "overlook rail post"):
        if kind not in examples:
            continue
        turns, point = examples[kind]
        img, (x, z) = ride_frame(exe, p, turns, f"long-{kind.split()[0]}", work)
        eye, tgt, fov = ride_eye(turns)
        u = to_screen(eye, tgt, fov, np.array(point)[None])[0]
        cx, cy = int(np.clip(u[0], 40, SMALL[0] - 40)), int(np.clip(u[1], 40, SMALL[1] - 40))
        inset = cv2.resize(img[cy - 40:cy + 40, cx - 40:cx + 40], (390, 390), interpolation=cv2.INTER_NEAREST)
        frame = img.copy()
        cv2.rectangle(frame, (cx - 40, cy - 40), (cx + 40, cy + 40), (0, 0, 220), 1)
        tile = np.vstack([frame, np.full((6, 390, 3), 245, np.uint8), inset])
        article = "An" if kind[0] in "aeiou" else "A"
        ride.append(R.label(tile, f"{article} {kind} crossing the distant forms", f"middle of its longest crossing, cart at ({x:.0f}, {z:.0f}); inset 4.9x"))
    rows.append(ride)
    return R.sheet_rows(rows, "Chapter 29 (N01): the long view from home plate; posts crossing the distant forms",
                        os.path.join(work, "long-view.jpg"))


def sheet_n02(results, work, baseline=None):
    tiles = []
    for r in results:
        if r.get("missing"):
            continue
        n = r["n"]
        imgs = [cv2.imread(os.path.join(BUILD, f"n02-{n}-{m}.ppm")) for m in ("subject", "plain", "classes")]
        if any(i is None for i in imgs):
            continue
        x0, y0, x1, y1 = r["box"]
        cx, cy = (x0 + x1) // 2, (y0 + y1) // 2
        half = int(max(20, 1.6 * max(x1 - x0, y1 - y0)))
        crops = []
        for im in imgs:
            h, w = im.shape[:2]
            xa, ya = min(max(0, cx - half), w - 2 * half), min(max(0, cy - half), h - 2 * half)
            crop = im[ya:ya + 2 * half, xa:xa + 2 * half]
            crops.append(cv2.resize(crop, (180, 180), interpolation=cv2.INTER_NEAREST))
        tile = np.hstack([crops[0], np.full((180, 4, 3), 245, np.uint8), crops[1], np.full((180, 4, 3), 245, np.uint8), crops[2]])
        sub = f"{r['area']} px at {r['dist']:.0f} m, {r['on']} over {r['cls']}: difference {r['de']:.0f} (median {r['de_median']:.0f})"
        if baseline and n in baseline:
            sub += f"; milestone 3 venue {baseline[n]:.0f}"
        tiles.append(R.label(tile, f"{r['kind']} against {r['cls']}", sub))
    rows = [tiles[i:i + 3] for i in range(0, len(tiles), 3)]
    return R.sheet_rows(rows, "Chapter 29 (N02): each subject, the same frame without it, and its background by class (smallest display, magnified)",
                        os.path.join(work, "n02.jpg"))


# MARK: Command line


def check(n02_cache=None):
    p = params()
    mesh = fcfig.venue_mesh(p)
    exe = R.build_renderer()
    failed = []
    steps = [("ridge", lambda: roof_plan(p, mesh)), ("glazing", lambda: glazing_fit(p, mesh)), ("venue", lambda: venue_checks(p)),
             ("corners", lambda: corner_rays(exe, p)), ("sightlines", lambda: ride_sightlines(exe, p)),
             ("long view", lambda: long_view(p, mesh)), ("posts", lambda: posts_cross(p, mesh)),
             ("N02 subjects", lambda: n02(p, exe, cache=n02_cache)[:2])]
    for name, fn in steps:
        ok, lines = fn()
        print("\n".join(lines))
        print(("PASS" if ok else "FAIL") + f" {name}\n", flush=True)
        if not ok:
            failed.append(name)
    print("All checks passed." if not failed else "Failed: " + ", ".join(failed))
    return 1 if failed else 0


def sheets(outdir, n02_cache=None):
    import pickle
    p = params()
    mesh = fcfig.venue_mesh(p)
    exe = R.build_renderer()
    work = os.path.join(BUILD, "r3-venue")
    os.makedirs(work, exist_ok=True)
    made = [sheet_roof(exe, p, work), sheet_plan(exe, p, mesh, work), sheet_details(exe, p, work), sheet_long(exe, p, mesh, work)]
    if n02_cache and os.path.exists(n02_cache):
        with open(n02_cache, "rb") as f:
            made.append(sheet_n02(pickle.load(f), work))
    os.makedirs(outdir, exist_ok=True)
    for path in made:
        target = os.path.join(outdir, os.path.basename(path))
        os.replace(path, target)
        print(target)
    return 0


if __name__ == "__main__":
    args = sys.argv[1:]
    which = args[0] if args else "check"
    cache = os.path.join(BUILD, "n02-results.pkl")
    if which == "check":
        sys.exit(check(cache))
    if which == "sheets":
        out = args[args.index("--out") + 1] if "--out" in args else os.path.join(HERE, "..", "reviews", "r3-venue")
        sys.exit(sheets(out, cache))
    if which == "variants":
        import pickle
        with open(cache, "rb") as f:
            res = pickle.load(f)
        base = args[args.index("--baseline") + 1] if "--baseline" in args else None
        print("\n".join(n02_variants(res, R.build_renderer(), params(), base)))
        sys.exit(0)
    print(__doc__)
    sys.exit(2)
