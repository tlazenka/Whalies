#!/usr/bin/env python3
"""Makes up a game for the test harness, in which a finger does whatever comes to its mind.

    python3 tools/fingers.py LEVEL MODE SEED FRAMES

writes a scenario. The finger presses, holds, slides and lifts, on bubbles, on the whale and everywhere else, for one frame or for
seconds, over the bar at the top and off again, and once in a while the system takes it away. The same seed gives the same game.
"""
import random
import sys


def number(n):
    return '%.17g' % n


def main():
    level, mode, seed, frames = map(int, sys.argv[1:])
    dice = random.Random(seed * 1000 + level * 10 + mode)
    lines, played = ['level %d %d' % (level, mode)], 0

    def wait(n):
        nonlocal played
        if n:
            lines.append('wait %d' % n)
            played += n

    def kept(x, y, top):
        return min(max(x, 0), 319.9), min(max(y, top), 567)

    def place():
        """Mostly in the middle of the screen, because that is where the whale is."""
        x, y = ((dice.gauss(160, 60), dice.gauss(330, 70)) if dice.random() < .5 else
                (dice.uniform(0, 320), dice.uniform(33, 567)))
        steps = dice.choice([1, 2, 1.5, 3, 7])          # some displays have more pixels than the game has points
        return kept(round(x * steps) / steps, round(y * steps) / steps, 33)

    wait(dice.randint(1, 40))
    while played < frames:
        x, y = place()
        if dice.random() < .3:
            lines.append('tap %s %s %d' % (number(x), number(y), dice.randint(1, 9)))
            played += 9
        else:
            lines.append('down %s %s' % (number(x), number(y)))
            for _ in range(dice.choice([0, 1, 2, 5, 20, 60])):
                wait(dice.choice([0, 1, 1, 1, 2, 5, 10]))
                x, y = (x + dice.gauss(0, 6), y + dice.gauss(0, 6)) if dice.random() < .8 else place()
                x, y = kept(x, dice.uniform(0, 32) if dice.random() < .1 else y, 0)
                lines.append('move %s %s' % (number(x), number(y)))
            wait(dice.choice([0, 1, 3, 6, 7, 8, 30, 90]))
            lines.append('up' if dice.random() < .92 else 'cancel')
        wait(dice.choice([0, 0, 1, 2, 5, 10, 40, 80]))
    print('\n'.join(lines))


if __name__ == '__main__':
    main()
