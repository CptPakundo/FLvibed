// Checks a name table of the map (map_decomp.js / map_ext.js output: module, address, name, source, ...) against a text
// export of the Ghidra project (FLvibedExport.java): per module and source, how many rows land on a function's entry, inside
// a function (not its entry), or on no function; and where the project already has a name from elsewhere (an export, flexe.h,
// docs\game: source IMPORTED / USER_DEFINED, never an "Unwind@" or a FUN_), whether the last name component agrees
// (case and underscores ignored). Its disagreements are listed with --list. The anchor test before applying a source to a
// binary: a source whose addresses do not land on the binary's function entries, or whose names disagree with its exports,
// is not the same build.
// --sample N: N rows (fixed seed) where flexe.h / docs\game name the function (USER_DEFINED), both names side by side.
// --gaps: the gap functions against the function list's sizes (below).
// Usage: node map_check.js <export folder> <table.tsv>... [--list] [--module M] [--sample N] [--gaps]
'use strict';
const fs = require('fs');
const path = require('path');

const args = process.argv.slice(2);
const list = args.includes('--list');
const onlyMod = args.includes('--module') ? args[args.indexOf('--module') + 1] : null;
const files = args.filter((a, i) => !a.startsWith('--') && args[i - 1] !== '--module' && args[i - 1] !== '--sample');
const [exp, ...tables] = files;
if (!exp || !tables.length) { console.error('usage: node map_check.js <export folder> <table.tsv>... [--list] [--module M]'); process.exit(2); }

const fold = (s) => s.replace(/<.*$/, '').replace(/[_~]/g, '').toLowerCase();
// the last name component; an MSVC mangled name gives its function name (?name@Class@@...), a constructor / destructor
// its class (??0Class@@ / ??1Class@@), another operator its code (??4 -> "??4")
const lastOf = (n) => {
    let m;
    if ((m = /^\?\?[01]\??\$?(\w+)@/.exec(n))) return m[1];
    if ((m = /^(\?\?_?\w)/.exec(n))) return m[1];
    if ((m = /^\?(\w+)@/.exec(n))) return m[1];
    return n.split('::').pop();
};
const progs = new Map();
function prog(mod) {
    if (progs.has(mod)) return progs.get(mod);
    const f = path.join(exp, mod, 'functions.tsv');
    if (!fs.existsSync(f)) { progs.set(mod, null); return null; }
    const entries = new Map(), starts = [];
    for (const line of fs.readFileSync(f, 'utf8').split('\n').slice(1)) {
        if (!line) continue;
        const c = line.split('\t');
        const va = parseInt(c[0], 16);
        entries.set(va, { name: c[1], src: c[2], bytes: +c[6], tags: c[8] || '' });
        starts.push(va);
    }
    starts.sort((a, b) => a - b);
    const p = { entries, starts };
    progs.set(mod, p);
    return p;
}
function containing(p, va) { // the function whose entry is the nearest below va and whose size covers it (an estimate)
    let lo = 0, hi = p.starts.length - 1, best = -1;
    while (lo <= hi) { const m = (lo + hi) >> 1; if (p.starts[m] <= va) { best = m; lo = m + 1; } else hi = m - 1; }
    if (best < 0) return null;
    const e = p.starts[best], f = p.entries.get(e);
    return va < e + Math.max(f.bytes, 1) ? e : null;
}

