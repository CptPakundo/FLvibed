/* The design bench's window, its edit tools (audit 321_ section 6, unit B6: "edit, save, test in seconds"), on top of
   bench.js (window.BENCH):
   - the HUD code line: the server watches HUD 2's sources (/api/hot); a saved file is built and drawn again by itself,
     and the line says what was built and how long the save took to reach the picture;
   - Handles: every drawn panel outlined on the After picture; drag it to move it, drag an edge to resize it, click it to
     see and nudge its numbers (the arrow keys: 1 px, Shift: 10 px). The numbers a drag changes are the server's answer
     (/api/drag, from /api/reads: which numbers move which panel, measured); they land in the layout numbers like typed
     ones, and every change redraws at once;
   - (All sizes, the same picture at every size, is bench.js's view since 346_; the Moving sign and the part under the
     magnifier are fed from here);
   - Keep...: the Keep sheet (audit 344_ picture 4) in the Change tab: the change in plain words, what was checked just now,
     the exact lines Keep would write first (docs\data\UI_SPEC.json and core\ui_meta.h, a constant's source line), what happens
     after; then Keep writes them into the working tree (never a commit), the bench builds itself again with it, and Undo
     keep writes the old values back the same way;
   - Used in this moment: the layout numbers that move a part drawn here (the same reads), first in the Change tab.
   Every request here has its command twin: tools\bench\actions.tsv, `flbench do <action>`. */
