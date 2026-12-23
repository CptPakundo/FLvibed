// Freelancer-Decomp's headers -> the map's layout table: every class / struct member whose line states its RETAIL offset in
// a trailing comment ("WinControl* ContinueButton; // +0x9e0"), as "struct, base, size, offset, type, name, count, where".
// Decomp's compiled layouts are not retail's (its docs\re\deviations.md: no retail ABI); its offset comments are, by its
// own rule, read from the listing, so only they are taken. Fail-closed per struct: offsets that go backwards or members that
// overlap leave the whole struct out (listed on stderr). The size is a static_assert(sizeof(X) == N) when there is one,
// else empty (the applier ends the struct at its last member). Class names become the retail RTTI name the sources cite
// (NnDealer -> NN_Dealer, as map_decomp.js does). Member types are written as the source has them; the applier resolves
// the primitive ones, pointers and the structs of this table, and fills any other member as bytes up to the next offset.
// The first column is the binary the header's folder builds ("*" for src\include: any binary).
// Usage: node map_layouts.js <decomp root> [out.tsv]
'use strict';
const fs = require('fs');
const path = require('path');

const [root, out] = process.argv.slice(2);
if (!root) { console.error('usage: node map_layouts.js <decomp root> [out.tsv]'); process.exit(2); }
function walk(dir, acc) {
    for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
        const p = path.join(dir, e.name);
        if (e.isDirectory()) walk(p, acc); else if (/\.(h|hpp)$/i.test(e.name)) acc.push(p);
    }
    return acc;
}
const SKIP = new Set(['FLServer', 'RP9', 'rpclocal', 'movie', 'imeui', 'luaprofile', 'SoundStreamer', 'MemoryDiagnostics', 'ReadFile', 'RemoteCommon', 'Resources']);
const files = walk(path.join(root, 'src'), []).filter((f) => !SKIP.has(path.relative(path.join(root, 'src'), f).split(path.sep)[0])).sort();

// RTTI names (as map_decomp.js)
const folded = new Map();
const texts = new Map();
for (const f of walk(path.join(root, 'src'), [])) {
    const t = fs.readFileSync(f, 'latin1');
    texts.set(f, t);
    for (const m of t.matchAll(/\.\?A[VU](\w+)@@/g)) {
        const k = m[1].replace(/_/g, '').toLowerCase();
        const s = folded.get(k) || new Set(); s.add(m[1]); folded.set(k, s);
    }
}
const retail = (c) => { const s = folded.get(c.replace(/_/g, '').toLowerCase()); return s && s.size === 1 ? [...s][0] : c; };

