#!/usr/bin/env python3
"""Revision 3, milestone 2: the occupied terraces (chapter 24).

    python3 -I venue_study.py record [--out DIR]   the occupancy record (occupancy.csv) and the full seat list (seats.csv)
    python3 -I venue_study.py check                L09: the same seed twice, 192 targets, aisles and bays clear; L10's trail
    python3 -I venue_study.py sheets --out DIR     L10: the busiest section, the garden and the bay from three distances

A line-for-line reading of Variation, CrowdCast and VenueLayout (StadiumKit/Presentation) in the arithmetic the app
uses: 64-bit wrapping integers for the hash and single precision for every arc, pitch and gap. The variant lists come
from the Field package's manifest in its own order, so the seat list names exactly the people the app seats.
VenueLayoutRecordTests rebuilds the layout in Swift and compares it with seats.csv, so the reading cannot drift.
"""

import csv
import json
import math
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
STADIUM = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
PACKAGE = os.path.join(STADIUM, "Sources", "StadiumKit", "Resources", "Skins", "field")
SEED = 20261101                      # StadiumParameters.stadium.seed
ROWS = [(70.0, 2.0), (74.0, 4.5), (78.0, 7.0)]  # StandsParameters.stadium: radius and floor of each ring
SEATS = 64
START_TURNS = 0.5                    # StandsParameters.stadium.start
FIELD_CENTRE = (0.0, 45.0)           # KartParameters.fieldCentre
ACCESSIBLE = [6, 38]                 # CrowdCast.accessibleSeats
GARDEN = (20, 5)                     # RideParameters.garden: first seat and seats, in every ring
SEAT_PITCH, GROUP_GAP, AISLE_HALF, BAY_CLEAR, AISLE_EVERY = 0.62, 0.9, 0.8, 1.6, 8
MASK = (1 << 64) - 1
CONFIGURATIONS = ["adultAndChild", "siblingsWithCarer", "adults", "multigenerational", "largeFamily"]
CHILD, TEEN, ADULT, OLDER = "spectator.child", "spectator.teen", "spectator.adult", "spectator.olderAdult"


def f32(x):
    return struct.unpack("f", struct.pack("f", x))[0]


# MARK: Variation (Variation.swift)

def value(seed, role, index, channel):
    key = 0xcbf29ce484222325
    for byte in role.encode("utf-8"):
        key = ((key ^ byte) * 0x100000001b3) & MASK
    key = ((key ^ 0x1F) * 0x100000001b3) & MASK
    for byte in channel.encode("utf-8"):
        key = ((key ^ byte) * 0x100000001b3) & MASK
    z = key ^ (((seed & MASK) * 0x9E3779B97F4A7C15) & MASK) ^ (((index & MASK) * 0xD1B54A32D192ED03) & MASK)
    z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & MASK
    z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & MASK
    return z ^ (z >> 31)


def unit(seed, role, index, channel):
    return (value(seed, role, index, channel) >> 11) / float(1 << 53)


def pick(n, seed, role, index, channel):
    return value(seed, role, index, channel) % max(1, n)


# MARK: The package's people, in manifest order

def people():
    with open(os.path.join(PACKAGE, "manifest.json"), encoding="utf-8") as f:
        roles = json.load(f)["roles"]
    return {role: [v["variant"] for v in roles[role]] for role in (CHILD, TEEN, ADULT, OLDER)}


def variant(lists, role, seed, instance, namespace):
    lst = lists[role]
    return lst[pick(len(lst), seed, role, instance, "variant." + namespace)]


# MARK: CrowdCast

def age_role(seed, index):
    u = unit(seed, "spectator", index, "age")
    if u < 0.2:
        return CHILD
    if u < 0.34:
        return TEEN
    if u < 0.82:
        return ADULT
    return OLDER


def cast(seed, lists):
    out = []
    for i in range(len(ROWS) * SEATS):
        role = age_role(seed, i)
        wheelchair = i < SEATS and i in ACCESSIBLE
        out.append({"index": i, "role": role, "variant": variant(lists, role, seed, i, "interactive"),
                    "accommodation": "wheelchair" if wheelchair else "seat"})
    return out


# MARK: VenueLayout

def companions_for(configuration, member, variety):
    table = {
        ("adultAndChild", CHILD): [ADULT],
        ("adultAndChild", ADULT): [CHILD],
        ("siblingsWithCarer", CHILD): [CHILD if variety % 2 == 0 else TEEN, ADULT],
        ("siblingsWithCarer", TEEN): [CHILD, ADULT if variety % 2 == 0 else OLDER],
        ("adults", ADULT): [ADULT] if variety % 2 == 0 else [ADULT, OLDER],
        ("adults", OLDER): [OLDER] if variety % 2 == 0 else [ADULT, ADULT],
        ("multigenerational", CHILD): [ADULT, OLDER],
        ("multigenerational", TEEN): [ADULT, OLDER],
        ("multigenerational", ADULT): [OLDER, CHILD] if variety % 2 == 0 else [OLDER, CHILD, CHILD],
        ("multigenerational", OLDER): [ADULT, CHILD],
        ("largeFamily", CHILD): [CHILD, TEEN, ADULT, ADULT],
        ("largeFamily", TEEN): [CHILD, CHILD, ADULT, ADULT],
        ("largeFamily", ADULT): [ADULT, TEEN, CHILD, CHILD],
    }
    return table.get((configuration, member))


