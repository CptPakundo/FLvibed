// Two outside sources of the map -> name tables (module, address, name, source, kind, where, note), the same columns as
// map_decomp.js:
//   haydn    HaydnTrigg/Freelancer config/<build>/splits/<binary>.json (an IDA run over retail 1.1: every function's address,
//            size and scope; no licence stated, so its rows stay out of git): one row per function, kind "bounds" with the
//            size in the note; a name that is not IDA's own default (sub_, nullsub_, unknown_libname_, SEH_, j_) also as
//            kind "name" (mangled C++ names as they are: the applier demangles them)
//   liberty  HaydnTrigg/Liberty Code/<module>/Export/AlternateNames/Code0.cpp (GPL-3.0; "/alternatename:<mangled>=_sub_<hex>"):
//            kind "name"
// The module is the binary whose executable section holds the address (PE headers of the bin folder) and must be the one
// the file is for, else the row is dropped (counted). Fetched copies live in research\ghidra\ext\ (ghidra.ps1 -Map fetches
// them: gh api / raw.githubusercontent.com, read-only).
// Usage: node map_ext.js <bin folder> <haydn splits folder> <liberty folder> <out haydn.tsv> <out liberty.tsv>
'use strict';
const fs = require('fs');
const path = require('path');

const [binDir, haydnDir, libertyDir, outH, outL] = process.argv.slice(2);
if (!outL) { console.error('usage: node map_ext.js <bin folder> <haydn splits> <liberty folder> <out haydn.tsv> <out liberty.tsv>'); process.exit(2); }

function peRanges(file) {
    const b = fs.readFileSync(file);
    const pe = b.readUInt32LE(0x3c);
    const nsec = b.readUInt16LE(pe + 6), optSize = b.readUInt16LE(pe + 20), opt = pe + 24;
    const base = b.readUInt32LE(opt + 28);
    const exec = [];
    for (let i = 0; i < nsec; i++) {
        const s = opt + optSize + i * 40;
        if (b.readUInt32LE(s + 36) & 0x20000000)
            exec.push([base + b.readUInt32LE(s + 12), base + b.readUInt32LE(s + 12) + Math.max(b.readUInt32LE(s + 8), b.readUInt32LE(s + 16))]);
    }
    return exec;
}
const mods = fs.readdirSync(binDir).filter((f) => /\.(dll|exe)$/i.test(f)).map((f) => ({ name: f, exec: peRanges(path.join(binDir, f)) }));
// whether va lies in an executable section of binary `bin` (the preferred bases overlap: Content.dll's image covers six
// other DLLs', so the file a row comes from names its binary and the address must fall inside it)
const inside = (va, bin) => mods.some((m) => m.name === bin && m.exec.some(([a, z]) => va >= a && va < z));
const byLower = (n) => (mods.find((m) => m.name.toLowerCase() === n.toLowerCase()) || {}).name;
// IDA's own names (and its "<name>_SEH" exception funclets, which are not the function itself)
const DEFAULT_NAME = /^(sub_|nullsub_|unknown_libname_|SEH_|j_|loc_|locret_|def_|jpt_)|_SEH$/;
const head = 'module\taddress\tname\tsource\tkind\twhere\tnote\n';
const hex = (va) => '0x' + va.toString(16).toUpperCase();

// haydn
const hRows = [];
const hStat = {};
for (const f of fs.readdirSync(haydnDir).filter((x) => x.endsWith('.json')).sort()) {
    const bin = byLower(f.replace(/\.json$/, ''));
    const st = hStat[f] = { functions: 0, named: 0, dropped: 0, module: bin || '(not in the project)' };
    if (!bin) continue;
    const j = JSON.parse(fs.readFileSync(path.join(haydnDir, f), 'utf8'));
    for (const obj of Object.keys(j)) for (const [name, v] of Object.entries(j[obj])) {
        const va = v.address;
        if (!inside(va, bin)) { st.dropped++; continue; }
        st.functions++;
        hRows.push([bin, hex(va), '', 'haydn', 'bounds', `splits/${f}`, `size=${v.size}`].join('\t'));
        if (!DEFAULT_NAME.test(name)) {
            st.named++;
            hRows.push([bin, hex(va), name, 'haydn', 'name', `splits/${f}`, `scope=${v.scope}`].join('\t'));
        }
    }
}
fs.writeFileSync(outH, head + hRows.join('\n') + '\n');

// liberty
const lRows = [];
const lStat = {};
const FOLDER = { FreeLancer: 'Freelancer.exe', RP8: 'rp8.dll', RendComp: 'rendcomp.dll', THORN: 'THORN.dll', ximage: 'ximage.dll' };
for (const f of fs.readdirSync(libertyDir).filter((x) => x.endsWith('.Code0.cpp')).sort()) {
    const m = f.replace(/\.Code0\.cpp$/, '');
    const bin = FOLDER[m] || byLower(m + '.dll');
    const st = lStat[m] = { named: 0, dropped: 0, module: bin || '(not in the project)' };
    if (!bin) continue;
    for (const line of fs.readFileSync(path.join(libertyDir, f), 'utf8').split('\n')) {
        const r = /alternatename:([^=_][^=]*)=_sub_([0-9A-Fa-f]+)"/.exec(line);
        if (!r || DEFAULT_NAME.test(r[1])) continue;
        const va = parseInt(r[2], 16);
        if (!inside(va, bin)) { st.dropped++; continue; }
        st.named++;
        lRows.push([bin, hex(va), r[1], 'liberty', 'name', `AlternateNames/${f}`, ''].join('\t'));
    }
}
fs.writeFileSync(outL, head + lRows.join('\n') + '\n');
console.error('map_ext haydn: ' + JSON.stringify(hStat));
console.error('map_ext liberty: ' + JSON.stringify(lStat));
