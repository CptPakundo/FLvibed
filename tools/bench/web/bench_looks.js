/* The live HUD editor's numbers: every number of every look file (modules\hud\data\looks\*.tsv) beside the Design place's
   picture, as the file's own reader lists them (/api/places with a part: flbench core --numbers) - name, unit, range, words, the
   draft's value and the approved one; nothing here knows a number's name. A change is a line of the draft, written and undone
   by the places' one writer (bench_places.js edit); the approved files are not written by it.
   - the list: one look file, or all of them under a search; "only what the draft changes";
   - a number: its box, and a slider from its least to its most (finer near nought); a word, a switch, a text as such; Reset:
     the approved value again;
   - a line no draft can replace (it has no name of its own) is shown, not changed;
   - Try in the game: the draft, whole, in a held and hidden game (/api/looktry, looklive.cpp), its frame beside the picture; Back:
     the approved looks there again;
   - Save and make it live: what changes is said and asked once more, then the draft is the approved look (/api/looksave).
   Works through window.BENCH, window.BENCH_DESIGN (the choices) and window.BENCH_PLACES (the draft, the writer). */
(function () {
    'use strict';
    const B = window.BENCH;
    if (!B || !window.BENCH_PLACES) return;
    const $ = (id) => document.getElementById(id);
    const esc = B.esc;
    const ED = window.BENCH_PLACES;
    const L = { parts: [], data: {}, said: '', gen: 0 };

    // ---------------------------------------------------------------- what is shown
    function shown() { const p = $('lPart').value; return p === '*' ? L.parts : p ? [p] : []; }
    async function load(only) {
        const gen = ++L.gen, draft = ED.draft();
        if (!draft) { L.data = {}; L.said = ''; panel(); return; }
        for (const p of only || shown()) {
            let d;
            try { d = await ED.read(p, true); } catch (e) { d = { error: e.message }; }
            if (gen !== L.gen || draft !== ED.draft()) return;
            L.data[p] = d;
            panel();
        }
        panel();
    }
    const same = (a, b) => a === b || (a !== null && b !== null && a !== '' && b !== '' && isFinite(Number(a)) && Number(a) === Number(b));
    const changed = (f) => !same(f.value, f.approved) || (f.floor !== undefined && !same(f.floor, f.approvedFloor));
    const numeric = (f) => (f.kind === 'number' || f.kind === 'whole') && !f.words.length && isFinite(Number(f.value));
    // the slider's places: the cube root of the value, so a range up to 4000 still moves by tenths near nought
    const most = (f) => Math.max(Math.abs(f.lo), Math.abs(f.hi)) || 1;
    const toSlide = (f, v) => Math.cbrt(v / most(f));
    function fromSlide(f, t) {
        const v = Math.min(f.hi, Math.max(f.lo, t * t * t * most(f)));
        if (f.kind === 'whole') return String(f.even ? Math.round(v / 2) * 2 : Math.round(v));
        return String(Number(v.toPrecision(3)));
    }
    function control(f, key, fixed) {
        const off = fixed ? ' disabled' : '', name = `data-k="${key}" aria-label="${esc(f.name)}"${off}`;
        if (f.kind === 'flag') return `<input type="checkbox" ${name}${f.value === '1' || f.value === 'on' ? ' checked' : ''}>`;
        if (f.kind === 'word') return `<select ${name}>${(f.words.includes(f.value) ? f.words : [f.value, ...f.words]).map((w) => `<option${w === f.value ? ' selected' : ''}>${esc(w)}</option>`).join('')}</select>`;
        if (numeric(f)) return `<input type="number" step="any" ${name} value="${esc(f.value)}">`;
        return `<input type="text" ${name} value="${esc(f.value)}">`;
    }
    function row(f, key, fixed) {
        const about = [f.unit, numeric(f) || f.kind === 'number' ? `${f.above ? 'above ' : ''}${f.lo} .. ${f.hi}${f.even ? ', even' : ''}` : '', f.says || '', `approved ${f.approved === null ? 'not in the file' : f.approved}${f.floor !== undefined ? `, never under ${f.approvedFloor} px` : ''}`].filter((x) => x).join(' · ');
        return `<div class="num${changed(f) ? ' changed' : ''}" data-row="${key}"><span class="name">${esc(f.name.replace(/_/g, ' '))}<small>${esc(about)}</small></span><span class="ctl">${control(f, key, fixed)}` +
            `${f.floor !== undefined ? `<input type="number" step="any" class="lfloor" data-floor="${key}" value="${esc(f.floor)}" title="never under so many real px, on a small screen" aria-label="${esc(f.name)}, its least px"${fixed ? ' disabled' : ''}>` : ''}</span>` +
            `<button type="button" class="reset" data-back="${key}" title="back to the approved value">Reset</button>` +
            `${numeric(f) && !fixed && f.hi > f.lo ? `<input type="range" class="lslide" data-slide="${key}" min="${toSlide(f, f.lo)}" max="${toSlide(f, f.hi)}" step="any" value="${toSlide(f, Number(f.value))}" tabindex="-1" aria-hidden="true">` : ''}</div>`;
    }
    function panel() {
        const box = $('lPanel'), draft = ED.draft(), find = $('lFind').value.trim().toLowerCase().split(/[\s_]+/).filter((x) => x), only = $('lOnly').checked;
        for (const o of $('lPart').options) if (o.value && o.value !== '*') { const n = ED.drafted()[o.value] || 0; o.textContent = `${o.value}${n ? ` (${n} changed)` : ''}`; }
        if (!draft) { box.innerHTML = '<p class="t2">Pick a draft above, or start one: then every number of every look file is here.</p>'; $('lCount').textContent = ''; return; }
        const keep = document.activeElement && document.activeElement.dataset ? document.activeElement.dataset.k : undefined;
        let h = '', rows = 0, all = 0;
        for (const p of shown()) {
            const d = L.data[p];
            if (!d) continue;
            if (d.error) { h += `<h4>${esc(p)}</h4><p class="t2">Not read: ${esc(d.error)}</p>`; continue; }
            let part = '';
            d.groups.forEach((g, gi) => {
                const head = `${p} ${g.cells.join(' ')}`;
                const list = g.fields.map((f, i) => [f, i]).filter(([f]) => {
                    ++all;
                    const words = `${head} ${f.name}`.toLowerCase();
                    return (!only || changed(f)) && find.every((w) => words.includes(w));
                });
                if (!list.length) return;
                rows += list.length;
                if (rows > 400) return; // (said below: a search narrows it)
                part += `${g.cells.length > 1 || d.groups.length > 1 ? `<div class="lgroup">${esc(g.cells.join(' '))}${g.fixed ? ' <span class="t3">shown only: this line has no name a draft could call it by</span>' : ''}</div>` : ''}` +
                    list.map(([f, i]) => row(f, `${p}|${gi}|${i}`, g.fixed)).join('');
            });
            if (part) h += `<h4>${esc(p)} <span class="t3">${esc(d.note || '')}</span></h4>${part}`;
        }
        if (rows > 400) h += '<p class="t2">More than 400: type a word above to narrow them.</p>';
        box.innerHTML = h || `<p class="t2">${only ? 'The draft changes none of these.' : 'No number by that name.'}</p>`;
        $('lCount').textContent = all ? (rows === all ? `${all} numbers` : `${rows} of ${all}`) : '';
        if (keep) { const c = box.querySelector(`[data-k="${CSS.escape(keep)}"]`); if (c) c.focus({ preventScroll: true }); }
    }

    // ---------------------------------------------------------------- one change, as the file's line
    function of(key) {
        const [p, g, i] = key.split('|'), d = L.data[p];
        return d && d.groups ? { part: p, group: d.groups[+g], field: d.groups[+g].fields[+i], i: +i } : null;
    }
    // the line with the field at `v` (and its floor): a line of its own back to approved leaves the draft
    function lineOf(x, v, floor) {
        const { group, field } = x;
        const said = (f, w) => f.approved !== null && same(w, f.approved) ? f.approved : w;
        if (group.whole) return [...group.cells, ...group.fields.map((f, i) => i === x.i ? said(f, v) : f.value)].join('\t');
        const cells = [...group.cells, field.name];
        if (same(v, field.approved) && (floor === undefined || same(floor, field.approvedFloor))) return ['back', ...cells].join('\t');
        return [...cells, v, ...(floor === undefined ? [] : [floor])].join('\t');
    }
    async function set(key, v, floor) {
        const x = of(key);
        if (!x || x.group.fixed) return false;
        v = String(v).trim();
        if (v === '') { panel(); return false; }
        return ED.edit(x.part, lineOf(x, v, floor === undefined ? x.field.floor : String(floor).trim()));
    }
    $('lPanel').addEventListener('change', (ev) => {
        const d = ev.target.dataset;
        if (d.k) set(d.k, ev.target.type === 'checkbox' ? (ev.target.checked ? '1' : '0') : ev.target.value);
        else if (d.floor) { const x = of(d.floor); if (x && ev.target.value.trim() !== '') set(d.floor, x.field.value, ev.target.value); else panel(); }
        else if (d.slide) { const x = of(d.slide); if (x) set(d.slide, fromSlide(x.field, Number(ev.target.value))); }
    });
    $('lPanel').addEventListener('input', (ev) => { // (the slider under way: the box beside it counts along, written when let go)
        const k = ev.target.dataset.slide, x = k ? of(k) : null;
        if (x) $('lPanel').querySelector(`[data-k="${CSS.escape(k)}"]`).value = fromSlide(x.field, Number(ev.target.value));
    });
    $('lPanel').addEventListener('click', (ev) => {
        const k = ev.target.dataset && ev.target.dataset.back, x = k ? of(k) : null;
        if (x && x.field.approved !== null) set(k, x.field.approved, x.field.approvedFloor);
        else if (x) ED.edit(x.part, ['back', ...x.group.cells, ...(x.group.whole ? [] : [x.field.name])].join('\t')); // (a line only the draft has)
    });
    $('lPanel').addEventListener('keydown', (ev) => { // (the editor's own undo, as on the picture)
        if ((ev.ctrlKey || ev.metaKey) && (ev.key === 'z' || ev.key === 'y')) { ev.preventDefault(); ev.stopPropagation(); ED.undo(ev.key === 'z'); }
    });

    // ---------------------------------------------------------------- the draft in the game (/api/looktry: a held, hidden world)
    const wait = (ms) => new Promise((r) => setTimeout(r, ms));
    async function ask(path, body) {
        const res = await fetch(path, body === undefined ? { cache: 'no-store' } : { method: 'POST', body, cache: 'no-store' });
        const j = await res.json().catch(() => ({ ok: false, error: `the server answered ${res.status}` }));
        if (!j.ok) throw new Error(j.error || 'refused');
        return j;
    }
    function trySay(t) { $('tSaid').textContent = t; $('tTry').disabled = $('tBack').disabled = L.trying || !ED.draft(); }
    async function tryIt(back) {
        if (L.trying || !ED.draft()) return;
        L.trying = true;
        const [save, press] = $('tSave').value.split(' ');
        trySay('Trying it in the game (the first time starts one: about a minute)...');
        try {
            let j = await ask('/api/looktry', `draft ${ED.draft()}\nsave ${save}\n${press ? `press ${press}\n` : ''}size ${$('dSize').value}\n${back ? 'back\n' : ''}`);
            while (j.running) {
                await wait(400);
                j = await ask('/api/looktried');
                if (j.running) $('tSaid').textContent = `Trying it in the game: ${j.seconds} s (the first time starts one: about a minute)...`;
            }
            const url = URL.createObjectURL(await (await fetch('/api/looktryimg', { cache: 'no-store' })).blob());
            await new Promise((ok, no) => { $('tImg').onload = ok; $('tImg').onerror = () => no(new Error('its picture did not load')); $('tImg').src = url; });
            if (L.url) URL.revokeObjectURL(L.url);
            L.url = url; L.tried = j;
            const what = back || !j.parts.length ? 'the approved looks' : `the draft ${j.draft} (${j.parts.join(', ')})`;
            $('tCap').textContent = `In the game, ${$('tSave').selectedOptions[0].text}: ${what}`;
            $('tGame').hidden = false; $('dArea').classList.add('two');
            L.trying = false; trySay(`In the game after ${j.seconds} s: ${what}.`);
        } catch (e) { L.trying = false; trySay(`Not tried: ${e.message}`); }
        window.dispatchEvent(new Event('resize')); // (the outlines over the picture, now narrower)
    }
    $('tTry').addEventListener('click', () => tryIt(false));
    $('tBack').addEventListener('click', () => tryIt(true));
    $('tHide').addEventListener('click', () => { $('tGame').hidden = true; $('dArea').classList.remove('two'); window.dispatchEvent(new Event('resize')); });
    // ---------------------------------------------------------------- the draft made the approved look (/api/looksave): asked once more
    function liveSay(t, asks) {
        L.asks = !!asks;
        $('tAsk').textContent = t;
        $('tLive').textContent = asks ? 'Yes, make it live' : 'Save and make it live';
        $('tLive').disabled = L.saving || !ED.draft();
        $('tNo').hidden = !asks;
    }
    async function live() {
        if (L.saving || !ED.draft()) return;
        const d = ED.draft(), parts = Object.keys(ED.drafted());
        if (!L.asks) {
            if (!parts.length) return liveSay('The draft changes nothing.');
            try {
                const said = [];
                L.older = 0;
                for (const p of parts) { const j = await ED.read(p); said.push(`${p}: ${j.changed.join('; ')}`); L.older += j.older; }
                if (d === ED.draft()) liveSay(`${L.older ? `Careful: ${L.older} of these lines were approved anew after this draft was made, and saving takes that back. ` : ''}This becomes the approved look of the HUD: ${said.join('. ')}. Save it?`, true);
            } catch (e) { liveSay(`Not saved: ${e.message}`); }
            return;
        }
        L.saving = true; liveSay('Saving...');
        try {
            const j = await ask('/api/looksave', `draft ${d}${L.older ? '\nolder' : ''}`);
            L.saving = false; L.live = j;
            $('dDraft').dispatchEvent(new Event('change')); // (the draft is empty now: read and drawn again, its undo steps gone)
            liveSay(`Live: ${j.files.join(', ')}, noted in ${j.record}. Not committed.`);
        } catch (e) { L.saving = false; liveSay(`Not saved: ${e.message}`); }
    }
    $('tLive').addEventListener('click', live);
    $('tNo').addEventListener('click', () => liveSay('Not saved.'));
    window.addEventListener('bench:drafted', () => { if (L.asks) liveSay('The draft changed: press again to see what is saved.'); });
    $('dDraft').addEventListener('change', () => { trySay(''); liveSay(''); });
    trySay(''); liveSay('');

    // ---------------------------------------------------------------- the place's events
    $('lPart').addEventListener('change', () => load());
    $('lFind').addEventListener('input', panel);
    $('lOnly').addEventListener('change', panel);
    $('dDraft').addEventListener('change', () => { L.data = {}; load(); });
    // a look file of the draft written, or read again after a save elsewhere (bench_places.js): its numbers here too
    window.addEventListener('bench:drafted', (ev) => {
        const { part, answer } = ev.detail;
        if (answer && answer.groups) L.data[part] = answer, panel();
        else if (shown().includes(part)) load([part]);
        else { delete L.data[part]; panel(); }
    });
    window.addEventListener('bench:designdrawn', () => {
        const o = window.BENCH_DESIGN.opts();
        if (L.parts.length || !o || !o.parts) return;
        L.parts = o.parts;
        for (const p of L.parts) $('lPart').append(new Option(p, p));
        $('lPart').append(new Option('every look file', '*'));
        load();
    });
    panel();

    // (the hidden-window tests and the pictures: the list's state, a number by its file and name)
    const key = (part, name) => { const d = L.data[part]; if (!d || !d.groups) return ''; for (let g = 0; g < d.groups.length; ++g) for (let i = 0; i < d.groups[g].fields.length; ++i) if ([...d.groups[g].cells, d.groups[g].fields[i].name].join(' ') === name) return `${part}|${g}|${i}`; return ''; };
    window.BENCH_LOOKS = {
        state: () => ({ parts: L.parts, part: $('lPart').value, rows: $('lPanel').querySelectorAll('[data-row]').length, count: $('lCount').textContent, trying: !!L.trying, tried: L.tried || null, trySaid: $('tSaid').textContent,
                        asks: !!L.asks, live: L.live || null, liveSaid: $('tAsk').textContent }),
        show: (part, find = '', only = false) => { $('lPart').value = part; $('lFind').value = find; $('lOnly').checked = only; return load(); },
        field: (part, name) => { const x = of(key(part, name) || '||'); return x ? x.field : null; },
        set: (part, name, v) => set(key(part, name), v),
        box: (part, name) => { const c = $('lPanel').querySelector(`[data-k="${CSS.escape(key(part, name))}"]`); if (!c) return null; c.scrollIntoView({ block: 'center' }); const r = c.getBoundingClientRect(); return { l: r.left, t: r.top, w: r.width, h: r.height }; },
    };
})();
