#!/usr/bin/env python3
"""Audit the distributable skin packages against the provenance registers (chapter 11) and the app's checks.

Every file a package ships must be its manifest, its catalog or a catalogued resource; must match the
size and SHA-256 recorded in POTSLOP/STADIUM-EXPORTS.csv; and must belong to a contribution listed in
POTSLOP/STADIUM-CONTRIBUTIONS.csv. Each package must also pass the checks the app runs before it starts a
session (SkinValidator), mirrored here because no Swift toolchain runs where packages are authored: a
package the app would reject stops the ride at its recovery screen. Anything else blocks the
affected package. With --archive the same audit runs on the packages found inside a built app or
.xcarchive, which must hold every approved package and no authoring material. Usage:

    python3 -I Whale-Clooney/Records/Skins/audit_packages.py
    python3 -I Whale-Clooney/Records/Skins/audit_packages.py --archive path/to/App.xcarchive

Exit status 0 when every package passes, 1 when any is blocked.
"""

import csv
import hashlib
import json
import math
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
STADIUM = os.path.normpath(os.path.join(HERE, "..", ".."))
SKINS = os.path.join(STADIUM, "Sources", "StadiumKit", "Resources", "Skins")
PINS = os.path.join(STADIUM, "Sources", "StadiumKit", "Skin", "SkinPins.swift")
KIT = os.path.join(STADIUM, "Sources", "StadiumKit")
TOP = os.path.normpath(os.path.join(STADIUM, ".."))          # the records are there
APPROVED = ("field", "shapes")
AUTHORING = {"make_skins.py", "audit_packages.py", "measure_view.py", "make_controls.py", "STADIUM-EXPORTS.csv",
             "STADIUM-CONTRIBUTIONS.csv", "STADIUM-ROLES.csv", "STADIUM-SEATS.csv"}


def registers():
    with open(os.path.join(TOP, "POTSLOP", "STADIUM-EXPORTS.csv"), newline="", encoding="utf-8") as f:
        exports = {(r["package_id"], r["resource_id"]): r for r in csv.DictReader(f)}
    with open(os.path.join(TOP, "POTSLOP", "STADIUM-CONTRIBUTIONS.csv"), newline="", encoding="utf-8") as f:
        contributions = {r["contribution_id"] for r in csv.DictReader(f)}
    return exports, contributions


def pins():
    """The digests SkinPins.swift binds to each bundled id and revision."""
    found = {}
    with open(PINS, encoding="utf-8") as f:
        for line in f:
            parts = line.split()
            if len(parts) == 5 and parts[:2] == ["static", "let"] and parts[3] == "=":
                found[parts[2]] = parts[4].strip('"')
    return found


def files_under(root):
    out = []
    for base, dirs, names in os.walk(root):
        dirs.sort()
        for name in sorted(names):
            out.append(os.path.relpath(os.path.join(base, name), root).replace(os.sep, "/"))
    return out


def audit(package_id, root, exports, contributions):
    problems = []
    try:
        with open(os.path.join(root, "manifest.json"), "rb") as f:
            manifest = json.loads(f.read())
        catalog_path = manifest["catalog"] + ".json"
        with open(os.path.join(root, catalog_path), "rb") as f:
            catalog = json.loads(f.read())
    except (OSError, ValueError, KeyError, TypeError) as error:
        return [f"unreadable manifest or catalog: {error}"]
    if manifest.get("id") != package_id:
        problems.append(f"manifest names {manifest.get('id')!r}")
    with open(os.path.join(root, "manifest.json"), "rb") as f:
        head = f.read()
    with open(os.path.join(root, catalog_path), "rb") as f:
        head += b"\0" + f.read()
    if hashlib.sha256(head).hexdigest() != pins().get(package_id):
        problems.append("manifest and catalog do not match the pinned digest in SkinPins.swift")
    by_path = {"manifest.json": "manifest.json", catalog_path: catalog_path}
    for entry in catalog.get("resources", []):
        by_path[entry.get("path")] = entry.get("id")
    shipped = files_under(root)
    for path in shipped:
        rid = by_path.get(path)
        if rid is None:
            problems.append(f"{path}: not in the manifest or catalog")
            continue
        row = exports.get((package_id, rid))
        if row is None:
            problems.append(f"{path}: no export row for {rid}")
            continue
        with open(os.path.join(root, path), "rb") as f:
            data = f.read()
        if str(len(data)) != row["size_bytes"] or hashlib.sha256(data).hexdigest() != row["sha256"]:
            problems.append(f"{path}: differs from its exported size or SHA-256")
        if row["contribution_id"] not in contributions:
            problems.append(f"{path}: contribution {row['contribution_id']} is not recorded")
    for path in by_path:
        if path not in shipped:
            problems.append(f"{path}: catalogued but missing")
    exported = {rid for (pkg, rid) in exports if pkg == package_id}
    if exported - set(by_path.values()):
        problems.append("exported resources missing from the package: " + ", ".join(sorted(exported - set(by_path.values()))))
    return problems


