"""remresolve: find FLvibed's game symbols in a 64-bit Freelancer build BY NAME, not by address or byte signature.

Why: REM's 64-bit Freelancer.exe is rebuilt almost daily and every function moves (docs\\research\\rem_freelancer.md,
"Its pace"), so the per-build address tables and byte signatures sigtool keeps for Freelancer 1.1 cannot be kept for it.
What survives a rebuild is what the compiler cannot rename: RTTI class names and their vtables, string literals, imports,
exports, and the call graph between functions found by those. A RECIPE says how to find one symbol from them; it is
learned once from a build where the symbol's address is known (the seed), then run on every other build.

Recipes (one or more per symbol; text form, see Recipe.parse):
  export:<name>                    an export of the module, by its (mangled) name
  vt:<class>@<off>                 the vtable of RTTI class <class> (mangled, .?AV...@@) whose locator has offset <off>
  slot:<class>@<off>#<i>           the function in slot <i> of that vtable
  tok:<t1>&<t2>...                 the one function that references every token: s:<ASCII string>, w:<UTF-16 string>,
                                   i:<dll>!<import>; written JSON-quoted (tok:["s:abc","i:kernel32.dll!Sleep"])
  call(<recipe>)#<k>               the k-th distinct function called (call / tail jump) by the function <recipe> finds
  caller(<recipe>)                 the functions that call the function <recipe> finds (narrowed by the other recipes)
A symbol's recipes are each evaluated to a set of candidates; the symbol resolves only if every recipe that found
something agrees on exactly one function. Disagreement is a CONFLICT and ambiguity stays AMBIGUOUS: both give no
address (fail closed). Confidence: certain = export / vtable, or two recipes of different evidence (strings, imports,
RTTI slot, call graph) agree; likely = one string / import / slot recipe alone; weak = only the call graph.

Commands (research\\tools\\ocr\\.venv\\Scripts\\python.exe -I remresolve.py <command> ...):
  pair    --ref <exe> --v11 <1.1 exe> --v11-funcs <1.1 ExportFuncs tsv> [--ref-funcs <the ref's ExportFuncs tsv>]
          --seeds <map.tsv> --out <pairs.tsv> [--holdout 1]   the map's code rows' REM twins (class Twins); --holdout:
          only the check of the call step (half the unique pairs hidden and looked for again), no file
  learn   --ref <exe> --seeds <map.tsv> --column <rva column> --out <recipes.tsv> [--v11 <1.1 exe>] [--pairs <pairs.tsv>]
  resolve --recipes <recipes.tsv> --out <table.tsv> [--summary <summary.tsv>]
          [--compare <map.tsv>:<column> --compare-build <exe>] <exe>...   (the builds oldest first; --compare: the summary
          says whether the address found in that one build agrees with the map's column)
  drift   --recipes <recipes.tsv> --last <the last verified exe> <new exe> [--out <report.tsv>]   the per-patch check:
          each symbol's change (LOST, WEAKER, DRIFT, gained, stronger, same); exit 1 when any is in capitals
  exports --names <names.txt> <dll>...   how many of the given export names each build of a DLL still exports
  info    <exe>                    what the analysis sees (functions, strings, RTTI classes, calls)
The game-free check: remresolve_selftest.py beside this file (synthetic 64-bit images, no game file needed).
Scope: x64 PE32+ images only (they carry .pdata, the function table this tool relies on); a 32-bit image is refused.
"""
import bisect
import json
import os
import re
import struct
import sys

# ---------------------------------------------------------------------------------------------------------------------
# The image


class PEError(Exception):
    pass


class Image:
    """A PE file mapped to its virtual layout (RVA-addressed bytes), with its sections, exports and imports."""

    def __init__(self, data, name=''):
        self.name = name
        if len(data) < 0x40 or data[:2] != b'MZ':
            raise PEError('not a PE file')
        pe = struct.unpack_from('<I', data, 0x3c)[0]
        if data[pe:pe + 4] != b'PE\0\0':
            raise PEError('no PE header')
        self.machine, nsec = struct.unpack_from('<HH', data, pe + 4)
        optsz = struct.unpack_from('<H', data, pe + 20)[0]
        opt = pe + 24
        magic = struct.unpack_from('<H', data, opt)[0]
        self.is64 = magic == 0x20b
        if self.is64:
            self.base = struct.unpack_from('<Q', data, opt + 24)[0]
            ddir = opt + 112
        else:
            self.base = struct.unpack_from('<I', data, opt + 28)[0]
            ddir = opt + 96
        size_image = struct.unpack_from('<I', data, opt + 56)[0]
        size_headers = struct.unpack_from('<I', data, opt + 60)[0]
        self.dirs = [struct.unpack_from('<II', data, ddir + 8 * i) for i in range(16)]
        self.sections = []
        img = bytearray(size_image)
        img[:size_headers] = data[:size_headers]
        for i in range(nsec):
            o = opt + optsz + 40 * i
            sname = data[o:o + 8].rstrip(b'\0').decode('latin1')
            vs, va, rs, rp = struct.unpack_from('<IIII', data, o + 8)
            ch = struct.unpack_from('<I', data, o + 36)[0]
            n = min(vs or rs, rs)
            img[va:va + n] = data[rp:rp + n]
            self.sections.append((sname, va, max(vs, rs), ch))
        self.img = bytes(img)
        self.exports = self._exports()
        self.imports = self._imports()

    def u32(self, rva):
        return struct.unpack_from('<I', self.img, rva)[0]

    def u64(self, rva):
        return struct.unpack_from('<Q', self.img, rva)[0]

    def code_sections(self):
        return [(va, size) for (n, va, size, ch) in self.sections if ch & 0x20000000]

    def data_sections(self):
        return [(va, size) for (n, va, size, ch) in self.sections if not ch & 0x20000000 and ch & 0x40000000]

    def in_code(self, rva):
        return any(va <= rva < va + size for va, size in self.code_sections())

    def cstr(self, rva, limit=512):
        end = self.img.find(b'\0', rva, rva + limit)
        return self.img[rva:end] if end >= 0 else None

    def _exports(self):
        va, size = self.dirs[0]
        if not va:
            return {}
        nfun, nnames, af, an, ao = struct.unpack_from('<IIIII', self.img, va + 20)
        res = {}
        for i in range(nnames):
            n = self.cstr(self.u32(an + 4 * i)).decode('latin1')
            ordi = struct.unpack_from('<H', self.img, ao + 2 * i)[0]
            res[n] = self.u32(af + 4 * ordi)
        return res

    def _imports(self):
        """IAT slot RVA -> 'dll!name' (lower-case dll; ordinals as dll!#n)."""
        va, size = self.dirs[1]
        res = {}
        if not va:
            return res
        step = 8 if self.is64 else 4
        flag = 1 << (63 if self.is64 else 31)
        o = va
        while True:
            oft, ts, fwd, name, ft = struct.unpack_from('<IIIII', self.img, o)
            if not (oft or name or ft):
                break
            dll = self.cstr(name).decode('latin1').lower()
            t = oft or ft
            k = 0
            while True:
                e = struct.unpack_from('<Q' if self.is64 else '<I', self.img, t + step * k)[0]
                if not e:
                    break
                if e & flag:
                    sym = '#%d' % (e & 0xffff)
                else:
                    sym = self.cstr((e & 0x7fffffff) + 2).decode('latin1')
                res[ft + step * k] = dll + '!' + sym
                k += 1
            o += 20
        return res


