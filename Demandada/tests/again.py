#!/usr/bin/env python3
"""Runs the games once more, in another way, and sees to it that the same comes out.

    python3 again.py FOLDER LOG [--turns N]

This knows nothing of the translator, nor of its machine. It reads the same Pascal, makes Python of it, and runs that. So a mistake would have to
be in both of them to go unseen. It is much slower, and has only what these programs need.

LOG is from demandada_games --log. It has what the player has pressed on each turn, and a sum of all variables of the program, of the screen and
of its colours. Here the same keys are pressed on the same turns, and the sums have to be the same.
"""
import re, sys, time, zlib

# ---- words ------------------------------------------------------------------------------------------------------------------------------------

WORDS = re.compile(r"""\s+|\{[^}]*\}|(?P<text>(?:'(?:[^'\n]|'')*'|\#\d+)+)|(?P<number>\$[0-9A-Fa-f]+|\d+)|(?P<name>[A-Za-z_]\w*)|(?P<sign>:=|\.\.|<=|>=|<>|[-+*/=<>()\[\],;:.^@])""")
RESERVED = set("""and array asm assembler begin case const div do downto else end for function if implementation in interface interrupt mod nil not of or
    procedure program record repeat shl shr string then to type unit until uses var while with xor""".split())


def words(source):
    at, line = 0, 1
    while at < len(source):
        found = WORDS.match(source, at)
        if not found: raise SyntaxError(f'line {line}: {source[at:at + 20]!r}')
        kind, text = found.lastgroup, found.group()
        if kind == 'text':
            yield 'text', ''.join(chr(int(p[1:])) if p[0] == '#' else p[1:-1].replace("''", "'") for p in re.findall(r"'(?:[^']|'')*'|#\d+", text)), line, at
        elif kind == 'number': yield 'number', int(text[1:], 16) if text[0] == '$' else int(text), line, at
        elif kind == 'name': yield ('word' if text.lower() in RESERVED else 'name'), text.lower(), line, at
        elif kind: yield 'sign', text, line, at
        line += text.count('\n')
        at = found.end()
    yield 'end', '', line, at


# ---- types ------------------------------------------------------------------------------------------------------------------------------------

class Type:
    def __init__(self, form, size, low=0, high=0, **more):
        self.form, self.size, self.low, self.high = form, size, low, high
        self.__dict__.update(more)


BYTE, SHORTINT = Type('number', 1, 0, 255), Type('number', 1, -128, 127)
INTEGER, WORD, LONGINT = Type('number', 2, -32768, 32767), Type('number', 2, 0, 65535), Type('number', 4, -2**31, 2**31 - 1)
BOOLEAN, CHAR, POINTER = Type('truth', 1, 0, 1), Type('char', 1, 0, 255), Type('pointer', 4)
STRING, ROUTINE, ANYTHING = Type('string', 256), Type('routine', 4), Type('anything', 0)


def part_of_numbers(low, high):
    """0..199 is kept as the smallest of these would be."""
    return next(Type('number', t.size, low, high) for t in (SHORTINT, BYTE, INTEGER, WORD, LONGINT) if t.low <= low and high <= t.high)


class Value:
    """Python for a value, with its type, and between which numbers it is"""
    def __init__(self, code, type, low=None, high=None, known=None):
        self.code, self.type, self.known = code, type, known
        self.low, self.high = (known, known) if isinstance(known, int) else (type.low if low is None else low, type.high if high is None else high)


class Place:
    """Python for the address of something in the store"""
    def __init__(self, code, type): self.code, self.type = code, type


def load(code, t):
    if t.size == 1: return f'M[{code}]' if t.low >= 0 else f'(M[{code}]^128)-128'
    if t.size == 2: return f'(M[{code}]|M[{code}+1]<<8)' if t.low >= 0 else f'(((M[{code}]|M[{code}+1]<<8)^32768)-32768)'
    return f'((int.from_bytes(M[{code}:{code}+4],"little")^0x80000000)-0x80000000)' if t.form == 'number' else f'int.from_bytes(M[{code}:{code}+4],"little")'


# ---- from Pascal to Python ----------------------------------------------------------------------------------------------------------------------

DATA, TEXTS, CODE, STACK = 0x2100, 0x1100, 0x1000, 0x3100


