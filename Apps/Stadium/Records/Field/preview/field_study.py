#!/usr/bin/env python3
"""Revision 3, milestone 3: the field bound to the play (chapter 25), drawn from the library's figures.

    python3 -I field_study.py check                  the chapter 25 rules on constructed plays, printed
    python3 -I field_study.py SHEET --out DIR        one sheet: pitcher, plate, catch, field or expressions; "all" makes
                                                     every sheet

A Python reading of FieldCast (state, catchState, depiction, ballPosition) in StadiumKit, fed constructed plays built from
the core's accepted rules: the toss path of PitcherParameters.tossPoint, the fielders and runner spots of Pitcher.swift
and the catch range of withinSteps. Figures are the library's (fcfig: the C the app links), posed by the library's rig.
Nothing here simulates the game: every play is a state the core can reach, named in the sheet.
"""

import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fcfig as F  # noqa: E402
import people_study as P  # noqa: E402
import garment_study as G  # noqa: E402
import review as R  # noqa: E402

v, fmt, unit = P.v, P.fmt, P.unit

# StadiumGame/Pitcher.swift and Ride.swift (accepted values).
RUBBER = (0.0, 0.25, 18.44)
GLOVE = (0.25, 1.1, 0.0)
TOSS_HEIGHT, TOSS_AIR, TOSS_HELD = 0.8, 48, 24
FIELD_RANGE, FIELD_HEIGHT = 4.0, 3.0
RESULT_SHOWN, CREW_AFTER_CALL, CALL_DELAY = 240, 60, 15
FIELDERS = [("catcher", "atPlate", 0.0, -1.5), ("batter", "atPlate", -0.9, -0.4), ("umpire", "atPlate", 0.0, -2.6),
            ("first baseman", "atBase", 18.9, 18.6), ("second baseman", "atBase", 6.0, 33.0), ("shortstop", "atBase", -6.0, 33.0),
            ("third baseman", "atBase", -18.9, 18.6), ("left fielder", "outfield", -30.0, 85.0), ("center fielder", "outfield", 0.0, 102.0),
            ("right fielder", "outfield", 30.0, 85.0)]
RUNNER_SPOTS = [(18.0, 20.8), (-1.4, 37.4), (-17.9, 18.0)]
BALKS = {"unoccupiedBase", "illegalPitch", "noBall", "dropped"}

# FieldCast (chapter 25).
REACT_TICKS = 90
HEADINGS = 16
TOSS_BIN, FOLLOW_BIN, FOLLOW_TICKS = 4, 5, 30
LUNGE_TICKS, RECOVERY_BINS, RECOVERY_BIN = 6, 6, 3
REACH_BIN, LOW_GLOVE, LEAP_MAX, GROUND_CROUCH = 0.1, 0.12, 0.6, 1.7
OFFICIAL_LEAN = -0.3
BAT_UNIT = 0.84 / 181.5


def scene(x, y, z):
    """SceneMapping.scene: stadium (x, y, z) to scene (x, y, -z)."""
    return v(x, y, -z)


def smoothstep(k):
    k = min(1.0, max(0.0, k))
    return k * k * (3 - 2 * k)


def toward(a, b):
    d = v(*b) - v(*a)
    d[1] = 0
    n = np.linalg.norm(d)
    return d / n if n > 1e-4 else v(0, 0, -1)


def heading(vec):
    a = math.atan2(vec[0], -vec[2])
    step = 2 * math.pi / HEADINGS
    return int(round(a / step)) % HEADINGS


def facing(h):
    a = h * 2 * math.pi / HEADINGS
    return v(math.sin(a), 0, -math.cos(a))


class Athlete:
    def __init__(self, name, role, body, ground, face, crouch, base=None):
        self.name, self.role, self.body, self.ground, self.facing, self.crouch, self.base = name, role, body, v(*ground), face, crouch, base
        self.b, self.look, self.colours = F.figure(body)


def cast():
    """FieldCast.cast: the pitcher, the ten Fielder.all figures and the three runners, in that order."""
    out = []
    plate = scene(0, 0, 0)
    mound = scene(RUBBER[0], 0, RUBBER[2])
    out.append(Athlete("pitcher", "pitcher", "f-pitcher-body", mound + v(0, RUBBER[1], 0), toward(mound, plate), 0.0))
    for name, who, x, z in FIELDERS:
        at = scene(x, 0, z)
        if name == "catcher":
            out.append(Athlete(name, "catcher", "f-catcher-body", at, toward(at, mound), 0.95))
        elif name == "batter":
            out.append(Athlete(name, "batter", "f-batter-body", at, toward(at, scene(0, 0, -0.4) + v(1, 0, 0)), 0.15))
        elif name == "umpire":
            out.append(Athlete(name, "official", "f-official-body", at, toward(at, mound), 0.35))
        else:
            role = "outfielder" if who == "outfield" else "infielder"
            out.append(Athlete(name, role, f"f-{role}-body", at, toward(at, plate), 0.08 if who == "outfield" else 0.22))
    for k, (x, z) in enumerate(RUNNER_SPOTS):
        at = scene(x, 0, z)
        out.append(Athlete(f"runner on {['first', 'second', 'third'][k]}", "runner", "f-runner-body", at, toward(at, mound), 0.25, base=k))
    return out


