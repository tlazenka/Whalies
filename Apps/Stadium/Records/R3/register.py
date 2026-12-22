#!/usr/bin/env python3
"""Revision 3's release register (chapter 33): every line of the three acceptance registers in one table of 86 case IDs,
with chapter 33's run, observation and disposition fields.

The three registers stay the sources: Revision 1's acceptance.csv (A01 to E06), Revision 2's R2/acceptance.csv (F01 to
K05) and Revision 3's R3/acceptance.csv (L01 to N14). This script only gathers them, so a line is corrected where it was
recorded and the register written again. A field no register records stays empty: the operating system is filled in
only for the implementation workspace's Linux lines, and a failing line's owner, remedy and decision come from the
design decision that disposed of it. Revision 3's cases give the exercise and the expected result in one text, kept
under `exercise`. Usage:

    python3 -I Apps/Stadium/Records/R3/register.py           # writes register.csv and prints the summary
    python3 -I Apps/Stadium/Records/R3/register.py --check   # exit status 1 if register.csv is out of date

Exit status 0 otherwise; 2 if the registers do not hold exactly the 86 case IDs.
"""

import csv
import io
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RECORDS = os.path.dirname(HERE)
OUTPUT = os.path.join(HERE, "register.csv")
SOURCES = [("R1", "acceptance.csv"), ("R2", "R2/acceptance.csv"), ("R3", "R3/acceptance.csv")]
EXPECTED = {"R1": 29, "R2": 23, "R3": 34}
FIELDS = ["revision", "case_id", "linked_cases", "build", "package_revision", "device", "os", "view_profile",
          "recording_or_seed", "tick", "exercise", "expected", "observed", "evidence_id", "first_differing_tick", "owner",
          "proposed_remedy", "status", "decision", "decision_date", "source"]
# Who owns a failing line, its remedy and any decision about it, by case (design-decisions.csv). Nothing else is filled in.
DECISIONS = {
    "N02": {"owner": "Project owner",
            "proposed_remedy": "Observe the ball against the glazing on the supported devices; only if it is lost there, let "
                               "the ball keep its own colour in shade (DD-R3-38).",
            "decision": "Project owner: an accepted Revision 3 exception, unchanged until observed on devices (DD-R3-38)",
            "decision_date": "2026-12-19"},
    "N14": {"owner": "Implementer",
            "proposed_remedy": "Drop distant.ridgeRadius from the Field shell recipe (the library's default is the same 820 m) and "
                               "run the app's checks in audit_packages.py (DD-R3-50); launch again to confirm.",
            "decision": "", "decision_date": ""},
}


def lines():
    out = []
    for revision, name in SOURCES:
        with open(os.path.join(RECORDS, name), newline="", encoding="utf-8") as f:
            for r in csv.DictReader(f):
                line = dict.fromkeys(FIELDS, "")
                device = r.get("device", "")
                line.update(revision=revision, case_id=r["case_id"], build=r.get("build", ""),
                            package_revision=r.get("package_revision", ""), device=device,
                            os="Linux" if "Linux" in device else "", view_profile=r.get("view_profile", ""),
                            recording_or_seed=r.get("recording_or_seed", ""), observed=r.get("observed", ""),
                            evidence_id=r.get("evidence_id", ""), status=r.get("status", ""), source=name)
                if revision == "R3":
                    line.update(linked_cases=r.get("linked_cases", ""), exercise=r.get("case", ""))
                else:
                    line.update(linked_cases=r.get("linked_r1_cases", ""), exercise=r.get("exercise", ""),
                                expected=r.get("expected", ""))
                if line["status"] == "Fail" and line["case_id"] in DECISIONS:
                    line.update(DECISIONS[line["case_id"]])
                out.append(line)
    return out


def text(rows):
    buffer = io.StringIO()
    writer = csv.DictWriter(buffer, fieldnames=FIELDS, lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
    return buffer.getvalue()


def summary(rows):
    cases = {}
    for r in rows:
        cases.setdefault((r["revision"], r["case_id"]), []).append(r["status"])
    report = []
    total = len({c for _, c in cases})
    report.append(f"{total} case IDs in {len(rows)} lines")
    for revision, _ in SOURCES:
        ids = sorted(c for rev, c in cases if rev == revision)
        report.append(f"  {revision}: {len(ids)} cases, {ids[0]} to {ids[-1]}")
    passed = sorted(c for (_, c), s in cases.items() if any(x.startswith("Pass") for x in s))
    failed = sorted(c for (_, c), s in cases.items() if "Fail" in s)
    blocked = sorted(c for (_, c), s in cases.items() if "Blocked" in s)
    unrun = sorted(c for (_, c), s in cases.items() if all(x == "Not run" for x in s))
    still = sorted(c for (_, c), s in cases.items() if any(x == "Not run" for x in s))
    report.append(f"  with a passing line: {len(passed)}")
    report.append(f"  with a failing line: {len(failed)} ({', '.join(failed) or 'none'})")
    report.append(f"  with a blocked line: {len(blocked)} ({', '.join(blocked) or 'none'})")
    report.append(f"  with every line Not run: {len(unrun)}")
    report.append(f"  with a line still open (Not run): {len(still)}")
    counts = {}
    for r in rows:
        counts[r["status"]] = counts.get(r["status"], 0) + 1
    report.append("  lines by status: " + "; ".join(f"{k} {v}" for k, v in sorted(counts.items())))
    return report, cases


def main():
    rows = lines()
    report, cases = summary(rows)
    for revision, _ in SOURCES:
        found = len([1 for rev, _ in cases if rev == revision])
        if found != EXPECTED[revision]:
            print(f"{revision} holds {found} case IDs, not {EXPECTED[revision]}", file=sys.stderr)
            return 2
    if len({c for _, c in cases}) != sum(EXPECTED.values()):
        print("the registers do not hold 86 distinct case IDs", file=sys.stderr)
        return 2
    content = text(rows)
    if "--check" in sys.argv[1:]:
        with open(OUTPUT, encoding="utf-8") as f:
            current = f.read()
        print("\n".join(report))
        if current != content:
            print("register.csv is out of date: run register.py", file=sys.stderr)
            return 1
        return 0
    with open(OUTPUT, "w", encoding="utf-8", newline="") as f:
        f.write(content)
    print("\n".join(report))
    return 0


if __name__ == "__main__":
    sys.exit(main())