class Reader:
    """One program with its units. What it writes is in self.out, and what the store begins with in self.store."""
    def __init__(self, folder, name, turns):
        self.out, self.store, self.data, self.texts, self.unit_of = [], bytearray(0x110000), 0, 0, {}
        self.folder, self.turns, self.labels, self.routines, self.scopes = folder, turns, 0, [], [{}]
        for n, t in dict(byte=BYTE, shortint=SHORTINT, integer=INTEGER, word=WORD, longint=LONGINT, boolean=BOOLEAN, char=CHAR, pointer=POINTER).items():
            self.scopes[0][n] = ('type', t)
        for n, v in (('false', 0), ('true', 1)): self.scopes[0][n] = ('constant', Value(str(v), BOOLEAN, known=v))
        self.scopes[0]['seg0040'] = ('constant', Value('64', WORD, known=64))
        self.globals = []
        self.file(name, True)

    def file(self, name, is_program):
        before = self.__dict__.get('w'), self.__dict__.get('i'), self.__dict__.get('source'), self.__dict__.get('main')
        self.source = open(f'{self.folder}/{name}').read()
        self.w, self.i, self.main = list(words(self.source)), 0, is_program
        if is_program:
            lines = self.source.split('\n')
            self.turn_lines = [max(i + 1 for i, l in enumerate(lines) if what in l) for what in ('exitgame := keys[kesc];', 'delay(maindval);')]
            self.need('program'), self.name(), self.need(';')
            if self.take('uses'):
                while True:
                    used = self.name()
                    if used not in ('dos', 'system', 'sprites'): self.file(f'../units/{used.upper()}.PAS', False)
                    if not self.take(','): break
                self.need(';')
            self.declarations()
            self.begin_routine('main', [], None)
            self.need('begin'), self.statements('end', 1), self.need('.')
            self.end_routine()
        else:
            self.need('unit'), self.name(), self.need(';'), self.need('interface')
            self.scopes.append({})
            self.declarations(only_heads=True)
            self.need('implementation'), self.declarations(), self.need('end'), self.need('.')
        self.w, self.i, self.source, self.main = before

    # -- words
    def wrong(self, what): raise SyntaxError(f'line {self.w[self.i][2]}: {what}, and not {self.w[self.i][1]!r}')
    def is_(self, *what): return self.w[self.i][1] in what and self.w[self.i][0] in ('word', 'sign', 'name')
    def take(self, *what):
        if self.is_(*what):
            self.i += 1
            return True
        return False
    def need(self, what):
        if not self.take(what): self.wrong(f'there should be {what!r}')
    def name(self):
        if self.w[self.i][0] != 'name': self.wrong('there should be a name')
        self.i += 1
        return self.w[self.i - 1][1]
    def find(self, name):
        for s in reversed(self.scopes):
            if name in s: return s[name]
        self.wrong(f'{name} should be known')

    # -- declarations
    def constant(self):
        v = self.expression()
        if v.known is None: self.wrong('this should be known by now')
        return v

    def type_(self):
        if self.take('array'):
            self.need('[')
            indices = [self.type_()]
            while self.take(','): indices.append(self.type_())
            self.need(']'), self.need('of')
            t = self.type_()
            for i in reversed(indices): t = Type('array', t.size * (i.high - i.low + 1), index=i, of=t)
            return t
        if self.take('record'):
            fields, at = {}, 0
            while not self.take('end'):
                names = self.names()
                t = self.type_()
                for n in names:
                    fields[n] = ('field', at, t)
                    at += t.size
                self.take(';')
            return Type('record', at, fields=fields)
        if self.take('string'):
            if not self.take('['): return STRING
            n = self.constant().known
            self.need(']')
            return Type('string', n + 1)
        if self.take('^'):
            self.name()
            return POINTER
        if self.take('procedure'): return ROUTINE
        if self.take('('):
            t, n = Type('list', 1), 0
            while True:
                self.scopes[-1][self.name()] = ('constant', Value(str(n), t, known=n))
                t.high, n = n, n + 1
                if not self.take(','): break
            self.need(')')
            return t
        if self.w[self.i][0] == 'name' and self.find(self.w[self.i][1])[0] == 'type': return self.find(self.name())[1]
        low = self.constant()
        self.need('..')
        high = self.constant()
        return part_of_numbers(low.known, high.known) if low.type.form == 'number' else Type(low.type.form, 1, low.known, high.known)

    def names(self):
        n = [self.name()]
        while self.take(','): n.append(self.name())
        self.need(':')
        return n

    def typed_constant(self, at, t):
        if t.form == 'array':
            self.need('(')
            for i in range(t.index.high - t.index.low + 1):
                if i: self.need(',')
                self.typed_constant(at + i * t.of.size, t.of)
            self.need(')')
        else: self.store[at:at + t.size] = (self.constant().known % (1 << 8 * t.size)).to_bytes(t.size, 'little')

    def variable(self, name, t):
        self.scopes[-1][name] = ('variable', Place(str(DATA * 16 + self.data), t))
        if self.main: self.globals.append((name, DATA * 16 + self.data, t.size))
        self.data += t.size

    def declarations(self, only_heads=False, frame=None):
        while True:
            if self.take('const'):
                while self.w[self.i][0] == 'name':
                    name = self.name()
                    if self.take(':'):
                        t = self.type_()
                        self.need('='), self.typed_constant(DATA * 16 + self.data, t), self.variable(name, t)
                    else:
                        self.need('=')
                        self.scopes[-1][name] = ('constant', self.constant())
                    self.need(';')
            elif self.take('type'):
                while self.w[self.i][0] == 'name':
                    name = self.name()
                    self.need('=')
                    self.scopes[-1][name] = ('type', self.type_())
                    self.need(';')
            elif self.take('var'):
                while self.w[self.i][0] == 'name':
                    names = self.names()
                    t = self.type_()
                    if self.w[self.i][1] == 'absolute':
                        self.i += 1
                        self.scopes[-1][names[0]] = ('variable', Place(self.find(self.name())[1].code, t))
                    else:
                        for n in names:
                            if frame is None: self.variable(n, t)
                            else:
                                self.room += t.size
                                self.scopes[-1][n] = ('variable', Place(f'f-{self.room}', t))
                    self.need(';')
            elif self.is_('procedure', 'function') and frame is None: self.routine(only_heads)
            else: return

    def routine(self, only_head):
        function = self.w[self.i][1] == 'function'
        self.i += 1
        name, given, result = self.name(), [], None
        if self.take('('):
            while True:
                reference = self.take('var')
                names = [self.name()]
                while self.take(','): names.append(self.name())
                t = self.type_() if self.take(':') else ANYTHING
                given += [(n, t, reference) for n in names]
                if not self.take(';'): break
            self.need(')')
        if function: self.need(':'); result = self.type_()
        self.need(';')
        assembler = interrupt = False
        while self.is_('assembler', 'interrupt'):
            assembler, interrupt = assembler or self.is_('assembler'), interrupt or self.is_('interrupt')
            self.i += 1
            self.need(';')
        for s in self.scopes[1:]:
            if name in s: break
        else: self.scopes[-1][name] = ('routine', dict(name=name, given=given, result=result, number=len(self.routines) + 1)); self.routines.append(name)
        if only_head: return
        if name in ('imagineicons', 'walk'): return self.pass_over(name)
        self.begin_routine('p_' + name, given, result, name)
        self.declarations(frame=True)
        if assembler: self.assemble(1)
        else: self.need('begin'), self.statements('end', 1)
        self.need(';')
        self.end_routine(assembler)

    def pass_over(self, name):
        """The sprites that the model writes are only for whoever asks for them, and Sprites/tests looks at those."""
        while not self.take('begin'): self.i += 1
        deep = 1
        while deep:
            deep += self.is_('begin', 'case') - self.is_('end')
            self.i += 1
        self.need(';')
        self.out += [f'def p_{name}(*given): raise Over']

    def begin_routine(self, name, given, result, own=None):
        self.scopes.append({})
        self.now, self.room, self.result, self.own, self.pass_ = name, 0, result, own, []
        self.head = len(self.out)
        for n, t, reference in given:
            self.room += 4 if reference else t.size
            where = self.room
            if reference:
                self.pass_ += [f'    M[f-{where}:f-{where}+4] = ((a_{n} >> 4) << 16 | a_{n} & 15).to_bytes(4, "little")']
                self.scopes[-1][n] = ('variable', Place(f'a_{n}', t))
                self.scopes[-1]['&' + n] = ('variable', Place(f'f-{where}', POINTER))
            elif t.size in (1, 2, 4):
                self.pass_ += [f'    M[f-{where}:f-{where}+{t.size}] = (a_{n} & {(1 << 8 * t.size) - 1}).to_bytes({t.size}, "little")']
                self.scopes[-1][n] = ('variable', Place(f'f-{where}', t))
            else:
                self.pass_ += [f'    M[f-{where}:f-{where}+{t.size}] = M[a_{n}:a_{n}+{t.size}]']
                self.scopes[-1][n] = ('variable', Place(f'f-{where}', t))
        if result:
            self.room += result.size
            self.scopes[-1]['&result'] = ('variable', Place(f'f-{self.room}', result))
        self.given = [n for n, _, _ in given]

    def end_routine(self, assembler=False):
        self.out[self.head:self.head] = [f'def {self.now}({", ".join("a_" + n for n in self.given)}):', '    global top', f'    f = top; top -= {self.room + self.room % 2}'] + self.pass_
        self.put(1, 'top = f')
        if self.result: self.put(1, f'return {"ax" + (" & 255" if self.result.size == 1 else "") if assembler else load(self.scopes[-1]["&result"][1].code, self.result)}')
        self.scopes.pop()

    # -- values
    def address(self, v):
        """Of something that is given by reference, or as a whole"""
        if isinstance(v, Place): return v.code
        text = v.known if isinstance(v.known, str) else chr(v.known)
        at = TEXTS * 16 + self.texts
        self.store[at:at + len(text) + 1] = bytes([len(text)]) + text.encode('latin-1')
        self.texts += len(text) + 1
        return str(at)

    def value(self, x):
        if isinstance(x, Value): return x
        if x.type.form in ('number', 'truth', 'char', 'list', 'pointer', 'routine'): return Value(load(x.code, x.type), x.type)
        return Value(x.code, x.type)

    @staticmethod
    def working(t):
        """What is as long as a byte is worked with in 16 bits, and may then be taken for either of these."""
        return 'either' if t.low >= 0 and t.high <= 32767 and t.size == 1 or t is None else 'integer' if t.size <= 2 and t.low < 0 else 'word' if t.size == 2 and t.high > 32767 else 'integer' if t.size == 2 else 'longint'

    def common(self, a, b):
        kinds = []
        for v in (a, b):
            t = v.type if v.known is None else part_of_numbers(v.known, v.known)
            kinds.append('either' if v.known is not None and 0 <= v.known <= 32767 else self.working(t))
        if kinds[0] == 'either': kinds[0] = kinds[1]
        if kinds[1] == 'either': kinds[1] = kinds[0]
        if kinds[0] == kinds[1]: return dict(either=INTEGER, integer=INTEGER, word=WORD, longint=LONGINT)[kinds[0]]
        return LONGINT

    def arithmetic(self, a, sign, b):
        t = self.common(a, b)
        if a.known is not None and b.known is not None:
            x, y = a.known, b.known
            n = dict(zip(('+', '-', '*'), (x + y, x - y, x * y))).get(sign)
            if sign in ('div', 'mod', 'shl', 'shr', 'and', 'or', 'xor'):
                n = {'div': lambda: whole(x, y), 'mod': lambda: rest(x, y), 'shl': lambda: x << y, 'shr': lambda: x >> y, 'and': lambda: x & y, 'or': lambda: x | y, 'xor': lambda: x ^ y}[sign]()
            return Value(str(n) if n >= 0 else f'({n})', part_of_numbers(n, n), known=n)
        if sign == '+': low, high, code = a.low + b.low, a.high + b.high, f'({a.code}+{b.code})'
        elif sign == '-': low, high, code = a.low - b.high, a.high - b.low, f'({a.code}-{b.code})'
        elif sign == '*':
            ends = [x * y for x in (a.low, a.high) for y in (b.low, b.high)]
            low, high, code = min(ends), max(ends), f'({a.code}*{b.code})'
        elif sign in ('div', 'mod'):
            plain = a.low >= 0 and b.low >= 0
            code = f'({a.code}{"//" if sign == "div" else "%"}{b.code})' if plain else f'{"whole" if sign == "div" else "rest"}({a.code},{b.code})'
            most = max(abs(a.low), abs(a.high)) if sign == 'div' else max(abs(b.low), abs(b.high)) - 1
            low, high = (0 if plain else -most), most
        else:
            bits = (1 << 8 * t.size) - 1
            code = {'shl': f'(({a.code}<<{b.code})&{bits})', 'shr': f'(({a.code}&{bits})>>{b.code})', 'and': f'({a.code}&{b.code})', 'or': f'({a.code}|{b.code})', 'xor': f'({a.code}^{b.code})'}[sign]
            low, high = (t.low, t.high) if sign != 'and' or a.low < 0 or b.low < 0 else (0, min(a.high, b.high))
            if sign in ('shl', 'shr') and t.low < 0: code = f'(({code}^{bits // 2 + 1})-{bits // 2 + 1})'
        if low < t.low or high > t.high:
            half = (t.high + 1 if t.low else 0)
            code = f'((({code}+{half})&{(1 << 8 * t.size) - 1})-{half})' if half else f'({code}&{t.high})'
            low, high = t.low, t.high
        return Value(code, t, low, high)

    def factor(self):
        kind, what, _, _ = self.w[self.i]
        if kind == 'number':
            self.i += 1
            return Value(str(what), part_of_numbers(what, what), known=what)
        if kind == 'text':
            self.i += 1
            return Value(str(ord(what)), CHAR, known=ord(what)) if len(what) == 1 else Value('', STRING, known=what)
        if self.take('('):
            v = self.expression()
            self.need(')')
            return v if v.known is not None else Value(f'({v.code})', v.type, v.low, v.high)
        if self.take('not'):
            v = self.value(self.factor())
            return Value(f'(not {v.code})', BOOLEAN)
        if self.take('@'):
            kind, what = self.find(self.name())
            if kind == 'routine': return Value(str(CODE << 16 | what['number']), POINTER)
            return Place(what.code, POINTER) if what.type.form == 'routine' else Value(f'far({what.code})', POINTER)      # of what such a variable leads to
        n = self.name()
        if n in ('mem', 'memw', 'port'): return self.array(n)
        if n in BUILT_IN and not any(n in s for s in self.scopes): return BUILT_IN[n](self)
        kind, what = self.find(n)[:2]
        if kind == 'constant': return what
        if kind == 'routine':
            if what['name'] == self.own and not self.is_('('): return Place(self.scopes[-1]['&result'][1].code, self.result)
            return Value(self.call(what), what['result'])
        return self.selected(n)

    def array(self, n):
        self.need('[')
        a = self.value(self.expression())
        if n == 'port': code = f'port({a.code})'
        else:
            self.need(':')
            at = f'({a.code}*16+{self.value(self.expression()).code})'
            code = Place(at, BYTE if n == 'mem' else WORD)
        self.need(']')
        return Value(code, BYTE) if n == 'port' else code

    def selected(self, n):
        found = self.find(n)
        if found[0] == 'field': p = Place(f'{found[3]}+{found[1]}', found[2])
        else: p = found[1]
        while True:
            if self.take('['):
                while True:
                    i = self.value(self.expression())
                    t = p.type
                    if t.form == 'string': p = Place(f'{p.code}+{i.code}', CHAR)
                    elif i.known is not None: p = Place(f'{p.code}+{(i.known - t.index.low) * t.of.size}', t.of)
                    else: p = Place(f'{p.code}+({i.code}-{t.index.low})*{t.of.size}' if t.index.low else f'{p.code}+{i.code}*{t.of.size}', t.of)
                    if not self.take(','): break
                self.need(']')
            elif self.take('.'):
                _, at, t = p.type.fields[self.name()]
                p = Place(f'{p.code}+{at}', t)
            elif self.take('^'): p = Place(f'near({load(p.code, POINTER)})', ANYTHING)
            else: return p

    def call(self, routine):
        given = []
        if routine['given']:
            self.need('(')
            for i, (_, t, reference) in enumerate(routine['given']):
                if i: self.need(',')
                v = self.expression()
                given.append(self.address(v) if reference or t.size not in (1, 2, 4) else self.value(v).code)
            self.need(')')
        return f'p_{routine["name"]}({", ".join(given)})'

    def term(self):
        a = self.factor()
        while self.is_('*', 'div', 'mod', 'and', 'shl', 'shr'):
            sign = self.w[self.i][1]
            self.i += 1
            a, b = self.value(a), self.value(self.factor())
            a = Value(f'({a.code} and {b.code})', BOOLEAN) if a.type.form == 'truth' else self.arithmetic(a, sign, b)
        return a

    def simple(self):
        minus = self.is_('-')
        if minus: self.i += 1
        a = self.term()
        if minus:
            a = self.value(a)
            a = Value(f'({-a.known})', part_of_numbers(-a.known, -a.known), known=-a.known) if a.known is not None else self.arithmetic(Value('0', BYTE, known=0), '-', a)
        while self.is_('+', '-', 'or', 'xor'):
            sign = self.w[self.i][1]
            self.i += 1
            b = self.term()
            if sign == '+' and isinstance(a, Value) and isinstance(a.known, str) and isinstance(b.known, str): a = Value('', STRING, known=a.known + b.known); continue
            a, b = self.value(a), self.value(b)
            a = Value(f'({a.code} or {b.code})', BOOLEAN) if a.type.form == 'truth' else self.arithmetic(a, sign, b)
        return a

    def expression(self):
        a = self.simple()
        if not self.is_('=', '<>', '<', '>', '<=', '>='): return a
        sign = self.w[self.i][1]
        self.i += 1
        a, b = self.value(a), self.value(self.simple())
        if a.type.form == 'truth': a, b = (Value(f'bool({v.code})', BOOLEAN) for v in (a, b))
        return Value(f'({a.code} {dict([("=", "=="), ("<>", "!=")]).get(sign, sign)} {b.code})', BOOLEAN)

    # -- statements
    def put(self, deep, line): self.out.append('    ' * deep + line)

    def store_to(self, deep, p, code, v=None):
        t = p.type
        if t.form in ('array', 'record', 'string'): return self.put(deep, f'x = {code}; y = {p.code}; M[y:y+{t.size}] = M[x:x+{t.size}]')
        fits = v is not None and t.form == 'number' and v.low >= 0 and v.high < 1 << 8 * t.size
        if t.size == 1: self.put(deep, f'M[{p.code}] = {code}' if fits or t.form == 'truth' else f'M[{p.code}] = ({code}) & 255')
        else: self.put(deep, f'x = {p.code}; M[x:x+{t.size}] = (({code}) & {(1 << 8 * t.size) - 1}).to_bytes({t.size}, "little")')

    def statements(self, end, deep):
        before = len(self.out)
        while not self.take(end):
            self.statement(deep)
            if not self.take(';') and not self.is_(end): self.wrong('there should be ;')
        if len(self.out) == before: self.put(deep, 'pass')

    def statement(self, deep):
        line = self.w[self.i][2]
        if self.main and line in self.turn_lines: self.put(deep, f'turn()')
        if self.is_('end', 'until', ';', 'else'): return
        if self.take('begin'): return self.statements('end', deep)
        if self.is_('asm'): return self.assemble(deep)
        if self.take('if'):
            self.put(deep, f'if {self.value(self.expression()).code}:')
            self.need('then'), self.inner(deep)
            if self.take('else'): self.put(deep, 'else:'), self.inner(deep)
            return
        if self.take('while'):
            self.put(deep, f'while {self.value(self.expression()).code}:')
            self.need('do')
            return self.inner(deep)
        if self.take('repeat'):
            self.put(deep, 'while True:')
            self.statements('until', deep + 1)
            return self.put(deep + 1, f'if {self.value(self.expression()).code}: break')
        if self.take('for'):
            p = self.selected(self.name())
            self.need(':=')
            a, down = self.value(self.expression()), self.is_('downto')
            self.i += 1
            b = self.value(self.expression())
            self.need('do')
            self.labels += 1
            n = f'n{self.labels}'
            self.put(deep, f'for {n} in range({a.code}, {b.code} {"- 1, -1" if down else "+ 1"}):')
            self.store_to(deep + 1, p, n)
            return self.inner(deep)
        if self.take('with'):
            added = 0
            while True:
                p = self.selected(self.name())
                self.labels += 1
                w = f'w{self.labels}'
                self.put(deep, f'{w} = {p.code}')
                self.scopes.append({n: ('field', f[1], f[2], w) for n, f in p.type.fields.items()})
                added += 1
                if not self.take(','): break
            self.need('do'), self.statement_or_pass(deep)
            del self.scopes[-added:]
            return
        if self.take('case'): return self.case(deep)
        n = self.w[self.i][1]
        if n in DOES and not any(n in s for s in self.scopes):
            self.i += 1
            return DOES[n](self, deep)
        if n in ('mem', 'memw', 'port'):
            self.i += 1
            p = self.array(n)
            self.need(':=')
            v = self.value(self.expression())
            return self.store_to(deep, p, v.code, v) if isinstance(p, Place) else None
        kind, what = self.find(n)[:2]
        if kind == 'routine' and n != self.own:
            self.i += 1
            return self.put(deep, self.call(what))
        if kind == 'routine':
            self.i += 1
            p = self.scopes_result()
        else: p = self.selected(self.name())
        if p.type.form == 'routine' and not self.is_(':='): return self.put(deep, f'call_far({load(p.code, p.type)})')
        self.need(':=')
        v = self.expression()
        if p.type.form in ('array', 'record', 'string'): return self.store_to(deep, p, self.address(v))
        v = self.value(v)
        self.store_to(deep, p, v.code, v)

    def scopes_result(self): return next(s['&result'][1] for s in reversed(self.scopes) if '&result' in s)

    def inner(self, deep): self.statement_or_pass(deep + 1)
    def statement_or_pass(self, deep):
        before = len(self.out)
        self.statement(deep)
        if len(self.out) == before: self.put(deep, 'pass')

    def case(self, deep):
        self.labels += 1
        c, first = f'c{self.labels}', 'if'
        self.put(deep, f'{c} = {self.value(self.expression()).code}')
        self.need('of')
        while not self.take('end'):
            tests = []
            while True:
                low = self.constant().known
                tests.append(f'{low} <= {c} <= {self.constant().known}' if self.take('..') else f'{c} == {low}')
                if not self.take(','): break
            self.need(':')
            self.put(deep, f'{first} {" or ".join(tests)}:')
            self.inner(deep)
            self.take(';')
            first = 'elif'

    # -- assembler
    def assemble(self, deep):
        """What is between ASM and END becomes a loop that goes from one label to the next."""
        begin = self.w[self.i][3] + 3
        while not self.take('end'): self.i += 1
        text = self.source[begin:self.w[self.i - 1][3]]
        text = re.sub(r'\{[^}]*\}', ' ', text)
        blocks, now = [[None, []]], None
        for line in re.split(r'[;\n]', text):
            line = ' '.join(line.split()).lower()
            label = re.match(r'(@\w+) ?: ?(.*)', line)
            if label:
                blocks.append([label.group(1), []])
                line = label.group(2)
            if line: blocks[-1][1].append(line)
        numbers = {b[0]: i for i, b in enumerate(blocks)}
        self.put(deep, 'ax = bx = cx = dx = si = di = es = fa = fb = 0; fw = 32768; ds = %d; held = []' % DATA)
        self.put(deep, 'at = 0')
        self.put(deep, 'while True:')
        for i, (_, lines) in enumerate(blocks):
            self.put(deep + 1, f'if at == {i}:')
            for line in lines: self.instruction(deep + 2, line, numbers)
            self.put(deep + 2, f'at = {i + 1}' if i + 1 < len(blocks) else 'break')

    REGISTERS = ('ax', 'bx', 'cx', 'dx', 'si', 'di', 'ds', 'es')

    def operand(self, text, size=None):
        """Python for it, whether it is in the store or a register, and how many bytes it has"""
        text = text.strip()
        sized = re.match(r'(byte|word) ptr (.*)', text)
        if sized: size, text = (1 if sized.group(1) == 'byte' else 2), sized.group(2)
        if text in self.REGISTERS: return text, 'register', 2
        if text == 'sp': return 'top & 65535', 'number', 2
        if text in ('al', 'bl', 'cl', 'dl'): return text[0] + 'x & 255', 'low', 1
        if text in ('ah', 'bh', 'ch', 'dh'): return text[0] + 'x >> 8', 'high', 1
        number = re.fullmatch(r'\$([0-9a-f]+)|([0-9][0-9a-f]*)h|(\d+)', text)
        if number: return str(int(number.group(1) or number.group(2) or number.group(3), 10 if number.group(3) else 16)), 'number', size
        place = re.match(r'(?:(es|ds|ss) ?: ?)?\[(?:(es|ds|ss) ?: ?)?(.*)\]$', text)
        inside = place.group(3) if place else text
        segment = place and (place.group(1) or place.group(2))
        if re.fullmatch(r'(?:bx|si|di|\d+)(?: ?\+ ?(?:bx|si|di|\d+))*', inside):
            return f'{segment or "ds"}*16+(({inside})&65535)', 'store', size
        if inside.startswith('bp'): return inside.replace('bp', 'f'), 'store', size
        if re.search(r'[*+]', inside): return str(eval(inside, {}, {})), 'number', size
        found = self.find(inside)
        if found[0] == 'constant': return str(found[1].known), 'number', size
        p = self.scopes[-1].get('&' + inside, found)[1]
        return p.code, 'store', size or p.type.size

    @staticmethod
    def read(o, size): return f'({o[0]})' if o[1] != 'store' else f'M[{o[0]}]' if size == 1 else f'(M[{o[0]}]|M[{o[0]}+1]<<8)'

    def write(self, deep, o, size, code):
        if o[1] == 'register': self.put(deep, f'{o[0]} = {code}')
        elif o[1] == 'low': self.put(deep, f'{o[0][:2]} = {o[0][:2]} & 65280 | ({code})')
        elif o[1] == 'high': self.put(deep, f'{o[0][:2]} = {o[0][:2]} & 255 | ({code}) << 8')
        elif size == 1: self.put(deep, f'M[{o[0]}] = {code}')
        else: self.put(deep, f'x = {code}; y = {o[0]}; M[y] = x & 255; M[y+1] = x >> 8')

    JUMPS = dict(jz='fa == fb', je='fa == fb', jnz='fa != fb', jne='fa != fb', jle='(fa ^ fw) <= (fb ^ fw)', loop='cx')

    def instruction(self, deep, line, labels):
        name, _, rest_ = line.partition(' ')
        put = self.put
        if name in self.JUMPS or name == 'jmp':
            if name == 'loop': put(deep, 'cx = cx - 1 & 65535')
            if name != 'jmp': put(deep, f'if {self.JUMPS[name]}:')
            return put(deep + (name != 'jmp'), f'at = {labels[rest_]}; continue')
        if name in ('cld', 'rep') or name[:-1] in ('stos', 'movs', 'lods', 'outs'):
            what = rest_ if name == 'rep' else name
            if what == 'cld': return
            size = 2 if what[-1] == 'w' else 1
            count = f'cx*{size}' if name == 'rep' else str(size)
            if what[:4] == 'stos': put(deep, f'y = es*16+di; n = {count}; M[y:y+n] = ax.to_bytes(2, "little")*(n//2) if {size} == 2 else bytes([ax & 255])*n; di = di + n & 65535')
            elif what[:4] == 'movs': put(deep, f'x = ds*16+si; y = es*16+di; n = {count}; M[y:y+n] = M[x:x+n]; si = si + n & 65535; di = di + n & 65535')
            elif what[:4] == 'lods': put(deep, 'ax = ax & 65280 | M[ds*16+si]; si = si + 1 & 65535')
            else: put(deep, f'x = ds*16+si\nfor y in M[x:x+{count}]: port_out(dx, y)'.replace('\n', '\n' + '    ' * deep))
            if name == 'rep': put(deep, 'cx = 0')
            return
        if name == 'int': return put(deep, f'ax, bx, cx, dx, fa, fb = service({self.operand(rest_)[0]}, ax, bx, cx, dx, fa, fb)')
        parts = rest_.split(',')
        if name in ('push', 'pop'):
            o = self.operand(rest_)
            return put(deep, f'held.append({self.read(o, 2)})') if name == 'push' else self.write(deep, o, 2, 'held.pop()')
        if name in ('les', 'lds'):
            p = self.operand(parts[1])[0]
            return put(deep, f'x = {p}; {parts[0].strip()} = M[x]|M[x+1]<<8; {name[1:]} = M[x+2]|M[x+3]<<8')
        if name == 'in': return put(deep, f'ax = ax & 65280 | port({self.operand(parts[1])[0]})')
        if name == 'out': return put(deep, f'port_out({self.operand(parts[0])[0]}, ax & 255)')
        a = self.operand(parts[0])
        if name == 'mul': return put(deep, f'x = ax * {self.read(a, 2)}; ax = x & 65535; dx = x >> 16')
        b = self.operand(parts[1], a[2]) if len(parts) > 1 else None
        size = a[2] or b[2]
        bits = (1 << 8 * size) - 1
        x, y = self.read(a, size), self.read(b, size) if b else '1'
        if name == 'mov': return self.write(deep, a, size, y)
        put(deep, f'fa = {x}; fb = {y}; fw = {bits // 2 + 1}')
        if name == 'cmp': return
        sign = dict(add='+', sub='-', inc='+', dec='-', xor='^', shl='<<')
        sign['and'], sign['or'] = '&', '|'
        self.write(deep, a, size, f'(fa {sign[name]} fb) & {bits}')
        if name != 'sub': put(deep, f'fa = (fa {sign[name]} fb) & {bits}; fb = 0')


