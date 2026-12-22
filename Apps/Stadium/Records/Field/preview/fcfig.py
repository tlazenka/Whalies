"""ctypes binding to the FieldConstruction figure, delivery and venue functions (Revision 3).

The review tools build the library as a shared object and call the same C the app calls for Field people, their
resting slots, grip, marks and the delivery states and paths. Run Python with -I; FC_BUILD names the build folder.
"""

import ctypes as C
import json
import os
import subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
STADIUM = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
LIBRARY = os.path.join(STADIUM, "Sources", "FieldConstruction")
RECIPES = os.path.join(STADIUM, "Sources", "StadiumKit", "Resources", "Skins", "field", "recipes")
BUILD = os.environ.get("FC_BUILD", "/tmp/fc-review")

F3 = C.c_float * 3
F23 = (C.c_float * 3) * 2

POSES = ["seated", "request", "receiving", "struck", "phone", "stance", "track", "react"]
SIGNALS = ["pensive", "happy", "alarmed", "whistling", "tongueOut", "exasperated"]
HAIR = ["crop", "short", "long", "bun", "curly", "bald"]
SLEEVES = ["short", "long"]
LEGWEAR = ["trousers", "shorts", "skirt"]
ACCESSORY = ["none", "cap", "glasses", "sunhat", "headband", "scarf"]
PATTERN = ["plain", "bands", "stripe", "panel", "band", "sides"]
PAINTS = ["skin", "shirt", "lower", "shoes", "hair", "accent", "ink", "open", "tongue", "sole"]
BUILD_KEYS = ["head", "width", "depth", "neck", "torso", "thigh", "shin", "foot", "upperArm", "forearm", "shoulders", "hips", "chest",
              "limb", "lean"]
REGIONS = ["leftCheek", "rightCheek", "chestLeft", "chestRight", "belly", "leftShoulder", "rightShoulder", "leftSleeve", "rightSleeve",
           "lapLeft", "lapRight"]
PIECES = ["waiting", "travelling", "attached", "held", "falling", "cleared"]


class Build(C.Structure):
    _fields_ = [(k, C.c_float) for k in BUILD_KEYS]


class Look(C.Structure):
    _fields_ = [("hair", C.c_int), ("sleeves", C.c_int), ("legwear", C.c_int), ("accessory", C.c_int), ("pattern", C.c_int)]


class Face(C.Structure):
    _fields_ = [("pupil", C.c_float), ("eyeSpacing", C.c_float), ("eyeHeight", C.c_float), ("mouthHeight", C.c_float)]


class Skeleton(C.Structure):
    _fields_ = [("hip", F3), ("neck", F3), ("head", F3), ("nod", C.c_float), ("shoulders", F23), ("elbows", F23), ("hands", F23),
                ("hips", F23), ("knees", F23), ("ankles", F23), ("toes", F23), ("seatHeight", C.c_float), ("planted", C.c_int)]


class Targets(C.Structure):
    _fields_ = [("set", C.c_int * 2), ("at", F23)]


class Part(C.Structure):
    _fields_ = [("name", C.c_char * 16), ("shape", C.c_int), ("slot", C.c_int), ("centre", F3), ("ax", F3), ("ay", F3), ("az", F3),
                ("radii", F3)]


class Strip(C.Structure):
    _fields_ = [("name", C.c_char * 8), ("paint", C.c_int), ("upperCount", C.c_int), ("lowerCount", C.c_int),
                ("upper", (C.c_float * 3) * 8), ("lower", (C.c_float * 3) * 8)]


class Anchors(C.Structure):
    _fields_ = [(k, F3) for k in ["seat", "head", "crown", "gaze", "face", "torso", "leftGrip", "rightGrip", "thought", "leftFoot",
                                  "rightFoot"]]


class Placement(C.Structure):
    _fields_ = [("centre", F3), ("ax", F3), ("ay", F3), ("az", F3)]


class PieceState(C.Structure):
    _fields_ = [("kind", C.c_int), ("slot", C.c_int), ("progress", C.c_float)]


_lib = None


