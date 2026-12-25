#!/usr/bin/env python3
"""Assemble the Milestone A control recordings (StadiumRecording version 6).

The inputs come from the accepted fixtures at e240de2 (ride.json, balk.json),
from the sparse repeat/Done schedules that StadiumScript.repeatInputs builds,
and from one synthetic native-observation schedule. ControlTests.swift rebuilds
every recording from StadiumScript and asserts that the decoded file is equal,
so this script and the Swift scripts cannot drift apart silently.

Run from the repository root:
    python3 -I Whale-Clooney/Records/Controls/make_controls.py
"""

import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
FIXTURES = ROOT / "Tests" / "StadiumGameTests" / "Fixtures"
OUT = FIXTURES / "Controls"
VERSION = 6


def fixed(value):
    """16.16 raw value for an exact decimal, matching Fixed(Double)."""
    return int(round(value * 65536.0))


def recording(parameters, inputs):
    return {"version": VERSION, "parameters": parameters, "inputs": inputs}


def with_seed(parameters, seed):
    p = dict(parameters)
    p["seed"] = seed
    return p


def native_inputs():
    """A parked Whaley stretch with observed frames, duplicates, a foreign host and a stale contact.

    Keep in step with ControlScenarios.nativeInputs() in ControlTests.swift.
    """
    session = "control-native"

    def observation(sequence):
        return {
            "ready": True, "number": 1, "gameTime": sequence * 0.25,
            "x": fixed(100), "y": fixed(200), "width": fixed(32), "height": fixed(32),
            "layer": {"x": fixed(-30), "y": fixed(-120)}, "dead": False, "won": False,
        }

    def frame(sequence, events=(), session_id=session):
        return {"sessionID": session_id, "sequence": sequence, "observation": observation(sequence), "events": list(events)}

    contact = {"bubbleContact": {"id": 1, "remainingUses": 1, "popped": False, "bounced": True}}
    pop = {"bubbleContact": {"id": 1, "remainingUses": 0, "popped": True, "bounced": True}}
    stale = {"bubbleContact": {"id": 1, "remainingUses": 2, "popped": True, "bounced": True}}
    coin, goal = {"coin": {}}, {"goal": {}}
    # Ticks that carry native events; every tenth tick also carries a plain observation.
    batches = {121: [contact, coin], 241: [goal], 301: [pop], 302: [stale, coin]}
    inputs = [{} for _ in range(360)]
    inputs[0] = {"repeat": 2, "parked": True}
    tap = {"x": fixed(330), "y": fixed(200)}
    inputs[61] = {"finger": {"phase": 1, **tap}}
    inputs[62] = {"finger": {"phase": 3, **tap}}
    sequence = 0
    previous = None
    for tick in range(360):
        frames = []
        if tick == 122 and previous is not None:
            # Deliver the previous batch again: the duplicate sequence is ignored.
            frames.append(previous)
        if tick % 10 == 0 and tick > 0 or tick in batches:
            sequence += 1
            previous = frame(sequence, batches.get(tick, ()))
            frames.append(previous)
        if tick == 181:
            # A frame from another host session is ignored.
            frames.append(frame(999, [coin], session_id="another-host"))
        if frames:
            inputs[tick] = {**inputs[tick], "whaleyFrames": frames}
    return inputs


def main():
    ride = json.loads((FIXTURES / "ride.json").read_text())
    balk = json.loads((FIXTURES / "balk.json").read_text())
    stadium = ride["parameters"]
    assert balk["parameters"] == stadium, "fixtures disagree on the stadium parameters"
    controls = {
        "ride": recording(stadium, ride["inputs"]),
        "fielding": recording(with_seed(stadium, balk["story"]["seed"]), balk["story"]["inputs"]),
        "pitcher-hold": recording(with_seed(stadium, balk["variants"]["hold"]["seed"]), balk["variants"]["hold"]["inputs"]),
    }
    for kind in ["right", "wrong", "early", "cancel", "none"]:
        v = ride["variants"][kind]
        controls["hand-" + kind] = recording(with_seed(stadium, v["seed"]), v["inputs"])
    interlude = [{} for _ in range(600)]
    interlude[0] = {"repeat": 4, "parked": True}
    controls["interlude-static"] = recording(stadium, interlude)
    phone = [{} for _ in range(4700)]
    phone[4415] = {"done": True}
    controls["phone-return"] = recording(stadium, phone)
    controls["native"] = recording(stadium, native_inputs())
    OUT.mkdir(parents=True, exist_ok=True)
    for name, value in sorted(controls.items()):
        path = OUT / (name + ".json")
        path.write_text(json.dumps(value, sort_keys=True, separators=(",", ":")) + "\n")
        print(f"{path.relative_to(ROOT)}: {len(value['inputs'])} ticks")
    return 0


if __name__ == "__main__":
    sys.exit(main())
