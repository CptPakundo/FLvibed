# Whether two release builds of one source, made in two folders, are the same program. The DLLs cannot be compared byte for byte: MSVC names
# every lambda and unnamed namespace by a hash of the source's full path, and the linker orders and folds identical functions (/OPT:ICF) by
# those names, so the same code came out 128 bytes larger in one folder than in another (8ca836bd3 in flvibed_export_20261222_210331, made
# twice; equal in flvibed_export_pkg). So each step is compared before the next can hide it:
#   the objects    the same ones, in each the same sections (code, constants, data, start tables): their bytes and every relocation, by its
#                  target's name. Taken out: those hashes, the compile time (__DATE__, __TIME__)
#   the libraries  every member linked from a library of the checkout (SDL3), the same way; the toolset's own (the CRT) by the Rich header:
#                  the linker writes the tools' builds and how many objects each made into the DLL
#   the linker     the same functions linked from the same objects (the maps), and the image without folding (build.cmd relink, the
#                  release's own line): every section of one size, .reloc but for its padding (a word a page at most)
#   the folding    the release's .text within FOLDING bytes: folders tried gave 0, 0, 80 and 128
# Usage: python same_code.py <checkout> <the other checkout>, each after build.cmd release and relink; exit 0: the same; 1: not, or a file missing
import collections
import glob
import hashlib
import os
import re
import struct
import sys

FOLDING = 512
HASHES = re.compile(rb'(?<=lambda_)[0-9a-f]{32}|(?<=A0x)[0-9a-f]{8}')
CLOCK = re.compile(rb'[0-2]\d:[0-5]\d:[0-5]\d\0|[A-Z][a-z]{2} [ 0-3]\d 20\d\d\0')


def bare(b):
    return HASHES.sub(lambda m: b'#' * len(m[0]), b)


def sections(b):
    # an object's sections as (name, flags, size, their bytes and relocations): a multiset, their order goes by the names
    machine, count = struct.unpack_from('<HH', b, 0)
    if machine == 0 and count == 0xFFFF:  # (/bigobj)
        count, table, symbols, at, size = struct.unpack_from('<III', b, 44) + (56, 20)
    else:
        table, symbols, at, size = struct.unpack_from('<II', b, 8) + (20 + struct.unpack_from('<H', b, 16)[0], 18)
    strings = table + symbols * size

    def text(raw):
        if raw[:4] == b'\0\0\0\0':
            start = strings + struct.unpack_from('<I', raw, 4)[0]
            raw = b[start:b.index(b'\0', start)]
        return bare(raw.rstrip(b'\0'))

    def target(sym):
        o = table + sym * size
        name = text(b[o:o + 8])
        section = struct.unpack_from('<i' if size == 20 else '<h', b, o + 12)[0]
        if name.startswith(b'??_C@') and section > 0:  # (a string is named after its words, the compile time's too: the words themselves)
            length, where = struct.unpack_from('<II', b, at + 40 * (section - 1) + 16)
            return b'"' + CLOCK.sub(b'', bare(b[where:where + length]))
        return name

    out = collections.Counter()
    for i in range(count):
        raw, _, _, length, where, relocs, _, many, _, flags = struct.unpack_from('<8sIIIIIIHHI', b, at + 40 * i)
        name = raw.rstrip(b'\0')
        if name.startswith((b'.debug', b'.drectve', b'.chks')):
            continue
        h = hashlib.sha256(CLOCK.sub(b'', bare(b[where:where + length])) if where else b'')
        if flags & 0x01000000 and many == 0xFFFF:  # (more relocations than the field holds: the first one says how many)
            many, relocs = struct.unpack_from('<I', b, relocs)[0] - 1, relocs + 10
        for r in range(many):
            off, sym, kind = struct.unpack_from('<IIH', b, relocs + 10 * r)
            h.update(struct.pack('<IH', off, kind) + target(sym) + b'\0')
        out[name, flags, length, h.hexdigest()] += 1
    return out


def members(path):
    # a library's objects by their file name (the later of two alike beside the first)
    b, at, names, out = open(path, 'rb').read(), 8, b'', collections.defaultdict(list)
    while at + 60 <= len(b):
        name, size = b[at:at + 16].rstrip(), int(b[at + 48:at + 58])
        body = b[at + 60:at + 60 + size]
        if name == b'//':
            names = body
        elif name != b'/':
            if re.match(rb'/\d+$', name):
                name = re.split(rb'[\0\n]', names[int(name[1:]):], maxsplit=1)[0]
            out[re.split(r'[\\/]', name.decode('latin1').rstrip('/'))[-1].lower()].append(body)
        at += 60 + size + size % 2
    return out


def functions(path):
    out = collections.Counter()
    for line in open(path, 'rb'):
        m = re.match(rb'\s+0001:[0-9a-f]{8}\s+(\S+)\s+[0-9a-f]{8}\s+(.*)', line)
        if m:
            out[bare(m[1]), m[2].split()[-1]] += 1
    return out


