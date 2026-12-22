#!/usr/bin/env python3
"""Revision 3, milestone 3: the cart's articulation and surface contact (chapter 28), drawn from the library.

    python3 -I car_study.py check                    the pose rules over the hop range, printed
    python3 -I car_study.py SHEET --out DIR          one sheet: hops, fitting, outlets or compare; "all" makes every sheet

The pose is RideRig.cartPose: the shell on the least-squares plane through the four lifted hubs (fc_car_pose, the C
the app links), pivoting at the hubs' centre; wheels at their own lift; the flame driver riding the cabin; the serving
dish, barrel and Whaley's cradle at the logical place; the service fitting's strut from the deck's race to the dish's
bearing. Hop lifts follow RideRig.hopLift over the accepted 20-tick hop. The renderer's car command draws the same
pose (car.pose 3) or Revision 2's (car.pose 2) for comparison.
"""

import ctypes as C
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fcfig as F  # noqa: E402
import review as R  # noqa: E402

HOP_TICKS, HOP_LIFT = 20, 0.35
SIDE, FRONT, BACK, HUB, RIDE = 0.78, 1.1, 1.1, 0.34, 0.25
PIPE_SIDE, PIPE_BACK, PIPE_HEIGHT = 0.4, 1.45, 0.32
TRAVEL = 0.195
WHEELS = ["rear left", "rear right", "front left", "front right"]


def hop_lift(left):
    """RideRig.hopLift: a hop's rise with `left` ticks of its countdown to go."""
    if left <= 0:
        return 0.0
    return math.sin(math.pi * (HOP_TICKS - left) / HOP_TICKS) * HOP_LIFT


def plane(lifts):
    lib = F.lib()
    lib.fc_car_pose.argtypes = [C.c_float, C.c_float, C.c_float, C.POINTER(C.c_float), C.POINTER(C.c_float)]
    out = (C.c_float * 3)()
    lib.fc_car_pose(SIDE, FRONT, BACK, (C.c_float * 4)(*lifts), out)
    return out[0], out[1], out[2]


def rotate(v, axis, angle):
    c, s = math.cos(angle), math.sin(angle)
    ax, ay, az = axis
    cross = (ay * v[2] - az * v[1], az * v[0] - ax * v[2], ax * v[1] - ay * v[0])
    d = ax * v[0] + ay * v[1] + az * v[2]
    return tuple(v[i] * c + cross[i] * s + axis[i] * d * (1 - c) for i in range(3))


def shell(lifts):
    """The shell's frame at heading 0 (scene coordinates): origin and a function taking a local point to the scene."""
    rise, roll, pitch = plane(lifts)

    def turn(v):
        return rotate(rotate(v, (1, 0, 0), pitch), (0, 0, -1), roll)
    body = tuple(a + b for a, b in zip((0, HUB + rise, 0), turn((0, RIDE, 0))))

    def on_body(p):
        q = turn(p)
        return tuple(body[i] + q[i] for i in range(3))
    return on_body, turn


def relative_travel(lifts):
    """Each wheel's motion in its arch, along the shell's up: positive into the arch."""
    on_body, turn = shell(lifts)
    up = turn((0, 1, 0))
    out = []
    for k in range(4):
        rear, left = k < 2, k % 2 == 0
        rest = on_body(((-SIDE if left else SIDE), HUB - (HUB + RIDE), (BACK if rear else -FRONT)))
        hub = ((-SIDE if left else SIDE), HUB + lifts[k], (BACK if rear else -FRONT))
        out.append(sum((hub[i] - rest[i]) * up[i] for i in range(3)))
    return out


def outlet_offsets(lifts):
    """How far each drawn outlet stands from the core's emission point (which ignores the hop), in metres."""
    on_body, _ = shell(lifts)
    out = []
    for x in (-PIPE_SIDE, PIPE_SIDE):
        drawn = on_body((x, PIPE_HEIGHT - (HUB + RIDE), PIPE_BACK))
        core = (x, PIPE_HEIGHT, PIPE_BACK)
        out.append(math.dist(drawn, core))
    return out


