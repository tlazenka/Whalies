#!/usr/bin/env python3
"""Measure the ride view's composition of the board on the standard portrait picture (chapter 07, D01).

A floating-point mirror of TurretCamera (StadiumGame), Cameras.jumbotronCorners and PinholeCamera.project
(StadiumKit), with the board housing from VenueScene. It chose the centered candidate's values before the
Swift measurement (ViewTests.theCenteredViewIsMeasuredAndNewGamesKeepTheAcceptedView) could run; that test
measures the real fixed-point camera and is the evidence. Usage:

    python3 -I Apps/Stadium/Records/Views/measure_view.py            # the accepted and centered profiles
    python3 -I Apps/Stadium/Records/Views/measure_view.py --sweep    # the candidate's neighbourhood

Geometry comes from StadiumParameters.stadium: board (43, 24, 119.5), 24 x 13.5 m, facing the field centre
(0, 45); ride ring radius 50 m with rails 4.4 m either side; eye 9 m behind and 3.2 m up; cart wheels 1.1 m
fore and aft, 0.78 m out, 0.34 m up. The usable top is 47 pt of system inset plus a 45 pt menu bar.
"""

import math
import sys

TAU = 2 * math.pi
BOARD = (43.0, 24.0, 119.5)
BOARD_W, BOARD_H = 24.0, 13.5
CENTRE = (0.0, 45.0)
W, H = 390.0, 844.0
USABLE_TOP = 47.0 + 45.0
RING, RAIL = 50.0, 4.4

PROFILES = {
    "accepted": dict(yaw_offset=10.0, pitch_below=18.0, tan_half_v=0.57735),
    "centered": dict(yaw_offset=0.0, pitch_below=17.0, tan_half_v=0.67),
}


def bearing(dx, dz):
    a = math.atan2(dx, dz) / TAU
    return a + 1 if a < 0 else a


def board_corners(margin=0.0, face=0.55):
    tx, tz = -BOARD[0], CENTRE[1] - BOARD[2]
    length = math.hypot(tx, tz)
    nx, nz = tx / length, tz / length
    h = bearing(-nx, -nz)
    rx, rz = math.cos(h * TAU), -math.sin(h * TAU)
    fx, fy, fz = BOARD[0] + nx * face, BOARD[1], BOARD[2] + nz * face
    w, ht = BOARD_W / 2 + margin, BOARD_H / 2 + margin
    pts = [(fx - rx * w, fy + ht, fz - rz * w), (fx + rx * w, fy + ht, fz + rz * w),
           (fx + rx * w, fy - ht, fz + rz * w), (fx - rx * w, fy - ht, fz - rz * w)]
    return [(x, y, -z) for x, y, z in pts]


def camera(x, z, yaw_offset, pitch_below, tan_half_v, behind=9.0, up=3.2, pitch_min=-12.0, pitch_max=12.0):
    yaw = (bearing(BOARD[0] - x, BOARD[2] - z) + yaw_offset / 360) % 1
    fx, fz = math.sin(yaw * TAU), math.cos(yaw * TAU)
    eye = (x - fx * behind, up, z - fz * behind)
    d = (BOARD[0] - eye[0], BOARD[1] - eye[1], BOARD[2] - eye[2])
    elevation = math.atan2(d[1], math.hypot(d[0], d[2])) / TAU
    pitch = min(pitch_max / 360, max(pitch_min / 360, elevation - pitch_below / 360))
    cp = math.cos(pitch * TAU)
    look = (cp * math.sin(yaw * TAU), math.sin(pitch * TAU), cp * math.cos(yaw * TAU))
    target = tuple(eye[i] + look[i] * 10 for i in range(3))
    return (eye[0], eye[1], -eye[2]), (target[0], target[1], -target[2]), tan_half_v


def _sub(a, b): return tuple(a[i] - b[i] for i in range(3))
def _dot(a, b): return sum(a[i] * b[i] for i in range(3))
def _cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def _unit(a):
    n = math.sqrt(_dot(a, a))
    return tuple(c / n for c in a)


