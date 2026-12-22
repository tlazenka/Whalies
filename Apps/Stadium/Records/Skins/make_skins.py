#!/usr/bin/env python3
"""Author the two bundled skin packages, Field and Shapes, from the recipes below.

Every bundled resource is a recipe: a built-in StadiumKit generator plus data parameters.
No mesh, texture, sound or font file is bundled, and no input comes from outside this script.

Run from the repository root:

    python3 -I Apps/Stadium/Records/Skins/make_skins.py

It writes Sources/StadiumKit/Resources/Skins/{field,shapes}/, the package pins in
Sources/StadiumKit/Skin/SkinPins.swift, the export rows in Records/exports.csv, the contribution
rows in Records/contributions.csv and both packages' bindings in Records/roles.csv, and prints the
seat-fit report used by design decision DD-B2. Output is byte-for-byte deterministic.
"""

import csv
import hashlib
import io
import json
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
STADIUM = os.path.normpath(os.path.join(HERE, "..", ".."))
SKINS = os.path.join(STADIUM, "Sources", "StadiumKit", "Resources", "Skins")
PINS = os.path.join(STADIUM, "Sources", "StadiumKit", "Skin", "SkinPins.swift")
RECORDS = os.path.join(STADIUM, "Records")
AUTHOR = "Claude Opus 5.5"
DATE = "2026-12-11"
TOOL = "Records/Skins/make_skins.py (Python 3, json.dumps indent=2 sort_keys)"

HEAD_HEIGHT = 1.4  # StandsParameters.stadium.headHeight: logical head centre above the row floor

SIGNALS = ["pensive", "happy", "alarmed", "whistling", "tongueOut", "exasperated"]
SPECTATOR_POSES = {"sit": "seated", "ask": "request", "catch": "receiving", "flinch": "struck", "scroll": "phone"}
FIELD_POSES = {"ready": "stance", "follow": "track", "respond": "react"}
SPECTATOR_ANCHORS = {"seatContact": "seat", "skull": "head", "crownTop": "crown", "eyeLine": "gaze", "faceFront": "face",
                     "shirtFront": "torso", "leftPalm": "leftGrip", "rightPalm": "rightGrip", "aboveCrown": "thought",
                     "leftSole": "leftFoot", "rightSole": "rightFoot"}
FIELD_ANCHORS = {k: v for k, v in SPECTATOR_ANCHORS.items() if v not in ("seat", "thought")}

ROLES = [
    "venue.shell", "venue.tier", "venue.seat", "venue.aisle", "venue.accessibleBay", "venue.garden", "venue.board", "venue.identity",
    "surface.turf", "surface.dirt", "surface.line", "surface.base", "surface.boundary",
    "ride.vehicle", "ride.wheel", "ride.outlet", "ride.deliveryMount", "ride.bubble",
    "performer.mascot", "performer.driver",
    "spectator.child", "spectator.teen", "spectator.adult", "spectator.olderAdult",
    "support.seat", "support.wheelchair",
    "field.pitcher", "field.catcher", "field.batter", "field.infielder", "field.outfielder", "field.runner", "field.official",
    "team.home", "team.visitor",
    "prop.hotDog", "prop.bun", "prop.mustard", "prop.ball", "prop.phone", "prop.collectible", "prop.glove", "prop.bat",
    "signal.thought", "signal.hotDog", "signal.baseball", "signal.music", "signal.star", "signal.correct", "signal.incorrect",
    "signal.beat", "signal.lock", "signal.call",
    "effect.residue", "effect.wear", "effect.spray", "effect.lens",
    "display.field", "display.portrait", "display.nativeGame", "display.phone", "display.overlay",
    "audio.beat", "audio.crowd", "audio.request", "audio.contact", "audio.decision", "audio.activity",
]
assert len(ROLES) == 68 and len(set(ROLES)) == 68

# App-owned services, declared explicitly in both packages (chapter 03).
SERVICES = {
    "performer.mascot": "baseline.whaley",
    "performer.driver": "baseline.flame",
    "display.nativeGame": "whaley.embedded",
    "display.phone": "phone.explorer",
    "effect.lens": "baseline.waterLens",
}

# Construction studies in bare-head units (chapter 04). Standing height = foot + shin + thigh + torso + neck + 1.
STUDIES = {
    "younger-child": dict(head=0.34, width=0.86, depth=0.94, neck=0.10, torso=0.98, thigh=0.62, shin=0.56, foot=0.12, upperArm=0.55,
                          forearm=0.50, shoulders=1.05, hips=0.62, chest=0.62, limb=0.13, lean=0.04),
    "older-child": dict(head=0.35, width=0.84, depth=0.93, neck=0.12, torso=1.10, thigh=0.74, shin=0.72, foot=0.13, upperArm=0.66,
                        forearm=0.62, shoulders=1.22, hips=0.66, chest=0.62, limb=0.13, lean=0.03),
    "teen": dict(head=0.37, width=0.80, depth=0.92, neck=0.15, torso=1.38, thigh=0.98, shin=0.98, foot=0.14, upperArm=0.86,
                 forearm=0.80, shoulders=1.30, hips=0.66, chest=0.60, limb=0.12, lean=0.02),
    "adult": dict(head=0.40, width=0.82, depth=0.95, neck=0.12, torso=1.44, thigh=0.90, shin=0.97, foot=0.15, upperArm=0.84,
                  forearm=0.76, shoulders=1.62, hips=0.80, chest=0.68, limb=0.14, lean=0.02),
    "broad-adult": dict(head=0.40, width=0.84, depth=0.96, neck=0.12, torso=1.40, thigh=0.90, shin=1.00, foot=0.15, upperArm=0.84,
                        forearm=0.76, shoulders=1.76, hips=0.86, chest=0.80, limb=0.15, lean=0.05),
    "older-adult": dict(head=0.40, width=0.82, depth=0.96, neck=0.12, torso=1.42, thigh=0.90, shin=0.98, foot=0.15, upperArm=0.84,
                        forearm=0.78, shoulders=1.55, hips=0.84, chest=0.72, limb=0.14, lean=0.16),
    "upright-older": dict(head=0.40, width=0.80, depth=0.95, neck=0.12, torso=1.44, thigh=0.90, shin=0.97, foot=0.15, upperArm=0.84,
                          forearm=0.78, shoulders=1.50, hips=0.82, chest=0.66, limb=0.13, lean=0.03),
    "athlete": dict(head=0.38, width=0.80, depth=0.95, neck=0.15, torso=1.45, thigh=1.05, shin=1.02, foot=0.13, upperArm=0.90,
                    forearm=0.82, shoulders=1.62, hips=0.78, chest=0.68, limb=0.14, lean=0.03),
}

RANGES = {  # standing heads and shoulder breadth in head widths, chapter 04
    "younger-child": ((3.0, 3.5), (0.95, 1.20)), "older-child": ((3.5, 4.0), (1.10, 1.35)), "teen": ((4.1, 4.7), (1.15, 1.45)),
    "adult": ((4.0, 4.6), (1.40, 1.80)), "broad-adult": ((4.0, 4.6), (1.40, 1.80)), "older-adult": ((4.0, 4.6), (1.40, 1.80)),
    "upright-older": ((4.0, 4.6), (1.40, 1.80)), "athlete": ((4.2, 4.9), (1.35, 1.85)),
}


def standing_heads(b):
    return b["foot"] + b["shin"] + b["thigh"] + b["torso"] + b["neck"] + 1


def seated_fit(b):
    """Python mirror of FigureRig.seated(_:pose:.seated:headHeight:) for the fit report."""
    h = b["head"]
    hip_y = 0.2 * h
    lean = b["lean"]
    neck_y = hip_y + math.cos(lean) * b["torso"] * h
    nod = lean * 0.4
    head_y = neck_y + b["neck"] * h + math.cos(nod) * 0.5 * h
    seat = HEAD_HEIGHT - head_y
    need = (hip_y + seat - (b["shin"] + b["foot"]) * h) / (b["thigh"] * h)
    drop = min(math.radians(24), max(math.radians(8), math.asin(max(-1, min(1, need))) + 0.004))
    knee_y = hip_y - math.sin(drop) * b["thigh"] * h
    ankle_y = -seat + b["foot"] * h
    planted = b["shin"] * h >= knee_y - ankle_y
    if planted:
        clearance = 0.0
    else:
        sole = knee_y - b["shin"] * h * math.cos(math.radians(10)) - b["foot"] * h * 0.6
        clearance = sole + seat
    return seat, planted, clearance


