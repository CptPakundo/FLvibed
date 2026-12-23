/* The live HUD editor's window (WP2 step 5, the bench plan's package 2): the flight HUD's places edited on the Design place's
   picture. Every edit is a line of the draft (tools\bench\drafts\<name>\layout.tsv) written by the server's one writer
   (/api/placeset, the same as `flbench do placeset`); the approved file (modules\hud\data\looks\layout.tsv) is never written
   here. The file is the only truth: the window reads the layout back (/api/places) after every write, and a write made over
   a newer save is refused (its stamp), undo included.
   - pick: a click on the picture outlines the element there (again: the one under it), its name and whether the draft moves it;
     the elements' list beside picks too;
   - drag: the outline follows the hand at once, the picture on release (the margins its home reads - the reader's rule, the
     places' "reads" - x, y; a corner panel dragged nearer its corner or further: the corners' one distance, the layout's
     `set edge_gap`, all four corners' outlines moving with it and the distance named; the arrow keys the same); its left or
     right side: its width, moved by what the side moved over the px its w gives it (the frame's report, "w <px>": h2_kinds.h
     Size::wFrom); an element that measures its own width (the pad, the picker) reads no w there: its sides move nothing, said; near one of the reader's homes (a
     corner, the top centre, on or left of an element placed before it) it snaps, the snap named while dragging (Alt: none),
     and the drop writes that home with its margins (the ones it reads not: gone);
   - numbers: home, the element it stands on, x, y, width, rows and their give-way steps, stay, leaves, with unit, range and the
     approved value; the arrow keys 1 px, Shift 10 px; the look's keep and its edges' gap;
   - order: the list of placing (an earlier one wins), a row's grip dragged to its place, or up and down a step;
   - undo / redo (Ctrl Z / Ctrl Y), Discard draft;
   - the same HUD small at 800 x 600, 1280 x 800, 21:9 and 4K beside it, what gave way or hid there named.
   Works through window.BENCH and window.BENCH_DESIGN (bench_design.js: its picture and its report). */