def lib():
    """Build (if needed) and load libfc.so from the library sources."""
    global _lib
    if _lib:
        return _lib
    os.makedirs(BUILD, exist_ok=True)
    so = os.path.join(BUILD, "libfc.so")
    sources = sorted(os.path.join(LIBRARY, f) for f in os.listdir(LIBRARY) if f.endswith(".c"))
    newest = max(os.path.getmtime(p) for p in sources + [os.path.join(LIBRARY, "include", "FieldConstruction.h")])
    if not os.path.exists(so) or os.path.getmtime(so) < newest:
        subprocess.run(["gcc", "-std=c11", "-O2", "-fPIC", "-shared", "-Wall", "-Wextra", "-I" + os.path.join(LIBRARY, "include"),
                        *sources, "-lm", "-o", so], check=True)
    L = C.CDLL(so)
    L.fc_figure_seat_height.restype = C.c_float
    L.fc_figure_seat_height.argtypes = [C.POINTER(Build), C.c_float]
    L.fc_figure_seated.argtypes = [C.POINTER(Build), C.c_int, C.c_float, C.POINTER(C.c_float), C.POINTER(Targets), C.POINTER(Skeleton)]
    L.fc_figure_standing.argtypes = [C.POINTER(Build), C.c_int, C.c_float, C.POINTER(Targets), C.POINTER(Skeleton)]
    L.fc_figure_standing_leaning.argtypes = [C.POINTER(Build), C.c_int, C.c_float, C.c_float, C.POINTER(Targets), C.POINTER(Skeleton)]
    L.fc_field_ground.restype = C.c_float
    L.fc_field_ground.argtypes = [C.c_float, C.c_float, C.c_float, C.c_float]
    L.fc_figure_support_feet.argtypes = [C.POINTER(Build), C.c_float, C.POINTER(Skeleton)]
    L.fc_figure_parts.restype = C.c_int
    L.fc_figure_parts.argtypes = [C.POINTER(Build), C.POINTER(Look), C.POINTER(Face), C.POINTER(Skeleton), C.c_float, C.c_float,
                                  C.POINTER(Part), C.c_int]
    L.fc_figure_mouth.restype = C.c_int
    L.fc_figure_mouth.argtypes = [C.POINTER(Build), C.POINTER(Face), C.POINTER(Skeleton), C.c_int, C.POINTER(Strip), C.c_int]
    L.fc_figure_mouth_shift.restype = C.c_float
    L.fc_figure_mouth_shift.argtypes = [C.c_int]
    L.fc_figure_face_point.argtypes = [C.POINTER(Build), C.POINTER(Skeleton), C.c_float, C.c_float, C.c_float, F3]
    L.fc_figure_anchor_points.argtypes = [C.POINTER(Part), C.c_int, C.POINTER(Build), C.POINTER(Skeleton), C.POINTER(Anchors)]
    L.fc_figure_slot.argtypes = [C.c_int, C.POINTER(Build), C.POINTER(Skeleton), C.POINTER(Placement)]
    L.fc_figure_grip.argtypes = [C.POINTER(Part), C.c_int, C.POINTER(Skeleton), C.POINTER(Placement)]
    L.fc_figure_mark.restype = C.c_int
    L.fc_figure_mark.argtypes = [C.c_int, C.c_float, C.c_float, C.c_float, C.POINTER(Part), C.c_int, C.POINTER(Build),
                                 C.POINTER(Skeleton), C.POINTER(Placement)]
    L.fc_delivery_pieces.restype = C.c_int
    L.fc_delivery_pieces.argtypes = [C.c_int, C.c_int, C.c_int, C.c_int, C.c_int, C.POINTER(PieceState), C.c_int]
    L.fc_delivery_travel.argtypes = [F3, F3, C.c_int, C.c_int, C.c_float, C.POINTER(Placement)]
    L.fc_delivery_settle.argtypes = [C.POINTER(Placement), C.POINTER(Placement), C.c_float, C.POINTER(Placement)]
    L.fc_delivery_rest.argtypes = [F3, C.POINTER(Placement), C.c_int, C.c_int, C.POINTER(Placement)]
    L.fc_figure_slot_turn.restype = C.c_float
    L.fc_figure_slot_turn.argtypes = [C.c_int]
    L.fc_params_create.restype = C.c_void_p
    L.fc_params_set.argtypes = [C.c_void_p, C.c_char_p, C.c_double]
    L.fc_prop_parts.restype = C.c_int
    L.fc_prop_parts.argtypes = [C.c_int, C.c_void_p, C.POINTER(Part), C.c_int]
    L.fc_slot_default_color.argtypes = [C.c_int, F3]
    L.fc_figure_sole_colour.argtypes = [F3, F3]
    L.fc_figure_phone_hold.argtypes = [C.POINTER(Part), C.c_int, C.POINTER(Placement)]
    L.fc_figure_fine_part.restype = C.c_int
    L.fc_figure_fine_part.argtypes = [C.c_char_p]
    L.fc_mesh_create.restype = C.c_void_p
    L.fc_mesh_destroy.argtypes = [C.c_void_p]
    L.fc_build_venue.argtypes = [C.c_void_p, C.c_void_p]
    L.fc_mesh_vertex_count.restype = C.c_uint32
    L.fc_mesh_vertex_count.argtypes = [C.c_void_p, C.c_int]
    L.fc_mesh_index_count.restype = C.c_uint32
    L.fc_mesh_index_count.argtypes = [C.c_void_p, C.c_int]
    L.fc_mesh_positions.restype = C.POINTER(C.c_float)
    L.fc_mesh_positions.argtypes = [C.c_void_p, C.c_int]
    L.fc_mesh_indices.restype = C.POINTER(C.c_uint32)
    L.fc_mesh_indices.argtypes = [C.c_void_p, C.c_int]
    L.fc_slot_name.restype = C.c_char_p
    L.fc_slot_name.argtypes = [C.c_int]
    L.fc_slot_count.restype = C.c_int
    L.fc_params_destroy.argtypes = [C.c_void_p]
    _lib = L
    return L