def compact(base, heads=4.0):
    """Revision 3's compact adult (chapter 21, DD-R3-9): the study at the same stature with `heads` bare heads. Every
    proportion stays in head units, so shoulders keep their head widths and limbs their thickness; only the body
    lengths shrink together. The least thigh-to-shin shift, in steps of 0.01 head, keeps the soles planted."""
    b = STUDIES[base]
    stature = standing_heads(b) * b["head"]
    k = (heads - 1) / (standing_heads(b) - 1)
    out = dict(b, head=round(stature / heads, 4))
    for key in ("neck", "torso", "thigh", "shin", "foot", "upperArm", "forearm"):
        out[key] = round(b[key] * k, 4)
    for step in range(13):
        trial = dict(out, thigh=round(out["thigh"] - 0.01 * step, 4), shin=round(out["shin"] + 0.01 * step, 4))
        if seated_fit(trial)[1]:
            return single_precision_heads(trial, heads)
    raise AssertionError(f"{base} cannot plant its soles at {heads} heads")


def single_precision_heads(b, heads):
    """The app adds the lengths in single precision (FigureBuild.standingHeads), so a study meant to be `heads` tall must
    not fall a rounding step short: lengthen the neck by 0.0001 head until it reaches `heads` there."""
    import struct

    def f32(x):
        return struct.unpack("f", struct.pack("f", x))[0]

    def standing(t):
        total = f32(t["foot"])
        for key in ("shin", "thigh", "torso", "neck"):
            total = f32(total + f32(t[key]))
        return f32(total + 1.0)

    out = dict(b)
    while standing(out) < heads:
        out["neck"] = round(out["neck"] + 0.0001, 4)
    return out


# Field's adults and older adults from Revision 3; Shapes and every other Field study keep Revision 2's.
for _base in ("adult", "broad-adult", "older-adult", "upright-older"):
    STUDIES["compact-" + _base] = compact(_base)
    RANGES["compact-" + _base] = RANGES[_base]


def rgb(*c):
    return [round(x, 3) for x in c]


SKIN_TONES = [rgb(0.96, 0.80, 0.66), rgb(0.89, 0.68, 0.52), rgb(0.78, 0.56, 0.40), rgb(0.62, 0.42, 0.28), rgb(0.47, 0.31, 0.21),
              rgb(0.34, 0.23, 0.16)]


class Package:
    def __init__(self, pid, name, style, revision=1):
        self.id = pid
        self.name = name
        self.style = style
        self.files = {}      # resource id -> recipe dict
        self.meta = {}       # resource id -> (provenance, uses, fallback)
        self.roles = {}
        self.revision = revision

    def recipe(self, rid, generator, parameters, provenance, uses=(), fallback=None):
        assert rid not in self.files, rid
        self.files[rid] = {"generator": generator, "style": self.style, "parameters": parameters}
        self.meta[rid] = (provenance, list(uses), fallback)
        return rid

    def bind(self, role, value):
        assert role in ROLES and role not in self.roles, role
        self.roles[role] = value


def figure(build, look, field=False):
    return {"build": build, "look": look, "poses": dict(FIELD_POSES if field else SPECTATOR_POSES),
            "anchors": dict(FIELD_ANCHORS if field else SPECTATOR_ANCHORS)}


def look(skin, shirt, lower, shoes, hair, accent, hairStyle, sleeves, legwear, accessory, pattern):
    return {"skin": skin, "shirt": shirt, "lower": lower, "shoes": shoes, "hair": hair, "accent": accent, "hairStyle": hairStyle,
            "sleeves": sleeves, "legwear": legwear, "accessory": accessory, "pattern": pattern}


def variant(vid, world, close_up, faces, field=False):
    poses = {v: k for k, v in (FIELD_POSES if field else SPECTATOR_POSES).items()}
    anchors = {v: k for k, v in (FIELD_ANCHORS if field else SPECTATOR_ANCHORS).items()}
    return {"variant": vid, "world": world, "closeUp": close_up, "expressions": faces, "poses": poses, "anchors": anchors}


def people(pkg, prefix, people_spec, field_spec, faces, portrait, field_provenance=None, revised=None):
    """Spectator and field variants: one world recipe each, a shared face sheet and close-up treatment. `revised` maps
    a study to the contribution that changed it, so an untouched recipe keeps its original record."""
    pkg.recipe(faces["id"], "faces", faces["parameters"], provenance=f"{prefix}-PEOPLE")
    pkg.recipe(portrait["id"], "portrait", portrait["parameters"], provenance=f"{prefix}-PEOPLE", uses=[faces["id"]])
    for role, variants in people_spec.items():
        bound = []
        for vid, study, lk in variants:
            provenance = (revised or {}).get(study, f"{prefix}-PEOPLE")
            rid = pkg.recipe(f"{vid}-body", "figure", figure(STUDIES[study], lk), provenance=provenance)
            bound.append(variant(vid, rid, portrait["id"], faces["id"]))
        pkg.bind(role, bound)
    for role, (vid, lk) in field_spec.items():
        rid = pkg.recipe(f"{vid}-body", "figure", figure(STUDIES["athlete"], lk, field=True), provenance=field_provenance or f"{prefix}-PEOPLE")
        pkg.bind(role, [variant(vid, rid, portrait["id"], faces["id"], field=True)])


def part(pkg, role, rid, generator, part_name, colors, provenance, **extra):
    params = {"part": part_name, "colors": colors}
    params.update(extra)
    pkg.bind(role, pkg.recipe(rid, generator, params, provenance=provenance))


# Revision 2 first-study colours (chapter 19 swatches where given, otherwise authored), keyed by the
# FieldConstruction slot names; the library carries the same values as its defaults.
R2_SLOTS = {
    "structure": rgb(0.765, 0.761, 0.686), "structureShade": rgb(0.620, 0.616, 0.553), "recess": rgb(0.227, 0.247, 0.267),
    "steel": rgb(0.333, 0.439, 0.478), "roof": rgb(0.788, 0.800, 0.769), "roofUnder": rgb(0.549, 0.569, 0.549),
    "wallGlass": rgb(0.827, 0.918, 0.875), "mullion": rgb(0.333, 0.439, 0.478), "lit": rgb(1.0, 0.953, 0.839),
    "rail": rgb(0.333, 0.439, 0.478), "seat": rgb(0.204, 0.482, 0.522), "seatBand": rgb(0.165, 0.404, 0.439),
    "seatBracket": rgb(0.333, 0.439, 0.478), "landing": rgb(0.706, 0.702, 0.627), "planter": rgb(0.541, 0.522, 0.467),
    "foliage": rgb(0.271, 0.420, 0.282), "foliageHigh": rgb(0.239, 0.376, 0.251), "stem": rgb(0.420, 0.353, 0.267),
    "distant": rgb(0.706, 0.745, 0.753), "distantFar": rgb(0.796, 0.831, 0.827), "ridge": rgb(0.867, 0.886, 0.847),
    "fascia": rgb(0.910, 0.890, 0.820), "pile": rgb(0.302, 0.573, 0.416), "pileTurned": rgb(0.337, 0.600, 0.439),
    "pileJoint": rgb(0.275, 0.529, 0.373), "backing": rgb(0.235, 0.271, 0.259), "clay": rgb(0.659, 0.365, 0.220),
    "clayEdge": rgb(0.718, 0.420, 0.263), "line": rgb(0.957, 0.949, 0.918), "base": rgb(0.969, 0.961, 0.933),
    "boundary": rgb(0.180, 0.353, 0.294), "wearBrushed": rgb(0.388, 0.635, 0.463), "wearFlat": rgb(0.525, 0.682, 0.533),
    "fringe": rgb(0.357, 0.604, 0.431),
    "paint": rgb(1.0, 0.765, 0.239), "splash": rgb(0.812, 0.263, 0.224), "glazing": rgb(0.204, 0.341, 0.416),
    "trim": rgb(0.086, 0.149, 0.204), "lamp": rgb(0.945, 0.933, 0.875), "lampRear": rgb(0.702, 0.188, 0.165),
    "seam": rgb(0.33, 0.25, 0.10), "recess": rgb(0.227, 0.247, 0.267), "rim": rgb(0.8, 0.533, 0.227),
    "tyre": rgb(0.122, 0.145, 0.165), "hub": rgb(0.165, 0.173, 0.18), "spoke": rgb(0.8, 0.533, 0.227),
}