# The app's own checks (SkinValidator.validate). The role list and the figure ranges are read from the Swift sources,
# so they cannot drift; the rest mirrors SkinRecipe.swift (generators and their keys),
# SkinValidator.swift (catalog, bindings, people and budgets), SkinRole.swift (poses, anchors, signals, services) and
# FigureBuild.swift (looks and face sheets), and must follow them when they change.
GENERATORS = {
    "figure": (["build", "look", "poses", "anchors"], {"build", "look", "poses", "anchors"}),
    "faces": (["signals", "pupil", "ink"], {"signals", "pupil", "ink", "open", "tongue", "eyeSpacing", "eyeHeight", "mouthHeight"}),
    "portrait": (["outline"], {"outline", "backdrop", "light"}),
    "team": (["side", "colors", "pattern"], {"side", "colors", "pattern", "name", "short"}),
    "audio": (["cue", "voice"], {"cue", "voice", "pitch", "length", "level"}),
    "palette": (["colors"], {"colors"}),
}
for _g in ("prop", "support", "venue", "surface", "ride", "signal", "effect", "display"):
    GENERATORS[_g] = (["part", "colors"], {"part", "colors", "size", "count", "pattern", "text"})
SERVICES = {"baseline.whaley": "performer.mascot", "baseline.flame": "performer.driver", "whaley.embedded": "display.nativeGame",
            "phone.explorer": "display.phone", "baseline.waterLens": "effect.lens"}
SPECTATOR_POSES = ["seated", "request", "receiving", "struck", "phone"]
FIELD_POSES = ["stance", "track", "react"]
SPECTATOR_ANCHORS = ["seat", "head", "crown", "gaze", "face", "torso", "leftGrip", "rightGrip", "thought", "leftFoot", "rightFoot"]
FIELD_ANCHORS = [a for a in SPECTATOR_ANCHORS if a not in ("seat", "thought")]
SIGNALS = ["pensive", "happy", "alarmed", "whistling", "tongueOut", "exasperated"]
LOOK_COLOURS = ["skin", "shirt", "lower", "shoes", "hair", "accent"]
LOOK_CHOICES = {"hairStyle": {"crop", "short", "long", "bun", "curly", "bald"}, "sleeves": {"short", "long"},
                "legwear": {"trousers", "shorts", "skirt"}, "accessory": {"none", "cap", "glasses", "sunhat", "headband", "scarf"},
                "pattern": {"plain", "bands", "stripe", "panel", "band", "sides"}}
BUDGET = {"package": 1 << 20, "resource": 64 << 10, "instances": 6000}  # SkinBudget.phone, the strictest tier


