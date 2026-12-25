#!/usr/bin/env python3
"""Writes the game's levels down in Idris, from the map files that the game itself reads.

    python3 tools/levels.py [--check]

makes src/Whale/Levels.idr, the walls and platforms, and src/Whale/Courses.idr, what else is in a level. --check only says
whether they are what this would write.
"""
import importlib.util
import pathlib
import sys

here = pathlib.Path(__file__).resolve().parent
root = here.parents[1]

# The C core's reader of the map files, so that it and this have the same levels.
spec = importlib.util.spec_from_file_location('bake_assets', root / 'C' / 'tools' / 'bake_assets.py')
bake_assets = importlib.util.module_from_spec(spec)
spec.loader.exec_module(bake_assets)

BURNS = {-1: 'Always', 0: 'Even', 180: 'Odd'}


def rows(level):
    """The Meta layer from the bottom up: # is a wall, _ a platform."""
    marks = {level['wall']: '#', level['ground']: '_'}
    tiles = ''.join(marks.get(tile, '.') for tile in level['meta'])
    return [tiles[i:i + level['width']] for i in range(0, len(tiles), level['width'])][::-1]


def listed(items, indent=2):
    """A list, as many to a line as fit."""
    lines, line = [], ' ' * indent + '['
    for i, item in enumerate(items):
        word = ' %s%s' % (item, ',' if i < len(items) - 1 else ' ]')
        if len(line) + len(word) > 118:
            lines.append(line)
            line = ' ' * indent + ' '
        line += word
    return lines + [line]


def main():
    maps = {}                                   # what is in a level -> the files that have it, and the level
    for level in bake_assets.read_game(root / 'Assets')['levels']:
        key = (tuple(rows(level)), tuple(level['objects']), tuple(level['flames']))
        maps.setdefault(key, ([], level))[0].append('level%d%s' % (level['number'], '-568h' if level['tall'] else ''))

    note = ['|||', '||| tools/levels.py has made this from Assets/*.tmx. Do not edit it.']
    levels = ['||| The walls (#) and platforms (_) of the levels, from the bottom up'] + note + [
        'module Whale.Levels', '', 'import public Whale.Level', '', '%default total']
    courses = ['||| What there is in the levels, besides walls and platforms'] + note + [
        'module Whale.Courses', '', 'import public Whale.Levels', 'import public Whale.World', '', '%default total']
    for (drawn, objects, flames), (files, level) in maps.items():
        name = files[0].replace('level', '').replace('-568h', 'Tall')
        about = ['', '||| ' + ', '.join(f + '.tmx' for f in files), 'public export']
        levels += about + ['level%s : Level' % name, 'level%s = fromRows %d' % (name, level['width'])]
        levels += ['  %s "%s"' % (',' if i else '[', row) for i, row in enumerate(drawn)] + ['  ]']

        # The files have the bottom left corners of things, the game goes by their middles: a bubble has 44 pixels, a
        # coin 32, a flame 24.
        middles = {kind: ['(%d, %d)' % (x + half, y + half) for x, y, k in objects if k == kind]
                   for kind, half in (('BUBBLE', 22), ('COIN', 16))}
        courses += about + ['course%s : Course' % name,
                            'course%s = MkCourse usual level%s %d %d (%d, %d) False' % (
                                (name, name) + tuple(level['player']) + tuple(at + 16 for at in level['goal']))]
        courses += listed(middles['BUBBLE']) + listed(middles['COIN'])
        courses += listed(['MkFlame %d %d %s' % (x + 12, y + 12, BURNS[phase]) for x, y, phase in flames])

    for name, lines in ('Levels', levels), ('Courses', courses):
        path, text = here.parent / 'src' / 'Whale' / (name + '.idr'), '\n'.join(lines) + '\n'
        if '--check' not in sys.argv:
            path.write_text(text)
        elif path.read_text() != text:
            sys.exit('%s is not what tools/levels.py makes' % path)


if __name__ == '__main__':
    main()