# The car's construction studies (chapter 16, fitted to the measured rig; DD-H1, DD-H2). Rig values come from
# the accepted build at run time and are not repeated here.
R2_CAR = {
    "car.travel": 0.195, "car.tailStation": 131, "car.deck": 0.88, "car.cowl": 0.72, "car.nose": 0.40,
    "car.cabinFront": -0.86, "car.cabinBack": 0.45, "car.screenTop": 1.12, "car.screenCorner": 1.0, "car.screenTopZ": -0.58,
    "car.cabinHalf": 0.70, "car.paneHalf": 0.76, "car.paneTop": 0.93, "car.paneBack": 0.14, "car.cupDrop": 0.075,
    "car.wingGap": 0.20, "car.tyreWidth": 0.26, "car.paintLayer": 1,
}

# The shell, roof and outfield studies under the library's parameter names (fractions of A unless noted; DD-G1, DD-G2).
R2_SHELL = {
    "shell.piers": 94, "shell.pier": 0.2, "shell.walk": 1.5, "shell.headroom": 1.4, "shell.lintelLow": 1.4, "shell.lintelHigh": 1.6,
    "shell.glassTop": 2.6, "shell.cap": 2.8, "shell.glassModules": 4, "shell.thickness": 0.6, "shell.parapet": 0.62,
    "shell.glassRecess": 0.3, "shell.concourseDepth": 4.5,
    "roof.firstPier": 24, "roof.lastPier": 44, "roof.everyPier": 2, "roof.fold": 0.4, "roof.rise": 0.08, "roof.depth": 0.05,
    "roof.referenceZ": 0, "roof.chordWidth": 0.9, "roof.chordHeight": 0.7,
    "gap.from": round(-8 / 360, 6), "gap.to": round(48 / 360, 6),
    "deck.back": 101, "deck.topA": 24, "deck.topB": 19.5, "deck.topC": 15.5, "deck.topD": 16.5, "deck.topE": 21,
    "canopy.height": 3, "canopy.reach": 7.5,
    "fascia.from": round(12 / 360, 6), "fascia.to": round(44 / 360, 6), "fascia.height": 2.6, "fascia.band": 2.4, "fascia.setback": 2.5,
    "distant.tower0": -0.012, "distant.tower1": 0.118,
}


# Revision 3 (chapter 29): the roof's deep chords, deck, purlin lines and edges, the glazing bay's frames and the long
# view's towers and ridge under the library's parameter names (fractions of A for the glazing; DD-R3-30 to DD-R3-36).
# The Revision 2 glazing keys the library no longer reads are dropped. The ridge's radius is not listed: it keeps the
# library's own default, 820 m (fc_venue.c; DD-R3-50).
R3_SHELL = {k: v for k, v in R2_SHELL.items() if k not in ("shell.glassRecess", "shell.glassModules")}
R3_SHELL.update({
    "roof.chordHeight": 1.3, "roof.web": 0.45, "roof.endPost": 0.9, "roof.deck": 0.35, "roof.purlinSteps": 25, "roof.runSteps": 5,
    "roof.endOverhang": 2.0, "roof.bayDivisions": 4,
    "glazing.recess": 0.12, "glazing.jamb": 0.02, "glazing.mullion": 0.04, "glazing.panes": 4, "glazing.frameDepth": 0.06,
    "distant.tower0": -0.0083, "distant.towerRadius0": 204, "distant.towerHeight0": 28,
    "distant.tower1": 0.0072, "distant.towerRadius1": 158, "distant.towerHeight1": 24,
})