def swift_rules():
    """What the app's sources say: its roles, its figure ranges and its marks per person."""
    with open(os.path.join(KIT, "Skin", "SkinRole.swift"), encoding="utf-8") as f:
        roles_source = f.read().split("enum FigurePoseKind")[0]
    with open(os.path.join(KIT, "Figures", "FigureBuild.swift"), encoding="utf-8") as f:
        build_source = f.read()
    with open(os.path.join(KIT, "Presentation", "Residue.swift"), encoding="utf-8") as f:
        residue_source = f.read()

    def constant(source, name):
        match = re.search(rf"static let {name} = ([0-9.]+)", source)
        return float(match.group(1))
    ranges_block = build_source.split("static let ranges")[1].split("= [", 1)[1].split("]", 1)[0]
    rules = {
        "roles": re.findall(r'= "([a-z]+\.[A-Za-z]+)"', roles_source),
        "ranges": {k: (float(lo), float(hi)) for k, lo, hi in re.findall(r'"(\w+)": (-?[0-9.]+)\.\.\.(-?[0-9.]+)', ranges_block)},
        "marks": int(constant(residue_source, "setsPerFigure")) * int(constant(residue_source, "marksPerSet")),
    }
    if len(rules["roles"]) < 60 or len(rules["ranges"]) < 15:
        raise SystemExit("audit_packages.py could not read the roles or figure ranges from the Swift sources")
    return rules


def _number(v):
    return isinstance(v, (int, float)) and not isinstance(v, bool)


def _paint(v):
    return isinstance(v, list) and len(v) == 3 and all(_number(c) and 0 <= c <= 1 for c in v)


def recipe_problem(recipe):
    """SkinRecipe.parse: the first reason the app would refuse this recipe, or None."""
    if not isinstance(recipe, dict):
        return "a recipe must be an object"
    if set(recipe) - {"generator", "style", "parameters"}:
        return f"unknown recipe keys {sorted(set(recipe) - {'generator', 'style', 'parameters'})}"
    generator = recipe.get("generator")
    if generator not in GENERATORS:
        return f"unknown generator {generator}"
    if recipe.get("style") not in ("rounded", "stacked"):
        return f"unknown style {recipe.get('style')}"
    parameters = recipe.get("parameters")
    if not isinstance(parameters, dict):
        return "missing parameters"
    required, allowed = GENERATORS[generator]
    for key in required:
        if key not in parameters:
            return f"{generator} recipe without {key}"
    if set(parameters) - allowed:
        return f"unknown {generator} parameters {sorted(set(parameters) - allowed)}"
    for name, value in (parameters.get("colors") or {}).items() if isinstance(parameters.get("colors"), dict) else []:
        if not _paint(value):
            return f"colour {name} is not three channels in 0...1"
    return None


def figure_problem(parameters, rules):
    """FigureRecipe: a build inside the ranges, a complete look, known poses and anchors."""
    build = parameters.get("build") if isinstance(parameters.get("build"), dict) else {}
    for key, (lo, hi) in rules["ranges"].items():
        if not _number(build.get(key)) or not lo <= build[key] <= hi:
            return f"build {key} = {build.get(key)} outside {lo:g}...{hi:g}"
    if set(build) != set(rules["ranges"]):
        return f"build keys differ: {sorted(set(build) ^ set(rules['ranges']))}"
    look = parameters.get("look") if isinstance(parameters.get("look"), dict) else {}
    for key in LOOK_COLOURS:
        if not _paint(look.get(key)):
            return f"look {key} is not a colour"
    for key, choices in LOOK_CHOICES.items():
        if look.get(key) not in choices:
            return f"look {key} {look.get(key)!r}"
    if set(look) - set(LOOK_COLOURS) - set(LOOK_CHOICES):
        return f"unknown look keys {sorted(set(look) - set(LOOK_COLOURS) - set(LOOK_CHOICES))}"
    for name, kind in (parameters.get("poses") or {}).items():
        if kind not in SPECTATOR_POSES + FIELD_POSES:
            return f"pose {name} selects {kind!r}"
    for name, kind in (parameters.get("anchors") or {}).items():
        if kind not in SPECTATOR_ANCHORS:
            return f"anchor {name} publishes {kind!r}"
    return None