# -- what is built in, as a value and as a statement

def in_brackets(reader):
    reader.need('(')
    values = [reader.expression()]
    while reader.take(','): values.append(reader.expression())
    reader.need(')')
    return values


def size_of(reader):
    reader.need('(')
    n = reader.name()
    found = reader.find(n)
    reader.need(')')
    size = (found[1] if found[0] == 'type' else found[1].type).size
    return Value(str(size), WORD, known=size)


def as_it_is(type):
    def built_in(reader):
        v = reader.value(in_brackets(reader)[0])
        return Value(v.code, type, v.low, v.high, v.known)
    return built_in


def low_half(reader): return Value(f'({reader.value(in_brackets(reader)[0]).code} & 255)', BYTE)


def absolute(reader):
    v = reader.value(in_brackets(reader)[0])
    return Value(f'abs({v.code})', INTEGER if v.type.size < 4 else LONGINT, 0, max(abs(v.low), abs(v.high)))


def routine_address(reader):
    reader.need('(')
    number = reader.find(reader.name())[1]['number']
    reader.need(')')
    return Value(str(CODE << 16 | number), POINTER)


def length(reader): return Value(f'M[{reader.address(in_brackets(reader)[0])}]', INTEGER, 0, 255)


BUILT_IN = dict(sizeof=size_of, paramcount=lambda r: Value('0', WORD, known=0), chr=as_it_is(CHAR), ord=as_it_is(LONGINT), trunc=as_it_is(LONGINT), lo=low_half, addr=routine_address, length=length, abs=absolute,
                random=lambda r: Value(f'random({r.value(in_brackets(r)[0]).code})', WORD),
                seg=lambda r: Value(f'({r.address(in_brackets(r)[0])} >> 4)', WORD))


