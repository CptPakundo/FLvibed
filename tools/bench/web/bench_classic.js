/* The HUD Bench's window: the game's own HUD (audit 346_ "FINISH"; 326_ E2 / E4). The library's group "The game's own HUD" lists
   every capture on disk that holds the game's interface records (/api/classics: the recorded moments and the engine's recorded
   walks); the picture is the classic drawer's (/api/classic: `flbench classic frame --records-only` through the focus-safe
   launcher, nofocus.h) in the game chosen at the sentence's screen size, stamped Proven only where that game has a proof set.
   Shown when the sentence says "the game's own HUD", or as Compare's partner beside HUD 2 (one compare control: bench.js plan()
   puts C, the game's own HUD, and G, the game's own frame as recorded, beside B). Every request has its row in
   tools\bench\actions.tsv and its `flbench do` twin (tests\game\bench_parity.ps1). */
(function () {
    'use strict';
    const $ = (id) => document.getElementById(id);
    const B = window.BENCH;
    const esc = B.esc;
    // st: the frame's state as the classic model takes it (/api/classicstate), for the State tab; ed: its edits (the parts hidden,
    // the texts changed), kept for one frame of one capture (their numbers are that frame's)
    const C = { caps: [], proven: false, proof: '', sel: null, run: 'moments', key: '', info: null, error: '', gen: 0, gkey: '', loaded: false,
        st: null, stKey: '', stErr: '', ed: { hide: new Set(), text: new Map(), of: '' }, partFind: '' };
    const sizeWords = (s) => String(s).replace('x', ' × ');

    // ---------------------------------------------------------------- the captures, in plain words
    function capName(c) {
        const p = c.rel.split('\\');
        if (c.group === 'walk') return `${p[p.length - 3].replace(/_\d{4}-\d\d-\d\d$/, '')} ${p[p.length - 2].replace(/_\d+x\d+b?$/, '')}`;
        const i = p.indexOf('runs');
        const parts = p.slice(i + 2).filter((x) => !/^\d+x\d+$/.test(x)).map((x) => x.replace(/^\d{4}-\d\d-\d\d_/, ''));
        return parts.join(' ');
    }
    function capWhere(c) { return c.group === 'walk' ? 'an engine walk' : c.underHud2 ? 'recorded under HUD 2' : 'recorded with the game’s own HUD'; }
    const find = (rel) => C.caps.find((c) => c.rel === rel);
    function tagOf(c, f) { const t = (c.tags || [])[f] || ''; return t ? `${B.transitionWords(t.split('+')[0])}, frame ${t.split('+')[1]} after it began` : ''; }

    async function load() {
        let res;
        try { res = await (await fetch('/api/classics', { cache: 'no-store' })).json(); } catch (e) { res = { ok: false, error: e.message || String(e) }; }
        if (!res.ok) { $('classicRows').innerHTML = `<div class="lrow more">${esc(res.error)}</div>`; return; }
        C.caps = res.captures; C.proven = res.proven; C.proof = res.proof; C.loaded = true;
        const was = B.prefs.classic;
        if (was && find(was.rel) && was.frame < find(was.rel).frames) C.sel = { rel: was.rel, frame: was.frame };
        if (!C.sel) { const d = defaultCap(); if (d) C.sel = { rel: d.rel, frame: 0 }; }
        const sel = $('classicRun');
        sel.textContent = '';
        const moments = C.caps.filter((c) => c.group === 'moment');
        sel.append(new Option(`Recorded moments (${moments.length})`, 'moments'));
        for (const c of C.caps.filter((x) => x.group === 'walk').reverse()) sel.append(new Option(`Walk: ${capName(c)}, ${sizeWords(c.size)} (${c.frames} frames)`, c.rel));
        const cur = C.sel && find(C.sel.rel);
        C.run = cur && cur.group === 'walk' ? cur.rel : 'moments';
        sel.value = C.run;
        $('classicCount').textContent = `${moments.length} moments · ${C.caps.length - moments.length} walks`;
        list();
        if (B.S.hud === 'game') B.setHud('game'); // (the HUD remembered from the last start: its views and choices)
        else if (B.S.mode === 'compare' && B.S.partner === 'classic') B.render();
    }
    // the first moment recorded with the game's own HUD at the screen size open now, else any
    function defaultCap() {
        const own = C.caps.filter((c) => c.group === 'moment' && !c.underHud2);
        return own.find((c) => c.size === B.S.screen) || own[0] || C.caps[0] || null;
    }
    function list() {
        const box = $('classicRows'), q = $('libFind').value.trim().toLowerCase();
        if (!C.loaded) return;
        box.textContent = '';
        const f = B.S.libFilter;
        const rows = [];
        if (C.run === 'moments') {
            if (f !== 'seqs' && f !== 'new')
                for (const c of C.caps.filter((x) => x.group === 'moment'))
                    rows.push({ name: `${capName(c)}, ${sizeWords(c.size)}`, meta: `${c.frames} frame${c.frames === 1 ? '' : 's'}`, on: C.sel && C.sel.rel === c.rel, title: `${capWhere(c)}: ${c.rel}`, rel: c.rel, frame: 0 });
        } else {
            const c = find(C.run);
            if (c && f !== 'moments' && f !== 'new') {
                // a walk: its transitions, each opening at its first frame
                const seen = new Map();
                (c.tags || []).forEach((t, i) => { const k = (t || '?').split('+')[0]; if (!seen.has(k)) seen.set(k, { first: i, n: 0 }); seen.get(k).n++; });
                for (const [k, v] of seen) rows.push({ name: k === '?' ? 'frames with no transition named' : B.transitionWords(k), meta: `${v.n} frames`, on: C.sel && C.sel.rel === c.rel && (c.tags[C.sel.frame] || '?').split('+')[0] === k, title: `${c.rel}, frames ${v.first} on`, rel: c.rel, frame: v.first, seq: true });
            }
        }
        const shown = rows.filter((r) => !q || r.name.toLowerCase().includes(q));
        for (const r of shown) {
            const b = document.createElement('button');
            b.type = 'button';
            b.className = 'lrow' + (r.on && B.gameHud() ? ' on' : '');
            b.title = r.title;
            b.innerHTML = `<span class="ic${r.seq ? ' seq' : ''}" aria-hidden="true"></span><span class="nm">${esc(r.name)}</span><span class="m">${esc(r.meta)}</span>`;
            b.addEventListener('click', () => { pick(r.rel, r.frame); $('pictureArea').focus({ preventScroll: true }); });
            box.append(b);
        }
        if (!shown.length) box.innerHTML = `<div class="lrow more">${C.caps.length ? 'No match.' : 'No recording of the game’s own HUD on this PC.'}</div>`;
    }
    $('classicRun').addEventListener('change', () => { C.run = $('classicRun').value; list(); });
    // (the search and the filter: bench.js listLib() lists these rows too, before it counts what matched)

    // a capture's frame picked: the sentence shows the game's own HUD, at the capture's own size (drawn there with no move)
    async function pick(rel, frame) {
        const c = find(rel);
        if (!c) return;
        C.sel = { rel, frame: Math.max(0, Math.min(c.frames - 1, frame | 0)) };
        B.prefs.classic = C.sel; B.savePrefs();
        clearEdits(); // (the State tab's edits name this frame's parts and boxes by number: another frame starts as recorded)
        if (B.inSequence()) { B.leaveSeq(); B.leavePage(); }
        if (B.S.screen !== c.size && B.current()) { B.S.screen = c.size; B.S.screenChosen = true; await B.pickRecord(); }
        B.setHud('game'); // (the sentence, Compare's partners and the views follow; it draws)
        list();
    }
    function step(d) { const c = C.sel && find(C.sel.rel); if (c) pick(c.rel, C.sel.frame + d); }

    // ---------------------------------------------------------------- the picture (bench.js render() calls show)
    function notBuilt(info) { const m = /not built (\d+)/.exec(info.controls || ''); return m ? Number(m[1]) : 0; }
    function show(P, W, H) {
        const figC = $('viewC'), figG = $('viewG'), capC = figC.querySelector('figcaption'), note = figC.querySelector('.cnote');
        const wantC = P.figs.includes('C') || P.p === 'C' || P.main === 'C', wantG = P.figs.includes('G') || P.p === 'G';
        if (!C.loaded) { capC.textContent = 'The game’s own HUD: reading the recordings...'; return; }
        const c = C.sel && find(C.sel.rel);
        if (!c) { figC.dataset.ready = '0'; capC.textContent = 'No recording of the game’s own HUD on this PC: nothing to draw it from.'; note.textContent = ''; return; }
        const size = `${W}x${H}`, edit = editText(), key = `${c.rel}|${C.sel.frame}|${size}|${edit}`;
        const q = `cap=${encodeURIComponent(c.rel)}&frame=${C.sel.frame}&size=${size}${edit ? '&edit=' + encodeURIComponent(edit) : ''}`;
        if (wantC && C.key !== key) {
            C.key = key; C.info = null; C.error = ''; figC.dataset.ready = '0'; figG.dataset.ready = '0'; C.gkey = '';
            const gen = ++C.gen;
            capC.textContent = 'The game’s own HUD: drawing it through the game’s own graphics chain...';
            note.textContent = '';
            figC.querySelector('img').removeAttribute('src');
            (async () => {
                let j;
                try { j = await (await fetch('/api/classic?' + q, { cache: 'no-store' })).json(); } catch (e) { j = { ok: false, error: e.message || String(e) }; }
                if (gen !== C.gen) return;
                if (!j.ok) { C.error = j.error; captions(P); B.pictureReady(); if (B.gameHud()) right(); return; } // (fails closed: no picture, no stamp)
                C.info = j;
                if (B.gameHud()) right();
                const img = figC.querySelector('img');
                img.onload = () => { if (gen === C.gen) { figC.dataset.ready = '1'; captions(P); B.pictureReady(); } };
                img.onerror = () => { if (gen === C.gen) { C.error = 'the picture did not load'; captions(P); } };
                img.src = '/api/classicimg?which=native&' + q;
                captions(P);
            })();
        }
        if (wantG && C.info && C.gkey !== key) {
            C.gkey = key;
            figG.dataset.ready = '0';
            const img = figG.querySelector('img');
            if (C.info.gameFrame) {
                img.onload = () => { figG.dataset.ready = '1'; captions(P); B.pictureReady(); };
                img.src = `/api/classicimg?which=game&cap=${encodeURIComponent(c.rel)}&frame=${C.sel.frame}`;
            } else img.removeAttribute('src');
        }
        captions(P);
    }
    function captions(P) {
        const figC = $('viewC'), capC = figC.querySelector('figcaption'), note = figC.querySelector('.cnote'), capG = $('viewG').querySelector('figcaption');
        const c = C.sel && find(C.sel.rel);
        if (!c) return;
        const flip = B.S.mode === 'compare' && B.S.cmp === 'flip' ? '   (F flips)' : '';
        const where = `${capName(c)}, frame ${C.sel.frame + 1} of ${c.frames}`;
        if (C.error) { capC.textContent = `The game’s own HUD (${where}) is not drawn: ${C.error}`; note.textContent = ''; }
        else if (C.info && figC.dataset.ready === '1') {
            const i = C.info, t = tagOf(c, C.sel.frame);
            capC.textContent = `The game’s own HUD · ${where}${t ? ' · ' + t : ''}${flip}`;
            const moved = [];
            if (i.moved) moved.push(`moved from the game it was recorded in (${i.from}) to ${B.S.about.game}`);
            if (i.recorded !== `${i.w}x${i.h}`) moved.push(`moved from ${sizeWords(i.recorded)} to ${sizeWords(i.w + 'x' + i.h)}`);
            const nb = notBuilt(i);
            note.innerHTML = [
                `Drawn by the classic drawer from the game’s records, through ${esc(B.S.about.game)}’s own graphics chain${moved.length ? '; ' + esc(moved.join('; ')) : ''}.`,
                i.fromGone ? `Recorded in ${esc(i.fromGone)}, which is gone: drawn as if recorded in ${esc(B.S.about.game)}.` : '',
                nb ? `${nb} of its parts are not drawn by the bench yet (left out; the drawer’s report names them).` : '',
                c.underHud2 ? 'Recorded with HUD 2 on: only the game’s interface under it is in this recording.' : '',
                i.edited ? `Your change from the State tab (${editCount()}): a preview, never proven.` : i.proven ? '' : `Not proven: no proof set for ${esc(B.S.about.game)} on this PC (Which game: Prove it...).`,
                'HUD 2’s size, layout and input do not reach it; the game, the screen size and its own State tab do.',
            ].filter((x) => x).map((x) => `<div>${x}</div>`).join('') + stepper(c);
            wireStepper();
        } else { capC.textContent = `The game’s own HUD · ${where}: drawing it through the game’s own graphics chain...`; note.innerHTML = stepper(c); wireStepper(); }
        if (C.info && !C.info.gameFrame) capG.textContent = `The capture kept no frame of its own for frame ${C.sel.frame + 1}: nothing to compare with.`;
        else if (C.info) capG.textContent = `The game’s own frame, as recorded (${sizeWords(C.info.recorded)})${C.info.recorded !== `${C.info.w}x${C.info.h}` ? ', scaled to the size shown' : ''}${flip}`;
    }
    function stepper(c) {
        if (c.frames < 2) return '';
        return `<div class="inrow"><button type="button" class="btn small" id="cPrev" aria-label="the frame before"${C.sel.frame ? '' : ' disabled'}>‹</button>` +
            `<input type="range" id="cFrame" min="1" max="${c.frames}" value="${C.sel.frame + 1}" aria-label="frame of the recording">` +
            `<button type="button" class="btn small" id="cNext" aria-label="the next frame"${C.sel.frame + 1 < c.frames ? '' : ' disabled'}>›</button><span>frame ${C.sel.frame + 1} of ${c.frames}</span></div>`;
    }
    function wireStepper() {
        if ($('cPrev')) $('cPrev').onclick = () => step(-1);
        if ($('cNext')) $('cNext').onclick = () => step(1);
        if ($('cFrame')) $('cFrame').onchange = () => { const c = find(C.sel.rel); if (c) pick(c.rel, Number($('cFrame').value) - 1); };
    }
    // the stamps over the picture area: each picture's trust with its word (names.json), the partner first
    function stamps(P, tB) {
        const one = (k) => k === 'C' ? (C.info && !C.error && $('viewC').dataset.ready === '1' ? B.Stamp(C.info.edited ? 'preview' : C.info.proven ? 'proven' : 'not_proven', 'the game’s own HUD') : '')
            : k === 'G' ? '<span class="t2">A frame from the game</span>' : B.Stamp(tB || 'not_proven', 'HUD 2');
        try { return (P.figs.length === 2 || P.diff ? [P.p, P.main] : [P.figs[0]]).map(one).filter((x) => x).join(' &nbsp; '); }
        catch (e) { return `<span class="fail">${esc(e.message)}</span>`; }
    }

    // ---------------------------------------------------------------- the right column for the game's own HUD (346_ "FINISH 2")
    // With the game's own HUD shown the verdict, Findings, Change and State describe it, not HUD 2: what the classic drawer made of
    // this frame and what it could not, what no check judges here, what can be changed of it (the mod's files: 344_ 2.9), and the
    // state the classic model takes from the frame by part, editable where the drawer can draw the change (frame_verb.cpp
    // FrameEdits: a drawn part hidden with its children and the text it holds; a text box's string laid out anew).
    function editText() {
        const l = [...C.ed.hide].sort((a, b) => a - b).map((i) => `hide ${i}`);
        for (const [i, s] of [...C.ed.text].sort((a, b) => a[0] - b[0])) l.push(`text ${i} ${s.replace(/[\r\n]+/g, ' ')}`);
        return l.join('\n');
    }
    function editCount() { const n = C.ed.hide.size + C.ed.text.size; return `${n} change${n === 1 ? '' : 's'}`; }
    function clearEdits() { C.ed.hide.clear(); C.ed.text.clear(); C.ed.of = C.sel ? `${C.sel.rel}|${C.sel.frame}` : ''; }
    let redrawTimer = 0;
    function edited() { clearTimeout(redrawTimer); redrawTimer = setTimeout(() => { B.render(); right(); }, 350); right(true); }
    async function loadState() {
        const c = C.sel && find(C.sel.rel);
        if (!c) return;
        const k = `${c.rel}|${C.sel.frame}`;
        if (C.stKey === k) return;
        C.stKey = k; C.st = null; C.stErr = '';
        let j;
        try { j = await (await fetch(`/api/classicstate?cap=${encodeURIComponent(c.rel)}&frame=${C.sel.frame}`, { cache: 'no-store' })).json(); } catch (e) { j = { ok: false, error: e.message || String(e) }; }
        if (C.stKey !== k) return;
        if (j.ok) C.st = j; else C.stErr = j.error;
        right();
    }
    function gameWords() {
        const g = C.st && C.st.game;
        const name = B.S.about.game || 'the game';
        if (!g) return name;
        const hde = /changelog v([^,]+)/.exec(g.version || '');
        return g.product === 'Freelancer: HD Edition' ? `Freelancer: HD Edition${hde ? ' ' + hde[1] : ''}` : `${g.product}${/^(1\.[01])/.test(g.version) ? ' ' + g.version.slice(0, 3) : ''}`;
    }
    function right(quick) {
        if (!B.gameHud()) return;
        const c = C.sel && find(C.sel.rel);
        const n = C.ed.hide.size + C.ed.text.size;
        // the verdict: one fixed form, as HUD 2's (bench.js verdictLine)
        const v = !c ? '<b>No recording</b> of the game’s own HUD'
            : C.error ? '<b>Not drawn</b>' : !C.info ? '<b>Drawing...</b>'
            : n ? '<b>A preview of your change</b>' : C.info.proven ? '<b>Proven</b> for this game' : '<b>Not compared with the game</b> here';
        $('verdict').innerHTML = `<b aria-hidden="true">${C.info && C.info.proven && !n ? '' : '≠'}</b><div>${v} · ${editCount()}</div>`;
        if (!quick) loadState();
        findings(c);
        changeTab();
        stateTab(c);
    }
    function findings(c) {
        const g = C.st && C.st.game, i = C.info;
        // (what differs while comparing is a section of Findings: bench.js comparePlaces fills #cmpInfo; kept across a redraw here)
        const cmp = B.S.mode === 'compare' && $('cmpInfo') ? $('cmpInfo').innerHTML : '';
        let h = `<div id="cmpInfo">${cmp}</div><div class="rep-h">The game’s own HUD of ${esc(gameWords())}</div>`;
        const pl = g ? g.plugins : [];
        h += `<div class="t2">What this installation draws by itself: the game’s interface${pl.length ? ` and what its <span title="${esc(pl.join(', '))}">${pl.length} plug-ins</span> add (${esc(pl.slice(0, 6).join(', '))}${pl.length > 6 ? ` and ${pl.length - 6} more` : ''})` : ''}. ${g && g.build ? `Its Freelancer.exe: ${esc(g.build)}.` : ''}</div>`;
        if (c) h += `<div class="rep-h">This frame</div><ul><li>${esc(capName(c))}, frame ${C.sel.frame + 1} of ${c.frames}, ${esc(capWhere(c))} at ${sizeWords(c.size)}</li>` +
            (c.from ? `<li>Recorded in ${esc(c.from)}</li>` : c.fromGone ? `<li>Recorded in ${esc(c.fromGone)}, which is gone: drawn as if recorded in ${esc(B.S.about.game)}</li>` : '') +
            (i ? `<li>Drawn at ${sizeWords(i.w + 'x' + i.h)}${i.moved ? `, moved from the game it was recorded in` : ''}${i.recorded !== `${i.w}x${i.h}` ? `, moved from ${sizeWords(i.recorded)}` : ''}</li>` : '') + '</ul>';
        if (C.error) h += `<div class="rep-h">Not drawn</div><div class="fail">${esc(C.error)}</div>`;
        else if (i) {
            const rep = (i.report || []).filter((l) => /: (left out|hidden by the edit|not drawn by|no engine pose)|^edited:|not built [1-9]|not made/.test(l));
            h += `<div class="rep-h">What the drawer made of it</div><ul><li>${esc(i.controls || '')}</li><li>${esc(i.drawn || '')}</li>${rep.slice(0, 14).map((l) => `<li>${esc(l.trim())}</li>`).join('')}${rep.length > 14 ? `<li class="t3">and ${rep.length - 14} more in the drawer’s report</li>` : ''}</ul>`;
        }
        $('report').innerHTML = h;
        const t = ['No check runs on the game’s own HUD yet: the bench’s checks (overlap, cut off, contrast, the sequences’ rules) read HUD 2’s draw lists. Compare it with HUD 2 or with the game’s own frame to judge it by eye.',
            'Not in this picture: the 3D views (your ship, the target), and icons and lines no record names; the game’s own frame, as recorded, has them (Compare).'];
        const clock = /animated materials with no clock \(drawn at 0\): ([1-9]\d*)/.exec((i && i.controls) || '');
        if (clock) t.push(`${clock[1]} animated materials are drawn at their first moment (the records hold no clock).`);
        if (g) for (const p of g.partly) t.push(`${p.what}: ${p.how}`);
        if (c && c.underHud2) t.push('Recorded with HUD 2 on: the game’s interface under it is all this recording holds.');
        $('truth').innerHTML = '<ul>' + t.map((x) => `<li>${esc(x)}</li>`).join('') + '</ul>';
    }
    function changeTab() {
        $('classicChange').innerHTML = `<h4>Change</h4><p>This HUD is drawn by the game itself: the bench does not write into it. Edit the mod’s files (its DATA\\INTERFACE, HudShift.ini, its plug-ins), then read the game folder again: the picture is drawn anew from what the folder holds (about 3 s).</p>` +
            '<div class="inrow"><button type="button" class="btn" id="cReread">Read the game folder again</button><span class="t2" id="cRereadSaid" role="status"></span></div>' +
            `<p class="t2">To try a state of it (a part hidden, a longer name): the State tab${C.ed.hide.size + C.ed.text.size ? ` (${editCount()} now)` : ''}. Keep and variants are HUD 2’s.</p>`;
        $('cReread').onclick = () => { C.key = ''; C.stKey = ''; $('cRereadSaid').textContent = 'reading it again...'; B.render(); right(); };
    }
    function stateTab(c) {
        const box = $('classicState');
        if (!c) { box.innerHTML = '<p class="t2">No recording of the game’s own HUD on this PC.</p>'; return; }
        if (C.stErr) { box.innerHTML = `<div class="fail">${esc(C.stErr)}</div>`; return; }
        if (!C.st) { box.innerHTML = '<p class="t2">Reading the frame’s records...</p>'; return; }
        // (redrawn on every change: the field being typed in keeps the focus and the caret)
        const a = document.activeElement && box.contains(document.activeElement) ? document.activeElement : null;
        const keep = a && a.id ? { id: a.id, s: a.selectionStart, e: a.selectionEnd } : null;
        const s = C.st;
        const skip = s.uiSkip < 0 ? 'not recorded' : s.uiSkip ? `skipped (${s.uiSkip}): the game drew no interface this frame` : 'drawn';
        const opts = Object.keys(s.options).length ? Object.entries(s.options).map(([k, v]) => `${k} = ${v}`).join(', ') : 'not recorded (taken as set)';
        const heights = Object.keys(s.fontHeights).length ? Object.entries(s.fontHeights).map(([k, v]) => `${k} ${v}`).join(', ') : 'not recorded (fonts.ini’s)';
        let h = '<p class="t2">What the game’s own HUD is drawn from in this frame: its records, by part. Changed here, the picture is a preview; the recording is not touched.</p>';
        h += '<h4>Ready-made cases</h4><div class="gens"><button type="button" class="btn small" data-ck="long">Every name twice as long</button><button type="button" class="btn small" data-ck="reset">As recorded</button></div>';
        h += `<h4>This frame</h4><div class="t3 small">From the records; the game and the screen size are the sentence’s.</div><dl class="kv">` +
            `<dt>Recorded at</dt><dd>${sizeWords(s.recorded)}</dd><dt>The game’s interface pass</dt><dd>${esc(skip)}</dd><dt>Behind it</dt><dd>#${esc(s.backdrop)}</dd>` +
            `<dt>The option table</dt><dd>${esc(opts)}</dd><dt>Text heights</dt><dd>${esc(heights)}</dd><dt>The interface camera</dt><dd>${s.camera ? 'as the game held it' : 'the game’s own computation'}</dd></dl>`;
        // the parts: every control the records say is drawn, in the tree's order; a part under a hidden one goes with it
        const q = C.partFind.trim().toLowerCase();
        let rows = '';
        const under = []; // (depth -> hidden above)
        for (const p of s.parts) {
            under.length = p.depth;
            const byParent = under.some((x) => x);
            const off = C.ed.hide.has(p.i);
            under[p.depth] = off || byParent;
            if (q && !(p.name || '').toLowerCase().includes(q) && !(p.model || '').toLowerCase().includes(q)) continue;
            const model = p.model ? p.model.split('\\').pop() : 'no model of its own';
            rows += `<label class="part${off || byParent ? ' off' : ''}" style="padding-left:${4 + 12 * Math.min(p.depth, 6)}px" title="part ${p.i}: ${esc(p.name || '(no name)')}${p.model ? ', ' + esc(p.model) : ''}, state ${esc(p.state)}">` +
                `<input type="checkbox" id="cPart${p.i}" data-ck="part" data-i="${p.i}"${off || byParent ? '' : ' checked'}${byParent ? ' disabled' : ''}> <span class="nm">${esc(p.name || '(no name)')}</span>${off ? ' <b class="ne" aria-label="changed">≠</b>' : ''} <span class="t3">${esc(model)}${byParent ? ', hidden with its parent' : ''}</span></label>`;
        }
        h += `<h4>Parts <span class="t3">${s.parts.length} drawn of ${s.controls} in the records</span></h4>` +
            `<div class="inrow"><input type="search" id="cPartFind" data-ck="find" placeholder="Find a part, e.g. NN or Status" aria-label="find a part" value="${esc(C.partFind)}"><button type="button" class="btn small" data-ck="reset">Reset all</button></div>` +
            `<div class="numlist parts">${rows || '<div class="t2">No part matches.</div>'}</div>`;
        let texts = '';
        for (const t of s.texts) {
            const changed = C.ed.text.has(t.i);
            const val = changed ? C.ed.text.get(t.i) : t.text;
            const where = `${t.font}, at ${Math.round(t.box[0])}, ${Math.round(t.box[1])} (${Math.round(t.box[2])} × ${Math.round(t.box[3])})`;
            texts += t.kind === 'text'
                ? `<div class="trow"><label class="t3" for="cText${t.i}">${esc(where)}${changed ? ' <b class="ne" aria-label="changed">≠</b>' : ''}</label><input type="text" id="cText${t.i}" data-ck="text" data-i="${t.i}" maxlength="400" value="${esc(val)}" aria-label="text box ${t.i}"></div>`
                : `<div class="trow t3">${esc(where)}: ${t.kind === 'number' ? 'a number (the font’s number face): not changed here' : 'paints nothing in this frame'}</div>`;
        }
        h += `<h4>Texts <span class="t3">${s.texts.filter((t) => t.kind === 'text').length} can be changed of ${s.texts.length}</span></h4><div class="numlist texts">${texts || '<div class="t2">No text in this frame.</div>'}</div>`;
        box.innerHTML = h;
        const f = keep && $(keep.id);
        if (f) { f.focus({ preventScroll: true }); try { f.setSelectionRange(keep.s, keep.e); } catch (x) { /* (a checkbox) */ } }
    }
    $('classicState').addEventListener('change', (e) => {
        const t = e.target;
        if (t.dataset.ck === 'part') { const i = Number(t.dataset.i); if (t.checked) C.ed.hide.delete(i); else C.ed.hide.add(i); edited(); }
        else if (t.dataset.ck === 'text') textEdit(t);
    });
    function textEdit(t) {
        const i = Number(t.dataset.i), rec = C.st && C.st.texts.find((x) => x.i === i);
        if (!rec) return;
        if (t.value === rec.text) C.ed.text.delete(i); else C.ed.text.set(i, t.value);
        clearTimeout(redrawTimer); redrawTimer = setTimeout(() => { B.render(); right(); }, 350);
    }
    $('classicState').addEventListener('input', (e) => {
        if (e.target.dataset.ck === 'find') { C.partFind = e.target.value; stateTab(C.sel && find(C.sel.rel)); }
        else if (e.target.dataset.ck === 'text') textEdit(e.target);
    });
    $('classicState').addEventListener('click', (e) => {
        const b = e.target.closest('button[data-ck]');
        if (!b || !C.st) return;
        if (b.dataset.ck === 'reset') clearEdits();
        else if (b.dataset.ck === 'long') { for (const t of C.st.texts) if (t.kind === 'text' && t.text) C.ed.text.set(t.i, `${t.text} ${t.text}`); }
        edited();
    });

    // a link's state: #hud=game&cap=<capture rel>&cf=<frame>
    window.addEventListener('bench:ready', (e) => {
        const h = e.detail;
        C.loading = load();
        C.loading.then(() => {
            if (h.get('cap') && find(h.get('cap'))) pick(h.get('cap'), Number(h.get('cf') || 0));
            else if (h.get('hud') === 'game' || h.get('hud') === 'hud2') B.setHud(h.get('hud'));
        });
    });

    // for the picker's card (bench_more.js) and the hidden-window tests (tests\game\bench_parity.ps1 -Window)
    window.BENCH_CLASSIC = {
        show, stamps, pick, load, list, right, loaded: () => C.loading || Promise.resolve(),
        // (the right column as the window shows it for the game's own HUD; the State tab's edits set as a person would)
        rightState: () => ({ verdict: $('verdict').textContent.replace(/\s+/g, ' ').trim(), report: $('report').textContent.replace(/\s+/g, ' ').trim().slice(0, 900),
            truth: $('truth').textContent.replace(/\s+/g, ' ').trim(), change: $('classicChange').hidden ? '' : $('classicChange').textContent.replace(/\s+/g, ' ').trim(),
            stateShown: !$('classicState').hidden, hud2StateShown: getComputedStyle($('hud2State')).display !== 'none', changeMainShown: getComputedStyle($('changeMain')).display !== 'none',
            parts: $('classicState').querySelectorAll('input[data-ck="part"]').length, texts: $('classicState').querySelectorAll('input[data-ck="text"]').length,
            st: C.st && { parts: C.st.parts.length, texts: C.st.texts.length, editable: C.st.texts.filter((t) => t.kind === 'text').length, controls: C.st.controls },
            edit: editText(), keepDisabled: $('keep').disabled }),
        setEdit: (hide, texts) => { clearEdits(); for (const i of hide || []) C.ed.hide.add(i); for (const [i, s] of Object.entries(texts || {})) C.ed.text.set(Number(i), s); B.render(); right(); },
        card: () => { const c = C.sel && find(C.sel.rel); return c ? { q: `cap=${encodeURIComponent(c.rel)}&frame=${C.sel.frame}&size=${c.size}`, name: `${capName(c)}, ${sizeWords(c.size)}`, proven: C.proven } : null; },
        state: () => ({ caps: C.caps.length, walks: C.caps.filter((c) => c.group === 'walk').length, sel: C.sel, info: C.info && { id: C.info.id, w: C.info.w, h: C.info.h, code: C.info.code, proven: C.info.proven, moved: C.info.moved, notBuilt: notBuilt(C.info), edited: !!C.info.edited },
            error: C.error, ready: $('viewC').dataset.ready === '1', shown: !$('viewC').hidden, gShown: !$('viewG').hidden, gReady: $('viewG').dataset.ready === '1',
            caption: $('viewC').querySelector('figcaption').textContent, note: $('viewC').querySelector('.cnote').textContent.replace(/\s+/g, ' ').trim(),
            stamps: $('stamps').textContent.replace(/\s+/g, ' ').trim(), stampKeys: [...$('stamps').querySelectorAll('.st')].map((s) => s.dataset.stamp),
            figs: B.plan().figs, mode: `${B.S.mode}/${B.S.cmp}/${B.S.partner}/${B.S.hud}/${B.inSequence()}`, rows: $('classicRows').querySelectorAll('.lrow:not(.more)').length }),
    };
})();
