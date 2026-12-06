#!/usr/bin/env python3
"""Translate the alttpr.com (sporchia/alttp_vt_randomizer) item logic into C
for zelda3, for two presets: Default (Open world) and Beginner (Standard world).

The logic is written as PHP closures. This parses the PHP subset used by the
region/boss files, folds the configuration of each alttpr.com preset into
constants, and emits C. Anything it does not understand is an error, so the
generated C either matches the PHP or the build of the generator fails.

Both worlds have the same regions and locations in the same order (only the
Escape region class differs), so the location table is shared and each preset
gets its own table of rule functions.

usage: gen_vt_logic.py <alttp_vt_randomizer/app> <out.c> <out.h>
"""
import os
import re
import sys

APP, OUT_C, OUT_H = sys.argv[1], sys.argv[2], sys.argv[3]

# alttpr.com "Default" preset (config/alttp.php presets.default), as seen by World.
CONFIG_DEFAULT = {
    'logic': 'NoGlitches',
    'difficulty': 'normal',
    'goal': 'ganon',
    'itemPlacement': 'advanced',
    'accessibility': 'items',
    'mode.state': 'open',
    'mode.weapons': 'randomized',
    'item.pool': 'normal',
    'item.functionality': 'normal',
    'crystals.tower': 7,
    'crystals.ganon': 7,
    'enemizer.enemyHealth': 'default',
    'region.requireBetterBow': False,
    'region.requireBetterSword': False,
    'region.forceSkullWoodsKey': False,
    'canDungeonRevive': False,
    'item.Goal.Required': None,
}

# alttpr.com "Beginner" preset (presets.beginner): basic item placement, 100%
# locations, Standard world, assured weapons. World::__construct turns basic
# placement into requireBetterBow/requireBetterSword/forceSkullWoodsKey.
CONFIG_BEGINNER = dict(CONFIG_DEFAULT, **{
    'itemPlacement': 'basic',
    'accessibility': 'locations',
    'mode.state': 'standard',
    'mode.weapons': 'assured',
    'region.requireBetterBow': True,
    'region.requireBetterSword': True,
    'region.forceSkullWoodsKey': True,
})

# (name, world class file, config); the order is the kVtPreset_* order.
PRESETS = [
    ('Default', 'Open.php', CONFIG_DEFAULT),
    ('Beginner', 'Standard.php', CONFIG_BEGINNER),
]
CONFIG = None
PREFIX = ''

# ----------------------------------------------------------------------------
# Tokenizer
TOKEN_RE = re.compile(r'''
    (?P<ws>\s+|//[^\n]*|/\*.*?\*/|\#[^\n]*) |
    (?P<str>'(?:[^'\\]|\\.)*'|"(?:[^"\\]|\\.)*") |
    (?P<num>0x[0-9A-Fa-f]+|\d+\.\d+|\d+) |
    (?P<var>\$[A-Za-z_]\w*) |
    (?P<name>[A-Za-z_\\][\w\\]*) |
    (?P<op>===|!==|==|!=|<=|>=|&&|\|\||->|::|=>|\?\?|[-+*/<>!?:;,.()\[\]{}=&|])
''', re.S | re.X)


class Tok:
    def __init__(self, kind, val):
        self.kind, self.val = kind, val

    def __repr__(self):
        return '%s:%s' % (self.kind, self.val)


def tokenize(s):
    out, pos = [], 0
    while pos < len(s):
        m = TOKEN_RE.match(s, pos)
        if not m:
            raise SyntaxError('bad char at %r' % s[pos:pos + 40])
        pos = m.end()
        kind = m.lastgroup
        if kind == 'ws':
            continue
        val = m.group(kind)
        if kind == 'str':
            val = val[1:-1].replace("\\'", "'").replace('\\"', '"')
        elif kind == 'num':
            val = int(val, 16) if val.startswith('0x') else (float(val) if '.' in val else int(val))
        out.append(Tok(kind, val))
    out.append(Tok('eof', None))
    return out


