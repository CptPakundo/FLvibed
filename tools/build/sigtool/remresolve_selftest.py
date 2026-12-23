"""The game-free check of remresolve.py: synthetic 64-bit images, no game file.

Builds small PE32+ images by hand (code, strings, an import, RTTI with a vtable, .pdata with a chained fragment and a leaf
function outside it), learns recipes from one layout and resolves them in another (every function moved), then checks
that the resolver fails closed: an ambiguous string gives no address, contradicting recipes give no address, a 32-bit
image is refused.
Run: research\\tools\\ocr\\.venv\\Scripts\\python.exe -I tools\\build\\sigtool\\remresolve_selftest.py   (exit 0 = pass)
"""
import importlib.util
import os
import struct
import sys

spec = importlib.util.spec_from_file_location('remresolve', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'remresolve.py'))
rr = importlib.util.module_from_spec(spec)
spec.loader.exec_module(rr)

BASE = 0x140000000
TEXT, RDATA, PDATA = 0x1000, 0x3000, 0x5000
CLASS = '.?AVWidget@Ui@@'   # a nested class name: the '@' inside must survive the recipe text


def build(order, dup=False, move_alpha=False, pad=0, machine=0x8664):
    """A PE32+ image. order: the functions' order in .text; pad: filler bytes before the first one (shifts every address).
    dup: a new function also references "unique alpha"; move_alpha: "unique alpha" moves from Str to Other."""
    # .rdata: strings, unwind infos, RTTI, vtable, the import
    rd = bytearray()
    lab = {}

    def put(name, data, align=1):
        while len(rd) % align:
            rd.append(0)
        lab[name] = RDATA + len(rd)
        rd.extend(data)

    put('s_alpha', b'unique alpha\0')
    put('s_beta', b'shared beta\0')
    put('s_gamma', b'cold gamma\0')
    put('uw_plain', b'\x01\x00\x00\x00', 4)
    put('td', b'\0' * 16 + CLASS.encode() + b'\0', 8)
    put('dll', b'kernel32.dll\0')
    put('hint', b'\0\0Sleep\0', 2)
    put('oft', struct.pack('<QQ', lab['hint'], 0), 8)
    put('iat', struct.pack('<QQ', lab['hint'], 0), 8)
    put('imp', b'\0' * 40, 4)          # descriptor + terminator, filled below
    put('col', b'\0' * 24, 4)          # complete object locator, filled below
    put('vtmeta', b'\0' * 8, 8)        # the locator pointer before the vtable
    put('vt', b'\0' * 16, 8)           # two slots, filled below
    put('uw_chain', b'\0' * 16, 4)     # a chained unwind info, filled below
    while len(rd) % 16:
        rd.append(0)

    # .text: the functions, CC-padded to 16
    funcs = {
        'Str': [('lea', 's_beta' if move_alpha else 's_alpha'), ('call', 'Leaf'), ('call', 'Helper'), ('ret',)],
        'Cold': [('lea', 's_gamma'), ('ret',)],
        'Helper': [('call', 'Leaf'), ('ret',)],
        'Virt': [('calliat', 'iat'), ('lea2', 's_beta'), ('ret',)],
        'Other': [('lea', 's_alpha' if move_alpha else 's_beta'), ('ret',)],
        'Leaf': [('xor',), ('ret',)],
    }
    if dup:
        funcs['Dup'] = [('lea', 's_alpha'), ('ret',)]
        order = order + ['Dup']
    tx = bytearray(b'\xcc' * pad)
    fix = []
    for name in order:
        while len(tx) % 16:
            tx.append(0xcc)
        lab[name] = TEXT + len(tx)
        for ins in funcs[name]:
            if ins[0] == 'lea':
                tx += b'\x48\x8d\x0d'; fix.append((len(tx), ins[1])); tx += b'\0' * 4
            elif ins[0] == 'lea2':
                tx += b'\x48\x8d\x15'; fix.append((len(tx), ins[1])); tx += b'\0' * 4
            elif ins[0] == 'call':
                tx += b'\xe8'; fix.append((len(tx), ins[1])); tx += b'\0' * 4
            elif ins[0] == 'calliat':
                tx += b'\xff\x15'; fix.append((len(tx), ins[1])); tx += b'\0' * 4
            elif ins[0] == 'xor':
                tx += b'\x33\xc0'
            elif ins[0] == 'ret':
                tx += b'\xc3'
        lab[name + '_end'] = TEXT + len(tx)
    while len(tx) % 16:
        tx.append(0xcc)
    for at, target in fix:  # rel32 from the end of the 4-byte field (every instruction here ends there)
        struct.pack_into('<i', tx, at, lab[target] - (TEXT + at + 4))

    def wr(name, off, fmt, *vals):
        struct.pack_into(fmt, rd, lab[name] - RDATA + off, *vals)

    wr('imp', 0, '<IIIII', lab['oft'], 0, 0, lab['dll'], lab['iat'])
    wr('col', 0, '<IIIIII', 1, 0, 0, lab['td'], 0, lab['col'])
    wr('vtmeta', 0, '<Q', BASE + lab['col'])
    wr('vt', 0, '<QQ', BASE + lab['Helper'], BASE + lab['Virt'])
    # the cold fragment of Str: UNWIND_INFO version 1, flags CHAININFO (4), no codes, then Str's RUNTIME_FUNCTION
    wr('uw_chain', 0, '<BBBB', 1 | (4 << 3), 0, 0, 0)
    wr('uw_chain', 4, '<III', lab['Str'], lab['Str_end'], lab['uw_plain'])

    # .pdata: every function but Leaf (a leaf function needs no unwind data)
    pd = bytearray()
    ents = [(lab[n], lab[n + '_end'], lab['uw_chain'] if n == 'Cold' else lab['uw_plain']) for n in order if n != 'Leaf']
    for b, e, u in sorted(ents):
        pd += struct.pack('<III', b, e, u)

    # headers
    secs = [(b'.text', TEXT, tx, 0x60000020), (b'.rdata', RDATA, rd, 0x40000040), (b'.pdata', PDATA, pd, 0x40000040)]
    size_image = PDATA + 0x1000
    hdr = bytearray(0x400)
    hdr[0:2] = b'MZ'
    struct.pack_into('<I', hdr, 0x3c, 0x40)
    hdr[0x40:0x44] = b'PE\0\0'
    struct.pack_into('<HHIIIHH', hdr, 0x44, machine, len(secs), 0, 0, 0, 240, 0x22)
    opt = 0x58
    struct.pack_into('<H', hdr, opt, 0x20b)
    struct.pack_into('<Q', hdr, opt + 24, BASE)
    struct.pack_into('<II', hdr, opt + 32, 0x1000, 0x200)
    struct.pack_into('<II', hdr, opt + 56, size_image, 0x400)
    struct.pack_into('<I', hdr, opt + 108, 16)
    struct.pack_into('<II', hdr, opt + 112 + 8 * 1, lab['imp'], 40)
    struct.pack_into('<II', hdr, opt + 112 + 8 * 3, PDATA, len(pd))
    raw = bytearray()
    rp = 0x400
    for i, (n, va, data, ch) in enumerate(secs):
        o = opt + 240 + 40 * i
        hdr[o:o + 8] = n.ljust(8, b'\0')
        rs = (len(data) + 0x1ff) & ~0x1ff
        struct.pack_into('<IIII', hdr, o + 8, len(data), va, rs, rp)
        struct.pack_into('<I', hdr, o + 36, ch)
        raw += bytes(data) + b'\0' * (rs - len(data))
        rp += rs
    return bytes(hdr) + bytes(raw), lab