def count_up(sign):
    def does(reader, deep):
        v = in_brackets(reader)
        by = reader.value(v[1]).code if len(v) > 1 else '1'
        reader.store_to(deep, v[0], f'{load(v[0].code, v[0].type)} {sign} ({by})')
    return does


def inline(reader, deep):
    while not reader.take(')'): reader.i += 1


def simply(format):
    """A statement whose values are put into a line of Python: {0} is the first one, and {at0} where it is"""
    def does(reader, deep):
        v = in_brackets(reader) if reader.is_('(') else []
        given = {f'at{i}': reader.address(x) for i, x in enumerate(v) if '{at%d}' % i in format}
        reader.put(deep, format.format(*[reader.value(x).code if '{%d}' % i in format else '' for i, x in enumerate(v)], **given))
    return does


DOES = dict(inc=count_up('+'), dec=count_up('-'), inline=inline, writeln=simply('pass'), halt=simply('raise Over'), randomize=simply('randomize()'),
            fillchar=simply('x = {at0}; n = {1}; M[x:x+n] = bytes([{2}])*n'), getmem=simply('getmem({at0}, {1})'), freemem=simply('freemem({at0}, {1})'),
            getintvec=simply('M[{at1}:{at1}+4] = M[{0}*4:{0}*4+4]'), setintvec=simply('M[{0}*4:{0}*4+4] = ({1}).to_bytes(4, "little")'))