# ----------------------------------------------------------------------------
# AST (tuples) and parser
class Parser:
    def __init__(self, toks):
        self.t, self.i = toks, 0

    def peek(self, k=0):
        return self.t[self.i + k]

    def next(self):
        t = self.t[self.i]
        self.i += 1
        return t

    def accept(self, val):
        if self.peek().val == val and self.peek().kind in ('op', 'name'):
            self.i += 1
            return True
        return False

    def expect(self, val):
        t = self.next()
        if t.val != val:
            raise SyntaxError('expected %r got %r near %r' % (val, t, self.t[self.i:self.i + 8]))
        return t

    # statements -------------------------------------------------------------
    def block(self):
        self.expect('{')
        stmts = []
        while not self.accept('}'):
            stmts.append(self.statement())
        return stmts

    def statement(self):
        t = self.peek()
        if t.kind == 'name' and t.val == 'return':
            self.next()
            e = self.expr()
            self.expect(';')
            return ('return', e)
        if t.kind == 'name' and t.val == 'if':
            self.next()
            self.expect('(')
            c = self.expr()
            self.expect(')')
            then = self.block() if self.peek().val == '{' else [self.statement()]
            els = []
            if self.peek().kind == 'name' and self.peek().val in ('else', 'elseif'):
                if self.peek().val == 'elseif':
                    self.t[self.i] = Tok('name', 'if')
                    els = [self.statement()]
                else:
                    self.next()
                    if self.peek().kind == 'name' and self.peek().val == 'if':
                        els = [self.statement()]
                    else:
                        els = self.block() if self.peek().val == '{' else [self.statement()]
            return ('if', c, then, els)
        e = self.expr()
        self.expect(';')
        return ('expr', e)

    # expressions ------------------------------------------------------------
    PREC = [
        ('or',), ('and',), ('??',), ('?',), ('||',), ('&&',),
        ('==', '!=', '===', '!=='), ('<', '>', '<=', '>='), ('+', '-', '.'), ('*', '/'),
    ]

    def expr(self):
        return self.assign()

    def assign(self):
        left = self.ternary()
        if self.peek().kind == 'op' and self.peek().val == '=':
            self.next()
            return ('assign', left, self.assign())
        return left

    def ternary(self):
        c = self.binop(4)
        if self.peek().kind == 'op' and self.peek().val == '?':
            self.next()
            a = self.ternary()
            self.expect(':')
            b = self.ternary()
            return ('?', c, a, b)
        return c

    def binop(self, level):
        if level >= len(self.PREC):
            return self.unary()
        left = self.binop(level + 1)
        while True:
            t = self.peek()
            if t.val in self.PREC[level] and t.kind in ('op', 'name'):
                self.next()
                right = self.binop(level + 1)
                left = ('bin', t.val, left, right)
            else:
                return left

    def unary(self):
        t = self.peek()
        if t.kind == 'op' and t.val == '!':
            self.next()
            return ('not', self.unary())
        if t.kind == 'op' and t.val == '-':
            self.next()
            return ('neg', self.unary())
        e = self.postfix()
        if self.peek().kind == 'name' and self.peek().val == 'instanceof':
            self.next()
            cls = self.next()
            return ('instanceof', e, cls.val)
        return e

    def args(self):
        self.expect('(')
        out = []
        while not self.accept(')'):
            out.append(self.expr())
            self.accept(',')
        return out

    def postfix(self):
        e = self.primary()
        while True:
            t = self.peek()
            if t.kind == 'op' and t.val == '->':
                self.next()
                name = self.next().val
                if self.peek().val == '(':
                    e = ('call', e, name, self.args())
                else:
                    e = ('prop', e, name)
            elif t.kind == 'op' and t.val == '[':
                self.next()
                k = self.expr()
                self.expect(']')
                e = ('index', e, k)
            elif t.kind == 'op' and t.val == '(' and e[0] == 'var':
                e = ('invoke', e[1], self.args())
            elif t.kind == 'op' and t.val == '::':
                self.next()
                name = self.next().val
                e = ('static', e[1], name, self.args() if self.peek().val == '(' else None)
            else:
                return e

    def primary(self):
        t = self.next()
        if t.kind == 'num' or t.kind == 'str':
            return ('lit', t.val)
        if t.kind == 'var':
            return ('var', t.val[1:])
        if t.kind == 'op' and t.val == '(':
            e = self.expr()
            self.expect(')')
            return e
        if t.kind == 'op' and t.val == '[':
            items = []
            while not self.accept(']'):
                v = self.expr()
                if self.accept('=>'):  # associative entry: keep the value
                    v = self.expr()
                items.append(v)
                self.accept(',')
            return ('array', items)
        if t.kind == 'name':
            low = t.val.lower()
            if low in ('true', 'false'):
                return ('lit', low == 'true')
            if low == 'null':
                return ('lit', None)
            if t.val == 'function':
                params = self.args()
                uses = []
                if self.peek().kind == 'name' and self.peek().val == 'use':
                    self.next()
                    uses = self.args()
                if self.accept(':'):
                    self.next()  # return type
                return ('closure', [p[1] for p in params], self.block())
            if t.val == 'new':
                cls = self.next().val
                return ('new', cls, self.args())
            if self.peek().val == '(':
                return ('func', t.val, self.args())
            return ('name', t.val)
        raise SyntaxError('unexpected %r near %r' % (t, self.t[self.i:self.i + 8]))