// --gaps: the functions the map created from a function list (tag MAP_GAP_<SOURCE>) against that list's own sizes (its
// "bounds" rows, note size=N): Ghidra's body (bytes, the export's count of addresses) equal, shorter or longer
if (args.includes('--gaps')) {
    const g = new Map(), rows = [];
    for (const t of tables)
        for (const line of fs.readFileSync(t, 'utf8').split('\n').slice(1)) {
            const [mod, addr, , source, kind, , note] = line.split('\t');
            if (kind !== 'bounds' || (onlyMod && mod !== onlyMod)) continue;
            const p = prog(mod);
            const f = p && p.entries.get(parseInt(addr, 16));
            if (!f || !f.tags.split(',').includes('MAP_GAP_' + source.toUpperCase())) continue;
            const size = +(/size=(\d+)/.exec(note) || [0, -1])[1];
            const s = g.get(mod) || { gaps: 0, equal: 0, shorter: 0, longer: 0 };
            g.set(mod, s);
            s.gaps++;
            const v = f.bytes === size ? 'equal' : f.bytes < size ? 'shorter' : 'longer';
            s[v]++;
            if (v !== 'equal') rows.push([mod, addr, f.name, size, f.bytes, v].join('\t'));
        }
    console.log('module\tgap functions\tsize equal\tGhidra shorter\tGhidra longer');
    const tot = { gaps: 0, equal: 0, shorter: 0, longer: 0 };
    for (const [m, s] of [...g].sort()) { console.log([m, s.gaps, s.equal, s.shorter, s.longer].join('\t')); for (const k in tot) tot[k] += s[k]; }
    console.log(['all', tot.gaps, tot.equal, tot.shorter, tot.longer].join('\t'));
    if (list) { console.log('\nmodule\taddress\tname\tlist size\tGhidra bytes\tGhidra is'); for (const r of rows) console.log(r); }
    process.exit(0);
}

const stats = new Map();
const disagree = [];
const verified = []; // rows at a function the project names from flexe.h / docs\game (USER_DEFINED)
const sampleN = args.includes('--sample') ? Number(args[args.indexOf('--sample') + 1]) : 0;
for (const t of tables) {
    for (const line of fs.readFileSync(t, 'utf8').split('\n').slice(1)) {
        if (!line) continue;
        const [mod, addr, name, source, , where, note] = line.split('\t');
        if (onlyMod && mod !== onlyMod) continue;
        if (note === 'ambiguous') continue;
        const p = prog(mod);
        const k = mod + '\t' + source;
        const s = stats.get(k) || { rows: 0, entry: 0, inside: 0, none: 0, named: 0, agree: 0, disagree: 0 };
        stats.set(k, s);
        s.rows++;
        if (!p) { s.none++; continue; }
        const va = parseInt(addr, 16);
        const f = p.entries.get(va);
        if (f) {
            s.entry++;
            if (name && f.src !== 'DEFAULT' &&!/^(Unwind@|Catch@|FUN_|thunk_FUN_)/.test(f.name) && !/^(_|FID_conflict)/.test(lastOf(f.name))) {
                s.named++;
                const same = fold(lastOf(f.name)) === fold(lastOf(name));
                if (same) s.agree++;
                else { s.disagree++; disagree.push([mod, addr, f.name, f.src, name, source, where].join('\t')); }
                if (f.src === 'USER_DEFINED') verified.push([mod, addr, f.name, name, source, where, same ? 'same' : 'differs'].join('\t'));
            }
        } else if (containing(p, va) !== null) s.inside++;
        else s.none++;
    }
}
console.log('module\tsource\trows\tat entry\tinside\tno function\tnamed there\tagree\tdisagree');
for (const [k, s] of [...stats].sort()) console.log([k, s.rows, s.entry, s.inside, s.none, s.named, s.agree, s.disagree].join('\t'));
if (list) { console.log('\nmodule\taddress\tproject name\tits source\ttable name\ttable source\twhere'); for (const d of disagree) console.log(d); }
if (sampleN) { // a fixed-seed sample of the rows where flexe.h / docs\game already name the function: both names side by side
    let seed = 20261205;
    const rnd = () => ((seed = (seed * 1103515245 + 12345) % 2147483648) / 2147483648);
    const pool = verified.slice();
    const pick = [];
    while (pick.length < sampleN && pool.length) pick.push(pool.splice(Math.floor(rnd() * pool.length), 1)[0]);
    console.log(`\nsample of ${pick.length} of ${verified.length} (seed 20261205): module\taddress\tflexe.h / docs\\game name\ttable name\tsource\twhere\tfolded`);
    for (const r of pick.sort()) console.log(r);
}