# ---- what the program finds when it runs ----------------------------------------------------------------------------------------------------

def whole(a, b): return a // b if (a < 0) == (b < 0) else -(-a // b)          # what is behind the point is left out
def rest(a, b): return a - whole(a, b) * b


class Over(Exception): pass


class Session:
    def __init__(self, reader, program, seed, colours, turns, most):
        self.reader, self.seed, self.usual, self.turns, self.most, self.turn = reader, seed, bytearray(colours), turns, most, 0
        M = self.M = bytearray(reader.store)
        self.colours, self.mode, self.scan, self.beam, self.read_at, self.write_at, self.heap, self.free = bytearray(colours), 3, 0, 0, 0, 0, 0x3500, []
        for i in range(256): M[i * 4:i * 4 + 4] = (0xF000 << 16 | i).to_bytes(4, 'little')
        M[0x41A:0x41E] = b'\x1e\0\x20\0'                 # somebody has hit a key already
        self.names = dict(M=M, top=STACK * 16 + 0x4000, whole=whole, rest=rest, Over=Over, turn=self.next_turn, random=self.random, randomize=self.randomize,
                          getmem=self.getmem, freemem=self.freemem, port=self.port, port_out=self.port_out, service=self.service, call_far=self.call_far,
                          far=lambda at: at >> 4 << 16 | at & 15, near=lambda p: (p >> 16) * 16 + (p & 65535))
        exec(program, self.names)
        skipped = re.compile('old|vir|vaddr|textscr1')
        self.summed = [(at, size) for name, at, size in reader.globals if not skipped.match(name)]

    def run(self):
        try: self.names['main']()
        except Over: pass
        return self.turn

    def next_turn(self):
        if self.turn == len(self.turns) or self.turn == self.most: raise Over
        M, n = self.M, 0
        for at, size in self.summed: n = zlib.crc32(M[at:at + size], n)
        n = zlib.crc32(M[0xB8000:0xB8000 + 4000] if self.mode == 3 else M[0xA0000:0xA0000 + 64000], n)
        n = zlib.crc32(self.colours, n)
        wanted, *keys = self.turns[self.turn].split()
        if n != int(wanted, 16): raise ArithmeticError(f'turn {self.turn}: the sum is {n:08x}, and there it is {wanted}')
        self.turn += 1
        for key in keys:
            self.scan = int(key)
            self.call_far(int.from_bytes(M[36:40], 'little'))

    def call_far(self, address):
        if address >> 16 == CODE: self.names['p_' + self.reader.routines[(address & 65535) - 1]]()

    def randomize(self): pass                             # The number is in the log.
    def random(self, n):
        self.seed = (self.seed * 134775813 + 1) % 2**32
        return n * self.seed >> 32

    def getmem(self, at, size):
        self.M[at:at + 4] = (self.heap << 16).to_bytes(4, 'little')
        self.heap += (size + 15) // 16
    def freemem(self, at, size): self.M[at:at + 4] = bytes(4)

    def port(self, which):
        if which == 0x60: return self.scan
        if which == 0x3DA:
            self.beam ^= 8
            return self.beam
        if which == 0x3C9:
            self.read_at = (self.read_at + 1) % 768
            return self.colours[self.read_at - 1]
        return 0
    def port_out(self, which, n):
        if which == 0x3C7: self.read_at = n * 3
        if which == 0x3C8: self.write_at = n * 3
        if which == 0x3C9:
            self.colours[self.write_at] = n & 63
            self.write_at = (self.write_at + 1) % 768

    def service(self, number, ax, bx, cx, dx, fa, fb):
        if number == 0x10 and ax >> 8 == 0:
            self.mode = ax & 127
            self.colours[:] = self.usual
            if self.mode == 3: self.M[0xB8000:0xC0000] = b' \7' * 0x4000
            else: self.M[0xA0000:0xB0000] = bytes(0x10000)
        elif number == 0x10 and ax == 0x1A00: ax, bx = 0x1A, 8
        elif number == 0x16: fa, fb = self.M[0x41A], self.M[0x41C]
        return ax, bx, cx, dx, fa, fb


def main():
    given = [a for a in sys.argv[1:] if not a.startswith('--')]
    most = int(sys.argv[sys.argv.index('--turns') + 1]) if '--turns' in sys.argv else None
    if most is not None: given.remove(str(most))
    folder, log = given[0], given[1]
    sessions, programs = [], {}
    for line in open(log):
        if '.PAS ' in line: sessions.append((*line.split(), []))
        else: sessions[-1][3].append(line)
    for i, (name, seed, colours, turns) in enumerate(sessions):
        if name not in programs:
            reader = Reader(folder, name, turns)
            text = '\n'.join(reader.out)
            if '--python' in sys.argv: print(text)
            programs[name] = reader, compile(text, name, 'exec')
        begun = time.time()
        try: done = Session(*programs[name], int(seed), bytes.fromhex(colours), turns, most).run()
        except ArithmeticError as wrong: sys.exit(f'session {i + 1}, {name}: {wrong}')
        if done < len(turns) and done != most: sys.exit(f'session {i + 1}, {name}: it has ended after {done} of {len(turns)} turns')
        print(f'session {i + 1}, {name}: the same on {done} turns, in {time.time() - begun:.1f} s', flush=True)


if __name__ == '__main__': main()