# ----------------------------------------------------------------------------
# Data model
def read(path):
    return open(path, encoding='utf-8').read()


def find_method(src, name):
    m = re.search(r'function\s+%s\s*\([^)]*\)[^{]*\{' % name, src)
    if not m:
        return None
    i = m.end() - 1
    depth, j = 0, i
    in_str = None
    while True:
        c = src[j]
        if in_str:
            if c == '\\':
                j += 2
                continue
            if c == in_str:
                in_str = None
        elif c in '\'"':
            in_str = c
        elif c == '{':
            depth += 1
        elif c == '}':
            depth -= 1
            if depth == 0:
                return src[i:j + 1]
        j += 1


# Items --------------------------------------------------------------------
item_src = read(os.path.join(APP, 'Item.php'))
ITEMS = []      # (name, class, byte)
for m in re.finditer(r"new Item(?:\\([\w\\]+))?\('(\w+)', \[([^\]]*)\]", item_src):
    cls, name, bytes_ = m.group(1) or 'Item', m.group(2), m.group(3)
    first = bytes_.split(',')[0].strip()
    byte = int(first, 16) if first.startswith('0x') else (int(first) if first.isdigit() else -1)
    ITEMS.append((name, cls, byte))
ALIASES = dict(re.findall(r"new ItemAlias\('(\w+)', '(\w+)'", item_src))
for alias, target in ALIASES.items():
    tb = [b for n, c, b in ITEMS if n == target][0]
    tc = [c for n, c, b in ITEMS if n == target][0]
    ITEMS.append((alias, tc, tb))
ITEM_INDEX = {n: i for i, (n, c, b) in enumerate(ITEMS)}
HEALTH_POWER = {m.group(1): float(m.group(2)) for m in re.finditer(r"Upgrade\\Health\('(\w+)', \[[^\]]*\], \$world, ([\d.]+)\)", item_src)}


def item_const(name):
    if name not in ITEM_INDEX:
        raise KeyError('unknown item %s' % name)
    return 'I_%s' % name


# Regions --------------------------------------------------------------------


class Region:
    pass


class Loc:
    pass


REGIONS = []
LOCS = {}
LOC_ORDER = []
REGION_BY_KEY = {}



def class_file(cls):
    return os.path.join(APP, 'Region', cls.replace('\\', '/') + '.php')


def eval_const(node, env=None):
    """Evaluate constructor-time expressions (config lookups, literals)."""
    k = node[0]
    if k == 'lit':
        return node[1]
    if k == 'call' and node[2] == 'config':
        key = node[3][0][1]
        default = eval_const(node[3][1]) if len(node[3]) > 1 else None
        return CONFIG.get(key, default)
    if k == '?':
        return eval_const(node[2]) if eval_const(node[1]) else eval_const(node[3])
    if k == 'not':
        return not eval_const(node[1])
    raise ValueError('cannot evaluate %r' % (node,))


