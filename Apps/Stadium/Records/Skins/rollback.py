#!/usr/bin/env python3
"""Revision 2 release support (chapter 20, K05): the accepted Field package as a rollback, and the resource changes.

    python3 -I Apps/Stadium/Records/Skins/rollback.py check       rebuild the accepted Field package from git and verify it
    python3 -I Apps/Stadium/Records/Skins/rollback.py resources   write Records/R2/resources.csv (changed, retained, added, removed)
    python3 -I Apps/Stadium/Records/Skins/rollback.py apply       for a separate rollback build: put the accepted Field package
                                                                  and its pin in the working tree (run on a rollback branch)

The accepted revision is develop 6d37695 (Records/R2/entry.csv); pass --revision REV for another. The package digest is
SHA-256 over manifest.json, a zero byte and the catalog, as make_skins.py writes and SkinLibrary checks. `check` and
`resources` only read; `apply` rewrites the Field package directory, SkinPins.swift, the Field pin in SkinLibrary.swift and
the Field rows of Records/exports.csv (adding any contribution those rows name), so the rollback build's package audit runs
against the records of the revision it ships.
"""

import csv
import hashlib
import io
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ACCEPTED = "6d37695"
FIELD = "Apps/Stadium/Sources/StadiumKit/Resources/Skins/field"
PINS = "Apps/Stadium/Sources/StadiumKit/Skin/SkinPins.swift"
LIBRARY = "Apps/Stadium/Sources/StadiumKit/Skin/SkinLibrary.swift"
EXPORTS = "Apps/Stadium/Records/exports.csv"
CONTRIBUTIONS = "Apps/Stadium/Records/contributions.csv"


def root():
    return subprocess.run(["git", "-C", HERE, "rev-parse", "--show-toplevel"], check=True, capture_output=True, text=True).stdout.strip()


def at(rev, path):
    return subprocess.run(["git", "-C", root(), "show", f"{rev}:{path}"], check=True, capture_output=True).stdout


def package(rev):
    """The Field package's files at a revision: {relative path: bytes}, with its manifest and catalog."""
    manifest = at(rev, f"{FIELD}/manifest.json")
    meta = json.loads(manifest)
    catalog_name = f"{meta['catalog']}.json"
    catalog = at(rev, f"{FIELD}/{catalog_name}")
    files = {"manifest.json": manifest, catalog_name: catalog}
    for entry in json.loads(catalog)["resources"]:
        files[entry["path"]] = at(rev, f"{FIELD}/{entry['path']}")
    return meta, json.loads(catalog), files


def working():
    base = os.path.join(root(), FIELD)
    with open(os.path.join(base, "manifest.json"), "rb") as f:
        manifest = f.read()
    meta = json.loads(manifest)
    with open(os.path.join(base, f"{meta['catalog']}.json"), "rb") as f:
        catalog = f.read()
    return meta, json.loads(catalog), manifest, catalog


def digest(manifest, catalog):
    return hashlib.sha256(manifest + b"\0" + catalog).hexdigest()


def pinned_digest(source):
    m = re.search(r'static let field = "([0-9a-f]{64})"', source)
    return m.group(1) if m else None


def check(rev):
    meta, catalog, files = package(rev)
    problems = []
    for entry in catalog["resources"]:
        if hashlib.sha256(files[entry["path"]]).hexdigest() != entry["sha256"]:
            problems.append(f"{entry['path']}: content does not match its catalog entry")
    d = digest(files["manifest.json"], files[f"{meta['catalog']}.json"])
    pin = pinned_digest(at(rev, PINS).decode("utf-8"))
    if d != pin:
        problems.append(f"package digest {d} differs from the pin {pin}")
    print(f"field r{meta['revision']} at {rev}: {len(files)} files, digest {d}")
    for p in problems:
        print("  BLOCKED", p)
    if not problems:
        print("  OK: every resource matches its catalog and the manifest reproduces the pinned digest")
    return not problems