def check():
    lines, failures = [], []
    worst_travel, worst_pose = 0.0, None
    worst_outlet, outlet_pose = 0.0, None
    levels = [hop_lift(k) for k in range(HOP_TICKS + 1)]
    seen = sorted(set(round(l, 4) for l in levels))
    combos = 0
    for a in seen:
        for b in seen:
            for c in seen:
                for d in seen:
                    lifts = (a, b, c, d)
                    combos += 1
                    t = relative_travel(lifts)
                    m = max(abs(x) for x in t)
                    if m > worst_travel:
                        worst_travel, worst_pose = m, lifts
                    o = max(outlet_offsets(lifts))
                    if o > worst_outlet:
                        worst_outlet, outlet_pose = o, lifts
    lines.append(f"Wheels: over {combos} combinations of the hop's {len(seen)} distinct lifts, a wheel moves at most "
                 f"{worst_travel * 1000:.0f} mm in its arch (travel {TRAVEL * 1000:.0f} mm), at lifts "
                 + " ".join(f"{x:.3f}" for x in worst_pose))
    if worst_travel > TRAVEL - 0.01:
        failures.append("a wheel leaves its arch's travel")
    # Pure pitch and roll are matched exactly; only the four wheels' twist is left over.
    for name, lifts in (("a front hop", (0, 0, HOP_LIFT, 0)), ("both fronts", (0, 0, HOP_LIFT, HOP_LIFT)),
                        ("both lefts", (HOP_LIFT, 0, HOP_LIFT, 0)), ("front left and rear right", (0, HOP_LIFT, HOP_LIFT, 0))):
        t = relative_travel(lifts)
        lines.append(f"  {name} at the peak: " + ", ".join(f"{w} {x * 1000:+.0f} mm" for w, x in zip(WHEELS, t)))
    lines.append(f"Outlets: the drawn outlets ride the shell; the core's emission points ignore the hop, so they stand up to "
                 f"{worst_outlet * 1000:.0f} mm apart at lifts " + " ".join(f"{x:.3f}" for x in outlet_pose)
                 + " (single rear hop: " + ", ".join(f"{x * 1000:.0f}" for x in outlet_offsets((0, HOP_LIFT, 0, 0))) + " mm)")
    lines.append("")
    lines.append("All checks passed." if not failures else "FAILURES:\n  " + "\n  ".join(failures))
    print("\n".join(lines))
    return not failures


# MARK: Sheets

def car_lines(lifts, turret=0.0, pose=3, paint=1):
    l = " ".join(f"{v:.4f}" for v in lifts)
    return [f"param car.pose {pose}", f"car 0 0 0 {l} {turret:.4f} 1 {paint} 0"]


def shoot(exe, s, size, camera, lifts, name, outdir, label, sub=None, turret=0.0, pose=3, extra=(), markers=()):
    sc = R.car_scene(s, size, camera, lifts=lifts, turret=turret, paint=1)
    # car_scene already placed a Revision 3 car; replace its car line with this pose's.
    sc.lines = [ln for ln in sc.lines if not ln.startswith("car ")] + list(extra) + car_lines(lifts, turret, pose)
    for at, r, rgb in markers:
        sc.add(f"marker {at[0]:.4f} {at[1]:.4f} {at[2]:.4f} {r:.3f} {rgb[0]} {rgb[1]} {rgb[2]}")
    img = R.render(exe, sc, name, outdir)
    return R.label(img, label, sub)


VIEWS = [("left side", (520, 300), "camera ortho 0 1.05 0 1 0 0 0 1 0 1.3"),
         ("rear three-quarter, right", (380, 300), "camera persp 4.4 2.2 5.2 0 0.75 0 30"),
         ("front three-quarter, left", (380, 300), "camera persp -4.2 2.0 -4.8 0 0.75 0 30")]


def hop_cases():
    """One front hop and the opposite rear hop through their frames, then both together (countdown ticks to go)."""
    frames = [("rising", 15), ("peak", 10), ("falling", 5)]
    rows = []
    for title, wheels in (("front-left hop", (2,)), ("rear-right hop", (1,)), ("both together", (1, 2))):
        rows.append((title, [(f"{title}, {name}", tuple(hop_lift(left) if k in wheels else 0.0 for k in range(4))) for name, left in frames]))
    return rows


def sheet_hops(exe, outdir):
    s = R.survey()
    rows = []
    for title, frames in hop_cases():
        for view, size, camera in VIEWS[:2]:
            row = []
            for name, lifts in frames:
                t = relative_travel(lifts)
                sub = f"{view}; in the arches " + " ".join(f"{x * 1000:+.0f}" for x in t) + " mm"
                row.append(shoot(exe, s, size, camera, lifts, f"hop-{name}-{view[:5]}".replace(" ", "-").replace(",", ""), outdir, name, sub))
            rows.append(row)
    path = os.path.join(outdir, "hops.jpg")
    return R.sheet_rows(rows, "Chapter 28: the shell follows each wheel; the dish, barrel and Whaley keep the core's place", path)