failures = []


def check(cond, what):
    print(('ok    ' if cond else 'FAIL  ') + what)
    if not cond:
        failures.append(what)


A_ORDER = ['Str', 'Helper', 'Virt', 'Other', 'Leaf', 'Cold']
B_ORDER = ['Other', 'Leaf', 'Cold', 'Virt', 'Helper', 'Str']   # every function moves

img_a, lab_a = build(A_ORDER)
a = rr.Analysis(rr.Image(img_a, 'A'))
check(a.func_of(lab_a['Cold']) == lab_a['Str'], 'a chained .pdata fragment folds into its primary function')
check('s:cold gamma' in a.ftok.get(lab_a['Str'], ()), "the fragment's string counts for the primary function")
check('i:kernel32.dll!Sleep' in a.ftok.get(lab_a['Virt'], ()), 'an import called through the IAT is a token of its caller')
check(a.callees.get(lab_a['Str']) == [lab_a['Leaf'], lab_a['Helper']], 'calls in code order, the leaf function (no .pdata) included')
check(a.vtables.get((CLASS, 0)) == [lab_a['vt']], 'the RTTI vtable is found by its class name')

L = rr.Learner(a)
learned = {n: L.learn(lab_a[n]) for n in ('Str', 'Helper', 'Virt', 'Leaf')}
for n, rs in learned.items():
    check(bool(rs), '%s: recipes learned (%s)' % (n, ', '.join(r.text() for r in rs)))
check(any(r.kind == 'slot' for r in learned['Virt']), 'Virt: a vtable slot recipe')
check(all(r.kind in ('call', 'caller') for r in learned['Leaf']), 'Leaf (no strings, not in a vtable): only call-graph recipes')
for n, rs in learned.items():
    for r in rs:
        t = r.text()
        check(rr.Recipe.parse(t).text() == t, 'recipe text round trip: ' + t)

img_b, lab_b = build(B_ORDER, pad=0x60)
b = rr.Analysis(rr.Image(img_b, 'B'))
check(all(lab_a[n] != lab_b[n] for n in A_ORDER), 'every function sits at another address in B')
for n, rs in learned.items():
    rva, st, conf, det = rr.resolve(rs, b)
    check(rva == lab_b[n] and st == 'resolved', '%s resolves in the moved build B: 0x%X -> 0x%X (%s %s, %s)' % (
        n, lab_a[n], rva or 0, st, conf, det))