def field_package():
    p = Package("field", "Field", "rounded", revision=3)
    t = SKIN_TONES
    navy, cream, red, teal, gold, plum, green, denim = (rgb(0.16, 0.2, 0.36), rgb(0.95, 0.92, 0.84), rgb(0.82, 0.22, 0.2),
                                                        rgb(0.12, 0.6, 0.62), rgb(0.96, 0.72, 0.16), rgb(0.5, 0.26, 0.52),
                                                        rgb(0.24, 0.56, 0.3), rgb(0.26, 0.38, 0.6))
    brown, black, grey, white, orange = rgb(0.36, 0.22, 0.12), rgb(0.1, 0.09, 0.09), rgb(0.55, 0.55, 0.57), rgb(0.97, 0.97, 0.95), rgb(0.95, 0.5, 0.15)
    spectators = {
        "spectator.child": [
            ("f-child-cap", "younger-child", look(t[1], orange, denim, white, brown, teal, "crop", "short", "shorts", "cap", "plain")),
            ("f-child-stripe", "older-child", look(t[4], teal, navy, red, black, gold, "long", "short", "trousers", "none", "stripe")),
            ("f-child-bun", "younger-child", look(t[2], gold, plum, white, black, red, "bun", "long", "skirt", "none", "panel")),
        ],
        "spectator.teen": [
            ("f-teen-band", "teen", look(t[3], plum, denim, white, black, gold, "short", "long", "trousers", "headband", "plain")),
            ("f-teen-curl", "teen", look(t[0], green, navy, red, rgb(0.62, 0.32, 0.14), white, "curly", "short", "shorts", "none", "stripe")),
            ("f-teen-specs", "teen", look(t[5], red, rgb(0.3, 0.3, 0.34), white, black, navy, "crop", "short", "trousers", "glasses", "panel")),
        ],
        "spectator.adult": [
            ("f-adult-cap", "compact-adult", look(t[2], navy, rgb(0.42, 0.36, 0.3), brown, black, red, "short", "short", "trousers", "cap", "plain")),
            ("f-adult-hat", "compact-adult", look(t[0], cream, green, brown, gold, rgb(0.86, 0.78, 0.5), "long", "short", "skirt", "sunhat", "plain")),
            ("f-adult-scarf", "compact-broad-adult", look(t[4], teal, navy, black, black, orange, "bald", "long", "trousers", "scarf", "stripe")),
            ("f-adult-panel", "compact-adult", look(t[3], gold, denim, white, brown, navy, "curly", "short", "shorts", "none", "panel")),
        ],
        "spectator.olderAdult": [
            ("f-older-specs", "compact-older-adult", look(t[1], rgb(0.62, 0.66, 0.72), navy, brown, grey, plum, "short", "long", "trousers", "glasses", "plain")),
            ("f-older-hat", "compact-upright-older", look(t[5], rgb(0.86, 0.4, 0.36), cream, white, white, navy, "crop", "short", "trousers", "sunhat", "stripe")),
            ("f-older-bald", "compact-older-adult", look(t[3], green, rgb(0.4, 0.34, 0.28), black, grey, gold, "bald", "long", "trousers", "scarf", "plain")),
        ],
    }
    # Revision 2 (chapter 17): home defense in bone with one broad marine band, marine sleeve ends and cap; visitors in
    # violet with paired light sides and a light bill; the official in unbroken slate over a dark lower half.
    bone, marine, violet, lilac, slate, dusk = (rgb(0.965, 0.937, 0.843), rgb(0.086, 0.243, 0.314), rgb(0.349, 0.294, 0.502),
                                                rgb(0.902, 0.878, 0.933), rgb(0.455, 0.506, 0.553), rgb(0.17, 0.19, 0.22))
    field = {
        "field.pitcher": ("f-pitcher", look(t[2], bone, bone, marine, black, marine, "short", "short", "trousers", "cap", "band")),
        "field.catcher": ("f-catcher", look(t[4], bone, bone, marine, black, marine, "crop", "short", "trousers", "cap", "band")),
        "field.infielder": ("f-infielder", look(t[1], bone, bone, marine, brown, marine, "short", "short", "trousers", "cap", "band")),
        "field.outfielder": ("f-outfielder", look(t[3], bone, bone, marine, black, marine, "curly", "short", "trousers", "cap", "band")),
        "field.batter": ("f-batter", look(t[0], violet, lilac, black, gold, lilac, "short", "short", "trousers", "cap", "sides")),
        "field.runner": ("f-runner", look(t[5], violet, lilac, black, black, lilac, "crop", "short", "trousers", "cap", "sides")),
        "field.official": ("f-official", look(t[2], slate, dusk, black, grey, dusk, "short", "long", "trousers", "cap", "plain")),
    }
    faces = {"id": "field-faces", "parameters": {"signals": SIGNALS, "pupil": 0.075, "ink": rgb(0.04, 0.04, 0.05), "open": rgb(0.45, 0.12, 0.12),
                                                 "tongue": rgb(0.92, 0.44, 0.52), "eyeSpacing": 0.34, "eyeHeight": 0.08, "mouthHeight": -0.45}}
    portrait = {"id": "field-portrait", "parameters": {"outline": 1, "light": 0.8}}
    # Revision 2 recipes name the Revision 2 contribution records (R2_CONTRIBUTIONS); untouched ones keep Revision 1's.
    c2, i2 = "CB-FIELD-R2-CONSTRUCTION", "CB-FIELD-R2-IDENTITY"
    people(p, "CB-FIELD", spectators, field, faces, portrait, field_provenance=i2, revised=R3_PEOPLE)
    v, s_, r, pr, sg, ef, dp, au = (c2, c2, "CB-FIELD-RIDE", "CB-FIELD-PROPS", "CB-FIELD-SIGNALS", "CB-FIELD-EFFECTS", "CB-FIELD-DISPLAY",
                                     "CB-FIELD-AUDIO")
    # Revision 2 (chapters 15 and 19): the venue, surfaces, wear and chairs are built by the FieldConstruction
    # library. Colours are keyed by the library's slot names; "size" carries the construction studies under the
    # library's parameter names (DD-F2, DD-G1 to DD-G3). Values adjusted from the packet's studies are recorded in
    # Records/R2/fit.csv and colors.csv.
    c = R2_SLOTS
    def slots(*names):
        return {n: c[n] for n in names}
    part(p, "venue.shell", "field-shell", "venue", "shell",
         slots("structure", "structureShade", "recess", "steel", "roof", "roofUnder", "wallGlass", "mullion", "lit", "rail",
               "distant", "distantFar", "ridge"), "CB-FIELD-R3-VENUE", pattern="constructed", size=R3_SHELL)
    # Revision 3 (chapter 24): the padded front face and the upper ring's value join the tiers, the garden's paving the
    # garden, with the library's defaults as their values (DD-R3-14).
    part(p, "venue.tier", "field-tiers", "venue", "tier", dict(slots("seatBand", "landing"), padding=R3_SLOTS["padding"],
         tierUpper=R3_SLOTS["tierUpper"]), "CB-FIELD-R3-PEOPLE", pattern="constructed")
    # count bounds the decorative neighbours; the instance budget counts every one of them.
    part(p, "venue.seat", "field-seat-row", "venue", "seat", slots("seat", "seatBand", "seatBracket"), v, count=480,
         pattern="constructed", size={"seat.pitch": 0.62})
    part(p, "venue.aisle", "field-aisle", "venue", "aisle", slots("rail"), v, pattern="constructed", size={"aisle.every": 8, "aisle.half": 0.8})
    part(p, "venue.accessibleBay", "field-bay", "venue", "accessibleBay", slots("landing"), v, pattern="constructed")
    part(p, "venue.garden", "field-garden", "venue", "garden", dict(slots("planter", "foliage", "foliageHigh", "stem"),
         gardenPaving=R3_SLOTS["gardenPaving"]), "CB-FIELD-R3-PEOPLE", pattern="constructed")
    part(p, "venue.board", "field-board", "venue", "board", dict(bezel=rgb(0.086, 0.149, 0.204), case=rgb(0.169, 0.227, 0.271),
                                                               caseShade=rgb(0.114, 0.161, 0.2), housing=rgb(0.08, 0.08, 0.08),
                                                               post=rgb(0.25, 0.25, 0.25)), i2, pattern="constructed",
         size={"board.band": 0.025, "board.lip": 0.035, "board.header": 0.14, "board.caseDepth": 0.10, "board.canopyReach": 0.035})
    part(p, "venue.identity", "field-identity", "venue", "identity", {"banner": rgb(0.16, 0.2, 0.36), "lettering": marine,
                                                                      "fascia": c["fascia"]}, i2, text="TEACUP PARK")
    part(p, "surface.turf", "field-turf", "surface", "turf", slots("pile", "pileTurned", "pileJoint"), s_, pattern="constructed",
         size={"turf.band": 4.6})
    part(p, "surface.dirt", "field-dirt", "surface", "dirt", slots("clay", "clayEdge"), s_, pattern="constructed")
    part(p, "surface.line", "field-lines", "surface", "line", slots("line"), s_, pattern="constructed")
    part(p, "surface.base", "field-bases", "surface", "base", slots("base"), s_, pattern="constructed")
    part(p, "surface.boundary", "field-boundary", "surface", "boundary", slots("boundary"), s_, pattern="constructed")
    # Revision 2 (chapter 16): the ride car is constructed too; paint, accent, glazing, trim, lamps and rims by slot.
    part(p, "ride.vehicle", "field-cart", "ride", "vehicle",
         dict(slots("paint", "splash", "glazing", "trim", "lamp", "lampRear", "seam", "recess"), body=c["paint"], cabin=c["glazing"]), c2,
         pattern="constructed", size=R2_CAR)
    part(p, "ride.wheel", "field-wheel", "ride", "wheel", dict(slots("tyre", "rim", "spoke", "hub"), tyre=c["tyre"]), c2, pattern="constructed",
         size={"wheel.segments": 36})
    part(p, "ride.outlet", "field-outlets", "ride", "outlet", dict(slots("rim"), pipe=c["rim"]), c2, count=2, pattern="constructed")
    # The dispenser dressed as a covered serving dish (chapter 18): enamel dome, coral rolled edge, dark lower panel.
    part(p, "ride.deliveryMount", "field-mount", "ride", "deliveryMount", dict(slots("paint", "trim", "rim"), turret=c["paint"], barrel=c["rim"],
                                                                           dishTop=c["paint"], dishEdge=c["splash"],
                                                                           dishPanel=rgb(0.165, 0.188, 0.212)), c2,
         pattern="constructed")
    part(p, "ride.bubble", "field-bubble", "ride", "bubble", {"rim": white, "held": gold, "used": grey, "locked": red}, r)
    p.bind("support.seat", p.recipe("field-chair", "support", {"part": "seat", "pattern": "constructed",
                                                                "colors": {"frame": R2_SLOTS["seatBracket"], "cushion": R2_SLOTS["seat"],
                                                                           "tyre": rgb(0.1, 0.1, 0.11), "seat": R2_SLOTS["seat"],
                                                                           "seatBand": R2_SLOTS["seatBand"], "seatBracket": R2_SLOTS["seatBracket"]}},
                                    c2))
    p.bind("support.wheelchair", p.recipe("field-wheelchair", "support", {"part": "wheelchair",
                                                                          "colors": {"frame": rgb(0.62, 0.64, 0.68), "cushion": rgb(0.14, 0.2, 0.3),
                                                                                     "tyre": rgb(0.1, 0.1, 0.11)}}, "CB-FIELD-PEOPLE"))
    # Revision 2 identity: the approved fictional names, a folded-tab home device and a paired-panel visitor device.
    p.bind("team.home", p.recipe("field-home", "team", {"side": "home", "colors": {"primary": bone, "secondary": marine, "trim": marine,
                                                                                    "home": marine, "homeAccent": bone, "lettering": marine},
                                                        "pattern": "folded tab", "name": "Paper Lanterns", "short": "LAN"}, i2))
    p.bind("team.visitor", p.recipe("field-visitor", "team", {"side": "visitor", "colors": {"primary": violet, "secondary": lilac,
                                                                                           "trim": lilac, "visitor": violet,
                                                                                           "visitorAccent": lilac},
                                                              "pattern": "paired panels", "name": "Tin Kettles", "short": "KET"}, i2))
    # Revision 2 props (chapter 18) are built by the library and coloured by slot name; the Revision 1 keys stay for
    # the shapes that still read them (the display ball's fill, the item fallback). DD-J1 to DD-J4.
    p3 = "CB-FIELD-R2-PROPS"
    food = dict(bun=rgb(0.839, 0.624, 0.333), bunCut=rgb(0.945, 0.851, 0.651), sausage=rgb(0.553, 0.227, 0.145),
                sausageTip=rgb(0.353, 0.133, 0.086), mustard=rgb(0.949, 0.757, 0.180), ketchup=rgb(0.612, 0.118, 0.082))
    tan, wood = rgb(0.843, 0.639, 0.498), rgb(0.886, 0.784, 0.592)
    part(p, "prop.hotDog", "field-hot-dog", "prop", "hotDog", dict(food, filling=food["sausage"], stripe=food["mustard"]), p3,
         pattern="constructed")
    part(p, "prop.bun", "field-bun", "prop", "bun", dict(bun=food["bun"], bunCut=food["bunCut"]), p3, pattern="constructed")
    part(p, "prop.mustard", "field-mustard", "prop", "mustard", dict(mustard=food["mustard"], bottle=food["mustard"], cap=red), p3,
         pattern="constructed")
    part(p, "prop.ball", "field-ball", "prop", "ball", dict(ball=bone, leather=bone, seam=rgb(0.627, 0.282, 0.180)), p3, pattern="constructed")
    part(p, "prop.phone", "field-phone", "prop", "phone", dict(phoneBack=rgb(0.137, 0.157, 0.173), phoneBumper=R2_SLOTS["trim"],
                                                              back=rgb(0.137, 0.157, 0.173), screen=rgb(0.3, 0.55, 0.85)), p3, pattern="constructed")
    part(p, "prop.collectible", "field-collectible", "prop", "collectible", dict(bone=bone, marine=marine, skin=tan, ink=rgb(0.063, 0.078, 0.094),
                                                                                 lit=rgb(1, 0.231, 0.188), body=bone, head=tan, cap=marine), p3,
         pattern="constructed")
    part(p, "prop.glove", "field-glove", "prop", "glove", dict(glove=rgb(0.541, 0.353, 0.173), glovePocket=rgb(0.227, 0.165, 0.118),
                                                              gloveWeb=rgb(0.753, 0.545, 0.310), leather=rgb(0.541, 0.353, 0.173)), p3,
         pattern="constructed")
    part(p, "prop.bat", "field-bat", "prop", "bat", dict(bat=wood, batGrip=rgb(0.122, 0.145, 0.165), wood=wood), p3, pattern="constructed")
    part(p, "signal.thought", "field-thought", "signal", "thought", {"fill": white, "ink": rgb(0.11, 0.18, 0.25)}, sg)
    for name, colors in [("hotDog", {"bun": rgb(0.91, 0.65, 0.3), "filling": rgb(0.69, 0.19, 0.1)}),
                         ("baseball", {"leather": white, "seam": rgb(0.8, 0.18, 0.15)}), ("music", {"ink": rgb(0.11, 0.18, 0.25)}),
                         ("star", {"gold": rgb(1, 0.73, 0.06)}), ("correct", {"mark": rgb(0.2, 0.7, 0.3)}),
                         ("incorrect", {"mark": rgb(0.86, 0.2, 0.18)}), ("beat", {"pulse": gold}), ("lock", {"ring": red}),
                         ("call", {"badge": rgb(0.95, 0.95, 0.9)})]:
        part(p, f"signal.{name}", f"field-signal-{name.lower()}", "signal", name, colors, sg)
    part(p, "effect.residue", "field-sauce", "effect", "residue", {"ketchup": rgb(0.78, 0.1, 0.08), "mustard": rgb(0.98, 0.78, 0.08)}, p3,
         pattern="streak and drops")
    part(p, "effect.wear", "field-wear", "effect", "wear", {"worn": rgb(0.45, 0.4, 0.22), "wearBrushed": R2_SLOTS["wearBrushed"],
                                                           "wearFlat": R2_SLOTS["wearFlat"], "backing": R2_SLOTS["backing"],
                                                           "fringe": R2_SLOTS["fringe"]}, c2, pattern="constructed", size={"wear.height": 0.012})
    part(p, "effect.spray", "field-spray", "effect", "spray", {"water": rgb(0.08, 0.55, 1)}, ef)
    part(p, "display.field", "field-board-picture", "display", "field", {"frame": rgb(0.08, 0.08, 0.08)}, dp)
    p.bind("display.portrait", "field-portrait")
    part(p, "display.overlay", "field-overlay", "display", "overlay", {"panel": rgb(0.1, 0.12, 0.16), "text": white}, dp)
    # Pitch is a MIDI note number (69 is A4); the crowd bed is unpitched noise.
    for cue, voice, pitch, length, level in [("beat", "pluck", 57, 0.08, 0.5), ("crowd", "noise", 0, 0.6, 0.3), ("request", "chime", 76, 0.25, 0.6),
                                             ("contact", "thump", 45, 0.12, 0.7), ("decision", "chord", 69, 0.5, 0.6),
                                             ("activity", "arpeggio", 64, 0.4, 0.5)]:
        p.bind(f"audio.{cue}", p.recipe(f"field-audio-{cue}", "audio", {"cue": cue, "voice": voice, "pitch": pitch, "length": length,
                                                                         "level": level}, au))
    for role, service in SERVICES.items():
        p.bind(role, {"service": service})
    return p