def faces_problem(parameters):
    """FaceSheet: known signals, valid colours, a pupil and features in bounds."""
    signals = parameters.get("signals")
    if not isinstance(signals, list) or any(s not in SIGNALS for s in signals):
        return "signals"
    for key in ("ink", "open", "tongue"):
        if key in parameters and not _paint(parameters[key]):
            return f"{key} is not a colour"

    def value(key, fallback):
        v = parameters.get(key)
        return float(v) if _number(v) and math.isfinite(v) else fallback
    pupil, spacing, height, mouth = value("pupil", 0.075), value("eyeSpacing", 0.34), value("eyeHeight", 0.1), value("mouthHeight", -0.45)
    if not (0.02 < pupil < 0.2 and abs(spacing) < 0.9 and abs(height) < 0.6 and -0.85 < mouth < -0.1):
        return "pupil, eyes or mouth outside the face sheet's bounds"
    return None


def app_checks(package_id, root, rules):
    """The reasons the app's SkinValidator would reject this package, as it lists them on its recovery screen."""
    problems = []
    try:
        with open(os.path.join(root, "manifest.json"), "rb") as f:
            manifest_bytes = f.read()
        manifest = json.loads(manifest_bytes)
        with open(os.path.join(root, manifest["catalog"] + ".json"), "rb") as f:
            catalog_bytes = f.read()
        catalog = json.loads(catalog_bytes)
    except (OSError, ValueError, KeyError, TypeError) as error:
        return [f"app check: unreadable manifest or catalog: {error}"]
    size = len(manifest_bytes) + len(catalog_bytes)
    entries, recipes = {}, {}
    for entry in catalog.get("resources", []):
        rid = entry.get("id")
        if rid in entries:
            problems.append(f"app check: {rid} declared twice")
        entries[rid] = entry
    for rid in sorted(entries):
        entry = entries[rid]
        try:
            with open(os.path.join(root, entry.get("path", "")), "rb") as f:
                data = f.read()
        except OSError:
            continue  # reported by the provenance audit
        size += len(data)
        if len(data) > BUDGET["resource"]:
            problems.append(f"app check: {rid} is {len(data)} bytes, over {BUDGET['resource']}")
            continue
        try:
            recipe = json.loads(data)
        except ValueError:
            problems.append(f"app check: {rid} is not JSON")
            continue
        reason = recipe_problem(recipe)
        if reason:
            problems.append(f"app check: {rid}: {reason}")
        else:
            recipes[rid] = recipe
        for used in list(entry.get("uses", [])) + ([entry["fallback"]] if entry.get("fallback") else []):
            if used not in entries:
                problems.append(f"app check: {rid} uses {used}, which is not in the catalog")
    roles = manifest.get("roles", {})
    for role in sorted(set(roles) - set(rules["roles"])):
        problems.append(f"app check: unknown role {role}")
    pupils, variant_ids = set(), set()
    for role in rules["roles"]:
        binding = roles.get(role)
        actor = role.split(".")[0] in ("spectator", "field")
        if binding is None:
            problems.append(f"app check: {role} is not bound")
        elif isinstance(binding, dict):
            if len(binding) != 1 or SERVICES.get(binding.get("service")) != role:
                problems.append(f"app check: {role} binds service {binding}")
        elif isinstance(binding, str):
            if actor:
                problems.append(f"app check: {role} needs variants")
            elif binding not in entries:
                problems.append(f"app check: {role} binds {binding}, which is not in the catalog")
        elif isinstance(binding, list) and actor and binding:
            for variant in binding:
                vid = variant.get("variant", "")
                if not re.fullmatch(r"[a-z0-9-]{1,64}", vid) or vid in variant_ids:
                    problems.append(f"app check: {role} variant {vid!r} is not a unique identifier")
                    continue
                variant_ids.add(vid)
                world, close, faces = (recipes.get(variant.get(k)) for k in ("world", "closeUp", "expressions"))
                if not world or not close or not faces:
                    problems.append(f"app check: {vid} names a recipe that is missing or refused")
                    continue
                reason = (figure_problem(world["parameters"], rules) if world["generator"] == "figure" else "its world is not a figure")
                reason = reason or (None if close["generator"] == "portrait" else "its close-up is not a portrait")
                reason = reason or (faces_problem(faces["parameters"]) if faces["generator"] == "faces" else "its expressions are not faces")
                if reason:
                    problems.append(f"app check: {vid}: {reason}")
                    continue
                missing = [s for s in SIGNALS if s not in faces["parameters"]["signals"]]
                spectator = role.startswith("spectator.")
                missing += [k for k in (SPECTATOR_POSES if spectator else FIELD_POSES)
                            if world["parameters"].get("poses", {}).get(variant.get("poses", {}).get(k)) != k]
                missing += [k for k in (SPECTATOR_ANCHORS if spectator else FIELD_ANCHORS)
                            if world["parameters"].get("anchors", {}).get(variant.get("anchors", {}).get(k)) != k]
                if missing:
                    problems.append(f"app check: {vid} lacks {', '.join(missing)}")
                pupils.add(float(faces["parameters"].get("pupil", 0.075)))
        else:
            problems.append(f"app check: {role} has an empty or unsupported binding")
    if len(pupils) > 1:
        problems.append(f"app check: face sheets use {len(pupils)} different pupil sizes")
    if size > BUDGET["package"]:
        problems.append(f"app check: package {size} bytes exceeds {BUDGET['package']}")
    seat = recipes.get(roles.get("venue.seat")) if isinstance(roles.get("venue.seat"), str) else None
    count = seat["parameters"].get("count") if seat else 0
    companions = int(count) if _number(count) and float(count).is_integer() else 0
    estimate = 192 + companions + 5 * 40 + 3 * 16 + 192 * rules["marks"] + 1200  # SkinValidator.estimateInstances
    if estimate > BUDGET["instances"]:
        problems.append(f"app check: about {estimate} instances exceeds {BUDGET['instances']}")
    return problems