PROPS = ["hotDog", "bun", "mustard", "ball", "glove", "bat", "collectibleBody", "collectibleHead", "phone"]


def prop_parts(prop, values=None):
    """A prop's primitives in metres in its own frame (the library's default units unless `values` override)."""
    params = lib().fc_params_create()
    for k, v in (values or {}).items():
        lib().fc_params_set(params, k.encode(), float(v))
    n = lib().fc_prop_parts(PROPS.index(prop), params, None, 0)
    out = (Part * n)()
    lib().fc_prop_parts(PROPS.index(prop), params, out, n)
    return out


def slot_colour(slot):
    rgb = F3()
    lib().fc_slot_default_color(slot, rgb)
    return tuple(rgb)


def vec(a):
    return tuple(float(x) for x in a)


def recipe(name):
    with open(os.path.join(RECIPES, name + ".json"), encoding="utf-8") as f:
        return json.load(f)


def figure(name):
    """A Field figure recipe as (Build, Look, colours by paint name)."""
    p = recipe(name)["parameters"]
    b = Build(**{k: p["build"][k] for k in BUILD_KEYS})
    look = p["look"]
    lk = Look(HAIR.index(look["hairStyle"]), SLEEVES.index(look["sleeves"]), LEGWEAR.index(look["legwear"]),
              ACCESSORY.index(look["accessory"]), PATTERN.index(look["pattern"]))
    colours = {k: tuple(look[k]) for k in ["skin", "shirt", "lower", "shoes", "hair", "accent"]}
    colours["sole"] = sole_colour(colours["shoes"])
    return b, lk, colours


def phone_hold(ps):
    out = Placement()
    lib().fc_figure_phone_hold(ps, len(ps), C.byref(out))
    return out


def sole_colour(shoes):
    out = F3()
    lib().fc_figure_sole_colour(F3(*shoes), out)
    return tuple(out)


def fine_part(name):
    return bool(lib().fc_figure_fine_part(name.encode()))


def faces():
    """The Field face sheet and the ink, open-mouth and tongue colours."""
    p = recipe("field-faces")["parameters"]
    return Face(p["pupil"], p["eyeSpacing"], p["eyeHeight"], p["mouthHeight"]), {
        "ink": tuple(p["ink"]), "open": tuple(p["open"]), "tongue": tuple(p["tongue"])}


def targets(left=None, right=None):
    t = Targets()
    for i, v in enumerate([left, right]):
        if v is not None:
            t.set[i] = 1
            for k in range(3):
                t.at[i][k] = v[k]
    return t