def project(cam, p):
    pos, target, tan_half = cam
    forward = _unit(_sub(target, pos))
    right = _unit(_cross(forward, (0, 1, 0)))
    up = _cross(right, forward)
    v = _sub(p, pos)
    depth = _dot(v, forward)
    if depth <= 0.01:
        return None
    aspect = W / H
    ndc_x = _dot(v, right) / (depth * tan_half * aspect)
    ndc_y = _dot(v, up) / (depth * tan_half)
    return ((ndc_x + 1) / 2 * W, (1 - ndc_y) / 2 * H)


def wheels(cam, x, z, heading):
    fx, fz = math.sin(heading * TAU), math.cos(heading * TAU)
    rx, rz = math.cos(heading * TAU), -math.sin(heading * TAU)
    out = []
    for fore in (-1.1, 1.1):
        for side in (-0.78, 0.78):
            px, pz = x + rx * side + fx * fore, z + rz * side + fz * fore
            out.append(project(cam, (px, 0.34, -pz)))
    return out


def compose(x, z, profile):
    cam = camera(x, z, **profile)
    display = [project(cam, c) for c in board_corners()]
    housing = [project(cam, c) for c in board_corners(margin=0.5, face=0.5)]
    every = display + housing
    if any(c is None for c in every):
        return None
    mid = sum(c[0] for c in display) / 4
    area = 0.0
    for k in range(4):
        a, b = display[k], display[(k + 1) % 4]
        area += a[0] * b[1] - b[0] * a[1]
    tangent = bearing(-(z - CENTRE[1]), x - CENTRE[0])
    rolling = [w for heading in (tangent, (tangent + 0.5) % 1) for w in wheels(cam, x, z, heading)]
    return dict(offset=abs(mid - W / 2) / W, top=min(c[1] for c in every),
                left=min(c[0] for c in every), right=max(c[0] for c in every),
                inside=all(0 <= c[0] <= W and USABLE_TOP <= c[1] <= H for c in every),
                share=abs(area) / 2 / (W * H), wheels_low=max(w[1] for w in rolling))


def nearest_pass():
    best = None
    for k in range(640):
        a = 0.5 - k / 640.0
        for radius in (RING - RAIL, RING, RING + RAIL):
            x, z = CENTRE[0] + radius * math.sin(a * TAU), CENTRE[1] + radius * math.cos(a * TAU)
            d = math.hypot(x - BOARD[0], z - BOARD[2])
            if best is None or d < best[0]:
                best = (d, x, z)
    return best


def report(name, profile):
    d, x, z = nearest_pass()
    for label, (px, pz) in (("opening", (0.0, -5.0)), ("nearest %.1f m" % d, (x, z))):
        c = compose(px, pz, profile)
        print("%-9s %-15s midpoint %.3f of the width off centre, top %.0f pt, x %.0f..%.0f pt, %s, "
              "%.1f%% of the picture, lowest wheel centre %.0f pt" % (
                  name, label, c["offset"], c["top"], c["left"], c["right"],
                  "inside" if c["inside"] else "cut", c["share"] * 100, c["wheels_low"]))


def main():
    if "--sweep" in sys.argv:
        d, x, z = nearest_pass()
        for tan_half in (0.62, 0.65, 0.66, 0.67, 0.70):
            for pitch in (15, 16, 17, 18):
                profile = dict(yaw_offset=0.0, pitch_below=float(pitch), tan_half_v=tan_half)
                o, n = compose(0.0, -5.0, profile), compose(x, z, profile)
                print("tanHalfV %.2f pitchBelow %2d: nearest top %.0f x %.0f..%.0f %s share %.3f wheels %.0f | opening top %.0f share %.3f" % (
                    tan_half, pitch, n["top"], n["left"], n["right"], "inside" if n["inside"] else "cut", n["share"],
                    n["wheels_low"], o["top"], o["share"]))
        return
    for name, profile in PROFILES.items():
        report(name, profile)


if __name__ == "__main__":
    main()