def resources(rev):
    old_meta, old, _ = package(rev)
    new_meta, new, manifest, catalog = working()
    before = {e["id"]: e for e in old["resources"]}
    after = {e["id"]: e for e in new["resources"]}
    out = io.StringIO()
    w = csv.writer(out, lineterminator="\n")
    w.writerow(["resource_id", "status", f"r{old_meta['revision']}_sha256", f"r{new_meta['revision']}_sha256", "r2_provenance", "roles"])
    roles = {}
    for role, binding in new_meta["roles"].items():
        ids = binding if isinstance(binding, list) else [binding]
        for b in ids:
            key = b if isinstance(b, str) else b.get("world") if isinstance(b, dict) else None
            if key:
                roles.setdefault(key, []).append(role)
    counts = {}
    for rid in sorted(set(before) | set(after)):
        a, b = before.get(rid), after.get(rid)
        status = "added" if a is None else "removed" if b is None else "retained" if a["sha256"] == b["sha256"] else "changed"
        counts[status] = counts.get(status, 0) + 1
        w.writerow([rid, status, a["sha256"] if a else "", b["sha256"] if b else "", b.get("provenance", "") if b else "",
                    "; ".join(sorted(roles.get(rid, [])))])
    path = os.path.join(root(), "Apps/Stadium/Records/R2/resources.csv")
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(out.getvalue())
    print(f"field r{old_meta['revision']} -> r{new_meta['revision']} (digest {digest(manifest, catalog)}): "
          + ", ".join(f"{k} {v}" for k, v in sorted(counts.items())))
    print(f"wrote {os.path.relpath(path, root())}")


def apply(rev):
    if not check(rev):
        sys.exit(1)
    meta, _, files = package(rev)
    base = os.path.join(root(), FIELD)
    for dirpath, _, names in os.walk(base):
        for n in names:
            os.remove(os.path.join(dirpath, n))
    for rel, data in files.items():
        path = os.path.join(base, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(data)
    d = digest(files["manifest.json"], files[f"{meta['catalog']}.json"])
    pins = os.path.join(root(), PINS)
    with open(pins, encoding="utf-8") as f:
        text = f.read()
    with open(pins, "w", encoding="utf-8") as f:
        f.write(re.sub(r'static let field = "[0-9a-f]{64}"', f'static let field = "{d}"', text))
    library = os.path.join(root(), LIBRARY)
    with open(library, encoding="utf-8") as f:
        text = f.read()
    with open(library, "w", encoding="utf-8") as f:
        f.write(re.sub(r'"field": \(\d+, SkinPins\.field\)', f'"field": ({meta["revision"]}, SkinPins.field)', text))
    restore_records(rev)
    print(f"rollback build prepared: field r{meta['revision']} ({d}) in {FIELD}; pins updated. Build it as its own release.")


def restore_records(rev):
    """Put the revision's Field export rows back in place of the current ones, and any contribution they name."""
    def rows(text):
        return list(csv.DictReader(io.StringIO(text)))
    old_exports = rows(at(rev, EXPORTS).decode("utf-8"))
    path = os.path.join(root(), EXPORTS)
    with open(path, encoding="utf-8") as f:
        current = f.read()
    header = next(csv.reader(io.StringIO(current)))
    kept = [r for r in rows(current) if r["package_id"] != "field"] + [r for r in old_exports if r["package_id"] == "field"]
    out = io.StringIO()
    w = csv.DictWriter(out, fieldnames=header, lineterminator="\n", extrasaction="ignore")
    w.writeheader()
    w.writerows(sorted(kept, key=lambda r: (r["package_id"], r["resource_id"])))
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(out.getvalue())
    path = os.path.join(root(), CONTRIBUTIONS)
    with open(path, encoding="utf-8") as f:
        current = f.read()
    have = {r["contribution_id"] for r in rows(current)}
    wanted = {r["contribution_id"] for r in old_exports if r["package_id"] == "field"}
    missing = [r for r in rows(at(rev, CONTRIBUTIONS).decode("utf-8")) if r["contribution_id"] in wanted - have]
    if missing:
        header = next(csv.reader(io.StringIO(current)))
        out = io.StringIO()
        csv.DictWriter(out, fieldnames=header, lineterminator="\n", extrasaction="ignore").writerows(missing)
        with open(path, "a", encoding="utf-8", newline="") as f:
            if not current.endswith("\n"):
                f.write("\n")
            f.write(out.getvalue())
    print(f"records: Field export rows from {rev}; {len(missing)} contribution rows added")


if __name__ == "__main__":
    args = sys.argv[1:]
    rev = args[args.index("--revision") + 1] if "--revision" in args else ACCEPTED
    command = args[0] if args else "check"
    if command == "check":
        sys.exit(0 if check(rev) else 1)
    elif command == "resources":
        resources(rev)
    elif command == "apply":
        apply(rev)
    else:
        print(__doc__)
        sys.exit(2)