const sizes = new Map();
const structs = new Map(); // name -> {base, members: [{off, type, name, count, where}], where}
const dup = new Set();
for (const f of files) {
    const rel = path.relative(root, f).replace(/\\/g, '/');
    const lines = texts.get(f).split(/\r?\n/);
    for (const l of lines) {
        const m = /static_assert\s*\(\s*sizeof\s*\(\s*(\w+)\s*\)\s*==\s*(0x[0-9a-fA-F]+|\d+)/.exec(l);
        if (m) sizes.set(retail(m[1]), Number(m[2]));
    }
    // class bodies: a "class|struct X [: public B] {" line, then members at the class's own depth
    const stack = [];
    let depth = 0;
    lines.forEach((raw, i) => {
        const l = raw.replace(/\/\*.*?\*\//g, '');
        const code = l.replace(/\/\/.*$/, '');
        const head = /^\s*(?:class|struct)\s+(?:__declspec\([^)]*\)\s*)?([A-Za-z_]\w*)\s*(?:final\s*)?(?::\s*(?:public|private|protected)?\s*([\w:]+)[^{]*)?\{?\s*$/.exec(code);
        if (head && !/;\s*$/.test(code)) stack.push({ name: head[1], base: head[2] || '', depth: depth + 1, start: i + 1, members: [] });
        const top = stack[stack.length - 1];
        if (top && depth === top.depth && /;/.test(code)) {
            const mm = /^\s*((?:const\s+|volatile\s+|unsigned\s+|signed\s+|struct\s+|class\s+|enum\s+)*[A-Za-z_][\w:]*(?:\s*<[^;]*>)?(?:\s+(?:int|long|short|char))?(?:\s*\*+\s*|\s+)(?:const\s*\*?\s*)?)([A-Za-z_]\w*)\s*(?:\[\s*(\w+)\s*\])?\s*;\s*\/\/\s*\+0x([0-9a-fA-F]+)\b/.exec(l);
            if (mm && !/^\s*(return|using|typedef|static|friend)\b/.test(l))
                top.members.push({ off: parseInt(mm[4], 16), type: mm[1].replace(/\s+/g, ' ').trim(), name: mm[2], count: mm[3] || '', where: `${rel}:${i + 1}` });
        }
        for (const ch of code) { if (ch === '{') depth++; else if (ch === '}') depth--; }
        if (top && !top.opened && depth >= top.depth) top.opened = true;
        // a head whose brace has not come yet stays open (the brace is on the next line)
        while (stack.length && stack[stack.length - 1].opened && depth < stack[stack.length - 1].depth) {
            const s = stack.pop();
            if (!s.members.length) continue;
            const name = retail(s.name);
            if (structs.has(name)) { dup.add(name); continue; }
            structs.set(name, { base: s.base ? retail(s.base.split('::').pop()) : '', members: s.members, where: `${rel}:${s.start}` });
        }
    });
}

// fail-closed checks
const PRIM = { char: 1, 'unsigned char': 1, 'signed char': 1, bool: 1, uint8_t: 1, int8_t: 1, BYTE: 1, short: 2, 'unsigned short': 2,
    uint16_t: 2, int16_t: 2, wchar_t: 2, WORD: 2, int: 4, unsigned: 4, 'unsigned int': 4, long: 4, 'unsigned long': 4, float: 4,
    uint32_t: 4, int32_t: 4, DWORD: 4, BOOL: 4, intptr_t: 4, uintptr_t: 4, size_t: 4, UINT: 4, ULONG: 4, LONG: 4, HRESULT: 4,
    double: 8, int64_t: 8, uint64_t: 8, __int64: 8, 'unsigned __int64': 8, 'long long': 8, 'unsigned long long': 8 };
// the binary a struct belongs to: its header's folder (src\include and the shared folders: "*", every binary)
const MODULE = { freelancer: 'Freelancer.exe', Common: 'Common.dll', IVP: 'Common.dll', Content: 'Content.dll', Server: 'Server.dll',
    DALib: 'DALib.dll', Deformable2: 'Deformable2.dll', EngBase: 'EngBase.dll', RP8: 'rp8.dll', RendComp: 'rendcomp.dll',
    RemoteClient: 'RemoteClient.dll', RemoteServer: 'RemoteServer.dll', Shading: 'Shading.dll', SoundManager: 'SoundManager.dll',
    Thorn: 'THORN.dll', alchemy: 'Alchemy.dll', dacom: 'DACOM.dll', flmaterials: 'FLMaterials.dll', system: 'System.dll',
    x86math: 'x86math.dll', ximage: 'ximage.dll' };
const bad = [];
const rows = [];
for (const [name, s] of [...structs].sort()) {
    if (dup.has(name)) { bad.push(`${name}: defined twice`); continue; }
    const ms = s.members;
    let ok = true;
    for (let k = 1; k < ms.length; k++) {
        const prev = ms[k - 1], cur = ms[k];
        const t = prev.type.replace(/^const /, '');
        const psize = /\*/.test(t) ? 4 : PRIM[t];
        const n = /^\d+$|^0x[0-9a-f]+$/i.test(prev.count) ? Number(prev.count) : prev.count ? NaN : 1;
        if (cur.off <= prev.off || (psize && n === n && prev.off + psize * n > cur.off)) { ok = false; bad.push(`${name}: ${prev.name} +0x${prev.off.toString(16)} / ${cur.name} +0x${cur.off.toString(16)}`); break; }
    }
    if (!ok) { structs.delete(name); continue; }
    const mod = MODULE[s.where.split('/')[1]] || '*';
    for (const m of ms)
        rows.push([mod, name, s.base, sizes.has(name) ? '0x' + sizes.get(name).toString(16) : '', '0x' + m.off.toString(16), m.type, m.name, m.count, m.where].join('\t'));
}
const text = 'module\tstruct\tbase\tsize\toffset\ttype\tname\tcount\twhere\n' + rows.join('\n') + '\n';
if (out) fs.writeFileSync(out, text); else process.stdout.write(text);
console.error(`map_layouts: ${files.length} headers, ${structs.size} structs, ${rows.length} members; ${bad.length} left out (fail-closed):`);
for (const b of bad.slice(0, 40)) console.error('  ' + b);
if (bad.length > 40) console.error(`  ... ${bad.length - 40} more`);
