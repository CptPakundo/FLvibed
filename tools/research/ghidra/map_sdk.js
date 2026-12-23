// The SDK layouts (map_sdk.ps1's compiler output) -> the map's SDK tables, in <map folder>:
//   sdk_layouts.tsv   one row per member of each SDK record, flattened (the bases' members at their offsets), with the
//                     record's size and primary vftable length: module (*), struct, base, size, offset, type, name, count,
//                     where, sdk, vfslots. Offsets and names are cl's (/d1reportAllClassLayout, the game's ABI); the types
//                     clang's (the same MS layout, -fdump-record-layouts); a record whose cl and clang layouts differ, or
//                     whose lines hold a compiler error (the SDKs define some structs twice), or that embeds / derives
//                     from such a record, is left out (fail closed; counted).
//   sdk_vtables.tsv   each vftable slot: sdk, class, vftable (primary = "", else the base it is for), slot, slots, method,
//                     MSVC-decorated name (from clang's AST; a deleting destructor's is built from the class's), where
//   sdk_methods.tsv   every declared function with its decorated name: name, mangled, virtual, static, sdk, where
//   sdk_vs_decomp.tsv the SDK layout beside Freelancer-Decomp's (layouts.tsv) for each struct both give: per struct
//                     "agree" / "names differ" / "conflict" (a Decomp member inside an SDK member or past its end, or
//                     another size), and the members that differ
//   sdk_sdks.tsv      a struct two SDKs give differently (the first in SDK order is used: FLSDK, FLHookSDK, FLUF)
// Usage: node map_sdk.js <sdk output folder (map_sdk.ps1 -Out)> <map folder>
'use strict';
const fs = require('fs');
const path = require('path');

