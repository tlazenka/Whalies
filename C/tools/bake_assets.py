#!/usr/bin/env python3
"""Bake the original game's data files into C tables for the portable core.

The core never touches the file system: everything the game logic needs from
Assets (level layouts, sprite-sheet frames, bitmap-font metrics, image sizes)
is compiled in from core/wy_data.c, which this script writes.  Front ends still
load the images and sounds themselves.  The Scala port's build
(python/whaley_tools/assets.py) and the levels of Idris (Idris/tools/levels.py)
read the files through read_game() too.

The parsing follows what cocos2d-iphone 2.2 does with these files:
  * TMX objects: x and y are read with -intValue, and y is flipped to
    cocos2d's bottom-left origin as  mapHeight*tileHeight - y - height
    (CCTMXXMLParser.m).
  * Tile data is base64 + gzip, little-endian 32-bit global tile ids.
  * Sprite sheets are "format 0" property lists (CCSpriteFrameCache.m).
  * .fnt files are AngelCode text font descriptions (CCLabelBMFont.m).

usage: bake_assets.py <Assets> <out.c>
"""
import base64
import gzip
import os
import re
import struct
import sys
import xml.etree.ElementTree as ET

TEXTURES = [
    # (C identifier, file name)
    ('BUBBLE', 'bubble01.png'),
    ('BUBBLE_INF', 'infinite_bubble.png'),
    ('COIN', 'coin.png'),
    ('PLAYER', 'player.png'),
    ('PLAYER_WIN', 'player-win.png'),
    ('SPOUT', 'spout.png'),
    ('FLAME1', 'flame01.png'),
    ('FLAME2', 'flame02.png'),
    ('GOAL', 'goal01.png'),
    ('DUST', 'dust.png'),
    ('FRAME', 'frame.png'),
    ('GAME_FONT', 'game_font.png'),
    ('TITLE_FONT', 'title_font.png'),
    ('TITLE_FONT2', 'title_font2.png'),
    ('TILESET', 'tileset.png'),
    ('TILESET2', 'tileset2.png'),
    ('TILESET3', 'tileset3.png'),
    ('META_TILESET', 'meta_tileset.png'),
    ('MENU_BACK', 'Default-568h@2x.png'),
    ('SCANLINES', 'scanlines.png'),
    ('SCANLINES_568H', 'scanlines-568h.png'),
    ('CREDITS', 'credits.png'),
] + [('LEVEL%d' % n, 'level%d.png' % n) for n in range(1, 7)] \
  + [('LEVEL%d_568H' % n, 'level%d-568h.png' % n) for n in range(1, 7)]

SHEETS = [('coin.plist', 'COIN'), ('player.plist', 'PLAYER'), ('player-win.plist', 'PLAYER_WIN'), ('spout.plist', 'SPOUT')]
FONTS = [('GAME', 'game_font.fnt'), ('TITLE', 'title_font.fnt'), ('TITLE2', 'title_font2.fnt')]


def png_info(path):
    with open(path, 'rb') as f:
        d = f.read(33)
    assert d[:8] == b'\x89PNG\r\n\x1a\n', path
    w, h, _depth, ctype = struct.unpack('>IIBB', d[16:26])
    return w, h, ctype in (4, 6)


def nsstring_int(s):
    """-[NSString intValue]: leading whitespace, optional sign, digits; 0 otherwise."""
    m = re.match(r'\s*([+-]?\d+)', s or '')
    return int(m.group(1)) if m else 0


def plist_value(node):
    if node.tag == 'dict':
        out = []
        kids = list(node)
        for i in range(0, len(kids), 2):
            assert kids[i].tag == 'key'
            out.append((kids[i].text, plist_value(kids[i + 1])))
        return out                      # keep file order
    if node.tag in ('integer',):
        return int(node.text)
    if node.tag == 'real':
        return float(node.text)
    if node.tag == 'string':
        return node.text or ''
    raise ValueError(node.tag)


def load_sheet(path):
    root = ET.parse(path).getroot()
    top = dict(plist_value(root[0]))
    frames = []
    for name, d in top['frames']:
        d = dict(d)
        frames.append(dict(name=name, x=d['x'], y=d['y'], w=d['width'], h=d['height'],
                           ox=d['offsetX'], oy=d['offsetY'],
                           ow=abs(int(d['originalWidth'])), oh=abs(int(d['originalHeight']))))
    return frames


def load_font(path):
    common = None
    chars = []
    for line in open(path, encoding='utf-8'):
        if line.startswith('common '):
            common = int(re.search(r'lineHeight=(-?\d+)', line).group(1))
        elif line.startswith('char '):
            f = dict(re.findall(r'(\w+)=(-?\d+)', line))
            chars.append(tuple(int(f[k]) for k in ('id', 'x', 'y', 'width', 'height', 'xoffset', 'yoffset', 'xadvance')))
        elif line.startswith('kerning '):
            raise SystemExit('%s: kerning pairs are not supported by the baker' % path)
    return common, chars