def load_world(world_file):
    """Parses the regions of World/<world_file> and their locations."""
    global REGIONS, LOCS, LOC_ORDER, REGION_BY_KEY
    REGIONS, LOCS, LOC_ORDER = [], {}, []
    world_src = read(os.path.join(APP, 'World', world_file))
    region_list = re.findall(r"'([^']+)' => new Region\\([\w\\]+)\(\$this\)", world_src)
    for key, cls in region_list:
        r = Region()
        r.key, r.cls, r.idx = key, cls, len(REGIONS)
        path = class_file(cls)
        src = read(path)
        parent_src = None
        pm = re.search(r'class \w+ extends Region\\([\w\\]+)', src)
        if pm:
            parent_src = read(class_file(pm.group(1)))
        csrc = src if 'function __construct' in src else parent_src
        r.region_items = []
        m = re.search(r'protected \$region_items = \[(.*?)\];', csrc, re.S)
        if m:
            r.region_items = re.findall(r"'(\w+)'", m.group(1))
        m = re.search(r"protected \$name = '([^']+)'", csrc)
        r.name = m.group(1) if m else key
        # Constructor: locations, boss, prize
        ctor = find_method(csrc, '__construct')
        r.bosses = {}
        for bm in re.finditer(r'\$this->(boss\w*) = Boss::get\("([^"]+)"', ctor):
            r.bosses[bm.group(1)] = bm.group(2)
        r.locs = []
        body_toks = tokenize(ctor)
        # Find "new Location\X(name, [addr...], ...)" with optional surrounding if(config)
        p = Parser(body_toks)
        p.expect('{')
        stmts = []
        while not p.accept('}'):
            stmts.append(p.statement())

        def collect_news(node, out):
            if isinstance(node, tuple):
                if node[0] == 'new' and node[1].startswith('Location\\') or node[0] == 'new' and node[1] == 'Medallion':
                    out.append(node)
                    return
                for x in node[1:]:
                    collect_news(x, out)
            elif isinstance(node, list):
                for x in node:
                    collect_news(x, out)

        def walk_ctor(stmts):
            for s in stmts:
                if s[0] == 'if':
                    walk_ctor(s[2] if eval_const(s[1]) else s[3])
                    continue
                news = []
                collect_news(s, news)
                for n in news:
                    l = Loc()
                    l.type = n[1].replace('Location\\', '')
                    l.name = n[2][0][1]
                    addrs = n[2][1][1]
                    l.address = 0
                    for a in addrs:
                        try:
                            v = eval_const(a)
                        except ValueError:
                            continue
                        if isinstance(v, int) and not isinstance(v, bool):
                            l.address = v
                            break
                    l.region = r
                    l.req = l.fill = l.always = None
                    l.init_item = None
                    r.locs.append(l)
                # prize / fixed items set in constructor
                if s[0] == 'expr' and s[1][0] == 'call' and s[1][2] == 'setItem':
                    tgt = s[1][1]
                    it = s[1][3][0]
                    assert it[0] == 'static' and it[2] == 'get', it
                    name = it[3][0][1]
                    if tgt == ('prop', ('var', 'this'), 'prize_location'):
                        r.prize_init = name
                    else:
                        assert tgt[0] == 'index'
                        r.fixed = getattr(r, 'fixed', []) + [(tgt[2][1], name)]
                if s[0] == 'expr' and s[1][0] == 'assign' and s[1][1] == ('prop', ('var', 'this'), 'prize_location'):
                    r.prize_loc = s[1][2][2][1]
        walk_ctor(stmts)
        for l in r.locs:
            LOCS[l.name] = l
            LOC_ORDER.append(l)
        for nm, it in getattr(r, 'fixed', []):
            LOCS[nm].init_item = it
        if hasattr(r, 'prize_init'):
            LOCS[r.prize_loc].init_item = r.prize_init
        r.src = src
        r.parent_src = parent_src
        REGIONS.append(r)

    REGION_BY_KEY = {r.key: r for r in REGIONS}

# ----------------------------------------------------------------------------
# Code generation
class C:
    """A generated C expression (string) as opposed to a folded constant."""

    def __init__(self, s):
        self.s = s

    def __repr__(self):
        return 'C(%s)' % self.s


def to_c(v):
    if isinstance(v, C):
        return v.s
    if isinstance(v, bool):
        return '1' if v else '0'
    if v is None:
        return '0'
    if isinstance(v, (int, float)):
        return repr(v)
    raise ValueError('cannot emit %r' % (v,))


def truthy(v):
    if isinstance(v, C):
        return None
    return bool(v)


def item_class_flag(cls):
    cls = cls.replace('Item\\', '').replace('\\ALttP\\', '').replace('::class', '')
    return {
        'Key': 'IC_KEY', 'BigKey': 'IC_BIGKEY', 'Map': 'IC_MAP', 'Compass': 'IC_COMPASS',
        'Sword': 'IC_SWORD', 'Bottle': 'IC_BOTTLE', 'Crystal': 'IC_CRYSTAL', 'Pendant': 'IC_PENDANT',
    }[cls]


HELPERS = {
    'canLiftRocks': 'CanLiftRocks', 'canLiftDarkRocks': 'CanLiftDarkRocks', 'canLightTorches': 'CanLightTorches',
    'canMeltThings': 'CanMeltThings', 'canFly': 'CanFly', 'canSpinSpeed': 'CanSpinSpeed',
    'canAcquireFairy': 'CanAcquireFairy', 'canBunnyRevive': 'CanBunnyRevive', 'canShootArrows': 'CanShootArrows',
    'canBlockLasers': 'CanBlockLasers', 'canExtendMagic': 'CanExtendMagic', 'hasHealth': 'HasHealth',
    'canKillEscapeThings': 'CanKillEscapeThings', 'canKillMostThings': 'CanKillMostThings',
    'canBombThings': 'CanBombThings', 'canGetGoodBee': 'CanGetGoodBee', 'hasSword': 'HasSword',
    'hasArmor': 'HasArmor', 'hasBottle': 'HasBottle', 'hasABottle': 'HasABottle', 'bottleCount': 'BottleCount',
}


