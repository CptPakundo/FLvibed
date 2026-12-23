// Freelancer-Decomp (research\repos\Freelancer-Decomp, public domain) -> the map's name table: every function the Decomp
// source DEFINES or DECLARES under a retail address it cites, as "module, address, name, source, kind, file:line, note".
// A citation binds only when it names the function itself, not one it mentions: the address is the first one on the first
// line of the comment block right above the definition / declaration, of the body's first comment, or of the line's own
// trailing comment, and at most three words follow the comment marker before it ("// FUN_00555b90 (cdecl) --",
// "// slot 45 FUN_00480d10 --", "// .text:06296600 -> ..."). Forms: FUN_ / LAB_ / thunk_FUN_ <8 hex>, .text:<8 hex>,
// 0x<8 hex>. The module is the binary whose executable section holds the address (the PE headers of bin_hde071\, the
// project's copies). Decomp's own class names become the retail RTTI name its header comment gives (".?AVNN_Dealer@@").
// An address bound to two different names is written once per name with note "ambiguous" (the applier skips it).
// Placeholder names (Field9dc, Unknown..., Sub..., Fun...) are dropped. Never guesses an address; prints the counts.
// Usage: node map_decomp.js <decomp root> <bin folder> [out.tsv]   (ghidra.ps1 -Map runs it)
'use strict';
const fs = require('fs');
const path = require('path');

const [root, binDir, out, dataOut] = process.argv.slice(2);
if (!root || !binDir) { console.error('usage: node map_decomp.js <decomp root> <bin folder> [out.tsv]'); process.exit(2); }

// --- the binaries' executable ranges (PE headers) ---
function peRanges(file) {
    const b = fs.readFileSync(file);
    const pe = b.readUInt32LE(0x3c);
    if (b.toString('latin1', pe, pe + 4) !== 'PE\0\0') throw new Error('not a PE: ' + file);
    const nsec = b.readUInt16LE(pe + 6), optSize = b.readUInt16LE(pe + 20), opt = pe + 24;
    const base = b.readUInt32LE(opt + 28);
    const out = [], data = [];
    for (let i = 0; i < nsec; i++) {
        const s = opt + optSize + i * 40;
        const va = b.readUInt32LE(s + 12), vsize = b.readUInt32LE(s + 8), ch = b.readUInt32LE(s + 36);
        if (ch & 0x20000000) out.push([base + va, base + va + Math.max(vsize, b.readUInt32LE(s + 16))]);
        else data.push([base + va, base + va + Math.max(vsize, b.readUInt32LE(s + 16))]);
    }
    return { base, exec: out, data };
}
const modules = fs.readdirSync(binDir).filter((f) => /\.(dll|exe)$/i.test(f)).map((f) => ({ name: f, ...peRanges(path.join(binDir, f)) }));
// every binary whose executable section holds va: the preferred bases overlap (Content.dll's image covers Shading,
// SoundManager, System, THORN, x86math and ximage; Server.dll's covers rp8; two plug-ins sit at the exe's 0x400000), so
// the source folder decides among them
const moduleOf = (va) => modules.filter((m) => m.exec.some(([a, z]) => va >= a && va < z)).map((m) => m.name);

// --- a light C++ reader: comments, strings, braces, definitions and declarations ---
const KEYWORDS = new Set(['if', 'for', 'while', 'switch', 'catch', 'return', 'sizeof', 'decltype', 'alignas', '__declspec',
    'static_assert', 'defined', 'alignof', 'new', 'delete', 'throw', 'case', 'do', 'else', 'typeid', '__pragma', 'assert']);
const ADDR = /(?:thunk_FUN_|FUN_|LAB_|\.text:|0x)([0-9a-fA-F]{8})\b/;
const PLACEHOLDER = /^(Field[0-9a-fA-F]+|Unk(nown)?[0-9a-fA-F_]*\w*|Sub_?[0-9a-fA-F]+|Fun_?[0-9a-fA-F]+|Func_?[0-9a-fA-F]+|Lab_?[0-9a-fA-F]+|Pad[0-9a-fA-F]+)$/i;

// the first address of a comment line, when at most three words come before it
function citation(text) {
    const t = text.replace(/^\s*(\/\/+|\/\*+|\*+)\s*/, '');
    const m = ADDR.exec(t);
    if (!m) return null;
    const before = t.slice(0, m.index).trim();
    if (before && before.split(/\s+/).length > 3) return null;
    if (/\b(calls?|see|like|as|via|same|unlike|inlined|from|of|than|into|after|before|through|by)\b/i.test(before)) return null;
    return parseInt(m[1], 16);
}