const [sdkRoot, mapDir] = process.argv.slice(2);
if (!sdkRoot || !mapDir) { console.error('usage: node map_sdk.js <sdk folder> <map folder>'); process.exit(2); }
const ORDER = ['FLSDK', 'FLHookSDK', 'FLUF'];
const tsv = (p) => fs.existsSync(p) ? fs.readFileSync(p, 'utf8').split(/\r?\n/).slice(1).filter(Boolean).map((l) => l.split('\t')) : [];
const normFile = (f) => path.win32.normalize(f.replace(/\//g, '\\')).toLowerCase();
const short = (f) => f.replace(/\\/g, '/').replace(/^.*\/research\/repos\//i, '');

// --- cl /d1reportAllClassLayout ---
function parseCl(text) {
    const classes = new Map(), vtables = new Map();
    const lines = text.split(/\r?\n/);
    for (let i = 0; i < lines.length; i++) {
        let m = /^class (.+)\tsize\((\d+)\):$/.exec(lines[i]);
        if (m) {
            const c = { name: m[1], size: +m[2], leaves: [], bases: [], vfptrs: [] };
            const path = [];
            for (i += 2; i < lines.length && lines[i] !== '\t+---' && lines[i] !== ''; i++) {
                const l = /^\s*(\d+)(\.?)\t\| ((?:\| )*)(.*?)\s*$/.exec(lines[i]);
                const close = /^\s*\t\| ((?:\| )*)\+---$/.exec(lines[i]);
                if (close) { path.pop(); continue; }
                if (!l) continue; // <alignment member>, vbi tables
                const depth = l[3].length / 2, rest = l[4];
                path.length = depth;
                const b = /^\+--- \((base class|virtual base) (.+)\)$/.exec(rest);
                if (b) { if (depth === 0) c.bases.push({ name: b[2], off: +l[1], virtual: b[1] !== 'base class' }); path.push(b[2]); continue; }
                if (rest === '{vfptr}') { c.vfptrs.push({ off: +l[1], owner: path[path.length - 1] || c.name }); c.leaves.push({ off: +l[1], name: '{vfptr}', owner: path[path.length - 1] || '' }); continue; }
                if (rest === '{vbptr}') { c.leaves.push({ off: +l[1], name: '{vbptr}' }); continue; }
                const bf = /^(.*) \(bitstart=\d+,nbits=\d+\)$/.exec(rest);
                const decl = bf ? bf[1] : rest;
                const sp = decl.lastIndexOf(' ');
                c.leaves.push({ off: +l[1], name: sp >= 0 ? decl.slice(sp + 1) : decl, clType: sp >= 0 ? decl.slice(0, sp) : '', bit: !!(l[2] || bf) });
            }
            // virtual bases come after the closing line
            for (; i + 1 < lines.length && lines[i + 1] !== ''; i++) {
                const vb = /^\s*(\d+)\t\| \+--- \(virtual base (.+)\)$/.exec(lines[i + 1]);
                if (vb) c.bases.push({ name: vb[2], off: +vb[1], virtual: true });
            }
            if (!classes.has(c.name)) classes.set(c.name, c);
            else classes.get(c.name).twice = true;
            continue;
        }
        m = /^(.+)::\$vftable@(.*):$/.exec(lines[i]);
        if (m) {
            const slots = [];
            for (i++; i < lines.length && lines[i] !== ''; i++) {
                const s = /^\s*(\d+)\t\| (.*?)\s*$/.exec(lines[i]);
                if (s) slots[+s[1]] = s[2];
            }
            const key = m[1] + '\u0000' + m[2].replace(/@$/, '');
            if (!vtables.has(key)) vtables.set(key, { cls: m[1], for: m[2].replace(/@$/, ''), slots });
        }
    }
    return { classes, vtables };
}

// --- clang -fdump-record-layouts ---
function parseClang(text) {
    const recs = new Map();
    const blocks = text.split('*** Dumping AST Record Layout');
    for (const b of blocks) {
        const lines = b.split(/\r?\n/).filter((l) => /\|/.test(l));
        if (!lines.length) continue;
        const head = /^\s*0 \| (?:struct|class|union) (.+?)(?: \(empty\))?$/.exec(lines[0]);
        if (!head) continue;
        const size = /sizeof=(\d+)/.exec(b);
        const root = { kind: 'rec', name: head[1], children: [], depth: 0 };
        const stack = [root];
        for (const l of lines.slice(1)) {
            const m = /^\s*(\d+)(?::(\d+)-(\d+))? \|( +)(.*?)\s*$/.exec(l);
            if (!m) continue;
            const depth = (m[4].length - 1) / 2;
            const rest = m[5];
            let node;
            const base = /^(?:struct|class|union) (.+?) \((primary base|base|virtual base)\)(?: \(empty\))?$/.exec(rest);
            if (base) node = { kind: 'base', name: base[1], off: +m[1] };
            else if (/^\(.* (vftable|vbtable) pointer\)$/.test(rest)) node = { kind: rest.includes('vftable') ? 'vfptr' : 'vbptr', off: +m[1] };
            else if (/^\(.*\)$/.test(rest)) continue;
            else {
                // "TYPE NAME": the name is the last identifier; a member that is an unnamed struct / union shows its type only
                const nm = /^(.*?)\s*([A-Za-z_]\w*)$/.exec(rest);
                node = { kind: 'field', type: nm ? nm[1] : rest, name: nm ? nm[2] : '', off: +m[1], bit: m[2] !== undefined };
            }
            node.depth = depth;
            node.children = [];
            while (stack.length > depth) stack.pop();
            const parent = stack[stack.length - 1];
            if (parent) parent.children.push(node);
            stack.push(node);
        }
        const leaves = [];
        // bases and anonymous structs / unions are flattened, as cl prints them
        (function walk(n) {
            for (const c of n.children) {
                if (c.kind === 'base' || (c.kind === 'field' && /\((anonymous|unnamed)/.test(c.type + ' ' + c.name) && c.children.length)) { walk(c); continue; }
                leaves.push(c);
            }
        })(root);
        const bases = root.children.filter((c) => c.kind === 'base').map((c) => c.name);
        if (!recs.has(head[1])) recs.set(head[1], { size: size ? +size[1] : -1, leaves, bases });
    }
    return recs;
}

const TYPEDEFS = { uint: 'unsigned int', uchar: 'unsigned char', ushort: 'unsigned short', ulong: 'unsigned long', int64: '__int64',
    unsigned64: 'unsigned __int64', mstime: 'unsigned __int64', uint64: 'unsigned __int64', i64: '__int64', i32: 'int', i16: 'short',
    i8: 'char', u64: 'unsigned __int64', u32: 'unsigned int', u16: 'unsigned short', u8: 'unsigned char', f32: 'float', f64: 'double',
    byte: 'unsigned char', Id: 'unsigned int', SystemId: 'unsigned int', BaseId: 'unsigned int', ShipId: 'unsigned int',
    SolarId: 'unsigned int', ZoneId: 'unsigned int', ObjectId: 'unsigned int', EquipmentId: 'unsigned int', GoodId: 'unsigned int',
    ArchId: 'unsigned int', LocationId: 'unsigned int', FactionId: 'unsigned short', PilotId: 'unsigned int', size_t: 'unsigned int',
    'unsigned long': 'unsigned int', long: 'int', BYTE: 'unsigned char', WORD: 'unsigned short', DWORD: 'unsigned int', UINT: 'unsigned int',
    BOOL: 'int', ULONG: 'unsigned int', LONG: 'int', HRESULT: 'int', 'wchar_t': 'wchar_t', 'unsigned': 'unsigned int' };
// a clang type -> the map's type text (FLvibedMap.java resolveType: a primitive, a struct name, stars) and a count
function normType(t) {
    let s = t.replace(/\b(const|volatile|struct|class|union|enum)\b/g, ' ').replace(/__attribute__\(\([^)]*\)\)/g, ' ').replace(/\s+/g, ' ').trim();
    let count = 1;
    for (let m; (m = /\[(\d+)\]$/.exec(s)); s = s.slice(0, m.index).trim()) count *= +m[1];
    if (/\(\s*[^)]*\*\s*\)\s*\(/.test(s) || /\)\s*\(/.test(s)) return { type: 'void *', count }; // a function / member pointer
    s = s.replace(/&+$/, '*').replace(/\s*\*/g, '*').replace(/\*/g, ' *').replace(/\s+/g, ' ').replace(/ \*/g, '*').trim();
    s = s.replace(/^_Bool/, 'bool');
    // the SDKs' own typedefs (include\Typedefs.hpp) to the C names the applier knows
    const stars = (/\*+$/.exec(s) || [''])[0];
    const b = s.slice(0, s.length - stars.length).replace(/^(st6|std)::/, '');
    if (TYPEDEFS[b]) s = TYPEDEFS[b] + stars;
    return { type: s, count };
}

const decomp = new Map(); // struct -> {base, size, members[{off,name}]}
for (const c of tsv(path.join(mapDir, 'layouts.tsv'))) {
    const d = decomp.get(c[1]) || { base: c[2], size: c[3] ? parseInt(c[3], 16) : -1, members: [], mods: new Set() };
    if (c[3]) d.size = parseInt(c[3], 16);
    d.members.push({ off: parseInt(c[4], 16), name: c[6], type: c[5] });
    d.mods.add(c[0]);
    decomp.set(c[1], d);
}

const chosen = new Map(); // struct -> layout (first SDK in ORDER)
const vtRows = [], methodRows = new Map(), sdkDiff = [], leftOut = [], vtDone = new Set();
const counts = {};
const count = (k, n = 1) => { counts[k] = (counts[k] || 0) + n; };
for (const sdk of ORDER) {
    const dir = path.join(sdkRoot, sdk);
    if (!fs.existsSync(path.join(dir, 'cl_layout.txt'))) continue;
    const clText = fs.readFileSync(path.join(dir, 'cl_layout.txt'), 'utf8');
    const { classes, vtables } = parseCl(clText);
    const clangRecs = parseClang(fs.readFileSync(path.join(dir, 'clang_layout.txt'), 'utf8'));
    const records = new Map(tsv(path.join(dir, 'records.tsv')).map((c) => [c[0], { file: normFile(c[2]), line: +c[3], end: +c[4] || +c[3], rawFile: c[2] }]));
    const methods = tsv(path.join(dir, 'methods.tsv'));
    // the compilers' error lines
    const errs = [];
    for (const m of clText.matchAll(/^(.*?)\((\d+)\): (?:fatal )?error/gm)) errs.push([normFile(m[1].replace(/^.*?([A-Za-z]:[\\/])/, '$1')), +m[2]]);
    const clangErr = fs.existsSync(path.join(dir, 'clang.err')) ? fs.readFileSync(path.join(dir, 'clang.err'), 'utf8') : '';
    for (const m of clangErr.matchAll(/^(.*?):(\d+):\d+: (?:fatal )?error/gm)) errs.push([normFile(m[1]), +m[2]]);
    const bad = new Map();
    for (const [name, r] of records) {
        if (errs.some(([f, l]) => f === r.file && l >= r.line && l <= r.end)) bad.set(name, 'compiler error in its lines');
        const c = classes.get(name);
        if (c && c.twice) bad.set(name, 'two definitions');
    }
    // join cl and clang per SDK record
    const lay = new Map();
    for (const [name] of records) {
        const c = classes.get(name), k = clangRecs.get(name);
        if (!c || !k) { count(`${sdk}_no_layout`); continue; }
        if (c.size !== k.size) { bad.set(name, `size cl ${c.size} clang ${k.size}`); continue; }
        const kl = k.leaves.filter((x) => x.kind === 'field' || x.kind === 'vfptr');
        const cl = c.leaves.filter((x) => x.name !== '{vbptr}');
        if (c.bases.some((b) => b.virtual)) { bad.set(name, 'virtual base'); continue; }
        if (kl.length !== cl.length || kl.some((x, i) => x.off !== cl[i].off || (x.kind === 'field' && x.name && x.name !== cl[i].name))) {
            bad.set(name, 'cl and clang members differ'); continue;
        }
        const members = cl.map((x, i) => {
            if (x.name === '{vfptr}') return { off: x.off, name: x.owner && x.owner !== name ? `vftable_${x.owner.split('::').pop()}` : 'vftable', type: 'void *', count: 1, vf: x.owner || name };
            const n = normType(kl[i].type);
            return { off: x.off, name: x.name || `anon_${x.off.toString(16)}`, type: x.bit ? 'bitfield' : n.type, count: n.count, by: kl[i].type };
        });
        // a union's alternatives share an offset: the first stands for them
        for (let i = members.length - 1; i > 0; i--) if (members[i].off === members[i - 1].off) members.splice(i, 1);
        const primary = vtables.get(name + '\u0000');
        lay.set(name, { name, size: c.size, base: c.bases.length ? c.bases[0].name : '', members, vfslots: primary ? primary.slots.length : 0,
            where: `${short(records.get(name).rawFile)}:${records.get(name).line}`, sdk });
    }
    // taint: a record that embeds or derives from a left-out record
    for (let changed = true; changed;) {
        changed = false;
        for (const [name, l] of lay) {
            if (bad.has(name)) continue;
            const dep = [l.base, ...(classes.get(name).bases.map((b) => b.name)), ...l.members.filter((m) => !/\*$/.test(m.type)).map((m) => m.type)]
                .find((d) => d && bad.has(d));
            if (dep) { bad.set(name, `uses ${dep}`); changed = true; }
        }
    }
    for (const [name, why] of bad) {
        if (!records.has(name)) continue;
        count(`${sdk}_left_out`);
        lay.delete(name);
        leftOut.push([sdk, name, why].join('\t'));
    }
    for (const [name, l] of lay) {
        count(`${sdk}_layouts`);
        const have = chosen.get(name);
        if (!have) { chosen.set(name, l); continue; }
        const same = have.size === l.size && have.members.length === l.members.length && have.members.every((m, i) => m.off === l.members[i].off && m.name === l.members[i].name);
        if (!same) sdkDiff.push([name, have.sdk, have.size, sdk, l.size, have.where, l.where].join('\t'));
        else have.sdk += '+' + sdk;
    }
    // vtables: each slot's decorated name
    const byName = new Map();
    for (const m of methods) { const a = byName.get(m[0]) || []; a.push(m); byName.set(m[0], a); }
    for (const m of methods) {
        if (!methodRows.has(m[2])) methodRows.set(m[2], [m[0], m[2], m[4], m[5], sdk, short(m[7])].join('\t'));
    }
    const classCode = (cls) => { // the decorated class part ("Ship@Archetype@@"), from any of its methods' names
        for (const m of methods) if (m[0].startsWith(cls + '::') && m[0].split('::').length === cls.split('::').length + 1) {
            const x = /^\?(?:\?_[0-9A-Z]|\?[0-9A-Z]|[^@?]+@)(.+?@@)/.exec(m[2]);
            if (x) return x[1];
        }
        return null;
    };
    for (const v of vtables.values()) {
        if (!records.has(v.cls) || bad.has(v.cls) || vtDone.has(v.cls + '\u0000' + v.for)) continue; // the first SDK's
        vtDone.add(v.cls + '\u0000' + v.for);
        // the vftable's own decorated name, as the binaries export it: ??_7<class>6B@ (primary), ??_7<class>6B<base>@ (for a base)
        const cc = classCode(v.cls), bc = v.for ? classCode(v.for) : '';
        const sym = cc && bc !== null ? `??_7${cc}6B${bc}@` : '';
        for (let i = 0; i < v.slots.length; i++) {
            // an adjustor thunk's slot ("thunk: this-=N; goto X::f") points at a stub, not at X::f: no name for it
            if (/^&thunk:/.test(v.slots[i] || '')) { vtRows.push([sdk, v.cls, v.for, i, v.slots.length, '', '', 'adjustor thunk', sym].join('\t')); continue; }
            const s = /^&(.+)$/.exec(v.slots[i] || '');
            let qn = s ? s[1] : '', mangled = '', where = '';
            if (/::\{dtor\}$/.test(qn)) {
                const cc = classCode(qn.replace(/::\{dtor\}$/, ''));
                if (cc) mangled = `??_G${cc}UAEPAXI@Z`;
            } else if (qn) {
                const cands = (byName.get(qn) || []).filter((m) => m[4] === '1');
                if (cands.length === 1) { mangled = cands[0][2]; where = short(cands[0][7]); }
                else if (cands.length > 1) count(`${sdk}_slot_overloaded`);
            }
            if (qn === 'purecall' || /_purecall/.test(qn)) qn = '';
            vtRows.push([sdk, v.cls, v.for, i, v.slots.length, qn, mangled, where, sym].join('\t'));
            count(mangled ? `${sdk}_slots_decorated` : `${sdk}_slots_bare`);
        }
    }
}

// the SDK beside Decomp
const vsRows = [];
const fold = (n) => n.replace(/^m_/, '').replace(/[_]/g, '').toLowerCase();
function decompFlat(name, seen = new Set()) {
    const d = decomp.get(name);
    if (!d || seen.has(name)) return [];
    seen.add(name);
    return [...(d.base ? decompFlat(d.base, seen) : []), ...d.members];
}
const PSIZE = { char: 1, 'signed char': 1, 'unsigned char': 1, bool: 1, short: 2, 'unsigned short': 2, wchar_t: 2, int: 4, 'unsigned int': 4,
    float: 4, double: 8, __int64: 8, 'unsigned __int64': 8, 'long long': 8, 'unsigned long long': 8 };
const memberEnd = (l, i) => { // a member's end: a primitive's / pointer's size times its count, else the next member
    const m = l.members[i];
    const one = /\*$/.test(m.type) ? 4 : PSIZE[m.type];
    return one ? m.off + one * m.count : i + 1 < l.members.length ? l.members[i + 1].off : l.size;
};
const lastPart = (n) => n.split('::').pop();
const shortCount = new Map();
for (const n of chosen.keys()) shortCount.set(lastPart(n), (shortCount.get(lastPart(n)) || 0) + 1);
for (const [name, l] of chosen) {
    // Decomp names its structs without namespaces: the SDK's last part when no other SDK struct ends in it
    const dn = decomp.has(name) ? name : shortCount.get(lastPart(name)) === 1 && decomp.has(lastPart(name)) ? lastPart(name) : null;
    if (!dn) continue;
    l.decompName = dn;
    const d = decomp.get(dn);
    const dm = decompFlat(dn);
    const diffs = [];
    let conflict = d.size > 0 && d.size !== l.size;
    for (const m of dm) {
        const at = l.members.find((x) => x.off === m.off);
        if (at) { if (fold(at.name) !== fold(m.name) && !/^(unk|unknown|pad|field|data|_)/i.test(at.name)) diffs.push(`0x${m.off.toString(16)} ${at.name}/${m.name}`); continue; }
        const ii = l.members.findLastIndex((x) => x.off < m.off);
        const inside = ii >= 0 ? l.members[ii] : null;
        if (m.off >= l.size) { conflict = true; diffs.push(`0x${m.off.toString(16)} past the SDK end`); continue; }
        if (!inside || memberEnd(l, ii) <= m.off) { diffs.push(`0x${m.off.toString(16)} ${m.name} in padding`); continue; }
        // inside an SDK member: a conflict unless that member is a byte array / unknown block (Decomp refines it)
        // inside a by-value struct (a list, a matrix) or a block is a finer reading; only two primitives overlapping disagree
        const prim = /\*$/.test(inside.type) || PSIZE[inside.type];
        if (/^pad/i.test(m.name)) { diffs.push(`0x${m.off.toString(16)} ${m.name} in padding`); continue; }
        if (/^(unk|unknown|pad|data|dunno|_)/i.test(inside.name) || inside.count > 1 || !prim) { diffs.push(`0x${m.off.toString(16)} ${m.name} refines ${inside.name}`); continue; }
        conflict = true;
        diffs.push(`0x${m.off.toString(16)} ${m.name} inside ${inside.name}@0x${inside.off.toString(16)}`);
    }
    const verdict = conflict ? 'conflict' : diffs.some((x) => !/refines|in padding/.test(x)) ? 'names differ' : 'agree';
    l.vsDecomp = verdict;
    count(`vs_decomp_${verdict.replace(' ', '_')}`);
    vsRows.push([name + (dn !== name ? ` (Decomp ${dn})` : ''), verdict, l.sdk, '0x' + l.size.toString(16), d.size > 0 ? '0x' + d.size.toString(16) : '', [...d.mods].join(','), diffs.slice(0, 12).join('; ')].join('\t'));
}

const layRows = [];
for (const [name, l] of chosen)
    for (const m of l.members)
        layRows.push(['*', name, l.base, '0x' + l.size.toString(16), '0x' + m.off.toString(16), m.type, m.name, m.count > 1 ? String(m.count) : '', l.where, l.sdk, l.vfslots,
            l.vsDecomp || '', l.decompName || ''].join('\t'));
fs.writeFileSync(path.join(mapDir, 'sdk_layouts.tsv'), 'module\tstruct\tbase\tsize\toffset\ttype\tname\tcount\twhere\tsdk\tvfslots\tvs_decomp\tdecomp_name\n' + layRows.join('\n') + '\n');
fs.writeFileSync(path.join(mapDir, 'sdk_vtables.tsv'), 'sdk\tclass\tfor\tslot\tslots\tmethod\tmangled\twhere\tvftable\n' + vtRows.join('\n') + '\n');
fs.writeFileSync(path.join(mapDir, 'sdk_methods.tsv'), 'name\tmangled\tvirtual\tstatic\tsdk\twhere\n' + [...methodRows.values()].join('\n') + '\n');
fs.writeFileSync(path.join(mapDir, 'sdk_vs_decomp.tsv'), 'struct\tverdict\tsdk\tsdk size\tdecomp size\tdecomp module\tdifferences (first 12)\n' + vsRows.join('\n') + '\n');
fs.writeFileSync(path.join(mapDir, 'sdk_left_out.tsv'), 'sdk\tstruct\twhy\n' + leftOut.join('\n') + '\n');
fs.writeFileSync(path.join(mapDir, 'sdk_sdks.tsv'), 'struct\tused\tsize\tother\tsize\tused where\tother where\n' + sdkDiff.join('\n') + '\n');
console.error(`map_sdk: ${chosen.size} layouts, ${vtRows.length} vftable slots, ${methodRows.size} decorated functions, ${sdkDiff.length} structs two SDKs give differently; ` + JSON.stringify(counts));