def shapes_package():
    p = Package("shapes", "Shapes", "stacked")
    t = SKIN_TONES
    cobalt, coral, lime, violet, amber, ink, snow, slate = (rgb(0.12, 0.32, 0.8), rgb(0.98, 0.44, 0.36), rgb(0.58, 0.82, 0.22),
                                                            rgb(0.46, 0.3, 0.86), rgb(0.98, 0.7, 0.1), rgb(0.08, 0.1, 0.22),
                                                            rgb(0.96, 0.96, 0.98), rgb(0.36, 0.4, 0.48))
    spectators = {
        "spectator.child": [
            ("s-child-square", "younger-child", look(t[3], amber, cobalt, snow, ink, coral, "crop", "short", "shorts", "cap", "bands")),
            ("s-child-block", "older-child", look(t[0], lime, violet, snow, rgb(0.6, 0.3, 0.1), cobalt, "short", "long", "trousers", "none", "bands")),
            ("s-child-tile", "younger-child", look(t[5], coral, slate, amber, ink, snow, "bun", "short", "skirt", "headband", "panel")),
        ],
        "spectator.teen": [
            ("s-teen-stack", "teen", look(t[1], violet, ink, snow, ink, lime, "short", "long", "trousers", "none", "bands")),
            ("s-teen-frame", "teen", look(t[4], cobalt, slate, coral, ink, amber, "crop", "short", "shorts", "glasses", "stripe")),
            ("s-teen-ridge", "teen", look(t[2], lime, cobalt, ink, rgb(0.7, 0.4, 0.15), violet, "curly", "short", "trousers", "headband", "bands")),
        ],
        "spectator.adult": [
            ("s-adult-brim", "adult", look(t[3], coral, ink, slate, ink, cobalt, "short", "short", "trousers", "cap", "bands")),
            ("s-adult-hat", "adult", look(t[1], snow, violet, ink, amber, lime, "long", "short", "skirt", "sunhat", "panel")),
            ("s-adult-scarf", "broad-adult", look(t[5], amber, slate, ink, ink, coral, "bald", "long", "trousers", "scarf", "bands")),
            ("s-adult-grid", "adult", look(t[0], cobalt, amber, snow, rgb(0.55, 0.28, 0.1), snow, "curly", "short", "shorts", "none", "stripe")),
        ],
        "spectator.olderAdult": [
            ("s-older-frame", "older-adult", look(t[2], slate, ink, snow, rgb(0.8, 0.8, 0.8), amber, "short", "long", "trousers", "glasses", "bands")),
            ("s-older-hat", "upright-older", look(t[4], violet, snow, ink, snow, lime, "crop", "short", "trousers", "sunhat", "panel")),
            ("s-older-bare", "older-adult", look(t[0], lime, slate, ink, rgb(0.7, 0.7, 0.7), cobalt, "bald", "long", "trousers", "none", "bands")),
        ],
    }
    home, visitor, official = coral, cobalt, ink
    field = {
        "field.pitcher": ("s-pitcher", look(t[1], home, snow, ink, ink, snow, "short", "short", "trousers", "cap", "bands")),
        "field.catcher": ("s-catcher", look(t[3], home, snow, ink, ink, snow, "crop", "short", "trousers", "cap", "bands")),
        "field.infielder": ("s-infielder", look(t[5], home, snow, ink, ink, snow, "short", "short", "trousers", "cap", "bands")),
        "field.outfielder": ("s-outfielder", look(t[0], home, snow, ink, amber, snow, "curly", "short", "trousers", "cap", "bands")),
        "field.batter": ("s-batter", look(t[2], visitor, slate, snow, ink, amber, "short", "short", "trousers", "cap", "panel")),
        "field.runner": ("s-runner", look(t[4], visitor, slate, snow, ink, amber, "crop", "short", "trousers", "cap", "panel")),
        "field.official": ("s-official", look(t[3], official, slate, ink, slate, snow, "short", "long", "trousers", "cap", "plain")),
    }
    faces = {"id": "shapes-faces", "parameters": {"signals": SIGNALS, "pupil": 0.08, "ink": rgb(0.08, 0.1, 0.22), "open": rgb(0.3, 0.08, 0.14),
                                                  "tongue": rgb(0.96, 0.46, 0.6), "eyeSpacing": 0.36, "eyeHeight": 0.1, "mouthHeight": -0.44}}
    portrait = {"id": "shapes-portrait", "parameters": {"outline": 2, "light": 0.9}}
    people(p, "CB-SHAPES", spectators, field, faces, portrait)
    v, s, r, pr, sg, ef, dp, au = ("CB-SHAPES-VENUE", "CB-SHAPES-SURFACE", "CB-SHAPES-RIDE", "CB-SHAPES-PROPS", "CB-SHAPES-SIGNALS",
                                    "CB-SHAPES-EFFECTS", "CB-SHAPES-DISPLAY", "CB-SHAPES-AUDIO")
    part(p, "venue.shell", "shapes-shell", "venue", "shell", {"wall": slate, "trim": snow}, v)
    part(p, "venue.tier", "shapes-rings", "venue", "tier", {"front": cobalt, "middle": violet, "back": ink}, v)
    part(p, "venue.seat", "shapes-seat-row", "venue", "seat", {"frame": ink, "cushion": amber}, v, count=480)
    part(p, "venue.aisle", "shapes-aisle", "venue", "aisle", {"step": snow, "edge": coral}, v)
    part(p, "venue.accessibleBay", "shapes-bay", "venue", "accessibleBay", {"deck": slate, "rail": amber}, v)
    part(p, "venue.garden", "shapes-garden", "venue", "garden", {"seat": lime, "lawn": rgb(0.3, 0.6, 0.35)}, v)
    part(p, "venue.board", "shapes-board", "venue", "board", {"housing": ink, "post": slate}, v)
    part(p, "venue.identity", "shapes-identity", "venue", "identity", {"banner": violet, "lettering": snow}, v, text="SHAPE YARD")
    part(p, "surface.turf", "shapes-turf", "surface", "turf", {"grass": rgb(0.26, 0.58, 0.3), "infield": rgb(0.3, 0.64, 0.34)}, s,
         pattern="tiles")
    part(p, "surface.dirt", "shapes-dirt", "surface", "dirt", {"dirt": rgb(0.72, 0.5, 0.32)}, s)
    part(p, "surface.line", "shapes-lines", "surface", "line", {"line": snow}, s)
    part(p, "surface.base", "shapes-bases", "surface", "base", {"base": snow, "plate": snow}, s)
    part(p, "surface.boundary", "shapes-boundary", "surface", "boundary", {"wall": ink}, s)
    part(p, "ride.vehicle", "shapes-cart", "ride", "vehicle", {"body": amber, "cabin": cobalt}, r)
    part(p, "ride.wheel", "shapes-wheel", "ride", "wheel", {"tyre": ink, "hub": snow}, r)
    part(p, "ride.outlet", "shapes-outlets", "ride", "outlet", {"pipe": slate}, r, count=2)
    part(p, "ride.deliveryMount", "shapes-mount", "ride", "deliveryMount", {"turret": ink, "barrel": coral}, r)
    part(p, "ride.bubble", "shapes-bubble", "ride", "bubble", {"rim": snow, "held": amber, "used": slate, "locked": coral}, r)
    p.bind("support.seat", p.recipe("shapes-chair", "support", {"part": "seat", "colors": {"frame": ink, "cushion": amber, "tyre": ink}},
                                    "CB-SHAPES-PEOPLE"))
    p.bind("support.wheelchair", p.recipe("shapes-wheelchair", "support", {"part": "wheelchair",
                                                                           "colors": {"frame": snow, "cushion": cobalt, "tyre": ink}},
                                          "CB-SHAPES-PEOPLE"))
    p.bind("team.home", p.recipe("shapes-home", "team", {"side": "home", "colors": {"primary": coral, "secondary": snow, "trim": ink},
                                                         "pattern": "chevrons", "name": "Squares", "short": "SQ"}, "CB-SHAPES-TEAMS"))
    p.bind("team.visitor", p.recipe("shapes-visitor", "team", {"side": "visitor", "colors": {"primary": cobalt, "secondary": amber,
                                                                                            "trim": snow},
                                                               "pattern": "dots", "name": "Circles", "short": "CI"}, "CB-SHAPES-TEAMS"))
    part(p, "prop.hotDog", "shapes-hot-dog", "prop", "hotDog", {"bun": rgb(0.98, 0.72, 0.3), "filling": rgb(0.8, 0.2, 0.14),
                                                                "stripe": amber}, pr)
    part(p, "prop.bun", "shapes-bun", "prop", "bun", {"bun": rgb(0.98, 0.72, 0.3)}, pr)
    part(p, "prop.mustard", "shapes-mustard", "prop", "mustard", {"bottle": amber, "cap": coral}, pr)
    part(p, "prop.ball", "shapes-ball", "prop", "ball", {"leather": snow, "seam": coral}, pr)
    part(p, "prop.phone", "shapes-phone", "prop", "phone", {"back": ink, "screen": rgb(0.45, 0.7, 0.95)}, pr)
    part(p, "prop.collectible", "shapes-collectible", "prop", "collectible", {"body": violet, "head": snow, "cap": amber, "lit": coral}, pr)
    part(p, "prop.glove", "shapes-glove", "prop", "glove", {"leather": rgb(0.6, 0.36, 0.2)}, pr)
    part(p, "prop.bat", "shapes-bat", "prop", "bat", {"wood": rgb(0.86, 0.7, 0.45)}, pr)
    part(p, "signal.thought", "shapes-thought", "signal", "thought", {"fill": snow, "ink": ink}, sg)
    for name, colors in [("hotDog", {"bun": rgb(0.95, 0.68, 0.25), "filling": rgb(0.72, 0.18, 0.12)}),
                         ("baseball", {"leather": snow, "seam": rgb(0.82, 0.16, 0.14)}), ("music", {"ink": ink}),
                         ("star", {"gold": rgb(1, 0.78, 0.1)}), ("correct", {"mark": lime}), ("incorrect", {"mark": coral}),
                         ("beat", {"pulse": amber}), ("lock", {"ring": coral}), ("call", {"badge": snow})]:
        part(p, f"signal.{name}", f"shapes-signal-{name.lower()}", "signal", name, colors, sg)
    part(p, "effect.residue", "shapes-patches", "effect", "residue", {"ketchup": rgb(0.86, 0.12, 0.1), "mustard": rgb(1, 0.82, 0.1)}, ef,
         pattern="checker")
    part(p, "effect.wear", "shapes-wear", "effect", "wear", {"worn": rgb(0.5, 0.45, 0.25)}, ef)
    part(p, "effect.spray", "shapes-spray", "effect", "spray", {"water": rgb(0.2, 0.6, 1)}, ef)
    part(p, "display.field", "shapes-board-picture", "display", "field", {"frame": ink}, dp)
    p.bind("display.portrait", "shapes-portrait")
    part(p, "display.overlay", "shapes-overlay", "display", "overlay", {"panel": ink, "text": snow}, dp)
    for cue, voice, pitch, length, level in [("beat", "square", 55, 0.06, 0.45), ("crowd", "noise", 0, 0.5, 0.25), ("request", "square", 79, 0.2, 0.5),
                                             ("contact", "triangle", 43, 0.1, 0.7), ("decision", "square", 67, 0.45, 0.55),
                                             ("activity", "triangle", 62, 0.35, 0.45)]:
        p.bind(f"audio.{cue}", p.recipe(f"shapes-audio-{cue}", "audio", {"cue": cue, "voice": voice, "pitch": pitch, "length": length,
                                                                          "level": level}, au))
    for role, service in SERVICES.items():
        p.bind(role, {"service": service})
    return p


