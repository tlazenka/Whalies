"""ctypes binding to what venue_study.py takes from the FieldConstruction library: Field people seated at rest, and the
parameters that the chairs are built from.

The library is built as a shared object, so this is the same C that the app calls. FC_BUILD names the folder for it.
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

BUILD_KEYS = ["head", "width", "depth", "neck", "torso", "thigh", "shin", "foot", "upperArm", "forearm", "shoulders", "hips", "chest",
              "limb", "lean"]


class Build(C.Structure):
    _fields_ = [(k, C.c_float) for k in BUILD_KEYS]


class Skeleton(C.Structure):
    _fields_ = [("hip", F3), ("neck", F3), ("head", F3), ("nod", C.c_float), ("shoulders", F23), ("elbows", F23), ("hands", F23),
                ("hips", F23), ("knees", F23), ("ankles", F23), ("toes", F23), ("seatHeight", C.c_float), ("planted", C.c_int)]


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
    L.fc_figure_seated.argtypes = [C.POINTER(Build), C.c_int, C.c_float, C.c_void_p, C.c_void_p, C.POINTER(Skeleton)]
    L.fc_figure_support_feet.argtypes = [C.POINTER(Build), C.c_float, C.POINTER(Skeleton)]
    L.fc_params_create.restype = C.c_void_p
    L.fc_params_set.argtypes = [C.c_void_p, C.c_char_p, C.c_double]
    _lib = L
    return L


def build(name):
    """The proportions in a Field figure's recipe."""
    with open(os.path.join(RECIPES, name + ".json"), encoding="utf-8") as f:
        p = json.load(f)["parameters"]["build"]
    return Build(**{k: p[k] for k in BUILD_KEYS})


def seated(b, head_height):
    """The person at rest on a seat, with the head at a height above the floor of the row."""
    s = Skeleton()
    lib().fc_figure_seated(C.byref(b), 0, head_height, None, None, C.byref(s))
    return s