def find_packages(archive):
    """Every <Skins>/<id>/manifest.json inside an app or archive, by package id."""
    found = {}
    for base, dirs, names in os.walk(archive):
        if os.path.basename(base) == "Skins":
            for d in sorted(dirs):
                if os.path.isfile(os.path.join(base, d, "manifest.json")):
                    found.setdefault(d, []).append(os.path.join(base, d))
    return found


def main():
    exports, contributions = registers()
    rules = swift_rules()
    blocked = False
    if "--archive" in sys.argv:
        archive = sys.argv[sys.argv.index("--archive") + 1]
        found = find_packages(archive)
        stray = [os.path.relpath(os.path.join(b, n), archive) for b, _, names in os.walk(archive) for n in names if n in AUTHORING]
        if stray:
            blocked = True
            print("BLOCKED archive: authoring material shipped: " + ", ".join(sorted(stray)))
        for pid in APPROVED:
            if pid not in found:
                blocked = True
                print(f"BLOCKED {pid}: not in the archive")
        for pid in sorted(found):
            if pid not in APPROVED:
                blocked = True
                print(f"BLOCKED {pid}: not an approved package")
                continue
            for root in found[pid]:
                problems = audit(pid, root, exports, contributions) + app_checks(pid, root, rules)
                blocked = blocked or bool(problems)
                print(("BLOCKED " if problems else "OK ") + f"{pid} at {os.path.relpath(root, archive)}" +
                      "".join(f"\n  {p}" for p in problems))
    else:
        present = sorted(d for d in os.listdir(SKINS) if not d.startswith("."))
        for pid in present:
            if pid not in APPROVED:
                blocked = True
                print(f"BLOCKED {pid}: not an approved package")
                continue
            problems = audit(pid, os.path.join(SKINS, pid), exports, contributions) + app_checks(pid, os.path.join(SKINS, pid), rules)
            blocked = blocked or bool(problems)
            print(("BLOCKED " if problems else "OK ") + f"{pid}: {len(files_under(os.path.join(SKINS, pid)))} files" +
                  "".join(f"\n  {p}" for p in problems))
        for pid in APPROVED:
            if pid not in present:
                blocked = True
                print(f"BLOCKED {pid}: missing from the source tree")
    return 1 if blocked else 0


if __name__ == "__main__":
    sys.exit(main())