function scan(file, rel, rows, rtti) {
    const src = fs.readFileSync(file, 'latin1');
    const n = src.length;
    const comments = []; // {line, endLine, text}
    const lineHasCode = new Set();
    let line = 1, i = 0;
    let pending = '', pendingLine = 0;
    const stack = []; // {kind: ns|class|fn|other, name, bodyFirstComment, bodyHasCode, def}
    const lineStarts = [0];
    for (let k = 0; k < n; k++) if (src[k] === '\n') lineStarts.push(k + 1);
    const ctx = () => stack.filter((s) => s.kind === 'ns' || s.kind === 'class').map((s) => s.name).filter(Boolean);
    const inFn = () => stack.some((s) => s.kind === 'fn' || s.kind === 'other');

    function blockAbove(startLine) { // the comment-only lines right above startLine
        const lines = [];
        let l = startLine - 1;
        for (;;) {
            const c = comments.filter((x) => x.endLine === l && !lineHasCode.has(l));
            if (!c.length) break;
            lines.unshift(...c.map((x) => ({ line: x.line, text: x.text })));
            l = c[0].line - 1;
        }
        return lines;
    }
    function trailing(l) { return comments.find((x) => x.line === l && lineHasCode.has(l)); }
    function nameOf(text) { // the function name of a definition / declaration head, or null
        const t = text.replace(/\s+/g, ' ').trim();
        if (!t || /^(typedef|using|friend|template\s*<[^>]*>\s*(class|struct)|#)/.test(t) || /[=]\s*\[|^return\b/.test(t)) return null;
        // the first '(' preceded by a name
        const re = /((?:[A-Za-z_]\w*(?:<[^()<>]*>)?\s*::\s*)*~?\s*(?:operator\s*(?:\(\)|[^\s(]+)|[A-Za-z_]\w*))\s*\(/g;
        let m;
        while ((m = re.exec(t))) {
            const full = m[1].replace(/\s+/g, '');
            const last = full.split('::').pop().replace(/^~/, '');
            if (KEYWORDS.has(last) || /^(__cdecl|__stdcall|__thiscall|__fastcall|WINAPI|CALLBACK|APIENTRY)$/.test(last)) continue;
            const pre = t.slice(0, m.index);
            if (/[=(,]\s*$/.test(pre) || /\breturn\b/.test(pre)) return null; // a call or an initializer, not a head
            // balanced parameter list, then only qualifiers / an initializer list / a trailing return
            let d = 0, j = m.index + m[0].length - 1;
            for (; j < t.length; j++) { if (t[j] === '(') d++; else if (t[j] === ')' && --d === 0) break; }
            if (d !== 0) return null;
            const rest = t.slice(j + 1).trim();
            if (rest && !/^((const|volatile|noexcept(\([^)]*\))?|override|final|throw\([^)]*\)|=\s*0|=\s*default|=\s*delete|->[^:]+)\s*)*(:.*)?$/.test(rest)) return null;
            if (/=\s*(delete|default)/.test(rest)) return null;
            return full;
        }
        return null;
    }
    function bind(name, kind, startLine, endLine, bodyComment, noThis) {
        if (!name) return;
        const tries = [];
        const block = blockAbove(startLine);
        for (const b of block.slice(0, 2)) tries.push(b);
        const tr = trailing(endLine);
        if (tr) tries.push(tr);
        if (bodyComment) tries.push(bodyComment);
        for (const t of tries) {
            const va = citation(t.text);
            if (va === null) continue;
            const qual = [...ctx(), ...name.split('::')].map((p) => rtti.get(p) || p);
            // the definition "A::B::f" inside namespace A: drop a repeated prefix
            const parts = [];
            for (const p of qual) if (!(parts.length && parts[parts.length - 1] === p && p !== qual[qual.length - 1])) parts.push(p);
            const last = parts[parts.length - 1].replace(/^~/, '');
            if (PLACEHOLDER.test(last)) return;
            rows.push({ va, name: parts.join('::'), kind, where: `${rel}:${t.line}`, mod: moduleOf(va), noThis: !!noThis });
            return;
        }
    }

    let codeSinceLine = false;
    while (i < n) {
        const c = src[i];
        if (c === '\n') { line++; i++; continue; }
        if (c === '/' && src[i + 1] === '/') {
            let j = src.indexOf('\n', i); if (j < 0) j = n;
            comments.push({ line, endLine: line, text: src.slice(i, j) });
            const top = stack[stack.length - 1];
            if (top && top.kind === 'fn' && !top.bodyHasCode && !top.bodyFirstComment) top.bodyFirstComment = { line, text: src.slice(i, j) };
            i = j; continue;
        }
        if (c === '/' && src[i + 1] === '*') {
            let j = src.indexOf('*/', i + 2); if (j < 0) j = n - 2;
            const text = src.slice(i, j + 2);
            const nl = (text.match(/\n/g) || []).length;
            comments.push({ line, endLine: line + nl, text: text.split('\n')[0] });
            line += nl; i = j + 2; continue;
        }
        if (c === '#' && /^\s*$/.test(src.slice(lineStarts[line - 1], i))) { // a preprocessor line (with continuations)
            let j = i;
            for (;;) { const e = src.indexOf('\n', j); if (e < 0) { j = n; break; } if (src[e - 1] === '\\' || src[e - 2] === '\\' && src[e - 1] === '\r') { j = e + 1; line++; continue; } j = e; break; }
            i = j; continue;
        }
        if (c === '"' || c === '\'') {
            if (c === '"' && /R$/.test(src.slice(Math.max(0, i - 3), i)) && src.slice(i - 1, i) === 'R') { // raw string R"x(...)x"
                const open = src.indexOf('(', i); const delim = ')' + src.slice(i + 1, open) + '"';
                const e = src.indexOf(delim, open); const body = src.slice(i, e + delim.length);
                line += (body.match(/\n/g) || []).length; i = e + delim.length; pending += ' "" '; continue;
            }
            let j = i + 1;
            while (j < n && src[j] !== c) { if (src[j] === '\\') j++; if (src[j] === '\n') line++; j++; }
            i = j + 1; pending += ' "" '; lineHasCode.add(line); continue;
        }
        if (!/\s/.test(c)) {
            lineHasCode.add(line);
            const top = stack[stack.length - 1];
            if (top && top.kind === 'fn' && c !== '{') top.bodyHasCode = true;
        }
        if (c === '{') {
            const text = pending.trim();
            let kind = 'other', name = '';
            if (inFn()) kind = 'other';
            else if (/(^|\s)namespace(\s+[\w:]+)?\s*$/.test(text)) { kind = 'ns'; name = (/namespace\s+([\w:]+)/.exec(text) || [])[1] || ''; }
            else if (/extern\s*""\s*$/.test(text)) kind = 'ns';
            else if (/\b(class|struct|union)\s+(?:__declspec\([^)]*\)\s*)?([A-Za-z_]\w*)\s*(final\s*)?(:[^{]*)?$/.test(text) && !/\)\s*(const\s*)?$/.test(text)) {
                kind = 'class';
                name = /\b(?:class|struct|union)\s+(?:__declspec\([^)]*\)\s*)?([A-Za-z_]\w*)/.exec(text)[1];
                for (const b of blockAbove(pendingLine)) {
                    const r = /\.\?A[VU](\w+)@@/.exec(b.text);
                    if (r && r[1] !== name) { rtti.set(name, r[1]); break; }
                }
            } else {
                const fn = nameOf(text);
                if (fn) { kind = 'fn'; name = fn; }
            }
            stack.push({ kind, name, startLine: pendingLine || line, headEnd: line, noThis: /\b(static|__cdecl|__stdcall)\b/.test(text) });
            pending = ''; pendingLine = 0; i++; continue;
        }
        if (c === '}') {
            const s = stack.pop();
            if (s && s.kind === 'fn') bind(s.name, 'def', s.startLine, s.headEnd, s.bodyFirstComment, s.noThis);
            pending = ''; pendingLine = 0; i++; continue;
        }
        if (c === ';') {
            const top = stack[stack.length - 1];
            if (!inFn() && (!top || top.kind === 'class' || top.kind === 'ns')) {
                const fn = nameOf(pending.replace(/\b(virtual|static|inline|explicit)\b/g, ' '));
                if (fn) bind(fn, 'decl', pendingLine || line, line, null, /\b(static|__cdecl|__stdcall)\b/.test(pending) || !top || top.kind !== 'class');
            }
            pending = ''; pendingLine = 0; i++; continue;
        }
        if (/^(public|private|protected)\s*$/.test(pending.trim()) && c === ':' && src[i + 1] !== ':') { pending = ''; pendingLine = 0; i++; continue; }
        if (!pendingLine && !/\s/.test(c)) pendingLine = line;
        pending += c;
        i++;
    }
}

function walk(dir, acc) {
    for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
        const p = path.join(dir, e.name);
        if (e.isDirectory()) walk(p, acc);
        else if (/\.(cpp|h|hpp|inl|c)$/i.test(e.name)) acc.push(p);
    }
    return acc;
}
// each source folder's binary: a definition binds only inside its own binary (FLServer.exe shares the exe's base
// 0x400000, so its citations would land in Freelancer.exe). null = a folder shared by several binaries (any of them);
// a folder not listed (FLServer, RP9, rpclocal, movie, imeui, luaprofile, SoundStreamer, ReadFile, ...) has no binary in
// the project and is left out.
const FOLDER = { freelancer: 'Freelancer.exe', Common: 'Common.dll', IVP: 'Common.dll', qhull: null, include: null, zlib: null,
    Content: 'Content.dll', Server: 'Server.dll', DALib: 'DALib.dll', Deformable2: 'Deformable2.dll', EngBase: 'EngBase.dll',
    RP8: 'rp8.dll', RendComp: 'rendcomp.dll', RemoteClient: 'RemoteClient.dll', RemoteServer: 'RemoteServer.dll',
    Shading: 'Shading.dll', SoundManager: 'SoundManager.dll', Thorn: 'THORN.dll', alchemy: 'Alchemy.dll', dacom: 'DACOM.dll',
    flmaterials: 'FLMaterials.dll', system: 'System.dll', x86math: 'x86math.dll', ximage: 'ximage.dll' };