def home_side(role):
    return role in ("pitcher", "catcher", "infielder", "outfielder")


class Play:
    """The part of a snapshot the field reads: the ball, the toss, the throw in play, the last call and the bases."""

    def __init__(self, tick, ball_state, ball, toss_start=0, since=0, throw=None, call=None, runners=(0,)):
        self.tick, self.ball_state, self.ball, self.toss_start, self.since = tick, ball_state, v(*ball), toss_start, since
        self.throw = throw          # (who, by, ended) or None
        self.call = call            # (outcome, tick) or None
        self.runners = set(runners)


def toss_point(t, toss_start):
    """PitcherParameters.tossPoint in scene coordinates."""
    k = (t - toss_start) % (TOSS_AIR + TOSS_HELD)
    y = GLOVE[1]
    if k < TOSS_AIR:
        tau = k / TOSS_AIR
        y += 4 * TOSS_HEIGHT * tau * (1 - tau)
    return scene(RUBBER[0] - GLOVE[0], RUBBER[1] + y, RUBBER[2] - GLOVE[2])


def selected(athletes, play):
    if play.throw is None or play.ball_state not in ("settled", "dead"):
        return None
    who, by, ended = play.throw
    if ended < 0 or play.tick < ended:
        return None
    if who in ("atPlate", "atBase", "outfield"):
        name = FIELDERS[by][0]
    elif who == "pitcherHimself":
        name = "pitcher"
    else:
        return None
    for i, a in enumerate(athletes):
        if a.name == name:
            return i, ended
    return None


def fielding(athletes, play):
    """FieldCast.fielding: the selected athlete when he carries a glove."""
    pick = selected(athletes, play)
    if pick and athletes[pick[0]].role not in ("batter", "official", "runner"):
        return pick
    return None


def signal(athletes, i, play):
    a = athletes[i]
    call = play.call if play.call and play.tick >= play.call[1] else None
    since = play.tick - play.call[1] if call else 0
    if a.role == "pitcher" and call and call[0] in BALKS and since < RESULT_SHOWN:
        return "exasperated"
    if play.ball_state == "flying":
        return "alarmed"
    if call and call[0] not in BALKS and since < CREW_AFTER_CALL and home_side(a.role):
        return "happy"
    return "pensive"


def tenth(x):
    return round(max(-1.0, min(1.0, x)) * 10) / 10


def gaze_to(ground, face, point):
    flat = v(point[0] - ground[0], 0, point[2] - ground[2])
    far = max(1.0, float(np.linalg.norm(flat)))
    up = point[1] - (ground[1] + 1.6)
    right = np.cross(face, v(0, 1, 0))
    across = math.atan2(float(np.dot(flat, right)), float(np.dot(flat, face)))
    return (tenth(across / (math.pi / 4)), tenth(up / far * 2))


def glove_top(a):
    b = a.b
    return (b.foot + b.shin + b.thigh + b.torso * 0.9) * b.head + (b.upperArm + b.forearm) * b.head * 0.72


def catch_reach(a, height):
    return int(math.floor(min(glove_top(a), max(LOW_GLOVE, height)) / REACH_BIN))


def reach_point(a, reach):
    b = a.b
    y = max(WORLD_BALL, reach * REACH_BIN)
    side = -(b.shoulders * b.width * b.head / 2 + 0.06)
    if y < 0.9:
        return v(side * 0.8, y, -0.55), max(a.crouch, GROUND_CROUCH)
    return v(side, y, -0.25 if y > glove_top(a) - 0.25 else -0.45), min(a.crouch, 0.2)


def lunge_offset(a, h, reach, point):
    local, _ = reach_point(a, reach)
    fwd, up = facing(h), v(0, 1, 0)
    right = np.cross(fwd, up)
    at = a.ground + right * local[0] + up * local[1] - fwd * local[2]
    off = v(*point) - at
    # FieldCast.lungeOffset: the step lands on the drawn ground; a high ball adds the leap.
    drop = ground_height(a.ground + v(off[0], 0, off[2])) - a.ground[1]
    off[1] = max(0.0, min(LEAP_MAX, off[1] - drop)) + drop
    return off


def ground_height(p):
    """FieldCast.groundHeight: the library's drawn ground under a scene point."""
    return float(F.field_ground(float(p[0]), float(-p[2]), RUBBER[2], RUBBER[1]))


def on_ground(p):
    """FieldCast.onGround: the drawn ball rests on the drawn ground."""
    return v(p[0], max(float(p[1]), ground_height(p) + WORLD_BALL), p[2])