def sheet_fitting(exe, outdir):
    s = R.survey()
    cases = [("at rest", (0, 0, 0, 0)), ("every wheel at its peak: the strut shortest", (HOP_LIFT,) * 4),
             ("both left wheels: the deck rolls", (HOP_LIFT, 0, HOP_LIFT, 0)), ("front left and rear right: twist", (0, HOP_LIFT, HOP_LIFT, 0))]
    cams = [("from the left, into the open crown", "camera persp -2.6 2.6 -0.6 0 1.1 0 30"),
            ("from behind, turret turned", "camera persp 0.6 2.4 3.0 0 1.15 0 30")]
    rows = []
    for view, camera in cams:
        row = []
        for title, lifts in cases:
            rise, roll, pitch = plane(lifts)
            sub = f"{view}; rise {rise * 1000:.0f} mm, roll {math.degrees(roll):+.1f}, pitch {math.degrees(pitch):+.1f} deg"
            turret = 0.0 if "left" in view else 0.3
            row.append(shoot(exe, s, (340, 300), camera, lifts, f"fit-{title[:10]}-{view[:6]}".replace(" ", "-"), outdir, title, sub,
                             turret=turret, extra=["param car.standins 0"]))
        rows.append(row)
    path = os.path.join(outdir, "fitting.jpg")
    return R.sheet_rows(rows, "Chapter 28: the service fitting keeps both ends attached as the deck rocks beneath the dish", path)


def sheet_outlets(exe, outdir):
    s = R.survey()
    cases = [("at rest", (0, 0, 0, 0)), ("rear-right hop at its peak", (0, HOP_LIFT, 0, 0)), ("both rear wheels at the peak", (HOP_LIFT, HOP_LIFT, 0, 0)),
             ("front-left hop at its peak", (0, 0, HOP_LIFT, 0))]
    row = []
    for title, lifts in cases:
        o = outlet_offsets(lifts)
        marks = [((x, PIPE_HEIGHT, PIPE_BACK), 0.03, (0.95, 0.15, 0.15)) for x in (-PIPE_SIDE, PIPE_SIDE)]
        row.append(shoot(exe, s, (340, 320), "camera persp 1.2 1.1 5.0 0 0.6 1.0 26", lifts, f"outlet-{title[:12]}".replace(" ", "-"), outdir,
                         title, "red: the core's emission points; drawn outlets " + ", ".join(f"{x * 1000:.0f}" for x in o) + " mm away",
                         markers=marks))
    path = os.path.join(outdir, "outlets.jpg")
    return R.sheet_rows([row], "Chapter 28: the drawn outlets ride the shell; the core's projected origins ignore the hop (accepted, DD-R3-28)", path)


def sheet_compare(exe, outdir):
    s = R.survey()
    rows = []
    for title, lifts in (("front-left hop at its peak", (0, 0, HOP_LIFT, 0)), ("both rear wheels at the peak", (HOP_LIFT, HOP_LIFT, 0, 0))):
        row = []
        for pose, name in ((2, "Revision 2's articulation: average rise, damped rock; dish and occupants rise with it (no fitting drawn)"),
                           (3, "Revision 3: plane through the hubs; driver in the cabin; dish logical; fitting")):
            for view, size, camera in VIEWS[:2]:
                row.append(shoot(exe, s, size, camera, lifts, f"cmp-{pose}-{title[:10]}-{view[:5]}".replace(" ", "-"), outdir,
                                 f"{title}, {view}", name, pose=pose))
        rows.append(row)
    path = os.path.join(outdir, "compare.jpg")
    return R.sheet_rows(rows, "Chapter 28: Revision 2 and Revision 3 articulation at the same lifts", path)


def main():
    args = sys.argv[1:]
    if not args:
        print(__doc__)
        return 2
    if args[0] == "check":
        return 0 if check() else 1
    outdir = args[args.index("--out") + 1] if "--out" in args else os.path.join(HERE, "..", "reviews", "r3-field")
    os.makedirs(outdir, exist_ok=True)
    exe = R.build_renderer()
    work = os.path.join(R.BUILD, "r3-car")
    os.makedirs(work, exist_ok=True)
    made = []
    for name, fn in (("hops", sheet_hops), ("fitting", sheet_fitting), ("outlets", sheet_outlets), ("compare", sheet_compare)):
        if args[0] in (name, "all"):
            made.append(fn(exe, work))
    for path in made:
        target = os.path.join(outdir, os.path.basename(path))
        os.replace(path, target)
        print(target)
    return 0


if __name__ == "__main__":
    sys.exit(main())