def pitch(row):
    return f32(2 * math.pi * ROWS[row][0] / SEATS)


def seat_point(row, arc):
    """VenueLayout.seat: a stand-in figure at an arc position of a row (stadium x and z, Double arithmetic)."""
    r = ROWS[row][0]
    turns = START_TURNS - arc / (2 * math.pi * r)
    a = turns * 2 * math.pi
    return FIELD_CENTRE[0] + r * math.sin(a), FIELD_CENTRE[1] + r * math.cos(a)


def rightward():
    """VenueLayout.rightward: whether a member's right runs toward increasing arc positions."""
    ax, az = seat_point(0, 0.0)
    bx, bz = seat_point(0, 1.0)
    # RideRig.facing in scene space (x, -z), then right = forward x up.
    fx, fz = FIELD_CENTRE[0] - ax, -(FIELD_CENTRE[1] - az)
    n = math.hypot(fx, fz)
    fx, fz = fx / n, fz / n
    rx, rz = -fz, fx  # cross((fx, 0, fz), (0, 1, 0)) = (-fz, 0, fx)
    along = (bx - ax, -(bz - az))
    return 1.0 if along[0] * rx + along[1] * rz >= 0 else -1.0


def reservations():
    out = []
    rw = rightward()
    for row in range(len(ROWS)):
        p = pitch(row)
        for k in range(AISLE_EVERY // 2 - 1, SEATS, AISLE_EVERY):
            mid = f32(f32(k + 0.5) * p)
            out.append({"kind": "aisle", "row": row, "from": f32(mid - f32(AISLE_HALF)), "to": f32(mid + f32(AISLE_HALF)), "seat": k})
    p = pitch(0)
    for k in ACCESSIBLE:
        centre = f32(f32(k) * p)
        edge = f32(centre + f32(rw * f32(f32(0.45) + f32(BAY_CLEAR))))
        out.append({"kind": "bay", "row": 0, "from": min(centre, edge), "to": max(centre, edge), "seat": k})
    return out


def build(seed, lists, budget=480, vary_repeats=True):
    """VenueLayout.build. With vary_repeats off it is the Revision 2 plan, which L09 compares the seat list with."""
    members = cast(seed, lists)
    reserved = reservations()
    rw = rightward()
    channel = "venue.group"
    chosen = {}
    for m in members:
        options = [c for c in CONFIGURATIONS if companions_for(c, m["role"], 0) is not None]
        if not options:
            continue
        chosen[m["index"]] = options[pick(len(options), seed, channel, m["index"], "configuration")]
    for configuration in CONFIGURATIONS:
        if configuration in chosen.values():
            continue
        counts = {}
        for c in chosen.values():
            counts[c] = counts.get(c, 0) + 1
        donor = None
        for m in members:
            current = chosen.get(m["index"])
            if current is None:
                continue
            if m["accommodation"] == "seat" and companions_for(configuration, m["role"], 0) is not None and counts.get(current, 0) > 1:
                donor = m
                break
        if donor is not None:
            chosen[donor["index"]] = configuration
    groups, seated = [], 0
    for m in members:
        row, k = m["index"] // SEATS, m["index"] % SEATS
        configuration = chosen.get(m["index"])
        if row >= len(ROWS) or configuration is None:
            continue
        p = pitch(row)
        home = f32(f32(k) * p)
        limit = f32(f32(p / 2) - f32(GROUP_GAP))
        variety = pick(2, seed, channel, m["index"], "variety")
        roles = companions_for(configuration, m["role"], variety) or []
        bay = m["accommodation"] == "wheelchair"
        two_sided = (not bay) and pick(2, seed, channel, m["index"], "sides") == 1
        first_side = -1.0 if bay else (1.0 if pick(2, seed, channel, m["index"], "side") == 0 else -1.0)
        companions, skipped, depth = [], 0, {1.0: 0, -1.0: 0}
        for position, role in enumerate(roles):
            side = (first_side if position % 2 == 0 else -first_side) if two_sided else first_side
            step = depth[side] + 1
            offset = f32(f32(side * f32(step)) * f32(SEAT_PITCH))
            arc = f32(home + f32(rw * offset))
            half = f32(SEAT_PITCH / 2)
            clashes = any(r["row"] == row and f32(arc + half) > r["from"] and f32(arc - half) < r["to"] for r in reserved)
            if not (f32(abs(offset) + half) <= limit) or clashes or seated >= budget:
                skipped += 1
                continue
            depth[side] = step
            instance = m["index"] * 8 + position
            v = variant(lists, role, seed, instance, "companion")
            turn = 0.08 + 0.08 * unit(seed, channel, instance, "yaw")
            # Chapter 24: a side-by-side repeat of the artwork beside it (the member, or the companion before it on this
            # side) turns twice as far toward the member and looks at them; the person stays in place.
            before = [c for c in companions if (c["offset"] > 0) == (offset > 0)]
            neighbour = m["variant"] if step == 1 else (before[-1]["variant"] if before else "")
            repeats = vary_repeats and v == neighbour
            yaw = (turn if offset > 0 else -turn) * (2 if repeats else 1)
            gaze = ((-0.7 if offset > 0 else 0.7), 0.1) if repeats else (0.0, 0.0)
            companions.append({"group": m["index"], "position": position, "role": role, "variant": v, "row": row, "arc": arc,
                               "offset": offset, "yaw": yaw, "gaze": gaze, "repeat": repeats})
            seated += 1
        sides = {c["offset"] > 0 for c in companions}
        groups.append({"member": m, "configuration": configuration, "twoSided": two_sided and len(sides) == 2,
                       "companions": companions, "skipped": skipped})
    return groups, reserved


# MARK: The occupancy record

def section_of(row, seat):
    """Sections run between aisles: an aisle follows seats 3, 11, ... 59, so each ring has eight blocks of eight
    interactive seats, the block 60 to 3 wrapping past seat 0."""
    block = ((seat - AISLE_EVERY // 2) % SEATS) // AISLE_EVERY
    first = (AISLE_EVERY // 2 + block * AISLE_EVERY) % SEATS
    return f"ring {row} seats {first}-{(first + AISLE_EVERY - 1) % SEATS}"


def section_kind(row, first):
    garden = any(GARDEN[0] <= (first + i) % SEATS < GARDEN[0] + GARDEN[1] for i in range(AISLE_EVERY))
    bay = row == 0 and any((first + i) % SEATS in ACCESSIBLE for i in range(AISLE_EVERY))
    level = ["lower", "middle", "upper"][row]
    return level + (" garden" if garden else "") + (" bay" if bay else "")


def chairs(groups):
    """Every chair fc_build_seating builds for this plan (fc_seating_chairs), as (ring, arc, occupied): the app's
    seat list (FieldGeometry.occupiedSeats) passed to the library itself."""
    import ctypes as C
    import fcfig as F

    class Seat(C.Structure):
        _fields_ = [("x", C.c_float), ("floor", C.c_float), ("z", C.c_float), ("heading", C.c_float), ("contact", C.c_float),
                    ("kind", C.c_int)]

    class Chair(C.Structure):
        _fields_ = [("row", C.c_int), ("arc", C.c_float), ("contact", C.c_float), ("radius", C.c_float), ("occupied", C.c_int)]

    plan = seated_plan(groups)
    seats = (Seat * len(plan))()
    for i, person in enumerate(plan):
        x, floor, z = person.seat
        seats[i] = Seat(x, floor, z, 0, person.sk.seatHeight, 2 if person.wheelchair else 1)
    L = F.lib()
    L.fc_seating_chairs.argtypes = [C.c_void_p, C.POINTER(Seat), C.c_int, C.POINTER(Chair), C.c_int]
    L.fc_seating_chairs.restype = C.c_int
    params = L.fc_params_create()
    for key, value in {"bay.rightward": rightward(), "aisle.half": AISLE_HALF, "seat.pitch": SEAT_PITCH, "bay.clear": BAY_CLEAR}.items():
        L.fc_params_set(params, key.encode(), value)
    n = L.fc_seating_chairs(params, seats, len(plan), None, 0)
    out = (Chair * n)()
    L.fc_seating_chairs(params, seats, len(plan), out, n)
    return [(c.row, c.arc, bool(c.occupied)) for c in out]


def arc_seat(row, arc):
    """The interactive seat whose stretch of the ring holds an arc position (seat k spans k - 0.5 to k + 0.5 pitches)."""
    return int(math.floor(arc / pitch(row) + 0.5)) % SEATS


def record(groups, reserved):
    sections = {}
    for row in range(len(ROWS)):
        for block in range(SEATS // AISLE_EVERY):
            first = (AISLE_EVERY // 2 + block * AISLE_EVERY) % SEATS
            name = f"ring {row} seats {first}-{(first + AISLE_EVERY - 1) % SEATS}"
            sections[name] = {"section": name, "kind": section_kind(row, first), "row": row, "first": first, "interactive": 0,
                              "companions": 0, "groups": {n: 0 for n in range(1, 6)}, "open": 0, "reserved": 0, "skipped": 0,
                              "variants": [], "repeats": 0}
    for g in groups:
        m = g["member"]
        row, k = m["index"] // SEATS, m["index"] % SEATS
        s = sections[section_of(row, k)]
        s["interactive"] += 1
        s["companions"] += len(g["companions"])
        s["groups"][len(g["companions"]) + 1] += 1
        s["skipped"] += g["skipped"]
    for r in reserved:
        if r["kind"] == "bay":
            sections[section_of(r["row"], r["seat"])]["reserved"] += 1
    for row, arc, occupied in chairs(groups):
        if not occupied:
            sections[section_of(row, arc_seat(row, arc))]["open"] += 1
    # Visual repeats: neighbours along the ring wearing the same artwork side by side.
    for row in range(len(ROWS)):
        line = []
        for g in groups:
            m = g["member"]
            if m["index"] // SEATS != row:
                continue
            k = m["index"] % SEATS
            line.append((f32(f32(k) * pitch(row)), m["variant"], k))
            for c in g["companions"]:
                line.append((c["arc"], c["variant"], arc_seat(row, c["arc"])))
        line.sort()
        for (a0, v0, k0), (a1, v1, k1) in zip(line, line[1:]):
            if v0 == v1 and a1 - a0 < SEAT_PITCH * 1.5:
                sections[section_of(row, k1)]["repeats"] += 1
    return list(sections.values())


def write_record(out_dir):
    lists = people()
    groups, reserved = build(SEED, lists)
    rows = record(groups, reserved)
    os.makedirs(out_dir, exist_ok=True)
    with open(os.path.join(out_dir, "occupancy.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["section", "kind", "interactive", "companions", "groups_1", "groups_2", "groups_3", "groups_4", "groups_5",
                    "open_seats", "reserved_spaces", "skipped_placements", "seated_per_interactive", "side_by_side_repeats"])
        for s in rows:
            people_seated = s["interactive"] + s["companions"]
            w.writerow([s["section"], s["kind"], s["interactive"], s["companions"]] + [s["groups"][n] for n in range(1, 6)]
                       + [s["open"], s["reserved"], s["skipped"], f"{people_seated / max(1, s['interactive']):.3f}", s["repeats"]])
    with open(os.path.join(out_dir, "seats.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["kind", "group", "position", "row", "seat_or_arc", "role", "variant", "accommodation", "configuration", "repeat_varied"])
        for g in groups:
            m = g["member"]
            w.writerow(["interactive", m["index"], "", m["index"] // SEATS, m["index"] % SEATS, m["role"], m["variant"],
                        m["accommodation"], g["configuration"], ""])
            for c in g["companions"]:
                w.writerow(["companion", c["group"], c["position"], c["row"], f"{c['arc']:.4f}", c["role"], c["variant"], "seat",
                            g["configuration"], "yes" if c["repeat"] else ""])
    return groups, reserved, rows


def summary(groups, reserved, rows):
    total_i = sum(s["interactive"] for s in rows)
    total_c = sum(s["companions"] for s in rows)
    sizes = {n: sum(s["groups"][n] for s in rows) for n in range(1, 6)}
    mixes = {}
    for g in groups:
        mixes[g["configuration"]] = mixes.get(g["configuration"], 0) + 1
    out = [f"Seated: {total_i + total_c} people, {total_i} interactive and {total_c} companions "
           f"({(total_i + total_c) / total_i:.2f} per interactive figure)",
           "Groups by size: " + ", ".join(f"{n}: {sizes[n]}" for n in range(1, 6)),
           "Mixes: " + ", ".join(f"{c} {mixes.get(c, 0)}" for c in CONFIGURATIONS),
           f"Reserved: {sum(1 for r in reserved if r['kind'] == 'aisle')} aisles, {sum(1 for r in reserved if r['kind'] == 'bay')} bays; "
           f"skipped placements {sum(s['skipped'] for s in rows)}; open seats {sum(s['open'] for s in rows)}; "
           f"side-by-side repeats {sum(s['repeats'] for s in rows)}, each turned toward its member with its gaze varied "
           f"({sum(c['repeat'] for g in groups for c in g['companions'])} companions)"]
    by_kind = {}
    for s in rows:
        by_kind.setdefault(s["kind"], []).append((s["interactive"] + s["companions"]) / max(1, s["interactive"]))
    out.append("Per interactive figure by kind of section: " + "; ".join(
        f"{k} {min(v):.2f}-{max(v):.2f} (n {len(v)})" for k, v in sorted(by_kind.items())))
    busiest = max(rows, key=lambda s: (s["interactive"] + s["companions"], s["section"]))
    out.append(f"Busiest section: {busiest['section']} ({busiest['kind']}), {busiest['interactive'] + busiest['companions']} people")
    return out, busiest


def check():
    lists = people()
    a, ra = build(SEED, lists)
    b, rb = build(SEED, lists)
    failures = []
    if a != b or ra != rb:
        failures.append("the same seed seats people differently")
    members = [g["member"] for g in a]
    if len(members) != len(ROWS) * SEATS or sorted(m["index"] for m in members) != list(range(len(ROWS) * SEATS)):
        failures.append(f"{len(members)} interactive targets, not 192")
    half = SEAT_PITCH / 2
    for g in a:
        for c in g["companions"]:
            for r in ra:
                if r["row"] == c["row"] and c["arc"] + half > r["from"] and c["arc"] - half < r["to"]:
                    failures.append(f"companion {c['group']}.{c['position']} in the {r['kind']} at seat {r['seat']}")
    # Companions never share a stretch with each other or with an interactive seat.
    for row in range(len(ROWS)):
        spans = []
        for g in a:
            m = g["member"]
            if m["index"] // SEATS == row:
                spans.append((f32(f32(m["index"] % SEATS) * pitch(row)), f"member {m['index']}"))
            for c in g["companions"]:
                if c["row"] == row:
                    spans.append((c["arc"], f"companion {c['group']}.{c['position']}"))
        spans.sort()
        for (x, n0), (y, n1) in zip(spans, spans[1:]):
            if y - x < SEAT_PITCH - 1e-4:
                failures.append(f"ring {row}: {n0} and {n1} overlap")
    # Every group's companions stay inside its own stretch of the ring.
    for g in a:
        p = pitch(g["member"]["index"] // SEATS)
        for c in g["companions"]:
            if abs(c["offset"]) + half > p / 2 - GROUP_GAP + 1e-5:
                failures.append(f"companion {c['group']}.{c['position']} crosses its group's gap")
    # Against Revision 2 (the same plan without chapter 24's repeat pose): every assignment is unchanged, and only the
    # flagged repeats turn further and look toward their member.
    r2, r2_reserved = build(SEED, lists, vary_repeats=False)
    assigned = ("group", "position", "role", "variant", "row", "arc", "offset")
    if r2_reserved != ra or [(g["member"], g["configuration"], g["twoSided"], g["skipped"]) for g in r2] != \
            [(g["member"], g["configuration"], g["twoSided"], g["skipped"]) for g in a]:
        failures.append("the members, groups or reservations differ from Revision 2")
    changed = 0
    for g2, g3 in zip(r2, a):
        if [[c[k] for k in assigned] for c in g2["companions"]] != [[c[k] for k in assigned] for c in g3["companions"]]:
            failures.append(f"group {g3['member']['index']}: a companion's seat, role or artwork differs from Revision 2")
            continue
        for c2, c3 in zip(g2["companions"], g3["companions"]):
            if c3["repeat"]:
                changed += 1
                if c3["yaw"] != c2["yaw"] * 2 or c2["gaze"] != (0.0, 0.0):
                    failures.append(f"companion {c3['group']}.{c3['position']}: the repeat pose is not Revision 2's turn doubled")
            elif (c3["yaw"], c3["gaze"]) != (c2["yaw"], c2["gaze"]):
                failures.append(f"companion {c3['group']}.{c3['position']}: the pose changed without a repeat")
    groups, reserved, rows = a, ra, record(a, ra)
    lines, _ = summary(groups, reserved, rows)
    lines.insert(0, f"L09 against Revision 2: {sum(len(g['companions']) for g in r2)} companions in {len(r2)} groups keep their "
                    f"seat, role and artwork; {changed} side-by-side repeats differ only in turn and gaze")
    missing = [c for c in CONFIGURATIONS if not any(g["configuration"] == c for g in groups)]
    sizes_seen = {len(g["companions"]) + 1 for g in groups}
    lines.insert(0, "L09: the same seed twice gives the same plan; 192 interactive targets; no companion in an aisle or a bay; "
                    "no two people share a stretch; every group inside its own gap" if not failures else "L09 FAILED")
    if missing:
        lines.append("Chapter 06 issue: no group of the mix " + ", ".join(missing))
    lines.append("Group sizes present: " + ", ".join(str(n) for n in sorted(sizes_seen)))
    print("\n".join(lines + ([""] + failures if failures else [""])) + ("All checks passed." if not failures else ""))
    return not failures


# MARK: The terraces drawn with the library's people (L10)

def seat_figure(row, k):
    """StandsParameters.figures: the interactive seat's point on its ring (stadium x, z) and the row floor."""
    r, floor = ROWS[row]
    a = (START_TURNS - k / SEATS) * 2 * math.pi
    return FIELD_CENTRE[0] + r * math.sin(a), floor, FIELD_CENTRE[1] + r * math.cos(a)


def person_frame(x, floor, z, build, yaw=0.0):
    """PersonFrame.seated in scene coordinates (stadium x, y and negated z)."""
    import numpy as np
    import fcfig as F
    fx, fz = FIELD_CENTRE[0] - x, -(FIELD_CENTRE[1] - z)
    n = math.hypot(fx, fz)
    fx, fz = fx / n, fz / n
    if yaw:
        fx, fz = fx * math.cos(yaw) + fz * math.sin(yaw), fz * math.cos(yaw) - fx * math.sin(yaw)
    forward = np.array([fx, 0.0, fz])
    up = np.array([0.0, 1.0, 0.0])
    right = np.array([-fz, 0.0, fx])
    back = -forward
    rest = F.seated(build, "seated", 1.4)
    head = np.array([x, floor + 1.4, -z])
    origin = head - right * rest.head[0] - up * rest.head[1] - back * rest.head[2]
    return origin, right, up, back


def wheelchair_parts(b, sk, footplate):
    """SupportArt.wheelchair in figure-local space (seat surface y = 0), as (name, shape, centre, axes, radii, rgb)."""
    import numpy as np
    frame_c, cushion, tyre = (0.32, 0.36, 0.42), (0.2, 0.42, 0.62), (0.1, 0.1, 0.11)
    I = (np.array([1.0, 0, 0]), np.array([0, 1.0, 0]), np.array([0, 0, 1.0]))
    floor = -sk.seatHeight
    ground = min(-0.48, -0.2)
    deck = max(floor, ground)
    r = 0.3
    out = []
    if deck > floor + 0.005:
        half = (deck - floor) / 2
        out.append(("deck", 1, (0, floor + half, -0.05), I, (0.55, half, 0.62), frame_c))
    out.append(("wheelchair-seat", 0, (0, -0.03, -0.02), I, (0.23, 0.03, 0.22), cushion))
    out.append(("wheelchair-back", 0, (0, 0.22, 0.24), I, (0.23, 0.2, 0.025), cushion))
    axle = (0, deck + r, 0.12)

    def segment(a, c, rad):
        a, c = np.array(a, float), np.array(c, float)
        y = (c - a) / np.linalg.norm(c - a)
        ref = np.array([1.0, 0, 0]) if abs(y[0]) < 0.9 else np.array([0, 0, 1.0])
        x = ref - y * np.dot(ref, y)
        x /= np.linalg.norm(x)
        return ("frame", 1, tuple((a + c) / 2), (x, y, np.cross(x, y)), (rad, np.linalg.norm(c - a) / 2, rad), frame_c)

    for sx in (-1, 1):
        x = sx * 0.3
        out.append(("wheel", 0, (x, axle[1], axle[2]), I, (0.018, r, r), tyre))
        out.append(("hand-rim", 0, (x + sx * 0.03, axle[1], axle[2]), I, (0.008, r * 0.86, r * 0.86), frame_c))
        out.append(("caster", 0, (sx * 0.2, deck + 0.05, -0.32), I, (0.02, 0.05, 0.05), tyre))
        out.append(segment((sx * 0.22, -0.05, -0.2), (sx * 0.2, deck + 0.1, -0.32), 0.014))
        out.append(segment((sx * 0.22, 0.4, 0.26), (sx * 0.22, -0.05, 0.2), 0.014))
        toe = sk.toes[0 if sx < 0 else 1]
        out.append(segment((sx * 0.2, -0.05, -0.2), (sx * 0.16, footplate, toe[2] + 0.1), 0.012))
    toe_z = (sk.toes[0][2] + sk.toes[1][2]) / 2
    out.append(("footplate", 1, (0, footplate - 0.01, toe_z + 0.06), I, (0.18, 0.01, 0.12), frame_c))
    return out


class Seated:
    """One seated person of the plan, posed at rest by the library, in its scene frame."""

    def __init__(self, name, row, x, floor, z, yaw=0.0, wheelchair=False, gaze=(0.0, 0.0), member=None, label=""):
        import fcfig as F
        self.name, self.row, self.member, self.label = name, row, member, label
        self.b, self.look, self.colours = F.figure(name + "-body")
        self.face, self.face_colours = F.faces()
        self.sk = F.seated(self.b, "seated", 1.4)
        self.wheelchair = wheelchair
        if wheelchair:
            import ctypes
            # FieldFigures.supportFeet: the feet on the footplate at SupportArt.wheelchairSeat.
            F.lib().fc_figure_support_feet(ctypes.byref(self.b), 0.48, ctypes.byref(self.sk))
        self.gaze = gaze
        self.origin, self.right, self.up, self.back = person_frame(x, floor, z, self.b, yaw)
        self.seat = (x, floor, z)

    def frame(self):
        import people_study as P
        return P.Frame(tuple(self.origin), right=self.right, up=self.up, back=self.back)

    def lines(self, near=True, grey=False):
        import fcfig as F
        import people_study as P
        keep = None if near else (lambda n: not F.fine_part(n))
        out = P.figure_lines(self.b, self.look, self.colours, self.face, self.face_colours, self.frame(), self.sk, gaze=self.gaze,
                             grey=grey, keep=keep)
        if self.wheelchair:
            footplate = min(self.sk.toes[0][1], self.sk.toes[1][1]) - self.b.foot * self.b.head * 0.4
            fr = self.frame()
            for _, shape, c, axes, radii, rgb in wheelchair_parts(self.b, self.sk, footplate):
                kind = "box" if shape == 1 else "ellipsoid"
                w = [P.unit(fr.dir(a)) for a in axes]
                out.append(f"{kind} {P.fmt(fr.world(P.v(*c)))} {P.fmt(w[0])} {P.fmt(w[1])} {P.fmt(w[2])} {P.fmt(radii)} {P.fmt(rgb)}")
        return out

    def seat_line(self):
        contact = self.sk.seatHeight
        x, floor, z = self.seat
        return f"seat {x:.4f} {floor:.4f} {z:.4f} 0 {contact:.4f} {2 if self.wheelchair else 1}"

    def head(self):
        import numpy as np
        return self.origin + self.up * self.sk.head[1] + self.right * self.sk.head[0] + self.back * self.sk.head[2]


def seated_plan(groups):
    """Everyone the plan seats, members first, as Seated people (companions with their turn and any repeat's gaze)."""
    out = []
    for g in groups:
        m = g["member"]
        row, k = m["index"] // SEATS, m["index"] % SEATS
        x, floor, z = seat_figure(row, k)
        out.append(Seated(m["variant"], row, x, floor, z, wheelchair=m["accommodation"] == "wheelchair", member=m["index"],
                          label=f"fan {m['index']}"))
        for c in g["companions"]:
            cx, cz = seat_point(c["row"], c["arc"])
            out.append(Seated(c["variant"], c["row"], cx, ROWS[c["row"]][1], cz, yaw=c["yaw"], gaze=c.get("gaze", (0.0, 0.0)),
                              label=f"companion {c['group']}.{c['position']}"))
    return out


def bearing_of(x, z):
    a = math.atan2(x - FIELD_CENTRE[0], z - FIELD_CENTRE[1]) / (2 * math.pi)
    return a % 1


def terrace_scene(s, plan, camera, size, near_within=26.0, bearing_window=None, grey=False, eye=None):
    """The venue, the seating mesh fitted to the plan and the plan's people: near ones in full, the rest in their
    distant version (chapter 19), the far crowd tessellated coarsely to keep the render short."""
    import numpy as np
    import review as R
    sc = R.Scene(s, size=size)
    sc.params(R.library_params(s, {"bay.rightward": rightward()}))
    if grey:
        sc.add("grey 1")
    sc.add(camera)
    sc.add("build venue")
    for p in plan:
        sc.add(p.seat_line())
    sc.add("build seating")
    for p in plan:
        if bearing_window is not None:
            b = bearing_of(p.seat[0], p.seat[2])
            lo, hi = bearing_window
            if not ((b - lo) % 1 <= (hi - lo) % 1):
                continue
        near = eye is not None and np.linalg.norm(p.head() - np.array(eye)) < near_within
        sc.add("detail 14 24" if near else "detail 6 10")
        for line in p.lines(near=near, grey=grey):
            sc.add(line)
    sc.add("detail 14 24")
    return sc


def at_bearing(b, r, y):
    """A point at a bearing (turns) and radius about the field centre, in stadium coordinates."""
    return FIELD_CENTRE[0] + r * math.sin(b * 2 * math.pi), y, FIELD_CENTRE[1] + r * math.cos(b * 2 * math.pi)


def persp(eye, target, fov):
    return f"camera persp {eye[0]:.3f} {eye[1]:.3f} {-eye[2]:.3f} {target[0]:.3f} {target[1]:.3f} {-target[2]:.3f} {fov:.3f}"


def crew_camera(member):
    """Cameras.crew at full focus: 6 m out on the fan's line to the field centre, 0.2 m above the head, the target raised
    0.27 m for the thought (the crew close-up, here drawn in 3D)."""
    row, k = member // SEATS, member % SEATS
    x, floor, z = seat_figure(row, k)
    dx, dz = FIELD_CENTRE[0] - x, FIELD_CENTRE[1] - z
    n = math.hypot(dx, dz)
    head = floor + 1.4
    eye = (x + dx / n * 6, head + 0.2, z + dz / n * 6)
    return eye, (x, head + 0.27, z), 16


def seat_bearing(row, seat):
    return (START_TURNS - seat / SEATS) % 1


def sheets(out_dir):
    import cv2
    import review as R
    s = R.survey()
    exe = R.build_renderer()
    groups, reserved = build(SEED, people())
    plan = seated_plan(groups)
    rows = record(groups, reserved)
    _, busiest = summary(groups, reserved, rows)
    work = os.path.join(R.BUILD, "r3-terraces")
    tiles = []

    def shot(name, eye, target, fov, title, sub, size=(620, 400), window=None):
        sc = terrace_scene(s, plan, persp(eye, target, fov), size, eye=(eye[0], eye[1], -eye[2]), near_within=30,
                           bearing_window=window)
        img = R.render(exe, sc, name, work)
        return R.label(img, title, sub)

    def biggest_group(row, seats):
        best = max((g for g in groups if g["member"]["index"] // SEATS == row and g["member"]["index"] % SEATS in seats),
                   key=lambda g: (len(g["companions"]), -g["member"]["index"]))
        return best["member"]["index"]

    subjects = []
    b_row, b_first = busiest["row"], busiest["first"]
    subjects.append(("busiest", f"busiest section: {busiest['section']} ({busiest['kind']})", b_row,
                     seat_bearing(b_row, b_first + 3.5), biggest_group(b_row, range(b_first, b_first + 8))))
    subjects.append(("garden", "garden: seats 20-24 in every ring (lower ring shown close)", 0, seat_bearing(0, 22),
                     biggest_group(0, range(20, 25))))
    subjects.append(("bay", "wheelchair bay: ring 0, seat 6", 0, seat_bearing(0, 6), 6))
    for tag, title, row, b, member in subjects:
        ring = ROWS[row]
        across_fov = 22 if tag != "bay" else 12
        tiles.append([
            shot(f"{tag}-across", at_bearing((b + 0.5) % 1, 40, 7.0), at_bearing(b, ring[0] - 1, ring[1] + 1.4), across_fov,
                 f"{title}: across the field", "inspection camera from the far side (development only)", window=((b - 0.2) % 1, (b + 0.2) % 1)),
            shot(f"{tag}-cart", at_bearing((b - 0.035) % 1, 50, 3.2), at_bearing(b, ring[0] - 2, ring[1] + 1.0), 48,
                 f"{title}: from the cart", "from the route at the cart's eye height (development camera)", window=((b - 0.15) % 1, (b + 0.12) % 1)),
            shot(f"{tag}-portrait", *crew_camera(member), f"{title}: in a portrait", f"fan {member} framed as Cameras.crew (3D)",
                 size=(480, 270), window=((b - 0.05) % 1, (b + 0.05) % 1)),
        ])
    os.makedirs(out_dir, exist_ok=True)
    path = R.sheet_rows(tiles, "L10: the busiest section, the garden and the wheelchair bay from three distances",
                        os.path.join(out_dir, "terraces.jpg"))
    return path


def trail_check():
    """At every interactive target the thought trail starts on that person: in the crew close-up its anchor (the crown
    plus FigureAnchoring.thoughtGap) lies above the featured person's own head, and no other head in the picture comes
    nearer to it than a third of the way across the frame's half width."""
    import numpy as np
    groups, _ = build(SEED, people())
    plan = seated_plan(groups)
    heads = [(p.member, p.head(), p) for p in plan]
    worst = (1e9, None)
    for g in groups:
        m = g["member"]["index"]
        eye, target, fov = crew_camera(m)
        e = np.array([eye[0], eye[1], -eye[2]])
        t = np.array([target[0], target[1], -target[2]])
        f = (t - e) / np.linalg.norm(t - e)
        right = np.cross(f, [0, 1, 0]); right /= np.linalg.norm(right)
        up = np.cross(right, f)
        tan_half = math.tan(math.radians(fov) / 2)
        aspect = 480 / 270

        def project(q):
            d = q - e
            z = d @ f
            return np.array([(d @ right) / (z * tan_half * aspect), (d @ up) / (z * tan_half)]) if z > 0.1 else None

        own = next(p for i, h, p in heads if i == m)
        crown = own.head() + own.up * (own.b.head * 0.55 + 0.05)
        a = project(crown)
        nearest = 1e9
        for i, h, p in heads:
            if p is own:
                continue
            q = project(h + p.up * p.b.head * 0.55)
            if q is None or abs(q[0]) > 1.2 or abs(q[1]) > 1.2:
                continue
            nearest = min(nearest, float(np.hypot(*(q - a))))
        if nearest < worst[0]:
            worst = (nearest, m)
    return worst


def main():
    args = sys.argv[1:]
    if not args:
        print(__doc__)
        return 2
    if args[0] == "record":
        out = args[args.index("--out") + 1] if "--out" in args else os.path.join(STADIUM, "Records", "R3")
        groups, reserved, rows = write_record(out)
        lines, _ = summary(groups, reserved, rows)
        print("\n".join(lines))
        return 0
    if args[0] == "check":
        ok = check()
        d, who = trail_check()
        print(f"L10: every target's thought trail starts on its own head; the nearest other head lies {d:.2f} half-widths from "
              f"the trail's anchor (fan {who}), against a limit of 0.33")
        return 0 if ok and d > 0.33 else 1
    if args[0] == "sheets":
        out = args[args.index("--out") + 1] if "--out" in args else os.path.join(STADIUM, "Records", "Field", "reviews", "r3-people")
        print(sheets(out))
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main())
