"""Looks at a repository that the Builder has made, by what Fossil documents about its files: www/fileformat.wiki there.

    python3 Ada/tests/fossil.py PROGRAM              what is in it, read by this script alone. "make test-ada" has it.
    python3 Ada/tests/fossil.py PROGRAM FOSSIL       and then by Fossil itself, which is that program: "make test-fossil"

PROGRAM is checkpoint_test, which makes the repository, and writes down what it reads in it.
"""
import hashlib
import os
import re
import signal
import sqlite3
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request
import zlib

NAME = re.compile(r"[0-9a-f]{40}|[0-9a-f]{64}")
KINDS = "BCDFNPQRTUZ"


def plain(word):
    """A word of a card, without the signs that its spaces have there"""
    signs = {"s": " ", "n": "\n", "t": "\t", "r": "\r", "v": "\v", "f": "\f", "0": "\0", "\\": "\\"}
    return re.sub(r"\\(.)", lambda m: signs[m[1]], word)


class Repository:
    def __init__(self, path):
        size = os.path.getsize(path)
        assert size >= 16834 and size % 512 == 0, "it isn't of a size that Fossil takes for a repository"
        with open(path, "rb") as f:
            assert int.from_bytes(f.read(72)[68:72], "big") == 252006673, "it isn't marked as one"
        db = sqlite3.connect(f"file:{path}?mode=ro", uri=True)
        assert db.execute("PRAGMA integrity_check").fetchall() == [("ok",)]
        there = {name for name, in db.execute("SELECT name FROM sqlite_master WHERE type = 'table'")}
        assert there >= {"blob", "delta", "rcvfrom", "user", "config", "mlink", "plink", "shun", "private", "reportfmt", "concealed"}, there
        config = dict(db.execute("SELECT name, value FROM config"))
        assert config["content-schema"] == "2" and re.fullmatch("[0-9a-f]{40}", config["project-code"]), config
        assert "aux-schema" not in config, "it says that its other tables are up to date"
        assert db.execute("SELECT count(*) FROM user WHERE login = ? AND cap = 's'", (config["default-user"],)).fetchone() == (1,)
        assert db.execute("SELECT count(*) FROM blob LEFT JOIN rcvfrom USING (rcvid) WHERE rcvfrom.uid IS NULL").fetchone() == (0,)
        assert db.execute("SELECT count(*) FROM delta").fetchone() == (0,)
        self.contents = {}
        for name, size, content in db.execute("SELECT uuid, size, content FROM blob"):
            data = zlib.decompress(content[4:])
            assert int.from_bytes(content[:4], "big") == size == len(data), name
            assert hashlib.sha3_256(data).hexdigest() == name, name
            self.contents[name] = data
        db.close()
        found = {name: self.manifest(data) for name, data in self.contents.items() if re.match(rb"[A-Z] ", data)}
        self.checkins = dict(sorted(found.items(), key=lambda item: item[1]["D"]))
        for name, it in self.checkins.items():
            assert it["P"] is None or it["P"] in self.checkins and self.checkins[it["P"]]["D"] < it["D"], f"{name} is older than its parent"
            it["branch"] = it["branch"] or self.checkins[it["P"]]["branch"]
            if "R" in it:
                total = hashlib.md5()
                for file, content in it["F"].items():
                    total.update(f"{file} {len(self.contents[content])}\n".encode() + self.contents[content])
                assert total.hexdigest() == it["R"], f"{name}: the sum of its files is another one"
        used = set(self.checkins) | {content for it in self.checkins.values() for content in it["F"].values()}
        assert used == set(self.contents), "there is something in it that belongs to nothing"

    def manifest(self, data):
        """What section 2.1 there says of a manifest"""
        text = data.decode("utf-8")
        assert text.endswith("\n") and "\r" not in text and not text.startswith("-----BEGIN")
        lines = text[:-1].split("\n")
        assert all(re.match(r"[A-Z]( [^ ]+)+$", line) for line in lines), "a card with a space too many"
        assert [line[0] for line in lines] == sorted(line[0] for line in lines), "the cards aren't in their order"
        cards = [line.split(" ") for line in lines]
        kinds = "".join(card[0] for card in cards)
        assert all(kinds.count(kind) == 1 for kind in "CDUZ") and all(kinds.count(kind) <= 1 for kind in "BNPR") and set(kinds) <= set(KINDS), kinds
        assert hashlib.md5("".join(line + "\n" for line in lines[:-1]).encode()).hexdigest() == cards[-1][1], "the last card doesn't fit"
        it = {"F": {}, "P": None, "branch": None, "tags": []}
        for card in cards:
            if card[0] == "F":
                assert len(card) in (3, 4) and NAME.fullmatch(card[2]) and card[2] in self.contents, card
                name = plain(card[1])
                assert not it["F"] or name.encode() > max(it["F"]).encode(), "the files aren't in their order"
                assert not re.search(r"(^|/)\.{0,2}(/|$)|[\\\x00-\x1f]", name), name
                it["F"][name] = card[2]
            elif card[0] == "P":
                assert all(NAME.fullmatch(parent) for parent in card[1:])
                it["P"] = card[1]
            elif card[0] == "T":
                assert card[1][0] in "+-*" and card[2] == "*" and not re.fullmatch("[0-9a-f]+", card[1][1:]), card
                it["tags"].append(plain(card[1]))
                if card[1] == "*branch":
                    it["branch"] = plain(card[3])
            else:
                assert len(card) == 2, card
                it[card[0]] = plain(card[1])
        assert it["tags"] == sorted(it["tags"], key=lambda tag: tag.encode())
        assert re.fullmatch(r"\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d\.\d{3}", it["D"]), it["D"]
        return it