def image(path):
    b = open(path, 'rb').read()
    pe = struct.unpack_from('<I', b, 0x3C)[0]
    count, opt = struct.unpack_from('<H', b, pe + 6)[0], struct.unpack_from('<H', b, pe + 20)[0]
    sizes = {}
    for i in range(count):
        name, size = struct.unpack_from('<8sI', b, pe + 24 + opt + 40 * i)
        sizes[name.rstrip(b'\0').decode()] = size
    end = b.find(b'Rich', 0, pe)
    key = struct.unpack_from('<I', b, end + 4)[0] if end > 0 else 0
    words = [struct.unpack_from('<I', b, o)[0] ^ key for o in range(0x80, max(end, 0x80), 4)]
    return sizes, sorted(zip(words[4::2], words[5::2]))  # (a tool's id and build, how many objects)


def main(here, there):
    bad = []
    say = bad.append
    at = [os.path.join(d, 'build', 'release') for d in (here, there)]
    objs = [{os.path.basename(p): p for p in glob.glob(os.path.join(d, 'obj', 'flvibed', '*.obj'))} for d in at]
    if not objs[0] or set(objs[0]) != set(objs[1]):
        say('object files: %d here, %d there, %s on one side only' % (len(objs[0]), len(objs[1]), sorted(set(objs[0]) ^ set(objs[1]))[:5]))
    code = 0
    for name in sorted(set(objs[0]) & set(objs[1])):
        a, b = (sections(open(o[name], 'rb').read()) for o in objs)
        code += sum(k[2] * n for k, n in a.items() if k[0].startswith(b'.text'))
        if a != b:
            say('%s: %s' % (name, ', '.join('%s of %d bytes' % (k[0].decode(), k[2]) for k in list((a - b) + (b - a))[:3])))

    dlls = [[image(os.path.join(d, 'build', w, 'FLvibed.dll')) for w in ('release', 'relink')] for d in (here, there)]
    maps = [[functions(os.path.join(d, 'build', w, 'FLvibed.map')) for w in ('release', 'relink')] for d in (here, there)]
    for i, which in enumerate(('release', 'relink')):
        a, b = maps[0][i], maps[1][i]
        if not a or a != b:
            say('%s: %d functions here, %d there, e.g. %s' % (which, sum(a.values()), sum(b.values()), list((a - b) + (b - a))[:3]))
        if not dlls[0][i][1] or dlls[0][i][1] != dlls[1][i][1]:
            say('%s: made by other tools (the Rich header)' % which)
    a, b = dlls[0][1][0], dlls[1][1][0]
    pages = sum(a.values()) // 4096
    off = [n for n in sorted(set(a) | set(b)) if abs(a.get(n, -1 << 30) - b.get(n, 0)) > (2 * pages if n == '.reloc' else 0)]
    if off:
        say('the image without folding: %s' % ', '.join('%s %s here, %s there' % (n, a.get(n), b.get(n)) for n in off))
    folded = dlls[1][0][0]['.text'] - dlls[0][0][0]['.text']
    if abs(folded) > FOLDING:
        say('folding: .text %+d bytes there, more than a folder name explains (%d)' % (folded, FOLDING))

    libs = [{os.path.basename(p)[:-4].lower(): p for p in glob.glob(os.path.join(d, 'build', 'sdl3', '*', 'lib', '*.lib'))} for d in (here, there)]
    linked = collections.defaultdict(set)
    for _, origin in maps[0][0]:
        lib, colon, name = origin.decode('latin1').partition(':')
        if colon and lib.lower() in libs[0]:
            linked[lib.lower()].add(name.lower())
    if not linked or set(libs[0]) != set(libs[1]):
        say('libraries of the checkout: %s here, %s there, linked %s' % (sorted(libs[0]), sorted(libs[1]), sorted(linked)))
    count = 0
    for lib in linked if set(libs[0]) == set(libs[1]) else ():
        a, b = members(libs[0][lib]), members(libs[1][lib])
        for name in sorted(linked[lib]):
            count += 1
            if name not in a or [sections(m) for m in a[name]] != [sections(m) for m in b.get(name, [])]:
                say('%s of %s.lib' % (name, lib))

    for line in bad[:20]:
        print('differs  ' + line)
    print('same code: %s (%d objects, %d bytes of code; %d library members; %d tools; folding %+d bytes)'
          % ('NO, %d difference(s)' % len(bad) if bad else 'yes', len(objs[0]), code, count, len(dlls[0][0][1]), folded))
    return 1 if bad else 0


if __name__ == '__main__':
    try:
        sys.exit(main(*sys.argv[1:3]))
    except (OSError, TypeError, struct.error, ValueError, KeyError) as e:
        print('same code: NOT compared: %r' % e)
        sys.exit(1)