const files = walk(path.join(root, 'src'), []).sort()
    .filter((f) => Object.prototype.hasOwnProperty.call(FOLDER, path.relative(path.join(root, 'src'), f).split(path.sep)[0]));
const rtti = new Map();
// headers first, so the RTTI names are known before the sources use the classes
const ordered = [...files.filter((f) => /\.h(pp)?$/i.test(f)), ...files.filter((f) => !/\.h(pp)?$/i.test(f))];
const rows = [];
for (const f of ordered) scan(f, path.relative(root, f).replace(/\\/g, '/'), rows, rtti);
// a definition outside its folder's binary: dropped (counted)
let foreign = 0;
for (const r of rows) {
    const want = FOLDER[r.where.split('/')[1]];
    // a shared folder binds only where exactly one retail binary of the project holds the address (never a plug-in)
    const cands = r.mod.filter((m) => Object.values(FOLDER).includes(m));
    const pick = want ? (cands.includes(want) ? want : undefined) : (cands.length === 1 ? cands[0] : undefined);
    if (r.mod.length && !pick) foreign++;
    r.mod = pick;
}
// RTTI names: a class whose name equals a retail RTTI name the sources cite anywhere, but for case and underscores
// (NnDealer = .?AVNN_Dealer@@), takes the retail name; two retail names that fold the same are left alone
const folded = new Map();
for (const f of ordered) for (const m of fs.readFileSync(f, 'latin1').matchAll(/\.\?A[VU](\w+)@@/g)) {
    const k = m[1].replace(/_/g, '').toLowerCase();
    const s = folded.get(k) || new Set(); s.add(m[1]); folded.set(k, s);
}
const classes = new Set(rows.flatMap((r) => r.name.split('::').slice(0, -1)));
for (const c of classes) {
    if (rtti.has(c)) continue;
    const s = folded.get(c.replace(/_/g, '').toLowerCase());
    if (s && s.size === 1 && [...s][0] !== c) rtti.set(c, [...s][0]);
}
for (const r of rows) r.name = r.name.split('::').map((p) => rtti.get(p) || p).join('::');

