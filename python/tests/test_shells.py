"""The pages around the games in C in a browser: a canvas, and nothing that somebody reads."""
from html.parser import HTMLParser
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
SHELLS = ("Ada/web/shell.html", "C/frontends/raylib/shell.html", "Whale-Clooney/Engine/frontend/shell.html")


class Body(HTMLParser):
    """The elements of the body, and its text outside of scripts"""
    def __init__(self):
        super().__init__()
        self.inside, self.script, self.elements, self.text = False, False, [], ""

    def handle_starttag(self, tag, attrs):
        if self.inside:
            self.elements.append(tag)
        self.inside = self.inside or tag == "body"
        self.script = tag == "script"

    def handle_endtag(self, tag):
        self.inside = self.inside and tag != "body"
        self.script = False

    def handle_data(self, data):
        if self.inside and not self.script:
            self.text += data


class ShellTests(unittest.TestCase):
    def test_a_page_is_a_canvas_and_nothing_else(self):
        for shell in SHELLS:
            with self.subTest(shell=shell):
                body = Body()
                body.feed((ROOT / shell).read_text(encoding="utf-8"))
                self.assertEqual(body.elements.count("canvas"), 1)
                self.assertLessEqual(set(body.elements), {"canvas", "script"})
                self.assertEqual(body.text.replace("{{{ SCRIPT }}}", "").strip(), "")     # Emscripten puts the program there.