class Gen:
    def __init__(self, region, kind):
        self.region = region
        self.kind = kind          # 'req' (locations, items) or 'fill'/'always' (item, ...) or 'boss'
        self.local_vars = {}

    def loc_ref(self, node):
        # $this->locations["X"] / $locations["X"]
        if node[0] == 'index' and node[1] in (('prop', ('var', 'this'), 'locations'), ('var', 'locations')):
            name = node[2][1]
            if name not in LOCS:
                raise KeyError('unknown location %r' % name)
            return 'L_%d' % LOC_ORDER.index(LOCS[name])
        if node == ('prop', ('var', 'this'), 'prize_location'):
            return 'L_%d' % LOC_ORDER.index(LOCS[self.region.prize_loc])
        return None

    def item_get(self, node):
        if node[0] == 'static' and node[1] == 'Item' and node[2] == 'get':
            return item_const(node[3][0][1])
        return None

    def ex(self, n):
        k = n[0]
        if k == 'lit':
            return n[1]
        if k == 'not':
            v = self.ex(n[1])
            return (not v) if not isinstance(v, C) else C('!(%s)' % v.s)
        if k == 'neg':
            v = self.ex(n[1])
            return -v if not isinstance(v, C) else C('-(%s)' % v.s)
        if k == '?':
            c = self.ex(n[1])
            if not isinstance(c, C):
                return self.ex(n[2]) if c else self.ex(n[3])
            a, b = self.ex(n[2]), self.ex(n[3])
            return C('((%s) ? (%s) : (%s))' % (c.s, to_c(a), to_c(b)))
        if k == 'bin':
            op = n[1]
            if op in ('&&', 'and'):
                a = self.ex(n[2])
                if truthy(a) is False:
                    return False
                b = self.ex(n[3])
                if truthy(a) is True:
                    return bool(b) if not isinstance(b, C) else b
                if truthy(b) is False:
                    return False
                if truthy(b) is True:
                    return a
                return C('(%s && %s)' % (a.s, b.s))
            if op in ('||', 'or'):
                a = self.ex(n[2])
                if truthy(a) is True:
                    return True
                b = self.ex(n[3])
                if truthy(a) is False:
                    return bool(b) if not isinstance(b, C) else b
                if truthy(b) is True:
                    return True
                if truthy(b) is False:
                    return a
                return C('(%s || %s)' % (a.s, b.s))
            # item comparisons: $item == Item::get('X')
            for side, other in ((n[2], n[3]), (n[3], n[2])):
                if side == ('var', 'item') and op in ('==', '!=', '===', '!=='):
                    ic = self.item_get(other)
                    if ic:
                        return C('(item %s %s)' % ('==' if op in ('==', '===') else '!=', ic))
            a, b = self.ex(n[2]), self.ex(n[3])
            if not isinstance(a, C) and not isinstance(b, C):
                return {
                    '==': lambda: a == b, '===': lambda: a == b, '!=': lambda: a != b, '!==': lambda: a != b,
                    '<': lambda: a < b, '>': lambda: a > b, '<=': lambda: a <= b, '>=': lambda: a >= b,
                    '+': lambda: a + b, '-': lambda: a - b, '*': lambda: a * b, '/': lambda: a / b,
                }[op]()
            if isinstance(a, str) or isinstance(b, str):
                raise ValueError('runtime string comparison %r' % (n,))
            cop = {'===': '==', '!==': '!='}.get(op, op)
            return C('(%s %s %s)' % (to_c(a), cop, to_c(b)))
        if k == 'instanceof':
            assert n[1] == ('var', 'item'), n
            return C('(ItemClass(item) & %s)' % item_class_flag(n[2]))
        if k == 'invoke':
            fn = LOCAL_CLOSURES[(self.region.idx, n[1])]
            return C('%s()' % fn)
        if k == 'func':
            if n[1] == 'is_a':
                assert n[2][0] == ('var', 'item')
                return C('(ItemClass(item) & %s)' % item_class_flag(n[2][1][1] if n[2][1][0] == 'static' else n[2][1][1]))
            if n[1] == 'in_array':
                needle, arr = n[2][0], n[2][1]
                assert arr[0] == 'array'
                nv = self.ex(needle) if needle != ('var', 'item') and not (needle[0] == 'call' and needle[2] == 'getItem') else None
                parts = []
                for a in arr[1]:
                    ic = self.item_get(a)
                    if needle == ('var', 'item'):
                        parts.append('item == %s' % ic)
                    elif needle[0] == 'call' and needle[2] == 'getItem':
                        parts.append('LocItem(%s) == %s' % (self.loc_ref(needle[1]), ic))
                    else:
                        v = self.ex(a)
                        if not isinstance(nv, C) and not isinstance(v, C):
                            if nv == v:
                                return True
                            continue
                        raise ValueError('in_array %r' % (n,))
                if not parts:
                    return False
                return C('(%s)' % ' || '.join(parts))
            raise ValueError('func %r' % (n,))
        if k == 'call':
            obj, meth, args = n[1], n[2], n[3]
            if meth == 'config':
                key = args[0][1]
                default = self.ex(args[1]) if len(args) > 1 else None
                return CONFIG.get(key, default)
            if obj == ('var', 'items'):
                if meth == 'has':
                    nm = args[0][1]
                    cnt = self.ex(args[1]) if len(args) > 1 else 1
                    if not isinstance(cnt, C) and cnt == 0:
                        return True
                    return C('Has(%s, %s)' % (item_const(nm), to_c(cnt)))
                if meth in HELPERS:
                    cargs = [to_c(self.ex(a)) for a in args if a not in (('prop', ('var', 'this'), 'world'), ('var', 'world'))]
                    defaults = {'canShootArrows': ['1'], 'hasSword': ['1'], 'canExtendMagic': ['2.0'],
                                'canKillMostThings': ['5'], 'hasArmor': ['1'], 'hasBottle': ['1']}
                    if meth in defaults and not cargs:
                        cargs = defaults[meth]
                    return C('%s(%s)' % (HELPERS[meth], ', '.join(cargs)))
                raise ValueError('items->%s' % meth)
            if obj == ('var', 'locations') and meth == 'itemInLocations':
                ic = self.item_get(args[0])
                parts = []
                for a in args[1][1]:
                    nm = a[1]
                    if nm not in LOCS:
                        raise KeyError(nm)
                    parts.append('LocItem(L_%d) == %s' % (LOC_ORDER.index(LOCS[nm]), ic))
                return C('(%s)' % ' || '.join(parts))
            lr = self.loc_ref(obj)
            if lr:
                if meth == 'hasItem':
                    if args:
                        return C('(LocItem(%s) == %s)' % (lr, self.item_get(args[0])))
                    return C('(LocItem(%s) != I_NONE)' % lr)
                if meth == 'canAccess':
                    if args and args[0][0] == 'call' and args[0][2] == 'collectItems':
                        return C('LocCanAccessWithCollected(%s)' % lr)
                    return C('LocCanAccess(%s)' % lr)
                raise ValueError('loc->%s' % meth)
            if meth == 'canEnter':
                if obj == ('var', 'this'):
                    return C('RegionCanEnter(R_%d)' % self.region.idx)
                if obj[0] == 'call' and obj[2] == 'getRegion':
                    rk = obj[3][0][1]
                    return C('RegionCanEnter(R_%d)' % REGION_BY_KEY[rk].idx)
            if meth == 'canBeat':
                if obj[0] == 'prop' and obj[1] == ('var', 'this'):
                    boss = self.region.bosses[obj[2]]
                    return C('%sBoss_%s()' % (PREFIX, re.sub(r'\W', '', boss)))
            raise ValueError('call %r' % (n,))
        raise ValueError('expr %r' % (n,))

    def stmts(self, stmts, indent='  '):
        out = []
        for s in stmts:
            if s[0] == 'return':
                out.append('%sreturn %s;' % (indent, to_c(self.ex(s[1]))))
            elif s[0] == 'if':
                c = self.ex(s[1])
                if not isinstance(c, C):
                    out += self.stmts(s[2] if c else s[3], indent)
                    continue
                out.append('%sif (%s) {' % (indent, c.s))
                out += self.stmts(s[2], indent + '  ')
                if s[3]:
                    out.append('%s} else {' % indent)
                    out += self.stmts(s[3], indent + '  ')
                out.append('%s}' % indent)
            else:
                raise ValueError('stmt %r' % (s,))
        return out