def field_ground(x, z, mound_z=18.44, rubber=0.25):
    """fc_field_ground: the drawn field's ground at stadium (x, z)."""
    return lib().fc_field_ground(x, z, mound_z, rubber)


def seat_height(b, head_height):
    return lib().fc_figure_seat_height(C.byref(b), head_height)


def seated(b, pose, head_height, seat=None, hands=None):
    s = Skeleton()
    seat_p = C.byref(C.c_float(seat)) if seat is not None else None
    lib().fc_figure_seated(C.byref(b), POSES.index(pose), head_height, seat_p, C.byref(hands) if hands else None, C.byref(s))
    return s


def standing(b, pose, crouch=0.0, hands=None, side=0.0):
    s = Skeleton()
    lib().fc_figure_standing_leaning(C.byref(b), POSES.index(pose), crouch, side, C.byref(hands) if hands else None, C.byref(s))
    return s


def parts(b, look, face, s, gaze=(0.0, 0.0)):
    n = lib().fc_figure_parts(C.byref(b), C.byref(look), C.byref(face), C.byref(s), gaze[0], gaze[1], None, 0)
    out = (Part * n)()
    lib().fc_figure_parts(C.byref(b), C.byref(look), C.byref(face), C.byref(s), gaze[0], gaze[1], out, n)
    return out


def mouth(b, face, s, signal):
    out = (Strip * 2)()
    n = lib().fc_figure_mouth(C.byref(b), C.byref(face), C.byref(s), SIGNALS.index(signal), out, 2)
    return list(out)[:n]


def anchors(ps, b, s):
    a = Anchors()
    lib().fc_figure_anchor_points(ps, len(ps), C.byref(b), C.byref(s), C.byref(a))
    return a


def slot(i, b, s):
    p = Placement()
    lib().fc_figure_slot(i, C.byref(b), C.byref(s), C.byref(p))
    return p


def grip(ps, s):
    p = Placement()
    lib().fc_figure_grip(ps, len(ps), C.byref(s), C.byref(p))
    return p


def mark(region, u, v, angle, ps, b, s):
    p = Placement()
    ok = lib().fc_figure_mark(REGIONS.index(region), u, v, angle, ps, len(ps), C.byref(b), C.byref(s), C.byref(p))
    return p if ok else None


def pieces(age, hot_dogs=True, recipient=True, grip_position=0, holds=False):
    out = (PieceState * 16)()
    n = lib().fc_delivery_pieces(age, int(hot_dogs), int(recipient), grip_position, int(holds), out, 16)
    return [(PIECES[p.kind], p.slot, p.progress) for p in list(out)[:n]]


def travel(a, b, wave, position, k):
    p = Placement()
    lib().fc_delivery_travel(F3(*a), F3(*b), wave, position, k, C.byref(p))
    return p


def rest(a, placement, wave, position):
    """The resting frame end for end as the piece arrives from `a` (decided once from fixed endpoints)."""
    p = Placement()
    lib().fc_delivery_rest(F3(*a), C.byref(placement), wave, position, C.byref(p))
    return p


def settle(flight, rest, k):
    p = Placement()
    lib().fc_delivery_settle(C.byref(flight), C.byref(rest), k, C.byref(p))
    return p


def venue_mesh(values):
    """The venue the app builds, as {slot name: (positions N x 3, triangles M x 3)} in stadium coordinates."""
    import numpy as np
    L = lib()
    p = L.fc_params_create()
    for k, v in values.items():
        L.fc_params_set(p, k.encode(), float(v))
    m = L.fc_mesh_create()
    L.fc_build_venue(m, p)
    out = {}
    for s in range(L.fc_slot_count()):
        nv, ni = L.fc_mesh_vertex_count(m, s), L.fc_mesh_index_count(m, s)
        if not ni:
            continue
        pos = np.ctypeslib.as_array(L.fc_mesh_positions(m, s), shape=(nv * 3,)).reshape(nv, 3).copy()
        pos[:, 2] *= -1  # scene to stadium
        idx = np.ctypeslib.as_array(L.fc_mesh_indices(m, s), shape=(ni,)).reshape(ni // 3, 3).copy()
        out[L.fc_slot_name(s).decode()] = (pos, idx)
    L.fc_mesh_destroy(m)
    L.fc_params_destroy(p)
    return out
