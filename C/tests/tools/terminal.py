#!/usr/bin/env python3
"""Plays the text front end as somebody at a terminal would: a pseudo terminal, keys, a mouse, and a look at the screen.

    terminal.py path/to/gray-whale-c-text path/to/Assets [path/to/gray-whale-c-runs]

It knows only as much of a terminal as the program uses, and complains about anything else. With gray-whale-c-runs both games go
into a file, and are played again from there. What has happened in them is in Ada's event log then as well.
"""
import fcntl
import os
import pty
import re
import select
import shutil
import sqlite3
import struct
import subprocess
import sys
import tempfile
import termios
import time

ESCAPE = re.compile(rb'\x1b\[(\??)([0-9;]*)([A-Za-z])')


class Terminal:
    def __init__(self, cols, rows, command):
        self.modes, self.rest = {}, b''
        self.pid, self.fd = pty.fork()
        if self.pid == 0:
            os.environ.update(TERM='xterm-256color', COLORTERM='truecolor')
            time.sleep(0.2)                                    # until the size is set
            os.execv(command[0], command)
        self.resize(cols, rows)

    def resize(self, cols, rows):
        self.cols, self.rows, self.x, self.y = cols, rows, 0, 0
        self.cells = [[' '] * cols for _ in range(rows)]
        fcntl.ioctl(self.fd, termios.TIOCSWINSZ, struct.pack('HHHH', rows, cols, 0, 0))

    def feed(self, data):
        data = self.rest + data
        self.rest, at = b'', 0
        while at < len(data):
            if data[at] == 27:
                m = ESCAPE.match(data, at)
                if not m:
                    if len(data) - at > 40:
                        sys.exit('an escape sequence that this terminal does not know: %r' % data[at:at + 40])
                    self.rest = data[at:]
                    return
                at = m.end()
                private, args, what = m.group(1), m.group(2).decode(), m.group(3)
                if private:
                    self.modes[args] = what == b'h'
                    if args == '1049':                         # another screen
                        self.x = self.y = 0
                        self.cells = [[' '] * self.cols for _ in range(self.rows)]
                elif what == b'H':
                    self.y, self.x = [int(v) - 1 for v in args.split(';')]
                elif what == b'J':
                    self.cells = [[' '] * self.cols for _ in range(self.rows)]
                elif what != b'm':
                    sys.exit('an escape sequence that this terminal does not know: %r' % m.group(0))
                continue
            n = 1 if data[at] < 0x80 else 2 if data[at] < 0xE0 else 3 if data[at] < 0xF0 else 4
            if at + n > len(data):
                self.rest = data[at:]
                return
            if data[at] == 13:
                self.x = 0
            elif data[at] == 10:
                self.y = min(self.y + 1, self.rows - 1)
            elif data[at] >= 32 and self.y < self.rows and self.x < self.cols:
                self.cells[self.y][self.x] = data[at:at + n].decode()
                self.x += 1
            at += n

    def text(self):
        return '\n'.join(''.join(row).rstrip() for row in self.cells)

    def wait_for(self, what, seconds=60):
        """until this is on the screen, or a function says so. With the sanitizers, and beside other tests, a game takes its time."""
        end = time.time() + seconds
        while not (what(self) if callable(what) else what in self.text()):
            if time.time() > end:
                raise AssertionError('never saw it: %r. This is on the screen:\n%s' % (what, self.text()))
            if select.select([self.fd], [], [], 0.05)[0]:
                try:
                    self.feed(os.read(self.fd, 65536))
                except OSError:
                    sys.exit('the program is gone. It should have shown %r:\n%s' % (what, self.text()))

    def type(self, text):
        os.write(self.fd, text.encode())

    def whale(self):
        """Where its face is, in characters from 1 on. While one level takes the place of another there may be holes in it."""
        self.wait_for('/oo\\')
        for y, row in enumerate(self.text().split('\n')):
            if '/oo\\' in row:
                return row.index('/oo\\') + 1, y + 1

    def mouse(self, x, y, button='0', end='M'):
        self.type('\x1b[<%s;%d;%d%s' % (button, x, y, end))

    def ended(self):
        """how it left: the exit status, once it has restored the terminal"""
        end = time.time() + 10
        while time.time() < end:
            if select.select([self.fd], [], [], 0.05)[0]:
                try:
                    self.feed(os.read(self.fd, 65536))
                except OSError:
                    pass
            pid, status = os.waitpid(self.pid, os.WNOHANG)
            if pid:
                return os.waitstatus_to_exitcode(status)
        sys.exit('it does not leave')


