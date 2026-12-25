#!/usr/bin/env python3
"""Prepare the original game sources for the reference harness build.

The harness compiles the original Objective-C with clang against the GCC
Objective-C runtime, whose (fragile) ABI cannot synthesize instance
variables.  The original classes rely on that modern-runtime feature
(`@synthesize foo = _foo;` with no `_foo` declared), so this script copies
each header to the build directory and adds the missing declarations to the
class's instance-variable block -- exactly the variables the modern runtime
would have created.  Nothing else is touched, and the files in
Objective-C/Whaley2010 are never modified.

usage: prep_sources.py <game source dir> <output dir> file.h file.m ...
"""
import os
import re
import sys

INTERFACE_RE = re.compile(r'@interface\s+(\w+)\s*:\s*\w+[^{@]*\{(.*?)\}(.*?)@end', re.S)
PROPERTY_RE = re.compile(r'@property\s*(?:\([^)]*\))?\s*([^;]+?)\s*;')
IMPL_RE = re.compile(r'@implementation\s+(\w+)\b(.*?)@end', re.S)
SYNTH_RE = re.compile(r'@synthesize\s+([^;]+);')


def strip_comments(text):
    text = re.sub(r'/\*.*?\*/', lambda m: re.sub(r'[^\n]', ' ', m.group(0)), text, flags=re.S)
    return re.sub(r'//[^\n]*', lambda m: ' ' * len(m.group(0)), text)


def split_decl(decl):
    """'CCAction *spoutAction' -> ('CCAction *', 'spoutAction')"""
    m = re.match(r'^(.*?)(\w+)$', decl.strip(), re.S)
    return m.group(1).strip(), m.group(2)


def declared_ivars(block):
    names = set()
    for stmt in strip_comments(block).split(';'):
        stmt = stmt.strip()
        if not stmt or stmt.startswith('@'):
            stmt = re.sub(r'^@\w+', '', stmt).strip()
        if not stmt:
            continue
        for part in stmt.split(','):
            m = re.search(r'(\w+)\s*(?:\[[^\]]*\])?\s*$', part.strip())
            if m:
                names.add(m.group(1))
    return names


def main():
    src_dir, out_dir, files = sys.argv[1], sys.argv[2], sys.argv[3:]
    os.makedirs(out_dir, exist_ok=True)
    texts = {f: open(os.path.join(src_dir, f), encoding='utf-8').read() for f in files}

    # class -> {property name: backing ivar name}, from every @implementation
    synthesized = {}
    for name, text in texts.items():
        if not name.endswith('.m'):
            continue
        for cls, body in IMPL_RE.findall(strip_comments(text)):
            table = synthesized.setdefault(cls, {})
            for group in SYNTH_RE.findall(body):
                for item in group.split(','):
                    if '=' in item:
                        prop, ivar = [s.strip() for s in item.split('=')]
                    else:
                        prop = ivar = item.strip()
                    table[prop] = ivar

    added_total = 0
    for name, text in texts.items():
        if name.endswith('.h'):
            clean = strip_comments(text)
            pieces = []
            last = 0
            for m in INTERFACE_RE.finditer(clean):
                cls = m.group(1)
                have = declared_ivars(m.group(2))
                props = {}
                for decl in PROPERTY_RE.findall(m.group(3)):
                    ptype, pname = split_decl(decl)
                    props[pname] = ptype
                extra = []
                for prop, ivar in synthesized.get(cls, {}).items():
                    if ivar in have:
                        continue
                    if prop not in props:
                        sys.exit('%s: cannot find the declaration of property %s.%s' % (name, cls, prop))
                    ptype = props[prop]
                    sep = '' if ptype.endswith('*') else ' '
                    extra.append('\t%s%s%s;' % (ptype, sep, ivar))
                    have.add(ivar)
                if extra:
                    close = m.start(2) + len(m.group(2))     # index of the closing brace
                    pieces.append(text[last:close])
                    pieces.append('\n\t/* reference harness: variables the modern runtime synthesizes */\n'
                                  + '\n'.join(extra) + '\n')
                    last = close
                    added_total += len(extra)
            pieces.append(text[last:])
            text = ''.join(pieces)
        with open(os.path.join(out_dir, name), 'w', encoding='utf-8') as out:
            out.write(text)
    print('prep_sources: %d files, %d instance variables declared' % (len(files), added_total))


if __name__ == '__main__':
    main()