def told(program, path):
    """The same, as the program at the desk reads it"""
    checkins, now = {}, None
    for line in subprocess.run([program, path, "list"], check=True, capture_output=True, text=True, encoding="utf-8").stdout.splitlines():
        if line.startswith("\t"):
            now["F"].__setitem__(*line[1:].split("\t"))
        else:
            name, at, branch, parent, comment = line.split("\t")
            now = checkins[name] = {"D": at, "branch": branch, "P": parent or None, "C": comment, "F": {}}
    return checkins


def compare(mine, theirs):
    assert list(mine) == list(theirs), (list(mine), list(theirs))
    for name in mine:
        for key in ("D", "branch", "P", "C", "F"):
            assert mine[name][key] == theirs[name][key], (name, key, mine[name][key], theirs[name][key])


def ask_fossil(program, itself, path, folder, before):
    """Fossil works out its tables, shows what is there, and then somebody checks something in with it."""
    # What Fossil writes down for whoever uses it goes into this folder, and not into theirs.
    home = {**os.environ, "HOME": folder, "FOSSIL_HOME": folder, "FOSSIL_USER": "builder", "EDITOR": "false", "VISUAL": "false"}

    def fossil(*arguments, where=folder):
        ran = subprocess.run([itself, *arguments], cwd=where, env=home, capture_output=True, stdin=subprocess.DEVNULL)
        assert not ran.returncode, f"fossil {' '.join(arguments)}: {(ran.stdout + ran.stderr).decode(errors='replace')}"
        return ran.stdout

    print(fossil("version").decode().strip())
    asked = subprocess.run([itself, "timeline", "-R", path], cwd=folder, env=home, capture_output=True, stdin=subprocess.DEVNULL)
    assert asked.returncode and b"rebuild" in asked.stdout + asked.stderr, "it doesn't ask for a rebuild"
    fossil("rebuild", path)
    fossil("test-integrity", "--parse", path)
    lines = fossil("timeline", "-R", path, "-t", "ci", "-n", "0", "-W", "0", "-F", "%H|%b|%a|%c").decode("utf-8").splitlines()
    shown = dict(line.split("|", 1) for line in lines if line.count("|") >= 3)
    assert shown.keys() == before.keys(), lines
    for name, it in before.items():
        assert shown[name] == f"{it['branch']}|builder|{it['C']}", (shown[name], it)
        for file, content in it["F"].items():
            assert hashlib.sha3_256(fossil("cat", file, "-R", path, "-r", name)).hexdigest() == content, (name, file)
    print(f"Fossil shows the same {len(shown)} check-ins, with {sum(len(it['F']) for it in before.values())} files.")

    # A file is changed there, and what is said about it as well.
    fossil("open", path, "--workdir", os.path.join(folder, "open"))
    work = os.path.join(folder, "open")
    file = os.path.join(work, "star.json")
    with open(file, encoding="utf-8") as f:
        text = f.read()
    text = text.replace("{", '{\n  "said": "by hand",', 1)
    with open(file, "w", encoding="utf-8") as f:
        f.write(text)
    fossil("commit", "-m", "By hand", "--no-warnings", "--nosign", where=work)
    after = told(program, path)
    added = [name for name in after if name not in before]
    assert len(added) == 1 and after[added[0]]["C"] == "By hand" and after[added[0]]["P"] in before, added
    fossil("amend", added[0], "-m", "Changed by hand", where=work)
    after = told(program, path)
    assert after[added[0]]["C"] == "Changed by hand", after[added[0]]
    for it in after.values():                      # Those of before may be kept as deltas now.
        for content in it["F"].values():
            data = subprocess.run([program, path, "show", content], check=True, capture_output=True).stdout
            assert hashlib.sha3_256(data).hexdigest() == content
    print("What is checked in with Fossil, and said about it there, is read at the desk.")