// one row per (address, name); an address with two names: both kept, note "ambiguous"
const byVa = new Map();
for (const r of rows) {
    if (!r.mod) continue;
    const m = byVa.get(r.va) || new Map();
    if (!m.has(r.name)) m.set(r.name, r);
    else if (m.get(r.name).kind === 'decl' && r.kind === 'def') m.set(r.name, r); // the definition's line wins
    byVa.set(r.va, m);
}
// a name declared static (or __cdecl / __stdcall, or outside a class) has no `this`: note "static" (the applier then
// leaves its calling convention alone)
const staticNames = new Set(rows.filter((r) => r.noThis && r.kind === 'decl').map((r) => r.name));
const outRows = [];
let amb = 0;
for (const [va, m] of [...byVa].sort((a, b) => a[0] - b[0])) {
    const many = m.size > 1;
    if (many) amb++;
    for (const r of m.values())
        outRows.push([r.mod, '0x' + va.toString(16).toUpperCase(), r.name, 'decomp', r.kind, r.where,
            many ? 'ambiguous' : (staticNames.has(r.name) || r.noThis) ? 'static' : ''].join('\t'));
}
const head = 'module\taddress\tname\tsource\tkind\twhere\tnote\n';
const text = head + outRows.join('\n') + '\n';
if (out) fs.writeFileSync(out, text); else process.stdout.write(text);
const perMod = {};
for (const [va, m] of byVa) { const mod = [...m.values()][0].mod; perMod[mod] = (perMod[mod] || 0) + 1; }
console.error(`map_decomp: ${files.length} files, ${rows.length} bindings, ${rows.filter((r) => !r.mod).length} outside every binary (${foreign} of them in another binary than their folder's), ` +
    `${byVa.size} addresses (${amb} with two names), ${rtti.size} RTTI class names; per module ${JSON.stringify(perMod)}`);