(function () {
    'use strict';
    const B = window.BENCH;
    if (!B) return;
    const $ = (id) => document.getElementById(id);
    const esc = B.esc;
    const SIZES = ['800x600', '1280x800', '2560x1080', '3840x2160'];
    const P = { data: null, sel: '', boxes: [], undo: [], redo: [], busy: false, drag: null, report: '', said: '', thumbs: {}, thumbGen: 0, kept: {}, drafted: {} };

    // ---------------------------------------------------------------- the server's one writer and its read-back
    function draft() { return $('dDraft').value; }
    async function call(path, body) {
        const res = await fetch(path, body === undefined ? { cache: 'no-store' } : { method: 'POST', body, cache: 'no-store' });
        const j = await res.json().catch(() => ({ ok: false, error: `the server answered ${res.status}` }));
        if (!j.ok) throw new Error(j.error || 'refused');
        return j;
    }
    // the places as the window needs them, or refused loudly: every home with its rule (reads), every element's home one of
    // them, the edges' gap and its field's range
    function checked(d) {
        for (const h of d.homes || []) if (!d.reads || !d.reads[h]) throw new Error(`the places name no rule for the home ${h}`);
        for (const e of d.elements || []) {
            if (!(d.homes || []).includes(e.home)) throw new Error(`${e.id}: its home ${e.home} is none of the places' homes`);
            if (!Array.isArray(e.may) || !Array.isArray(e.held)) throw new Error(`${e.id}: the places give no elements it may stand on, or that stand on it (may, held)`);
        }
        if (typeof d.edgeGap !== 'number' || !d.fields || !d.fields.edge_gap) throw new Error('the places give no edges\' gap (edgeGap, fields.edge_gap)');
        return d;
    }
    async function load() {
        if (!draft()) { P.data = null; panel(); return; }
        try { P.data = checked(await read('layout')); P.said = ''; }
        catch (e) { P.data = null; P.said = `Not read: ${e.message}`; }
        panel();
    }
    // a look file of the draft as the server reads it: the layout's places, another part's numbers (bench_looks.js); its text and
    // stamp kept - what the next edit of it is written over
    async function read(part, numbers) { // (`numbers`: the layout's as a list too)
        delete P.kept[part];
        return kept(part, await call(`/api/places?draft=${encodeURIComponent(draft())}${part === 'layout' && !numbers ? '' : `&part=${part}`}`));
    }
    function kept(part, j) { P.kept[part] = { text: j.text, stamp: j.stamp }; P.drafted = j.drafted || {}; return j; }
    // edits of the draft, one step of the undo: [{part, lines}], a look file's lines each (a row as the file holds it without its
    // look's name, back / gone, or text: placeset.cpp); written by the one writer, read back, kept for undo; the picture follows
    async function change(edits, undoable = true) {
        if (P.busy || !draft()) return false;
        P.busy = true;
        const step = [];
        let ok = true;
        try {
            for (const { part, lines } of edits) {
                if (!P.kept[part]) await read(part).catch(() => 0); // (a file refused as it stands is still written: no stamp to hold to)
                const was = P.kept[part] || { text: null };
                const j = kept(part, await call('/api/placeset', `draft ${draft()}\n${part === 'layout' ? '' : `part ${part}\n`}${was.stamp ? `expect ${was.stamp}\n` : ''}${lines}`));
                if (part === 'layout') P.data = checked(j);
                if (j.text !== was.text) step.push({ part, before: was.text || '', after: j.text });
                P.said = (j.changed || []).length ? `The draft${part === 'layout' ? '' : `'s ${part}`}: ${j.changed.join('; ')}` : Object.keys(P.drafted).length ? `The draft's ${part} holds nothing: as approved.` : 'The draft holds nothing: as approved.';
                window.dispatchEvent(new CustomEvent('bench:drafted', { detail: { part, answer: j } }));
            }
            if (undoable && step.length) { P.undo.push(step); P.redo = []; }
        } catch (e) {
            // (refused: the draft may have changed elsewhere - its steps no longer undo what is there, so none is kept)
            ok = false;
            P.undo = []; P.redo = [];
            const said = `Not written: ${e.message}`;
            await load();
            P.said = P.data ? said : `${said}; ${P.said}`; // (the refusal stays said; load's own word too when it read nothing)
            for (const { part } of edits) window.dispatchEvent(new CustomEvent('bench:drafted', { detail: { part } }));
        }
        if (step.length && window.BENCH_DESIGN) window.BENCH_DESIGN.redraw();
        P.busy = false;
        panel();
        return ok;
    }
    const write = (lines) => P.data ? change([{ part: 'layout', lines }]) : false;
    async function undo(back) {
        if (P.busy) return;
        const from = back ? P.undo : P.redo, to = back ? P.redo : P.undo;
        const step = from.pop();
        if (!step) return;
        const want = step.map((s) => ({ part: s.part, text: back ? s.before : s.after }));
        if (await change(want.map((w) => ({ part: w.part, lines: `text\n${w.text}` })), false) && want.every((w) => P.kept[w.part].text === w.text)) to.push(step);
        panel();
    }
    const discard = () => change((Object.keys(P.drafted).length ? Object.keys(P.drafted) : ['layout']).map((part) => ({ part, lines: 'text\n' })));

    // ---------------------------------------------------------------- the picture's boxes (the frame's own report)
    function boxes(report) {
        const out = [];
        for (const l of String(report).split('\n')) {
            const m = /^([a-z0-9]+)\s+shown\s+box (-?\d+),(-?\d+)-(-?\d+),(-?\d+)/.exec(l);
            if (m) out.push({ id: m[1], x0: +m[2], y0: +m[3], x1: +m[4], y1: +m[5], wpx: +((/ w ([\d.]+) px/.exec(l) || [])[1] || 0), gave: (/\(gave way: ([^)]*)\)/.exec(l) || [])[1] || '' });
        }
        return out;
    }
    function hidden(report) { // (elements a layout places that did not stand: hidden, gave way)
        const out = [];
        for (const l of String(report).split('\n')) {
            const m = /^([a-z0-9]+)\s+(shown|not shown)\s/.exec(l);
            if (m && P.data && P.data.elements.some((e) => e.id === m[1]) && (/gave way|in the clear centre|no room/.test(l))) out.push(m[1] + (m[2] === 'shown' ? ' gave way' : ' hid'));
        }
        return out;
    }
    function scale() {
        const img = $('dImg'), r = img.getBoundingClientRect(), a = $('dArea').getBoundingClientRect();
        if (!img.naturalWidth || !r.width) return null;
        // (object-fit: contain - the drawn picture's own rectangle inside the element)
        const k = Math.min(r.width / img.naturalWidth, r.height / img.naturalHeight), w = img.naturalWidth * k, h = img.naturalHeight * k;
        return { k, left: r.left - a.left + $('dArea').scrollLeft + (r.width - w) / 2, top: r.top - a.top + $('dArea').scrollTop + (r.height - h) / 2, W: img.naturalWidth, H: img.naturalHeight };
    }
    function outlines() {
        const ov = $('pOver');
        ov.textContent = '';
        const s = scale();
        if (!s || !P.data) return;
        for (const b of P.boxes) {
            const d = document.createElement('div');
            let drag = P.drag && P.drag.id === b.id ? P.drag : null;
            if (P.drag && P.drag.gap !== undefined) {
                // (the corners' one distance dragged: every panel of a corner - and what stands on or beside one - moves by it,
                // the dragged one too, nothing else)
                const at = cornerOf(b.id), c = at ? corner(at) : null;
                drag = c ? { dx0: c[0] * P.drag.gap, dx1: c[0] * P.drag.gap, dy: c[1] * P.drag.gap, say: P.drag.say } : null;
                if (drag && b.id !== P.drag.id) drag.say = '';
            }
            const x0 = b.x0 + (drag ? drag.dx0 : 0), x1 = b.x1 + (drag ? drag.dx1 : 0), y0 = b.y0 + (drag ? drag.dy : 0), y1 = b.y1 + (drag ? drag.dy : 0);
            d.className = 'pbox' + (b.id === P.sel ? ' sel' : '') + (moved(b.id) ? ' drafted' : '');
            Object.assign(d.style, { left: `${s.left + x0 * s.k}px`, top: `${s.top + y0 * s.k}px`, width: `${(x1 - x0) * s.k}px`, height: `${(y1 - y0) * s.k}px` });
            d.dataset.id = b.id;
            if (b.id === P.sel) {
                const side = b.wpx > 0 ? '' : ' off" title="it measures its own width: its sides move nothing';
                d.innerHTML = `<span class="ptag">${esc(b.id)}${drag && drag.say ? ' · ' + esc(drag.say) : ''}</span><span class="pside l${side}" data-side="l"></span><span class="pside r${side}" data-side="r"></span>`;
            }
            ov.append(d);
        }
    }

    // ---------------------------------------------------------------- an element's fields
    function el(id) { return P.data ? P.data.elements.find((e) => e.id === id) : null; }
    function moved(id) { const e = el(id); return !!e && ['home', 'parent', 'x', 'y', 'w', 'rows', 'stay', 'leaves'].some((k) => JSON.stringify(e[k]) !== JSON.stringify(e.a[k])) || (P.data && P.data.order.indexOf(id) !== P.data.approvedOrder.indexOf(id)); }
    // (what a home reads and where it stands: the reader's rule as the places hand it, h2_elements.h ReadsOf - x, y; parent 1
    // may, 2 must; across, down: the screen's edge, both a corner at the edges' gap; by 1 over its parent, 2 beside it on the
    // left. A home the places name no rule for: refused, never guessed - load() reads no such places)
    const reads = (home) => {
        const r = P.data && P.data.reads[home];
        if (!r) throw new Error(`the places name no rule for the home ${home}`);
        return { x: !!r.x, y: !!r.y, parent: r.parent > 0, must: r.parent === 2, across: r.across, down: r.down, by: r.by, carries: !!r.carries };
    };
    // a home the hand gives a place to: a corner, or one that reads a margin (not the whole screen, a given place, the foot's
    // middle - their places are their own)
    const movable = (home) => { const r = reads(home); return !!(r.across && r.down) || r.x || r.y; };
    const num = (v) => String(Math.round(v * 1000) / 1000);
    // a corner home (the reader's: both edges, reads across and down): which way a larger edges' gap moves a panel there
    // (across, down: away from its two edges); null: no corner
    const corner = (home) => { const r = reads(home); return r.across && r.down ? [-r.across, -r.down] : null; };
    // the corner an element stands in: its own home's, or that of the element it stands on or beside (and so on); '' none
    function cornerOf(id) {
        for (let e = el(id), n = 0; e && n < 40; e = el(e.parent), ++n) {
            if (corner(e.home)) return e.home;
            if (!reads(e.home).by || !e.parent) return '';
        }
        return '';
    }
    // a corner panel dragged nearer its corner or further: the corners' one distance (the layout's `set edge_gap`, px at 1080;
    // the bench plan section 9 item 1, all four move) by the drag's larger part along the corner's two edges, in whole px at
    // 1080; null: no corner
    function gapDrag(e, g, H) {
        const c = corner(e.home);
        if (!c) return null;
        const f = P.data.fields.edge_gap, k = 1080 / H, along = [c[0] * g.dx0, c[1] * g.dy];
        const d = Math.abs(along[0]) >= Math.abs(along[1]) ? along[0] : along[1];
        const to = Math.min(f.hi, Math.max(f.lo, Math.round(P.data.edgeGap + d * k)));
        return { to, shift: (to - P.data.edgeGap) / k };
    }
    function pick(id) { P.sel = id; panel(); }
    function panel() {
        const box = $('pPanel');
        if (!box) return;
        $('pUndo').disabled = !P.undo.length || P.busy; $('pRedo').disabled = !P.redo.length || P.busy;
        $('pDiscard').disabled = !draft() || (P.data && !Object.keys(P.drafted).length) || P.busy;
        $('pSaid').textContent = P.said;
        if (!draft()) {
            box.innerHTML = '<p class="t2">Pick a draft in the sentence above (in the looks), or start one: edits go to its file, never to the approved look.</p>';
            outlines(); return;
        }
        if (!P.data) { box.textContent = 'Reading the layout...'; outlines(); return; }
        const d = P.data, f = d.fields;
        const e = el(P.sel);
        let h = `<div class="num"><span class="name">Keep<small>the room between an element and the one it stands on · px at 1080 · ${f.keep.lo} .. ${f.keep.hi} · approved ${num(d.approvedKeep)}</small></span>` +
            `<span class="ctl"><input type="number" step="any" data-set="keep" value="${num(d.keep)}" aria-label="keep"></span></div>` +
            `<div class="num${d.edgeGap !== d.approvedEdgeGap ? ' changed' : ''}"><span class="name">Edges' gap<small>the four corners' one distance from the screen's edges (drag a corner panel nearer or further) · px at 1080 · ${f.edge_gap.lo} .. ${f.edge_gap.hi} · approved ${num(d.approvedEdgeGap)}</small></span>` +
            `<span class="ctl"><input type="number" step="any" data-set="edge_gap" value="${num(d.edgeGap)}" aria-label="the edges' gap"></span></div>`;
        if (e) {
            const r = reads(e.home), a = e.a;
            const row = (key, label, ctl, approved) => `<div class="num${JSON.stringify(e[key]) !== JSON.stringify(a[key]) ? ' changed' : ''}"><span class="name">${label}<small>approved ${esc(approved)}</small></span><span class="ctl">${ctl}</span><button type="button" class="reset" data-back="${key}" title="back to the approved value">Reset</button></div>`;
            h += `<h4>${esc(e.id)} <span class="t3">${moved(e.id) ? 'in the draft' : 'as approved'}</span></h4>`;
            h += row('home', 'Home', `<select data-f="home">${d.homes.map((w) => `<option${w === e.home ? ' selected' : ''}>${w}</option>`).join('')}</select>`, a.home);
            if (r.parent) h += row('parent', 'On / beside', `<select data-f="parent"><option value="">none</option>${d.order.filter((o) => e.may.includes(o) || o === e.parent).map((o) => `<option${o === e.parent ? ' selected' : ''}>${o}</option>`).join('')}</select>`, a.parent || 'none');
            for (const k of ['x', 'y']) if (r[k]) h += row(k, `${k}<small>px at 1080 · ${f[k].lo} .. ${f[k].hi}</small>`, `<input type="number" step="any" data-f="${k}" value="${num(e[k])}">`, num(a[k]));
            h += row('w', `Width<small>u · ${f.w.lo} .. ${f.w.hi}</small>`, `<input type="number" step="any" data-f="w" value="${num(e.w)}">`, num(a.w));
            h += row('rows', `Rows<small>then each give-way step · ${f.rows.lo} .. ${f.rows.hi}, never more</small>`, [0, 1, 2, 3].map((i) => `<input type="number" step="1" data-f="rows" data-i="${i}" value="${e.rows[i] || ''}" style="width:36px">`).join(''), a.rows.filter((x) => x).join(' ') || 'none');
            for (const k of ['stay', 'leaves']) h += row(k, k === 'stay' ? 'Stays on its home' : 'Leaves the clear centre', `<input type="checkbox" data-f="${k}"${e[k] ? ' checked' : ''}>`, a[k] ? 'yes' : 'no');
        } else h += '<p class="t2">Click an element on the picture, or in the list below.</p>';
        h += `<h4>Order of placing <span class="t3">an earlier one wins; a later one gives way</span></h4><ol class="porder">${d.order.map((o, i) =>
            `<li data-i="${i}" class="${o === P.sel ? 'sel' : ''}${d.approvedOrder[i] !== o ? ' changed' : ''}"><span class="pgrip" data-grip="${i}" title="drag up or down: its place in the order">&#8942;&#8942;</span><button type="button" class="link" data-pick="${o}">${o}</button>` +
            `<button type="button" class="btn small quiet" data-up="${i}" title="earlier"${i ? '' : ' disabled'}>&uarr;</button><button type="button" class="btn small quiet" data-down="${i}" title="later"${i < d.order.length - 1 ? '' : ' disabled'}>&darr;</button></li>`).join('')}</ol>`;
        box.innerHTML = h;
        for (const c of box.querySelectorAll('[data-f]')) c.addEventListener('change', () => field(c));
        for (const c of box.querySelectorAll('[data-set]')) c.addEventListener('change', () => write(`set ${c.dataset.set} ${c.value}`));
        // (Reset: the field's approved line again; the home's with the margins it reads - a home change took them out)
        for (const c of box.querySelectorAll('[data-back]')) c.addEventListener('click', () => write(c.dataset.back === 'parent' || c.dataset.back === 'home' ? ['home', 'x', 'y'].map((f) => `back el ${e.id} ${f}`).join('\n') : `back el ${e.id} ${c.dataset.back}`));
        for (const c of box.querySelectorAll('[data-pick]')) c.addEventListener('click', () => pick(c.dataset.pick));
        for (const c of box.querySelectorAll('[data-up],[data-down]')) c.addEventListener('click', () => {
            const o = d.order.slice(), i = +(c.dataset.up ?? c.dataset.down), j = c.dataset.up !== undefined ? i - 1 : i + 1;
            [o[i], o[j]] = [o[j], o[i]];
            write(`order ${o.join(' ')}`);
        });
        outlines();
        thumbsSay();
    }
    function field(c) {
        const e = el(P.sel);
        if (!e) return;
        const k = c.dataset.f;
        if (k === 'home' || k === 'parent') {
            const home = k === 'home' ? c.value : e.home, r = reads(home);
            const parent = k === 'parent' ? c.value : r.parent ? (e.parent || '') : '';
            // (a margin the new home reads not leaves with the old one: `gone`, the approved file's line out - none there: the
            // draft's own line goes)
            return write([`el ${e.id} home ${home}${parent ? ' ' + parent : ''}`, ...['x', 'y'].filter((f) => !r[f]).map((f) => `gone el ${e.id} ${f}`)].join('\n'));
        }
        if (k === 'rows') {
            const v = [...$('pPanel').querySelectorAll('[data-f=rows]')].map((x) => x.value.trim()).filter((x) => x);
            return write(v.length ? `el ${e.id} rows ${v.join(' ')}` : `back el ${e.id} rows`);
        }
        if (k === 'stay' || k === 'leaves') return write(`el ${e.id} ${k} ${c.checked ? 1 : 0}`);
        return write(`el ${e.id} ${k} ${c.value}`);
    }

    // ---------------------------------------------------------------- the hand: pick, drag, sides, arrow keys
    function at(ev) {
        const s = scale();
        if (!s) return null;
        const a = $('dArea').getBoundingClientRect();
        return { s, x: (ev.clientX - a.left + $('dArea').scrollLeft - s.left) / s.k, y: (ev.clientY - a.top + $('dArea').scrollTop - s.top) / s.k };
    }
    // a drag's change as the fields its home reads (px at 1080: the picture's px x 1080 / H; a side: the width in u, the side's
    // px over the px its w gives it - the frame's own count, b.wpx; none: it measures its own width, nothing)
    function dragged(e, b, g, H) {
        const k = 1080 / H, out = [];
        if (g.side) {
            const d = g.side === 'r' ? g.dx1 : -g.dx0;
            if (e.w > 0 && b.wpx > 0 && b.wpx + d > 0) out.push(['w', num(e.w * (b.wpx + d) / b.wpx)]);
            return out;
        }
        const r = reads(e.home), dx = g.dx0 * k, dy = g.dy * k;
        if (r.x && dx) out.push(['x', num(e.x + (e.home === 'left_of' ? -dx : dx))]);
        if (r.y && dy) out.push(['y', num(e.y + (e.home === 'top_centre' ? dy : -dy))]);
        return out;
    }
    // the home a dragged outline snaps to, within kSnap px at 1080 - each of the places' homes the hand gives a place to, by
    // where the reader says it stands (reads: a corner at the edges' one gap, the middle of an edge, over or beside an element
    // it may stand on - the places' `may`, the reader's parent rule); null: none near, or its own home (then its margins move,
    // as without a snap)
    const kSnap = 30;
    function snapOf(e, b, g, W, H) {
        if (!movable(e.home)) return null;
        const q = H / 1080, R = kSnap * q, gap = P.data.edgeGap * q, out = [];
        const x0 = b.x0 + g.dx0, x1 = b.x1 + g.dx1, y0 = b.y0 + g.dy, y1 = b.y1 + g.dy;
        for (const home of P.data.homes) {
            const r = reads(home), name = home.replace('_', ' ');
            // (a home the hand gives no place, or one that carries none while others stand on it: the reader would refuse it)
            if (!movable(home) || (e.held.length && !r.carries)) continue;
            if (r.across && r.down) { // (a corner: its two edges at the gap)
                const d = Math.hypot(r.across < 0 ? x0 - gap : W - gap - x1, r.down < 0 ? y0 - gap : H - gap - y1);
                if (d < R) out.push({ d, home, say: `the ${name} corner` });
            } else if (!r.across && r.down < 0 && !r.must) { // (the middle of the top edge: x 0 centres it, y down from it)
                if (Math.abs(y0) < R && x0 < W / 2 && x1 > W / 2) out.push({ d: Math.abs(y0), home, x: 0, y: Math.max(0, y0) / q, say: `the ${name}` });
            } else if (r.by) {
                for (const p of P.boxes) {
                    if (p.id === e.id || !e.may.includes(p.id)) continue;
                    const over = p.y0 - y1, left = p.x0 - x1; // (its foot over the other's top; its right edge left of the other's left)
                    if (r.by === 1 && Math.min(x1, p.x1) > Math.max(x0, p.x0) && over > -R / 2 && over < R) out.push({ d: Math.abs(over), home, parent: p.id, y: Math.max(0, over) / q, say: `${name} ${p.id}` });
                    if (r.by === 2 && Math.min(y1, p.y1) > Math.max(y0, p.y0) && left > -R / 2 && left < R) out.push({ d: Math.abs(left), home, parent: p.id, x: Math.max(0, left) / q, y: (p.y1 - y1) / q, say: `${name} ${p.id}` });
                }
            }
        }
        out.sort((a, c) => a.d - c.d);
        const s = out[0];
        return !s || (s.home === e.home && (s.parent || '') === (e.parent || '')) ? null : s;
    }
    // a snap's lines: the home, the margins it reads (none given: gone, its default), the ones it reads not gone
    function snapLines(e, s) {
        const r = reads(s.home);
        return [`el ${e.id} home ${s.home}${s.parent ? ' ' + s.parent : ''}`, ...['x', 'y'].map((f) => r[f] && s[f] !== undefined ? `el ${e.id} ${f} ${num(s[f])}` : `gone el ${e.id} ${f}`)].join('\n');
    }
    $('dArea').addEventListener('pointerdown', (ev) => {
        if (!P.data || ev.button !== 0) return;
        const p = at(ev);
        if (!p) return;
        const side = ev.target.dataset && ev.target.dataset.side;
        const area = (b) => (b.x1 - b.x0) * (b.y1 - b.y0); // (the smallest first: the arch's box holds others)
        const under = P.boxes.filter((b) => p.x >= b.x0 && p.x <= b.x1 && p.y >= b.y0 && p.y <= b.y1).sort((a, b) => area(a) - area(b));
        P.press = null;
        if (!side) {
            if (!under.length) return;
            // (again on the picked one: the one under it; a press that drags keeps the picked one)
            const i = under.findIndex((b) => b.id === P.sel);
            if (i < 0) { pick(under[0].id); }
            P.press = { x: p.x, y: p.y, next: i >= 0 ? under[(i + 1) % under.length].id : '' };
        }
        const b = P.boxes.find((x) => x.id === P.sel);
        if (!b) return;
        P.drag = { id: b.id, side, x: p.x, y: p.y, dx0: 0, dx1: 0, dy: 0, say: '', moved: false };
        $('dArea').focus(); // (the keys - arrows, Ctrl Z / Y - go to the picture now: preventDefault keeps the click's own focus off)
        $('dArea').setPointerCapture(ev.pointerId);
        ev.preventDefault();
    });
    $('dArea').addEventListener('pointermove', (ev) => {
        const g = P.drag;
        if (!g) return;
        const p = at(ev);
        if (!p) return;
        const dx = p.x - g.x, dy = p.y - g.y;
        g.moved = g.moved || Math.abs(dx) + Math.abs(dy) > 3;
        if (!g.moved) return;
        if (g.side === 'l') g.dx0 = dx; else if (g.side === 'r') g.dx1 = dx; else { g.dx0 = g.dx1 = dx; g.dy = dy; }
        const e = el(g.id), b = P.boxes.find((x) => x.id === g.id);
        g.snap = !g.side && !ev.altKey ? snapOf(e, b, g, p.s.W, p.s.H) : null; // (Alt: no snap)
        if (g.snap) {
            const s = g.snap;
            g.say = `snaps to ${s.say}${s.x !== undefined ? `, x ${num(s.x)}` : ''}${s.y !== undefined ? `, y ${num(s.y)}` : ''} (Alt: no snap)`;
            g.gap = undefined;
            outlines();
            return;
        }
        const gd = !g.side ? gapDrag(e, g, p.s.H) : null;
        g.gap = gd ? gd.shift : undefined, g.gapTo = gd ? gd.to : undefined;
        if (gd) {
            g.say = `the corners' one distance ${num(P.data.edgeGap)} → ${num(gd.to)} px at 1080: all four corners move`;
            outlines();
            return;
        }
        const f = dragged(e, b, g, p.s.H);
        // (a side's w is the most it takes: one that trims to what it shows - its box narrower than its w's px - may not move)
        const most = g.side && b.wpx > b.x1 - b.x0 + 1 ? ' (its most: it trims to what it shows)' : '';
        g.say = f.length ? f.map(([k, v]) => `${k} ${v}`).join(', ') + most : g.side ? `${e.id} measures its own width: its sides move nothing` : `${e.home}: its home reads no x or y`;
        outlines();
    });
    $('dArea').addEventListener('pointerup', (ev) => {
        const g = P.drag;
        P.drag = null;
        if (!g) return;
        if (!g.moved) { if (P.press && P.press.next) pick(P.press.next); outlines(); return; }
        const s = scale(), e = el(g.id), b = P.boxes.find((x) => x.id === g.id);
        if (g.snap) { write(snapLines(e, g.snap)); return; }
        if (g.gapTo !== undefined) { if (g.gapTo !== P.data.edgeGap) write(`set edge_gap ${num(g.gapTo)}`); else outlines(); return; }
        const f = s ? dragged(e, b, g, s.H) : [];
        if (f.length) write(f.map(([k, v]) => `el ${g.id} ${k} ${v}`).join('\n')); else { P.said = g.say; panel(); }
    });
    $('dArea').addEventListener('keydown', (ev) => {
        // (the places' own: the workbench's Ctrl Z, bench.js, is for its own state)
        if ((ev.ctrlKey || ev.metaKey) && (ev.key === 'z' || ev.key === 'y')) { ev.preventDefault(); ev.stopPropagation(); if (draft()) undo(ev.key === 'z'); return; }
        const e = el(P.sel), d = { ArrowUp: [0, -1], ArrowDown: [0, 1], ArrowLeft: [-1, 0], ArrowRight: [1, 0] }[ev.key];
        if (!e || !d) return;
        ev.preventDefault();
        const step = ev.shiftKey ? 10 : 1, r = reads(e.home), out = [];
        // (a corner panel: the arrow toward its corner or away moves the corners' one distance, all four)
        const c = corner(e.home);
        if (c) {
            const f = P.data.fields.edge_gap, to = Math.min(f.hi, Math.max(f.lo, P.data.edgeGap + (d[0] ? c[0] * d[0] : c[1] * d[1]) * step));
            if (to !== P.data.edgeGap) write(`set edge_gap ${num(to)}`);
            return;
        }
        if (r.x && d[0]) out.push(`el ${e.id} x ${num(e.x + (e.home === 'left_of' ? -d[0] : d[0]) * step)}`);
        if (r.y && d[1]) out.push(`el ${e.id} y ${num(e.y + (e.home === 'top_centre' ? d[1] : -d[1]) * step)}`);
        if (out.length) write(out.join('\n')); else { P.said = `${e.id}: its home ${e.home} reads no ${d[0] ? 'x' : 'y'}`; panel(); }
    });

    // ---------------------------------------------------------------- the other sizes
    async function thumbs(body) {
        const gen = ++P.thumbGen;
        await new Promise((r) => setTimeout(r, 1500)); // (the hand first: the server draws one at a time, and these would stand before the next change)
        for (const size of SIZES) {
            if (gen !== P.thumbGen || P.busy) return; // (a change under way: its picture brings these again)
            const ask = body.replace(/^size .*$/m, `size ${size}`);
            try {
                const res = await fetch('/api/arch', { method: 'POST', body: ask, cache: 'no-store' });
                if (!res.ok) { const why = await res.text(); let said; try { said = JSON.parse(why).error; } catch (e) { /* (plain text) */ } throw new Error(said || why); }
                const rep = decodeURIComponent(res.headers.get('X-Bench-Report') || '');
                const url = URL.createObjectURL(await res.blob());
                if (P.thumbs[size] && P.thumbs[size].url) URL.revokeObjectURL(P.thumbs[size].url);
                P.thumbs[size] = { url, gave: hidden(rep) };
            } catch (e) { P.thumbs[size] = { url: '', gave: [`not drawn: ${e.message || e}`] }; }
            thumbsSay();
        }
    }
    function thumbsSay() {
        const box = $('pThumbs');
        if (!box) return;
        box.hidden = !draft();
        box.innerHTML = SIZES.map((s) => { const t = P.thumbs[s] || {}; return `<figure><img ${t.url ? `alt="the HUD at ${s}" src="${t.url}"` : 'alt=""'}><figcaption><b>${s.replace('x', ' × ')}</b> ${esc((t.gave || []).join(', ') || (t.url ? 'all stand' : ''))}</figcaption></figure>`; }).join('');
    }

    // ---------------------------------------------------------------- the place's events
    window.addEventListener('bench:designdrawn', (ev) => {
        P.report = ev.detail.report || '';
        // (the whole screen's elements - the marks, the line, the sphere - have no place to move: not outlined)
        P.boxes = P.data ? boxes(P.report).filter((b) => P.data.elements.some((e) => e.id === b.id && e.home !== 'screen')) : [];
        outlines();
        if (draft() && ev.detail.body) thumbs(ev.detail.body);
    });
    $('dDraft').addEventListener('change', () => { P.undo = []; P.redo = []; P.sel = ''; P.kept = {}; P.drafted = {}; load(); });
    // a look or draft saved elsewhere (the server's watch, bench_edit.js polls it): read again; a draft not as this window
    // left it drops the undo steps (they would write old bytes over the other save)
    window.addEventListener('bench:hot', async (ev) => {
        const h = ev.detail || {};
        if (P.hotData !== undefined && h.data !== P.hotData && draft() && !P.busy) {
            let other = false;
            for (const part of Object.keys(P.kept)) {
                if (!P.kept[part]) continue; // (being read just now by its own list)
                const was = P.kept[part].text;
                let j;
                if (part === 'layout') { const said = P.said; await load(); P.said = P.said || said; panel(); } else j = await read(part).catch(() => undefined);
                if (P.kept[part] && P.kept[part].text === was) continue;
                other = true;
                window.dispatchEvent(new CustomEvent('bench:drafted', { detail: { part, answer: j } }));
            }
            if (other) { P.undo = []; P.redo = []; P.said = 'The draft changed elsewhere: read again, the undo steps dropped.'; panel(); }
        }
        P.hotData = h.data;
    });
    // the order as a drag list: a row's grip dragged up or down, the row where it is let go its new place (the arrows beside
    // stay, for one step at a time); one written order line, refused by the reader as any (a parent after its element)
    $('pPanel').addEventListener('pointerdown', (ev) => {
        const gr = ev.target.closest && ev.target.closest('[data-grip]');
        if (!gr || !P.data || P.busy) return;
        P.odrag = { from: +gr.dataset.grip, to: +gr.dataset.grip };
        gr.setPointerCapture(ev.pointerId);
        ev.preventDefault();
    });
    $('pPanel').addEventListener('pointermove', (ev) => {
        if (!P.odrag) return;
        const li = document.elementFromPoint(ev.clientX, ev.clientY);
        const at = li && li.closest ? li.closest('.porder li') : null;
        if (at) P.odrag.to = +at.dataset.i;
        for (const x of $('pPanel').querySelectorAll('.porder li')) x.classList.toggle('drop', +x.dataset.i === P.odrag.to && P.odrag.to !== P.odrag.from);
    });
    $('pPanel').addEventListener('pointerup', () => {
        const g = P.odrag;
        P.odrag = null;
        if (!g || g.to === g.from || !P.data) { panel(); return; }
        const o = P.data.order.slice(), [m] = o.splice(g.from, 1);
        o.splice(g.to, 0, m);
        write(`order ${o.join(' ')}`);
    });
    $('pUndo').addEventListener('click', () => undo(true));
    $('pRedo').addEventListener('click', () => undo(false));
    $('pDiscard').addEventListener('click', discard);
    $('pNew').addEventListener('click', async () => {
        const n = $('pName').value.trim();
        try { await call('/api/placeset', `draft ${n}\n`); }
        catch (e) { P.said = `Not started: ${e.message}`; panel(); return; }
        if (![...$('dDraft').options].some((o) => o.value === n)) $('dDraft').append(new Option(`the draft ${n}`, n));
        $('dDraft').value = n;
        $('dDraft').dispatchEvent(new Event('change'));
    });
    window.addEventListener('resize', outlines);
    panel();

    // (the hidden-window test, tools\bench\web\drive_places.js: the editor's state, and its boxes in the page's own pixels)
    window.BENCH_PLACES = {
        state: () => ({ busy: P.busy, draft: draft(), sel: P.sel, stamp: P.data ? P.data.stamp : '', text: P.data ? P.data.text : '', said: P.said,
                        edgeGap: P.data ? P.data.edgeGap : null,
                        undo: P.undo.length, redo: P.redo.length, el: P.sel ? el(P.sel) : null, boxes: P.boxes.length,
                        thumbs: SIZES.filter((s) => P.thumbs[s] && P.thumbs[s].url).length }),
        box: (id) => { const d = $('pOver').querySelector(`[data-id="${id}"]`); if (!d) return null; const r = d.getBoundingClientRect(); return { l: r.left, t: r.top, w: r.width, h: r.height }; },
        report: (id) => P.boxes.find((b) => b.id === id) || null, // (its box in the picture's px and the px its w gives it)
        pick: (id) => { pick(id); return true; },
        reload: () => load(),
        // (the numbers of the look files, bench_looks.js: the same draft, the same writer, the same undo)
        draft, read, undo, drafted: () => P.drafted,
        edit: (part, lines) => change([{ part, lines }]),
    };
})();