FUNCS = []


def emit_closure(region, closure, kind, fname):
    assert closure[0] == 'closure', closure
    g = Gen(region, kind)
    body = g.stmts(closure[2])
    if kind == 'req':
        sig = 'static bool %s(void)' % fname
    else:
        sig = 'static bool %s(int item)' % fname
    FUNCS.append('%s {\n%s\n  return false;\n}\n' % (sig, '\n'.join(body)))
    return fname


REGION_ENTER = {}
LOCAL_CLOSURES = {}
REGION_COMPLETE = {}


def process_initialize(r):
    src = r.src
    body = find_method(src, 'initalize')
    if body is None and r.parent_src:
        body = find_method(r.parent_src, 'initalize')
    if body is None:
        return
    p = Parser(tokenize(body))
    p.expect('{')
    stmts = []
    while not p.accept('}'):
        stmts.append(p.statement())
    process_stmts(r, stmts)


def process_stmts(r, stmts):
    for s in stmts:
        if s[0] == 'return':
            continue
        if s[0] == 'if':
            process_stmts(r, s[2] if eval_const(s[1]) else s[3])
            continue
        e = s[1]
        if s[0] == 'expr' and e[0] == 'assign':
            tgt = e[1]
            if tgt == ('prop', ('var', 'this'), 'can_enter'):
                REGION_ENTER[r.idx] = emit_closure(r, e[2], 'req', PREFIX + 'Enter_%d' % r.idx)
            elif tgt[0] == 'var':
                LOCAL_CLOSURES[(r.idx, tgt[1])] = emit_closure(r, e[2], 'req', PREFIX + 'Local_%d_%s' % (r.idx, tgt[1]))
            elif tgt == ('prop', ('var', 'this'), 'can_complete'):
                REGION_COMPLETE[r.idx] = emit_closure(r, e[2], 'req', PREFIX + 'Complete_%d' % r.idx)
            else:
                raise ValueError('assign %r' % (tgt,))
            continue
        # chained setters on a location / shop
        chain = []
        while e[0] == 'call' and e[2] in ('setRequirements', 'setFillRules', 'setAlwaysAllow'):
            chain.append((e[2], e[3][0]))
            e = e[1]
        if e[0] == 'index' and e[1] == ('prop', ('var', 'this'), 'shops'):
            continue
        if not chain:
            raise ValueError('statement %r' % (s,))
        if e == ('prop', ('var', 'this'), 'prize_location'):
            lname = r.prize_loc
        else:
            assert e[0] == 'index' and e[1] == ('prop', ('var', 'this'), 'locations'), e
            lname = e[2][1]
        l = LOCS[lname]
        li = LOC_ORDER.index(l)
        for meth, arg in chain:
            if arg == ('prop', ('var', 'this'), 'can_complete'):
                l.req = 'COMPLETE:%d' % r.idx
                continue
            kind = {'setRequirements': 'req', 'setFillRules': 'fill', 'setAlwaysAllow': 'always'}[meth]
            fn = emit_closure(r, arg, kind, PREFIX + '%s_%d' % (kind.capitalize(), li))
            setattr(l, kind, fn)