def look_at_pages(program, itself, path, folder):
    """The command Timeline: Fossil serves the repository to a browser on this computer, for reading, as long as the desk is there."""
    straight = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    home = {**os.environ, "HOME": os.path.join(folder, "home")}

    def serve():
        desk = subprocess.Popen([program, path, "serve", itself], env=home, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
        port = desk.stdout.readline().split(" ", 1)
        assert int(port[0]), port
        return desk, int(port[0])

    def page(port, what):
        with straight.open(f"http://127.0.0.1:{port}/{what}", timeout=20) as answer:
            return answer.geturl(), answer.read().decode("utf-8")

    def is_gone(port):
        for _ in range(100):
            try:
                page(port, "timeline")
            except urllib.error.URLError as error:
                if isinstance(error.reason, ConnectionRefusedError):
                    return True
            except ConnectionError:
                pass
            time.sleep(0.05)
        return False

    names = list(told(program, path))
    desk, port = serve()
    shown = page(port, "timeline?y=ci&n=100")[1]
    assert all(name[:10] in shown for name in names), "the timeline hasn't all of them"
    assert "/timeline" in page(port, "")[0], "it begins somewhere else"
    first, last = names[0], names[-1]
    for what in (f"info/{last}", f"vdiff?from={first}&to={last}", f"dir?ci={last}", f"finfo?name=star.json&ci={last}"):
        url, text = page(port, what)
        assert "/login" not in url and "star.json" in text, (what, url)
    for what in ("setup", "admin_sql", "setup_ulist"):
        try:
            assert "/login" in page(port, what)[0], what
        except urllib.error.HTTPError as error:
            assert error.code in (401, 403, 404), (what, error)
    # Another checkpoint at the desk is there a moment later.
    desk.stdin.write("#ABCDEF\n")
    desk.stdin.flush()
    assert int(desk.stdout.readline()) == len(names) + 1
    new = [name for name in told(program, path) if name not in names]
    assert len(new) == 1
    for _ in range(200):
        if new[0][:10] in page(port, "timeline?y=ci&n=100")[1]:
            break
        time.sleep(0.05)
    else:
        raise AssertionError("the timeline hasn't the new one")
    # It goes with the desk, when that is left,
    desk.stdin.close()
    assert not desk.wait(timeout=20) and is_gone(port), "Fossil still runs"
    # and when that is stopped and can do nothing about it any more.
    desk, port = serve()
    assert "/timeline" in page(port, "timeline?y=ci")[0]
    desk.send_signal(signal.SIGKILL)
    desk.wait()
    assert is_gone(port), "Fossil still runs"
    assert not os.path.exists(home["HOME"]), "something was written into the folder of whoever uses it"
    print(f"Fossil shows {len(names) + 1} check-ins as pages, for reading only, and ends with the desk.")


def main():
    program = os.path.abspath(sys.argv[1])
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "x-ui.fossil")
        subprocess.run([program, path], check=True)
        it = Repository(path)
        compare(it.checkins, told(program, path))
        print(f"{len(it.checkins)} check-ins and {len(it.contents) - len(it.checkins)} contents are as Fossil documents them, in {os.path.getsize(path)} bytes.")
        if len(sys.argv) > 2:
            itself = os.path.abspath(sys.argv[2])
            ask_fossil(program, itself, path, folder, it.checkins)
            look_at_pages(program, itself, path, folder)


if __name__ == "__main__":
    main()