# ---------------------------------------------------------------------------------------------------------------------
# The analysis: functions (from .pdata), references (RIP-relative operands), calls, strings, RTTI


# Opcodes whose ModRM operand may be RIP-relative ([rip+disp32], ModRM mod=00 rm=101), by where the instruction ends.
_RIP_ONE = re.compile(rb'(?=[\x01\x03\x09\x0b\x21\x23\x29\x2b\x31\x33\x39\x3b\x63\x84\x85\x86\x87\x88\x89\x8a\x8b\x8d\xff]'
                      rb'[\x05\x0d\x15\x1d\x25\x2d\x35\x3d])', re.S)
_RIP_TWO = re.compile(rb'(?=\x0f[\x10\x11\x12\x13\x16\x17\x28\x29\x2a\x2c\x2d\x2e\x2f\x51\x54\x57\x58\x59\x5a\x5c\x5e\xb6\xb7\xbe\xbf]'
                      rb'[\x05\x0d\x15\x1d\x25\x2d\x35\x3d])', re.S)
_RIP_IMM8 = re.compile(rb'(?=[\x80\x83\xc6][\x05\x0d\x15\x1d\x25\x2d\x35\x3d])', re.S)
_RIP_IMM32 = re.compile(rb'(?=[\x81\xc7][\x05\x0d\x15\x1d\x25\x2d\x35\x3d])', re.S)
_CALL = re.compile(rb'(?=[\xe8\xe9])', re.S)
_PRINTABLE = set(range(0x20, 0x7f)) | {9, 10, 13}


