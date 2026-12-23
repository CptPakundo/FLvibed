// clang's JSON AST (-Xclang -ast-dump=json, pretty-printed, 1-2 GB for one SDK) on stdin -> <dir>\methods.tsv and
// <dir>\records.tsv, streamed line by line (no JSON.parse of the whole). Only declarations in the SDKs' own files (not the
// compiler's or Windows' headers).
//   methods.tsv: qualified name, kind (method / ctor / dtor / function), MSVC-decorated name, C++ type, virtual, static,
//                pure, file:line
//   records.tsv: qualified name, struct / class / union, file, first line, last line (map_sdk.js drops a record that holds
//                a compiler error line)
// clang writes a location's "file" / "line" only when they change from the last location written, so the reader keeps
// the last ones seen (an "includedFrom" object's file is not a location).
// Usage: clang ... -Xclang -ast-dump=json all.cpp | node map_sdk_ast.js <out folder>   (map_sdk.ps1)
'use strict';
const fs = require('fs');
const path = require('path');
const readline = require('readline');

const out = process.argv[2];
if (!out) { console.error('usage: ... | node map_sdk_ast.js <out folder>'); process.exit(2); }
const SYSTEM = /Microsoft Visual Studio|Windows Kits|[\\/]Llvm[\\/]/i;

let curFile = '', curLine = 0;
const stack = []; // {key, node} ; node = {kind, props, parent}
const methods = [], records = [];
const KINDS = { CXXMethodDecl: 'method', CXXConstructorDecl: 'ctor', CXXDestructorDecl: 'dtor', FunctionDecl: 'function' };

function nodeOf(i) { for (let k = i; k >= 0; k--) if (stack[k].node) return k; return -1; }
function qual(node) {
    const parts = [];
    for (let n = node.parent; n; n = n.parent) {
        if ((n.kind === 'NamespaceDecl' || n.kind === 'CXXRecordDecl') && n.name) parts.unshift(n.name);
        else if (n.kind === 'ClassTemplateDecl' || n.kind === 'ClassTemplateSpecializationDecl' || n.kind === 'FunctionTemplateDecl') return null;
    }
    return parts;
}
function finish(node) {
    if (!node.kind || !node.file || SYSTEM.test(node.file) || node.isImplicit) return;
    const q = qual(node);
    if (!q) return;
    const where = `${node.file}:${node.line}`;
    if (node.kind === 'CXXRecordDecl' && node.completeDefinition && node.name)
        records.push([[...q, node.name].join('::'), node.tagUsed || '', node.file, node.line, node.endLine].join('\t'));
    else if (KINDS[node.kind] && node.name && node.mangledName)
        methods.push([[...q, node.name].join('::'), KINDS[node.kind], node.mangledName, node.type || '', node.virtual ? 1 : 0,
            node.storageClass === 'static' ? 1 : 0, node.pure ? 1 : 0, where].join('\t'));
}

const rl = readline.createInterface({ input: process.stdin, crlfDelay: Infinity });
let lines = 0;
rl.on('line', (raw) => {
    lines++;
    const t = raw.trim();
    if (!t) return;
    if (t[0] === '}' || t[0] === ']') {
        const e = stack.pop();
        if (!e) return;
        const ni = nodeOf(stack.length - 1);
        const owner = ni >= 0 ? stack[ni].node : null;
        if (e.node) finish(e.node);
        else if (owner && ni === stack.length - 1) { // a property object of a node closed
            if (e.key === 'loc') { owner.file = curFile; owner.line = curLine; }
            else if (e.key === 'range') owner.endLine = curLine;
        }
        return;
    }
    if (t === '{') { // an element of an array: a node when it has "kind"
        const ni = nodeOf(stack.length - 1);
        const parent = stack.length && stack[stack.length - 1].key === 'inner' && ni >= 0 ? stack[ni].node : null;
        stack.push({ key: null, node: stack.length === 0 || parent ? { parent } : null });
        return;
    }
    const m = /^"([^"]+)": (.*?),?$/.exec(t);
    if (!m) return;
    const key = m[1], val = m[2];
    if (val === '{' || val === '[') { stack.push({ key }); return; }
    if (val === '{}' || val === '[]') return;
    // locations: the last file / line written, outside "includedFrom"
    if ((key === 'file' || key === 'line') && stack.some((e) => e.key === 'loc' || e.key === 'range' || e.key === 'begin' || e.key === 'end')
        && !stack.some((e) => e.key === 'includedFrom')) {
        if (key === 'file') curFile = JSON.parse(val);
        else curLine = +val;
        return;
    }
    const top = stack[stack.length - 1];
    if (!top) return;
    if (top.node) {
        const v = val[0] === '"' ? JSON.parse(val) : val === 'true' ? true : val === 'false' ? false : val;
        if (['kind', 'name', 'mangledName', 'tagUsed', 'completeDefinition', 'virtual', 'storageClass', 'pure', 'isImplicit'].includes(key)) top.node[key] = v;
        return;
    }
    // "type": {"qualType": ...} directly under a node
    if (key === 'qualType' && top.key === 'type' && stack.length >= 2 && stack[stack.length - 2].node && !stack[stack.length - 2].node.type)
        stack[stack.length - 2].node.type = JSON.parse(val);
});
rl.on('close', () => {
    fs.mkdirSync(out, { recursive: true });
    fs.writeFileSync(path.join(out, 'methods.tsv'), 'name\tkind\tmangled\ttype\tvirtual\tstatic\tpure\twhere\n' + methods.join('\n') + '\n');
    fs.writeFileSync(path.join(out, 'records.tsv'), 'name\ttag\tfile\tline\tend\n' + records.join('\n') + '\n');
    console.error(`map_sdk_ast: ${lines} lines, ${records.length} records, ${methods.length} functions`);
});
