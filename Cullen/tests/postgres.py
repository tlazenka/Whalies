"""Asks Postgres what is asked at Countee Cullen's desk, and compares that with what SQLite says: make test-postgres.

    python3 Cullen/tests/postgres.py PROGRAM

PROGRAM is cullen_pairs, which writes down both. This makes a Postgres in a temporary folder, without a port, and takes it away
again. If Postgres isn't installed, it says so and does nothing else: nobody needs it to play.
"""
import csv
import glob
import io
import json
import os
import pwd
import re
import shutil
import sqlite3
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
NOTHING = "\u2205"

# Where the two can't be the same row by row, and why. `rows` is what is compared instead.
RANKED = re.compile(r"\b(rank|bm25|snippet)\b")


def programs():
    """The folder of initdb and postgres: the one of the newest version, or None"""
    found = shutil.which("initdb")
    folders = [os.path.dirname(found)] if found else []
    for pattern in ("/usr/lib/postgresql/*/bin", "/usr/pgsql-*/bin", "/opt/homebrew/opt/postgresql@*/bin", "/usr/local/opt/postgresql@*/bin",
                    "/Applications/Postgres.app/Contents/Versions/*/bin"):
        folders += glob.glob(pattern)
    folders = [f for f in folders if os.path.exists(os.path.join(f, "initdb")) and os.path.exists(os.path.join(f, "psql"))]
    return max(folders, key=lambda f: float((re.findall(r"\d+(?:\.\d+)?", f) or ["0"])[-1]), default=None)


class Postgres:
    def __init__(self, folder, bin):
        self.data, self.bin, self.folder = os.path.join(folder, "data"), bin, folder
        # It refuses to be run by root, and then somebody else has to.
        self.user = {}
        if os.getuid() == 0:
            other = pwd.getpwnam("postgres")
            os.chown(folder, other.pw_uid, other.pw_gid)
            self.user = {"user": other.pw_uid, "group": other.pw_gid, "extra_groups": [], "cwd": folder}
        # Texts are sorted as SQLite does it, but what a letter is goes by Unicode.
        known = subprocess.run(["locale", "-a"], capture_output=True, text=True).stdout.split()
        letters = next((name for name in ("C.UTF-8", "C.utf8", "en_US.UTF-8", "en_US.utf8") if name in known), "C.UTF-8")
        self.call("initdb", "-D", self.data, "-A", "trust", "-U", "cullen", "-E", "UTF8", "--locale=C", f"--lc-ctype={letters}")
        self.call("pg_ctl", "-D", self.data, "-l", os.path.join(folder, "log"), "-w", "-o", f"-c listen_addresses= -c fsync=off -k {folder}", "start")

    def call(self, program, *arguments):
        subprocess.run([os.path.join(self.bin, program), *arguments], check=True, stdout=subprocess.DEVNULL, **self.user)

    def stop(self):
        self.call("pg_ctl", "-D", self.data, "-m", "immediate", "stop")

    def ask(self, sql, stop=True):
        """What comes back, and what goes wrong"""
        return subprocess.run([os.path.join(self.bin, "psql"), "-h", self.folder, "-U", "cullen", "-d", "postgres", "-qX", "--csv", "-P", f"null={NOTHING}", "-v", f"ON_ERROR_STOP={int(stop)}"],
                              input=sql, capture_output=True, text=True, encoding="utf-8")


def tell(value):
    if value is None:
        return r"\N"
    return str(value).replace("\\", r"\\").replace("\t", r"\t").replace("\n", r"\n").replace("\r", r"\r")


def fill(postgres, folder):
    """The tables, and in them what is in those of SQLite"""
    with open(os.path.join(HERE, "..", "postgres.sql"), encoding="utf-8") as f:
        sql = [f.read()]
    tables = [("shelf", t, t) for t in ("book", "shelf", "printing", "change", "proof", "correction")]
    music = [("tunes", t, t) for t in ("tune", "note", "part", "chord", "melody")]
    for file, table, there in tables[:2] + [("shelf", "line", "line_"), ("shelf", "page", "page")] + tables[2:] + music + [("log", "analytics", "analytics")]:
        db = sqlite3.connect(f"file:{os.path.join(folder, file)}.sqlite?mode=ro", uri=True)
        rows = db.execute(f"SELECT * FROM {table}")
        sql.append(f"COPY {there} ({', '.join(c[0] for c in rows.description)}) FROM stdin;")
        sql += ["\t".join(tell(v) for v in row) for row in rows]
        sql.append(r"\.")
        db.close()
    said = postgres.ask("\n".join(sql) + "\nANALYZE;\n")
    if said.returncode:
        raise SystemExit(f"The shelf can't be put into Postgres:\n{said.stderr}")


def alike(value):
    """A value as it is compared: numbers by what they are, and true as 1"""
    if value is None or value == NOTHING:
        return None
    if value in ("t", "f"):
        return float(value == "t")
    if value.startswith("{"):
        # What the index was asked is in its own words at either.
        return json.dumps({k: v for k, v in json.loads(value).items() if k != "asked"}, sort_keys=True)
    try:
        return round(float(value), 4)
    except ValueError:
        return value