def load_level(path):
    root = ET.parse(path).getroot()
    mw, mh = nsstring_int(root.get('width')), nsstring_int(root.get('height'))
    tw, th = nsstring_int(root.get('tilewidth')), nsstring_int(root.get('tileheight'))
    tilesets = []
    props = {}                                   # gid -> {name: value}
    for ts in root.findall('tileset'):
        first = nsstring_int(ts.get('firstgid'))
        tilesets.append(dict(first=first, image=ts.find('image').get('source'),
                             spacing=nsstring_int(ts.get('spacing')), margin=nsstring_int(ts.get('margin'))))
        for tile in ts.findall('tile'):
            gid = first + nsstring_int(tile.get('id'))
            d = props.setdefault(gid, {})
            for p in tile.iter('property'):
                d[p.get('name')] = p.get('value')
    layers = {}
    for layer in root.findall('layer'):
        data = layer.find('data')
        assert data.get('encoding') == 'base64' and data.get('compression') == 'gzip', path
        raw = gzip.decompress(base64.b64decode(data.text.strip()))
        gids = struct.unpack('<%dI' % (mw * mh), raw)
        layers[layer.get('name')] = gids
    groups = {}
    for group in root.findall('objectgroup'):
        objs = []
        for o in group.findall('object'):
            x = nsstring_int(o.get('x'))
            y = mh * th - nsstring_int(o.get('y')) - nsstring_int(o.get('height'))
            p = {q.get('name'): q.get('value') for q in o.iter('property')}
            objs.append(dict(name=o.get('name') or '', x=x, y=y, props=p))
        groups[group.get('name')] = objs
    return dict(mw=mw, mh=mh, tw=tw, th=th, tilesets=tilesets, props=props, layers=layers, groups=groups)


def c_array(values, per_line=24):
    lines = []
    for i in range(0, len(values), per_line):
        lines.append('\t' + ','.join(str(v) for v in values[i:i + per_line]) + ',')
    return '\n'.join(lines)


def read_game(res):
    """Everything both the C core and the Scala port take from the files in `res`."""
    textures = []
    for ident, name in TEXTURES:
        width, height, alpha = png_info(os.path.join(res, name))
        textures.append(dict(ident=ident, file=name, width=width, height=height, alpha=alpha))
    names = [t['file'] for t in textures]

    frames = []
    for sheet, tex in SHEETS:
        for fr in load_sheet(os.path.join(res, sheet)):
            fr['tex'] = tex
            frames.append(fr)

    fonts = []
    for ident, name in FONTS:
        common, chars = load_font(os.path.join(res, name))
        fonts.append(dict(ident=ident, file=name, height=common, glyphs=chars,
                          tex='%s_FONT%s' % ('GAME' if ident == 'GAME' else 'TITLE', '2' if ident == 'TITLE2' else '')))

    levels = []                                  # 0..5 plain, 6..11 the -568h variants
    for suffix in ('', '-568h'):
        for n in range(1, 7):
            lv = load_level(os.path.join(res, 'level%d%s.tmx' % (n, suffix)))
            assert set(lv['layers']) == {'Background', 'Meta'}, lv['layers'].keys()
            assert max(lv['layers']['Meta']) < 256 and max(lv['layers']['Background']) < 256
            objects = []
            for o in lv['groups']['Objects']:
                kind = 'BUBBLE' if nsstring_int(o['props'].get('IsBubble')) == 1 else \
                       'COIN' if nsstring_int(o['props'].get('IsCoin')) == 1 else 'OTHER'
                objects.append((o['x'], o['y'], kind))
            flames = [(o['x'], o['y'], nsstring_int(o['props'].get('Phase'))) for o in lv['groups']['Flames']]
            player = next(o for o in lv['groups']['Objects'] if o['name'] == 'PlayerOrigin')
            goal = next(o for o in lv['groups']['Objects'] if o['name'] == 'Goal')
            # the Background layer draws with the last tileset whose first gid it reaches (CCTMXTiledMap)
            bg = [g for g in lv['layers']['Background'] if g]
            tileset = next(ts for ts in reversed(lv['tilesets']) if any(g >= ts['first'] for g in bg))
            assert all(g >= tileset['first'] for g in bg), 'more than one tileset in a layer'
            wall = sorted(g for g, p in lv['props'].items() if p.get('IsWall') == 'True')
            ground = sorted(g for g, p in lv['props'].items() if p.get('IsGround') == 'True')
            assert len(wall) == 1 and len(ground) == 1, (wall, ground)
            assert set(lv['layers']['Meta']) <= {0, wall[0], ground[0]}, set(lv['layers']['Meta'])
            levels.append(dict(
                number=n, tall=bool(suffix), width=lv['mw'], height=lv['mh'], tile_width=lv['tw'], tile_height=lv['th'],
                meta=lv['layers']['Meta'], background=lv['layers']['Background'], wall=wall[0], ground=ground[0],
                tex=TEXTURES[names.index(tileset['image'])][0], first=tileset['first'], spacing=tileset['spacing'],
                margin=tileset['margin'], objects=objects, flames=flames,
                player=(player['x'], player['y']), goal=(goal['x'], goal['y'])))
    return dict(textures=textures, frames=frames, fonts=fonts, levels=levels)