rva, st, conf, det = rr.resolve([rr.Recipe('vt', arg=(CLASS, 0))], b)
check(rva == lab_b['vt'] and conf == 'certain', 'the vtable resolves in B, certain')

# fail closed: "unique alpha" now in two functions -> that recipe alone is ambiguous and gives no address; with the
# other recipes (the cold fragment's string, the call graph) the intersection still names Str
img_c, lab_c = build(B_ORDER, dup=True)
c = rr.Analysis(rr.Image(img_c, 'C'))
alpha_only = [r for r in learned['Str'] if r.kind == 'tok' and 's:unique alpha' in r.arg]
check(bool(alpha_only), 'Str has a recipe on "unique alpha"')
rva, st, conf, det = rr.resolve(alpha_only, c)
check(rva is None and st == 'ambiguous', 'a string now in two functions gives no address (%s %s)' % (st, det))
rva, st, conf, det = rr.resolve(learned['Str'], c)
check(rva == lab_c['Str'], 'the other recipes still single Str out in C (%s %s)' % (st, det))

# fail closed: "unique alpha" moved to another function while "cold gamma" stayed -> conflict, no address
img_d, lab_d = build(B_ORDER, move_alpha=True)
d = rr.Analysis(rr.Image(img_d, 'D'))
rva, st, conf, det = rr.resolve(learned['Str'], d)
check(rva is None and st == 'conflict', 'contradicting recipes give no address (%s %s)' % (st, det))

# the per-patch check (drift): A -> B (every function moved) changes nothing; A -> D (a string moved: Str's recipes
# contradict) is LOST; A -> C ("unique alpha" in a second function: Str still found, by fewer recipes) is WEAKER
order = list(learned)
syms = {n: {'kind': 'Code', 'recipes': rs} for n, rs in learned.items()}
rep_b = dict((s, ch) for s, ch, det in rr.drift_report(order, syms, a, b))
check(all(ch == 'same' for ch in rep_b.values()), 'drift A -> B (all moved): every symbol the same (%s)' % rep_b)
rep_d = dict((s, ch) for s, ch, det in rr.drift_report(order, syms, a, d))
check(rep_d.get('Str') == 'LOST', 'drift A -> D: Str LOST (%s)' % rep_d.get('Str'))
rep_c = dict((s, ch) for s, ch, det in rr.drift_report(order, syms, a, c))
check(rep_c.get('Str') == 'WEAKER', 'drift A -> C: Str WEAKER, found by fewer recipes (%s)' % rep_c.get('Str'))
check(rep_c.get('Leaf') == 'same' and rep_c.get('Helper') == 'same', 'drift A -> C: the untouched functions the same')
# a function that resolves but became another one (its fingerprint): DRIFT
p = rr.resolve_one(syms, 'Str', a)
fake = (p[4][0] * 3,) + p[4][1:]
check(rr.drifted(p[4], fake), 'a function three times its size counts as a drift')

# twin pairs (class Twins) on a hand-made 1.1 side: Str's twin by its unique string, Helper by the call graph (Str
# calls it in both; the score: Leaf, paired by its unique constant, is a paired callee of both)
f11 = {0x100: dict(size=0x20, callees=[0x200, 0x300], strs={'unique alpha'}, imps=set(), consts=set()),
       0x200: dict(size=0x10, callees=[], strs=set(), imps=set(), consts={'i12345', 'i23456'}),
       0x300: dict(size=0x10, callees=[0x200], strs=set(), imps=set(), consts=set())}
remf = {lab_b['Leaf']: dict(size=4, callees=[], strs=set(), imps=set(), consts={'i12345', 'i23456'})}
tw = rr.Twins(b, f11, remf, min_score=2)
tw.unique()
check(tw.pairs.get(0x100, (None,))[0] == lab_b['Str'], 'twins: a string in one function of each side pairs them')
check(tw.pairs.get(0x200, (None,))[0] == lab_b['Leaf'], 'twins: two unique constants pair a function with no string')
tw.calls()
check(tw.pairs.get(0x300, (None,))[0] == lab_b['Helper'], 'twins: the call graph pairs Helper (a callee of Str, the caller of Leaf)')
f11b = dict(f11)
f11b[0x400] = dict(size=0x10, callees=[], strs={'unique alpha'}, imps=set(), consts=set())
tw2 = rr.Twins(b, f11b, remf)
tw2.unique()
check(0x100 not in tw2.pairs and 0x400 not in tw2.pairs, 'twins: a string in two 1.1 functions pairs neither')

# a 32-bit image is refused
img_e, _ = build(A_ORDER, machine=0x14c)
try:
    rr.Analysis(rr.Image(img_e, 'E'))
    check(False, 'a 32-bit image is refused')
except rr.PEError:
    check(True, 'a 32-bit image is refused')

print('remresolve selftest: %s (%d failures)' % ('PASS' if not failures else 'FAIL', len(failures)))
sys.exit(1 if failures else 0)
