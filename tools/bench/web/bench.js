/* The HUD Bench's window (bench.html; the design audit 344_, units 1 and 2 built in 346_): asks the bench program
   (`flbench serve`, the same machine) for the moments, a record's settings, the layout numbers, and for a draw whenever a
   choice changes: the moment unchanged (Before) and with the changes, drawn here with the replayer's renderer (gl.js) and
   the program's atlas. Three areas: the library (left), the picture with its sentence and view line (middle), what about
   it (right: the verdict, the tabs Findings / Change / State, the magnifier). A trust stamp is drawn only by Stamp() from
   the names the program serves (tools\bench\names.json), always with its word. A ping every 3 s tells the program the
   window is still open; closing it says goodbye (the program ends then, or 15 s after the last ping). */
(function () {
    'use strict';
    // every request of this window that writes or starts something is a POST, and the program takes one only with the key it put
    // into this page (serve.cpp Serve). Refused: the program was started again under the open window (a new build), the page
    // read anew holds its new key
    const request = window.fetch.bind(window), keyIn = (d) => d.querySelector('meta[name="bench-key"]').content;
    let benchKey = keyIn(document);
    window.fetch = async (url, o) => {
        if (!o || o.method !== 'POST') return request(url, o);
        const send = () => request(url, { ...o, headers: { ...o.headers, 'X-Bench-Key': benchKey } });
        const r = await send();
        if (r.status !== 403) return r;
        benchKey = keyIn(new DOMParser().parseFromString(await (await request('/', { cache: 'no-store' })).text(), 'text/html'));
        return send();
    };
    const $ = (id) => document.getElementById(id);
    const S = {
        records: [], groups: {}, run: '', key: '', input: 'pad', screen: '1280x800',
        settings: [], base: {}, set: {},          // the record's settings, their recorded values, the changes (name -> value)
        layout: [], layBase: {}, lay: {},         // the layout numbers, their values, the changes
        seq: 0, atlasGen: -1, last: null,
        fields: [], fieldSet: {}, gens: [], gensOn: [], shapes: [], // any state (B5): the record's fields, the changes, the generators
        scenes: [], page: null, pageRes: null,                     // the pages: the scene library, the scene shown
        names: null, about: null, variants: [],
        // the picture area (344_ 2.2): the view, its choices, the zoom, what is behind the HUD and around the picture
        mode: 'one', one: 'B', cmp: 'side', flipShows: 'A', partner: 'before', exact: false, zoom: 'fit',
        behind: '000000', around: 1, history: [], libFilter: 'all', expand: {}, lensZ: 2, lensHold: null,
    };
    const views = {};
    for (const k of ['A', 'B']) {
        const fig = $('view' + k);
        views[k] = { fig, gl: fig.querySelector('canvas.gl'), ov: fig.querySelector('canvas.ov'), r: null };
        try { views[k].r = new FLGL.Renderer(views[k].gl); } catch (e) { say(`This window cannot draw: ${e.message || e}`); }
    }
    let sizeR = null;
    try { sizeR = new FLGL.Renderer($('sizeGl')); } catch (e) { /* (All sizes says it) */ }
    const enabled = { passes: { under: true, over: true }, layers: {} };
    FLDL.LAYERS.forEach((l) => { enabled.layers[l] = true; });

    function say(text) { $('report').innerHTML = `<div class="err">${esc(text)}</div>`; }
    function esc(s) { return String(s).replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c])); }
    async function get(url) { const r = await fetch(url); if (!r.ok) throw new Error(`${url}: ${r.status}`); return r; }
    const num = (n) => Number(n).toLocaleString('en-GB');
    const sizeWords = (s) => s.replace('x', ' × ');

    // ---------------------------------------------------------------- the words and the trust stamp (344_ 2.7)
    // Three stamps, each always with its word; any other key is refused (no square without its word).
    const STAMP_CLASS = { proven: 'proven', not_proven: 'notproven', preview: 'preview' };
    function Stamp(key, who) {
        const s = S.names && S.names.stamps && S.names.stamps[key];
        if (!s || !s.word || !STAMP_CLASS[key]) throw new Error(`no trust stamp "${key}" (names.json holds proven, not_proven, preview)`);
        return `<span class="st ${STAMP_CLASS[key]}" title="${esc(s.means)}" data-stamp="${key}">${who ? `<span class="who">${esc(who)}</span>` : ''}<i aria-hidden="true"></i>${esc(s.word)}</span>`;
    }
    function verdictKind(v) {
        v = String(v || '');
        return /^EQUAL/.test(v) ? 'equal' : /^not compared/i.test(v) ? 'notcompared' : /^PARTIAL/.test(v) ? 'partial' : 'differs';
    }
    function changeCount() { return Object.keys(S.set).length + Object.keys(S.lay).length + Object.keys(S.fieldSet).length + S.gensOn.length; }

    // ---------------------------------------------------------------- theme, settings, keys (the top line)
    const prefs = (() => { try { return JSON.parse(localStorage.getItem('hudbench.prefs') || '{}'); } catch (e) { return {}; } })();
    const savePrefs = () => { try { localStorage.setItem('hudbench.prefs', JSON.stringify(prefs)); } catch (e) { /* (a private window) */ } };
    const darkQ = window.matchMedia('(prefers-color-scheme: dark)');
    function applyTheme() {
        const t = prefs.theme || 'system';
        const light = t === 'light' || (t === 'system' && !darkQ.matches);
        document.documentElement.classList.toggle('light', light);
        $('themeSel').value = t;
        listAround();
        if (S.last) render();
    }
    darkQ.addEventListener('change', applyTheme);
    $('themeSel').addEventListener('change', () => { prefs.theme = $('themeSel').value; savePrefs(); applyTheme(); });
    // the single-letter keys (344_ 2.5; WCAG 2.1.4): only while the picture area has the focus, a switch turns them all off (here
    // and in Settings), and each can be changed to another letter or digit (prefs.keymap: action -> the key pressed for it)
    const LETTERS = [['1', 'with your change'], ['2', 'before (in Compare: the other one)'], ['f', 'flip'], ['s', 'side by side'], ['x', 'slider'], ['d', 'only what differs'],
        ['g', 'all sizes'], ['e', 'exact picture'], ['h', 'handles'], ['n', 'next finding or place that differs (Shift: previous)']];
    prefs.keymap = prefs.keymap || {};
    const keyOf = (a) => prefs.keymap[a] || a;
    function actionOf(key) {
        for (const [a] of LETTERS) if (keyOf(a) === key) return a;
        return LETTERS.some(([a]) => a === key) ? '' : key; // (a letter given to another action no longer does its own)
    }
    const KEYS = [
        ['Anywhere', [['Ctrl K', 'find or do anything'], ['/', 'find a moment'], ['?', 'this sheet'], ['F6', 'next area (Shift: the one before)'], ['Tab', 'the next control (only ever focus)'], ['Esc', 'close, let go, back'], ['Ctrl Z', 'undo one change'], ['Ctrl S', 'save as a variant'], ['Ctrl Enter', 'Keep...']]],
        ['Sequence (picture area)', [['Space', 'play / pause'], ['Left / Right', 'one frame (Shift: 10)'], ['Home / End', 'first / last frame']]],
        ['Handles on, a part picked', [['Arrows', 'move the part (Shift: 10 px), only while "Moving" shows'], ['Alt Arrows', 'move its bottom / right edge'], ['Esc', 'let go']]],
        ['Review', [['J / K', 'the next / the previous run'], ['Enter', 'open the run picked']]],
    ];
    function listKeys() {
        $('letterKeys').checked = prefs.letters !== false;
        const off = prefs.letters === false;
        $('keysPop').innerHTML = '<h4>Picture area <span class="t3">(single keys)</span></h4>' +
            `<div class="kv"><label for="letterKeys2">Single-letter keys</label><input type="checkbox" id="letterKeys2"${off ? '' : ' checked'}></div>` +
            `<table class="letters${off ? ' off' : ''}">${LETTERS.map(([a, w]) => `<tr><td><button type="button" class="keycap" data-a="${a}" title="change the key for ${esc(w)}" aria-label="the key for ${esc(w)}: ${esc(keyOf(a).toUpperCase())}; press to change">${esc(keyOf(a).toUpperCase())}</button></td><td>${esc(w)}</td></tr>`).join('')}</table>` +
            (Object.keys(prefs.keymap).length ? '<button type="button" class="btn small quiet" id="keysReset">Put every key back</button>' : '') +
            KEYS.map(([where, ks]) => `<h4>${esc(where)}</h4><table>${ks.map(([k, w]) => `<tr><td><kbd>${esc(k)}</kbd></td><td>${esc(w)}</td></tr>`).join('')}</table>`).join('');
        $('letterKeys2').addEventListener('change', () => { prefs.letters = $('letterKeys2').checked; savePrefs(); listKeys(); $('letterKeys2').focus(); });
        if ($('keysReset')) $('keysReset').addEventListener('click', () => { prefs.keymap = {}; savePrefs(); listKeys(); });
        for (const b of $('keysPop').querySelectorAll('.keycap')) b.addEventListener('click', () => {
            b.textContent = 'press a key'; b.classList.add('wait');
            const take = (e) => {
                e.preventDefault(); e.stopImmediatePropagation();
                document.removeEventListener('keydown', take, true);
                const k = e.key.toLowerCase();
                if (/^[a-z0-9]$/.test(k)) {
                    const mine = b.dataset.a, had = keyOf(mine);
                    for (const [a] of LETTERS) if (a !== mine && keyOf(a) === k) prefs.keymap[a] = had; // (the key's other action takes this one's: a swap)
                    prefs.keymap[mine] = k;
                    for (const [a] of LETTERS) if (prefs.keymap[a] === a) delete prefs.keymap[a];
                    savePrefs();
                }
                listKeys();
                const again = $('keysPop').querySelector(`.keycap[data-a="${b.dataset.a}"]`); if (again) again.focus();
            };
            document.addEventListener('keydown', take, true);
        });
    }
    listKeys();
    $('letterKeys').addEventListener('change', () => { prefs.letters = $('letterKeys').checked; savePrefs(); listKeys(); });
    function pop(which) {
        for (const [b, p] of [['keysBtn', 'keysPop'], ['settingsBtn', 'settingsPop']]) {
            const open = p === which && $(p).hidden;
            $(p).hidden = !open; $(b).setAttribute('aria-expanded', String(open));
        }
    }
    $('keysBtn').addEventListener('click', () => pop('keysPop'));
    $('settingsBtn').addEventListener('click', () => pop('settingsPop'));
    document.addEventListener('pointerdown', (e) => { if (!e.target.closest('.pop, #keysBtn, #settingsBtn')) pop(''); });

    // ---------------------------------------------------------------- the two places
    function place(p) {
        for (const b of document.querySelectorAll('.place')) { const on = b.dataset.place === p; b.classList.toggle('on', on); if (on) b.setAttribute('aria-current', 'page'); else b.removeAttribute('aria-current'); }
        $('work').hidden = p !== 'work';
        $('review').hidden = p !== 'review';
        $('design').hidden = p !== 'design'; // (bench_design.js: the arch over a made-up situation)
        $('live').hidden = p !== 'live'; // (bench_live.js: HUD 2's model from a save, live, or a made-up case)
        $('rules').hidden = p !== 'rules'; // (bench_rules.js: the game-rule rows on a held hidden copy)
        $('games').hidden = p !== 'games'; // (the game picker: no tab of its own, reached from the sentence)
        S.place = p;
        if (p === 'work') layout();
        window.dispatchEvent(new CustomEvent('bench:place', { detail: p })); // (bench_more.js: Review's list)
    }
    for (const b of document.querySelectorAll('.place')) b.addEventListener('click', () => place(b.dataset.place));

    // ---------------------------------------------------------------- the moments, in plain words
    const WORDS = { ap: 'autopilot', apwait: 'autopilot waiting', alertlist: 'alert list', hud: 'HUD', kbm: 'keyboard and mouse',
        nav: 'nav', cruise: 'cruising', combat: 'fight', dock: 'docking', docked: 'docked', live: 'live', second: 'second', target: 'target' };
    function plain(name) {
        return name.split('_').map((w) => WORDS[w] || w).join(' ').replace(/^./, (c) => c.toUpperCase());
    }
    function splitInput(state) {
        const m = /^(pad|kbm)_(.*)$/.exec(state);
        if (m) return { input: m[1], base: m[2] };
        const p = /^(.*?)_?(pad|kbm)$/.exec(state);
        if (p && p[1]) return { input: p[2], base: p[1] };
        return { input: 'pad', base: state };
    }
    function when(t) { return t ? new Date(t * 1000).toLocaleString('en-GB', { day: 'numeric', month: 'short', hour: '2-digit', minute: '2-digit' }) : ''; }
    async function loadRecords() {
        S.records = await (await get('/api/records')).json();
        // runs newest first; in a run one entry per state and frame: its pad / keyboard forms at each size, how crowded
        const runs = {};
        for (const r of S.records) {
            if (r.frame >= 2) continue; // (a clip's later frames: under the sequences, played on the time strip)
            const run = runs[r.run] || (runs[r.run] = { name: r.run, time: r.runTime, entries: {} });
            const { input, base } = splitInput(r.state);
            const key = base + (r.frame ? ` (frame ${r.frame + 1})` : '');
            const e = run.entries[key] || (run.entries[key] = { key, base, frame: r.frame, crowd: 0, forms: {} });
            (e.forms[input] || (e.forms[input] = {}))[r.size] = r.rel;
            e.crowd = Math.max(e.crowd, r.crowd);
        }
        S.groups = runs;
        // (full recordings, 10 states or more, before the small check runs; each newest first)
        const full = (r) => (Object.keys(r.entries).length >= 10 ? 1 : 0);
        const order = Object.values(runs).sort((a, b) => full(b) - full(a) || b.time - a.time || a.name.localeCompare(b.name));
        const sel = $('run');
        sel.textContent = '';
        for (const run of order) {
            const o = document.createElement('option');
            o.value = run.name;
            o.textContent = `Recording ${run.name.replace(/_/g, ' ')}${run.time ? ', ' + when(run.time) : ''}`;
            sel.append(o);
        }
        if (!order.length) { say('No moments found under research\\experience\\bench\\record or tests\\unit\\bench.'); return; }
        S.run = order[0].name;
        sel.value = S.run;
        listStates();
    }
    function listStates() {
        const run = S.groups[S.run];
        if (!run) return;
        const entries = Object.values(run.entries).sort((a, b) => b.crowd - a.crowd || a.key.localeCompare(b.key));
        if (!S.key || !run.entries[S.key]) { S.key = entries[0].key; listLib(); pickRecord(); return; }
        listLib();
    }
    $('run').addEventListener('change', () => { S.run = $('run').value; S.key = ''; listStates(); });

    // the library: moments (recorded states, page scenes) and sequences, by where the player is; a search; a filter
    function libRow(box, o) {
        const b = document.createElement('button');
        b.type = 'button';
        b.className = 'lrow' + (o.on ? ' on' : '');
        b.title = o.title || '';
        b.innerHTML = `<span class="ic${o.seq ? ' seq' : ''}" aria-hidden="true"></span><span class="nm">${esc(o.name)}</span>${o.meta || ''}`;
        b.addEventListener('click', () => { o.click(); $('pictureArea').focus({ preventScroll: true }); });
        box.append(b);
        return b;
    }
    function moreRow(box, group, n) {
        const b = document.createElement('button');
        b.type = 'button'; b.className = 'lrow more'; b.textContent = `${n} more`;
        b.addEventListener('click', () => { S.expand[group] = true; listLib(); });
        box.append(b);
    }
    const SHOWN = 12;
    function listLib() {
        const q = $('libFind').value.trim().toLowerCase(), f = S.libFilter;
        const match = (t) => !q || t.toLowerCase().includes(q);
        const fill = (box, group, items) => {
            box.textContent = '';
            const list = items.filter((o) => match(o.name));
            const cap = q || S.expand[group] ? list.length : SHOWN;
            list.slice(0, cap).forEach((o) => libRow(box, o));
            if (list.length > cap) moreRow(box, group, list.length - cap);
            return list.length;
        };
        // in space: the recording's moments, then the sequences
        const run = S.groups[S.run];
        const entries = run ? Object.values(run.entries).sort((a, b) => b.crowd - a.crowd || a.key.localeCompare(b.key)) : [];
        const moments = f === 'seqs' || f === 'new' ? [] : entries.map((e) => ({
            name: plain(e.base) + (e.frame ? `, frame ${e.frame + 1}` : ''), on: !Q.cur && !S.page && e.key === S.key,
            title: `${Object.keys(e.forms).map((x) => (x === 'pad' ? 'pad' : 'keyboard and mouse')).join(' and ')}; recorded at ${[...new Set(Object.values(e.forms).flatMap((m) => Object.keys(m)))].join(', ')}`,
            click: () => { leaveSeq(); leavePage(); S.key = e.key; listLib(); pickRecord(); },
        }));
        const isNew = (s) => (s.result ? s.result.findings : s.kind === 'watch' && s.findings);
        const space = Q.list.filter((s) => s.kind !== 'watch');
        const seqs = f === 'moments' ? [] : space.filter((s) => f !== 'new' || isNew(s)).map((s) => seqItem(s));
        const nm = fill($('states'), 'states', moments), ns = fill($('seqs'), 'seqs', seqs);
        $('spaceCount').textContent = `${entries.length} moments · ${space.length} sequences`;
        // on a base: the watcher's and the engine's runs (watch_view.h), one run at a time: its transitions as sequences
        const wr = $('watchRun').value;
        const watched = Q.list.filter((s) => s.kind === 'watch' && s.run === wr);
        const ws = f === 'moments' ? [] : watched.filter((s) => f !== 'new' || isNew(s)).map((s) => seqItem(s));
        fill($('watchSeqs'), 'watchSeqs', ws);
        if (!nm && !ns && (q || f !== 'all')) $('states').innerHTML = `<div class="lrow more">${f === 'new' ? 'No new findings.' : 'No match.'}</div>`;
        // on a base / Neural Net: the page scenes of the walk chosen, in the sentence's input form
        for (const [sel, box, count, nn] of [['pageRun', 'pages', 'baseCount', false], ['nnRun', 'nnPages', 'nnCount', true]]) {
            const g = $(sel).value;
            const all = S.scenes.filter((s) => s.nn === nn);
            const inWalk = all.filter((s) => s.group === g && (!s.form || s.form === S.input));
            const items = f === 'seqs' || f === 'new' ? [] : inWalk.map((s) => ({ name: plain(s.name), on: S.page === s.rel, click: () => showPage(s) }));
            fill($(box), box, items);
            $(count).textContent = `${inWalk.length} moments` + (nn ? '' : ` · ${watched.filter((s) => s.name !== '*').length} sequences`);
            $(sel).closest('.recsel').hidden = !all.length || ((f === 'seqs' || f === 'new') && !q);
            $(sel).closest('.group').hidden = (!all.length || ((f === 'seqs' || f === 'new') && !q)) && (nn || !Q.list.some((s) => s.kind === 'watch'));
        }
        // a search that finds nothing anywhere (344_ 2.6): the picture area says so with the nearest name (bench_more.js)
        if (window.BENCH_CLASSIC) window.BENCH_CLASSIC.list(); // (the game's own HUD's rows, filtered by the same search)
        const any = q && [...document.querySelectorAll('.libscroll .lrow:not(.more)')].length;
        if (q !== S.lastQ) {
            S.lastQ = q;
            const names = q && !any ? [...new Set(S.records.map((r) => plain(splitInput(r.state).base))), ...Q.list.map((s) => seqItem(s).name), ...S.scenes.map((s) => plain(s.name))] : [];
            const also = q && !any && (S.settings.some((s) => s.name.toLowerCase().includes(q) || String(s.label || '').toLowerCase().includes(q)) || S.layout.some(([n]) => n.toLowerCase().includes(q) || layoutWords(n).toLowerCase().includes(q)));
            window.dispatchEvent(new CustomEvent('bench:search', { detail: { q: $('libFind').value.trim(), none: !!q && !any, names, also } }));
        }
    }
    // a watcher's transition in the window's words (names.json "transitions"): "open_jobs" -> "Opening the job board"
    function transitionWords(tag) {
        if (tag === '*') return 'The whole walk';
        const T = (S.names && S.names.transitions) || {};
        const m = /^([a-z]+)_(.+)$/.exec(tag);
        const v = m && T.verbs && T.verbs[m[1]], w = m && T.what && T.what[m[2]];
        return v ? `${v} ${w || m[2].replace(/_/g, ' ')}` : tag.replace(/_/g, ' ');
    }
    function listWatchRuns() {
        const runs = [...new Map(Q.list.filter((s) => s.kind === 'watch').map((s) => [s.run, s])).values()].sort((a, b) => b.time - a.time || a.run.localeCompare(b.run));
        const sel = $('watchRun'), was = sel.value;
        sel.textContent = '';
        for (const r of runs) {
            const total = Q.list.find((s) => s.run === r.run && s.name === '*');
            sel.append(new Option(`${r.engine ? 'Engine walk' : 'Watched walk'} ${r.run.split('\\').slice(-2).join(' ').replace(/_/g, ' ')}${total ? `, ${total.findings} found` : ''}`, r.run));
        }
        sel.value = runs.some((r) => r.run === was) ? was : runs.length ? runs[0].run : '';
        sel.closest('.recsel').hidden = !runs.length;
    }
    $('watchRun').addEventListener('change', () => listLib());
    function seqItem(s) {
        if (s.kind === 'watch') {
            const n = s.result ? s.result.findings : s.findings;
            return { name: transitionWords(s.name), seq: true, on: Q.cur && Q.cur.rel === s.rel, click: () => runSeq(s),
                meta: n ? `<span class="m new"><span class="tri"></span> ${n}</span>` : '<span class="m">clean</span>',
                title: `${s.engine ? 'played by the game\'s engine' : 'recorded in a background game'}, ${num(s.frames)} frames; ${s.run.replace(/\\/g, ' / ')}` };
        }
        const r = s.result;
        const meta = !r ? (s.kind === 'clip' ? `<span class="m">${esc((s.run || '').split('\\')[0].replace(/_/g, ' '))}</span>` : '') : r.findings ? `<span class="m new"><span class="tri"></span> ${r.findings}</span>` : r.exit === 0 ? '<span class="m">clean</span>' : `<span class="m">${esc(r.word)}</span>`;
        const kept = /\\kept$/.test(s.run || '') || /_kept$/.test(s.name.replace(/_\d+x\d+$/, ''));
        const name = s.kind === 'timeline' ? (s.about || s.name) : plain(s.name.replace(/_\d+x\d+$/, '').replace(/_kept$/, '')) + (kept ? ', last seconds kept' : '');
        return { name, seq: true, on: Q.cur && Q.cur.rel === s.rel, meta, click: () => runSeq(s),
            title: s.kind === 'timeline' ? `scripted by the bench${s.subject === 'reticle' ? ' (the reticle\'s facts)' : ''}` : `recorded in a game, ${s.frames} frames; ${(s.run || '').replace(/\\/g, ' / ')}` };
    }
    $('libFind').addEventListener('input', listLib);
    for (const b of $('libFilter').querySelectorAll('button')) b.addEventListener('click', () => {
        S.libFilter = b.dataset.f;
        for (const x of $('libFilter').querySelectorAll('button')) { x.classList.toggle('on', x === b); x.setAttribute('aria-checked', String(x === b)); }
        listLib();
    });

    // the record of the entry for the input and screen chosen (the recording of that size when there is one)
    function current() {
        const e = S.groups[S.run] && S.groups[S.run].entries[S.key];
        if (!e) return null;
        const input = e.forms[S.input] ? S.input : Object.keys(e.forms)[0];
        const sizes = e.forms[input];
        if (!S.screenChosen) S.screen = sizes['1280x800'] ? '1280x800' : Object.keys(sizes)[0]; // (the recorded size until one is picked)
        const rel = sizes[S.screen] || sizes['1280x800'] || Object.values(sizes)[0];
        const recorded = Object.keys(sizes).find((s) => sizes[s] === rel);
        return { e, input, rel, recorded };
    }
    async function pickRecord() {
        const c = current();
        if (!c) return;
        for (const o of $('input').options) o.disabled = !c.e.forms[o.value];
        S.input = c.input;
        try {
            S.settings = await (await get('/api/settings?rec=' + encodeURIComponent(c.rel))).json();
        } catch (e) { say(`The moment's settings did not load: ${e.message}`); return; }
        S.base = {};
        for (const s of S.settings) S.base[s.name] = s.value;
        for (const n of Object.keys(S.set)) if (!(n in S.base)) delete S.set[n]; // (a change this record cannot take)
        try {
            S.fields = await (await get('/api/fields?rec=' + encodeURIComponent(c.rel))).json();
        } catch (e) { S.fields = []; say(`The moment's fields did not load: ${e.message}`); }
        const have = new Set(S.fields.map((f) => f[0]));
        for (const n of Object.keys(S.fieldSet)) if (!have.has(n)) delete S.fieldSet[n];
        listSettings();
        listFields();
        listScreens(c);
        syncTop();
        draw();
    }

    // ---------------------------------------------------------------- the sentence (344_ 2.2): each choice carries its article
    function syncTop() {
        const v = (n) => (n in S.set ? S.set[n] : S.base[n]);
        const hs = String(v('hud_scale'));
        if (![...$('hudsize').options].some((o) => o.value === hs) && hs !== 'undefined') $('hudsize').append(new Option(`${hs} %`, hs));
        $('hudsize').value = hs;
        $('preset').value = String(v('hud_preset'));
        $('screen').value = S.screen;
        $('input').value = S.input;
        $('behind').value = S.behind;
        const inSeqOrPage = !!(Q.cur || S.page);
        for (const id of ['hudsize', 'preset', 'screen']) $(id).disabled = inSeqOrPage;
        for (const s of document.querySelectorAll('select.pick')) fitSelect(s);
    }
    // a choice in the sentence is as wide as its chosen words (a select is otherwise as wide as its longest option)
    function fitSelect(sel) {
        const g = fitSelect.g || (fitSelect.g = document.createElement('canvas').getContext('2d'));
        const cs = getComputedStyle(sel);
        g.font = `${cs.fontWeight} ${cs.fontSize} ${cs.fontFamily}`;
        const t = sel.selectedOptions[0] ? sel.selectedOptions[0].textContent : '';
        sel.style.width = Math.ceil(g.measureText(t).width + 34) + 'px';
    }
    document.addEventListener('change', (e) => { if (e.target.matches && e.target.matches('select.pick')) fitSelect(e.target); });
    function snapshot() {
        const st = JSON.stringify({ set: S.set, lay: S.lay, fieldSet: S.fieldSet, gensOn: S.gensOn });
        if (S.history[S.history.length - 1] !== st) S.history.push(st);
        if (S.history.length > 200) S.history.shift();
    }
    function undoOne() {
        const now = JSON.stringify({ set: S.set, lay: S.lay, fieldSet: S.fieldSet, gensOn: S.gensOn });
        while (S.history.length && S.history[S.history.length - 1] === now) S.history.pop();
        const st = S.history.pop();
        if (!st) return;
        const o = JSON.parse(st);
        S.set = o.set; S.lay = o.lay; S.fieldSet = o.fieldSet; S.gensOn = o.gensOn;
        syncGens(); listSettings(); listLayout(); listFields(); syncTop(); draw();
    }
    function setSetting(name, value) {
        snapshot();
        if (String(value) === String(S.base[name])) delete S.set[name]; else S.set[name] = String(value);
        listSettings(); syncTop(); draw();
    }
    $('hudsize').addEventListener('change', () => setSetting('hud_scale', $('hudsize').value));
    $('preset').addEventListener('change', () => setSetting('hud_preset', $('preset').value));
    $('input').addEventListener('change', () => { S.input = $('input').value; if (S.page || Q.cur) listLib(); else pickRecord(); });
    $('screen').addEventListener('change', () => { S.screen = $('screen').value; S.screenChosen = true; pickRecord(); });
    $('behind').addEventListener('change', () => { S.behind = $('behind').value; render(); });
    // the screen sizes: the recorded ones (drawn exactly) and the 8 shapes the sweep holds (4:3, 16:9, 16:10, 21:9, 4K, 32:9)
    function screenList(c) {
        const recorded = Object.keys(c.e.forms[c.input] || {});
        const all = [...recorded.map((s) => [s, 'recorded']), ...S.shapes.filter(([s]) => !recorded.includes(s))];
        if (!all.some(([s]) => s === S.screen)) all.push([S.screen, '']);
        return all;
    }
    function listScreens(c) {
        const sel = $('screen');
        sel.textContent = '';
        for (const [s, word] of screenList(c)) sel.append(new Option(`a ${sizeWords(s)} screen${word ? ' (' + word + ')' : ''}`, s));
        sel.value = S.screen;
    }

    // ---------------------------------------------------------------- any state (audit 321_ B5): generators and every field
    async function loadGens() {
        const g = await (await get('/api/gens')).json();
        S.gens = g.gens; S.shapes = g.shapes; S.texts = g.texts;
        const box = $('gens');
        box.textContent = '';
        for (const [name, about] of S.gens) {
            const b = document.createElement('button'); b.type = 'button'; b.title = about;
            b.textContent = name.replace(/_/g, ' ');
            b.dataset.gen = name;
            b.className = S.gensOn.includes(name) ? 'on' : '';
            b.addEventListener('click', () => {
                snapshot();
                S.gensOn = S.gensOn.includes(name) ? S.gensOn.filter((n) => n !== name) : [...S.gensOn, name];
                syncGens(); listFields(); draw();
            });
            box.append(b);
        }
    }
    function syncGens() { for (const b of $('gens').querySelectorAll('button')) { const on = S.gensOn.includes(b.dataset.gen); b.className = on ? 'on' : ''; b.setAttribute('aria-pressed', String(on)); } }
    // does a value lie in a range ("any", "derived", "-1|0..1", "options" resolved by the program)?
    function inRange(range, v) {
        if (!range || /^(any|derived|bench|-)$/.test(range)) return true;
        const x = Number(v);
        if (!isFinite(x)) return false;
        return range.split('|').some((p) => {
            const i = p.indexOf('..', 1), lo = Number(i < 0 ? p : p.slice(0, i)), hi = Number(i < 0 ? p : p.slice(i + 2));
            return isFinite(lo) && isFinite(hi) && x >= lo - 1e-9 && x <= hi + 1e-9;
        });
    }
    function setField(path, value) {
        snapshot();
        const f = S.fields.find((x) => x[0] === path);
        if (f && String(value) === String(f[2])) delete S.fieldSet[path]; else S.fieldSet[path] = String(value);
        listFields(); draw();
    }
    function listFields() {
        const box = $('fields'), q = $('fieldFind').value.trim().toLowerCase();
        box.textContent = '';
        let shown = 0;
        // the changed first, then the model's (what the HUD shows), then the inputs, then the carried state
        const rank = (p) => (p in S.fieldSet ? 0 : p.startsWith('st.m.') ? 1 : p.startsWith('in.') || p.startsWith('draw.') ? 2 : 3);
        const list = S.fields.slice().sort((a, b) => rank(a[0]) - rank(b[0]));
        for (const [path, kind, value, valid, play, unit, source] of list) {
            if (kind === 'v') continue;
            if (q && !(path.toLowerCase().includes(q) || (source || '').toLowerCase().includes(q))) continue;
            if (++shown > 150) break;
            const v = path in S.fieldSet ? S.fieldSet[path] : value;
            let ctl;
            if (kind === 'b') {
                ctl = document.createElement('span'); ctl.className = 'ctl';
                const c = document.createElement('input'); c.type = 'checkbox'; c.checked = v === '1';
                c.setAttribute('aria-label', path);
                c.addEventListener('change', () => setField(path, c.checked ? '1' : '0'));
                ctl.append(c);
            } else if (kind === 'w' || kind === 's') {
                ctl = document.createElement('span'); ctl.className = 'ctl';
                const t = document.createElement('input'); t.type = 'text'; t.value = v;
                t.setAttribute('aria-label', path);
                t.addEventListener('change', () => setField(path, t.value));
                ctl.append(t);
            } else ctl = numberControl(v, kind === 'f' ? 0.01 : 1, (x) => setField(path, x), undefined, undefined, path);
            const outside = kind !== 'w' && kind !== 's' && !inRange(play, v);
            const sub = `${path} · ${unit} · play ${play}${valid !== play ? ', valid ' + valid : ''}${outside ? ' · not reachable in play' : ''}`;
            row(box, path.replace(/^st\.m\./, '').replace(/^(in|draw|st)\./, '$1: '), sub, path in S.fieldSet, ctl, () => setField(path, value));
            if (outside) box.lastChild.classList.add('outside');
            box.lastChild.title = source || '';
        }
        if (shown > 150) box.append(Object.assign(document.createElement('div'), { className: 't3 small', textContent: 'More: narrow the search.' }));
        const n = Object.keys(S.fieldSet).length;
        $('fieldCount').textContent = `${num(S.fields.length)}${n ? ' · ' + n + ' changed' : ''}`;
        listChanges();
    }
    $('fieldFind').addEventListener('input', listFields);
    $('fieldReset').addEventListener('click', () => { snapshot(); S.fieldSet = {}; S.gensOn = []; syncGens(); listFields(); draw(); });

    // ---------------------------------------------------------------- the pages (the scene library, audit 306_)
    async function loadScenes() {
        const list = await (await get('/api/scenes')).json();
        S.scenes = list.map(([rel, time]) => {
            const p = rel.split('\\'), file = p[p.length - 1].replace(/\.flpage\.json$/, '').replace(/^\d+x\d+_/, '');
            const m = /^(pad|kbm)_(.*)$/.exec(file);
            const group = p.slice(4, p.length - 1).join(' / ');
            return { rel, time, group, nn: /nn_pages/i.test(group), form: m ? m[1] : '', name: m ? m[2] : file, size: p[p.length - 2] };
        });
        for (const [sel, nn] of [['pageRun', false], ['nnRun', true]]) {
            const groups = [...new Set(S.scenes.filter((s) => s.nn === nn).map((s) => s.group))];
            const box = $(sel);
            box.textContent = '';
            for (const g of groups) {
                const one = S.scenes.find((s) => s.group === g);
                box.append(new Option(`${g.split(' / ').slice(0, -1).join(' / ').replace(/_/g, ' ')} at ${sizeWords(one.size)}`, g));
            }
        }
        listLib();
    }
    $('pageRun').addEventListener('change', listLib);
    $('nnRun').addEventListener('change', listLib);
    function leavePage() {
        if (!S.page) return;
        S.page = null; S.pageRes = null; S.pressKeys = [];
        $('pressBar').hidden = true;
        modeAllowed();
        listLib();
    }
    // A scene drawn by its page's real view; with `keys`, pressed first (the Press bar, /api/press: the page's own input run
    // on the scene's model, plugins\hud2_press.h) and drawn from the new model, never proven.
    async function showPage(s, keys) {
        leaveSeq();
        keys = keys || [];
        S.page = s.rel; S.pressKeys = keys; listLib();
        modeAllowed();
        $('status').textContent = keys.length ? 'pressing the page...' : 'drawing the page...';
        const url = keys.length ? `/api/press?scene=${encodeURIComponent(s.rel)}&keys=${encodeURIComponent(keys.join(' '))}` : '/api/page?scene=' + encodeURIComponent(s.rel);
        let res;
        try { res = await (await fetch(url, { cache: 'no-store' })).json(); }
        catch (e) { $('status').textContent = ''; say(`The bench program did not answer: ${e.message || e}`); return; }
        if (S.page !== s.rel || S.pressKeys !== keys) return;
        pressBar(s);
        if (!res.ok) { $('status').textContent = ''; say(`Not ${keys.length ? 'pressed' : 'drawn'}: ${res.error}`); return; }
        if (!(await loadAtlas(res.atlas))) return;
        const list = FLDL.validate(res.list).list;
        const kind = keys.length ? 'notcompared' : verdictKind(res.verdict);
        const t = kind === 'equal' ? 'proven' : 'not_proven';
        S.last = { res: { ...res, page: true }, before: list, after: list, trust: { A: t, B: t } };
        S.pageRes = { res, s };
        S.one = 'B';
        $('status').textContent = `${keys.length ? 'pressed and drawn' : 'drawn'} in ${res.ms} ms`;
        render();
        verdictLine(kind, 0);
        let h = `<div class="rep-h">The ${esc(plain(res.page))} page, ${esc(plain(s.name))}, ${sizeWords(res.w + 'x' + res.h)}</div><div>${esc(res.verdict)}</div>`;
        if (keys.length) h += pressReport(res);
        else if (res.lines.length) h += '<ul>' + res.lines.map((l) => `<li>${esc(l)}</li>`).join('') + '</ul>';
        $('report').innerHTML = h;
        $('truth').innerHTML = '<div>The page’s own drawing only: the strip and frame round it and the game’s 3D models and lists through it are not drawn.</div><ul>' +
            res.holes.map((l) => `<li>${esc(l)}</li>`).join('') + '</ul>';
    }
    // The Press bar (bench logic unit 1): a button, or with the bar focused a key (arrows the D-pad, A B X Y, Backspace takes the
    // last press back, Escape all of them), adds a press; the scene is pressed from its start with every press so far.
    const kPress = [['up', '↑', 'D-pad up (key: arrow up)'], ['down', '↓', 'D-pad down (arrow down)'], ['left', '←', 'D-pad left (arrow left)'],
        ['right', '→', 'D-pad right (arrow right)'], ['a', 'A', 'A (key a)'], ['b', 'B', 'B (key b)'], ['x', 'X', 'X (key x)'], ['y', 'Y', 'Y (key y)'],
        ['lb', 'LB', 'LB'], ['rb', 'RB', 'RB'], ['l3', 'L3', 'the left stick clicked'], ['r3', 'R3', 'the right stick clicked'],
        ['rs_up', 'RS ↑', 'the right stick up 0.1 s'], ['rs_down', 'RS ↓', 'the right stick down 0.1 s'], ['a_hold', 'A hold', 'A held 0.8 s'],
        ['wheel_up', 'Wheel ↑', 'the mouse wheel a notch up'], ['wheel_down', 'Wheel ↓', 'the mouse wheel a notch down']];
    const kPressKey = { ArrowUp: 'up', ArrowDown: 'down', ArrowLeft: 'left', ArrowRight: 'right', a: 'a', b: 'b', x: 'x', y: 'y' };
    function pressBar(s) {
        const bar = $('pressBar');
        if (!bar.dataset.built) {
            bar.dataset.built = '1';
            const row = $('pressKeys');
            for (const [k, label, title] of kPress) {
                const b = document.createElement('button'); b.type = 'button'; b.className = 'btn small'; b.textContent = label; b.title = title;
                b.setAttribute('aria-label', 'press ' + title);
                b.addEventListener('click', () => { if (S.pageRes) showPage(S.pageRes.s, [...S.pressKeys, k]); });
                row.append(b);
            }
            $('pressBack').addEventListener('click', () => { if (S.pageRes && S.pressKeys.length) showPage(S.pageRes.s, S.pressKeys.slice(0, -1)); });
            $('pressReset').addEventListener('click', () => { if (S.pageRes && S.pressKeys.length) showPage(S.pageRes.s, []); });
            $('pressMouse').addEventListener('click', () => { S.pressMouse = !S.pressMouse; $('pressMouse').setAttribute('aria-pressed', String(!!S.pressMouse)); });
            bar.addEventListener('keydown', (e) => {
                if (e.ctrlKey || e.altKey || e.metaKey || !S.pageRes) return;
                const k = kPressKey[e.key] || kPressKey[e.key.toLowerCase()];
                if (k) { e.preventDefault(); e.stopPropagation(); showPage(S.pageRes.s, [...S.pressKeys, k]); }
                else if (e.key === 'Backspace') { e.preventDefault(); $('pressBack').click(); }
                else if (e.key === 'Escape' && S.pressKeys.length) { e.preventDefault(); e.stopPropagation(); $('pressReset').click(); }
            });
        }
        bar.hidden = false;
        $('pressSeq').textContent = S.pressKeys.length ? 'Pressed: ' + S.pressKeys.join(' ') : 'Not pressed: the scene as recorded.';
        $('pressCmd').textContent = `flbench press ${s.rel}${S.pressKeys.length ? ' ' + S.pressKeys.join(' ') : ''}`;
    }
    // The Press bar's Mouse (bench logic unit 2's words): with it on, a click on the page's picture presses `click:<x>:<y>` there
    // (the scene's screen pixels; the box under it is the scene's, the runtime's HitClick takes it), Shift+click `hover:<x>:<y>`.
    // True when the click was the press's (the magnifier then keeps still).
    function pressMouseAt(fig, ev) {
        if (!S.pageRes || !S.pressMouse || !S.pageRes.res.w) return false;
        const el = fig.querySelector('canvas.gl');
        if (!el) return false;
        const r = el.getBoundingClientRect();
        const x = Math.round((ev.clientX - r.left) * S.pageRes.res.w / r.width), y = Math.round((ev.clientY - r.top) * S.pageRes.res.h / r.height);
        if (x < 0 || y < 0 || x >= S.pageRes.res.w || y >= S.pageRes.res.h) return false;
        showPage(S.pageRes.s, [...S.pressKeys, `${ev.shiftKey ? 'hover' : 'click'}:${x}:${y}`]);
        return true;
    }
    function pressReport(res) {
        const kv = (o) => Object.entries(o).map(([k, v]) => `${k} ${v}`).join(', ');
        let h = `<div class="t2">The page's own input (${esc(res.how)}) on the scene's model; what it sent the game is recorded, never run.</div><ol class="presses">`;
        for (const st of res.steps) {
            const sent = (st.mouse ? ' · the mouse: ' + esc(st.mouse) : '') + (st.sent.length ? ' · sent the game: ' + st.sent.map((x) => esc(x.name) + (x.action >= 0 ? `(${x.arg})` : '')).join(', ') : '');
            const after = st.unanswered ? `<div class="t3 small">ran after ${esc(st.unanswered)}, which the game never answered here</div>` : '';
            h += `<li><b>${esc(st.input)}</b>${sent}${after}<div class="t3 small">${esc(kv(st.model))}</div></li>`;
        }
        h += '</ol>';
        if (res.prompts.length) h += `<div>The page's prompts now: ${res.prompts.map(esc).join(' · ')}</div>`;
        if (res.need_game.length) h += '<h4>Only the game answers</h4><ul>' + res.need_game.map((l) => `<li>${esc(l)}</li>`).join('') + '</ul>';
        if (res.notes.length) h += '<h4>Read from the scene</h4><ul>' + res.notes.map((l) => `<li>${esc(l)}</li>`).join('') + '</ul>';
        return h;
    }

    // ---------------------------------------------------------------- the settings list (searchable)
    function numberControl(value, step, onSet, min, max, label) {
        const box = document.createElement('span'); box.className = 'ctl';
        const inp = document.createElement('input'); inp.type = 'number'; inp.value = value; inp.step = step || 'any';
        if (label) inp.setAttribute('aria-label', label);
        if (min !== undefined) inp.min = min;
        if (max !== undefined) inp.max = max;
        const bump = (d) => {
            const s = Number(step) || 1, x = Number(inp.value) || 0;
            const n = Math.round((x + d * s) / s) * s;
            inp.value = String(Number(n.toFixed(6)));
            onSet(inp.value);
        };
        const minus = document.createElement('button'); minus.type = 'button'; minus.textContent = '−'; minus.title = 'smaller'; minus.setAttribute('aria-label', 'smaller');
        const plus = document.createElement('button'); plus.type = 'button'; plus.textContent = '+'; plus.title = 'larger'; plus.setAttribute('aria-label', 'larger');
        minus.addEventListener('click', () => bump(-1));
        plus.addEventListener('click', () => bump(1));
        inp.addEventListener('change', () => { if (inp.value !== '' && isFinite(Number(inp.value))) onSet(inp.value); });
        box.append(minus, inp, plus);
        return box;
    }
    function row(list, name, sub, changed, control, onReset) {
        const d = document.createElement('div'); d.className = 'num' + (changed ? ' changed' : '');
        const n = document.createElement('div'); n.className = 'name'; n.innerHTML = `${esc(name)}${sub ? '<small>' + esc(sub) + '</small>' : ''}`;
        const r = document.createElement('button'); r.type = 'button'; r.className = 'reset'; r.textContent = 'Undo'; r.title = 'back to the recorded value';
        r.addEventListener('click', onReset);
        d.append(n, control, r);
        list.append(d);
    }
    function listSettings() {
        const box = $('settings'), q = $('setFind').value.trim().toLowerCase();
        box.textContent = '';
        let shown = 0;
        const list = S.settings.slice().sort((a, b) => ((b.name in S.set) - (a.name in S.set)) || (!!b.label - !!a.label) || a.name.localeCompare(b.name));
        for (const s of list) {
            if (q && !(s.name.toLowerCase().includes(q) || (s.label || '').toLowerCase().includes(q))) continue;
            if (++shown > 150) break;
            const value = s.name in S.set ? S.set[s.name] : s.value;
            let ctl;
            if (s.kind === 'bool') {
                ctl = document.createElement('span'); ctl.className = 'ctl';
                const c = document.createElement('input'); c.type = 'checkbox'; c.checked = value === '1';
                c.setAttribute('aria-label', s.label || s.name);
                c.addEventListener('change', () => setSetting(s.name, c.checked ? '1' : '0'));
                ctl.append(c);
            } else if (s.options) {
                ctl = document.createElement('span'); ctl.className = 'ctl';
                const sel = document.createElement('select');
                sel.setAttribute('aria-label', s.label || s.name);
                for (const [v, w] of s.options) sel.append(new Option(w, v));
                if (!s.options.some(([v]) => v === value)) sel.append(new Option(value, value));
                sel.value = value;
                sel.addEventListener('change', () => setSetting(s.name, sel.value));
                ctl.append(sel);
            } else if (s.kind === 'text') {
                ctl = document.createElement('span'); ctl.className = 'ctl';
                const t = document.createElement('input'); t.type = 'text'; t.value = value; t.size = 12;
                t.setAttribute('aria-label', s.label || s.name);
                t.addEventListener('change', () => setSetting(s.name, t.value));
                ctl.append(t);
            } else ctl = numberControl(value, s.step || (s.kind === 'float' ? 0.01 : 1), (v) => setSetting(s.name, v), s.min, s.max, s.label || s.name);
            row(box, s.label || s.name, s.label ? s.name : (s.copies > 1 ? `${s.copies} copies` : ''), s.name in S.set, ctl, () => setSetting(s.name, s.value));
        }
        if (shown > 150) box.append(Object.assign(document.createElement('div'), { className: 't3 small', textContent: 'More: narrow the search.' }));
        const n = Object.keys(S.set).length;
        $('setCount').textContent = `${S.settings.length}${n ? ' · ' + n + ' changed' : ''}`;
        listChanges();
    }
    $('setFind').addEventListener('input', listSettings);
    $('setReset').addEventListener('click', () => { snapshot(); S.set = {}; listSettings(); syncTop(); draw(); });

    // ---------------------------------------------------------------- the layout numbers
    async function loadLayout() {
        S.layout = await (await get('/api/layout')).json();
        S.layBase = {};
        for (const [n, v] of S.layout) S.layBase[n] = v;
        listLayout();
    }
    function setLay(name, value) {
        snapshot();
        if (Number(value) === Number(S.layBase[name])) delete S.lay[name]; else S.lay[name] = String(value);
        listLayout(); draw();
    }
    // a layout number in plain words (names.json "layout"): "standard.combat.loadout.h" -> "Loadout panel height in the fight
    // layout (Standard)"; a code constant (tune.<name>@<file>:<line>) by its name; any word not in the table as written
    function layoutWords(n) {
        if (n.startsWith('tune.')) return n.replace(/^tune\./, '').replace(/@.*$/, '');
        const T = (S.names && S.names.layout) || {}, p = n.split('.');
        if (p.length !== 4) return n;
        const w = (tab, x) => (T[tab] && T[tab][x]) || x.replace(/_/g, ' ');
        const s = `${w('elements', p[2])} ${w('keys', p[3])} in the ${w('contexts', p[1])} layout (${w('presets', p[0])})`;
        return s.charAt(0).toUpperCase() + s.slice(1);
    }
    function layRow(box, n, v, sub) {
        const value = n in S.lay ? S.lay[n] : v;
        const step = Math.abs(Number(v)) >= 2 ? 1 : 0.005;
        row(box, layoutWords(n), sub || `${n} · was ${v}`, n in S.lay, numberControl(value, step, (x) => setLay(n, x), undefined, undefined, n), () => setLay(n, v));
    }
    // "Used in this moment" (344_ 2.1 step 6): the layout numbers and constants that move a part drawn here (bench_edit.js
    // measures them: /api/reads), first; the rest by search below
    function listUsed() {
        const box = $('used'), used = S.used || [];
        box.textContent = '';
        for (const u of used) { const v = S.layBase[u.name]; if (v !== undefined) layRow(box, u.name, v, `moves ${u.parts.join(', ')} · ${u.name} · was ${v}`); }
        if (!used.length) box.innerHTML = `<div class="t3">${S.usedWhy || 'Measuring which numbers move the parts drawn here...'}</div>`;
        $('usedCount').textContent = used.length ? String(used.length) : '';
    }
    function listLayout() {
        const box = $('layout'), q = $('layFind').value.trim().toLowerCase();
        box.textContent = '';
        let shown = 0;
        const list = S.layout.slice().sort((a, b) => ((b[0] in S.lay) - (a[0] in S.lay)));
        for (const [n, v] of list) {
            if (q && !(n.toLowerCase().includes(q) || layoutWords(n).toLowerCase().includes(q))) continue;
            if (++shown > 150) break;
            layRow(box, n, v);
        }
        listUsed();
        if (shown > 150) box.append(Object.assign(document.createElement('div'), { className: 't3 small', textContent: 'More: narrow the search.' }));
        const c = Object.keys(S.lay).length;
        $('layCount').textContent = `${S.layout.length}${c ? ' · ' + c + ' changed' : ''}`;
        listChanges();
    }
    $('layFind').addEventListener('input', listLayout);
    $('layReset').addEventListener('click', () => { snapshot(); S.lay = {}; listLayout(); draw(); });

    // ---------------------------------------------------------------- your changes: each listed once, with its own Undo
    function listChanges() {
        const box = $('changes');
        box.textContent = '';
        const add = (name, was, now, sub, undo) => {
            const d = document.createElement('div'); d.className = 'chg';
            d.innerHTML = `<span>${esc(name)}</span><span>${was !== null ? `<span class="was">${esc(was)}</span>` : ''}<b>${esc(now)}</b></span>`;
            const u = document.createElement('button'); u.type = 'button'; u.textContent = 'Undo'; u.addEventListener('click', undo);
            d.append(u);
            if (sub) d.append(Object.assign(document.createElement('small'), { textContent: sub }));
            box.append(d);
        };
        for (const [n, v] of Object.entries(S.set)) { const s = S.settings.find((x) => x.name === n); add(s && s.label ? s.label : n, S.base[n], v, s && s.label ? n : '', () => setSetting(n, S.base[n])); }
        for (const [n, v] of Object.entries(S.lay)) add(layoutWords(n), S.layBase[n], v, n.startsWith('tune.') ? 'a constant in the HUD’s code, ' + n.replace(/^.*@/, '') : n, () => setLay(n, S.layBase[n]));
        for (const [n, v] of Object.entries(S.fieldSet)) { const f = S.fields.find((x) => x[0] === n); add(n, f ? f[2] : null, v, 'a field of the state', () => setField(n, f ? f[2] : v)); }
        for (const g of S.gensOn) add(`Case: ${g.replace(/_/g, ' ')}`, null, 'on', '', () => { snapshot(); S.gensOn = S.gensOn.filter((x) => x !== g); syncGens(); listFields(); draw(); });
        const n = changeCount();
        if (!n) box.innerHTML = '<div class="t3">None.</div>';
        $('changeCount').textContent = n ? String(n) : '';
        $('undoAll').hidden = !n;
    }
    $('undoAll').addEventListener('click', () => { snapshot(); S.set = {}; S.lay = {}; S.fieldSet = {}; S.gensOn = []; syncGens(); listSettings(); listLayout(); listFields(); syncTop(); draw(); });

    // ---------------------------------------------------------------- a draw (the program answers in a fraction of a second)
    function askText() {
        const c = current();
        if (!c) return '';
        const lines = [`rec ${c.rel}`];
        if (S.screen !== c.recorded) lines.push(`size ${S.screen}`);
        for (const g of S.gensOn) lines.push(`gen ${g}`);
        for (const [n, v] of Object.entries(S.set)) lines.push(`set ${n}=${v}`);
        for (const [n, v] of Object.entries(S.fieldSet)) lines.push(`set ${n}=${v.replace(/[\r\n]/g, ' ')}`);
        for (const [n, v] of Object.entries(S.lay)) lines.push(`layout ${n}=${v}`);
        return lines.join('\n') + '\n';
    }
    async function atlasOf(gen) {
        const [m, png] = await Promise.all([get('/replay_atlas.json?g=' + gen).then((r) => r.text()), get('/replay_atlas.png?g=' + gen).then((r) => r.blob())]);
        const a = FLDL.parseAtlas(m);
        if (!a.atlas) throw new Error('the picture sheet did not read: ' + a.errors.join('; '));
        return { atlas: a.atlas, img: await createImageBitmap(png, { premultiplyAlpha: 'none', colorSpaceConversion: 'none' }) };
    }
    async function loadAtlas(gen) {
        if (gen === S.atlasGen) return true;
        let a;
        try { a = await atlasOf(gen); } catch (e) { say(e.message || String(e)); return false; }
        for (const k of ['A', 'B']) if (views[k].r) views[k].r.setAtlas(a.atlas, a.img);
        S.atlasGen = gen;
        return true;
    }
    let timer = 0;
    function draw() { clearTimeout(timer); timer = setTimeout(drawNow, 60); }
    async function drawNow() {
        const body = askText();
        if (!body || Q.cur || S.page) return; // (a sequence or a page stands: it draws)
        const seq = ++S.seq;
        $('status').textContent = 'drawing...';
        const post = async (b) => (await fetch('/api/draw', { method: 'POST', body: b })).json();
        let res, pres = null, vtext = '';
        try {
            // a saved variant as the compare partner: drawn first, again when the main draw changed the picture sheet
            const variant = S.mode === 'compare' && S.partner.startsWith('variant:') ? S.partner.slice(8) : '';
            if (variant) { vtext = await (await get('/api/variant?name=' + encodeURIComponent(variant))).text(); pres = await post(vtext); }
            res = await post(body);
            if (pres && pres.ok && res.ok && pres.atlas !== res.atlas) pres = await post(vtext);
        }
        catch (e) { if (seq === S.seq) { $('status').textContent = ''; say(`The bench program did not answer: ${e.message || e}`); } return; }
        if (seq !== S.seq || Q.cur || S.page) return; // (a newer change is on its way, or a sequence or a page took the picture)
        window.dispatchEvent(new CustomEvent('bench:drawn', { detail: { res, rec: current() && current().rel } })); // (bench_more.js: an old recording's state)
        if (!res.ok) { $('status').textContent = ''; say(`Not drawn: ${res.error}`); return; }
        if (!(await loadAtlas(res.atlas))) return;
        const before = FLDL.validate(res.before).list, after = res.after ? FLDL.validate(res.after).list : before;
        const base = verdictKind(res.verdict) === 'equal' && !res.relayout ? 'proven' : 'not_proven';
        const trust = { A: base, B: changeCount() ? 'preview' : base };
        let partner = null;
        if (pres && pres.ok) {
            partner = FLDL.validate(pres.after || pres.before).list;
            const vChanges = vtext.split('\n').some((l) => /^(set|layout|gen) /.test(l));
            trust.A = vChanges ? 'preview' : verdictKind(pres.verdict) === 'equal' && !pres.relayout ? 'proven' : 'not_proven';
        }
        S.last = { res, before, after, partner, partnerRes: pres, trust };
        if (window.BENCH_EDIT) window.BENCH_EDIT.drawn(res, body); // (bench_edit.js: the handles)
        $('status').textContent = `drawn in ${res.ms} ms`;
        report();
        render();
        if (S.mode === 'sizes') drawSizes(body);
    }

    // the verdict line (344_ 2.2): one fixed form, never scrolls away
    function verdictLine(kind, changes, seq) {
        let icon, words;
        if (seq) {
            icon = seq.findings ? '<span class="tri" aria-hidden="true"></span>' : seq.exit === 0 ? '<span class="ok" aria-hidden="true"></span>' : '';
            words = seq.findings ? `<b>${seq.findings} new</b> · ${seq.frames} frames` : `<b>${esc(seq.word)}</b> · ${seq.frames} frames`;
        } else {
            icon = kind === 'equal' ? '<span class="ok" aria-hidden="true"></span>' : '<b aria-hidden="true">≠</b>';
            words = { equal: '<b>Equal to the game</b>', notcompared: '<b>Not compared</b> at this size', partial: '<b>An older recording</b>: not judged', differs: '<b>Differs from the game</b>' }[kind];
            words += ` · ${changes} change${changes === 1 ? '' : 's'}`;
        }
        $('verdict').innerHTML = `${icon}<div>${words}</div>`;
    }
    // the right column describes the HUD shown (346_ "FINISH 2"): HUD 2's draw (report below), or the game's own HUD's
    // (bench_classic.js right(): its drawer's report, what is not judged, what can be changed and its State by part); HUD 2's
    // Change and State sections and its Keep / variants stand aside while the game's own HUD is shown
    function paneFor(game) {
        for (const id of ['paneChange', 'paneState']) $(id).classList.toggle('game', game);
        $('classicChange').hidden = !game; $('classicState').hidden = !game;
        $('keep').disabled = game; $('varOpen').disabled = game;
        if (game && !$('keepBox').hidden) $('keepBack').click(); // (an open Keep sheet is HUD 2's)
        feet();
    }
    function rightColumn() {
        if (gameHud()) { paneFor(true); if (window.BENCH_CLASSIC) window.BENCH_CLASSIC.right(); }
        else if (S.last && !Q.cur && !S.page) report();
        else paneFor(false);
    }
    function report() {
        if (gameHud()) { rightColumn(); return; }
        paneFor(false);
        const { res } = S.last;
        const c = current();
        const changes = changeCount();
        verdictLine(verdictKind(res.verdict), changes);
        let h = '<div id="cmpInfo"></div>';
        h += `<div class="rep-h">${esc(plain(c.e.base))}, ${c.input === 'pad' ? 'pad' : 'keyboard and mouse'}, ${sizeWords(res.w + 'x' + res.h)}</div><div class="t2">The unchanged frame: ${esc(res.verdict)}.</div>`;
        if (res.reach && res.reach.length)
            h += '<div class="rep-h">Not reachable in play</div><ul class="reach">' + res.reach.map((l) => `<li>${esc(l)}</li>`).join('') + '</ul>';
        if (changes) {
            h += '<div class="rep-h">What changed</div><ul>' + res.lines.map((l) => `<li>${esc(l)}</li>`).join('') + '</ul>';
            h += '<div class="rep-h">What moved</div><ul>' + res.diff.map((l) => `<li>${esc(l)}</li>`).join('') + '</ul>';
        } else if (res.lines.length) h += '<ul>' + res.lines.map((l) => `<li>${esc(l)}</li>`).join('') + '</ul>';
        $('report').innerHTML = h;
        let t = '<ul><li>Hatched boxes are the game’s 3D views (your ship, the target): the bench does not draw them.</li>';
        if (res.relayout) t += `<li>Recorded at ${esc(sizeWords(res.recorded || ''))}, drawn at ${sizeWords(res.w + 'x' + res.h)}: like the first frame after a resize, not what the game settles to.</li>`;
        t += res.notes.map((l) => `<li>${esc(l)}</li>`).join('') + '</ul>';
        $('truth').innerHTML = t;
    }

    // ---------------------------------------------------------------- the picture area: views, zoom, rulers, compare
    const dpr = () => window.devicePixelRatio || 1;
    const STEPS = [4, 3, 2, 1, 1 / 2, 1 / 3, 1 / 4, 1 / 6, 1 / 8];
    const scaleWords = (s) => (s >= 1 ? `${s}:1` : `1:${Math.round(1 / s)}`);
    const AROUND = { dark: ['#000000', '#1b1b1b', '#3a3a3a', '#808080', '#d8d8d8'], light: ['#000000', '#3a3a3a', '#808080', '#d4d4d4', '#ffffff'] };
    function listAround() {
        const box = $('around');
        const set = document.documentElement.classList.contains('light') ? AROUND.light : AROUND.dark;
        box.textContent = '';
        set.forEach((c, i) => {
            const b = document.createElement('button'); b.type = 'button';
            b.style.background = c; b.className = i === S.around ? 'on' : '';
            b.setAttribute('role', 'radio'); b.setAttribute('aria-checked', String(i === S.around)); b.setAttribute('aria-label', 'around the picture: ' + c);
            b.addEventListener('click', () => { S.around = i; listAround(); });
            box.append(b);
        });
        $('pictureArea').style.background = set[S.around];
        // the words standing on that grey (captions, the place's header): light on a dark one, dark on a light one, in either theme;
        // each at least 4.5:1 on every grey of its side (measured: tests\game\bench_parity.ps1 -Window "contrast"; #808080 takes #111)
        const v = parseInt(set[S.around].slice(1, 3), 16);
        $('pictureArea').style.setProperty('--onAround', v < 128 ? '#d6d6d6' : '#111111');
        $('pictureArea').style.setProperty('--onAroundStrong', v < 128 ? '#ffffff' : '#000000');
    }
    function segSet(id, v) { for (const b of $(id).querySelectorAll('button')) { const on = b.dataset.v === v; b.classList.toggle('on', on); b.setAttribute('aria-checked', String(on)); b.setAttribute('role', 'radio'); } }
    function modeAllowed() {
        const still = !!(Q.cur || S.page);
        // a sequence: One picture, or Compare with the frames before and after (no All sizes); a page: One picture only
        for (const b of $('modeSeg').querySelectorAll('button')) b.disabled = (still && b.dataset.v !== 'one' && !(Q.cur && b.dataset.v === 'compare')) || (gameHud() && b.dataset.v === 'sizes');
        if (still && S.mode !== 'one' && !(Q.cur && S.mode === 'compare')) setMode('one');
        if (gameHud() && S.mode === 'sizes') setMode('one'); // (All sizes is HUD 2's: the game's own HUD is drawn one size at a time)
        // (the slider lays HUD 2's picture over its partner: with the game's own HUD the two stand side by side)
        const classicPair = gameHud() || (S.mode === 'compare' && S.partner === 'classic');
        for (const b of $('cmpSeg').querySelectorAll('button')) b.disabled = (!!Q.cur && b.dataset.v !== 'side') || (classicPair && b.dataset.v === 'slider');
        if (classicPair && S.cmp === 'slider') { S.cmp = 'side'; segSet('cmpSeg', 'side'); }
        if (Q.cur && S.cmp !== 'side') { S.cmp = 'side'; segSet('cmpSeg', 'side'); }
        listPartners();
        $('oneSeg').hidden = still || S.mode !== 'one' || gameHud();
        $('handlesLbl').hidden = still || S.mode === 'sizes';
        $('exact').hidden = still || S.mode === 'sizes' || gameHud();
        syncTop();
    }
    function setMode(m) {
        if (S.mode === m) return;
        S.mode = m;
        segSet('modeSeg', m);
        $('cmpOpts').hidden = m !== 'compare';
        modeAllowed();
        if (m === 'compare' || m === 'sizes') { if ($('handles').checked) $('handles').click(); }
        if (!Q.cur && (m === 'sizes' || (m === 'compare' && S.partner.startsWith('variant:')))) draw(); else render();
    }
    for (const b of $('modeSeg').querySelectorAll('button')) b.addEventListener('click', () => setMode(b.dataset.v));
    for (const b of $('oneSeg').querySelectorAll('button')) b.addEventListener('click', () => { S.one = b.dataset.v; segSet('oneSeg', S.one); render(); });
    for (const b of $('cmpSeg').querySelectorAll('button')) b.addEventListener('click', () => { S.cmp = b.dataset.v; segSet('cmpSeg', S.cmp); render(); });
    for (const b of $('zoomSeg').querySelectorAll('button')) b.addEventListener('click', () => { S.zoom = b.dataset.v; segSet('zoomSeg', S.zoom); render(); });
    $('partner').addEventListener('change', () => { S.partner = $('partner').value; modeAllowed(); if (S.partner.startsWith('variant:')) draw(); else render(); });
    $('exact').addEventListener('click', () => { S.exact = !S.exact; $('exact').setAttribute('aria-pressed', String(S.exact)); render(); });
    $('slider').addEventListener('input', () => sliderClip());
    function listPartners() {
        const sel = $('partner'), was = S.partner;
        sel.textContent = '';
        if (Q.cur) { sel.append(new Option('the frames before and after', 'frames')); sel.value = 'frames'; fitSelect(sel); return; } // (a sequence's one partner)
        if (gameHud()) // (the game's own HUD shown: HUD 2 beside it, or the frame the game drew itself; bench_classic.js)
            sel.append(new Option('HUD 2', 'hud2'), new Option('the game’s own frame, as recorded', 'gameframe'));
        else {
            sel.append(new Option('before your changes', 'before'), new Option('the exact picture', 'exact'));
            for (const v of S.variants) sel.append(new Option(`the variant “${v.name}”`, 'variant:' + v.name));
            sel.append(new Option('the game’s own HUD', 'classic'));
        }
        sel.value = [...sel.options].some((o) => o.value === was) ? was : sel.options[0].value;
        S.partner = sel.value;
        fitSelect(sel);
    }
    function partnerWords() {
        return { before: 'Before your changes', exact: 'The exact picture', classic: 'The game’s own HUD', hud2: 'HUD 2', gameframe: 'The game’s own frame, as recorded' }[S.partner] || `The variant “${S.partner.slice(8)}”`;
    }
    // the picture the partner stands beside: with your change, or the game's own HUD when it is the HUD shown
    function mainWords(k) { return k === 'C' ? 'The game’s own HUD' : S.mode === 'compare' && (gameHud() || S.partner === 'classic') ? 'HUD 2' : 'With your change'; }
    // the HUD the sentence shows (344_ 2.2 "Showing ..."): HUD 2, or the game's own HUD drawn by the classic drawer (346_ "FINISH"):
    // for a moment of the library, not inside a sequence or a page (those are HUD 2's recordings)
    function gameHud() { return S.hud === 'game' && !Q.cur && !S.page; }

    // which figures show, in order: A = the partner (before, a variant) or N (the exact picture), B = with your change;
    // C = the game's own HUD, G = the game's own frame as recorded (bench_classic.js); main: the picture the partner stands beside
    function plan() {
        if (S.mode === 'sizes') return { figs: [] };
        if (Q.cur && S.mode === 'compare') return { figs: [], trio: true };
        if (Q.cur && Q.watch) return { figs: ['P'], one: 'B' };
        if (Q.cur || S.page) return { figs: [S.exact ? 'N' : 'B'], one: 'B' };
        if (gameHud() || (S.mode === 'compare' && S.partner === 'classic')) {
            // one compare control for the two HUDs: the partner (HUD 2, the game's frame, or the game's own HUD) beside the main picture
            const main = gameHud() ? 'C' : 'B', p = gameHud() ? (S.partner === 'gameframe' ? 'G' : 'B') : 'C';
            if (S.mode === 'one') return { figs: [main], one: main, main };
            if (S.cmp === 'flip') return { figs: [S.flipShows === 'A' ? p : main], p, main };
            if (S.cmp === 'diff') return { figs: ['D'], p, main, diff: true };
            return { figs: [p, main], p, main }; // (side by side; the slider shows them side by side too: its overlay is HUD 2's)
        }
        if (S.mode === 'one') return { figs: [S.exact ? 'N' : S.one], one: S.one };
        const p = S.partner === 'exact' ? 'N' : 'A';
        if (S.cmp === 'side') return { figs: [p, 'B'], p };
        if (S.cmp === 'flip') return { figs: [S.flipShows === 'A' ? p : 'B'], p };
        if (S.cmp === 'slider') return { figs: [p, 'B'], p, slider: true };
        return { figs: ['D'], p, diff: true };
    }
    function render() {
        if (!S.last) return;
        const { res, before, after, partner } = S.last;
        const W = res.w, H = res.h;
        const P = plan();
        $('trio').hidden = !P.trio;
        $('viewP').hidden = !P.figs.includes('P');
        if (P.trio || P.figs.includes('P')) { renderSeqPictures(P); return; }
        const bg = [parseInt(S.behind.slice(0, 2), 16), parseInt(S.behind.slice(2, 4), 16), parseInt(S.behind.slice(4, 6), 16)];
        const lists = { A: partner && S.mode === 'compare' ? partner : before, B: after };
        const need = new Set(P.figs);
        if (P.diff || P.p) { need.add('B'); if (P.p === 'A') need.add('A'); }
        S.src = {};
        for (const k of ['A', 'B']) {
            const v = views[k];
            v.fig.hidden = !P.figs.includes(k);
            if (!v.r || !(need.has(k) || (k === 'B' && $('handles').checked))) continue;
            const l = lists[k];
            const w = l === partner && S.last.partnerRes ? S.last.partnerRes.w : W, h = l === partner && S.last.partnerRes ? S.last.partnerRes.h : H;
            try { v.r.draw(l, w, h, { background: bg, stretch: false, enabled }); } catch (e) { say(e.message || String(e)); }
            v.ov.width = w; v.ov.height = h;
            holes(v.ov, l, w, h);
            if (Q.cur && Q.panel) panelBox(v.ov, Q.panel, h);
        }
        if (window.BENCH_EDIT && !Q.cur && !S.page) window.BENCH_EDIT.rendered(); // (the handles over the With-your-change picture)
        // the exact picture: the server's drawer through the install's own graphics chain (about 1.3 s)
        $('viewN').hidden = !P.figs.includes('N');
        if (P.figs.includes('N') || (P.diff && P.p === 'N')) exactPicture(P.p === 'N' ? 'after' : P.one === 'A' ? 'before' : 'after');
        $('viewD').hidden = !P.diff;
        // the captions
        const cap = (k) => $('view' + k).querySelector('figcaption');
        cap('A').textContent = S.mode === 'compare' ? partnerWords() : 'Before your changes';
        cap('B').textContent = S.mode === 'compare' && !P.slider ? 'With your change' : '';
        if (S.mode === 'one' || Q.cur || S.page) { cap('A').textContent = ''; cap('B').textContent = ''; }
        if (P.slider) cap(P.p).textContent = `${partnerWords()}  |  With your change`;
        if (S.mode === 'compare' && S.cmp === 'flip' && !P.main) cap(P.figs[0]).textContent = (P.figs[0] === 'B' ? 'With your change' : partnerWords()) + '   (F flips)';
        // the game's own HUD and the game's own frame (bench_classic.js): drawn, captioned and stamped there
        $('viewC').hidden = !P.figs.includes('C') && !(P.diff && (P.p === 'C' || P.main === 'C'));
        $('viewG').hidden = !P.figs.includes('G') && !(P.diff && P.p === 'G');
        if (P.main) {
            if (P.diff) $('viewC').hidden = $('viewG').hidden = true;
            cap('B').textContent = S.mode === 'compare' ? 'HUD 2' : '';
            if (S.mode === 'compare' && S.cmp === 'flip') cap('B').textContent = 'HUD 2   (F flips)';
            if (window.BENCH_CLASSIC) window.BENCH_CLASSIC.show(P, W, H);
        }
        $('views').classList.toggle('stacked', !!P.slider);
        $('slider').hidden = !P.slider;
        $('sizes').hidden = S.mode !== 'sizes';
        $('views').hidden = S.mode === 'sizes';
        comparePlaces(P, W, H);
        layout();
        stamps(P);
        if (S.mode === 'sizes') $('capLeft').innerHTML = `<b>All sizes</b> · with your change`;
        // the magnifier follows the new picture at the place it last looked at (at first the picture's centre)
        if (S.mode !== 'sizes' && !Q.playing) {
            const at = S.lensAt, k = at && P.figs.includes(at.k) ? at.k : P.figs.find((f) => f === 'A' || f === 'B') || P.figs[0];
            const src = k && source(k);
            if (src) { const c = at ? { x: Math.min(at.x, src.width - 1), y: Math.min(at.y, src.height - 1) } : nearestInk(src); drawLens(src, c.x, c.y, k); }
        }
    }
    // a sequence's pictures (344_ 2.3): a watcher's frame (the run's own picture, the findings in it outlined), or Compare's
    // three frames of a finding (before, flagged, after) and the same place enlarged
    function seqStamps() {
        $('stamps').innerHTML = Q.watch ? (Q.rep.engine ? Stamp('not_proven', 'drawn natively from the engine’s records') : '<span class="t2">Frames from the game</span>')
            : Stamp(Q.cur.kind === 'clip' && /^EQUAL/.test((Q.rep.per_frame[Q.k] || {}).level1 || '') && S.mode !== 'compare' ? 'proven' : 'not_proven', 'drawn by the bench');
    }
    function renderSeqPictures(P) {
        for (const k of ['A', 'B', 'N', 'D']) $('view' + k).hidden = true;
        $('slider').hidden = true; $('places').hidden = true; $('sizes').hidden = true;
        $('views').hidden = !!P.trio;
        $('views').classList.remove('stacked');
        seqStamps();
        if (P.trio) { renderTrio(); return; }
        const L = S.last, c = L.pic, fig = $('viewP'), cv = fig.querySelector('canvas.pc');
        const W = L.res.w, H = L.res.h;
        cv.width = W; cv.height = H;
        const g = cv.getContext('2d');
        g.fillStyle = '#000'; g.fillRect(0, 0, W, H);
        if (c) { g.drawImage(c, 0, 0); if (L.picK !== Q.k) { g.fillStyle = 'rgba(0,0,0,0.6)'; g.fillRect(0, 0, W, H); } }
        Q.fs.forEach((f, i) => { if (f.box && c && ((Q.k >= f.from && Q.k <= f.to) || (i === Q.sel && L.picK >= f.from && L.picK <= f.to))) outline(g, f, L.step, H, true); });
        fig.querySelector('figcaption').textContent = !c ? `The run kept no picture of frame ${Q.k} or of any frame before it.` : L.picK !== Q.k ? `The run kept no picture of frame ${Q.k}: frame ${L.picK}, the nearest kept before it, dimmed.` : '';
        S.src = { P: c };
        layout();
        if (c && !Q.playing) {
            const at = S.lensAt && S.lensAt.k === 'P' ? S.lensAt : null;
            const p = at ? { x: Math.min(at.x, c.width - 1), y: Math.min(at.y, c.height - 1) } : nearestInk(c);
            drawLens(c, p.x, p.y, 'P');
        }
    }
    async function renderTrio() {
        const box = $('trio'), gen = (Q.trioGen = (Q.trioGen || 0) + 1), n = Q.rep.per_frame.length;
        let i = Q.sel;
        if (i < 0) i = Q.fs.findIndex((f) => Q.k >= f.from && Q.k <= f.to);
        if (i < 0) i = Q.fs.findIndex((f) => f.from >= Q.k);
        if (i < 0 && Q.fs.length) i = 0;
        layout();
        if (i < 0) { box.innerHTML = '<div class="t2">No finding in this sequence: no frames before and after to set beside it.</div>'; $('capLeft').textContent = ''; return; }
        const f = Q.fs[i];
        const kb = Q.watch ? picFrame(f.from - 1, 0, -1) : Math.max(0, f.from - 1);
        const kf = Q.watch ? picFrame(f.from, f.to, 1) : f.from;
        const ka = Q.watch ? picFrame(f.to + 1, n - 1, 1) : Math.min(n - 1, f.to + 1);
        const cs = await Promise.all([kb, kf, ka].map((k) => (k >= 0 ? frameCanvas(k) : null)));
        if (gen !== Q.trioGen || !Q.cur) return;
        // a check that gives no place: the place found from the pictures, where the flagged frame differs from both the frame
        // before and the frame after (what comes and goes), said so in words
        let f0 = f, derived = false;
        if (!f.box && cs[0] && cs[1] && cs[2]) {
            if (f.derived === undefined) f.derived = transientPlace(cs[0], cs[1], cs[2]);
            if (f.derived) { f0 = Object.assign({}, f, { box: f.derived }); derived = true; }
        }
        const holds = (k) => Q.fs.filter((x) => k >= x.from && k <= x.to).map((x) => x.n);
        const cap = (word, k, extra) => {
            if (k < 0) return `<b>${word}</b> no picture kept`;
            const h = holds(k);
            return `<b>${word}</b> frame ${k}${extra || ''}${h.length ? ` · it holds finding${h.length > 1 ? 's' : ''} ${h.join(', ')}` : ''}`;
        };
        const caps = [cap('Before', kb), `<b>Flagged</b> frame ${kf}${f.to > f.from ? `, the first of ${f.to - f.from + 1}` : ''}`, cap('After', ka)];
        box.textContent = '';
        const figs = cs.map((c, j) => {
            const fg = document.createElement('figure');
            if (j === 1) fg.className = 'flag';
            fg.innerHTML = `<figcaption>${caps[j]}</figcaption>`;
            const cv = document.createElement('canvas');
            if (c) {
                cv.width = c.width; cv.height = c.height;
                const g = cv.getContext('2d'); g.drawImage(c, 0, 0);
                if (f0.box) outline(g, f0, c.step || 1, c.height, false);
            } else { cv.width = 16; cv.height = 10; }
            fg.append(cv);
            box.append(fg);
            return fg;
        });
        void figs;
        // the same place at 4:1 (4 device pixels a screen pixel), its middle at the place's middle
        const ref = cs.find((c) => c);
        const step = ref ? ref.step || 1 : 1;
        const full = ref ? sizeWords(ref.width * step + 'x' + ref.height * step) : '';
        const head = document.createElement('div'); head.className = 'enl-h';
        box.append(head);
        if (!f0.box || !ref) { head.textContent = f0.box ? '' : 'This check gives no place for this finding, and the three pictures show none that comes and goes: nothing to enlarge.'; }
        else {
            head.textContent = `The same place at 4:1${step > 1 ? ` · this run kept every ${step === 2 ? 'second' : step + 'th'} pixel of ${full}` : ''}` +
                (derived ? ' · the check gives no place: this one is found from the pictures, where the flagged frame differs from both the one before and the one after' : '');
            const colW = Math.max(120, (box.clientWidth - 24) / 3), d = dpr();
            const cw = Math.round(colW * d), ch = Math.round(cw * 0.42);
            const sw = cw / 4 / step, sh = ch / 4 / step; // (picture pixels in view)
            const [x0, y0, x1, y1] = f0.box.map((v) => v / step);
            const sx = (x0 + x1) / 2 - sw / 2, sy = (y0 + y1) / 2 - sh / 2;
            for (const c of cs) {
                const fg = document.createElement('figure'), cv = document.createElement('canvas');
                cv.width = cw; cv.height = ch;
                const g = cv.getContext('2d');
                g.fillStyle = '#000'; g.fillRect(0, 0, cw, ch);
                if (c) {
                    g.imageSmoothingEnabled = false;
                    g.drawImage(c, sx, sy, sw, sh, 0, 0, cw, ch);
                    const k = cw / sw, lw = Math.max(1, Math.round(d));
                    const rx = (x0 - sx) * k, ry = (y0 - sy) * k, rw = (x1 - x0) * k, rh = (y1 - y0) * k;
                    g.lineWidth = 3 * lw; g.strokeStyle = '#000'; g.strokeRect(rx, ry, rw, rh);
                    g.lineWidth = lw; g.strokeStyle = '#fff'; g.strokeRect(rx, ry, rw, rh);
                }
                fg.append(cv);
                box.append(fg);
            }
        }
        $('capLeft').innerHTML = `<b>Finding ${f.n}</b> · ${esc(checkName(f.lane))} · ${esc(framesWords(f))}`;
        // the magnifier on the flagged frame, at the place (or its middle)
        const fc = cs[1];
        if (fc) {
            const st = fc.step || 1, b = f0.box ? f0.box.map((v) => v / st) : [0, 0, fc.width, fc.height];
            S.last.step = st;
            drawLens(fc, Math.min(fc.width - 1, Math.max(0, Math.round((b[0] + b[2]) / 2))), Math.min(fc.height - 1, Math.max(0, Math.round((b[1] + b[3]) / 2))), 'P');
        }
    }
    // where the flagged picture differs from both its neighbours by more than 48 in a channel: 8 px cells hit on 30 % of their
    // pixels, the largest 4-connected group of 4 cells or more, as a box in the screen's pixels; null when there is none
    function transientPlace(cb, cf, ca) {
        const w = cf.width, h = cf.height;
        if (cb.width !== w || ca.width !== w || cb.height !== h || ca.height !== h) return null;
        const px = (c) => c.getContext('2d').getImageData(0, 0, w, h).data;
        const a = px(cb), f = px(cf), z = px(ca);
        const G = 8, gw = Math.ceil(w / G), gh = Math.ceil(h / G), cnt = new Uint16Array(gw * gh);
        const off = (p, q, i) => Math.max(Math.abs(p[i] - q[i]), Math.abs(p[i + 1] - q[i + 1]), Math.abs(p[i + 2] - q[i + 2])) > 48;
        for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const i = (y * w + x) * 4; if (off(f, a, i) && off(f, z, i)) cnt[((y / G) | 0) * gw + ((x / G) | 0)]++; }
        const hot = (j) => cnt[j] >= G * G * 0.3;
        const seen = new Uint8Array(gw * gh);
        let best = null;
        for (let j = 0; j < gw * gh; j++) {
            if (seen[j] || !hot(j)) continue;
            const stack = [j], cells = [];
            seen[j] = 1;
            while (stack.length) {
                const c = stack.pop(); cells.push(c);
                const cx = c % gw, cy = (c / gw) | 0;
                for (const [nx, ny] of [[cx + 1, cy], [cx - 1, cy], [cx, cy + 1], [cx, cy - 1]]) {
                    if (nx < 0 || ny < 0 || nx >= gw || ny >= gh) continue;
                    const n = ny * gw + nx;
                    if (!seen[n] && hot(n)) { seen[n] = 1; stack.push(n); }
                }
            }
            if (!best || cells.length > best.length) best = cells;
        }
        if (!best || best.length < 4) return null;
        const xs = best.map((c) => c % gw), ys = best.map((c) => (c / gw) | 0), st = cf.step || 1;
        return [Math.min(...xs) * G * st, Math.min(...ys) * G * st, Math.min(w, (Math.max(...xs) + 1) * G) * st, Math.min(h, (Math.max(...ys) + 1) * G) * st];
    }
    function stamps(P) {
        const t = S.last.trust || { A: 'not_proven', B: 'not_proven' };
        const tr = (k) => (k === 'N' ? (P.p === 'N' || P.one !== 'A' ? t.B : t.A) : k === 'D' ? null : t[k]);
        let h = '';
        if (P.main && window.BENCH_CLASSIC) { $('stamps').innerHTML = window.BENCH_CLASSIC.stamps(P, t.B); return; } // (the game's own HUD)
        try {
            if (S.mode === 'sizes') h = '';
            else if (P.figs.length === 2 || P.diff) h = Stamp(tr(P.p === 'N' ? 'A' : P.p) || t.A, P.p === 'N' ? 'exact' : S.partner === 'before' ? 'before' : 'variant') + Stamp(t.B, 'with your change');
            else h = Stamp(tr(P.figs[0]));
        } catch (e) { h = `<span class="fail">${esc(e.message)}</span>`; }
        $('stamps').innerHTML = h;
    }
    function holes(cv, list, W, H) {
        const g = cv.getContext('2d');
        g.clearRect(0, 0, W, H);
        const lw = Math.max(1, Math.round(H / 600));
        g.lineWidth = lw;
        g.font = `${Math.max(10, Math.round(H / 60))}px "Segoe UI", system-ui, sans-serif`;
        g.textBaseline = 'top';
        for (const h of (list && list.holes) || []) {
            if (!h.shown) continue;
            const [x, y, w, hh] = h.rect;
            g.save(); g.beginPath(); g.rect(x, y, w, hh); g.clip();
            g.strokeStyle = 'rgba(160,160,160,0.45)';
            const step = Math.max(6, Math.round(H / 90));
            for (let t = -hh; t < w; t += step) { g.beginPath(); g.moveTo(x + t, y + hh); g.lineTo(x + t + hh, y); g.stroke(); }
            g.restore();
            g.strokeStyle = '#a0a0a0'; g.strokeRect(x, y, w, hh);
            g.fillStyle = '#c8c8c8';
            g.fillText(h.kind === 'view.ship' ? '3D view: your ship' : '3D view: the target', x + 4 * lw, y + 4 * lw);
        }
    }
    // a timeline's modelled subtitles' panel (not HUD 2's drawing: where the subtitles would stand it): a dashed drafting mark
    function panelBox(cv, p, H) {
        const g = cv.getContext('2d');
        const lw = Math.max(1, Math.round(H / 500));
        g.save();
        g.setLineDash([6 * lw, 4 * lw]); g.lineWidth = 3 * lw; g.strokeStyle = '#000';
        g.strokeRect(p[0], p[1], p[2] - p[0], p[3] - p[1]);
        g.lineWidth = lw; g.strokeStyle = '#fff';
        g.strokeRect(p[0], p[1], p[2] - p[0], p[3] - p[1]);
        g.font = `${Math.max(10, Math.round(H / 60))}px "Segoe UI", system-ui, sans-serif`; g.textBaseline = 'top';
        const t = 'the subtitles’ panel (modelled)', tw = g.measureText(t).width;
        g.fillStyle = '#fff'; g.fillRect(p[0], p[1] - Math.round(H / 50), tw + 8 * lw, Math.round(H / 50));
        g.fillStyle = '#000'; g.fillText(t, p[0] + 4 * lw, p[1] - Math.round(H / 50) + lw);
        g.restore();
    }
    // the exact picture of the shown list, fetched once per draw and choice
    function exactPicture(which) {
        const img = $('nativeImg'), cap = $('viewN').querySelector('figcaption');
        const key = `${which}|${S.behind}|${S.seq}|${S.atlasGen}`;
        if (S.exactKey === key) return;
        S.exactKey = key; S.exactPix = null;
        cap.textContent = 'The exact picture: drawing through the game’s own graphics chain...';
        img.onload = () => {
            cap.textContent = S.mode === 'compare' ? 'The exact picture (with your change, through the game’s own graphics chain)' : '';
            S.src.N = null;
            layout();
            if (S.mode === 'compare' && S.cmp === 'diff') comparePlaces(plan(), S.last.res.w, S.last.res.h);
        };
        img.onerror = () => { cap.textContent = 'The exact picture: the drawer refused (the server log says why); the fast picture still works'; };
        img.src = `/api/native?which=${which}&bg=${S.behind}&n=${(S.nativeN = (S.nativeN || 0) + 1)}`;
    }
    // a picture's pixels as a 2D canvas (the magnifier's and the compare's source), made once per render
    function source(k) {
        if (S.src && S.src[k]) return S.src[k];
        let c = null;
        if (k === 'A' || k === 'B') {
            const v = views[k];
            if (!v.r || v.r.target === undefined) return null;
            const w = v.gl.width, h = v.gl.height, px = v.r.pixels();
            if (px.length !== w * h * 4) return null;
            c = document.createElement('canvas'); c.width = w; c.height = h;
            c.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(px.buffer), w, h), 0, 0);
        } else if (k === 'N') {
            const img = $('nativeImg');
            if (!img.complete || !img.naturalWidth) return null;
            c = document.createElement('canvas'); c.width = img.naturalWidth; c.height = img.naturalHeight;
            c.getContext('2d').drawImage(img, 0, 0);
        } else if (k === 'C' || k === 'G') { // (the game's own HUD, the game's own frame: bench_classic.js)
            const img = $('view' + k).querySelector('img');
            if (!img.complete || !img.naturalWidth || $('view' + k).dataset.ready !== '1') return null;
            c = document.createElement('canvas'); c.width = img.naturalWidth; c.height = img.naturalHeight;
            c.getContext('2d').drawImage(img, 0, 0);
        } else if (k === 'D') c = $('viewD').querySelector('canvas.d2');
        (S.src || (S.src = {}))[k] = c;
        return c;
    }
    // Compare: what differs (white where the two differ, the rest of the with-your-change picture dimmed), the places at true pixels
    function comparePlaces(P, W, H) {
        const box = $('places'), info = $('cmpInfo');
        box.hidden = true; box.textContent = '';
        if (info) info.textContent = '';
        if (S.mode !== 'compare' || !P.p || Q.cur || S.page) return;
        const a = source(P.p), b = source(P.main || 'B');
        if (!a && (P.p === 'C' || P.p === 'G')) { if (info) info.innerHTML = '<div class="t2">What differs: waiting for the game’s own picture.</div>'; return; }
        if (!a || !b) { if (info) info.innerHTML = '<div class="t2">What differs: waiting for the exact picture.</div>'; return; }
        if (a.width !== b.width || a.height !== b.height) { if (info) info.innerHTML = `<div class="t2">The two pictures are of different sizes (${a.width} × ${a.height}, ${b.width} × ${b.height}): no difference is counted.</div>`; return; }
        const w = b.width, h = b.height;
        const pa = a.getContext('2d').getImageData(0, 0, w, h).data, pb = b.getContext('2d').getImageData(0, 0, w, h).data;
        const d = $('viewD').querySelector('canvas.d2');
        d.width = w; d.height = h;
        const out = new ImageData(w, h), o = out.data;
        let count = 0, x0 = w, y0 = h, x1 = -1, y1 = -1;
        for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
            const i = (y * w + x) * 4;
            const hit = Math.max(Math.abs(pa[i] - pb[i]), Math.abs(pa[i + 1] - pb[i + 1]), Math.abs(pa[i + 2] - pb[i + 2])) > 8;
            if (hit) { count++; if (x < x0) x0 = x; if (y < y0) y0 = y; if (x > x1) x1 = x; if (y > y1) y1 = y; o[i] = o[i + 1] = o[i + 2] = 255; }
            else { o[i] = pb[i] * 0.3; o[i + 1] = pb[i + 1] * 0.3; o[i + 2] = pb[i + 2] * 0.3; }
            o[i + 3] = 255;
        }
        d.getContext('2d').putImageData(out, 0, 0);
        if (S.src) S.src.D = d;
        $('viewD').querySelector('figcaption').textContent = `White where ${mainWords(P.main || 'B').replace(/^./, (c) => c.toLowerCase())} differs from ${partnerWords().replace(/^./, (c) => c.toLowerCase())}`;
        const pct = (100 * count / (w * h)).toFixed(count && count * 1000 < w * h ? 2 : 1);
        if (info) info.innerHTML = count
            ? `<div class="rep-h">What differs from ${esc(partnerWords().replace(/^./, (c) => c.toLowerCase()))}</div><div class="finding" id="placeShow"><span class="n q">1</span><div>x ${x0} to ${x1}, y ${y0} to ${y1}<small>${num(count)} px, ${pct} % of the picture</small></div></div>`
            : `<div class="rep-h">Nothing differs from ${esc(partnerWords().replace(/^./, (c) => c.toLowerCase()))}</div>`;
        if (!count) return;
        const sh = $('placeShow'); if (sh) sh.addEventListener('click', () => box.scrollIntoView({ block: 'nearest' }));
        // the place, at true pixels (1 picture pixel = 1 screen pixel), its first 480 x 300 px when larger
        const px = Math.max(0, x0 - 8), py = Math.max(0, y0 - 8);
        const cw = Math.min(480, w - px, x1 - px + 9), ch = Math.min(300, h - py, y1 - py + 9);
        const crop = (src, label) => {
            const f = document.createElement('figure'), c = document.createElement('canvas');
            c.width = cw; c.height = ch; c.style.width = cw / dpr() + 'px'; c.style.height = ch / dpr() + 'px';
            c.getContext('2d').drawImage(src, px, py, cw, ch, 0, 0, cw, ch);
            f.append(c, Object.assign(document.createElement('figcaption'), { textContent: label }));
            return f;
        };
        const larger = x1 - px + 9 > cw || y1 - py + 9 > ch;
        box.innerHTML = `<h4>What differs: 1 place<span>at 1:1, x ${px} to ${px + cw - 1}, y ${py} to ${py + ch - 1}${larger ? ' (its top left; the place is larger)' : ''}</span></h4>`;
        const row = Object.assign(document.createElement('div'), { className: 'crops' });
        row.append(crop(a, partnerWords()), crop(b, mainWords(P.main || 'B')), crop(d, 'White where they differ'));
        box.append(row);
        box.hidden = false;
    }
    function sliderClip() {
        const f = $('viewB');
        const pct = Number($('slider').value) / 10;
        f.style.clipPath = $('views').classList.contains('stacked') ? `inset(0 0 0 ${pct}%)` : '';
    }
    function layout() {
        if (!S.last || $('work').hidden) return;
        const { w: W, h: H } = S.last.res;
        const P = plan();
        const area = $('pictureArea');
        const side = P.figs.length === 2 && !P.slider ? 2 : 1;
        const aw = (area.clientWidth - 32 - (side - 1) * 58) / side, ah = area.clientHeight - 38 - (S.mode === 'compare' ? 24 : 0) - (P.slider ? 26 : 0);
        let s;
        if (S.zoom === 'fit') s = STEPS.find((x) => (W * x) / dpr() <= aw && (H * x) / dpr() <= ah) || STEPS[STEPS.length - 1];
        else s = Number(S.zoom);
        S.scale = s;
        const cssW = (W * s) / dpr(), cssH = (H * s) / dpr();
        for (const k of ['A', 'B', 'N', 'D', 'C', 'G']) {
            const f = $('view' + k);
            for (const c of f.querySelectorAll('canvas.gl, canvas.ov, canvas.d2, img')) { c.style.width = cssW + 'px'; c.style.height = cssH + 'px'; }
            rulers(f, W, H, s, cssW, cssH, !(P.slider && k === 'B'));
        }
        if (P.trio) { $('capLeft').textContent = ''; return; }
        if (P.figs.includes('P')) { // (a watcher's picture, kept at every step-th pixel: the rulers in the screen's pixels)
            const st = S.last.step || 1, f = $('viewP'), c = f.querySelector('canvas.pc');
            c.style.width = cssW + 'px'; c.style.height = cssH + 'px';
            rulers(f, W * st, H * st, s / st, cssW, cssH, true);
            $('capLeft').innerHTML = `<b>${sizeWords(W * st + 'x' + H * st)}</b>${st > 1 ? ` kept as ${sizeWords(W + 'x' + H)}` : ''} at ${scaleWords(s)} · ${esc(frameLine(Q.k))}`;
            return;
        }
        const fb = $('viewB');
        if (P.slider) {
            const top = $('view' + P.p).querySelector('.frame').offsetTop;
            fb.style.position = 'absolute'; fb.style.left = '0'; fb.style.top = top + 'px';
            $('slider').style.width = cssW + 'px'; $('slider').style.top = (top + cssH + 6) + 'px';
        }
        else { fb.style.position = ''; }
        sliderClip();
        if (S.mode !== 'sizes') $('capLeft').innerHTML = `<b>${sizeWords(W + 'x' + H)}</b> at ${scaleWords(s)}${side === 2 ? ' each' : ''} · ${Q.cur ? esc(frameLine(Q.k)) : 'rulers in the picture’s pixels'}`;
    }
    window.addEventListener('resize', () => { layout(); if (S.mode === 'compare') render(); });
    // the rulers in the picture's own pixels: a tick every 100 (more apart when small), a number at each
    function rulers(f, W, H, s, cssW, cssH, show) {
        const rx = f.querySelector('canvas.rx'), ry = f.querySelector('canvas.ry');
        if (!rx || !ry) return;
        rx.hidden = ry.hidden = !show;
        if (!show) return;
        const k = dpr(), col = getComputedStyle(document.documentElement).getPropertyValue('--text3').trim() || '#888';
        const step = [50, 100, 200, 400, 500, 1000, 2000].find((x) => (x * s) / k >= 70) || 2000;
        const font = `${11 * k}px "Segoe UI", system-ui, sans-serif`;
        rx.width = Math.round(cssW * k); rx.height = 18 * k; rx.style.width = cssW + 'px';
        let g = rx.getContext('2d'); g.fillStyle = col; g.font = font; g.textBaseline = 'top';
        for (let x = 0; x <= W; x += step / 2) {
            const X = Math.round((x * s) / k * k);
            const major = x % step === 0;
            g.fillRect(Math.min(X, rx.width - 1), rx.height - (major ? 6 : 3) * k, k, (major ? 6 : 3) * k);
            if (major && X + 30 * k < rx.width) g.fillText(String(x), X + 3 * k, 0);
        }
        ry.width = 26 * k; ry.height = Math.round(cssH * k); ry.style.height = cssH + 'px';
        g = ry.getContext('2d'); g.fillStyle = col; g.font = font; g.textBaseline = 'top'; g.textAlign = 'right';
        for (let y = 0; y <= H; y += step / 2) {
            const Y = Math.round((y * s) / k * k);
            const major = y % step === 0;
            g.fillRect(ry.width - (major ? 6 : 3) * k, Math.min(Y, ry.height - 1), (major ? 6 : 3) * k, k);
            if (major && Y + 12 * k < ry.height) g.fillText(String(y), ry.width - 8 * k, Y + 2 * k);
        }
    }

    // All sizes: the same picture with your change at the recorded sizes and the sweep's shapes, each with its stamp
    async function drawSizes(body) {
        const gen = (S.sizesGen = (S.sizesGen || 0) + 1);
        const host = $('sizes');
        const c = current();
        if (!c || !sizeR) { host.textContent = sizeR ? '' : 'This window cannot draw small pictures.'; return; }
        const list = screenList(c).filter(([s]) => s);
        host.textContent = '';
        const figs = list.map(([size, word]) => {
            const f = document.createElement('figure'); const cv = document.createElement('canvas');
            const [w, h] = size.split('x').map(Number); cv.width = w; cv.height = h;
            f.append(cv, Object.assign(document.createElement('figcaption'), { innerHTML: `<b>${sizeWords(size)}</b><span>${esc(word)}</span><span class="push">drawing...</span>` }));
            host.append(f);
            return { f, cv, size };
        });
        const changes = changeCount();
        for (const x of figs) {
            if (gen !== S.sizesGen || S.mode !== 'sizes') return;
            const ask = body.split('\n').filter((l) => !l.startsWith('size ')).join('\n').replace(/^(rec [^\n]*\n)/, x.size === c.recorded ? '$1' : `$1size ${x.size}\n`);
            let res;
            try { res = await (await fetch('/api/draw', { method: 'POST', body: ask })).json(); } catch (e) { res = { ok: false, error: e.message || String(e) }; }
            const capx = x.f.querySelector('.push');
            if (!res.ok) { capx.textContent = res.error; continue; }
            try {
                if (S.sizeAtlas !== res.atlas) { const a = await atlasOf(res.atlas); sizeR.setAtlas(a.atlas, a.img); S.sizeAtlas = res.atlas; }
                const l = FLDL.validate(res.after || res.before).list;
                sizeR.draw(l, res.w, res.h, { background: [0, 0, 0], stretch: false, enabled });
                const px = sizeR.pixels();
                x.cv.width = res.w; x.cv.height = res.h;
                x.cv.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(px.buffer), res.w, res.h), 0, 0);
                const t = changes ? 'preview' : verdictKind(res.verdict) === 'equal' && !res.relayout ? 'proven' : 'not_proven';
                capx.innerHTML = Stamp(t);
            } catch (e) { capx.textContent = e.message || String(e); }
        }
    }

    // ---------------------------------------------------------------- the magnifier: under the pointer, at true pixels
    function lensAt(fig, ev) {
        const k = fig.id.slice(4);
        const el = fig.querySelector(k === 'N' || k === 'C' || k === 'G' ? 'img' : k === 'D' ? 'canvas.d2' : k === 'P' ? 'canvas.pc' : 'canvas.gl');
        const src = source(k);
        if (!el || !src) return;
        const r = el.getBoundingClientRect();
        const x = Math.floor((ev.clientX - r.left) * src.width / r.width), y = Math.floor((ev.clientY - r.top) * src.height / r.height);
        if (x < 0 || y < 0 || x >= src.width || y >= src.height) return;
        drawLens(src, x, y, k);
    }
    // where the magnifier first looks: the drawn pixel nearest the picture's centre (on a 8 px grid), else the centre
    function nearestInk(src) {
        const w = src.width, h = src.height, d = src.getContext('2d').getImageData(0, 0, w, h).data;
        let best = null, bd = Infinity;
        for (let y = 4; y < h; y += 8) for (let x = 4; x < w; x += 8) {
            const i = (y * w + x) * 4;
            if (d[i] + d[i + 1] + d[i + 2] < 240) continue;
            const dd = (x - w / 2) ** 2 + (y - h / 2) ** 2;
            if (dd < bd) { bd = dd; best = { x, y }; }
        }
        return best || { x: w >> 1, y: h >> 1 };
    }
    function drawLens(src, x, y, k) {
        const lens = $('lens'), d = dpr();
        lens.width = Math.round(150 * d); lens.height = Math.round(96 * d);
        const z = S.lensZ, sw = lens.width / z, sh = lens.height / z;
        const g = lens.getContext('2d');
        g.imageSmoothingEnabled = false;
        g.fillStyle = '#000'; g.fillRect(0, 0, lens.width, lens.height);
        g.drawImage(src, x - sw / 2, y - sh / 2, sw, sh, 0, 0, lens.width, lens.height);
        g.strokeStyle = '#fff'; g.lineWidth = 1;
        g.strokeRect(Math.round(lens.width / 2) - 0.5, Math.round(lens.height / 2) - 0.5, z + 1, z + 1);
        const p = src.getContext('2d').getImageData(x, y, 1, 1).data;
        const hex = '#' + [p[0], p[1], p[2]].map((v) => v.toString(16).padStart(2, '0')).join('');
        const part = !Q.cur && window.BENCH_EDIT && window.BENCH_EDIT.partAt ? window.BENCH_EDIT.partAt(x, y) : '';
        const what = { A: S.mode === 'compare' ? partnerWords() : 'Before', B: mainWords('B'), C: 'The game’s own HUD', G: 'The game’s own frame, as recorded', N: 'The exact picture', D: 'What differs', P: Q.rep && Q.rep.engine ? 'Drawn from the engine’s records' : 'A frame from the game' }[k];
        const st = k === 'P' && S.last && S.last.step > 1 ? S.last.step : 1; // (a kept picture: its place in the screen's pixels)
        $('lensInfo').innerHTML = `${part ? `<dt>Part</dt><dd>${esc(part)}</dd>` : ''}<dt>Place</dt><dd>x ${x * st}, y ${y * st}${st > 1 ? ' (screen)' : ''}</dd><dt>Colour</dt><dd>${hex}</dd><dt>Picture</dt><dd>${esc(what)}${S.lensHold ? ', held' : ''}</dd>`;
        S.lensAt = { src, x, y, k };
    }
    $('views').addEventListener('pointermove', (ev) => { if (S.lensHold) return; const f = ev.target.closest('.view'); if (f) lensAt(f, ev); });
    $('views').addEventListener('click', (ev) => {
        if ($('handles').checked) return; // (with Handles on a click picks a part)
        const f = ev.target.closest('.view'); if (!f) return;
        if (pressMouseAt(f, ev)) return;
        S.lensHold = S.lensHold ? null : true;
        lensAt(f, ev);
    });
    for (const b of $('lensZoom').querySelectorAll('button')) b.addEventListener('click', () => {
        S.lensZ = Number(b.dataset.z);
        for (const x of $('lensZoom').querySelectorAll('button')) x.classList.toggle('on', x === b);
        if (S.lensAt) drawLens(S.lensAt.src, S.lensAt.x, S.lensAt.y, S.lensAt.k);
    });

    // ---------------------------------------------------------------- the right column's tabs
    function tab(name) {
        for (const b of document.querySelectorAll('.tabs button')) { const on = b.dataset.tab === name; b.classList.toggle('on', on); b.setAttribute('aria-selected', String(on)); }
        for (const p of ['Findings', 'Change', 'State']) $('pane' + p).hidden = p !== name;
    }
    for (const b of document.querySelectorAll('.tabs button')) b.addEventListener('click', () => tab(b.dataset.tab));
    $('varOpen').addEventListener('click', () => { if (!$('keepBox').hidden) $('keepBack').click(); tab('Change'); $('varName').scrollIntoView({ block: 'nearest' }); $('varName').focus(); });
    $('keep').addEventListener('click', () => tab('Change'), true); // (Keep's sheet opens in the Change tab: bench_edit.js)

    // ---------------------------------------------------------------- keys (344_ 2.5): single letters only in the picture area
    function flip() {
        if (S.mode === 'compare') {
            if (S.cmp !== 'flip') { S.cmp = 'flip'; segSet('cmpSeg', 'flip'); }
            S.flipShows = S.flipShows === 'A' ? 'B' : 'A';
        } else { S.one = S.one === 'A' ? 'B' : 'A'; segSet('oneSeg', S.one); }
        render();
    }
    const typing = (t) => t && (/^(TEXTAREA|SELECT)$/.test(t.tagName) || (t.tagName === 'INPUT' && !/^(radio|checkbox|range|button)$/.test(t.type)));
    function inPicture(t) { return t && $('stage').contains(t); }
    document.addEventListener('keydown', (e) => {
        const t = e.target;
        const sheet = !$('keepBox').hidden; // (the Keep sheet: Esc goes back; Ctrl Enter keeps the lines it shows)
        if (e.key === 'Escape') { pop(''); if (S.lensHold) { S.lensHold = null; } if (sheet && !inPicture(t)) $('keepBack').click(); return; }
        if (e.ctrlKey && !e.altKey && (e.key === 'z' || e.key === 'Z') && !typing(t)) { e.preventDefault(); undoOne(); return; }
        if (e.ctrlKey && (e.key === 's' || e.key === 'S')) { e.preventDefault(); $('varOpen').click(); return; }
        if (e.ctrlKey && !e.altKey && (e.key === 'k' || e.key === 'K')) { e.preventDefault(); window.dispatchEvent(new Event('bench:cmdk')); return; }
        if (!$('cmdk').hidden) return; // (Find or do anything has the keys while it is open: bench_more.js)
        if ((S.place === 'review' || S.place === 'design') && (e.ctrlKey && /^[sSzZ]$/.test(e.key) || e.ctrlKey && e.key === 'Enter')) return; // (the workbench's keys stay there)
        if (S.place === 'design' && (e.key === '/' || e.key === 'F6')) return; // (Design has no library: its own pickers, bench_design.js)
        if (e.ctrlKey && e.key === 'Enter') { e.preventDefault(); (sheet && !$('keepYes').disabled ? $('keepYes') : $('keep')).click(); return; }
        if (e.key === 'F6') {
            e.preventDefault();
            const areas = S.place === 'games' ? [$('games')] : S.place === 'review' ? [$('runsBox'), $('rdetail')] : [$('libFind'), $('pictureArea'), document.querySelector('.tabs button.on')];
            const i = areas.findIndex((a) => a.contains(document.activeElement) || (a.closest('aside, section') || a).contains(document.activeElement));
            areas[(i + (e.shiftKey ? areas.length - 1 : 1)) % areas.length].focus();
            return;
        }
        if (typing(t) || e.ctrlKey || e.altKey || e.metaKey) return;
        if (e.key === '/' && S.place !== 'review') { e.preventDefault(); $('libFind').focus(); return; }
        if (e.key === '?') { pop('keysPop'); return; }
        const k = actionOf(e.key.toLowerCase());
        if (prefs.letters === false || !inPicture(t) || Q.cur && (e.key === ' ' || k === 'n')) return;
        const act = {
            1: () => { if (S.mode === 'compare') { S.flipShows = 'B'; S.cmp = 'flip'; segSet('cmpSeg', 'flip'); render(); } else { S.one = 'B'; segSet('oneSeg', 'B'); render(); } },
            2: () => { if (S.mode === 'compare') { S.flipShows = 'A'; S.cmp = 'flip'; segSet('cmpSeg', 'flip'); render(); } else { S.one = 'A'; segSet('oneSeg', 'A'); render(); } },
            f: flip,
            s: () => { setMode('compare'); S.cmp = 'side'; segSet('cmpSeg', 'side'); render(); },
            x: () => { setMode('compare'); S.cmp = 'slider'; segSet('cmpSeg', 'slider'); render(); },
            d: () => { setMode('compare'); S.cmp = 'diff'; segSet('cmpSeg', 'diff'); render(); },
            g: () => setMode(S.mode === 'sizes' ? 'one' : 'sizes'),
            e: () => $('exact').click(),
            h: () => { if (!$('handlesLbl').hidden) $('handles').click(); },
            n: () => { if (!$('places').hidden) $('places').scrollIntoView({ block: 'nearest' }); },
        }[k];
        if (act && !(Q.cur || S.page) || (act && (k === 'f' || k === 'e' || k === '1' || k === '2'))) { e.preventDefault(); act(); }
    });

    // ---------------------------------------------------------------- saved variants
    async function listVariants() {
        S.variants = await (await get('/api/variants')).json();
        const box = $('variants');
        box.textContent = '';
        listPartners();
        if (!S.variants.length) { box.innerHTML = '<div class="t3">None yet.</div>'; return; }
        for (const v of S.variants) {
            const d = document.createElement('div'); d.className = 'vrow';
            const b = document.createElement('button'); b.type = 'button'; b.className = 'btn small'; b.textContent = 'Load';
            b.addEventListener('click', () => loadVariant(v.name));
            d.append(b, Object.assign(document.createElement('span'), { textContent: v.name }), Object.assign(document.createElement('span'), { className: 'when', textContent: when(v.time) }));
            box.append(d);
        }
    }
    $('varSave').addEventListener('click', async () => {
        const name = $('varName').value.trim();
        if (!/^[A-Za-z0-9_-][A-Za-z0-9 _-]{0,79}$/.test(name)) { say('A variant’s name: letters, digits, spaces, - and _.'); return; }
        const r = await (await fetch('/api/save?name=' + encodeURIComponent(name), { method: 'POST', body: askText() })).json();
        if (!r.ok) { say('Not saved: ' + r.error); return; }
        $('status').textContent = `saved as "${name}"`;
        listVariants();
    });
    async function loadVariant(name) {
        const text = await (await get('/api/variant?name=' + encodeURIComponent(name))).text();
        let rel = '', size = '';
        const set = {}, lay = {}, fields = {}, gens = [];
        for (const line of text.split(/\r?\n/)) {
            const m = /^(\w+) (.*)$/.exec(line);
            if (!m) continue;
            if (m[1] === 'rec') rel = m[2];
            else if (m[1] === 'size') size = m[2];
            else if (m[1] === 'gen') gens.push(m[2]);
            else if (m[1] === 'set' || m[1] === 'layout') {
                const i = m[2].indexOf('='), k = m[2].slice(0, i);
                (m[1] === 'layout' ? lay : /^(in|st|draw)\./.test(k) ? fields : set)[k] = m[2].slice(i + 1);
            }
        }
        snapshot();
        S.fieldSet = fields; S.gensOn = gens; syncGens();
        leaveSeq(); leavePage();
        const rec = S.records.find((r) => r.rel === rel);
        if (!rec) { say(`The variant's moment is no longer there: ${rel}`); return; }
        const { input, base } = splitInput(rec.state);
        S.run = rec.run; $('run').value = rec.run;
        S.key = base + (rec.frame ? ` (frame ${rec.frame + 1})` : '');
        S.input = input; S.screen = size || rec.size; S.screenChosen = true;
        S.set = set; S.lay = lay;
        $('varName').value = name;
        listLib(); listLayout();
        await pickRecord();
    }

    // ---------------------------------------------------------------- sequences and the time strip (audit 321_ unit B4; 344_ 2.3)
    // A click on a sequence runs it in the program (`flbench seq`'s run: the same report, the same verdict; a watcher's run
    // judged again from its trace, watch_view.h); the strip then plays it at its own speed (frames the program has not drawn
    // in time are skipped, never slowed), scrubs it, steps it frame by frame, and goes from finding to finding. Under the
    // transport: the whole sequence as one line (the overview), the ruler and one lane per check (a bar for a stretch, a
    // pointer for a single frame, each with its number; marks on one pixel merge with a count; the wheel zooms), then the
    // frames worth a look. The findings are numbered in time order; selecting one in the strip or the list moves the line
    // and outlines its place. Compare shows the finding's frames before, flagged and after, and the place enlarged 4:1.
    const Q = { list: [], cur: null, rep: null, k: 0, playing: false, playFrom: 0, playAt: 0, busy: false, want: -1,
        watch: false, fs: [], sel: -1, view: [0, 0], speed: 1, cache: new Map(), imgs: new Map() };
    async function loadSeqs() {
        Q.list = await (await get('/api/seqs')).json();
        listWatchRuns();
        listLib();
    }
    function leaveSeq() {
        if (!Q.cur) return;
        Q.cur = null, Q.rep = null, Q.playing = false, Q.watch = false, Q.fs = [], Q.sel = -1;
        Q.cache = new Map(); Q.imgs = new Map();
        $('strip').hidden = true;
        playIcon();
        Q.panel = null;
        $('viewP').hidden = true; $('trio').hidden = true;
        feet();
        modeAllowed();
        listLib();
    }
    // the right column's foot: Keep and variants for a moment, Play again and a link for a sequence, the Keep sheet's own
    function feet() {
        const keep = !$('keepBox').hidden;
        $('footKeep').hidden = !keep;
        $('footSeq').hidden = keep || !Q.cur;
        $('footWork').hidden = keep || !!Q.cur || gameHud(); // (Keep and variants are HUD 2's: not beside the game's own HUD)
    }
    function playIcon() {
        const i = $('seqPlay').querySelector('i');
        i.className = Q.playing ? 'ic-pause' : 'ic-play';
        $('seqPlay').setAttribute('aria-label', Q.playing ? 'pause' : 'play');
    }
    $('seqBack').addEventListener('click', () => { leaveSeq(); pickRecord(); });
    async function runSeq(s) {
        leavePage();
        Q.playing = false;
        playIcon();
        $('status').textContent = 'running the sequence...';
        let res;
        try { res = await (await fetch('/api/seq', { method: 'POST', body: s.rel })).json(); }
        catch (e) { $('status').textContent = ''; say(`The bench program did not answer: ${e.message || e}`); return; }
        $('status').textContent = '';
        window.dispatchEvent(new CustomEvent('bench:seqrun', { detail: { s, res } })); // (bench_more.js: a run that stopped part way)
        if (!res.ok) { say(`Not run: ${res.error}`); return; }
        Q.cur = s, Q.rep = res.report, Q.k = 0, Q.watch = s.kind === 'watch', Q.sel = -1;
        Q.cache = new Map(); Q.imgs = new Map();
        const r = res.report;
        s.result = { exit: r.exit, findings: r.findings.length, frames: r.frames, word: r.verdict === 'GREEN' ? 'clean' : r.verdict === 'FAILED' ? 'did not run' : r.verdict === 'RED' ? 'found' : 'cannot judge' };
        // the findings numbered in time order (by first frame), each with its lane: T1+T2 stands in "Shown too briefly"
        Q.fs = r.findings.slice().sort((a, b) => a.from - b.from || a.to - b.to).map((f, i) => Object.assign({}, f, { n: i + 1, lane: laneOf(f.rule) }));
        Q.view = [0, Math.max(0, r.per_frame.length - 1)];
        $('seqK').max = String(Math.max(0, r.per_frame.length - 1));
        $('strip').hidden = false;
        S.one = 'B';
        feet();
        modeAllowed();
        listLib();
        const reveal = () => { const on = document.querySelector('.lib .lrow.on'); if (on) on.scrollIntoView({ block: 'nearest' }); };
        reveal(); setTimeout(reveal, 400); // (again once the moments' list has settled)
        buildStrip();
        seqReport();
        show(0);
    }
    const laneOf = (rule) => (/(^|\+)T1(\+|$)/.test(rule) ? 'T1' : String(rule).split('+')[0]);
    // the checks a sequence's report judged: a watcher's rules list; a drawn sequence's T1 / T3 / T4 / T5 from its checks
    function rulesOf(r) {
        if (r.rules) return r.rules;
        const seen = new Set(Q.fs.map((f) => f.lane));
        for (const c of r.checks || []) { const m = /\bT(\d)\b/.exec(c); if (m) seen.add('T' + m[1]); }
        return [...seen].sort().map((rule) => ({ rule, judged: true }));
    }
    // a control's plain name (names.json "controls"; its first part when the whole is not there), else its code name
    function controlWords(key) {
        const C = (S.names && S.names.controls) || {};
        const k = String(key || '');
        const head = k.split('/')[0];
        return C[k] || C[k.replace(/\/\{.*$/, '')] || C[head] || k;
    }
    // a finding as one sentence in the window's words; the judge's own words stay under it
    function findingWords(f) {
        if (!Q.watch) return f.what;
        const ctl = controlWords(f.key) + (f.count > 1 ? ` (${f.count} parts)` : '');
        const n = f.to - f.from + 1, frames = `${n} frame${n === 1 ? '' : 's'}`;
        if (f.rule === 'T7') return f.stored ? `A text of the page differs from its settled look while drawn in its place; ${f.what}.` : `A text of the page differs from its settled look while drawn in its place (${f.what.replace(/^.*: /, '')}).`;
        if (/^drawn with its art/.test(f.what)) return `${ctl} is drawn with its art for ${frames}, though both settled ends take its art away.`;
        const at = /^drawn at \((\d+), (\d+)\)/.exec(f.what);
        if (at) return `${ctl} is drawn at ${at[1]}, ${at[2]} for ${frames}, a place neither settled end draws it at.`;
        return `${ctl} is drawn for ${frames}; neither the screen before nor the screen after draws it.`;
    }
    const lower = (s) => s.replace(/^The /, 'the ');
    function framesWords(f) { return f.from === f.to ? `Frame ${f.from} (1 frame)` : `Frames ${f.from} to ${f.to} (${f.to - f.from + 1} frames${Q.rep.per_frame[f.to] ? `, ${(Q.rep.per_frame[f.to].t - Q.rep.per_frame[f.from].t).toFixed(2)} s` : ''})`; }

    // ---- the strip: built once per run, placed again when the view (the frames in view) or the size changes
    function buildStrip() {
        const r = Q.rep, lanes = $('lanes');
        lanes.textContent = '';
        const row = (label, cls) => {
            const l = document.createElement('div'); l.className = 'lab' + (cls ? ' ' + cls : ''); l.innerHTML = label;
            const t = document.createElement('div'); t.className = 'trk';
            lanes.append(l, t);
            return t;
        };
        Q.ruler = row('', ''); Q.ruler.classList.add('ruler');
        Q.lanesEv = row('What happened', 'quiet');
        Q.laneRows = [];
        const rules = rulesOf(r);
        const found = rules.filter((x) => Q.fs.some((f) => f.lane === x.rule));
        // a finding whose rule is not among the judged (a drawn sequence's T-rule named only by its findings) still gets its lane
        for (const f of Q.fs) if (!found.some((x) => x.rule === f.lane) && !rules.some((x) => x.rule === f.lane)) found.push({ rule: f.lane, judged: true });
        for (const x of found) {
            const n = Q.fs.filter((f) => f.lane === x.rule).length;
            Q.laneRows.push({ rule: x.rule, trk: row(`<span class="tri" aria-hidden="true"></span>${esc(checkName(x.rule))} <span class="c">${n}</span>`, '') });
        }
        for (const x of rules.filter((y) => !Q.fs.some((f) => f.lane === y.rule))) {
            const t = row(x.judged ? `<span class="ok" aria-hidden="true"></span>${esc(checkName(x.rule))}` : esc(checkName(x.rule)), 'quiet');
            t.innerHTML = `<span class="say" style="left:8px">${x.judged ? 'nothing found' + (x.why ? ` (${esc(x.why)})` : '') : 'not judged here' + (x.why ? ': ' + esc(x.why) : '')}</span>`;
        }
        Q.cursor = document.createElement('div'); Q.cursor.className = 'cursor';
        lanes.append(Q.cursor);
        // scrub: a press and drag on the ruler or a lane moves the line; the wheel zooms around the pointer, Shift moves
        lanes.onpointerdown = (e) => {
            const t = e.target.closest('.trk');
            if (!t || e.target.closest('.bar, .ptr, .dia')) return;
            const go = (ev) => { const k = frameAtX(t, ev.clientX); stopPlay(); show(k); };
            go(e);
            lanes.setPointerCapture(e.pointerId);
            lanes.onpointermove = (ev) => { if (ev.buttons & 1) go(ev); };
            lanes.onpointerup = () => { lanes.onpointermove = null; };
        };
        lanes.onwheel = (e) => {
            if (!e.target.closest('.trk')) return;
            e.preventDefault();
            const n = r.per_frame.length, [a, b] = Q.view, span = b - a;
            if (e.shiftKey || Math.abs(e.deltaX) > Math.abs(e.deltaY)) {
                const d = Math.round(span * 0.15 * Math.sign(e.deltaY || e.deltaX));
                setView(a + d, b + d);
            } else {
                const at = frameAtX(e.target.closest('.trk'), e.clientX);
                const z = e.deltaY > 0 ? 1.4 : 1 / 1.4;
                const ns = Math.max(Math.min(20, n - 1), Math.min(n - 1, Math.round(span * z)));
                const fa = span ? (at - a) / span : 0.5;
                setView(Math.round(at - fa * ns), Math.round(at - fa * ns) + ns);
            }
        };
        $('ovTrack').onpointerdown = (e) => {
            const box = $('ovTrack').getBoundingClientRect(), n = r.per_frame.length;
            const k = Math.max(0, Math.min(n - 1, Math.round(((e.clientX - box.left) / box.width) * (n - 1))));
            const span = Q.view[1] - Q.view[0];
            if (k < Q.view[0] || k > Q.view[1]) setView(k - (span >> 1), k - (span >> 1) + span);
            stopPlay(); show(k);
        };
        placeStrip();
        lookAt();
    }
    function frameAtX(trk, x) {
        const b = trk.getBoundingClientRect(), [a, z] = Q.view;
        return Math.max(0, Math.min(Q.rep.per_frame.length - 1, Math.round(a + ((x - b.left) / Math.max(1, b.width)) * (z - a))));
    }
    function setView(a, b) {
        const n = Q.rep.per_frame.length, span = Math.max(1, b - a);
        a = Math.max(0, Math.min(a, n - 1 - span)); b = Math.min(n - 1, a + span);
        Q.view = [a, b];
        placeStrip();
    }
    // the frames in view laid out on every lane: ticks, events, the settled end, the findings' marks (merged when closer than 8 px)
    function placeStrip() {
        if (!Q.rep || !Q.ruler) return;
        const r = Q.rep, n = r.per_frame.length, [a, b] = Q.view, span = Math.max(1, b - a);
        const W = Q.ruler.clientWidth || 600;
        const pc = (k) => (100 * (k - a)) / span;
        const inView = (k0, k1) => k1 >= a && k0 <= b;
        $('ovLab').textContent = a === 0 && b === n - 1 ? `All ${num(n)} frames in view` : `Frames ${num(a)} to ${num(b)} of ${num(n)} in view · the wheel zooms`;
        // the ruler: a tick every step frames, the step chosen so ticks stand 56 px or more apart
        const step = [1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000].find((s) => (s / span) * W >= 56) || 10000;
        let h = '';
        for (let k = Math.ceil(a / step) * step; k <= b; k += step) h += `<span class="tick" style="left:${pc(k)}%"><b>${num(k)}</b></span>`;
        Q.ruler.innerHTML = h;
        // what happened: a diamond per event (a press, a mark), a pale bar for the settled end
        h = '';
        if (r.settled && inView(r.settled[0], r.settled[1])) h += `<span class="settled" style="left:${pc(Math.max(a, r.settled[0]))}%;width:${pc(Math.min(b, r.settled[1])) - pc(Math.max(a, r.settled[0]))}%"></span><span class="say" style="left:calc(${pc(Math.max(a, r.settled[0]))}% + 4px)">settled</span>`;
        const evs = [];
        r.per_frame.forEach((p, k) => { if (p.events.length && k >= a && k <= b) evs.push([k, p.events]); });
        let lastX = -1e9;
        for (const [k, e] of evs.slice(0, 400)) {
            const x = (pc(k) / 100) * W;
            h += `<span class="dia" data-k="${k}" style="left:${pc(k)}%" title="frame ${k}: ${esc(e.map(eventWords).join('; '))}"></span>`;
            // its words where they fit: right of the diamond, else left of it, never over another event's words or the next diamond
            const words = Q.watch && Q.cur.name !== '*' && /^end /.test(e[0]) ? '' : eventWords(e[0]), tw = words.length * 6.6; // (a transition's end: the settled bar says it)
            if (words) {
                const nx = evs.find(([k2]) => k2 > k), nextX = nx ? (pc(nx[0]) / 100) * W : W;
                const left = x + 10 + tw <= Math.min(W, nextX - 8) ? x + 10 : x - 10 - tw;
                if (left > lastX + 8 && left >= 0 && (left > x || left + tw < x - 8)) { h += `<span class="say" style="left:${(100 * left) / W}%">${esc(words)}</span>`; lastX = Math.max(lastX, left + tw); }
            }
            lastX = Math.max(lastX, x + 6);
        }
        Q.lanesEv.innerHTML = h;
        for (const d of Q.lanesEv.querySelectorAll('.dia')) d.onclick = () => { stopPlay(); show(Number(d.dataset.k)); };
        // a lane per check: the findings' marks; marks closer than 8 px merge into one with a count (a click zooms into them)
        for (const L of Q.laneRows) {
            const fs = Q.fs.filter((f) => f.lane === L.rule && inView(f.from, f.to));
            const groups = [];
            for (const f of fs) {
                const x0 = (pc(Math.max(a, f.from)) / 100) * W, x1 = (pc(Math.min(b, f.to)) / 100) * W;
                const g = groups[groups.length - 1];
                if (g && x0 - g.x1 < 8) { g.fs.push(f); g.x1 = Math.max(g.x1, x1); } else groups.push({ fs: [f], x0, x1 });
            }
            h = '';
            let labelEnd = -1e9;
            for (const [gi, g] of groups.entries()) {
                const f = g.fs[0], one = g.fs.length === 1, sel = g.fs.some((x) => x.n - 1 === Q.sel);
                const wide = g.x1 - g.x0 >= 4;
                h += wide ? `<span class="bar${sel ? ' sel' : ''}" data-g="${g.fs.map((x) => x.n).join(',')}" style="left:${(100 * g.x0) / W}%;width:${(100 * (g.x1 - g.x0)) / W}%" title="${esc(one ? `${f.n}: ${checkName(f.rule)}, ${framesWords(f)}` : `${g.fs.length} findings`)}"></span>`
                    : `<span class="ptr${sel ? ' sel' : ''}" data-g="${g.fs.map((x) => x.n).join(',')}" style="left:${(100 * g.x0) / W}%" title="${esc(one ? `${f.n}: ${checkName(f.rule)}, ${framesWords(f)}` : `${g.fs.length} findings`)}"></span>`;
                // its words right of the mark, else left of it, else its number alone: never over another mark or label
                const next = gi + 1 < groups.length ? groups[gi + 1].x0 - 8 : W;
                const words = one ? `${f.n}  ${lower(Q.watch ? controlWords(f.key) : f.key || checkName(f.rule))}${f.to > f.from ? `, ${f.to - f.from + 1} frames` : ''}` : `×${g.fs.length}  findings ${g.fs[0].n} to ${g.fs[g.fs.length - 1].n}`;
                const tw = words.length * 6.6, right = (wide ? g.x1 : g.x0) + 10;
                let left = null, text = words;
                if (right + tw <= next && right > labelEnd) left = right;
                else if (g.x0 - 10 - tw > labelEnd && g.x0 - 10 - tw >= 0) left = g.x0 - 10 - tw;
                else if (right + 3 * 6.6 <= next && right > labelEnd) { left = right; text = one ? String(f.n) : `×${g.fs.length}`; }
                if (left !== null) {
                    h += `<span class="ml" style="left:${(100 * left) / W}%">${esc(text)}</span>`;
                    labelEnd = left + text.length * 6.6;
                }
            }
            L.trk.innerHTML = h;
            for (const m of L.trk.querySelectorAll('[data-g]')) m.onclick = (e) => {
                e.stopPropagation();
                const ns = m.dataset.g.split(',').map(Number);
                if (ns.length === 1) { select(ns[0] - 1, true); return; }
                const sub = ns.map((x) => Q.fs[x - 1]);
                setView(Math.min(...sub.map((x) => x.from)) - 5, Math.max(...sub.map((x) => x.to)) + 5);
            };
        }
        // the overview: the whole sequence with every finding, the frames in view, the line
        h = '';
        const all = (k) => (n > 1 ? (100 * k) / (n - 1) : 0);
        for (const f of Q.fs) h += f.to > f.from ? `<span class="span" style="left:${all(f.from)}%;width:${Math.max(0.3, all(f.to) - all(f.from))}%"></span>` : `<span class="pip" style="left:${all(f.from)}%"></span>`;
        if (a > 0 || b < n - 1) h += `<span class="win" style="left:${all(a)}%;width:${all(b) - all(a)}%"></span>`;
        h += `<span class="now" id="ovNow" style="left:${all(Q.k)}%">${num(Q.k)}</span>`;
        $('ovTrack').innerHTML = h;
        placeCursor();
    }
    function placeCursor() {
        if (!Q.rep || !Q.cursor) return;
        const [a, b] = Q.view, n = Q.rep.per_frame.length;
        const lanes = $('lanes'), t = Q.ruler;
        const inView = Q.k >= a && Q.k <= b;
        Q.cursor.hidden = !inView;
        if (inView) Q.cursor.style.left = (t.offsetLeft + ((Q.k - a) / Math.max(1, b - a)) * t.clientWidth) + 'px';
        const now = $('ovNow');
        if (now) { now.style.left = (n > 1 ? (100 * Q.k) / (n - 1) : 0) + '%'; now.textContent = num(Q.k); }
        void lanes;
    }
    function eventWords(e) {
        const m = /^(begin|end) (.+)$/.exec(e);
        if (m && Q.watch) return m[1] === 'begin' ? (Q.cur.name === '*' ? transitionWords(m[2]) : 'the press') : `${transitionWords(m[2])}: end`;
        return e;
    }
    // the frames worth a look: each finding's flagged frame (the place outlined), then the settled end
    async function lookAt() {
        const box = $('looks'), r = Q.rep, gen = (Q.lookGen = (Q.lookGen || 0) + 1);
        box.textContent = '';
        const items = Q.fs.slice(0, 10).map((f) => ({ k: picFrame(f.from, f.to, 1), f, words: `${f.n} · ${f.from === f.to ? 'frame ' + f.from : `frames ${f.from} to ${f.to}`}` }));
        if (r.settled) items.push({ k: picFrame(r.settled[1], r.settled[0], -1), f: null, words: `Settled · frames ${r.settled[0]} to ${r.settled[1]}` });
        if (Q.fs.length > 10) items.push({ k: -1, words: `${Q.fs.length - 10} more in the list` });
        for (const it of items) {
            const fig = document.createElement('figure'), cv = document.createElement('canvas');
            cv.width = 16; cv.height = 10;
            fig.append(cv, Object.assign(document.createElement('figcaption'), { textContent: it.words }));
            if (it.k >= 0) fig.onclick = () => { if (it.f) select(it.f.n - 1, true); else { stopPlay(); show(it.k); } };
            if (it.f) fig.dataset.n = String(it.f.n);
            box.append(fig);
            if (it.k < 0) { cv.hidden = true; continue; }
            const c = await frameCanvas(it.k);
            if (gen !== Q.lookGen) return;
            if (!c) { cv.hidden = true; fig.querySelector('figcaption').textContent += ' (no picture kept)'; continue; }
            cv.width = c.width; cv.height = c.height;
            const g = cv.getContext('2d');
            g.drawImage(c, 0, 0);
            if (it.f && it.f.box) outline(g, it.f, c.step || 1, c.height, false);
        }
        markLooks();
    }
    function markLooks() { for (const f of $('looks').querySelectorAll('figure[data-n]')) f.classList.toggle('on', Number(f.dataset.n) - 1 === Q.sel); }
    // the frame in [from, to] nearest `from` the run kept a picture of (a drawn sequence draws every frame); dir -1 searches down
    function picFrame(from, to, dir) {
        const pf = Q.rep.per_frame, ok = (k) => k >= 0 && k < pf.length && (!Q.watch || pf[k].pic);
        if (ok(from)) return from;
        if (dir > 0) { for (let k = from; k <= to; k++) if (ok(k)) return k; }
        else { for (let k = from; k >= to; k--) if (ok(k)) return k; }
        return -1;
    }
    // frame k as a picture: a watcher's run's own (cut from its sheet), or drawn by the program and this window's renderer
    function frameCanvas(k) {
        if (Q.cache.has(k)) return Q.cache.get(k);
        const p = (async () => {
            const pf = Q.rep.per_frame[k];
            if (Q.watch) {
                if (!pf || !pf.pic) return null;
                const url = `/api/seqimg?seq=${encodeURIComponent(Q.cur.rel)}&k=${k}`;
                let img;
                try { const b = await (await get(url)).blob(); img = await createImageBitmap(b); } catch (e) { return null; }
                const [x, y, w, h] = pf.pic.crop;
                const c = document.createElement('canvas'); c.width = w; c.height = h;
                c.getContext('2d').drawImage(img, x, y, w, h, 0, 0, w, h);
                c.step = pf.pic.step; c.game = pf.pic.game;
                return c;
            }
            if (!sizeR) return null;
            let res;
            try { res = await (await fetch('/api/seqframe?k=' + k, { cache: 'no-store' })).json(); } catch (e) { return null; }
            if (!res.ok) return null;
            try {
                if (S.sizeAtlas !== res.atlas) { const a = await atlasOf(res.atlas); sizeR.setAtlas(a.atlas, a.img); S.sizeAtlas = res.atlas; }
                sizeR.draw(FLDL.validate(res.list).list, res.w, res.h, { background: [0, 0, 0], stretch: false, enabled });
                const px = sizeR.pixels();
                const c = document.createElement('canvas'); c.width = res.w; c.height = res.h;
                c.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(px.buffer), res.w, res.h), 0, 0);
                c.step = 1;
                return c;
            } catch (e) { return null; }
        })();
        Q.cache.set(k, p);
        return p;
    }
    // a finding's place as a drafting mark (344_ 2.8): four corner brackets, white with a black casing, its number in a white tag
    function outline(g, f, step, H, big) {
        const [x0, y0, x1, y1] = f.box.map((v) => v / step);
        const lw = Math.max(1, Math.round(H / (big ? 300 : 160)));
        const c = Math.max(4 * lw, Math.min(x1 - x0, y1 - y0) / 4, 6);
        const cased = (fn) => { g.lineWidth = 3 * lw; g.strokeStyle = '#000'; fn(); g.lineWidth = lw; g.strokeStyle = '#fff'; fn(); };
        g.save();
        cased(() => {
            g.beginPath();
            for (const [x, y, sx, sy] of [[x0, y0, 1, 1], [x1, y0, -1, 1], [x0, y1, 1, -1], [x1, y1, -1, -1]]) { g.moveTo(x + sx * c, y); g.lineTo(x, y); g.lineTo(x, y + sy * c); }
            g.stroke();
        });
        const fs = Math.max(9, Math.round(H / (big ? 36 : 14)));
        g.font = `600 ${fs}px "Segoe UI", system-ui, sans-serif`; g.textBaseline = 'middle';
        const tag = `▲ ${f.n}`, tw = g.measureText(tag).width + fs * 0.6;
        const tx = Math.min(x1 + 2 * lw, g.canvas.width - tw), ty = Math.max(0, Math.min(y0, g.canvas.height - fs * 1.4));
        g.fillStyle = '#000'; g.fillRect(tx - lw, ty - lw, tw + 2 * lw, fs * 1.4 + 2 * lw);
        g.fillStyle = '#fff'; g.fillRect(tx, ty, tw, fs * 1.4);
        g.fillStyle = '#000'; g.fillText(tag, tx + fs * 0.3, ty + fs * 0.72);
        g.restore();
    }
    // a finding picked (in the list, the strip or the frames worth a look): the line goes to its first frame, its marks are
    // outlined, the list shows it, and Compare's three frames follow it
    function select(i, go) {
        if (i < 0 || i >= Q.fs.length) return;
        Q.sel = i;
        placeStrip();
        markLooks();
        for (const d of $('report').querySelectorAll('.finding[data-i]')) d.classList.toggle('on', Number(d.dataset.i) === i);
        const el = $('report').querySelector(`.finding[data-i="${i}"]`);
        if (el) el.scrollIntoView({ block: 'nearest' });
        const f = Q.fs[i];
        if (f.from < Q.view[0] || f.to > Q.view[1]) { const span = Q.view[1] - Q.view[0]; setView(f.from - (span >> 2), f.from - (span >> 2) + span); }
        if (go) { stopPlay(); const pk = Q.watch ? picFrame(f.from, f.to, 1) : f.from; show(pk >= 0 ? pk : f.from); }
    }
    function stopPlay() { if (Q.playing) { Q.playing = false; playIcon(); } }
    function checkName(rule) { return (S.names && S.names.checks && S.names.checks[rule]) || rule; }
    // the right column for a sequence (344_ 2.3): the verdict, the findings in time order (what, which frames, the sentence, where
    // else), "Checked and clean", "Not judged here" (always), "This run"
    function seqReport() {
        paneFor(false); // (a sequence is HUD 2's recording, whichever HUD the sentence names: 346_ "FINISH" said so)
        const r = Q.rep, n = Q.fs.length;
        const agree = r.agree ? ` · the same in ${r.agree[0]} of ${r.agree[1]} run${r.agree[1] === 1 ? '' : 's'}` : '';
        $('verdict').innerHTML = (n ? '<span class="tri" aria-hidden="true"></span>' : r.exit === 0 ? '<span class="ok" aria-hidden="true"></span>' : '') +
            `<div>${n ? `<b>${n} new</b> · 0 known` : `<b>${esc(Q.cur.result.word)}</b> · 0 known`}<div class="t2">${num(r.frames)} frames${agree}</div></div>`;
        let h = '';
        if (r.error) h += `<div class="err">${esc(r.error)}</div>`;
        h += Q.fs.slice(0, 60).map((f, i) =>
            `<div class="finding${i === Q.sel ? ' on' : ''}" data-i="${i}"><span class="n"><span class="tri" aria-hidden="true"></span> ${f.n}</span><div>` +
            `<div class="fh"><b>${esc(checkName(f.lane))}</b><button type="button" class="btn small" data-show="${i}">Show</button></div>` +
            `<small>${esc(framesWords(f))}${f.lane !== f.rule ? ` · also ${esc(f.rule.split('+').filter((x) => x !== f.lane).map(checkName).join(', ').toLowerCase())}` : ''}</small>` +
            `<div class="say">${esc(findingWords(f))}</div>` +
            (f.also && f.also.length ? `<small>Also at ${esc(f.also.map((t) => lower(transitionWords(t)).replace(/^(opening|closing|leaving) /i, (m) => m.toLowerCase())).join(', '))}.</small>` : '') +
            `<small class="code" title="${esc(f.key)}">${esc(f.key.length > 90 ? f.key.slice(0, 88) + '…' : f.key)} · ${esc(f.rule)}${f.box ? '' : ' · no place given by this check'}</small></div></div>`).join('');
        if (n > 60) h += `<div class="t3">${n - 60} more: the strip has them all (the command line lists them too).</div>`;
        const rules = rulesOf(r);
        const clean = rules.filter((x) => x.judged && !Q.fs.some((f) => f.lane === x.rule));
        if (clean.length) h += '<h4>Checked and clean</h4>' + clean.map((x) => `<div class="clean"><span class="ok" aria-hidden="true"></span>${esc(checkName(x.rule))}</div>`).join('');
        if (r.checks && r.checks.length) h += '<h4>Checked</h4><ul>' + r.checks.map((c) => `<li>${esc(c)}</li>`).join('') + '</ul>';
        $('report').innerHTML = h;
        for (const d of $('report').querySelectorAll('.finding[data-i]')) d.addEventListener('click', () => select(Number(d.dataset.i), true));
        // not judged here: what these checks cannot see, the rules not judged, the run's notes; then how the run was made
        const not = [];
        if (Q.watch) not.push(r.engine ? 'The engine’s walk has no picture: the frames are drawn from its records without texts, icons or 3D views.'
            : 'HUD 2’s own drawing and the 3D room: these checks read the game’s windows only.', 'A window shown and hidden again inside one frame.');
        else not.push(Q.cur.kind === 'clip' ? 'Each frame is the recorded frame drawn again by the bench.' : 'A timeline: the bench steps HUD 2 by itself from a recorded state; the game is not running. Hatched views are not drawn.');
        for (const x of rules.filter((y) => !y.judged)) not.push(`${checkName(x.rule)}: ${x.why || 'not judged'}.`);
        let t = '<ul>' + not.concat(r.notes).map((l) => `<li>${esc(l)}</li>`).join('') + '</ul>';
        if (Q.watch) t += `<h4>This run</h4><div class="runline">${esc(r.made)}${r.time ? ', ' + esc(when(r.time)) : ''}. ${r.agree && r.agree[1] > 1 ? `The runs beside it: ${r.agree[0]} of ${r.agree[1]} found the same.` : 'No run beside it to agree with.'}</div><div class="t3 small">${esc(Q.cur.run)}</div>`;
        $('truth').innerHTML = t;
    }
    function frameLine(k) {
        const p = Q.rep.per_frame[k];
        const marks = Q.fs.filter((f) => k >= f.from && k <= f.to).map((f) => f.n);
        const at = p.t >= 0 ? `${p.t.toFixed(2)} s` : '';
        return `frame ${k}${p.n !== undefined ? ` (traced frame ${p.n})` : ''} · ${at}` + (p.events.length ? ` · ${p.events.map(eventWords).join('; ')}` : '') +
            (p.level1 ? ` · against the game: ${p.level1}` : '') + (p.facts ? ` · ${p.facts}` : '') + (marks.length ? ` · holds finding${marks.length > 1 ? 's' : ''} ${marks.join(', ')}` : '');
    }
    // shows frame k: a watcher's run's own picture, or drawn by the program (one at a time; a newer ask replaces a waiting one)
    async function show(k) {
        if (!Q.rep) return;
        k = Math.max(0, Math.min(Q.rep.per_frame.length - 1, k | 0));
        Q.k = k;
        const pf = Q.rep.per_frame, ev = pf.findIndex((p) => p.events.length);
        $('seqK').value = String(k);
        $('seqAt').textContent = `of 0 to ${num(pf.length - 1)}` + (ev >= 0 && k >= ev && pf[k].t !== undefined ? ` · ${(pf[k].t - pf[ev].t).toFixed(2)} s after ${Q.watch && Q.cur.name !== '*' ? 'the press' : 'the first event'}` : ` · ${pf[k].t.toFixed(2)} s`);
        if (k < Q.view[0] || k > Q.view[1]) { const span = Q.view[1] - Q.view[0]; setView(k - (span >> 1), k - (span >> 1) + span); }
        placeCursor();
        if (Q.watch) { await showPic(k); return; }
        if (S.mode === 'compare') { render(); return; }
        if (Q.busy) { Q.want = k; return; }
        Q.busy = true;
        try {
            const res = await (await fetch('/api/seqframe?k=' + k, { cache: 'no-store' })).json();
            if (!res.ok) {
                if (Q.cur && Q.cur.subject === 'reticle') { // (no picture: its facts only; no stamp stands for a picture not shown)
                    for (const v of Object.values(views)) v.fig.hidden = true;
                    $('stamps').innerHTML = ''; $('capLeft').textContent = `This timeline draws no picture: the reticle’s facts only · ${frameLine(k)}`;
                }
                else say(`Frame ${k} not drawn: ${res.error}`);
            } else if (await loadAtlas(res.atlas)) {
                const list = FLDL.validate(res.list).list;
                const p = Q.rep.per_frame[k];
                const t = Q.cur.kind === 'clip' && p && /^EQUAL/.test(p.level1 || '') ? 'proven' : 'not_proven';
                S.last = { res: { w: res.w, h: res.h }, before: list, after: list, trust: { A: t, B: t } };
                Q.panel = res.panel || null;
                render();
            }
        } catch (e) { say(`The bench program did not answer: ${e.message || e}`); }
        Q.busy = false;
        if (Q.want >= 0) { const w = Q.want; Q.want = -1; if (w !== Q.k || !Q.playing) show(w); }
    }
    // a watcher's frame: its picture when the run kept one, else the nearest kept frame before it, dimmed and said so
    async function showPic(k) {
        let kk = picFrame(k, 0, -1);
        if (kk < 0) kk = picFrame(k, Q.rep.per_frame.length - 1, 1);
        const c = kk >= 0 ? await frameCanvas(kk) : null;
        if (k !== Q.k || !Q.watch) return;
        const r = Q.rep;
        S.last = { res: { w: c ? c.width : r.w, h: c ? c.height : r.h }, before: null, after: null, trust: null, pic: c, picK: kk, step: c ? c.step : 1 };
        render();
    }
    function dtOf() { const p = Q.rep.per_frame; return p.length > 1 ? Math.max(0.001, (p[p.length - 1].t - p[0].t) / (p.length - 1)) : 1 / 60; }
    function tick() {
        if (!Q.playing || !Q.rep) return;
        const n = Q.rep.per_frame.length;
        const k = Q.playFrom + Math.floor(((performance.now() - Q.playAt) / 1000) * Q.speed / dtOf());
        if (k >= n - 1) { show(n - 1); Q.playing = false; playIcon(); return; }
        if (k !== Q.k && !Q.busy) show(k);
        requestAnimationFrame(tick);
    }
    function play() {
        if (!Q.rep) return;
        Q.playing = !Q.playing;
        playIcon();
        if (Q.playing) {
            if (Q.k >= Q.rep.per_frame.length - 1) Q.k = 0;
            Q.playFrom = Q.k, Q.playAt = performance.now();
            requestAnimationFrame(tick);
        }
    }
    function step(d) { stopPlay(); show(Q.k + d); }
    // the next (or the previous) finding from the line: its first frame, and it is selected
    function nextMark(dir) {
        if (!Q.fs.length) return;
        const d = dir || 1;
        let i = d > 0 ? Q.fs.findIndex((f) => f.from > Q.k) : Q.fs.map((f) => f.from < Q.k).lastIndexOf(true);
        if (i < 0) i = d > 0 ? 0 : Q.fs.length - 1;
        select(i, true);
    }
    $('seqPlay').addEventListener('click', play);
    $('seqPrev').addEventListener('click', () => step(-1));
    $('seqNext').addEventListener('click', () => step(1));
    $('seqFirst').addEventListener('click', () => step(-Q.k));
    $('seqNextMark').addEventListener('click', () => nextMark(1));
    $('seqPrevMark').addEventListener('click', () => nextMark(-1));
    $('seqK').addEventListener('change', () => { const v = Number($('seqK').value); if (isFinite(v)) { stopPlay(); show(v); } });
    for (const b of $('speedSeg').querySelectorAll('button')) b.addEventListener('click', () => {
        Q.speed = Number(b.dataset.v); segSet('speedSeg', b.dataset.v);
        if (Q.playing) { Q.playFrom = Q.k; Q.playAt = performance.now(); }
    });
    $('seqAgain').addEventListener('click', () => { stopPlay(); show(0).then(() => play()); });
    $('seqLink').addEventListener('click', async () => {
        const link = `${location.origin}/#seq=${encodeURIComponent(Q.cur.rel)}&k=${Q.k}${Q.sel >= 0 ? `&f=${Q.sel + 1}` : ''}${S.mode === 'compare' ? '&view=compare' : ''}`;
        try { await navigator.clipboard.writeText(link); $('status').textContent = 'link copied: ' + link; } catch (e) { $('status').textContent = 'the link (not copied: ' + (e.message || e) + '): ' + link; }
    });
    window.addEventListener('resize', () => placeStrip());
    document.addEventListener('keydown', (e) => {
        if (!Q.rep || $('strip').hidden) return;
        const t = e.target;
        if (!inPicture(t) || typing(t) || e.ctrlKey || e.altKey || e.metaKey) return;
        const big = e.shiftKey ? 10 : 1;
        if (e.key === 'ArrowRight') { e.preventDefault(); step(big); }
        else if (e.key === 'ArrowLeft') { e.preventDefault(); step(-big); }
        else if (e.key === ' ') { e.preventDefault(); play(); }
        else if (e.key === 'Home') { e.preventDefault(); step(-Q.k); }
        else if (e.key === 'End') { e.preventDefault(); step(Q.rep.per_frame.length - 1 - Q.k); }
        else if (actionOf(e.key.toLowerCase()) === 'n' && prefs.letters !== false) nextMark(e.shiftKey ? -1 : 1);
    });

    // ---------------------------------------------------------------- the window is open
    async function ping() {
        try { await fetch('/api/ping', { cache: 'no-store' }); $('gone').hidden = true; }
        catch (e) { $('gone').hidden = false; }
    }
    setInterval(ping, 3000);
    ping();
    // closing (or reloading) the window: the program ends 3 s later unless a ping says it was a reload
    window.addEventListener('pagehide', () => { fetch('/api/bye', { method: 'POST', keepalive: true }).catch(() => 0); });

    // what bench_edit.js (audit 321_ B6: the handles, Keep, the HUD code's reloads) works with
    // (pick: one moment by its file, as a click on it does: the hidden-window test's way in, tests\game\bench_parity.ps1)
    async function pick(rel) {
        const rec = S.records.find((r) => r.rel === rel);
        if (!rec) return false;
        leaveSeq(); leavePage();
        const { input, base } = splitInput(rec.state);
        S.run = rec.run; $('run').value = rec.run;
        S.key = base + (rec.frame ? ` (frame ${rec.frame + 1})` : '');
        S.input = input; S.screen = rec.size; S.screenChosen = true;
        listLib();
        await pickRecord();
        return true;
    }
    function showWithChange() { if (S.mode !== 'one') setMode('one'); S.one = 'B'; segSet('oneSeg', 'B'); render(); }
    // the HUD the sentence shows: HUD 2 or the game's own (remembered); Compare's partners follow it
    function setHud(h) {
        S.hud = h === 'game' ? 'game' : 'hud2';
        prefs.hud = S.hud; savePrefs();
        $('hudSel').value = S.hud; fitSelect($('hudSel'));
        if (S.hud === 'game' && S.partner === 'classic') S.partner = 'hud2';
        if (S.hud === 'hud2' && (S.partner === 'hud2' || S.partner === 'gameframe')) S.partner = 'classic';
        modeAllowed();
        render();
        rightColumn();
    }
    // a picture of the game's own HUD arrived (bench_classic.js): its size, the rulers, the stamps and what differs, again
    function pictureReady() {
        const P = plan();
        if (!S.last || !P.main) return;
        layout(); stamps(P);
        if (S.mode === 'compare') comparePlaces(P, S.last.res.w, S.last.res.h);
        const k = P.figs.find((f) => f === 'C' || f === 'G'), src = k && source(k);
        if (src && !Q.playing && (!S.lensAt || S.lensAt.k === k)) { const c = nearestInk(src); drawLens(src, c.x, c.y, k); }
    }
    window.BENCH = { S, views, draw, render, askText, current, setLay, say, esc, get, loadLayout, pick, inSequence: () => !!(Q.cur || S.page),
        plan, pictureReady, listPartners, gameHud, pickRecord, setHud, fitSelect,
        setMode, showWithChange, tab, Stamp, inPicture, feet, changeCount, listLayout, listSettings, layoutWords, listUsed,
        // (the time strip, for the hidden-window test: tests\game\bench_parity.ps1 -Window)
        seq: () => (Q.rep ? { rel: Q.cur.rel, k: Q.k, sel: Q.sel, view: Q.view.slice(), frames: Q.rep.per_frame.length, findings: Q.fs.map((f) => [f.n, f.lane, f.from, f.to]),
            lanes: [...document.querySelectorAll('#lanes .lab')].map((l) => l.textContent.trim()).filter((x) => x), marks: document.querySelectorAll('#lanes .bar, #lanes .ptr').length,
            list: [...document.querySelectorAll('#report .finding[data-i]')].map((d) => d.querySelector('.n').textContent.trim()), trio: [...document.querySelectorAll('#trio figcaption')].map((c) => c.textContent),
            enlarged: document.querySelectorAll('#trio > figure:nth-child(n+5) canvas').length } : null),
        runSeqRel: async (rel) => { const s = Q.list.find((x) => x.rel === rel); if (!s) return false; if (s.kind === 'watch') $('watchRun').value = s.run; await runSeq(s); return true; },
        select, show: (k) => show(k), setView,
        // (bench_more.js: Find or do anything, the links, Review, the states)
        place, Q, prefs, savePrefs, plain, transitionWords, seqItem, layoutWords, keyOf, LETTERS, KEYS, listKeys, runSeq, showPage, leaveSeq, leavePage,
        checkName, segSet, link: linkNow, atlasOf, offscreen: () => sizeR, enabled };
    // a link to exactly this view (344_ 2.9: "Copy a link"): the moment, page or sequence and frame, and the view's choices
    function linkNow() {
        const p = new URLSearchParams();
        if (S.place === 'review') p.set('place', 'review');
        else if (S.place === 'design' && window.BENCH_DESIGN) return BENCH_DESIGN.link();
        else if (Q.cur) { p.set('seq', Q.cur.rel); p.set('k', String(Q.k)); if (Q.sel >= 0) p.set('f', String(Q.sel + 1)); }
        else if (S.page) p.set('page', S.page);
        else { const c = current(); if (c) p.set('rec', c.rel); }
        if (S.place !== 'review') {
            if (S.mode !== 'one') p.set('view', S.mode);
            if (S.mode === 'compare') { p.set('cmp', S.cmp); p.set('partner', S.partner); }
            if (S.zoom !== 'fit') p.set('zoom', S.zoom);
            if (S.screenChosen && !Q.cur && !S.page) p.set('size', S.screen);
            const t = document.querySelector('.tabs button.on'); if (t && t.dataset.tab !== 'Findings') p.set('tab', t.dataset.tab);
        }
        return `${location.origin}/#${p.toString()}`;
    }

    (async () => {
        try {
            applyTheme();
            const about = await (await get('/api/about')).json();
            if (!about.ok) throw new Error(about.error);
            S.about = about; S.names = about.names;
            document.title = S.names.app; $('appName').textContent = S.names.app;
            // the HUD shown (346_ "FINISH"): HUD 2, or the game's own HUD (drawn by the classic drawer from a game's records); the
            // choice is remembered (prefs.hud)
            S.hud = prefs.hud === 'game' ? 'game' : 'hud2';
            $('hudSel').append(new Option(about.hud, 'hud2'), new Option('the game’s own HUD', 'game'));
            $('hudSel').value = S.hud;
            $('gameSel').append(new Option(about.game, about.game));
            // the game picker (unit 5, bench_more.js): the last choice of each opens it
            for (const id of ['hudSel', 'gameSel']) {
                $(id).append(new Option(id === 'hudSel' ? 'another HUD...' : 'another game...', '*pick'));
                $(id).addEventListener('change', () => {
                    if ($(id).value === '*pick') { $(id).value = id === 'hudSel' ? S.hud : $(id).options[0].value; fitSelect($(id)); place('games'); return; }
                    if (id === 'hudSel') setHud($(id).value);
                });
            }
            await Promise.all([loadLayout(), listVariants(), loadSeqs(), loadGens(), loadScenes()]);
            // a link's state (a test's way in, the command line's twin of the clicks): #gen=no_shield,longest picks cases,
            // #find=shield fills the fields' search, #page=<scene rel> draws a page, #seq=<rel>&k=<frame> a sequence's frame,
            // #view=compare|sizes, #cmp=side|flip|slider|diff, #partner=before|exact|variant:<name>, #zoom=fit|1|2
            const h = new URLSearchParams(location.hash.slice(1));
            if (h.get('gen')) { S.gensOn = h.get('gen').split(',').filter((g) => S.gens.some(([n]) => n === g)); syncGens(); }
            if (h.get('find')) { $('fieldFind').value = h.get('find'); tab('State'); }
            if (/^\d+x\d+$/.test(h.get('size') || '')) { S.screen = h.get('size'); S.screenChosen = true; }
            if (/^(side|flip|slider|diff)$/.test(h.get('cmp') || '')) { S.cmp = h.get('cmp'); segSet('cmpSeg', S.cmp); }
            if (h.get('partner')) { S.partner = h.get('partner'); listPartners(); }
            if (/^(fit|1|2)$/.test(h.get('zoom') || '')) { S.zoom = h.get('zoom'); segSet('zoomSeg', S.zoom); }
            if (/^(compare|sizes)$/.test(h.get('view') || '')) setMode(h.get('view'));
            if (h.get('tab')) tab(h.get('tab'));
            await loadRecords();
            // #rec=<recorded state rel>: that moment (at its own size unless #size says another)
            if (h.get('rec') && S.records.some((r) => r.rel === h.get('rec'))) { const size = h.get('size'); await pick(h.get('rec')); if (/^\d+x\d+$/.test(size || '')) { S.screen = size; S.screenChosen = true; await pickRecord(); } }
            const pg = h.get('page') && S.scenes.find((x) => x.rel === h.get('page'));
            if (pg) { $(pg.nn ? 'nnRun' : 'pageRun').value = pg.group; await showPage(pg); }
            const s = h.get('seq') && Q.list.find((x) => x.rel === h.get('seq'));
            if (s) {
                if (s.kind === 'watch') $('watchRun').value = s.run;
                await runSeq(s);
                // #f=<n>: finding n picked (its first frame), else #k=<frame>
                if (Number(h.get('f')) >= 1) select(Number(h.get('f')) - 1, true);
                else if (h.get('k')) await show(Number(h.get('k')));
            }
            // #place=review[&run=<id>]: Review, a run picked (bench_more.js)
            window.dispatchEvent(new CustomEvent('bench:ready', { detail: h }));
        }
        catch (e) { say(`The bench program did not answer: ${e.message || e}`); }
    })();
})();
