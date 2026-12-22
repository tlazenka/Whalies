#!/usr/bin/env python3
"""Revision 2 · F02 fit survey of the accepted build (develop 6d37695).

Writes survey.json: the fixed points, limits and moving ranges every Field styling study must respect, in the
accepted coordinate systems. Values are read from the source named beside each group; derived values are
computed the way the app computes them. SurveyTests.swift checks the shared values against the live
parameters, so the preview renderer and the app cannot drift apart unnoticed.

    python3 -I Apps/Stadium/Records/Field/survey.py

Frames
  stadium  x toward first base, y up, z from home plate toward centre field (metres); scene = (x, y, -z)
  car      body-local: x right, y up, z aft (forward is -z); origin at the resting body point, 0.59 m above ground
  wheel    axle along car x; radius and width in metres
  board    u along the active width (viewer's right), v up, n toward the field centre; origin at the active centre
  figure   x the person's right, y up, z backward; seat surface y = 0, row floor y = -seatHeight
"""

import json
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
TAU = 2 * math.pi


def bearing(dx, dz):
    a = math.atan2(dx, dz) / TAU
    return a + 1 if a < 0 else a


def survey():
    centre = (0.0, 45.0)
    rows = [(70.0, 2.0), (74.0, 4.5), (78.0, 7.0)]
    seats, start, head_height, torso_height = 64, 0.5, 1.4, 0.8

    def seat_bearing(k):
        return (start - k / seats) % 1.0

    def seat_point(row, k):
        r, base = rows[row]
        a = seat_bearing(k) * TAU
        return (centre[0] + r * math.sin(a), base, centre[1] + r * math.cos(a))

    # Board (StadiumParameters.stadium, Cameras.jumbotronCorners)
    jx, jy, jz, jw, jh = 43.0, 24.0, 119.5, 24.0, 13.5
    tx, tz = -jx, centre[1] - jz
    length = math.hypot(tx, tz)
    nx, nz = tx / length, tz / length
    h = bearing(-nx, -nz)
    rx, rz = math.cos(h * TAU), -math.sin(h * TAU)
    fx, fy, fz = jx + nx * 0.55, jy, jz + nz * 0.55
    corners = [(fx - rx * jw / 2, fy + jh / 2, fz - rz * jw / 2), (fx + rx * jw / 2, fy + jh / 2, fz + rz * jw / 2),
               (fx + rx * jw / 2, fy - jh / 2, fz + rz * jw / 2), (fx - rx * jw / 2, fy - jh / 2, fz - rz * jw / 2)]

    adult = dict(head=0.4, foot=0.15, shin=0.97, thigh=0.9, torso=1.44, neck=0.12)
    adult_height = adult["head"] * (adult["foot"] + adult["shin"] + adult["thigh"] + adult["torso"] + adult["neck"] + 1)

    aisle_seats = list(range(8 // 2 - 1, seats, 8))
    pitch = [TAU * r / seats for r, _ in rows]

    return {
        "source": "develop 6d37695 (Revision 1 complete, dfef06d, plus the manual-only integration workflow)",
        "units": "metres and turns unless noted",
        "frames": {
            "stadium": "x toward first base, y up, z from home plate toward centre field; scene = (x, y, -z)",
            "car": "x right, y up, z aft; origin 0.59 m above ground at rest",
            "board": "u viewer's right along the active width, v up, n toward the field centre",
            "figure": "x right, y up, z backward; seat surface y = 0, row floor y = -seatHeight",
        },
        "field": {
            "source": "KartParameters.fieldCentre, VenueScene (R1), Wear.swift Ground, Cameras.swift SceneMapping.mound",
            "centre": list(centre), "plate": [0.0, 0.0],
            "bases": {"first": [19.4, 19.4], "second": [0.0, 38.8], "third": [-19.4, 19.4]},
            "mound": [0.0, 0.25, 18.44], "moundRadius": 2.7,
            "dirtDiamondHalfDiagonal": 15 * math.sqrt(2), "infieldGrassHalfDiagonal": 9 * math.sqrt(2), "diamondCentre": [0.0, 19.4],
            "foulLines": [[0.0, 0.0, 64.0, 64.0], [0.0, 0.0, -64.0, 64.0]],
            "fieldEdge": 66.0,
        },
        "route": {
            "source": "RideParameters.stadium, KartParameters.stadium",
            "ringRadius": 50.0, "railHalf": 4.4, "roadHalf": 5.0, "points": 64, "startTurns": 0.5,
            "cruiseSpeed": 6.0, "corridor": [50.0 - 5.0, 50.0 + 5.0],
        },
        "bowl": {
            "source": "StandsParameters.stadium, VenueLayout, CrowdCast.accessibleSeats",
            "rows": [{"radius": r, "floor": b, "head": b + head_height, "torso": b + torso_height} for r, b in rows],
            "seatsPerRow": seats, "startTurns": start, "headHeight": head_height, "torsoHeight": torso_height,
            "headRadius": 0.25, "torsoRadius": 0.45, "interactive": seats * len(rows),
            "pitch": pitch, "companionPitch": 0.62, "groupGap": 0.9,
            "aisleAfterSeats": aisle_seats, "aisleHalfWidth": 0.8,
            "accessibleSeats": [6, 38], "bayClear": 1.6, "bayRow": 0,
            "garden": {"firstSeat": 20, "seats": 5},
            "r1Treads": "4 m deep about each row radius, top at the row floor",
            "r1Wall": {"behindBackRow": 2.6, "thickness": 0.6, "height": 12.0},
            "seat0": [round(v, 4) for v in seat_point(0, 0)],
        },
        "rings": [{"row": i, "radius": r, "headHeight": b + head_height} for i, (r, b) in enumerate(rows)],
        "board": {
            "source": "StadiumParameters.stadium, Cameras.jumbotronCorners",
            "centre": [jx, jy, jz], "width": jw, "height": jh, "faceOffset": 0.55,
            "facingTurns": round(bearing(nx, nz), 6), "viewerHeadingTurns": round(h, 6), "normalTowardField": [nx, nz],
            "corners": {"order": "top-left, top-right, bottom-right, bottom-left (viewer)", "stadium": [[round(c, 4) for c in p] for p in corners]},
        },
        "camera": {
            "source": "ViewParameters (RideParameters.stadium), TurretCamera",
            "behind": 9.0, "up": 3.2, "tanHalfV": 0.57735, "yawOffsetDegrees": 10.0, "pitchBelowDegrees": 18.0,
            "pitchRangeDegrees": [-12.0, 12.0], "zoomMax": 2.5, "picture": [390.0, 844.0],
            "aim": "the board centre, offset in yaw; the pitcher fade moves the eye (onHim)",
        },
        "car": {
            "source": "BullpenCartParameters (RideParameters.stadium), StadiumScene, RideRig.hopLift and rock",
            "wheels": {"back": 1.1, "front": 1.1, "side": 0.78, "centreHeight": 0.34, "radius": 0.34, "r1Width": 0.26},
            "rideHeight": 0.25, "bodyOrigin": 0.59,
            "hop": {"ticks": 20, "lift": 0.35, "shape": "0.35 sin(pi t / ticks) per wheel", "rollGain": 0.18, "pitchGain": 0.1,
                    "rollRule": "(left - right) * 0.18 rad, left = rear left + front left",
                    "pitchRule": "(front - rear) * 0.1 rad"},
            "outlets": {"side": 0.4, "aft": 1.45, "height": 0.32, "r1Pipe": {"radius": 0.06, "length": 0.4}},
            "turret": {"height": 1.75, "box": [0.6, 0.4, 0.7], "barrel": [0.2, 0.2, 1.0], "barrelForward": 0.55,
                       "ring": {"radius": 0.4, "height": 0.3, "centre": 1.47}},
            "driver": {"forward": 0.2, "left": 0.35, "height": 1.15, "flameRadius": 0.3},
            "mascot": {"orbit": 0.6, "height": 2.2, "rule": "0.6 m behind the turret heading, turning with it"},
            "r1Body": {"width": 1.66, "height": 0.5, "length": 4.1, "cabin": [1.43, 0.48, 1.85]},
            "fade": "opacity 1 to 0.4 with the pitcher fade",
        },
        "phone": {
            "source": "Look.phoneBox (world prop), FanPhone (overlay)",
            "worldBox": [0.08, 0.16, 0.012],
            "overlay": "live screen rectangle frame.screen, drawn 18 pt wider and 30 pt taller with its bezel",
        },
        "fielders": {
            "source": "Fielder.all, Fielder.runnerSpots (StadiumGame/Pitcher.swift)",
            "catcher": [0.0, -1.5], "batter": [-0.9, -0.4], "umpire": [0.0, -2.6], "first": [18.9, 18.6], "second": [6.0, 33.0],
            "short": [-6.0, 33.0], "third": [-18.9, 18.6], "left": [-30.0, 85.0], "centre": [0.0, 102.0], "right": [30.0, 85.0],
            "runners": [[18.0, 20.8], [-1.4, 37.4], [-17.9, 18.0]],
        },
        "people": {
            "source": "f-adult-cap-body.json build, FigureBuild.standingHeads",
            "adultHeadHeight": 0.4, "adultStandingHeads": 4.58, "A": round(adult_height, 4),
            "grips": "per person: FigureAnchors.leftGrip and rightGrip in figure-local space, posed first",
        },
    }


if __name__ == "__main__":
    data = survey()
    path = os.path.join(HERE, "survey.json")
    with open(path, "w", encoding="utf-8") as f:
        json.dump(data, f, indent=1, sort_keys=True)
        f.write("\n")
    print(f"wrote {path}: A = {data['people']['A']} m, board facing {data['board']['facingTurns']} turns")