def main():
    program, assets = [os.path.abspath(a) for a in sys.argv[1:3]]
    folder = tempfile.mkdtemp()
    save, runs = os.path.join(folder, 'whaley.sav'), os.path.join(folder, 'runs.sqlite')
    os.environ['WHALEY_LOG'] = log = os.path.join(folder, 'events.sqlite')
    level = ['--level', '1', '--mode', '0', '--save', save, '--resources', assets]
    if len(sys.argv) > 3:
        level += ['--record', runs, '--player', 'somebody']

    t = Terminal(100, 40, [program, '--fresh', '--letters'] + level)
    t.wait_for('The whale lands.')
    for mode in ('1049', '1002', '1006', '1004'):
        assert t.modes.get(mode), 'the mode %s is not on' % mode
    assert t.modes['25'] is False, 'the cursor shows'

    # one tap on its right half: it gets a coin, and comes down in the flame
    x, y = t.whale()
    t.mouse(x + 3, y)
    time.sleep(0.1)
    t.mouse(x + 3, y, end='m')
    t.wait_for('A bubble under its right end.')
    t.wait_for('A coin. 36 are left.')
    t.wait_for('A flame burns the whale.')
    # it goes on at that coin; while one level takes the place of the other the game doesn't listen
    t.wait_for(lambda t: '36 coins.' in t.text() and re.search(r'0:0[2-9]   36 coins left', t.text()))

    # a bubble that is held swells, comes along, and is let go
    x, y = t.whale()
    t.mouse(x, y + 5)
    t.wait_for('A bubble is held, and swells.')
    for k in range(4):
        t.mouse(x + k, y + 5, button='32')
        time.sleep(0.05)
    t.mouse(x + 3, y + 5, end='m')
    t.wait_for('The bubble is let go.')

    # the keys: an arrow, pause, and the picture in blocks
    t.type('\x1b[C')
    t.wait_for('The whale jumps to the right.')
    t.type(' ')
    t.wait_for('The game is paused.')
    t.type(' ')
    t.wait_for('The game goes on.')
    t.type('v')
    t.wait_for(lambda t: t.text().count('\u2580') > 500)
    t.type('v')
    t.wait_for(lambda t: '\u2580' not in t.text() and '####' in t.text())

    # another size, too small for everything: the words are in the last row then
    t.resize(44, 20)
    t.wait_for(lambda t: re.match(r'\d+:\d\d ', t.text().split('\n')[19]) and '#' in t.text())
    t.resize(100, 40)
    t.wait_for('q        leave')

    t.type('q')
    assert t.ended() == 0, 'it did not leave as it should'
    assert not t.modes['1049'] and not t.modes['1002'] and t.modes['25'], 'the terminal is not as it was'

    # It goes on at the last coin. This time there is a shell, for Ctrl-Z, which is the home button: the game is saved, the
    # terminal is the shell's, and `fg` brings the game back.
    shell = shutil.which('bash')
    if shell:
        t = Terminal(100, 40, [shell, '--norc', '--noprofile', '-i'])
        t.type(' '.join("'%s'" % a for a in [program, '--letters'] + level) + '\n')
        t.wait_for('36 coins.')
        t.wait_for('The whale lands.')
        os.remove(save)
        t.type('\x1a')
        t.wait_for(lambda t: not t.modes['1049'] and 'Stopped' in t.text())
        assert os.path.getsize(save) > 1000, 'the game has not been saved'
        t.type('fg\n')
        t.wait_for(lambda t: t.modes['1049'] and 'q        leave' in t.text())
        t.type('\x1b')
        t.wait_for(lambda t: not t.modes['1049'])
        t.type('exit\n')
        assert t.ended() == 0
    print('a game in a terminal: ok')

    if len(sys.argv) > 3:
        def asked(*question):
            return subprocess.run([os.path.abspath(sys.argv[3]), runs, *question], check=True, text=True, stdout=subprocess.PIPE).stdout
        print(asked('replay'), end='')
        said = asked('sql', "SELECT group_concat(kind, ' ') AS inputs FROM (SELECT kind FROM input WHERE run = 2 ORDER BY n)")
        assert not shell or said.split()[1:] == 'resign background foreground activate resign background'.split(), said
        said = asked('sql', 'SELECT player, how, started FROM run JOIN life ON life.run = run.id WHERE run = 1')
        assert said.split('\n')[1].split() == ['somebody', 'died', '0'], said
        with sqlite3.connect(log) as db:
            games = db.execute("SELECT id, ended_at IS NOT NULL FROM session WHERE game = 'whaley26'").fetchall()
            assert [ended for _, ended in games] == [1, 1] if shell else [1], games
            story = [line for line, in db.execute('SELECT line FROM story WHERE id IN (SELECT id FROM analytics WHERE session = ?)', games[0][:1])]
            assert story[0] == 'Level 1 begins: An African Setting, with 38 coins.' and 'The game is paused.' in story, story
            assert db.execute('SELECT count(*) FROM misfit').fetchone() == (0,)
    shutil.rmtree(folder)


if __name__ == '__main__':
    main()