def dump(obj):
    return (json.dumps(obj, indent=2, sort_keys=True, ensure_ascii=False) + "\n").encode("utf-8")


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)


def emit(pkg):
    assert sorted(pkg.roles) == sorted(ROLES), set(ROLES) ^ set(pkg.roles)
    root = os.path.join(SKINS, pkg.id)
    if os.path.isdir(root):
        for dirpath, _, names in os.walk(root, topdown=False):
            for n in names:
                os.remove(os.path.join(dirpath, n))
            os.rmdir(dirpath)
    entries = []
    exports = []
    for rid in sorted(pkg.files):
        data = dump(pkg.files[rid])
        rel = f"recipes/{rid}.json"
        write(os.path.join(root, rel), data)
        provenance, uses, fallback = pkg.meta[rid]
        entry = {"id": rid, "kind": "recipe", "path": rel, "sha256": hashlib.sha256(data).hexdigest(), "provenance": provenance, "uses": uses}
        if fallback:
            entry["fallback"] = fallback
        entries.append(entry)
        exports.append((provenance, rid, len(data), entry["sha256"], uses))
    catalog_id = f"{pkg.id}-resources"
    catalog = dump({"schema": 1, "id": catalog_id, "resources": entries})
    manifest = dump({"schema": 1, "id": pkg.id, "revision": pkg.revision, "name": pkg.name, "catalog": catalog_id,
                     "roles": {role: pkg.roles[role] for role in ROLES}})
    write(os.path.join(root, f"{catalog_id}.json"), catalog)
    write(os.path.join(root, "manifest.json"), manifest)
    digest = hashlib.sha256(manifest + b"\0" + catalog).hexdigest()
    size = len(manifest) + len(catalog) + sum(e[2] for e in exports)
    exports.append((f"CB-{pkg.id.upper()}-PACKAGE", "manifest.json", len(manifest), hashlib.sha256(manifest).hexdigest(), [catalog_id]))
    exports.append((f"CB-{pkg.id.upper()}-PACKAGE", f"{catalog_id}.json", len(catalog), hashlib.sha256(catalog).hexdigest(),
                    [e["id"] for e in entries]))
    return digest, size, exports