def rows_of(text):
    return [[alike(v) for v in row] for row in list(csv.reader(io.StringIO(text)))[1:]]


def key(row):
    return [(v is not None, isinstance(v, str), v if v is not None else 0) for v in row]


def in_order(sql):
    """Whether the last ORDER BY is that of all of it"""
    flat = re.sub(r"'(?:[^']|'')*'", "''", sql)
    while re.search(r"\([^()]*\)", flat):
        flat = re.sub(r"\([^()]*\)", "", flat)
    return "ORDER BY" in flat


def compare(pair, said):
    """None if it is the same, or what isn't"""
    if pair["refused"]:
        return None if said.returncode else "Postgres does it after all"
    if said.returncode:
        return said.stderr.strip()
    parts = said.stdout.split(f"{NOTHING * 3}\n")
    there, after = rows_of(parts[1] if len(parts) > 1 else ""), rows_of(parts[2] if len(parts) > 2 else "")
    if pair["here"].startswith("EXPLAIN") or pair["rows"] is None:
        return None
    here = [[alike(v) if isinstance(v, str) else None if v is None else round(float(v), 4) for v in row] for row in pair["rows"]]
    if len(here) != len(there):
        return f"{len(here)} rows here, and {len(there)} there"
    if RANKED.search(pair["here"]):
        return None                                # which come first is nearly the same, and is counted in alike_in_rank()
    if re.search(r"SELECT \* FROM (word|melody)\b", pair["here"]):
        there = [row[:-1] for row in there]        # without the index
    if not in_order(pair["here"]):
        here, there = sorted(here, key=key), sorted(there, key=key)
    elif sorted(here, key=key) == sorted(there, key=key):
        # Where two are equal, nobody has said which is first.
        here = there
    if here != there:
        return next(f"{a} here, and {b} there" for a, b in zip(here, there) if a != b)
    look = [[alike(v) if isinstance(v, str) else None if v is None else round(float(v), 4) for v in row] for row in pair["after"] or []]
    return None if look == after else "not the same is there afterwards"


def alike_in_rank(postgres, folder):
    """How many of the first ten poems are the same, for some words that he asks for"""
    db, same, all = sqlite3.connect(os.path.join(folder, "shelf.sqlite")), 0, 0
    for word in ("beauty", "nightingale", "heart", "art", "jungle", "night", "moon", "spring"):
        here = {row[0] for row in db.execute("SELECT title || who FROM page WHERE page MATCH ? ORDER BY rank LIMIT 10", (word,))}
        there = rows_of(postgres.ask(f"SELECT title || who FROM page, to_tsquery('simple', '{word}') AS query WHERE page @@ query "
                                     "ORDER BY ts_rank('{1, 1, 1, 1}', page, query, 1) DESC LIMIT 10;").stdout)
        same, all = same + len(here & {row[0] for row in there}), all + len(here)
    return same, all


def main():
    folder = tempfile.mkdtemp(prefix="cullen-")
    postgres, wrong = None, 0
    try:
        subprocess.run([sys.argv[1], folder, os.path.join(HERE, "..", "..", "POTSLOP", "MUSIC.md")], check=True, stdout=subprocess.DEVNULL)
        bin = programs()
        if not bin:
            print("Postgres isn't installed here, so nothing was asked there. Nobody needs it to play.")
            return 0
        version = subprocess.run([os.path.join(bin, "postgres"), "--version"], capture_output=True, text=True).stdout.split()[-1 if os.name == "nt" else 2]
        if int(version.split(".")[0]) < 16:
            print(f"This is Postgres {version}, and it takes 16 or later. So nothing was asked there.")
            return 0
        with open(os.path.join(folder, "pairs.json"), encoding="utf-8") as f:
            pairs = json.load(f)
        os.chmod(folder, 0o755)
        os.mkdir(os.path.join(folder, "there"))
        postgres = Postgres(os.path.join(folder, "there"), bin)
        fill(postgres, folder)
        for pair in pairs:
            mark = f"\\echo {NOTHING * 3}\n"
            end = "" if pair["there"].rstrip().endswith(";") else "\n;"
            said = postgres.ask(f"BEGIN;\n{pair['before']}{mark}{pair['there']}{end}\n{mark}{pair['look']}\nROLLBACK;\n")
            what = compare(pair, said) if pair["there"] else "it isn't written for Postgres"
            if what:
                wrong += 1
                print(f"{pair['where']}: {what}\n    {pair['here']}\n    {pair['there']}")
        print(f"{len(pairs)} statements at SQLite and at Postgres {version}, {wrong} with another answer")
        same, all = alike_in_rank(postgres, folder)
        print(f"Of the first ten for a word, {same} of {all} are the same.")
        return wrong != 0
    finally:
        if postgres:
            postgres.stop()
        shutil.rmtree(folder)


if __name__ == "__main__":
    sys.exit(main())