def process_world():
    for r in REGIONS:
        try:
            process_initialize(r)
        except Exception:
            sys.stderr.write('while processing region %s (%s)\n' % (r.key, r.cls))
            raise

    # Bosses
    boss_src = read(os.path.join(APP, 'Boss.php'))
    bosses = []
    for m in re.finditer(r'new static\("([^"]+)", "[^"]*", (function \(\$locations, \$items\)( use \(\$world\))? \{)', boss_src):
        name = m.group(1)
        start = m.start(2)
        p = Parser(tokenize(boss_src[start:]))
        clo = p.primary()
        g = Gen(None, 'req')
        # bosses refer to $world->config(...)
        body = g.stmts(clo[2])
        fn = PREFIX + 'Boss_%s' % re.sub(r'\W', '', name)
        bosses.append(fn)
        FUNCS.append('static bool %s(void) {\n%s\n  return false;\n}\n' % (fn, '\n'.join(body)))
    return bosses


# ----------------------------------------------------------------------------
# Output
def cstr(s):
    return '"%s"' % s.replace('\\', '\\\\').replace('"', '\\"')


def loc_key(l):
    return (l.name, l.address, l.region.idx, l.type, l.init_item)


BUILT = []  # per preset: dict with regions, locs, region_enter, region_complete, bosses, funcs
for pname, world_file, cfg in PRESETS:
    CONFIG = cfg
    PREFIX = pname[0] + '_'
    FUNCS, REGION_ENTER, LOCAL_CLOSURES, REGION_COMPLETE = [], {}, {}, {}
    load_world(world_file)
    bosses = process_world()
    BUILT.append(dict(name=pname, world=world_file, regions=REGIONS, locs=LOC_ORDER,
                      enter=REGION_ENTER, complete=REGION_COMPLETE, bosses=bosses, funcs=FUNCS))

# The location table is shared: every preset must have the same regions and locations.
base = BUILT[0]
for b in BUILT[1:]:
    if [(r.key, r.region_items) for r in b['regions']] != [(r.key, r.region_items) for r in base['regions']]:
        raise SystemExit('regions of %s differ from %s' % (b['name'], base['name']))
    if [loc_key(l) for l in b['locs']] != [loc_key(l) for l in base['locs']]:
        raise SystemExit('locations of %s differ from %s' % (b['name'], base['name']))
REGIONS, LOC_ORDER = base['regions'], base['locs']

LOC_TYPES = sorted(set(l.type for l in LOC_ORDER))

h = []
h.append('// AUTO-GENERATED by tools/gen_vt_logic.py from alttp_vt_randomizer. Do not edit.')
h.append('#pragma once')
h.append('enum {')
h.append('  I_NONE = -1,')
for i, (n, c, b) in enumerate(ITEMS):
    h.append('  I_%s = %d,' % (n, i))
