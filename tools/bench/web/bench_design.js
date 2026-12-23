/* The design bench's window, its Design place (the bench studio's U0, 30 Nov 2026: "first the human view"): the flight HUD
   over a made-up situation, drawn by `flbench core` through the server's /api/arch (the same as `flbench do arch`).
   - the pickers: the situation, the screen, what is behind (black, or a capture of research\experience\bench\backdrops\), what
     the arch shows (at rest, under fire, the shield's break or a battery's supercharge a chosen time before the picture, or the
     HUD without its arch), the equipment look; their choices come from /api/archopts;
   - the arch's knobs: the live constants of reticle_geometry.h (FLV_TUNE_F), changed here for the
     next pictures only (the source is never written from here);
   - a save of any HUD code the server watches draws the picture again by itself, as the workbench does (bench_edit.js: the HUD
     code line, the bench:hot events);
   - Copy as command: `flbench do arch --body-text ...` that draws the same picture with no window.
   Every picture is stamped Not proven (NOT RE-PROVEN: no game gave the state). Every request has its row in
   tools\bench\actions.tsv. Works through window.BENCH (bench.js). */
(function () {
    'use strict';
    const B = window.BENCH;
    if (!B) return;
    const $ = (id) => document.getElementById(id);
    const esc = B.esc;
    const D = { opts: null, loading: false, tunes: {}, zoom: 'fit', busy: false, again: false, gen: 0, hotGen: -1, hotData: -1, stale: false,
                body: '', report: '', error: '', ms: 0, url: '', timer: 0 };

    // ---------------------------------------------------------------- the request's lines
    function body() {
        const L = [`situation ${$('dSit').value}`, `size ${$('dSize').value}`];
        if ($('dBack').value) L.push(`backdrop ${$('dBack').value}`);
        const show = $('dShow').value;
        if (show === 'noarch') L.push('noarch');
        else {
            if (/^(underfire|break|battery)$/.test(show)) L.push(`${show} ${$('dAge').value}`);
            if ($('dLook').value) L.push(`look ${$('dLook').value}`);
            for (const id of Object.keys(D.tunes).sort()) L.push(`tune ${id}=${D.tunes[id]}`);
        }
        if ($('dDraft').value) L.push(`draft ${$('dDraft').value}`);
        return L.join('\n') + '\n';
    }
    function command() {
        return `build\\bench\\flbench.exe do arch --body-text "${body().trimEnd().split('\n').join('`n')}" --out arch.png`;
    }

    // ---------------------------------------------------------------- the picture
    async function draw() {
        if (!D.opts) return;
        if (D.busy) { D.again = true; return; }
        D.busy = true; D.again = false; D.stale = false;
        const ask = body();
        $('dArea').classList.add('busy');
        $('dCap').textContent = 'Drawing...';
        const t0 = performance.now();
        try {
            const res = await fetch('/api/arch', { method: 'POST', body: ask, cache: 'no-store' });
            if (!res.ok) {
                let why = await res.text();
                try { why = JSON.parse(why).error || why; } catch (e) { /* (plain text) */ }
                throw new Error(why);
            }
            const rep = res.headers.get('X-Bench-Report');
            D.report = rep ? decodeURIComponent(rep) : '';
            const blob = await res.blob();
            if (D.url) URL.revokeObjectURL(D.url);
            D.url = URL.createObjectURL(blob); D.blob = blob;
            await new Promise((ok, no) => { const img = $('dImg'); img.onload = ok; img.onerror = () => no(new Error('the picture did not load')); img.src = D.url; });
            D.ms = Math.round(performance.now() - t0); D.body = ask; D.error = ''; D.gen++;
            $('dState').hidden = true;
            // (the places' editor, bench_places.js: the elements' boxes from this report, the other sizes from these lines)
            window.dispatchEvent(new CustomEvent('bench:designdrawn', { detail: { report: D.report, body: ask } }));
        } catch (e) {
            D.error = e.message || String(e);
            const box = $('dState');
            box.className = 'statebox banner'; box.hidden = false;
            box.innerHTML = `<span class="tri" aria-hidden="true"></span> Not drawn: ${esc(D.error)}${D.url ? ' The last picture stays.' : ''}`;
        }
        $('dArea').classList.remove('busy');
        caption();
        D.busy = false;
        if (D.again) draw();
    }
    function later() { clearTimeout(D.timer); D.timer = setTimeout(draw, 200); }
    function shownSize() { return [$('dImg').naturalWidth, $('dImg').naturalHeight]; }
    function caption() {
        const [w, h] = shownSize();
        $('dCap').innerHTML = w ? `<b>${w} × ${h}</b> · drawn in ${(D.ms / 1000).toFixed(1)} s · ${esc(D.body.trimEnd().split('\n').join(' · '))}` : '';
        // (every picture of this place is the bench's own drawing of a made-up state: never Proven)
        $('dStamp').innerHTML = w ? B.Stamp('not_proven') + ' <span class="t3">NOT RE-PROVEN: no game gave this state</span>' : '';
        $('dReport').textContent = D.report || (D.error ? '' : 'Nothing drawn yet.');
        $('dAgeLab').hidden = $('dAge').hidden = !/^(underfire|break|battery)$/.test($('dShow').value);
    }
    function zoom(v) {
        D.zoom = v;
        B.segSet('dZoom', v);
        $('dArea').classList.toggle('one', v === '1');
    }

    // ---------------------------------------------------------------- the knobs
    function knobs() {
        const box = $('dKnobs'), find = $('dKnobFind').value.trim().toLowerCase();
        box.textContent = '';
        let shown = 0;
        for (const [id, name, written] of D.opts.knobs) {
            const words = name.replace(/^k/, '').replace(/([a-z])([A-Z])/g, '$1 $2');
            if (find && !`${id} ${words}`.toLowerCase().includes(find)) continue;
            shown++;
            const changed = id in D.tunes;
            const row = document.createElement('div');
            row.className = 'num' + (changed ? ' changed' : '');
            row.innerHTML = `<span class="name">${esc(words)}<small>${esc(id.replace(/^tune\./, ''))} · written ${esc(written)}</small></span>` +
                `<span class="ctl"><input type="number" step="any" value="${esc(changed ? D.tunes[id] : written)}" aria-label="${esc(words)}"></span>` +
                '<button type="button" class="reset" title="back to the written value">Reset</button>';
            const input = row.querySelector('input');
            input.addEventListener('change', () => {
                const v = input.value.trim();
                if (v === '' || !isFinite(Number(v)) || Number(v) === Number(written)) delete D.tunes[id]; else D.tunes[id] = v;
                row.classList.toggle('changed', id in D.tunes);
                count(); later();
            });
            row.querySelector('.reset').addEventListener('click', () => { delete D.tunes[id]; knobs(); count(); later(); });
            box.append(row);
        }
        count(shown);
    }
    function count(shown) {
        const n = Object.keys(D.tunes).length;
        $('dKnobCount').textContent = `${D.opts.knobs.length}${n ? `, ${n} changed` : ''}${shown !== undefined && shown !== D.opts.knobs.length ? `, ${shown} shown` : ''}`;
    }

    // ---------------------------------------------------------------- opening the place
    async function open() {
        if (D.opts || D.loading) { if (D.stale || !D.gen) draw(); return; }
        D.loading = true;
        try {
            const o = await (await fetch('/api/archopts', { cache: 'no-store' })).json();
            if (!o.ok) throw new Error(o.error);
            D.opts = o;
        } catch (e) {
            D.loading = false;
            const box = $('dState'); box.className = 'statebox banner'; box.hidden = false;
            box.textContent = `The arch's choices did not load: ${e.message || e}`;
            return;
        }
        // (the docked pages, windows and menus are whole models as the flights are: their files' names begin with dock_ or menu_)
        const group = (label) => { const g = document.createElement('optgroup'); g.label = label; $('dSit').append(g); return g; };
        const flight = group('In flight'), pages = group('Docked pages, windows and menus');
        for (const [n, what] of D.opts.situations) { const o = new Option(n.replace(/_/g, ' '), n); o.title = what; (/^(dock|menu)_/.test(n) ? pages : flight).append(o); }
        for (const s of ['1280x800', ...D.opts.sizes.map((x) => x[0]).filter((x) => x !== '1280x800')]) $('dSize').append(new Option(s.replace('x', ' × '), s));
        for (const [v, w] of [['rest', 'the arch at rest'], ['underfire', 'the shield under fire'], ['break', 'the shield’s break'], ['battery', 'a battery’s supercharge'], ['noarch', 'the HUD without its arch']]) $('dShow').append(new Option(w, v));
        for (const [l, fx, about] of D.opts.looks || []) { const o = new Option(`${l}: ${fx}`, l); o.title = about; $('dLook').append(o); }
        for (const f of D.opts.backdrops || []) { const o = new Option(`the capture ${f.split('\\').pop()}`, f); o.title = f; $('dBack').append(o); }
        for (const n of D.opts.drafts || []) { const o = new Option(`the draft ${n}`, n); o.title = `tools\\bench\\drafts\\${n}\\ over the shipped looks`; $('dDraft').append(o); }
        $('dSit').value = 'fight';
        for (const id of ['dSit', 'dSize', 'dBack', 'dShow', 'dAge', 'dLook', 'dDraft']) $(id).style.width = 'auto'; // (sized to their choices, not to the empty list at start)
        const h = new URLSearchParams(location.hash.slice(1)); // (#place=design&arch=<the lines, URI-encoded>: a link's view)
        if (h.get('arch')) apply(h.get('arch'));
        knobs(); caption();
        D.loading = false;
        draw();
    }
    // a link's or a test's lines (situation, size, underfire / break / battery, look, backdrop, tune, noarch) into the pickers
    function apply(text) {
        D.tunes = {};
        $('dShow').value = 'rest'; $('dLook').value = ''; $('dBack').value = ''; $('dDraft').value = '';
        for (const line of String(text).split('\n')) {
            const [k, ...r] = line.trim().split(' '), v = r.join(' ');
            if (k === 'situation') $('dSit').value = v;
            else if (k === 'size') { if (![...$('dSize').options].some((o) => o.value === v)) $('dSize').append(new Option(v.replace('x', ' × '), v)); $('dSize').value = v; }
            else if (k === 'underfire' || k === 'break' || k === 'battery') { $('dShow').value = k; if (![...$('dAge').options].some((o) => o.value === v)) $('dAge').append(new Option(`${v} s`, v)); $('dAge').value = v; }
            else if (k === 'noarch') $('dShow').value = 'noarch';
            else if (k === 'look') $('dLook').value = v.toUpperCase();
            else if (k === 'backdrop') { if (![...$('dBack').options].some((o) => o.value === v)) $('dBack').append(new Option(`the capture ${v.split('\\').pop()}`, v)); $('dBack').value = v; }
            else if (k === 'tune' && v.includes('=')) D.tunes[v.slice(0, v.indexOf('='))] = v.slice(v.indexOf('=') + 1);
            else if (k === 'draft') { if (![...$('dDraft').options].some((o) => o.value === v)) $('dDraft').append(new Option(`the draft ${v}`, v)); $('dDraft').value = v; }
        }
        if (D.opts) knobs();
    }
    for (const id of ['dSit', 'dSize', 'dBack', 'dShow', 'dAge', 'dLook', 'dDraft']) $(id).addEventListener('change', () => { caption(); draw(); });
    $('dKnobFind').addEventListener('input', knobs);
    $('dReset').addEventListener('click', () => { D.tunes = {}; knobs(); draw(); });
    $('dAgain').addEventListener('click', draw);
    $('dCopy').addEventListener('click', async () => {
        const text = command();
        try { await navigator.clipboard.writeText(text); $('status').textContent = `Command copied: ${text}`; }
        catch (e) { $('status').textContent = `The command (copy it by hand): ${text}`; }
    });
    for (const b of $('dZoom').querySelectorAll('button')) b.addEventListener('click', () => zoom(b.dataset.v));

    // a save of the HUD code, a look or a draft (the server's watcher, bench_edit.js polls it): drawn again now, or when the place
    // is opened; a refused draft keeps the last good picture, its line said over it (draw)
    window.addEventListener('bench:hot', (e) => {
        const h = e.detail || {};
        const code = D.hotGen >= 0 && h.gen !== D.hotGen && h.state === 'ready', data = D.hotData >= 0 && h.data !== D.hotData;
        if (code || data) {
            if (B.S.place === 'design') draw(); else D.stale = true;
        }
        if (h.state === 'ready' || D.hotGen < 0) D.hotGen = h.gen;
        D.hotData = h.data;
    });
    window.addEventListener('bench:place', (e) => { if (e.detail === 'design') open(); });
    // (#place=design: opened at once, while the workbench loads behind it)
    if (new URLSearchParams(location.hash.slice(1)).get('place') === 'design') B.place('design');

    // (the hidden-window test, tests\game\bench_parity.ps1 -Window: the view's state, and a way to set the pickers)
    window.BENCH_DESIGN = {
        state: () => ({ open: !!D.opts, busy: D.busy || D.again, gen: D.gen, body: D.body, error: D.error, report: D.report, ms: D.ms,
                        w: shownSize()[0], h: shownSize()[1], stamp: [...document.querySelectorAll('#dStamp [data-stamp]')].map((s) => s.dataset.stamp).join(','),
                        knobs: D.opts ? D.opts.knobs.length : 0, command: D.opts ? command() : '' }),
        opts: () => D.opts, // (/api/archopts' answer, none before the place opened)
        apply: (text) => { apply(text); caption(); draw(); return true; },
        redraw: () => draw(), // (the places' writer, bench_places.js: the draft written, its picture now - the server's watch may be off)
        // (the picture's bytes as the server sent them: from the kept blob - the page's rules let it fetch only its own server)
        png: async () => { if (!D.blob) return ''; const b = await D.blob.arrayBuffer(); let s = ''; const u = new Uint8Array(b); for (let i = 0; i < u.length; i += 0x8000) s += String.fromCharCode.apply(null, u.subarray(i, i + 0x8000)); return btoa(s); },
        link: () => `${location.origin}/#place=design&arch=${encodeURIComponent(D.body || body())}`,
    };
})();