class Analysis:
    def __init__(self, image):
        if not image.is64 or image.machine != 0x8664:
            raise PEError('%s: not an x64 image (machine 0x%x); this resolver reads x64 builds only' % (image.name, image.machine))
        self.im = image
        self._functions()
        self._references()
        self._calls()
        self._tokens()
        self._rtti()

    # -- functions: .pdata RUNTIME_FUNCTION entries, chained fragments folded into their primary function
    def _functions(self):
        im = self.im
        va, size = im.dirs[3]
        if not va:
            raise PEError('%s: no exception directory (.pdata)' % im.name)
        ents = []
        for k in range(size // 12):
            b, e, u = struct.unpack_from('<III', im.img, va + 12 * k)
            if b and e > b:
                ents.append((b, e, u))
        ents.sort()

        def primary(u, depth=0):
            # UNWIND_INFO: version:3 flags:5, prolog size, code count, frame; UNW_FLAG_CHAININFO (4) -> a RUNTIME_FUNCTION after the codes
            if depth > 32 or u + 4 > len(im.img):
                return None
            flags = im.img[u] >> 3
            if not flags & 4:
                return None
            n = im.img[u + 2]
            c = u + 4 + 2 * ((n + 1) & ~1)
            b, e, u2 = struct.unpack_from('<III', im.img, c)
            up = primary(u2, depth + 1)
            return up if up is not None else b

        self.rng_begin = [b for b, e, u in ents]
        self.rng_end = [e for b, e, u in ents]
        self.rng_func = []
        for b, e, u in ents:
            p = primary(u)
            self.rng_func.append(p if p is not None else b)
        self.funcs = sorted(set(self.rng_func))
        self.func_set = set(self.funcs)
        self.ranges = {}
        for b, e, f in zip(self.rng_begin, self.rng_end, self.rng_func):
            self.ranges.setdefault(f, []).append((b, e))
        self.size = {f: sum(e - b for b, e in r) for f, r in self.ranges.items()}

    def func_of(self, rva):
        i = bisect.bisect_right(self.rng_begin, rva) - 1
        if i >= 0 and rva < self.rng_end[i]:
            return self.rng_func[i]
        return None

    def _is_target(self, t):
        """A call target: a function start of .pdata, or a leaf function (none of .pdata) after alignment padding."""
        if t in self.func_set:
            return True
        if not self.im.in_code(t) or self.func_of(t) is not None:
            return False
        return self.im.img[t - 1] in (0xcc, 0xc3, 0x90)

    # -- RIP-relative references: target RVA -> list of the instructions' RVAs
    def _references(self):
        im = self.im
        self.refs = {}
        for va, size in im.code_sections():
            buf = im.img[va:va + size]
            for rx, disp_at, tail in ((_RIP_ONE, 2, 0), (_RIP_TWO, 3, 0), (_RIP_IMM8, 2, 1), (_RIP_IMM32, 2, 4)):
                for m in rx.finditer(buf):
                    p = m.start()
                    if p + disp_at + 4 > size:
                        continue
                    d = struct.unpack_from('<i', buf, p + disp_at)[0]
                    t = va + p + disp_at + 4 + tail + d
                    self.refs.setdefault(t, []).append(va + p)

    # -- calls: function -> ordered distinct callees; callee -> callers
    def _calls(self):
        im = self.im
        sites = []
        for va, size in im.code_sections():
            buf = im.img[va:va + size]
            for m in _CALL.finditer(buf):
                p = m.start()
                if p + 5 > size:
                    continue
                t = va + p + 5 + struct.unpack_from('<i', buf, p + 1)[0]
                tail = buf[p] == 0xe9
                if (t in self.func_set) if tail else self._is_target(t):
                    sites.append((va + p, t))
        self.callees = {}
        self.callers = {}
        for s, t in sites:  # in address order: the order of the calls in each function's code
            f = self.func_of(s)
            if f is None or t == f:
                continue
            lst = self.callees.setdefault(f, [])
            if t not in lst:
                lst.append(t)
            self.callers.setdefault(t, set()).add(f)

    # -- tokens: the strings and imports each function references
    def _string_at(self, t):
        img = self.im.img
        if t + 2 > len(img):
            return None
        if img[t + 1] == 0 and img[t] in _PRINTABLE:  # UTF-16LE
            e = t
            while e + 1 < len(img) and e - t < 1024 and (img[e] or img[e + 1]):
                if img[e + 1] != 0 or img[e] not in _PRINTABLE:
                    return None
                e += 2
            return 'w:' + img[t:e].decode('utf-16-le') if e - t >= 6 else None
        e = img.find(b'\0', t, t + 1024)
        if e - t < 3:
            return None
        s = img[t:e]
        if any(c not in _PRINTABLE for c in s):
            return None
        return 's:' + s.decode('latin1')

    def _tokens(self):
        im = self.im
        data = im.data_sections()
        self.ftok = {}   # function -> set of tokens
        self.tokf = {}   # token -> set of functions
        for t, sites in self.refs.items():
            if t in im.imports:
                tok = 'i:' + im.imports[t]
            elif any(va <= t < va + size for va, size in data):
                tok = self._string_at(t)
            else:
                tok = None
            if not tok:
                continue
            for s in sites:
                f = self.func_of(s)
                if f is None:
                    continue
                self.ftok.setdefault(f, set()).add(tok)
                self.tokf.setdefault(tok, set()).add(f)

    # -- RTTI (MSVC x64): type descriptor (.?AV / .?AU name at +16), complete object locator (signature 1, RVAs), vtable
    def _rtti(self):
        im = self.im
        img = im.img
        self.td = {}
        for pat in (b'.?AV', b'.?AU'):
            p = img.find(pat)
            while p >= 0:
                e = img.find(b'\0', p, p + 512)
                if e > 0:
                    self.td[p - 16] = img[p:e].decode('latin1')
                p = img.find(pat, p + 1)
        self.vtables = {}  # (class, offset) -> [vtable RVA]
        self.vt_class = {}  # vtable RVA -> (class, offset)
        cols = {}
        for va, size in im.data_sections():
            for tdr, cname in self.td.items():
                key = struct.pack('<I', tdr)
                p = img.find(key, va, va + size)
                while p >= 0:
                    c = p - 12
                    if c >= va and struct.unpack_from('<I', img, c)[0] == 1 and struct.unpack_from('<I', img, c + 20)[0] == c:
                        cols[c] = (cname, struct.unpack_from('<I', img, c + 4)[0])
                    p = img.find(key, p + 1, va + size)
        for va, size in im.data_sections():
            for c, (cname, off) in cols.items():
                key = struct.pack('<Q', im.base + c)
                p = img.find(key, va, va + size)
                while p >= 0:
                    if p % 8 == 0:
                        vt = p + 8
                        self.vtables.setdefault((cname, off), []).append(vt)
                        self.vt_class[vt] = (cname, off)
                    p = img.find(key, p + 1, va + size)
        self.slot_index = {}  # function -> [(class, offset, slot)]
        self.vt_len = {}
        for vt, (cname, off) in self.vt_class.items():
            n = 0
            while vt + 8 * n + 8 <= len(img):
                q = im.u64(vt + 8 * n) - im.base
                if not (0 <= q < len(img)) or not im.in_code(q) or (n and vt + 8 * n in self.vt_class):
                    break
                self.slot_index.setdefault(q, []).append((cname, off, n))
                n += 1
            self.vt_len[vt] = n

    def slot(self, vt, i):
        if i >= self.vt_len.get(vt, 0):
            return None
        return self.im.u64(vt + 8 * i) - self.im.base


# ---------------------------------------------------------------------------------------------------------------------
# Recipes


class Recipe:
    """One way to find a symbol. kind: export, vt, slot, tok, call, caller."""

    def __init__(self, kind, arg=None, sub=None, index=None):
        self.kind, self.arg, self.sub, self.index = kind, arg, sub, index

    def text(self):
        if self.kind == 'export':
            return 'export:' + self.arg
        if self.kind == 'vt':
            return 'vt:%s@%d' % self.arg
        if self.kind == 'slot':
            return 'slot:%s@%d#%d' % (self.arg[0], self.arg[1], self.index)
        if self.kind == 'tok':
            return 'tok:' + json.dumps(sorted(self.arg), ensure_ascii=True)
        if self.kind == 'call':
            return 'call(%s)#%d' % (self.sub.text(), self.index)
        if self.kind == 'caller':
            return 'caller(%s)' % self.sub.text()
        raise ValueError(self.kind)

    @staticmethod
    def parse(s):
        r, rest = Recipe._parse(s.strip())
        if rest.strip():
            raise ValueError('trailing text in recipe: ' + s)
        return r

    @staticmethod
    def _parse(s):
        if s.startswith('call(') or s.startswith('caller('):
            kind = 'call' if s.startswith('call(') else 'caller'
            sub, rest = Recipe._parse(s[len(kind) + 1:])
            if not rest.startswith(')'):
                raise ValueError('missing ) in ' + s)
            rest = rest[1:]
            if kind == 'call':
                m = re.match(r'#(\d+)', rest)
                return Recipe('call', sub=sub, index=int(m.group(1))), rest[m.end():]
            return Recipe('caller', sub=sub), rest
        if s.startswith('tok:'):
            dec = json.JSONDecoder()
            arr, end = dec.raw_decode(s, 4)
            return Recipe('tok', arg=frozenset(arr)), s[end:]
        m = re.match(r'(export):([^\s)]+)', s)
        if m:
            return Recipe('export', arg=m.group(2)), s[m.end():]
        # a mangled RTTI type name ends in '@@' and may hold '@' itself: the class is up to the first '@@' followed by @<offset>
        m = re.match(r'vt:(\.\?A[VU]\S*?@@)@(\d+)', s)
        if m:
            return Recipe('vt', arg=(m.group(1), int(m.group(2)))), s[m.end():]
        m = re.match(r'slot:(\.\?A[VU]\S*?@@)@(\d+)#(\d+)', s)
        if m:
            return Recipe('slot', arg=(m.group(1), int(m.group(2))), index=int(m.group(3))), s[m.end():]
        raise ValueError('unknown recipe: ' + s)

    def evidence(self):
        """The kind of evidence, for 'two independent recipes agree'."""
        if self.kind == 'tok':
            return 'strings' if any(t[:2] in ('s:', 'w:') for t in self.arg) else 'imports'
        if self.kind in ('call', 'caller'):
            return 'graph'
        return self.kind

    def run(self, a):
        """The candidate set in analysis a (empty: not found)."""
        if self.kind == 'export':
            r = a.im.exports.get(self.arg)
            return {r} if r is not None else set()
        if self.kind == 'vt':
            return set(a.vtables.get(self.arg, []))
        if self.kind == 'slot':
            out = set()
            for vt in a.vtables.get(self.arg, []):
                f = a.slot(vt, self.index)
                if f is not None:
                    out.add(f)
            return out
        if self.kind == 'tok':
            cur = None
            for t in self.arg:
                fs = a.tokf.get(t, set())
                cur = set(fs) if cur is None else cur & fs
                if not cur:
                    return set()
            return cur or set()
        if self.kind == 'call':
            out = set()
            for f in self.sub.run(a):
                lst = a.callees.get(f, [])
                if self.index < len(lst):
                    out.add(lst[self.index])
            return out
        if self.kind == 'caller':
            out = set()
            for f in self.sub.run(a):
                out |= a.callers.get(f, set())
            return out
        raise ValueError(self.kind)


def resolve(recipes, a):
    """(rva or None, status, confidence, detail). Fails closed: a conflict or an ambiguity gives no address."""
    results = []
    for r in recipes:
        try:
            c = r.run(a)
        except Exception as e:  # a malformed image region: this recipe found nothing
            c = set()
        results.append((r, c))
    found = [(r, c) for r, c in results if c]
    detail = '%d/%d' % (len(found), len(results))
    if not found:
        return None, 'missing', '', detail
    if all(r.kind == 'vt' for r in recipes):
        # a vtable symbol: one recipe per vftable of the class (multiple inheritance gives one per base offset); each
        # must find exactly one. The address given is the lowest offset's; detail lists them all
        if len(found) < len(results) or any(len(c) != 1 for r, c in found):
            return None, 'ambiguous' if len(found) == len(results) else 'missing', '', detail
        vts = [next(iter(c)) for r, c in sorted(found, key=lambda rc: rc[0].arg[1])]
        return vts[0], 'resolved', 'certain', detail + ' ' + ','.join('0x%X' % v for v in vts)
    singles = {next(iter(c)) for r, c in found if len(c) == 1}
    if len(singles) > 1:
        return None, 'conflict', '', detail + ' ' + ','.join('0x%X' % x for x in sorted(singles))
    cur = None
    for r, c in found:
        cur = set(c) if cur is None else cur & c
    if not cur:
        return None, 'conflict', '', detail + ' (no common candidate)'
    if len(cur) > 1:
        return None, 'ambiguous', '', detail + ' %d candidates' % len(cur)
    rva = next(iter(cur))
    kinds = {r.kind for r, c in found}
    agree = {r.evidence() for r, c in found if len(c) == 1}
    if kinds & {'export', 'vt'}:
        conf = 'certain'
    elif len(agree) >= 2:
        conf = 'certain'
    elif agree - {'graph'}:
        conf = 'likely'
    else:
        conf = 'weak'
    return rva, 'resolved', conf, detail


# ---------------------------------------------------------------------------------------------------------------------
# Learning: from a known address in a reference build, the recipes that find it there uniquely


class Learner:
    def __init__(self, a, max_tokens=3):
        self.a = a
        self.max_tokens = max_tokens
        self._memo = {}

    def token_recipes(self, f, n=2):
        """Up to n disjoint token sets, each of which only f references (in this build)."""
        a = self.a
        toks = sorted(a.ftok.get(f, ()), key=lambda t: (len(a.tokf[t]), -len(t), t))
        out, used = [], set()
        for _ in range(n):
            cur, chosen = None, []
            for t in toks:
                if t in used:
                    continue
                fs = a.tokf[t]
                nxt = set(fs) if cur is None else cur & fs
                if cur is not None and len(nxt) >= len(cur):
                    continue
                cur, chosen = nxt, chosen + [t]
                if cur == {f} or len(chosen) >= self.max_tokens:
                    break
            if cur != {f}:
                break
            out.append(Recipe('tok', arg=frozenset(chosen)))
            used |= set(chosen)
        return out

    def slot_recipes(self, f, n=2):
        """Vtable slots holding f, preferring classes whose vtable is unique (one per class and offset)."""
        a = self.a
        cand = []
        for cname, off, i in a.slot_index.get(f, []):
            if len(a.vtables[(cname, off)]) == 1:
                cand.append((len(a.slot_index.get(f, [])), cname, off, i))
        out = []
        seen = set()
        for _, cname, off, i in sorted(cand):
            if (cname, off) in seen:
                continue
            seen.add((cname, off))
            out.append(Recipe('slot', arg=(cname, off), index=i))
            if len(out) >= n:
                break
        return out

    def direct(self, f):
        """A direct recipe (tokens or a slot) that finds f alone, or None."""
        if f not in self._memo:
            r = self.token_recipes(f, 1) or self.slot_recipes(f, 1)
            self._memo[f] = r[0] if r else None
        return self._memo[f]

    def graph_recipes(self, f, n=2):
        a = self.a
        out = []
        for c in sorted(a.callers.get(f, ())):
            d = self.direct(c)
            if d is None:
                continue
            out.append(Recipe('call', sub=d, index=a.callees[c].index(f)))
            if len(out) >= n:
                break
        # f as the only caller of a function found directly
        for t in a.callees.get(f, []):
            if a.callers.get(t) == {f}:
                d = self.direct(t)
                if d is not None:
                    out.append(Recipe('caller', sub=d))
                    break
        return out

    def learn(self, f):
        """All recipes for function f; each one checked to find f in this build."""
        rs = self.token_recipes(f) + self.slot_recipes(f) + self.graph_recipes(f)
        return [r for r in rs if f in r.run(self.a)]


# ---------------------------------------------------------------------------------------------------------------------
# Twins: 1.1 function <-> REM function pairs, a seed source for the symbols the map has no trusted REM address for
# (23 Nov 2026, docs\research\rem_freelancer.md "x64 unit build + seeds"). The 1.1 side comes from Ghidra's export of the
# 1.1 exe (research\ghidra\rem_scripts\ExportFuncs.java: each function's size, callees in code order, strings, imports
# and constants), since a 32-bit image has no .pdata to find its functions by; the REM side from this analysis (plus,
# optionally, Ghidra's export of the same REM build for its constants).


def read_ghidra_funcs(path, base):
    """ExportFuncs.java's <program>.funcs.tsv -> {rva: {size, callees, strs, imps, consts}} (constants >= 0x1000 and floats)."""
    out = {}
    for line in open(path, encoding='utf-8'):
        c = line.rstrip('\n').split('\t') + [''] * 9
        try:
            f = int(c[0], 16) - base
        except ValueError:
            continue
        out[f] = dict(size=int(c[1] or 0), callees=[int(x, 16) - base for x in c[5].split(',') if x],
                      strs={s for s in c[6].split('\x1f') if len(s) >= 3},
                      imps={x for x in c[7].split(',') if x and not x.startswith('Ordinal')},
                      consts={x for x in c[8].split(',') if _big_const(x)})
    return out


def _big_const(x):
    if x.startswith('f'):
        return True
    try:
        return x.startswith('i') and int(x[1:], 16) >= 0x1000
    except ValueError:
        return False


class Twins:
    """Pairs a 1.1 function with its REM twin, failing closed: a 1.1 function with contradicting evidence, or a REM
    function two 1.1 functions point at (REM inlined or merged them), gets no pair. Three sources, in this order:
      unique  a string (or two constants) found in exactly one 1.1 function and exactly one REM function, every such
              string / constant of the function agreeing;
      slot    slot i of a 1.1 vtable (the map's RTTI rows, at their 1.1 addresses) = slot i of REM's vtable of that class,
              both vtables the same length and the function inherited in both or own in both (cmd_learn's override rule);
      call    inside a paired caller (its callees) or a paired callee (its callers), the one unpaired 1.1 function and the
              one unpaired REM function that are each other's clear best match (twice the next score at least) by shared
              strings (3 each), imports (2), constants (1) and paired callees (2), with a score of at least `min_score`;
              every paired neighbour that votes must agree; repeated until nothing changes;
      common  last, a LEAD only (learn rates it pair-common, not trusted): see common().
    A unique or call pair whose REM function is under a quarter of the 1.1 one's size is refused (shrunk), and so is a
    call pair whose REM function lacks most of the 1.1 function's strings that REM has elsewhere (strings_disagree).
    Measured on REM 3bf3bfe1 (23 Nov 2026, `pair --holdout 1`): every other unique pair hidden (115), the call step found
    52 of them again, all the same; 7 call pairs read in the decompiler, all right."""

    def __init__(self, a, f11, remf=None, min_score=3, use_common=True):
        self.a, self.f11, self.min_score, self.use_common = a, f11, min_score, use_common
        rem = {}
        for f, toks in a.ftok.items():
            rem[f] = dict(strs={t[2:] for t in toks if t[:2] in ('s:', 'w:')},
                          imps={t.split('!', 1)[1] for t in toks if t.startswith('i:')}, consts=set())
        for g0, d in (remf or {}).items():
            g = a.func_of(g0)
            if g is None and g0 in a.callers:
                g = g0   # a leaf function (no .pdata entry), known as a call target
            if g is not None:
                e = rem.setdefault(g, dict(strs=set(), imps=set(), consts=set()))
                e['consts'] |= d['consts']
                e['imps'] |= d['imps']
        self.rem = rem
        self.rem_strs = set().union(*(d['strs'] for d in rem.values())) if rem else set()
        self._none = dict(strs=set(), imps=set(), consts=set())
        self.callers11 = {}
        for f, d in f11.items():
            for t in d['callees']:
                self.callers11.setdefault(t, set()).add(f)
        self.pairs, self.back, self.bad = {}, {}, set()

    def shrunk(self, u, v):
        """REM's function under a quarter of the 1.1 function's size: the string or the call moved into a part REM split
        off (seen: 1.1 0x522A60, 7,333 bytes, the asteroid field's update; REM keeps its warning string in a 417-byte
        helper that the 8,326-byte twin calls). Larger is allowed: REM inlines and extends."""
        s11, sr = self.f11.get(u, {}).get('size', 0), self.a.size.get(v, 0)
        return bool(s11 and sr and sr * 4 < s11)

    def strings_disagree(self, u, v):
        """Under half of the 1.1 function's strings that REM has anywhere are in REM's function (seen: the call step
        paired 1.1 0x4A61B0, the offer dialog's build, with REM's group invitation dialog: they share the controls'
        class names, while its OfferDialog* strings sit in REM 0x3C5EE0)."""
        s = {x for x in self.f11.get(u, {}).get('strs', ()) if x in self.rem_strs}
        return bool(s) and 2 * len(s & self.rem.get(v, self._none)['strs']) < len(s)

    def add(self, u, v, src):
        if u in self.bad:
            return False
        if self.a.im.img[v:v + 2] == b'\xff\x25':
            return False   # an import stub (jmp [rip+iat]): the 1.1 side calls its DLL function some other way
        if src != 'slot' and self.shrunk(u, v):
            return False
        if src.startswith(('call', 'common')) and self.strings_disagree(u, v):
            return False
        if u in self.pairs:
            if self.pairs[u][0] != v:
                self.bad.add(u)
                self.back.pop(self.pairs[u][0], None)
                del self.pairs[u]
            return False
        if v in self.back:
            if self.back[v] != u:
                w = self.back.pop(v)
                self.bad.update((u, w))
                self.pairs.pop(w, None)
            return False
        self.pairs[u] = (v, src)
        self.back[v] = u
        return True

    def unique(self):
        ix11, ixr = {}, {}
        for f, d in self.f11.items():
            for k in ('strs', 'consts'):
                for x in d[k]:
                    ix11.setdefault((k, x), set()).add(f)
        for g, d in self.rem.items():
            for k in ('strs', 'consts'):
                for x in d[k]:
                    ixr.setdefault((k, x), set()).add(g)
        for f, d in sorted(self.f11.items()):
            votes, strs = {}, set()
            for k in ('strs', 'consts'):
                for x in d[k]:
                    if (k != 'strs' or len(x) >= 4) and len(ix11[(k, x)]) == 1 and len(ixr.get((k, x), ())) == 1:
                        g = next(iter(ixr[(k, x)]))
                        votes[g] = votes.get(g, 0) + 1
                        if k == 'strs':
                            strs.add(g)
            if len(votes) == 1:
                (g, n), = votes.items()
                if g in strs or n >= 2:
                    self.add(f, g, 'unique%d' % n)
            elif len(votes) > 1:
                self.bad.add(f)

    def slots(self, v11, rows):
        a = self.a
        for row in rows:
            if not row.get('anchor', '').startswith('RTTI '):
                continue
            cname = mangle_class(row['anchor'][5:].strip())
            if not any(c == cname for (c, off) in a.vtables):
                cname = '.?AU' + cname[4:]
            sl = v11_vtable_slots(v11, int(row['v11_address'], 16) - v11.base)
            same = [vt for (c, off), vts in a.vtables.items() if c == cname for vt in vts if a.vt_len[vt] == len(sl)]
            if len(same) != 1:
                continue
            for i, s11 in enumerate(sl):
                g = a.slot(same[0], i)
                if (pointer_count(v11, s11 + v11.base) >= 2) == (len(a.slot_index.get(g, [])) >= 2):
                    self.add(s11, g, 'slot')

    def _score(self, x, y):
        dx, dy = self.f11.get(x), self.rem.get(y, self._none)
        if not dx:
            return 0
        s = 3 * len(dx['strs'] & dy['strs']) + 2 * len(dx['imps'] & dy['imps']) + len(dx['consts'] & dy['consts'])
        cy = set(self.a.callees.get(y, []))
        return s + 2 * sum(1 for t in dx['callees'] if t in self.pairs and self.pairs[t][0] in cy)

    def _votes(self, u, v, up):
        if up:
            U = [x for x in sorted(self.callers11.get(u, ())) if x not in self.pairs and x not in self.bad]
            V = [y for y in sorted(self.a.callers.get(v, ())) if y not in self.back]
        else:
            U = [x for x in self.f11.get(u, {}).get('callees', []) if x not in self.pairs and x not in self.bad]
            V = [y for y in self.a.callees.get(v, []) if y not in self.back]
        out = []
        if not U or not V:
            return out
        S = {(x, y): self._score(x, y) for x in U for y in V}
        for x in U:
            best = sorted(((S[(x, y)], y) for y in V), reverse=True)
            if best[0][0] < self.min_score or (len(best) > 1 and best[1][0] * 2 > best[0][0]):
                continue
            y = best[0][1]
            bx = sorted(((S[(x2, y)], x2) for x2 in U), reverse=True)
            if bx[0][1] != x or (len(bx) > 1 and bx[1][0] * 2 > bx[0][0]):
                continue
            out.append((x, y))
        return out

    def common(self):
        """An unpaired 1.1 function called by three or more paired functions, and the one unpaired REM function that every
        one of their twins calls: a pair (source 'common<callers>'). A twin that inlined it calls nothing in common: no pair."""
        new = 0
        for x, ps in sorted(self.callers11.items()):
            if x in self.pairs or x in self.bad or x not in self.f11:
                continue
            ps = [p for p in ps if p in self.pairs]
            if len(ps) < 3:   # (two shared callers paired helpers REM had inlined: TransitionRunning, 23 Nov 2026)
                continue
            ys = None
            for p in ps:
                c = {y for y in self.a.callees.get(self.pairs[p][0], []) if y not in self.back}
                ys = c if ys is None else ys & c
                if not ys:
                    break
            if ys and len(ys) == 1:
                new += self.add(x, next(iter(ys)), 'common%d' % len(ps))
        return new

    def calls(self, rounds=30):
        for _ in range(rounds):
            votes = {}
            for u, (v, src) in sorted(self.pairs.items()):
                for up in (False, True):
                    for x, y in self._votes(u, v, up):
                        votes.setdefault(x, {}).setdefault(y, 0)
                        votes[x][y] += 1
            new = 0
            for x, cnt in sorted(votes.items()):
                if x in self.pairs or x in self.bad:
                    continue
                if len(cnt) > 1:
                    self.bad.add(x)
                    continue
                (y, n), = cnt.items()
                new += self.add(x, y, 'call%d' % n)
            if not new:
                break
        # last, once, and never an anchor for the call step: of 4 common pairs read, 2 were wrong (EnterModal, PilotName:
        # REM inlined them, and their callers' twins shared another helper), so a common pair is a lead, not a seed
        if self.use_common:
            self.common()

    def function_of(self, u):
        """The 1.1 function holding the 1.1 address u (a function start, or an address inside one)."""
        if u in self.f11:
            return u
        hits = [f for f, d in self.f11.items() if f <= u < f + d['size']]
        return hits[0] if len(hits) == 1 else None


def cmd_pair(args):
    """The twin pairs of the map's code rows: --ref <REM exe> --v11 <1.1 exe> --v11-funcs <its ExportFuncs tsv>
    [--ref-funcs <the REM build's ExportFuncs tsv>] --seeds <map.tsv> --out <pairs.tsv> [--holdout 1]"""
    a = Analysis(load(args['--ref']))
    v11 = load(args['--v11'])
    f11 = read_ghidra_funcs(args['--v11-funcs'], v11.base)
    remf = read_ghidra_funcs(args['--ref-funcs'], a.im.base) if '--ref-funcs' in args else None
    rows = read_tsv(args['--seeds'])
    tw = Twins(a, f11, remf, int(args.get('--min-score', '3')), args.get('--common', '1') != '0')
    tw.unique()
    n1 = len(tw.pairs)
    tw.slots(v11, rows)
    n2 = len(tw.pairs)
    hidden = {}
    if args.get('--holdout'):
        # the check of the call step: every other unique pair hidden, then looked for again
        ks = sorted(u for u, (v, s) in tw.pairs.items() if s.startswith('unique'))[::2]
        for u in ks:
            hidden[u] = tw.pairs[u][0]
            del tw.back[tw.pairs[u][0]]
            del tw.pairs[u]
    tw.calls()
    print('pairs %d: unique %d, slots %d, calls %d; refused %d' % (len(tw.pairs), n1, n2 - n1, len(tw.pairs) - n2 + len(hidden), len(tw.bad)))
    if hidden:
        got = [u for u in hidden if u in tw.pairs]
        print('holdout: %d hidden, %d found again, %d right, %d wrong' % (
            len(hidden), len(got), sum(1 for u in got if tw.pairs[u][0] == hidden[u]), sum(1 for u in got if tw.pairs[u][0] != hidden[u])))
        for u in got:
            if tw.pairs[u][0] != hidden[u]:
                print('  wrong: 1.1 0x%X -> 0x%X (%s), its unique twin 0x%X' % (u + v11.base, tw.pairs[u][0], tw.pairs[u][1], hidden[u]))
        return
    with open(args['--out'], 'w', encoding='utf-8', newline='\n') as w:
        w.write('# remresolve twin pairs of the map\'s code rows, %s against %s (Twins: unique / slot / call<votes>)\n' % (
            os.path.basename(args['--ref']), os.path.basename(args['--v11'])))
        w.write('symbol\tv11_address\tv11_function\trem_rva\tsource\n')
        n = 0
        for r in rows:
            if r['kind'] != 'Code':
                continue
            u = tw.function_of(int(r['v11_address'], 16) - v11.base)
            p = tw.pairs.get(u) if u is not None else None
            n += bool(p)
            w.write('%s\t%s\t%s\t%s\t%s\n' % (r['symbol'], r['v11_address'], '0x%X' % (u + v11.base) if u is not None else '',
                                              '0x%X' % p[0] if p else '', p[1] if p else ''))
    print('%d code rows paired: %s' % (n, args['--out']))


# ---------------------------------------------------------------------------------------------------------------------
# The seed map (docs\research\rem_freelancer_map.tsv) and the recipe file


def read_tsv(path):
    rows = []
    header = None
    with open(path, encoding='utf-8') as f:
        for line in f:
            if line.startswith('#') or not line.strip():
                continue
            cells = line.rstrip('\n').split('\t')
            if header is None:
                header = cells
                continue
            rows.append(dict(zip(header, cells + [''] * (len(header) - len(cells)))))
    return rows


def mangle_class(name):
    """'NnPause' -> '.?AVNnPause@@'; 'Outer::Inner' -> '.?AVInner@Outer@@' (the RTTI type name)."""
    parts = name.split('::')
    return '.?AV' + '@'.join(reversed(parts)) + '@@'


def v11_vtable_slots(v11, rva):
    """A 32-bit 1.1 vtable's slots (function RVAs) from its RVA, up to the first entry that is not a code pointer."""
    out = []
    while rva + 4 * len(out) + 4 <= len(v11.img):
        q = struct.unpack_from('<I', v11.img, rva + 4 * len(out))[0] - v11.base
        if not (0 <= q < len(v11.img)) or not v11.in_code(q):
            break
        out.append(q)
    return out


def pointer_count(im, va):
    """How many aligned pointer-size words in the image's data sections hold va (its vtable slots, mostly)."""
    key = struct.pack('<Q' if im.is64 else '<I', va)
    step = len(key)
    n = 0
    for dva, size in im.data_sections():
        p = im.img.find(key, dva, dva + size)
        while p >= 0:
            if p % step == 0:
                n += 1
            p = im.img.find(key, p + 1, dva + size)
    return n


def cmd_learn(args):
    ref = Analysis(load(args['--ref']))
    rows = read_tsv(args['--seeds'])
    col = args['--column']
    L = Learner(ref)
    v11 = load(args['--v11']) if '--v11' in args else None
    out = []
    # the vtables: by RTTI name (the map's anchor column "RTTI <class>")
    vt_of_class = {}
    for row in rows:
        if row.get('anchor', '').startswith('RTTI '):
            cname = mangle_class(row['anchor'][5:].strip())
            if not any(c == cname for (c, off) in ref.vtables):
                cname = '.?AU' + cname[4:]  # declared as a struct
            offs = sorted({off for (c, off) in ref.vtables if c == cname})
            rs = [Recipe('vt', arg=(cname, off)) for off in offs]
            out.append((row['symbol'], row['kind'], 'map rtti', rs, ''))
            vt_of_class[row['symbol']] = (row, cname)
    # the twin pairs (cmd_pair's file, made against this same reference build): a seed where the map has none or only a
    # weak / unrated one (a weak seed is a guess: 5 of the 6 read were wrong); a map seed rated likely or read is kept
    pairs = {}
    if '--pairs' in args:
        for p in read_tsv(args['--pairs']):
            if p.get('rem_rva'):
                pairs[p['symbol']] = (int(p['rem_rva'], 16), p['source'], p['v11_function'])
    # the functions with a seed address in the reference build
    seeded = set()
    for row in rows:
        if row['kind'] != 'Code':
            continue
        seed = row.get(col, '').split(',')[0].strip()
        conf = (row.get('confidence', '') or 'unrated') if seed else ''  # unrated: an address in one build's column only
        p = pairs.get(row['symbol'])
        extra = ''
        if p and conf not in ('likely', 'read'):
            pf = ref.func_of(p[0])
            if seed and ref.func_of(int(seed, 16)) is not None:
                extra = '; %s the map\'s %s seed %s' % ('agrees with' if ref.func_of(int(seed, 16)) == pf else 'replaces', conf, seed)
            seed = '0x%X' % p[0]
            kind = re.match(r'[a-z]+', p[1]).group(0)
            conf = 'pair-' + kind
            src = 'pair %s' % p[1]
        elif p and seed:
            same = ref.func_of(int(seed, 16)) == ref.func_of(p[0])
            src = 'map %s' % conf
            extra = '; the twin pair (%s) %s' % (p[1], 'agrees' if same else 'DIFFERS: 0x%X' % p[0])
        else:
            src = 'map %s' % conf
        if not seed:
            continue
        rva = int(seed, 16)
        f = ref.func_of(rva)
        if f is None and rva in ref.callers:
            f = rva   # a leaf function (no .pdata entry): its call-graph recipes
        if f is None:
            out.append((row['symbol'], 'Code', 'seed %s not in a function' % seed, [], conf))
            continue
        if src.startswith('pair'):
            inside = p[2] and int(p[2], 16) != int(row['v11_address'], 16)
            note = 'in function 0x%X (the 1.1 address is inside 1.1 0x%s)' % (f, p[2][2:]) if inside else ''
        else:
            note = '' if f == rva else 'in function 0x%X (the seed is inside it)' % f
        rs = L.learn(f)
        out.append((row['symbol'], 'Code', '%s %s%s' % (src, note, extra), rs, conf))
        seeded.add(row['symbol'])
    # 1.1 vtable slots: a 1.1 function that sits in slot i of a 1.1 vtable whose class REM names by RTTI gets slot i of
    # REM's vtable of that class, when the two vtables have the same length (else the slots may be shifted: not used)
    if v11 is not None:
        code_rows = {r['symbol']: r for r in rows if r['kind'] == 'Code'}
        for sym, (vrow, cname) in vt_of_class.items():
            v11rva = int(vrow['v11_address'], 16) - v11.base
            slots = v11_vtable_slots(v11, v11rva)
            remvts = [(off, vt) for (c, off), vts in ref.vtables.items() if c == cname for vt in vts]
            same = [(off, vt) for off, vt in remvts if ref.vt_len[vt] == len(slots)]
            for s, row in code_rows.items():
                if s in seeded:
                    continue
                a11 = int(row['v11_address'], 16) - v11.base
                if a11 not in slots:
                    continue
                i = slots.index(a11)
                if len(same) != 1:
                    out.append((s, 'Code', '1.1 slot %d of %s: REM vtable lengths %s vs 1.1 %d, not used' % (
                        i, vrow['symbol'], sorted(ref.vt_len[vt] for o, vt in remvts), len(slots)), [], ''))
                    continue
                off, vt = same[0]
                f = ref.slot(vt, i)
                # an inherited method in 1.1 (in several vtables) that REM overrides in this class (its function in one
                # vtable only), or the reverse, is not the same function: refused (seen: WindowBaseDraw, slot 13 of
                # NnHelp, is REM's own NnHelp override of the base draw; spot check 23 Nov 2026)
                n11 = pointer_count(v11, a11 + v11.base)
                nrem = len(ref.slot_index.get(f, []))
                if (n11 >= 2) != (nrem >= 2):
                    out.append((s, 'Code', '1.1 slot %d of %s: the 1.1 function is in %d vtables, REM slot 0x%X in %d: an override, not used' % (
                        i, vrow['symbol'], n11, f, nrem), [], ''))
                    continue
                rs = [Recipe('slot', arg=(cname, off), index=i)]
                rs += [r for r in L.learn(f) if r.text() != rs[0].text()]
                out.append((s, 'Code', '1.1 slot %d of %s (lengths %d = %d)' % (i, vrow['symbol'], len(slots), len(slots)), rs, 'v11-slot'))
                seeded.add(s)
    with open(args['--out'], 'w', encoding='utf-8', newline='\n') as w:
        w.write('# remresolve recipes, learned from %s (column %s of %s). One line per recipe; a symbol with no recipe has an empty one.\n'
                % (os.path.basename(args['--ref']), col, os.path.basename(args['--seeds'])))
        w.write('symbol\tkind\tsource\tseed_confidence\trecipe\n')
        for sym, kind, src, rs, conf in out:
            for r in rs or [None]:
                w.write('%s\t%s\t%s\t%s\t%s\n' % (sym, kind, src.strip(), conf, r.text() if r else ''))
    n_code = sum(1 for s, k, src, rs, c in out if k == 'Code' and rs)
    print('learned: %d symbols with recipes (%d code), %d recipes' % (
        sum(1 for o in out if o[3]), n_code, sum(len(o[3]) for o in out)))


def read_recipes(path):
    syms = {}
    order = []
    for row in read_tsv(path):
        s = row['symbol']
        if s not in syms:
            syms[s] = {'kind': row['kind'], 'source': row['source'], 'seed': row['seed_confidence'], 'recipes': []}
            order.append(s)
        if row['recipe']:
            syms[s]['recipes'].append(Recipe.parse(row['recipe']))
    return order, syms


def fingerprint(a, f):
    return (a.size.get(f, 0), len(a.callees.get(f, [])), len(a.ftok.get(f, ())), frozenset(a.ftok.get(f, ())))


def drifted(p, q):
    """Two builds' resolutions of one symbol look like different functions: the size more than doubles or halves, or
    both reference strings / imports and share under a third of them."""
    if p[0] and not (0.5 <= q[0] / p[0] <= 2.0):
        return True
    if p[3] and q[3] and len(p[3] & q[3]) * 3 < len(p[3] | q[3]):
        return True
    return False


def cmd_resolve(args, exes):
    order, syms = read_recipes(args['--recipes'])
    builds = []
    table = {}
    for path in exes:
        a = Analysis(load(path))
        b = os.path.basename(path)
        builds.append(b)
        for s in order:
            rs = syms[s]['recipes']
            if not rs:
                table[(s, b)] = (None, 'no recipe', '', '', None)
                continue
            rva, st, conf, det = resolve(rs, a)
            if rva is not None and syms[s]['kind'] == 'Code':
                fp = fingerprint(a, rva)
            else:
                fp = None
            table[(s, b)] = (rva, st, conf, det, fp)
        print('%s: %d functions, %d strings/imports, %d RTTI vtables; resolved %d of %d' % (
            b, len(a.funcs), len(a.tokf), len(a.vt_class),
            sum(1 for s in order if table[(s, b)][1] == 'resolved'), len(order)), flush=True)
    with open(args['--out'], 'w', encoding='utf-8', newline='\n') as w:
        w.write('# remresolve per-build table: RVA from the image base, status (resolved / missing / conflict / ambiguous / no recipe),\n'
                '# confidence (certain / likely / weak), recipes that found something / recipes, the function fingerprint (bytes, callees, tokens),\n'
                '# seed: how the reference address was rated where it was learned (a "weak" or "unrated" seed is a guess: the recipes\n'
                '# then find the same function in every build, but whether it is the 1.1 function is not established)\n')
        w.write('symbol\tkind\tbuild\trva\tstatus\tconfidence\trecipes\tfingerprint\tseed\n')
        for s in order:
            for b in builds:
                rva, st, conf, det, fp = table[(s, b)]
                w.write('%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' % (s, syms[s]['kind'], b, '0x%X' % rva if rva is not None else '', st, conf,
                                                              det, '%d/%d/%d' % fp[:3] if fp else '', syms[s]['seed']))
    # the summary across builds
    if '--summary' in args:
        cmp_col = None
        cmp = {}
        if '--compare' in args:
            mp, cmp_col = args['--compare'].rsplit(':', 1)
            cmp = {r['symbol']: r.get(cmp_col, '') for r in read_tsv(mp)}
        with open(args['--summary'], 'w', encoding='utf-8', newline='\n') as w:
            # stable: resolved in every build from the first one that has it to the last, never a conflict, never a drift
            # (the builds are taken in the order given: oldest first)
            w.write('symbol\tkind\tsource\trecipes\tresolved_builds\tfirst_resolved\tconflicts\tgaps\tdrifts\tworst_confidence\t'
                    'stable_all\tstable_since_first\tcompare\n')
            for s in order:
                rows = [table[(s, b)] for b in builds]
                ok = [r for r in rows if r[1] == 'resolved']
                rank = {'certain': 0, 'likely': 1, 'weak': 2}
                worst = max((r[2] for r in ok), key=lambda c: rank[c], default='')
                first = next((i for i, r in enumerate(rows) if r[1] == 'resolved'), None)
                conflicts = sum(1 for r in rows if r[1] in ('conflict', 'ambiguous'))
                gaps = sum(1 for r in rows[first:] if r[1] != 'resolved') if first is not None else 0
                drifts = 0
                prev = None
                for r in rows:
                    if r[1] != 'resolved' or not r[4]:
                        continue
                    if prev and drifted(prev, r[4]):
                        drifts += 1
                    prev = r[4]
                stable = len(ok) == len(builds) and drifts == 0
                since = first is not None and gaps == 0 and drifts == 0
                c = ''
                if cmp_col:
                    want = cmp.get(s, '')
                    got = [r[0] for b, r in zip(builds, rows) if b == cmp_target(args)]
                    if want and got:
                        wl = {int(x, 16) for x in want.split(',') if x.strip()}
                        c = 'agree' if got[0] in wl else ('differ map=%s' % want if got[0] is not None else 'map only')
                    elif got and got[0] is not None:
                        c = 'new'
                w.write('%s\t%s\t%s\t%d\t%d/%d\t%s\t%d\t%d\t%d\t%s\t%s\t%s\t%s\n' % (
                    s, syms[s]['kind'], syms[s]['source'], len(syms[s]['recipes']), len(ok), len(builds),
                    builds[first].split('_Freelancer')[0] if first is not None else '', conflicts, gaps, drifts, worst,
                    'yes' if stable else 'no', 'yes' if since else 'no', c))


# ---------------------------------------------------------------------------------------------------------------------
# The per-patch check: a new REM build against the last verified one


RANK = {'certain': 0, 'likely': 1, 'weak': 2, '': 3}


def resolve_one(syms, s, a):
    """(rva, status, confidence, detail, fingerprint) of one symbol in one analysed build."""
    rs = syms[s]['recipes']
    if not rs:
        return (None, 'no recipe', '', '', None)
    rva, st, conf, det = resolve(rs, a)
    fp = fingerprint(a, rva) if rva is not None and syms[s]['kind'] == 'Code' else None
    return (rva, st, conf, det, fp)


def drift_report(order, syms, a_last, a_new):
    """Each symbol's change from the last verified build to the new one: [(symbol, change, detail)], change one of
    same, gained, LOST, WEAKER (lower confidence, or fewer recipes single it out), stronger, DRIFT (it resolves in both but the
    function looks like another: drifted()). The capitals refuse the patch until a reading confirms the symbol."""
    out = []
    for s in order:
        p = resolve_one(syms, s, a_last)
        q = resolve_one(syms, s, a_new)
        if p[1] == 'no recipe':
            continue
        okp, okq = p[1] == 'resolved', q[1] == 'resolved'
        detail = '%s %s %s -> %s %s %s' % (p[1], p[2] or '-', p[3], q[1], q[2] or '-', q[3])
        if okp and not okq:
            ch = 'LOST'
        elif okq and not okp:
            ch = 'gained'
        elif not okp:
            ch = 'same'   # missing / conflict before and after: nothing to compare
        elif p[4] and q[4] and drifted(p[4], q[4]):
            ch = 'DRIFT'
            detail += ' (fingerprint %d/%d/%d -> %d/%d/%d)' % (p[4][:3] + q[4][:3])
        else:
            # how many recipes single the function out alone (a recipe that now also finds another function is weaker)
            np_ = sum(1 for r in syms[s]['recipes'] if r.run(a_last) == {p[0]})
            nq = sum(1 for r in syms[s]['recipes'] if r.run(a_new) == {q[0]})
            if RANK[q[2]] > RANK[p[2]] or nq < np_:
                ch = 'WEAKER'
            elif RANK[q[2]] < RANK[p[2]] or nq > np_:
                ch = 'stronger'
            else:
                ch = 'same'
        out.append((s, ch, detail))
    return out


def cmd_drift(args, exes):
    """drift --recipes <recipes.tsv> --last <the last verified exe> <new exe> [--out <report.tsv>]: exit 0 = nothing lost,
    weaker or drifted; 1 = the new build needs a reading of the symbols in capitals before its table is used."""
    if len(exes) != 1 or '--last' not in args or '--recipes' not in args:
        print(cmd_drift.__doc__)
        return 2
    order, syms = read_recipes(args['--recipes'])
    a_last = Analysis(load(args['--last']))
    a_new = Analysis(load(exes[0]))
    rep = drift_report(order, syms, a_last, a_new)
    n = {}
    for s, ch, det in rep:
        n[ch] = n.get(ch, 0) + 1
    if '--out' in args:
        with open(args['--out'], 'w', encoding='utf-8', newline='\n') as w:
            w.write('# remresolve drift: %s (last verified) -> %s\nsymbol\tkind\tchange\tdetail\n' % (
                os.path.basename(args['--last']), os.path.basename(exes[0])))
            for s, ch, det in rep:
                w.write('%s\t%s\t%s\t%s\n' % (s, syms[s]['kind'], ch, det))
    for s, ch, det in rep:
        if ch not in ('same',):
            print('%-8s %-28s %s' % (ch, s, det))
    bad = sum(n.get(k, 0) for k in ('LOST', 'WEAKER', 'DRIFT'))
    print('drift %s -> %s: %d symbols; %s; %s' % (os.path.basename(args['--last']), os.path.basename(exes[0]), len(rep),
                                                 ', '.join('%s %d' % kv for kv in sorted(n.items())),
                                                 'REFUSE until read' if bad else 'nothing lost, weaker or drifted'))
    return 1 if bad else 0


def cmp_target(args):
    return os.path.basename(args.get('--compare-build', ''))


def cmd_info(path):
    a = Analysis(load(path))
    print('%s: base 0x%X, %d functions (.pdata), %d leaf/unlisted call targets, %d tokens, %d RTTI type names, %d vtables, '
          '%d exports, %d imports' % (path, a.im.base, len(a.funcs), len(set(a.callers) - a.func_set), len(a.tokf), len(a.td),
                                       len(a.vt_class), len(a.im.exports), len(a.im.imports)))


def cmd_exports(args, dlls):
    """Which of the names in --names (one mangled export name per line; '#' comments) each module exports."""
    names = [n.strip() for n in open(args['--names'], encoding='utf-8') if n.strip() and not n.startswith('#')]
    for path in dlls:
        ex = load(path).exports
        miss = [n for n in names if n not in ex]
        print('%s: %d of %d names exported%s' % (os.path.basename(path), len(names) - len(miss), len(names),
                                               ('; missing: ' + ' '.join(miss[:8]) + (' ...' if len(miss) > 8 else '')) if miss else ''))


def load(path):
    with open(path, 'rb') as f:
        return Image(f.read(), os.path.basename(path))


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    cmd = argv[0]
    args, pos = {}, []
    i = 1
    while i < len(argv):
        if argv[i].startswith('--'):
            args[argv[i]] = argv[i + 1]
            i += 2
        else:
            pos.append(argv[i])
            i += 1
    if cmd == 'learn':
        cmd_learn(args)
    elif cmd == 'resolve':
        cmd_resolve(args, pos)
    elif cmd == 'pair':
        cmd_pair(args)
    elif cmd == 'drift':
        return cmd_drift(args, pos)
    elif cmd == 'exports':
        cmd_exports(args, pos)
    elif cmd == 'info':
        for p in pos:
            cmd_info(p)
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