h.append('  I_COUNT = %d,' % len(ITEMS))
h.append('};')
h.append('enum {')
for t in LOC_TYPES:
    h.append('  LT_%s,' % t.replace('\\', '_'))
h.append('};')
h.append('enum { kVtNumLocations = %d, kVtNumRegions = %d };' % (len(LOC_ORDER), len(REGIONS)))
h.append('enum {')
for b in BUILT:
    h.append('  kVtPreset_%s,  // World/%s' % (b['name'], b['world']))
h.append('  kVtNumPresets,')
h.append('};')
open(OUT_H, 'w').write('\n'.join(h) + '\n')

c = []
c.append('// AUTO-GENERATED by tools/gen_vt_logic.py from alttp_vt_randomizer (MIT). Do not edit.')
c.append('// Presets: Default (Open world, advanced placement, items accessibility) and')
c.append('// Beginner (Standard world, basic placement, locations accessibility); no glitches.')
c.append('#include "rando_vt.h"')
c.append('')
c.append('const VtItemInfo kVtItems[I_COUNT] = {')
for n, cls, b in ITEMS:
    flags = []
    base_cls = cls.split('\\')[0]
    if base_cls in ('Key',): flags.append('IC_KEY')
    if base_cls in ('BigKey',): flags.append('IC_BIGKEY')
    if base_cls in ('Map',): flags.append('IC_MAP')
    if base_cls in ('Compass',): flags.append('IC_COMPASS')
    if base_cls in ('Sword',): flags.append('IC_SWORD')
    if base_cls in ('Bottle',): flags.append('IC_BOTTLE')
    if base_cls in ('Crystal',): flags.append('IC_CRYSTAL')
    if base_cls in ('Pendant',): flags.append('IC_PENDANT')
    if base_cls in ('Medallion',): flags.append('IC_MEDALLION')
    if base_cls in ('Event',): flags.append('IC_EVENT')
    if base_cls in ('Armor',): flags.append('IC_ARMOR')
    if cls == 'Upgrade\\Health': flags.append('IC_HEALTH')
    q = int(round(HEALTH_POWER.get(n, 0) * 4))
    c.append('  {%s, %d, %s, %d},' % (cstr(n), b, ' | '.join(flags) or '0', q))
c.append('};')
c.append('')
for i in range(len(REGIONS)):
    c.append('#define R_%d %d' % (i, i))
for i in range(len(LOC_ORDER)):
    c.append('#define L_%d %d' % (i, i))
c.append('')
c.append('#include "rando_vt_logic_helpers.h"')
c.append('')
for b in BUILT:
    for fn in b['bosses']:
        c.append('static bool %s(void);' % fn)
    for r in REGIONS:
        if r.idx in b['enter']:
            c.append('static bool %s(void);' % b['enter'][r.idx])
        if r.idx in b['complete']:
            c.append('static bool %s(void);' % b['complete'][r.idx])
c.append('')
nfuncs = 0
for b in BUILT:
    c.append('// ---- %s ----' % b['name'])
    c += b['funcs']
    nfuncs += len(b['funcs'])
c.append('const VtRegion kVtRegionTables[kVtNumPresets][kVtNumRegions] = {')
for b in BUILT:
    c.append('  {  // %s' % b['name'])
    for r in b['regions']:
        lst = ', '.join(item_const(x) for x in r.region_items) + (', ' if r.region_items else '') + 'I_NONE'
        c.append('    {%s, %s, %s, {%s}},' % (cstr(r.key), b['enter'].get(r.idx, 'NULL'),
                                             b['complete'].get(r.idx, 'NULL'), lst))
    c.append('  },')
c.append('};')
c.append('')
c.append('const VtLocation kVtLocationTables[kVtNumPresets][kVtNumLocations] = {')
for b in BUILT:
    c.append('  {  // %s' % b['name'])
    for l in b['locs']:
        req = l.req
        if req and req.startswith('COMPLETE:'):
            req = b['complete'][int(req.split(':')[1])]
        c.append('    {%s, 0x%x, %d, LT_%s, %s, %s, %s, %s},' % (
            cstr(l.name), l.address, l.region.idx, l.type.replace('\\', '_'),
            req or 'NULL', l.fill or 'NULL', l.always or 'NULL',
            item_const(l.init_item) if l.init_item else 'I_NONE'))
    c.append('  },')
c.append('};')
open(OUT_C, 'w').write('\n'.join(c) + '\n')
print('items %d, regions %d, locations %d, presets %d, functions %d' % (
    len(ITEMS), len(REGIONS), len(LOC_ORDER), len(BUILT), nfuncs))