CONTRIBUTIONS = {
    "PEOPLE": ("spectator.*, field.*, support.*, display.portrait", "Construction studies, variants, face sheets, supports and close-up treatment"),
    "VENUE": ("venue.*", "Seating, aisle, bay, garden, board housing and identity recipes"),
    "SURFACE": ("surface.*", "Turf, dirt, line, base and boundary recipes"),
    "RIDE": ("ride.*", "Cart, wheel, outlet, delivery mount and bubble recipes"),
    "TEAMS": ("team.*", "Two fictional sides with authored names, colours and patterns"),
    "PROPS": ("prop.*", "Food, ball, phone, collectible, glove and bat recipes"),
    "SIGNALS": ("signal.*", "Thought cloud palette and symbol, result and status signals"),
    "EFFECTS": ("effect.residue, effect.wear, effect.spray", "Residue, wear and spray palettes"),
    "DISPLAY": ("display.field, display.overlay", "Board picture and overlay palettes"),
    "AUDIO": ("audio.*", "Synthesized cue descriptions: voice, MIDI pitch, length and level"),
    "PACKAGE": ("all 68 roles", "Manifest and catalog binding every role to a recipe, variant list or app-owned service"),
}


# Revision 3 of the Field package (the handoff's chapters 21 to 33).
R3_SLOTS = {"padding": rgb(0.173, 0.345, 0.376), "tierUpper": rgb(0.635, 0.612, 0.525), "gardenPaving": rgb(0.784, 0.702, 0.557)}
R3_PEOPLE = {study: "CB-FIELD-R3-PEOPLE" for study in ("compact-adult", "compact-broad-adult", "compact-older-adult", "compact-upright-older")}
R3_CONTRIBUTIONS = [
    ("CB-FIELD-R3-FIGURES", "2026-12-18",
     "spectator.*, field.* (Field people), prop.collectible (motion and face), prop.hotDog (arrival and settling)",
     "Independent: the Field figure construction moved into the portable C library, and original motion studies",
     "Handoff Revision 3 chapters 21, 22, 26 and 27 (HO-1c); the accepted Revision 2 Swift construction it ports (develop d874857); no "
     "external artwork, likeness or third-party asset",
     "Sources/FieldConstruction/fc_figure.c and StadiumKit FieldFigures at the commit that adds them",
     "Revision 3 milestone 1: Field people built by the library (unchanged shapes), registered mouths, the activity table, the miniature's "
     "tilt about its collar and the holder's signal, slot angles, settling and the first lasting marks",
     "DD-R3-1 to DD-R3-7; RevisionThreeDeliveryTests; Records/Field/reviews/r3-delivery"),
    ("CB-FIELD-R3-PEOPLE", "2026-12-19",
     "spectator.adult, spectator.olderAdult (proportions); spectator.*, field.* (face, garments, hands and shoes); venue.* (terraces)",
     "Independent: original construction studies and refits of the Field people and terraces",
     "Handoff Revision 3 chapters 21, 23 and 24 (HO-1c); the accepted Field r2 cast and seat plan (develop 36da1a6); no external artwork, "
     "likeness or third-party asset",
     "Records/Skins/make_skins.py, Sources/FieldConstruction (fc_figure.c, fc_venue.c, fc_seating.c, fc_core.c) and StadiumKit at the "
     "commit that adds them",
     "Revision 3 milestone 2: the compact adult at four heads for adults and older adults (children, teens and athletes unchanged), seated "
     "grips that keep the elbow bent, the face, neck, hair masses, bands, garments, hands and shoes refitted around the moving body with a "
     "distant version, and the terraces' ring values, garden paving and planters and padded front",
     "DD-R3-9 to DD-R3-20; RevisionThreePeopleTests; Records/Field/reviews/r3-people"),
    ("CB-FIELD-R3-FIELD", "2026-12-19",
     "field.* (performance: the pitcher's toss and follow-through, the catch, the official's lean, the catcher's target); venue.* (the "
     "mound's plateau); ride.vehicle, ride.deliveryMount (articulation and the service fitting)",
     "Independent: original performance and articulation studies for the Field athletes and the ride car",
     "Handoff Revision 3 chapters 25 and 28 (HO-1c); the accepted Field r3 cast, venue and car (develop 36da1a6 with stadium/r3-2-people); no "
     "external artwork, likeness or third-party asset",
     "Sources/FieldConstruction (fc_figure.c, fc_venue.c, fc_car.c) and StadiumKit (FieldCast, CartPose, StadiumScene) at the commit that "
     "adds them",
     "Revision 3 milestone 3: the field bound to the core's play (toss, set and follow-through, the selected glove at the catch point, the "
     "ball riding in it, the official's side lean and the catcher's target, a glove that turns its pocket away from its wearer, the ball and "
     "steps on the drawn ground, the mound's plateau at the rubber); the cart's shell on the plane through its lifted hubs, the driver in "
     "the cabin, the dish and Whaley at the logical place, and an original three-stage telescoping service strut on a turntable",
     "DD-R3-21 to DD-R3-29; RevisionThreeFieldTests; Records/Field/reviews/r3-field"),
    ("CB-FIELD-R3-VENUE", "2026-12-19",
     "venue.shell (roof, bearing seats, glazing, entrances, canopies and the distant layer); venue.tier, venue.garden, surface.* (seams "
     "lifted clear of one another)",
     "Independent: original construction studies for the Field roof, glazing and outfield opening",
     "Handoff Revision 3 chapter 29 (HO-1c); the accepted Field r3 venue (develop 36da1a6 with stadium/r3-3-field); no external artwork, "
     "likeness or third-party asset",
     "Records/Skins/make_skins.py and Sources/FieldConstruction (fc_venue.c) at the commit that adds them",
     "Revision 3 milestone 4: the folded roof's deep chords, seats at every bearing, purlin lines parallel to the ridge, the deck in broad "
     "runs with its thickness and underside shown at every edge and an end overhang over the exposed truss, the glazing bay's jambs, "
     "mullions and panes, entrances open through to the lit concourse and closed at their sides, closed canopy slabs, and the long "
     "view's three rows of low roofs, two stair towers and pale ridge",
     "DD-R3-30 to DD-R3-36; RevisionThreeVenueTests; Records/Field/reviews/r3-venue"),
]