// --- data labels (the 4th argument): a variable Decomp declares at namespace scope, or a static member of a class, under
// the retail data address its comment cites (DAT_ / PTR_ <8 hex>: the line's trailing comment or the comment line right
// above, at most three words before it). A variable inside a function body is left out: its address is usually a constant
// many functions share (FLT_MAX, pi). Rows "module, address, name, decomp, data, file:line, type" (type: the declared type
// with its array bounds); an address with two names is written once per name with note "ambiguous" in the type's place.
if (dataOut) {
    const DATA = /(?:DAT_|PTR_)([0-9a-fA-F]{8})\b/;
    const cite = (text) => {
        const t = text.replace(/^\s*(\/\/+|\/\*+|\*+)\s*/, '');
        const m = DATA.exec(t);
        if (!m) return null;
        const before = t.slice(0, m.index).trim();
        if (before && before.split(/\s+/).length > 3) return null;
        return parseInt(m[1], 16);
    };
    const dataOf = (va) => modules.filter((m) => m.data.some(([a, z]) => va >= a && va < z)).map((m) => m.name);
    const drows = [];
    let inBody = 0;
    for (const f of ordered) {
        const rel = path.relative(root, f).replace(/\\/g, '/');
        const lines = fs.readFileSync(f, 'latin1').split('\n');
        const stack = []; // 'scope' | 'body' | 'class'
        const classNames = [];
        let stmt = '', inBlock = false, bodySemis = 0;
        for (let li = 0; li < lines.length; li++) {
            const raw = lines[li];
            // the code part of the line (strings blanked, comments cut) and its trailing // comment
            let code = '', comment = '';
            for (let i = 0; i < raw.length; i++) {
                if (inBlock) { if (raw.startsWith('*/', i)) { inBlock = false; i++; } continue; }
                if (raw.startsWith('//', i)) { comment = raw.slice(i); break; }
                if (raw.startsWith('/*', i)) { inBlock = true; i++; continue; }
                const c = raw[i];
                if (c === '"' || c === '\'') { let j = i + 1; while (j < raw.length && raw[j] !== c) { if (raw[j] === '\\') j++; j++; } code += ' "" '; i = j; continue; }
                code += c;
            }
            if (/^\s*#/.test(code)) { stmt = ''; continue; }
            for (let i = 0; i < code.length; i++) {
                const c = code[i];
                if (c === '{') {
                    const head = stmt.trim();
                    let kind = 'body';
                    if (stack.includes('body')) kind = 'body';
                    else if (/(^|\s)namespace(\s+[\w:]+)?\s*$/.test(head) || /extern\s*""\s*$/.test(head)) kind = 'scope';
                    else if (/\b(class|struct|union)\s+(?:__declspec\([^)]*\)\s*)?([A-Za-z_]\w*)[^=(]*$/.test(head)) {
                        kind = 'class';
                        classNames.push(/\b(?:class|struct|union)\s+(?:__declspec\([^)]*\)\s*)?([A-Za-z_]\w*)/.exec(head)[1]);
                    } else if (/\benum\b[^=(]*$/.test(head)) kind = 'body';
                    stack.push(kind);
                    if (kind !== 'body') stmt = '';
                    else stmt += c;
                    continue;
                }
                if (c === '}') {
                    const k = stack.pop();
                    if (k === 'class') classNames.pop();
                    if (k !== 'body') stmt = '';
                    else if (!stack.includes('body')) {
                        // the end of a function body (it held statements, or its head ends in a parameter list): nothing
                        // of it belongs to the next declaration; an initializer's braces stay in the statement
                        if (bodySemis || /\)\s*(const|noexcept|override|final|\s)*\{[^{]*$/.test(stmt)) stmt = '';
                        else stmt += c;
                        bodySemis = 0;
                    } else stmt += c;
                    continue;
                }
                if (c === ';') {
                    const s = stmt.replace(/\s+/g, ' ').trim();
                    stmt = '';
                    if (stack.includes('body')) {
                        bodySemis++;
                        if (DATA.test(comment) && /^[^()]*=|^[\w:<>,* ]+ [\w]+;?$/.test(s)) inBody++;
                        continue;
                    }
                    const top = stack[stack.length - 1] || 'scope';
                    let va = comment ? cite(comment) : null;
                    if (va === null && li > 0 && /^\s*\/\//.test(lines[li - 1])) va = cite(lines[li - 1]);
                    if (va === null) continue;
                    // the declaration: no initializer, no attributes; never a function, a typedef, a using
                    const d = s.replace(/\s*(=|\{).*$/, '').replace(/__declspec\([^)]*\)|\b[A-Z_]+_API\b/g, ' ').replace(/\s+/g, ' ').trim();
                    if (/^(typedef|using|return|friend|template)\b/.test(d) || /\(/.test(d.replace(/\(\s*\*\s*\w+\s*\)/, ''))) continue;
                    if (top === 'class' && !/\bstatic\b/.test(d)) continue;
                    const m = /^(.*?[\s*&])([A-Za-z_]\w*(?:::[A-Za-z_]\w*)*)\s*((?:\[[^\]]*\])*)$/.exec(d);
                    if (!m) continue;
                    const type = m[1].replace(/\b(static|extern|inline|constexpr|thread_local|mutable)\b/g, ' ').replace(/\s+/g, ' ').trim() + m[3];
                    const name = [...(top === 'class' ? classNames : []), m[2]].join('::');
                    const last = m[2];
                    if (PLACEHOLDER.test(last) || /^(DAT|PTR)_/i.test(last)) continue;
                    // the binary: the folder's, or the one retail binary that holds the address in a data section
                    const want = FOLDER[rel.split('/')[1]];
                    const cands = dataOf(va).filter((x) => Object.values(FOLDER).includes(x));
                    const mod = want ? (cands.includes(want) ? want : undefined) : cands.length === 1 ? cands[0] : undefined;
                    if (!mod) continue;
                    drows.push({ mod, va, name, where: `${rel}:${li + 1}`, type });
                    continue;
                }
                stmt += c;
            }
            stmt += ' ';
        }
    }
    const dByVa = new Map();
    for (const r of drows) { const m = dByVa.get(r.va) || new Map(); if (!m.has(r.name)) m.set(r.name, r); dByVa.set(r.va, m); }
    const dOut = [];
    let dAmb = 0;
    for (const [va, m] of [...dByVa].sort((a, b) => a[0] - b[0])) {
        if (m.size > 1) dAmb++;
        for (const r of m.values()) dOut.push([r.mod, '0x' + va.toString(16).toUpperCase(), r.name, 'decomp', 'data', r.where, m.size > 1 ? 'ambiguous' : r.type].join('\t'));
    }
    fs.writeFileSync(dataOut, head + dOut.join('\n') + '\n');
    const dMod = {};
    for (const m of dByVa.values()) { const r = [...m.values()][0]; dMod[r.mod] = (dMod[r.mod] || 0) + 1; }
    console.error(`map_decomp data: ${drows.length} declarations, ${dByVa.size} addresses (${dAmb} with two names), ${inBody} inside function bodies left out; per module ${JSON.stringify(dMod)}`);
}