def state(athletes, i, play):
    """FieldCast.state: (pose, signal, heading, gaze, action, offset)."""
    a = athletes[i]
    sig = signal(athletes, i, play)
    rest = heading(a.facing)
    call = play.call if play.call and play.tick >= play.call[1] else None
    since = play.tick - play.call[1] if call else 0
    pick = fielding(athletes, play)
    caught = catch_state(a, play, play.tick - pick[1], sig) if pick and pick[0] == i else None
    balk = a.role == "pitcher" and call and call[0] in BALKS and since < min(RESULT_SHOWN, REACT_TICKS)
    covered = call and call[0] not in BALKS and since < min(CREW_AFTER_CALL, REACT_TICKS) and home_side(a.role)
    if balk or covered:
        # A reaction outranks the catch: the fielder keeps his step's place and facing, the ball in his glove.
        return ("react", sig, caught[2] if caught else rest, (0.0, 0.0), ("none",), caught[5] if caught else v(0, 0, 0))
    if caught:
        return caught
    if a.role == "pitcher":
        if play.ball_state == "tossing":
            k = (play.tick - play.toss_start) % (TOSS_AIR + TOSS_HELD)
            return ("stance", sig, rest, (0.0, -0.2), ("toss", k // TOSS_BIN), v(0, 0, 0))
        if play.ball_state == "captured":
            return ("stance", sig, rest, (0.0, 0.0), ("set",), v(0, 0, 0))
        if play.ball_state == "flying" and play.tick - play.since < FOLLOW_TICKS:
            return ("stance", sig, rest, (0.0, 0.0), ("followThrough", max(0, play.tick - play.since) // FOLLOW_BIN), v(0, 0, 0))
    live = play.ball_state in ("flying", "tossing", "captured")
    if live and a.role != "runner":
        g = gaze_to(a.ground, a.facing if a.role == "batter" else toward(a.ground, play.ball), play.ball)
        if a.role == "batter":
            return ("stance", sig, rest, g, ("none",), v(0, 0, 0))
        # The catcher keeps his target and the official his offset stance while they follow the ball.
        pose = "stance" if a.role in ("catcher", "official") else "track"
        return (pose, sig, heading(toward(a.ground, play.ball)), g, ("none",), v(0, 0, 0))
    return ("stance", sig, rest, (0.0, 0.0), ("none",), v(0, 0, 0))


def catch_state(a, play, age, sig):
    point = on_ground(play.ball)
    h = heading(toward(a.ground, point))
    recovered = LUNGE_TICKS + RECOVERY_BINS * RECOVERY_BIN
    if age >= recovered:
        return ("stance", sig, h, (0.0, 0.0), ("holding",), v(0, 0, 0))
    reach = catch_reach(a, point[1] - ground_height(point))
    full = lunge_offset(a, h, reach, point)
    if age < LUNGE_TICKS:
        return ("track", sig, h, (0.0, 0.2), ("catching", reach, 0), full)
    phase = min(RECOVERY_BINS, 1 + (age - LUNGE_TICKS) // RECOVERY_BIN)
    back = smoothstep(phase / RECOVERY_BINS)
    return ("track", sig, h, (0.0, 0.0), ("catching", reach, phase), full * (1 - back))


def toss_palm(a, k):
    """FieldCast.tossPalm: the palm cups the held ball's lower outer side on its surface, rising through the upper toss."""
    ball = v(GLOVE[0], GLOVE[1], -GLOVE[2])
    cup = ball + v(0.42, -0.91, 0) * WORLD_BALL
    if k >= TOSS_AIR:
        return cup
    tau = k / TOSS_AIR
    return cup + v(0, 0.25 * math.sin(math.pi * tau), -0.05 * math.sin(math.pi * tau))


def follow_palm(a, u):
    """FieldCast.followPalm: from the set forward and up over the throwing shoulder, nearly straight, then across."""
    b = a.b
    h = b.head
    shoulder = v(*F.standing(b, "stance", a.crouch).shoulders[1])
    start = toss_palm(a, TOSS_AIR) - shoulder
    reach = (0.97 * (b.upperArm + b.forearm) + 0.08) * h
    over = unit(v(0, 0.7, -0.7))
    across = unit(v(-0.3 * b.shoulders * b.width * h, (b.foot + b.shin) * h * 1.4, -0.45) - shoulder)
    if u < 0.5:
        k = u * 2
        out = np.linalg.norm(start) + (reach - np.linalg.norm(start)) * smoothstep(k)
        return shoulder + unit(unit(start) * (1 - k) + over * k) * out
    k = (u - 0.5) * 2
    return shoulder + unit(over * (1 - k) + across * k) * reach


def palm_of(a, sk, side):
    _, y, _ = along(sk.elbows[side], sk.hands[side])
    return v(*sk.hands[side]) + y * (0.08 * a.b.head)


def palmed(a, pose, crouch, left, want):
    """FieldCast.palmed: the right wrist target that puts the palm's centre on `want`."""
    t = v(*want)
    for _ in range(2):
        sk = F.standing(a.b, pose, crouch, hands=F.targets(left=left, right=tuple(t)))
        t = t + (v(*want) - palm_of(a, sk, 1))
    return tuple(t)


def hold_point(a):
    b = a.b
    return v(-0.12, (b.foot + b.shin + b.thigh + b.torso * 0.55) * b.head, -0.42)


def catcher_target(a):
    sk = F.standing(a.b, "stance", a.crouch)
    hip, neck = v(*sk.hip), v(*sk.neck)
    return hip + (neck - hip) * 0.55 + v(-0.05, 0.1, -0.3)


def along(a, b):
    """FigureConstruction.along (the library's along_axes): y from a to b, x near the person's right."""
    y = unit(v(*b) - v(*a))
    ref = v(1, 0, 0) if abs(y[0]) < 0.9 else v(0, 0, 1)
    x = unit(ref - y * float(np.dot(ref, y)))
    return x, y, np.cross(x, y)


WORLD_BALL = 0.12


def glove_frame(x, y, z):
    """FieldCast.gloveFrame: half a turn about the hand when the pocket would open toward the wearer."""
    return (-x, y, -z) if z[2] > 0 else (x, y, z)


def pocket(a, sk):
    """FieldCast.pocket: the world ball resting on the pocket, 18 glove units along, 6.2 out plus its radius."""
    x, y, z = glove_frame(*along(sk.elbows[0], sk.hands[0]))
    u = 0.4 * a.b.head / 43
    return v(*sk.hands[0]) + y * (18 * u) + z * (6.2 * u + WORLD_BALL)


def pocketed(a, pose, crouch, left, right):
    """FieldCast.pocketed: correct the left wrist twice by the pocket's miss."""
    want = v(*left)
    t = v(*left)
    for _ in range(2):
        sk = F.standing(a.b, pose, crouch, hands=F.targets(left=tuple(t), right=right))
        t = t + (want - pocket(a, sk))
    return tuple(t)


def depiction(a, st, lean=True, glove_up=True):
    """FieldCast.depiction's skeleton (its targets, crouch and lean); `lean` and `glove_up` off give Revision 2's plate."""
    pose, sig, h, gaze, action, offset = st
    b = a.b
    left = right = None
    if a.role == "batter":
        t = G.bat_targets(b, pose, a.crouch)
        left, right = tuple(t.at[0]), tuple(t.at[1])
    crouch = a.crouch
    kind = action[0]
    if kind == "toss":
        right = palmed(a, pose, crouch, left, toss_palm(a, action[1] * TOSS_BIN + TOSS_BIN // 2))
    elif kind == "set":
        right = palmed(a, pose, crouch, left, toss_palm(a, TOSS_AIR))
    elif kind == "followThrough":
        u = min(1.0, (action[1] + 0.5) * FOLLOW_BIN / FOLLOW_TICKS)
        right = palmed(a, pose, crouch, left, follow_palm(a, u))
    elif kind == "catching":
        meet, mc = reach_point(a, action[1])
        hold = hold_point(a)
        k = smoothstep(action[2] / RECOVERY_BINS)
        left = tuple(meet + (hold - meet) * k)
        crouch = mc + (a.crouch - mc) * k
        left = pocketed(a, pose, crouch, left, right)
    elif kind == "holding":
        left = pocketed(a, pose, crouch, tuple(hold_point(a)), right)
    elif a.role == "catcher" and pose == "stance" and glove_up:
        left = tuple(catcher_target(a))
    side = OFFICIAL_LEAN if a.role == "official" and lean else 0.0
    hands = F.targets(left=left, right=right) if (left is not None or right is not None) else None
    return F.standing(b, pose, crouch, hands=hands, side=side)


def frame(a, st):
    h, offset = st[2], st[5]
    fwd = facing(h)
    up = v(0, 1, 0)
    return P.Frame(a.ground + offset, right=np.cross(fwd, up), up=up, back=-fwd)


def glove_ball(a, sk):
    return pocket(a, sk)


def ball_position(athletes, play):
    """FieldCast.ballPosition: the core's ball, riding in the selected glove after a catch."""
    core = on_ground(play.ball)
    pick = fielding(athletes, play)
    if not pick:
        return core
    i, at = pick
    a = athletes[i]
    st = state(athletes, i, play)
    sk = depiction(a, st)
    world = frame(a, st).world(glove_ball(a, sk))
    join = min(1.0, (play.tick - at) / LUNGE_TICKS)
    return core + (world - core) * join


# MARK: Drawing

FACE, FACE_COLOURS = None, None


def faces():
    global FACE, FACE_COLOURS
    if FACE is None:
        FACE, FACE_COLOURS = F.faces()
    return FACE, FACE_COLOURS


def athlete_lines(a, st, lean=True, glove_up=True, grey=False, live=False):
    if not glove_up and live and a.role in ("catcher", "official") and st[0] == "stance":
        # Revision 2 tracked a live ball with both arms forward at the chest.
        st = ("track",) + tuple(st[1:])
    sk = depiction(a, st, lean, glove_up)
    fr = frame(a, st)
    face, fc = faces()
    lines = P.figure_lines(a.b, a.look, a.colours, face, fc, fr, sk, signal=st[1], gaze=st[3], grey=grey)
    lines += G.equipment_lines(a.body, a.b, a.look, face, sk, fr, grey, flip=glove_up)
    return lines


def ball_lines(at):
    return G.placed(G.prop("ball"), "field-ball", v(*at), v(1, 0, 0), v(0, 1, 0), v(0, 0, 1), P.Frame((0, 0, 0)))


def field_lines(athletes, play, only=None, lean=True, glove_up=True, ball=True):
    lines = []
    for i, a in enumerate(athletes):
        if only is not None and a.name not in only:
            continue
        if a.base is not None and a.base not in play.runners:
            continue
        lines += athlete_lines(a, state(athletes, i, play), lean, glove_up, live=play.ball_state in ("flying", "tossing", "captured"))
    if ball:
        lines += ball_lines(ball_position(athletes, play))
    return lines


VENUE = None


def ground_lines():
    """The venue the app builds (its field, mound and plate), with the accepted values the app passes to the library."""
    global VENUE
    if VENUE is None:
        VENUE = [f"param {k} {val}" for k, val in R.library_params(R.survey()).items()] + ["build venue"]
    return list(VENUE)


def shoot(exe, size, camera, lines, name, outdir, label=None, sub=None):
    img = P.render(exe, P.studio(size, camera, lines, floor=-40.0, ss=2), "".join(ch if ch.isalnum() or ch in "-_" else "-" for ch in name), outdir)
    return R.label(img, label, sub) if label else img


def persp(eye, target, fov):
    return f"camera persp {fmt(v(*eye))} {fmt(v(*target))} {fov:.3f}"


# MARK: Sheets

def sheet_pitcher(exe, outdir):
    athletes = cast()
    pitcher = [a for a in athletes if a.name == "pitcher"][0]
    mound = pitcher.ground
    side_cam = persp(mound + v(-3.6, 1.0, 0.0), mound + v(0, 1.2, 0), 30)
    front_cam = persp(mound + v(0.4, 1.2, 4.2), mound + v(0, 1.25, 0), 30)
    frames = [("held: the ball presented in the hand", 60, "tossing", 0), ("toss begins", 4, "tossing", 0),
              ("rising: the hand follows into the upper toss", 12, "tossing", 0), ("top of the toss", 24, "tossing", 0),
              ("falling", 36, "tossing", 0), ("back into the hand", 46, "tossing", 0),
              ("captured by a bubble: the hand at the set", 0, "captured", 0), ("release: follow-through begins", 3, "flying", 0),
              ("follow-through over the top", 12, "flying", 0), ("follow-through across the body", 22, "flying", 0),
              ("then attention on the ball", 40, "flying", 0)]
    rows = []
    for cam, view in ((side_cam, "from the third-base side"), (front_cam, "from the plate")):
        row = []
        for title, k, ball_state, _ in frames:
            if ball_state == "tossing":
                play = Play(1000 + k, "tossing", toss_point(1000 + k, 1000), toss_start=1000)
            elif ball_state == "captured":
                play = Play(1100, "captured", toss_point(1000 + 20, 1000) + v(0.6, 0.6, 1.2), toss_start=1000)
            else:
                # A flick toward first base: the ball left the bubble `k` ticks ago.
                ball = toss_point(1020, 1000) + v(1.2, 0.3, 2.0) * (k / 10.0)
                play = Play(1200 + k, "flying", ball, since=1200)
            st = state(athletes, 0, play)
            lines = ground_lines() + athlete_lines(pitcher, st) + ball_lines(play.ball)
            sub = f"{st[0]}, {st[1]}, hand {' '.join(str(x) for x in st[4])}; {view}"
            row.append(shoot(exe, (300, 330), cam, lines, f"pitcher-{view[:5]}-{title[:12]}", outdir, label=title, sub=sub))
        rows.append(row[:6])
        rows.append(row[6:])
    path = os.path.join(outdir, "pitcher.jpg")
    return R.sheet_rows(rows, "Chapter 25: the pitcher presents the ball, raises the hand in the upper toss and follows through", path)


def sheet_plate(exe, outdir):
    athletes = cast()
    play = Play(1010, "tossing", toss_point(1010, 1000), toss_start=1000)
    names = {"catcher", "batter", "umpire"}
    views = [("from the mound", persp(scene(0, 1.7, 17.5), scene(0, 1.0, -1.8), 9)),
             ("from the ride, centre field", persp(scene(0, 6.0, 48.0), scene(0, 1.0, -1.5), 6)),
             ("from the first-base side", persp(scene(10.0, 1.6, 4.0), scene(0, 1.0, -1.6), 22)),
             ("from above", persp(scene(0.01, 14.0, -1.5), scene(0, 0.0, -1.5), 22))]
    rows = []
    for label, lean in (("Revision 2: the official straight behind the catcher; both track with their arms at the chest", False),
                        ("Revision 3: the official leans to his left; the catcher's glove up, its pocket to the mound", True)):
        row = []
        for title, cam in views:
            lines = ground_lines() + field_lines(athletes, play, only=names, lean=lean, glove_up=lean, ball=False)
            row.append(shoot(exe, (360, 320), cam, lines, f"plate-{int(lean)}-{title[:10]}", outdir, label=title, sub=label))
        rows.append(row)
    path = os.path.join(outdir, "plate.jpg")
    return R.sheet_rows(rows, "Chapter 25: catcher and official read separately, the pocket clear, the batter's lead shoulder to the mound", path)


def catch_cases():
    """Catches the core can make (withinSteps: within 4 m across and 3 m up of a fielder), named by fielder index."""
    ss = FIELDERS[4]   # second baseman
    cf = FIELDERS[8]   # centre fielder
    return [("second baseman, chest-high ball 2.4 m to his left", "atBase", 4, scene(ss[2] - 2.4, 1.3, ss[3] + 0.8)),
            ("second baseman, a high ball 3.0 m up, 3 m out", "atBase", 4, scene(ss[2] + 1.5, 3.0, ss[3] - 2.6)),
            ("second baseman, a ground ball 3.5 m to his right", "atBase", 4, scene(ss[2] + 3.4, 0.04, ss[3] - 0.6)),
            ("centre fielder, a fly ball descending at 2.6 m", "outfield", 8, scene(cf[2] - 1.0, 2.6, cf[3] - 3.6)),
            ("catcher, a throw to the plate at 1.1 m", "atPlate", 0, scene(0.6, 1.1, 0.8)),
            ("pitcher takes his own dropped ball", "pitcherHimself", -1, scene(RUBBER[0] - 0.9, 0.04, RUBBER[2] - 1.6))]


def sheet_catch(exe, outdir):
    athletes = cast()
    rows = []
    for title, who, by, point in catch_cases():
        name = "pitcher" if who == "pitcherHimself" else ("catcher" if who == "atPlate" else FIELDERS[by][0])
        a = [x for x in athletes if x.name == name][0]
        row = []
        for age, phase in ((-3, "in flight, before the game decides"), (0, "the catch tick: glove at the catch point"),
                           (12, "recovering with the ball"), (40, "holding until the next ball")):
            if age < 0:
                play = Play(2000 + age, "flying", point + v(0, 0.35, 0) + (point - a.ground) * 0.15, since=1950)
            else:
                play = Play(2000 + age, "settled" if age < CALL_DELAY else "dead", point, throw=(who, by, 2000),
                            call=("pickoff", 2000 + CALL_DELAY) if age >= CALL_DELAY else None)
            st = state(athletes, athletes.index(a), play)
            at = a.ground + st[5]
            fwd = facing(st[2])
            right = np.cross(fwd, v(0, 1, 0))
            eye = at + right * 3.4 + fwd * 2.2 + v(0, 1.3, 0)
            lines = ground_lines() + athlete_lines(a, st) + ball_lines(ball_position(athletes, play))
            # The core's ball, where the game holds it, as a small red marker.
            lines.append(f"marker {fmt(play.ball)} 0.035 0.95 0.2 0.2")
            sub = f"{st[0]}, {st[1]}, {' '.join(str(x) for x in st[4])}, step {np.linalg.norm(st[5][[0, 2]]):.2f} m, leap {st[5][1]:.2f} m"
            row.append(shoot(exe, (300, 300), persp(eye, at + v(0, 1.2, 0) + fwd * 0.6, 40), lines,
                             f"catch-{name[:6]}-{title[-10:]}-{age}", outdir, label=f"{title}: {phase}", sub=sub))
        rows.append(row)
    path = os.path.join(outdir, "catch.jpg")
    return R.sheet_rows(rows, "Chapter 25: the selected glove reaches the actual catch point and holds the ball (red: the core's ball)", path)


def sheet_field(exe, outdir):
    """The whole field at one tick of a live throw: everyone attends the ball, runners face the mound, the batter's
    shoulder stays to the mound."""
    athletes = cast()
    ball = scene(10.0, 4.0, 26.0)
    rows = []
    for runners, title in (((0, 2), "runners on first and third"), ((1,), "a runner on second")):
        play = Play(3000, "flying", ball, since=2980, runners=runners)
        lines = ground_lines() + field_lines(athletes, play)
        lines.append(f"marker {fmt(ball)} 0.15 0.95 0.2 0.2")
        row = [shoot(exe, (640, 420), persp(scene(-22, 14, -8), scene(3, 0, 22), 46), lines, f"field-{len(runners)}-wide", outdir,
                     label=f"{title}, a live ball toward first: everyone turns to it", sub="infield from behind third base")]
        play2 = Play(3000, "tossing", toss_point(3010, 3000), toss_start=3000, runners=runners)
        lines2 = ground_lines() + field_lines(athletes, play2)
        row.append(shoot(exe, (640, 420), persp(scene(0, 9.0, -12), scene(0, 0.5, 23), 36), lines2, f"field-{len(runners)}-toss", outdir,
                         label=f"{title}, the toss: attention on the pitcher, runners face the mound", sub="from behind the plate"))
        rows.append(row)
    path = os.path.join(outdir, "field.jpg")
    return R.sheet_rows(rows, "Chapter 25: attention follows the live ball; runners face the mound from occupied bases", path)


def sheet_expressions(exe, outdir):
    athletes = cast()
    who = ["pitcher", "second baseman", "batter", "runner on first", "umpire"]
    cases = [("balk interval, caption hidden", Play(5100, "dead", scene(0, 0.04, 10), call=("illegalPitch", 5000))),
             ("balk interval, next toss under way", Play(5180, "tossing", toss_point(5180, 5150), toss_start=5150, call=("illegalPitch", 5000))),
             ("ball in live flight", Play(5300, "flying", scene(8, 5, 26), since=5280)),
             ("completed non-balk coverage (pickoff)", Play(5420, "dead", scene(18.6, 1.0, 19.0), call=("pickoff", 5400))),
             ("a toss alone: concentration", Play(5600, "tossing", toss_point(5610, 5600), toss_start=5600)),
             ("a legal call after a balk clears it", Play(5720, "dead", scene(18.6, 1.0, 19.0), call=("pickoff", 5700)))]
    rows = []
    for title, play in cases:
        row = []
        for name in who:
            i = [k for k, a in enumerate(athletes) if a.name == name][0]
            a = athletes[i]
            st = state(athletes, i, play)
            fr = frame(a, st)
            head = fr.world(v(*depiction(a, st).head))
            fwd = -fr.b
            lines = athlete_lines(a, st)
            row.append(shoot(exe, (200, 220), persp(head + fwd * 1.5 + v(0, 0.05, 0), head, 32), lines,
                             f"expr-{title[:8]}-{name[:6]}", outdir, label=f"{name}: {st[1]}", sub=title))
        rows.append(row)
    path = os.path.join(outdir, "expressions.jpg")
    return R.sheet_rows(rows, "Chapter 25: one field expression per athlete and tick, read afresh on every cut", path)


# MARK: Checks

def check():
    athletes = cast()
    failures, lines = [], []
    pitcher = 0
    # The toss: the ball in the hand while held, the hand below the face throughout.
    p = athletes[pitcher]
    face, _ = faces()
    hold_range, worst_face = [9.0, 0.0], 9.0
    for k in range(TOSS_AIR + TOSS_HELD):
        play = Play(1000 + k, "tossing", toss_point(1000 + k, 1000), toss_start=1000)
        st = state(athletes, pitcher, play)
        sk = depiction(p, st)
        fr = frame(p, st)
        parts = F.parts(p.b, p.look, face, sk)
        palm = [q for q in parts if q.name == b"hand"][-1]
        palm_world = fr.world(v(*palm.centre))
        head = fr.world(v(*sk.head))
        if k >= TOSS_AIR:
            d = float(np.linalg.norm(palm_world - play.ball))
            hold_range = [min(hold_range[0], d), max(hold_range[1], d)]
        worst_face = min(worst_face, float(np.linalg.norm(palm_world - head)) - p.b.head * p.b.width / 2)
    for k in range(FOLLOW_TICKS // FOLLOW_BIN):
        st = ("stance", "alarmed", heading(p.facing), (0.0, 0.0), ("followThrough", k), v(0, 0, 0))
        sk = depiction(p, st)
        fr = frame(p, st)
        palm = [q for q in F.parts(p.b, p.look, face, sk) if q.name == b"hand"][-1]
        worst_face = min(worst_face, float(np.linalg.norm(fr.world(v(*palm.centre)) - fr.world(v(*sk.head)))) - p.b.head * p.b.width / 2)
    lines.append(f"Toss: while held the palm's centre lies {hold_range[0] * 1000:.0f}-{hold_range[1] * 1000:.0f} mm from the ball's centre "
                 f"(the world ball's radius is {WORLD_BALL * 1000:.0f} mm: the palm on its surface); the throwing hand stays "
                 f"{worst_face * 1000:.0f} mm or more outside the face's half width")
    if hold_range[0] < 0.8 * WORLD_BALL or hold_range[1] > 1.25 * WORLD_BALL:
        failures.append("the held ball does not rest on the palm")
    if worst_face < 0.05:
        failures.append("the throwing hand crosses the face")
    # Catches: the glove reaches the actual catch point where the rig can.
    for title, who, by, point in catch_cases():
        play = Play(2000, "settled", point, throw=(who, by, 2000))
        pick = selected(athletes, play)
        i = pick[0]
        a = athletes[i]
        st = state(athletes, i, play)
        sk = depiction(a, st)
        pocket = frame(a, st).world(glove_ball(a, sk))
        miss = float(np.linalg.norm(pocket - on_ground(point)))
        height = point[1] - a.ground[1]
        reachable = height <= glove_top(a) + LEAP_MAX
        lines.append(f"Catch, {title}: the glove's pocket {miss * 1000:.0f} mm from the catch point on the catch tick "
                     f"({'within reach' if reachable else 'above the leap: the ball drops in over 6 ticks'}); step "
                     f"{np.linalg.norm(st[5][[0, 2]]):.2f} m, rise {st[5][1]:+.2f} m")
        if reachable and miss > 0.25:
            failures.append(f"{title}: the glove misses the catch point by {miss:.2f} m")
        # Others keep their stations.
        moved = [x.name for k, x in enumerate(athletes) if k != i and np.linalg.norm(state(athletes, k, play)[5]) > 0]
        if moved:
            failures.append(f"{title}: {moved} left their stations")
    # The plate: the catcher's pocket opens toward the mound, and the official's head stands clear of the catcher's.
    play = Play(1010, "tossing", toss_point(1010, 1000), toss_start=1000)
    byname = {a.name: (k, a) for k, a in enumerate(athletes)}
    k, c = byname["catcher"]
    st = state(athletes, k, play)
    sk = depiction(c, st)
    fr = frame(c, st)
    x, y, z = glove_frame(*along(sk.elbows[0], sk.hands[0]))
    pocket_dir = unit(fr.world(v(*sk.hands[0]) + z) - fr.world(v(*sk.hands[0])))
    to_mound = unit(scene(RUBBER[0], 1.0, RUBBER[2]) - fr.world(v(*sk.hands[0])))
    facing_mound = float(np.dot(pocket_dir, to_mound))
    heads = {}
    for name in ("catcher", "umpire"):
        k, a = byname[name]
        st = state(athletes, k, play)
        heads[name] = (frame(a, st).world(v(*depiction(a, st).head)), a.b.head * a.b.width / 2)
    clear = []
    for view, eye in (("the mound", scene(0, 1.7, 17.5)), ("the ride in centre field", scene(0, 6.0, 48.0))):
        dc, do = unit(heads["catcher"][0] - eye), unit(heads["umpire"][0] - eye)
        apart = math.acos(max(-1.0, min(1.0, float(np.dot(dc, do)))))
        radius = math.atan(heads["catcher"][1] / float(np.linalg.norm(heads["catcher"][0] - eye)))
        clear.append((view, apart / radius))
    lines.append(f"Plate: the catcher's pocket opens toward the mound (cosine {facing_mound:.2f}); the official's head centre lies "
                 + " and ".join(f"{r:.1f} catcher head radii from the catcher's head as seen from {view}" for view, r in clear))
    if facing_mound < 0.5:
        failures.append("the catcher's pocket does not open toward the mound")
    for view, r in clear:
        if r < 1.0:
            failures.append(f"the official's head centre is behind the catcher's head as seen from {view}")
    # The expression table.
    cases = [("balk interval", Play(5100, "dead", scene(0, 0.04, 10), call=("illegalPitch", 5000)), {"pitcher": "exasperated", "umpire": "pensive",
              "second baseman": "pensive"}),
             ("flight", Play(5300, "flying", scene(8, 5, 26), since=5280), {"pitcher": "alarmed", "batter": "alarmed", "runner on first": "alarmed"}),
             ("coverage", Play(5420, "dead", scene(18.6, 1, 19), call=("pickoff", 5400)), {"pitcher": "happy", "second baseman": "happy",
              "batter": "pensive", "umpire": "pensive"}),
             ("toss", Play(5600, "tossing", toss_point(5600, 5600), toss_start=5600), {"pitcher": "pensive", "second baseman": "pensive"}),
             ("legal after balk", Play(5720, "dead", scene(18.6, 1, 19), call=("pickoff", 5700)), {"pitcher": "happy"})]
    for title, play, want in cases:
        for name, sig in want.items():
            i = [k for k, a in enumerate(athletes) if a.name == name][0]
            got = signal(athletes, i, play)
            if got != sig:
                failures.append(f"{title}: {name} {got}, wanted {sig}")
    lines.append("Expressions: the balk interval, live flight, completed non-balk coverage, a toss alone and a legal call after a "
                 "balk resolve as chapter 25's table")
    # Runners face the mound.
    mound = scene(RUBBER[0], 0, RUBBER[2])
    worst = 0.0
    for a in athletes:
        if a.role == "runner":
            worst = max(worst, math.degrees(math.acos(max(-1, min(1, float(np.dot(facing(heading(a.facing)), toward(a.ground, mound))))))))
    lines.append(f"Runners: each faces the mound within {worst:.1f} degrees (headings are sixteenths of a turn)")
    if worst > 11.3:
        failures.append("a runner does not face the mound")
    lines.append("")
    lines.append("All checks passed." if not failures else "FAILURES:\n  " + "\n  ".join(failures))
    print("\n".join(lines))
    return not failures


def main():
    args = sys.argv[1:]
    if not args:
        print(__doc__)
        return 2
    if args[0] == "check":
        return 0 if check() else 1
    outdir = args[args.index("--out") + 1] if "--out" in args else os.path.join(HERE, "..", "reviews", "r3-field")
    os.makedirs(outdir, exist_ok=True)
    exe = R.build_renderer()
    work = os.path.join(R.BUILD, "r3-field")
    os.makedirs(work, exist_ok=True)
    made = []
    for name, fn in (("pitcher", sheet_pitcher), ("plate", sheet_plate), ("catch", sheet_catch), ("field", sheet_field),
                     ("expressions", sheet_expressions)):
        if args[0] in (name, "all"):
            made.append(fn(exe, work))
    for path in made:
        target = os.path.join(outdir, os.path.basename(path))
        os.replace(path, target)
        print(target)
    return 0


if __name__ == "__main__":
    sys.exit(main())