def main():
    res, out_path = sys.argv[1], sys.argv[2]
    game = read_game(res)
    out = []
    w = out.append
    w('/* Generated by tools/bake_assets.py from Assets -- do not edit. */')
    w('#include "wy_data.h"')
    w('')

    w('const wy_texinfo wy_textures[WY_TEX_COUNT] = {')
    for t in game['textures']:
        w('\t{ "%s", %d, %d, %d },' % (t['file'], t['width'], t['height'], 1 if t['alpha'] else 0))
    w('};')
    w('')

    w('const wy_frameinfo wy_frames[WY_FRAME_COUNT] = {')
    for fr in game['frames']:
        w('\t{ "%s", WY_TEX_%s, %g, %g, %g, %g, %g, %g, %d, %d },'
          % (fr['name'], fr['tex'], fr['x'], fr['y'], fr['w'], fr['h'], fr['ox'], fr['oy'], fr['ow'], fr['oh']))
    w('};')
    w('')

    for font in game['fonts']:
        w('static const wy_glyph font_%s_glyphs[] = {' % font['ident'].lower())
        for c in font['glyphs']:
            w('\t{ %d, %d, %d, %d, %d, %d, %d, %d },' % c)
        w('};')
    w('const wy_fontinfo wy_fonts[WY_FONT_COUNT] = {')
    for font in game['fonts']:
        w('\t{ "%s", WY_TEX_%s, %d, %d, font_%s_glyphs },'
          % (font['file'], font['tex'], font['height'], len(font['glyphs']), font['ident'].lower()))
    w('};')
    w('')

    def tag(lv):
        return 'l%d%s' % (lv['number'], '_568h' if lv['tall'] else '')

    for lv in game['levels']:
        for name, cells in (('meta', lv['meta']), ('bg', lv['background'])):
            w('static const unsigned char %s_%s[] = {' % (tag(lv), name))
            w(c_array(cells))
            w('};')
        w('static const wy_object %s_objects[] = {' % tag(lv))
        for x, y, kind in lv['objects']:
            w('\t{ %d, %d, WY_OBJ_%s },' % (x, y, kind))
        w('};')
        w('static const wy_flame %s_flames[] = {' % tag(lv))
        for flame in lv['flames']:
            w('\t{ %d, %d, %d },' % flame)
        w('};')
    w('const wy_levelinfo wy_levels[WY_LEVEL_VARIANTS * WY_NUM_LEVELS] = {')
    for lv in game['levels']:
        w('\t{ %d, %d, %d, %d, %s_meta, %s_bg, %d, %d, WY_TEX_%s, %d, %d, %d,\n'
          '\t  %d, %s_objects, %d, %s_flames, %d, %d, %d, %d },'
          % (lv['width'], lv['height'], lv['tile_width'], lv['tile_height'], tag(lv), tag(lv), lv['wall'], lv['ground'],
             lv['tex'], lv['first'], lv['spacing'], lv['margin'],
             len(lv['objects']), tag(lv), len(lv['flames']), tag(lv), *lv['player'], *lv['goal']))
    w('};')

    with open(out_path, 'w', encoding='utf-8') as f:
        f.write('\n'.join(out) + '\n')

    # keep the header's enums in step with the tables
    header = []
    header.append('enum {')
    for ident, _name in TEXTURES:
        header.append('\tWY_TEX_%s,' % ident)
    header.append('\tWY_TEX_COUNT')
    header.append('};')
    header.append('')
    header.append('enum {')
    for fr in game['frames']:
        header.append('\tWY_FRAME_%s,' % re.sub(r'[^A-Za-z0-9]', '_', fr['name'].replace('.png', '')).upper())
    header.append('\tWY_FRAME_COUNT')
    header.append('};')
    header.append('')
    header.append('enum { WY_FONT_GAME, WY_FONT_TITLE, WY_FONT_TITLE2, WY_FONT_COUNT };')
    ids_path = os.path.join(os.path.dirname(out_path), 'wy_data_ids.h')
    with open(ids_path, 'w', encoding='utf-8') as f:
        f.write('/* Generated by tools/bake_assets.py -- do not edit. */\n' + '\n'.join(header) + '\n')
    print('bake_assets: %d textures, %d frames, %d fonts, %d level variants -> %s'
          % (len(game['textures']), len(game['frames']), len(game['fonts']), len(game['levels']), out_path))


if __name__ == '__main__':
    main()