(function () {
    'use strict';
    const B = window.BENCH;
    if (!B) return;
    const $ = (id) => document.getElementById(id);
    const esc = B.esc;
    const E = { reads: null, readsKey: '', readsBusy: false, sel: '', drag: null, hotGen: -1, hotPid: 0, hotText: '' };
    const on = () => $('handles').checked && !B.inSequence();
    const keyOf = (body) => body.split('\n').filter((l) => !l.startsWith('layout ')).join('\n');

    // ---------------------------------------------------------------- the HUD code's reloads
    async function pollHot() {
        let h;
        try { h = await (await fetch('/api/hot', { cache: 'no-store' })).json(); }
        catch (e) { setTimeout(pollHot, 1000); return; } // (the server starting again on a new build)
        let t;
        const files = (h.changed || []).join(', ');
        if (!h.armed) t = `HUD code: reloads are off (${h.why})`;
        else if (h.state === 'building') t = `HUD code: building ${files}...`;
        else if (h.state === 'building all') t = `HUD code: ${files} is read by the bench program too: building the whole bench (about 20 s)...`;
        else if (h.state === 'restarting') t = 'HUD code: built; the bench starts again on it...';
        else if (h.state === 'failed') t = `HUD code: ${h.message}`;
        else if (h.state === 'ready' && /^a look saved/.test(h.message || '')) t = `Looks: ${files} saved, drawn again; save to picture ${((h.save_to_picture_ms || h.save_to_ready_ms) / 1000).toFixed(2)} s`;
        else if (h.state === 'ready') t = `HUD code: ${files} reloaded; save to picture ${((h.save_to_picture_ms || h.save_to_ready_ms) / 1000).toFixed(1)} s`;
        else t = 'HUD code: watching for saves';
        // the bottom line says what the bench is doing; a failed build's lines stand over the picture (the last good one stays)
        const failed = h.state === 'failed';
        const html = (failed ? '<span class="tri" aria-hidden="true"></span> ' : '<span class="dotq" aria-hidden="true"></span>') +
            `<span class="${failed ? 'fail' : ''}" title="${esc(h.message || '')}">${esc(t)}</span>` +
            '<button type="button" data-full="0" title="build the HUD code again now">Rebuild</button><button type="button" data-full="1" title="the whole bench program">Rebuild all</button>';
        if (html !== E.hotText) {
            $('hot').innerHTML = html; E.hotText = html;
        }
        // a failed build and a long one stand over the picture (bench_more.js: the states of 344_ 2.6)
        window.dispatchEvent(new CustomEvent('bench:hot', { detail: h }));
        const restarted = E.hotPid && h.pid !== E.hotPid;
        if (restarted || (E.hotGen >= 0 && h.gen !== E.hotGen)) {
            try { await B.loadLayout(); } catch (e) { /* (said by the next draw) */ }
            // a change Keep wrote is now the source's own value: no longer a change
            for (const n of Object.keys(B.S.lay)) if (Number(B.S.lay[n]) === Number(B.S.layBase[n])) delete B.S.lay[n];
            E.reads = null;
            B.draw();
        }
        E.hotPid = h.pid; E.hotGen = h.gen;
        setTimeout(pollHot, h.pending || h.state === 'building' || h.state === 'building all' ? 150 : 400);
    }
    $('hot').addEventListener('click', async (e) => {
        const b = e.target.closest('button[data-full]');
        if (b) await fetch('/api/rebuild?full=' + b.dataset.full, { method: 'POST' });
    });

    // ---------------------------------------------------------------- the panels' reads (which numbers move each panel)
    async function loadReads(body, fresh) {
        if (E.readsBusy) return;
        E.readsBusy = true;
        try {
            const r = await (await fetch('/api/reads' + (fresh ? '?fresh=1' : ''), { method: 'POST', body })).json();
            if (r.ok) { E.reads = r; E.readsKey = keyOf(body); } else B.say('The panels could not be measured: ' + r.error);
        } catch (e) { B.say('The panels could not be measured: ' + (e.message || e)); }
        E.readsBusy = false;
        B.render();
    }
    function panelOf(name) { return E.reads && E.reads.panels.find((p) => p.panel === name); }
    function valueOf(name) { return name in B.S.lay ? Number(B.S.lay[name]) : Number(B.S.layBase[name]); }

    // ---------------------------------------------------------------- the handles on the After picture
    function target() { return B.views.B; }
    function rendered() {
        const v = target();
        v.ov.style.pointerEvents = on() ? 'auto' : 'none';
        v.ov.style.cursor = on() ? 'crosshair' : '';
        if (!on() || !E.reads || v.fig.hidden) return;
        // drafting marks (audit 344_ 2.8), white with a black casing: a thin outline = can be moved, dotted = fixed here;
        // the picked part: four corner brackets and four edge grips, its name in a white tag
        const g = v.ov.getContext('2d');
        const H = v.ov.height, lw = Math.max(1, Math.round(H / 500));
        const cased = (fn, dash, w) => {
            g.setLineDash(dash); g.lineWidth = w + 2 * lw; g.strokeStyle = 'rgba(0,0,0,0.85)'; fn();
            g.lineWidth = w; g.strokeStyle = '#ffffff'; fn();
        };
        g.save();
        g.font = `600 ${Math.max(10, Math.round(H / 60))}px "Segoe UI", system-ui, sans-serif`;
        g.textBaseline = 'bottom';
        for (const p of E.reads.panels) {
            let [x0, y0, x1, y1] = p.box;
            if (E.drag && E.drag.panel === p.panel && E.drag.moved) { // (the drag's own outline, at once)
                const { dx, dy, edge } = E.drag;
                if (edge === 'move') { x0 += dx; x1 += dx; y0 += dy; y1 += dy; }
                else if (edge === 'left') x0 += dx; else if (edge === 'right') x1 += dx;
                else if (edge === 'top') y0 += dy; else if (edge === 'bottom') y1 += dy;
            }
            const movable = p.numbers.length > 0, sel = p.panel === E.sel;
            g.globalAlpha = movable ? 0.8 : 0.55;
            if (!sel) { cased(() => g.strokeRect(x0, y0, x1 - x0, y1 - y0), movable ? [] : [lw, 3 * lw], lw); continue; }
            g.globalAlpha = 1;
            const c = Math.max(8 * lw, Math.min(x1 - x0, y1 - y0) / 6);
            cased(() => {
                g.beginPath();
                for (const [x, y, sx, sy] of [[x0, y0, 1, 1], [x1, y0, -1, 1], [x0, y1, 1, -1], [x1, y1, -1, -1]]) { g.moveTo(x + sx * c, y); g.lineTo(x, y); g.lineTo(x, y + sy * c); }
                g.stroke();
            }, [], 2 * lw);
            const gs = 3 * lw;
            for (const [x, y] of [[(x0 + x1) / 2, y0], [(x0 + x1) / 2, y1], [x0, (y0 + y1) / 2], [x1, (y0 + y1) / 2]]) {
                g.fillStyle = '#000'; g.fillRect(x - gs - lw, y - gs - lw, 2 * gs + 2 * lw, 2 * gs + 2 * lw);
                g.fillStyle = '#fff'; g.fillRect(x - gs, y - gs, 2 * gs, 2 * gs);
            }
            const tag = p.panel, tw = g.measureText(tag).width + 8 * lw, th = Math.max(12, Math.round(H / 45));
            g.fillStyle = '#fff'; g.fillRect(x0, y0 - th - 2 * lw, tw, th);
            g.fillStyle = '#000'; g.fillText(tag, x0 + 4 * lw, y0 - 2 * lw - lw);
        }
        g.restore();
    }
    function toPicture(ev) {
        const c = target().ov, r = c.getBoundingClientRect();
        return { x: (ev.clientX - r.left) * c.width / r.width, y: (ev.clientY - r.top) * c.height / r.height };
    }
    // the panel under the pointer and the part of it: an edge within 6 screen px, else the panel itself (the smallest first)
    function hit(p) {
        if (!E.reads) return null;
        const c = target().ov, tol = 6 * c.width / c.getBoundingClientRect().width;
        const inside = E.reads.panels.filter((q) => q.numbers.length && p.x >= q.box[0] - tol && p.x <= q.box[2] + tol && p.y >= q.box[1] - tol && p.y <= q.box[3] + tol)
            .sort((a, b) => (a.box[2] - a.box[0]) * (a.box[3] - a.box[1]) - (b.box[2] - b.box[0]) * (b.box[3] - b.box[1]));
        if (!inside.length) return null;
        const q = inside[0], [x0, y0, x1, y1] = q.box;
        const edge = Math.abs(p.x - x0) <= tol ? 'left' : Math.abs(p.x - x1) <= tol ? 'right' : Math.abs(p.y - y0) <= tol ? 'top' : Math.abs(p.y - y1) <= tol ? 'bottom' : 'move';
        return { panel: q.panel, edge };
    }
    // a drag's numbers from the server, then drawn as any change (one request in flight; the newest position wins)
    async function sendDrag(d) {
        if (d.busy) { d.again = true; return; }
        d.busy = true;
        E.inFlight = (E.inFlight || 0) + 1; // (a drag's answer still on its way after the pointer's release: the drag is not done)
        const q = `/api/drag?panel=${encodeURIComponent(d.panel)}&edge=${d.edge}&dx=${d.dx.toFixed(1)}&dy=${d.dy.toFixed(1)}`;
        E.lastSent = { panel: d.panel, edge: d.edge, dx: d.dx.toFixed(1), dy: d.dy.toFixed(1) };
        try {
            const r = await (await fetch(q, { method: 'POST', body: d.base })).json();
            if (!r.ok) E.note = r.error;
            else {
                // (the drag's earlier answer undone first: this one may pick another number)
                for (const n of Object.keys(d.start)) B.setLay(n, d.start[n] === undefined ? B.S.layBase[n] : d.start[n]);
                for (const c of r.changes) {
                    if (!(c.name in d.start)) d.start[c.name] = B.S.lay[c.name];
                    B.setLay(c.name, c.now); // (the list shows it, the picture redraws)
                }
                E.note = 'the drag: ' + r.changes.map((c) => `${c.name} ${c.was} -> ${c.now}`).join('; ');
            }
        } catch (e) { E.note = 'the drag was not answered: ' + (e.message || e); }
        showBox();
        d.busy = false;
        E.inFlight--;
        if (d.again) { d.again = false; sendDrag(d); }
    }
    const ov = target().ov;
    ov.addEventListener('pointerdown', (ev) => {
        if (!on()) return;
        const p = toPicture(ev), h = hit(p);
        if (!h) { E.sel = ''; showBox(); B.render(); return; }
        E.sel = h.panel;
        E.drag = { panel: h.panel, edge: h.edge, x: p.x, y: p.y, dx: 0, dy: 0, moved: false, base: B.askText(), start: {} };
        ov.setPointerCapture(ev.pointerId);
        B.render(); // (the picked panel's numbers open on release: nothing moves under the pointer while it drags)
    });
    ov.addEventListener('pointermove', (ev) => {
        if (!on()) return;
        const p = toPicture(ev);
        if (!E.drag) { const h = hit(p); ov.style.cursor = !h ? 'crosshair' : h.edge === 'move' ? 'move' : h.edge === 'left' || h.edge === 'right' ? 'ew-resize' : 'ns-resize'; return; }
        E.drag.dx = p.x - E.drag.x; E.drag.dy = p.y - E.drag.y;
        if (Math.abs(E.drag.dx) + Math.abs(E.drag.dy) >= 1) E.drag.moved = true;
        if (E.drag.moved) { B.render(); sendDrag(E.drag); }
    });
    ov.addEventListener('pointerup', () => {
        if (!E.drag) return;
        const d = E.drag;
        E.drag = null;
        if (d.moved) { sendDrag(d); setTimeout(() => loadReads(B.askText(), true), 400); }
        showBox();
        B.render();
    });
    // the arrow keys nudge the picked panel (Shift: 10 px); its edge with Alt: the bottom (up / down) or the right (left / right).
    // Only with Handles on, a part picked, the "Moving" sign showing and the focus in the picture area (audit 344_ 2.5, 345_ B2);
    // Esc lets go
    document.addEventListener('keydown', (e) => {
        if (!on() || !E.sel) return;
        const t = e.target;
        if (!B.inPicture(t) || (t && /^(INPUT|SELECT|TEXTAREA)$/.test(t.tagName) && t.type !== 'checkbox' && t.type !== 'radio')) return;
        if (e.key === 'Escape') { E.sel = ''; showBox(); B.render(); return; }
        if (!/^Arrow/.test(e.key) || $('moving').style.visibility !== 'visible') return;
        e.preventDefault();
        const s = e.shiftKey ? 10 : 1;
        const dx = e.key === 'ArrowLeft' ? -s : e.key === 'ArrowRight' ? s : 0, dy = e.key === 'ArrowUp' ? -s : e.key === 'ArrowDown' ? s : 0;
        const edge = e.altKey ? (dx ? 'right' : 'bottom') : 'move';
        sendDrag({ panel: E.sel, edge, dx, dy, base: B.askText(), start: {} });
    });
    // the picked panel's numbers, each with - and + (as in the layout list) and its rates
    function showBox() {
        const box = $('editBox'), p = panelOf(E.sel);
        // (the sign keeps its place in the view line when not shown: nothing under the pointer moves during a drag)
        $('moving').style.visibility = on() && p ? 'visible' : 'hidden';
        if (p) $('moving').innerHTML = `Moving: ${esc(p.panel)} <span>arrows · Esc lets go</span>`;
        if (!on() || !p) { box.hidden = true; return; }
        B.tab('Change');
        box.hidden = false;
        box.textContent = '';
        box.append(Object.assign(document.createElement('div'), { innerHTML: `<b>${esc(p.panel)}</b>: what moves it here <span class="t3">(px each edge moves per unit: left, top, right, bottom)</span>` }));
        if (E.note) box.append(Object.assign(document.createElement('div'), { textContent: E.note }));
        for (const n of p.numbers) {
            const d = document.createElement('div'); d.className = 'row';
            const step = n.step >= 1 ? 1 : 0.001;
            const mk = (txt, k) => { const b = document.createElement('button'); b.type = 'button'; b.textContent = txt; b.addEventListener('click', () => B.setLay(n.name, String(Number((valueOf(n.name) + k * step).toFixed(6))))); return b; };
            const rates = n.d.some((x) => x) ? n.d : n.dm;
            d.append(mk('-', -1), ' ', Object.assign(document.createElement('b'), { textContent: String(valueOf(n.name)) }), ' ', mk('+', 1),
                ` ${n.name} (${rates.map((x) => Math.round(x)).join(', ')})`);
            box.append(d);
        }
    }
    $('handles').addEventListener('change', () => {
        $('handlesLbl').classList.toggle('on', $('handles').checked);
        if (on()) {
            B.showWithChange(); // (the handles stand on the picture with your change, in One picture)
            loadReads(B.askText(), false);
        } else { E.sel = ''; showBox(); }
        B.render();
    });
    // the part under a picture pixel (the magnifier's "Part"): the smallest measured panel holding it
    function partAt(x, y) {
        if (!E.reads) return '';
        const q = E.reads.panels.filter((p) => x >= p.box[0] && x <= p.box[2] && y >= p.box[1] && y <= p.box[3])
            .sort((a, b) => (a.box[2] - a.box[0]) * (a.box[3] - a.box[1]) - (b.box[2] - b.box[0]) * (b.box[3] - b.box[1]))[0];
        return q ? q.panel + (q.numbers.length ? '' : ' (fixed here)') : '';
    }

    // ---------------------------------------------------------------- Keep: the diff first, then the source (344_ picture 4)
    // The sheet takes the Change tab: the change in plain words, what was checked just now, the exact lines to be written
    // (the dry run of the same Keep: keep.py --dry), what happens after. "Keep this change" writes those lines (keep.py, as a
    // hand edit would write them: tests\game\bench_keep.ps1); "Undo keep" writes the old values back the same way.
    const win = (p) => String(p).replace(/\//g, '\\');
    function sheet(open) {
        $('keepBox').hidden = !open;
        $('changeMain').hidden = open;
        B.feet();
        if (open) B.tab('Change');
    }
    // the unified diff as lines struck (was) and lines written (now), one block a file
    function diffBlocks(diff) {
        const files = [];
        let cur = null;
        for (const raw of String(diff).split('\n')) {
            const l = raw.replace(/\r$/, '');
            if (l.startsWith('+++ ')) { cur = { file: l.slice(4).replace(/^b\//, ''), lines: [] }; files.push(cur); continue; }
            if (l.startsWith('--- ') || l.startsWith('@@') || !cur) continue;
            if (l.startsWith('-')) cur.lines.push(`<del>${esc(l.slice(1))}</del>`);
            else if (l.startsWith('+')) cur.lines.push(`<ins>${esc(l.slice(1))}</ins>`);
        }
        return files;
    }
    function checkedNow() {
        // what this window checked for the change: the unchanged moment against the game's drawing, the change drawn again;
        // what it did not (the sweep over every moment and size: the command line's)
        const res = B.S.last && B.S.last.res, out = [];
        if (!res || !res.verdict) return out;
        const eq = /^EQUAL/.test(res.verdict);
        out.push(`${eq ? '<span class="ok" aria-hidden="true"></span>' : '<b aria-hidden="true">≠</b>'}<span>Before your change, this moment ${eq ? 'equals' : 'is not proven equal to'} the game’s drawing <span class="t3">(${esc(res.verdict)})</span></span>`);
        if (res.diff && res.diff.length) out.push(`<span class="ok" aria-hidden="true"></span><span>With your change it was drawn again: ${res.diff.length} kind${res.diff.length === 1 ? '' : 's'} of drawing moved <span class="t3">(Findings: What moved)</span></span>`);
        out.push('<b aria-hidden="true">·</b><span class="t2">Not checked for this change: every moment at every screen size (the sweep, from the command line)</span>');
        return out;
    }
    async function openKeep() {
        const box = $('keepBox');
        sheet(true);
        E.keepAsk = B.askText();
        $('keepYes').disabled = true;
        box.innerHTML = '<h3>Keep</h3><div class="t2">Reading what it would write...</div>';
        let r;
        try { r = await (await fetch('/api/keep', { method: 'POST', body: E.keepAsk })).json(); } catch (e) { box.innerHTML = `<h3>Keep</h3><div class="err">Keep did not answer: ${esc(e.message || e)}</div>`; return; }
        if (!r.ok) { box.innerHTML = `<h3>Nothing to keep</h3><div class="t2">${esc(r.error)}</div>`; return; }
        const n = r.changes.length, files = diffBlocks(r.diff);
        const res = B.S.last && B.S.last.res;
        let h = `<h3>Keep ${n} change${n === 1 ? '' : 's'}</h3><h4>In plain words</h4>` +
            r.changes.map((c) => `<div>${esc(B.layoutWords(c.name))}: <span class="was">${esc(c.was)}</span><b>${esc(c.now)}</b>.</div>`).join('');
        const chk = checkedNow();
        if (chk.length) h += `<h4>Checked just now <span class="t3">${res && res.ms !== undefined ? (res.ms / 1000).toFixed(1) + ' s' : ''}</span></h4>` + chk.map((x) => `<div class="chk">${x}</div>`).join('');
        h += `<h4>What will be written <span class="t3">${files.length} file${files.length === 1 ? '' : 's'}, nothing else</span></h4>`;
        files.forEach((f, i) => {
            const at = r.changes.filter((c) => win(c.file) === win(f.file)).map((c) => c.line);
            h += `<div class="file"><b>${esc(win(f.file))}</b>${at.length ? `<span class="t2">line ${at.join(', ')}</span>` : i ? '<span class="t2">made again from the file above</span>' : ''}</div><pre>${f.lines.join('\n')}</pre>`;
        });
        h += '<h4>After keeping</h4><div>The bench builds itself again with it (the HUD code line says when). Undo keep puts the files back.</div>' +
            '<div class="why">Keep writes into the HUD’s files. A variant stays in the bench.</div>';
        box.innerHTML = h;
        E.keepDiff = r;
        $('keepYes').disabled = false;
    }
    $('keep').addEventListener('click', openKeep);
    $('keepBack').addEventListener('click', () => { sheet(false); B.listLayout(); });
    $('keepVariant').addEventListener('click', () => { sheet(false); $('varOpen').click(); });
    $('keepYes').addEventListener('click', async () => {
        const box = $('keepBox');
        if ($('keepYes').disabled || !E.keepDiff) return;
        if (B.askText() !== E.keepAsk) { openKeep(); return; } // (the change moved since its lines were shown: show them again first)
        $('keepYes').disabled = true;
        let r;
        try { r = await (await fetch('/api/keep?write=1', { method: 'POST', body: E.keepAsk })).json(); } catch (err) { box.insertAdjacentHTML('beforeend', `<div class="err">Keep did not answer: ${esc(err.message || err)}</div>`); return; }
        if (!r.ok) { box.insertAdjacentHTML('beforeend', `<div class="err">Not kept: ${esc(r.error)}</div>`); return; }
        E.kept = { rec: E.keepAsk.split('\n')[0], changes: r.changes.map((c) => ({ name: c.name, was: c.was, now: c.now })) };
        box.innerHTML = `<h3>Kept ${r.changes.length} change${r.changes.length === 1 ? '' : 's'}</h3><div>Written into ${esc([...new Set(r.changes.map((c) => win(c.file)))].join(', '))}. The bench builds itself again with it (the HUD code line says when).</div>` +
            r.changes.map((c) => `<div>${esc(B.layoutWords(c.name))}: <span class="was">${esc(c.was)}</span><b>${esc(c.now)}</b></div>`).join('') +
            '<div class="inrow" style="margin-top:10px"><button type="button" class="btn" id="keepUndo">Undo keep</button></div>';
    });
    // Undo keep: the old values written back by the same Keep (as a hand edit would put them back)
    $('keepBox').addEventListener('click', async (e) => {
        if (e.target.id !== 'keepUndo' || !E.kept) return;
        const body = `${E.kept.rec}\n` + E.kept.changes.map((c) => `layout ${c.name}=${c.was}`).join('\n') + '\n';
        let r;
        try { r = await (await fetch('/api/keep?write=1', { method: 'POST', body })).json(); } catch (err) { r = { ok: false, error: err.message || String(err) }; }
        $('keepBox').innerHTML = r.ok ? `<h3>Keep undone</h3><div>The old values are written back into ${esc([...new Set(r.changes.map((c) => win(c.file)))].join(', '))}; the bench builds itself again.</div>`
            : `<h3>Keep not undone</h3><div class="err">${esc(r.error)}</div>`;
        if (r.ok) E.kept = null;
    });

    // ---------------------------------------------------------------- used in this moment (the reads: which numbers move which part)
    async function usedFor(body) {
        if (B.inSequence()) return;
        const key = keyOf(body);
        if (E.usedKey === key) return;
        E.usedKey = key;
        if (!E.reads || E.readsKey !== key) await loadReads(body, false);
        if (E.usedKey !== key) return;
        if (E.readsKey !== key) { E.usedKey = ''; return; } // (another measure was on its way: the next draw asks again)
        const by = new Map();
        for (const p of (E.reads && E.reads.panels) || []) for (const n of p.numbers) (by.get(n.name) || by.set(n.name, []).get(n.name)).push(p.panel);
        B.S.used = [...by].map(([name, parts]) => ({ name, parts })).sort((a, b) => a.name.localeCompare(b.name));
        B.S.usedWhy = E.reads ? 'No layout number moves a part drawn here.' : 'The parts could not be measured.';
        B.listUsed();
    }

    // ---------------------------------------------------------------- bench.js's calls
    window.BENCH_EDIT = {
        drawn(res, body) {
            if (on() && (!E.reads || keyOf(body) !== E.readsKey)) loadReads(body, false).then(() => usedFor(body));
            else usedFor(body);
        },
        rendered,
        partAt,
        // (what the hidden-window test reads: tests\game\bench_parity.ps1 -Window, drive_window.js)
        state: () => ({ reads: !!E.reads, sent: E.lastSent || null, busy: E.readsBusy || !!(E.drag && E.drag.busy) || E.inFlight > 0, panels: E.reads ? E.reads.panels.map((p) => ({ panel: p.panel, box: p.box, n: p.numbers.length })) : [], lay: Object.assign({}, B.S.lay) }),
    };
    pollHot();
})();