# Revision 2 of the Field package (the handoff's chapters 14 to 20): rows written beside the Revision 1 families.
R2_CONTRIBUTIONS = [
    ("CB-FIELD-R2-CONSTRUCTION", "2026-12-12", "venue.shell/tier/seat/aisle/accessibleBay/garden, surface.*, ride.vehicle/wheel/outlet/deliveryMount, "
     "support.seat, effect.wear", "Independent: portable C construction library (Sources/FieldConstruction) and data recipes",
     "Handoff Revision 2 chapters 14-16 and 19 (HO-1b); the accepted Revision 1 build and its survey (Records/Field/survey.json); "
     "no external artwork, likeness or third-party asset", "Sources/FieldConstruction and Records/Skins/make_skins.py at the commit that adds them",
     "Revision 2 of the Field package: venue, chairs, wear and ride car built from study parameters; review images rendered from the same sources",
     "DD-F1 to DD-H5; FieldConstructionTests; Records/Field/reviews"),
    ("CB-FIELD-R2-PROPS", "2026-12-12", "prop.*, effect.residue (streak and drops); the dispenser dressing within ride.deliveryMount",
     "Independent: hand props and the collectible built as primitive parts by the construction library",
     "Handoff Revision 2 chapters 18 and 19 (HO-1b); the accepted Revision 1 props, grips and timings; no external artwork, likeness or "
     "third-party asset", "Sources/FieldConstruction (fc_props.c, the dish in fc_car.c), StadiumKit FieldGeometry, FieldCast, CollectibleArt "
     "and MarkStyle, and Records/Skins/make_skins.py at the commit that adds them",
     "Revision 2 of the Field package: hot dog, bun, mustard, ball, glove, bat, collectible, phone shell and the serving-dish dispenser, "
     "with the residue drawn as one streak and a pair of drops",
     "DD-J1 to DD-J4; FieldConstructionTests; SceneTests; Records/Field/reviews/props"),
    ("CB-FIELD-R2-IDENTITY", "2026-12-12", "team.*, field.* (athletes), venue.board, venue.identity",
     "Independent: marks, lettering, housing and garment constructions drawn in code",
     "Handoff Revision 2 chapter 17 (HO-1b); the fictional names Paper Lanterns and Tin Kettles approved in Revision 1; no external artwork, "
     "lettering, likeness or third-party asset",
     "Sources/FieldConstruction (fc_marks.c, fc_seating.c), StadiumKit FieldCast, FigureModel and HomeBadge, and Records/Skins/make_skins.py "
     "at the commit that adds them",
     "Revision 2 of the Field package: board housing, home and visitor marks, original lettering, clubhouse, entrance and seat-end plates, "
     "uniforms with stable back numbers and cap devices, and the broadcast badge device. Marks provisional until project review",
     "DD-I1 to DD-I5; FieldConstructionTests; ViewTests; Records/Field/reviews/identity"),
]


def records(packages):
    """Contribution rows per recipe family and the Field and Shapes bindings in the role register."""
    out = io.StringIO()
    w = csv.writer(out, lineterminator="\n")
    w.writerow(["contribution_id", "author", "date", "role", "origin_type", "baseline_path_or_input_ids", "working_revision", "modifications",
                "scope", "restrictions", "notices", "evidence_id", "decision"])
    for pkg in packages:
        for family, (roles, what) in CONTRIBUTIONS.items():
            w.writerow([f"CB-{pkg.id.upper()}-{family}", AUTHOR, DATE, roles, "Independent: data recipe for a built-in StadiumKit generator",
                        "Handoff Revision 1 chapters 03-06 and 10 (HO-1); no external artwork, likeness or third-party asset",
                        "Records/Skins/make_skins.py at the commit that adds it", f"New for the {pkg.name} package: {what}",
                        "Stadium app bundle (iOS, iPadOS, Mac Catalyst)", "None known", "None required",
                        "DD-B1; SkinTests; exports.csv", "Draft"])
        if pkg.id == "field" and pkg.revision >= 2:
            for cid, date, roles, origin, inputs, working, what, evidence in R2_CONTRIBUTIONS + (R3_CONTRIBUTIONS if pkg.revision >= 3 else []):
                w.writerow([cid, AUTHOR, date, roles, origin, inputs, working, what, "Stadium app bundle (iOS, iPadOS, Mac Catalyst)",
                            "None known", "None required", evidence, "Draft"])
    write(os.path.join(RECORDS, "contributions.csv"), out.getvalue().encode("utf-8"))
    path = os.path.join(RECORDS, "roles.csv")
    with open(path, newline="", encoding="utf-8") as f:
        rows = list(csv.reader(f))
    header = rows[0]
    evidence = {"spectator": "PersonTests (B01, B02, B05); SkinTests", "support": "PersonTests (B01 wheelchair contacts)",
                "field": "SkinTests (poses, anchors, expressions); C scene", "prop": "PersonTests (B03, B04); SkinTests",
                "signal": "SessionTests (cloud and symbols); PersonTests (B02)", "effect": "PersonTests (B03-B06)",
                "display": "SessionTests and PhoneTests close-ups",
                "venue": "SkinTests; SceneTests (C03 seating, C04 wear)",
                "team": "SkinTests; SceneTests (C05 sides); ViewTests (home badge)",
                "audio": "SkinTests; ViewTests (D07 palette: Field baseline, Shapes voices)"}
    by_role = {"venue.board": "SkinTests; ViewTests (D01 board and housing corners)"}

    def binding(pkg, role):
        b = pkg.roles[role]
        if isinstance(b, dict):
            return f"service {b['service']}"
        if isinstance(b, list):
            return "variants " + " ".join(v["variant"] for v in b)
        return f"recipe {b} ({pkg.files[b]['generator']})"
    field, shapes = packages
    for r in rows[1:]:
        role = r[0]
        r[2] = binding(field, role)
        r[3] = binding(shapes, role)
        r[4] = by_role.get(role) or evidence.get(role.split(".")[0], "SkinTests (resolution and validation)")
        r[6] = "Pending review"
    out = io.StringIO()
    w = csv.writer(out, lineterminator="\n")
    w.writerow(header)
    for r in rows[1:]:
        w.writerow(r)
    write(path, out.getvalue().encode("utf-8"))


def fit_report():
    lines = []
    for name, b in STUDIES.items():
        heads = standing_heads(b)
        (lo, hi), (slo, shi) = RANGES[name]
        assert lo - 0.005 <= heads <= hi, (name, heads)
        assert slo <= b["shoulders"] <= shi, (name, b["shoulders"])
        if name == "athlete":
            lines.append(f"{name}: {heads:.2f} heads, shoulders {b['shoulders']:.2f} head widths (standing)")
            continue
        seat, planted, clearance = seated_fit(b)
        state = "soles planted" if planted else f"soles {clearance:.2f} m above the floor"
        lines.append(f"{name}: {heads:.2f} heads, shoulders {b['shoulders']:.2f}, seat {seat:.2f} m, {state}")
    return lines


def main():
    pins = {}
    rows = []
    packages = (field_package(), shapes_package())
    records(packages)
    for pkg in packages:
        digest, size, exports = emit(pkg)
        pins[pkg.id] = digest
        for contribution, rid, length, sha, parents in exports:
            rows.append([contribution, rid, pkg.id, str(pkg.revision), TOOL, ";".join(parents), str(length), sha, "Pending", "Draft", DATE])
        print(f"{pkg.id}: {len(pkg.files)} recipes, {size} bytes, digest {digest}")
    swift = ("// Generated by Records/Skins/make_skins.py. A bundled id and revision may only ever carry these contents:\n"
             "// SHA-256 over manifest.json, a zero byte and the catalog file.\n\n"
             "enum SkinPins {\n"
             f"    static let field = \"{pins['field']}\"\n"
             f"    static let shapes = \"{pins['shapes']}\"\n"
             "}\n")
    write(PINS, swift.encode("utf-8"))
    out = io.StringIO()
    w = csv.writer(out, lineterminator="\n")
    w.writerow(["contribution_id", "resource_id", "package_id", "revision", "tool_and_settings", "embedded_or_parent_ids", "size_bytes",
                "sha256", "reviewer", "decision", "date"])
    for r in rows:
        w.writerow(r)
    write(os.path.join(RECORDS, "exports.csv"), out.getvalue().encode("utf-8"))
    for line in fit_report():
        print(line)


if __name__ == "__main__":
    sys.exit(main())
