/* The HUD Bench's window, the rest of the design (audit 344_; built in 346_ "UNITS 5-8"): Find or do anything (Ctrl K) with
   "Copy as command" and "Copy a link" beside every entry (unit 7); Review, the runs by agents and by you, their findings folded
   into things to look at, Accept as known with a reason, the looks that changed unasked (unit 6); the picture area's empty,
   loading and failed states (unit 8). Works through window.BENCH (bench.js) and the events it sends (bench:place, bench:ready,
   bench:drawn, bench:seqrun, bench:search, bench:hot, bench:cmdk). Every request here has its row in tools\bench\actions.tsv
   and its `flbench do` twin (tests\game\bench_parity.ps1). */
(function () {
    'use strict';
    const $ = (id) => document.getElementById(id);
    const B = window.BENCH;
    const esc = B.esc;
    const num = (n) => Number(n).toLocaleString('en-GB');
    const day = (t) => (t ? new Date(t * 1000).toLocaleDateString('en-GB', { day: 'numeric', month: 'short' }) : '');
    const clock = (d) => d.toLocaleTimeString('en-GB', { hour: '2-digit', minute: '2-digit' });
    const quote = (s) => `"${String(s).replace(/"/g, '\\"')}"`;
    const M = { runs: [], waiting: 0, sel: -1, detail: null, walk: null, older: false, said: '' };

    async function copy(text, what) {
        try { await navigator.clipboard.writeText(text); $('status').textContent = `${what} copied: ${text}`; return true; }
        catch (e) { $('status').textContent = `${what} (not copied: ${e.message || e}): ${text}`; return false; }
    }

    // ================================================================ Find or do anything (Ctrl K; 344_ 2.2, 2.9)
    // An entry: what it says, where it belongs, its key, what it does, its command line twin and a link to it (none when the
    // view has no link of its own). The command line's words follow actions.tsv: `flbench do <action>` or the VIEW row's command.
    const FB = 'build\\bench\\flbench.exe';
    function recCmd(rel, extra) { return `${FB} do draw --body-text ${quote(`rec ${rel}` + (extra ? '`n' + extra : ''))}`; }
    function viewEntry(label, key, go, cmd) { return { label, group: 'View', key, go, cmd: () => cmd, link: () => { go(); return B.link(); } }; }
    function entries() {
        const S = B.S, list = [];
        const kc = (a) => (B.prefs.letters === false ? '' : B.keyOf(a).toUpperCase());
        list.push({ label: 'Workbench', group: 'Place', go: () => B.place('work'), cmd: () => `${FB} do records`, link: () => `${location.origin}/#` });
        list.push({ label: 'Review', group: 'Place', go: () => B.place('review'), cmd: () => `${FB} review --json`, link: () => `${location.origin}/#place=review` });
        list.push({ label: 'Design: the arch', group: 'Place', go: () => B.place('design'), cmd: () => `${FB} do arch --body-text ${quote('situation fight')} --out arch.png`, link: () => `${location.origin}/#place=design` });
        list.push({ label: 'Which game, and which HUD', group: 'Place', go: () => B.place('games'), cmd: () => `${FB} do games`, link: () => `${location.origin}/#place=games` });
        const c = B.current();
        const rec = c && c.rel;
        const mode = (m, cmp) => () => { B.place('work'); B.setMode(m); if (cmp) { const b = document.querySelector(`#cmpSeg button[data-v="${cmp}"]`); if (b) b.click(); } };
        list.push(viewEntry('One picture', '', mode('one'), rec ? recCmd(rec) : `${FB} do draw`));
        list.push(viewEntry('Compare: side by side', kc('s'), mode('compare', 'side'), `${FB} diff <before.fldl.json> <after.fldl.json>`));
        list.push(viewEntry('Compare: flip', kc('f'), mode('compare', 'flip'), `${FB} diff <before.fldl.json> <after.fldl.json>`));
        list.push(viewEntry('Compare: slider', kc('x'), mode('compare', 'slider'), `${FB} diff <before.fldl.json> <after.fldl.json>`));
        list.push(viewEntry('Compare: only what differs', kc('d'), mode('compare', 'diff'), `${FB} diff <before.fldl.json> <after.fldl.json>`));
        list.push(viewEntry('All sizes', kc('g'), mode('sizes'), rec ? recCmd(rec, 'size 1920x1080') : `${FB} do draw`));
        list.push({ label: 'Exact picture', group: 'View', key: kc('e'), go: () => { B.place('work'); $('exact').click(); }, cmd: () => `${FB} do native which=after bg=000000`, link: null });
        list.push({ label: 'Handles on or off', group: 'Change', key: kc('h'), go: () => { B.place('work'); $('handles').click(); }, cmd: () => (rec ? `${FB} do reads --body-text ${quote('rec ' + rec)}` : `${FB} do reads`), link: null });
        list.push({ label: 'Keep...', group: 'Change', key: 'Ctrl Enter', go: () => { B.place('work'); $('keep').click(); }, cmd: () => `${FB} do keep --body <the changes>`, link: null });
        list.push({ label: 'Save as a variant...', group: 'Change', key: 'Ctrl S', go: () => { B.place('work'); $('varOpen').click(); }, cmd: () => `${FB} do save name=<name> --body <the changes>`, link: null });
        list.push({ label: 'Undo all your changes', group: 'Change', go: () => $('undoAll').click(), cmd: () => '(the window\'s own: no command holds your unsaved changes)', link: null });
        list.push({ label: 'Rebuild the HUD code', group: 'Bench', go: () => fetch('/api/rebuild?full=0', { method: 'POST' }), cmd: () => `${FB} do rebuild full=0`, link: null });
        list.push({ label: 'Check the kept looks again', group: 'Review', go: () => runLooks(), cmd: () => `${FB} looks`, link: () => `${location.origin}/#place=review` });
        list.push({ label: 'Keys', group: 'Bench', key: '?', go: () => $('keysBtn').click(), cmd: () => `${FB} do --list`, link: null });
        list.push({ label: 'Settings', group: 'Bench', go: () => $('settingsBtn').click(), cmd: () => '(the window\'s own)', link: null });
        list.push({ label: 'Copy a link to this view', group: 'Bench', go: () => copy(B.link(), 'link'), cmd: () => `start "" ${quote(B.link())}`, link: () => B.link() });
        // the moments of every recording, the sequences, the pages, the runs
        for (const r of S.records) list.push({ label: `${B.plain(r.state.replace(/^(pad|kbm)_|_(pad|kbm)$/g, ''))}${r.frame ? `, frame ${r.frame + 1}` : ''}`, sub: `${/(^|_)kbm(_|$)/.test(r.state) ? 'keyboard and mouse' : 'pad'} · ${r.size.replace('x', ' × ')} · ${r.run}`, group: 'Moment', heavy: true,
            go: () => { B.place('work'); B.pick(r.rel); }, cmd: () => recCmd(r.rel), link: () => `${location.origin}/#rec=${encodeURIComponent(r.rel)}` });
        for (const s of B.Q.list) {
            const name = s.kind === 'watch' ? `${B.transitionWords(s.name)}` : B.seqItem(s).name;
            list.push({ label: name, sub: s.kind === 'watch' ? s.run.split('\\').slice(-2).join(' ') : s.kind, group: 'Sequence', heavy: true,
                go: () => { B.place('work'); if (s.kind === 'watch') $('watchRun').value = s.run; B.runSeq(s); }, cmd: () => `${FB} do seq --body-text ${quote(s.rel)}`, link: () => `${location.origin}/#seq=${encodeURIComponent(s.rel)}` });
        }
        for (const p of S.scenes) list.push({ label: B.plain(p.name), sub: `${p.nn ? 'Neural Net' : 'on a base'} · ${p.group}`, group: 'Page', heavy: true,
            go: () => { B.place('work'); B.showPage(p); }, cmd: () => `${FB} do page ${quote('scene=' + p.rel)}`, link: () => `${location.origin}/#page=${encodeURIComponent(p.rel)}` });
        for (const r of M.runs) list.push({ label: r.what, sub: `${runWords(r)} · ${day(r.time)}`, group: 'Run',
            go: () => { B.place('review'); pickRun(M.runs.indexOf(r)); }, cmd: () => `${FB} do reviewrun ${quote('id=' + r.id)}`, link: () => `${location.origin}/#place=review&run=${encodeURIComponent(r.id)}` });
        for (const [n] of S.layout) list.push({ label: `Change: ${B.layoutWords(n)}`, sub: n, group: 'Number', heavy: true,
            go: () => { B.place('work'); B.tab('Change'); $('layFind').value = n; $('layFind').dispatchEvent(new Event('input')); $('layFind').focus(); },
            cmd: () => (rec ? recCmd(rec, `layout ${n}=<value>`) : `${FB} do draw`), link: null });
        return list;
    }
    const C = { list: [], shown: [], at: 0, back: null };
    function openCmd() {
        if (!$('cmdk').hidden) { closeCmd(); return; }
        C.back = document.activeElement;
        C.list = entries();
        $('cmdk').hidden = false; $('cmdBtn').setAttribute('aria-expanded', 'true');
        $('cmdFind').value = ''; $('cmdSaid').textContent = '';
        listCmd();
        $('cmdFind').focus();
    }
    function closeCmd() {
        $('cmdk').hidden = true; $('cmdBtn').setAttribute('aria-expanded', 'false');
        if (C.back && document.contains(C.back)) C.back.focus({ preventScroll: true });
    }
    function listCmd() {
        const q = $('cmdFind').value.trim().toLowerCase().split(/\s+/).filter(Boolean);
        const hit = (e) => q.every((w) => (e.label + ' ' + (e.sub || '') + ' ' + e.group).toLowerCase().includes(w));
        // with nothing typed: the places, the views and the acts (the moments, sequences, pages and numbers wait for a word)
        C.shown = C.list.filter((e) => (q.length ? hit(e) : !e.heavy)).slice(0, 60);
        C.at = Math.min(C.at, Math.max(0, C.shown.length - 1));
        if (!q.length) C.at = 0;
        const box = $('cmdList');
        box.innerHTML = C.shown.length ? C.shown.map((e, i) => `<div class="cmdrow${i === C.at ? ' on' : ''}" role="option" id="cmd${i}" aria-selected="${i === C.at}" data-i="${i}">` +
            `<span class="cg t3">${esc(e.group)}</span><span class="cl">${esc(e.label)}${e.sub ? ` <span class="t3">${esc(e.sub)}</span>` : ''}</span>` +
            `${e.key ? `<kbd>${esc(e.key)}</kbd>` : ''}<button type="button" class="btn small quiet" data-copy="cmd" tabindex="-1" title="${esc(e.cmd())}">Copy as command</button>` +
            `<button type="button" class="btn small quiet" data-copy="link" tabindex="-1"${e.link ? '' : ' disabled title="this has no link of its own: the link of the view it opens is Copy a link to this view"'}>Copy a link</button></div>`).join('')
            : `<div class="cmdnone">Nothing matches “${esc($('cmdFind').value.trim())}”.</div>`;
        $('cmdFind').setAttribute('aria-activedescendant', C.shown.length ? 'cmd' + C.at : '');
        const on = box.querySelector('.cmdrow.on'); if (on) on.scrollIntoView({ block: 'nearest' });
    }
    function doCmd(i) {
        const e = C.shown[i];
        if (!e) return;
        closeCmd();
        e.go();
    }
    async function copyCmd(i, which) {
        const e = C.shown[i];
        if (!e) return;
        if (which === 'link' && !e.link) { $('cmdSaid').textContent = 'No link of its own'; return; }
        const text = which === 'cmd' ? e.cmd() : e.link();
        const ok = await copy(text, which === 'cmd' ? 'the command' : 'the link');
        $('cmdSaid').textContent = ok ? (which === 'cmd' ? 'Command copied' : 'Link copied') : 'Not copied: the text is in the bottom line';
    }
    $('cmdBtn').addEventListener('click', openCmd);
    window.addEventListener('bench:cmdk', openCmd);
    $('cmdFind').addEventListener('input', () => { C.at = 0; listCmd(); });
    $('cmdFind').addEventListener('keydown', (e) => {
        if (e.key === 'Escape') { e.preventDefault(); e.stopPropagation(); closeCmd(); return; }
        if (e.key === 'ArrowDown' || e.key === 'ArrowUp') { e.preventDefault(); C.at = Math.max(0, Math.min(C.shown.length - 1, C.at + (e.key === 'ArrowDown' ? 1 : -1))); listCmd(); return; }
        if (e.key === 'Enter') { e.preventDefault(); doCmd(C.at); return; }
        const sel = $('cmdFind').selectionStart !== $('cmdFind').selectionEnd;
        if (e.ctrlKey && (e.key === 'c' || e.key === 'C') && !sel) { e.preventDefault(); copyCmd(C.at, 'cmd'); return; }
        if (e.ctrlKey && (e.key === 'l' || e.key === 'L')) { e.preventDefault(); copyCmd(C.at, 'link'); return; }
        if (e.key === 'Tab') { e.preventDefault(); } // (focus stays in the box while it is open; Esc leaves)
    });
    $('cmdList').addEventListener('click', (e) => {
        const row = e.target.closest('.cmdrow');
        if (!row) return;
        const b = e.target.closest('button[data-copy]');
        if (b) { copyCmd(Number(row.dataset.i), b.dataset.copy); $('cmdFind').focus(); } else doCmd(Number(row.dataset.i));
    });
    $('cmdk').addEventListener('pointerdown', (e) => { if (e.target === $('cmdk')) closeCmd(); });

    // ================================================================ Review (344_ 2.4, pictures 7 and 7b)
    const KIND = { watch: 'watch', engine: 'engine walk', sweep: 'sweep', looks: 'replay' };
    function runName(r) {
        if (r.kind !== 'watch' && r.kind !== 'engine') return r.run;
        const p = r.id.split('\\').slice(4); // (research\experience\bench\watch|engine\...)
        return p.length > 1 ? `${p[0].split('_')[0]} ${p.slice(1).join(' ')}` : p.join(' ');
    }
    function runWords(r) { return `${KIND[r.kind] || r.kind} · ${runName(r)}`; }
    function muchWords(r) {
        if (r.kind === 'watch' || r.kind === 'engine') return `${num(r.transitions)} openings and closings, ${num(r.frames)} frames`;
        return r.much;
    }
    function resultWords(r) {
        if (r.looks) {
            const left = r.looks - r.looksDecided;
            return left ? `<span class="tri" aria-hidden="true"></span> ${left} look${left === 1 ? '' : 's'} changed, not asked for` : `<span class="ok" aria-hidden="true"></span>${r.looks} decided`;
        }
        if (r.things) {
            const fresh = r.things - r.decided;
            return fresh ? `<span class="tri" aria-hidden="true"></span> <span class="fault">${num(r.new)} new</span> · ${r.decided} of ${r.things} decided` : `<span class="ok" aria-hidden="true"></span>${num(r.findings)} known · ${r.things} of ${r.things} decided`;
        }
        return `<span class="ok" aria-hidden="true"></span>${esc(r.result || (r.ok ? 'clean' : 'not judged'))}`;
    }
    async function loadReview() {
        let res;
        try { res = await (await fetch('/api/review', { cache: 'no-store' })).json(); }
        catch (e) { $('runsBox').innerHTML = `<div class="err">The bench program did not answer: ${esc(e.message || e)}</div>`; return; }
        if (!res.ok) { $('runsBox').innerHTML = `<div class="err">${esc(res.error)}</div>`; return; }
        const was = M.sel >= 0 && M.runs[M.sel] ? M.runs[M.sel].id : '';
        M.runs = res.runs; M.waiting = res.waiting;
        $('reviewCount').hidden = !res.waiting; $('reviewCount').textContent = res.waiting;
        $('reviewCount').setAttribute('aria-label', `${res.waiting} waiting for you`);
        M.sel = M.runs.findIndex((r) => r.id === was);
        listRuns();
    }
    function listRuns() {
        const row = (r) => { const i = M.runs.indexOf(r); return `<tr class="${i === M.sel ? 'on' : ''}" data-i="${i}"><td><button type="button" class="rlink" data-i="${i}">${esc(r.what)}</button></td>` +
            `<td class="t2">${esc(runWords(r))}</td><td class="t2">${esc(day(r.time))}</td><td class="t2">${esc(muchWords(r))}</td><td>${resultWords(r)}</td></tr>`; };
        const head = '<tr><th>What ran</th><th>Run</th><th>When</th><th>How much</th><th>Result</th></tr>';
        const waiting = M.runs.filter((r) => r.waiting), done = M.runs.filter((r) => !r.waiting && r.newest), older = M.runs.filter((r) => !r.waiting && !r.newest);
        let h = `<h2>Waiting for you <span class="t3">${waiting.length}</span> <button type="button" class="btn small quiet" id="looksRun" title="every moment of the sweep's recording drawn now against the look kept last (flbench looks)">Check the kept looks again</button></h2>`;
        h += waiting.length ? `<table class="runs">${head}${waiting.map(row).join('')}</table>` : '<p class="empty-line"><b>Nothing waits for you.</b> <span class="t2">Every run’s findings are known, its looks kept, or a later run no longer finds them.</span></p>';
        h += `<h2>Finished, nothing to decide <span class="t3">${done.length}</span></h2>`;
        h += done.length ? `<table class="runs">${head}${done.map(row).join('')}</table>` : '<p class="t2">No other run yet.</p>';
        if (older.length) {
            h += `<button type="button" class="btn small quiet" id="olderRuns" aria-expanded="${M.older}">${M.older ? 'Hide' : 'Show'} ${older.length} older run${older.length === 1 ? '' : 's'}</button>`;
            if (M.older) h += `<table class="runs older">${head}${older.map(row).join('')}</table>`;
        }
        $('runsBox').innerHTML = h;
        $('looksRun').addEventListener('click', runLooks);
        if ($('olderRuns')) $('olderRuns').addEventListener('click', () => { M.older = !M.older; listRuns(); $('olderRuns').focus(); });
        if (M.sel < 0 && M.runs.length) { M.sel = M.runs.indexOf(waiting[0] || done[0] || M.runs[0]); listRuns(); pickRun(M.sel); return; }
    }
    $('runsBox').addEventListener('click', (e) => {
        const tr = e.target.closest('tr[data-i]');
        if (tr) pickRun(Number(tr.dataset.i));
    });
    async function runLooks() {
        const b = $('looksRun');
        if (b) { b.disabled = true; b.textContent = 'Checking the kept looks...'; }
        $('status').textContent = 'drawing every kept look again...';
        let res;
        try { res = await (await fetch('/api/looks?who=you%2C%20in%20the%20window', { method: 'POST' })).json(); } catch (e) { res = { ok: false, error: e.message || String(e) }; }
        $('status').textContent = res.ok ? `kept looks: ${res.result}` : `kept looks: ${res.error}`;
        M.sel = -1;
        await loadReview();
        const i = M.runs.findIndex((r) => r.id === res.id);
        if (i >= 0) pickRun(i);
    }
    async function pickRun(i) {
        if (!M.runs[i]) return;
        M.sel = i;
        for (const tr of $('runsBox').querySelectorAll('tr[data-i]')) tr.classList.toggle('on', Number(tr.dataset.i) === i);
        const r = M.runs[i];
        const box = $('rdetail');
        box.innerHTML = `<h2>${esc(r.what)} <span class="t2">loading...</span></h2>`;
        let d;
        try { d = await (await fetch('/api/reviewrun?id=' + encodeURIComponent(r.id), { cache: 'no-store' })).json(); } catch (e) { d = { ok: false, error: e.message || String(e) }; }
        if (M.sel !== i) return;
        if (!d.ok) { box.innerHTML = `<h2>${esc(r.what)}</h2><div class="err">${esc(d.error)}</div>`; return; }
        M.detail = d; M.walk = null;
        if (d.looks.length) { listLooks(r, d); return; }
        listThings(r, d);
        // a watcher's or the engine's run: the whole walk's report (the frames and places of its findings) for the pictures
        if (d.kind === 'watch' || d.kind === 'engine') {
            try { const w = await (await fetch('/api/seq', { method: 'POST', body: `watch|${d.id}|*` })).json(); if (w.ok && M.sel === i) { M.walk = w.report; listThings(r, d); } } catch (e) { /* (the things stand without pictures) */ }
        }
    }
    // the walk's finding of a thing: the first (in time) whose rule, control and transition are the thing's
    function walkFindings(t) {
        if (!M.walk) return [];
        const lane = (rule) => (/(^|\+)T1(\+|$)/.test(rule) ? 'T1' : String(rule).split('+')[0]);
        return M.walk.findings.map((f, i) => Object.assign({ i }, f)).filter((f) => lane(f.rule) === t.rule && t.paths.includes(f.key) && t.where.includes(f.tag)).sort((a, b) => a.from - b.from);
    }
    function thingWords(t) {
        if (t.says) return t.says;
        const ctl = (B.S.names && B.S.names.controls) || {};
        const p = t.paths[0] || '';
        return `${B.checkName(t.rule)}: ${ctl[p] || ctl[p.split('/')[0]] || p}`;
    }
    function whereWords(t, kind) {
        const w = kind === 'watch' || kind === 'engine' ? t.where.map((x) => B.transitionWords(x)) : t.where;
        return w.length > 4 ? `${w.slice(0, 4).join(', ')} and ${w.length - 4} more` : w.join(', ');
    }
    function framesWords(t, fs) {
        const all = [...new Set(t.frames)];
        let s = all.length === 1 ? `${all[0]} frame${all[0] === 1 ? '' : 's'} each time` : `${Math.min(...t.frames)} to ${Math.max(...t.frames)} frames`;
        if (fs.length && M.walk && M.walk.per_frame.length > 1 && all.length === 1 && all[0] > 1) {
            const pf = M.walk.per_frame, f = fs[0];
            const dt = (pf[Math.min(pf.length - 1, f.to)].t - pf[f.from].t) / Math.max(1, f.to - f.from) * all[0];
            if (dt > 0) s += `, about ${dt.toFixed(2)} s`;
        }
        return s + '.';
    }
    function listThings(r, d) {
        const box = $('rdetail');
        const decided = d.things.filter((t) => t.known).length;
        let h = `<h2>${esc(r.what)} <span class="t2">${num(d.findings)} finding${d.findings === 1 ? '' : 's'} · ${d.things.length} thing${d.things.length === 1 ? '' : 's'} to look at · ${decided} of ${d.things.length} decided</span></h2>`;
        if (!d.things.length) h += '<p class="empty-line"><span class="ok" aria-hidden="true"></span><b>Nothing found.</b> <span class="t2">Every check of this run was clean.</span></p>';
        d.things.forEach((t, k) => {
            const fs = walkFindings(t);
            h += `<div class="thing${t.known ? ' decided' : ''}" data-k="${k}"><div class="tpic">${fs.length ? '<canvas aria-label="the run\'s own picture of the first time, the place outlined"></canvas>' : `<div class="nopic t3">${d.kind === 'watch' || d.kind === 'engine' ? (M.walk ? 'no picture kept' : '') : 'no picture: a run of moments'}</div>`}</div>` +
                `<div class="tbody"><div><b>${esc(thingWords(t))}</b> <span class="t2">${t.count} finding${t.count === 1 ? '' : 's'}</span></div>` +
                `<div class="t2">${esc(whereWords(t, d.kind))}</div><div>${esc(framesWords(t, fs))}</div>` +
                (t.known ? `<div class="t2">Accepted as known: “${esc(t.known.reason)}”${t.known.day ? ` <span class="t3">${esc(t.known.day)}</span>` : ''}</div>` : '') +
                `<div class="tform" hidden><label class="t2" for="why${k}">Why is it known? (it stops counting as new in every run)</label><div class="inrow"><input type="text" id="why${k}" maxlength="200" placeholder="the reason, in your words"><button type="button" class="btn small main" data-act="yes">Accept as known</button><button type="button" class="btn small quiet" data-act="no">Cancel</button></div></div>` +
                `</div><div class="tacts">${t.known ? '<button type="button" class="btn small quiet" data-act="undo">Undo</button>' : `<button type="button" class="btn small" data-act="open"${fs.length || d.kind === 'sweep' ? '' : ' disabled'}>Open</button><button type="button" class="btn small" data-act="ask">Accept as known...</button>`}</div></div>`;
        });
        h += '<div class="inrow"><button type="button" class="btn" id="copyReport">Copy this report</button></div>';
        box.innerHTML = h;
        d.things.forEach((t, k) => { const fs = walkFindings(t); if (fs.length) thumb(box.querySelector(`.thing[data-k="${k}"] canvas`), d, fs[0]); });
        $('copyReport').addEventListener('click', () => copy(reportText(r, d), 'the report'));
    }
    function reportText(r, d) {
        const lines = [`${r.what} (${runWords(r)}, ${day(r.time)}): ${d.findings} findings, ${d.things.length} things to look at`];
        for (const t of d.things) lines.push(`- ${thingWords(t)}: ${t.count} findings; ${whereWords(t, d.kind)}${t.known ? `; known: ${t.known.reason}` : ''}`);
        for (const l of d.looks) lines.push(`- look changed: ${l.rec}${l.decided ? ` (${l.decided})` : ''}`);
        lines.push(`${location.origin}/#place=review&run=${encodeURIComponent(r.id)}`);
        return lines.join('\n');
    }
    async function thumb(cv, d, f) {
        const k = f.from;
        const pf = M.walk.per_frame[k];
        if (!cv || !pf || !pf.pic) return;
        try {
            const img = await createImageBitmap(await (await fetch(`/api/seqimg?seq=${encodeURIComponent(`watch|${d.id}|*`)}&k=${k}`)).blob());
            const [x, y, w, h] = pf.pic.crop;
            cv.width = w; cv.height = h;
            const g = cv.getContext('2d');
            g.drawImage(img, x, y, w, h, 0, 0, w, h);
            if (f.box) { // (the place: corner brackets, white with a black casing, as on the workbench)
                const s = pf.pic.step || 1, [x0, y0, x1, y1] = f.box.map((v) => v / s);
                for (const [lw, col] of [[4, '#000'], [2, '#fff']]) { g.lineWidth = lw; g.strokeStyle = col; g.strokeRect(x0, y0, x1 - x0, y1 - y0); }
            }
        } catch (e) { /* (no picture: the row says so by its empty frame) */ }
    }
    $('rdetail').addEventListener('click', async (e) => {
        const b = e.target.closest('button[data-act]');
        const row = e.target.closest('.thing');
        if (!b || !row || !M.detail) return;
        const d = M.detail, t = d.things[Number(row.dataset.k)], form = row.querySelector('.tform');
        if (b.dataset.act === 'ask') { form.hidden = false; form.querySelector('input').focus(); return; }
        if (b.dataset.act === 'no') { form.hidden = true; row.querySelector('[data-act="ask"]').focus(); return; }
        if (b.dataset.act === 'open') {
            const fs = walkFindings(t);
            B.place('work');
            if (d.kind === 'sweep') { $('libFind').value = (t.where[0] || '').split('@')[0].replace(/_/g, ' '); $('libFind').dispatchEvent(new Event('input')); return; }
            const s = B.Q.list.find((x) => x.rel === `watch|${d.id}|*`);
            if (s && fs.length) {
                $('watchRun').value = s.run;
                await B.runSeq(s);
                // (the strip numbers the walk's findings by first frame: the thing's first one by its frame and lane)
                const n = B.seq().findings.findIndex((x) => x[2] === fs[0].from && x[1] === t.rule);
                B.select(Math.max(0, n), true);
            }
            return;
        }
        if (b.dataset.act === 'yes' || b.dataset.act === 'undo') {
            const why = b.dataset.act === 'yes' ? row.querySelector('input').value.trim() : '';
            if (b.dataset.act === 'yes' && !why) { row.querySelector('input').focus(); row.querySelector('label').textContent = 'A reason is needed: why is it known?'; return; }
            const res = await (await fetch(`/api/accept?fold=${encodeURIComponent(t.fold)}${b.dataset.act === 'undo' ? '&undo=1' : ''}`, { method: 'POST', body: why })).json();
            $('status').textContent = res.ok ? (res.known ? `accepted as known: ${thingWords(t)}` : `no longer known: ${thingWords(t)}`) : res.error;
            const k = row.dataset.k;
            await loadReview();
            await pickRun(M.sel);
            const again = $('rdetail').querySelector(`.thing[data-k="${k}"] button[data-act]`); if (again) again.focus();
        }
    });
    $('rdetail').addEventListener('keydown', (e) => {
        if (e.key === 'Enter' && e.target.matches('.tform input')) { e.preventDefault(); e.target.closest('.thing').querySelector('[data-act="yes"]').click(); }
        if (e.key === 'Escape' && e.target.matches('.tform input')) { e.preventDefault(); e.stopPropagation(); e.target.closest('.thing').querySelector('[data-act="no"]').click(); }
    });

    // ---------------------------------------------------------------- a look that changed unasked (picture 7b)
    function listLooks(r, d) {
        const open = d.looks.filter((l) => !l.decided).length;
        let h = `<h2>${esc(r.what)} <span class="t2">${d.looks.length} look${d.looks.length === 1 ? '' : 's'} changed · ${d.looks.length - open} of ${d.looks.length} decided</span></h2>`;
        h += d.looks.map((l, k) => `<div class="look${l.decided ? ' decided' : ''}" data-k="${k}"><div class="lhead"><b>${esc(lookName(l.rec))}</b> <span class="t2" id="lookWhere${k}">${num(l.pixels)} drawn part${l.pixels === 1 ? '' : 's'} differ</span>${l.decided ? ` <span class="t2">· ${esc(l.decided === 'kept' ? 'kept as it draws now' : 'the old look put back')}</span>` : ''}</div>` +
            `<div class="lpics"><figure><canvas id="lookKept${k}"></canvas><figcaption class="t2">The look you kept last</figcaption></figure><figure><canvas id="lookNow${k}"></canvas><figcaption class="t2">What it draws now</figcaption></figure></div>` +
            `<div class="lcause" id="lookCause${k}"></div>` +
            `<div class="inrow">${l.decided ? '' : `<button type="button" class="btn" data-look="kept">Keep this look</button><button type="button" class="btn" data-look="back" disabled>Put the old look back</button>`}<button type="button" class="btn" data-look="open">Open</button></div></div>`).join('');
        h += '<div class="inrow"><button type="button" class="btn" id="copyReport">Copy this report</button></div>';
        $('rdetail').innerHTML = h;
        $('copyReport').addEventListener('click', () => copy(reportText(r, d), 'the report'));
        // (one look at a time, and none once another run is shown: all at once, a run of 98 changed looks queued 98 draws in
        // front of every other request of the window - the game picker waited 16 s behind one such run)
        (async () => { for (let k = 0; k < d.looks.length && M.detail === d; k++) await drawLook(d.looks[k], k); })();
    }
    function lookName(rec) {
        const f = rec.split('\\').pop().replace(/\.flstate\.json$/, '');
        const m = /^(.*)_(\d+x\d+)_f(\d+)$/.exec(f);
        return m ? `${B.plain(m[1].replace(/^(pad|kbm)_|_(pad|kbm)$/g, ''))}, ${/(^|_)kbm(_|$)/.test(m[1]) ? 'keyboard and mouse' : 'pad'}, ${m[2].replace('x', ' × ')}` : f;
    }
    async function drawLook(l, k) {
        let res;
        try { res = await (await fetch('/api/look?rec=' + encodeURIComponent(l.rec), { cache: 'no-store' })).json(); } catch (e) { res = { ok: false, error: e.message || String(e) }; }
        const cause = $('lookCause' + k);
        if (!cause) return;
        if (!res.ok) { cause.innerHTML = `<div class="err">${esc(res.error)}</div>`; return; }
        l.res = res;
        cause.innerHTML = res.cause.length ? 'Cause: ' + res.cause.map((c) => `<b>${esc(B.layoutWords(c.name))} ${esc(c.kept)} → ${esc(c.now)}</b> <span class="t3">${esc(c.name)}</span>`).join('; ')
            : '<span class="t2">Cause: no layout number or constant differs from the ones it was kept with: the HUD’s code draws it differently.</span>';
        const back = $('rdetail').querySelector(`.look[data-k="${k}"] [data-look="back"]`);
        if (back) { back.disabled = !res.cause.length; back.title = res.cause.length ? 'writes the numbers it was kept with back into the HUD’s files (Keep)' : 'only a layout number or constant can be put back from here: the code that changed is yours to undo'; }
        // both drawn with the bench's renderer, then the place that differs measured on the pixels
        const r = B.offscreen();
        if (!r) return;
        try {
            const a = await B.atlasOf(res.atlas); r.setAtlas(a.atlas, a.img); B.S.sizeAtlas = res.atlas;
            const px = {};
            let W = 0, H = 0;
            for (const [which, id] of [['kept', 'lookKept' + k], ['now', 'lookNow' + k]]) {
                const v = FLDL.validate(res[which]);
                if (!v.list) throw new Error(v.errors.join('; '));
                [W, H] = res[which].size; // (the list's own size: the moment's recorded screen)
                r.draw(v.list, W, H, { background: [0, 0, 0], stretch: false, enabled: B.enabled });
                px[which] = new Uint8ClampedArray(r.pixels().buffer.slice(0));
                const cv = $(id); cv.width = W; cv.height = H;
                cv.getContext('2d').putImageData(new ImageData(px[which], W, H), 0, 0);
            }
            let x0 = W, y0 = H, x1 = -1, y1 = -1, n = 0;
            for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
                const o = (y * W + x) * 4;
                if (px.kept[o] !== px.now[o] || px.kept[o + 1] !== px.now[o + 1] || px.kept[o + 2] !== px.now[o + 2]) { n++; x0 = Math.min(x0, x); y0 = Math.min(y0, y); x1 = Math.max(x1, x); y1 = Math.max(y1, y); }
            }
            const where = $('lookWhere' + k);
            if (n) {
                where.textContent = `x ${x0} to ${x1}, y ${y0} to ${y1} · ${num(n)} pixels`;
                // the place at true pixels: both pictures cut to it (and a margin)
                const m = 24, cx = Math.max(0, x0 - m), cy = Math.max(0, y0 - m), cw = Math.min(W, x1 + m) - cx, ch = Math.min(H, y1 + m) - cy;
                for (const id of ['lookKept' + k, 'lookNow' + k]) {
                    const cv = $(id), full = cv.getContext('2d').getImageData(cx, cy, cw, ch);
                    cv.width = cw; cv.height = ch; cv.getContext('2d').putImageData(full, 0, 0);
                }
            } else where.textContent = 'no pixel differs at this size (the lists differ in what is not drawn)';
        } catch (e) { cause.insertAdjacentHTML('beforeend', `<div class="err">Not drawn here: ${esc(e.message || e)}</div>`); }
    }
    $('rdetail').addEventListener('click', async (e) => {
        const b = e.target.closest('button[data-look]');
        const row = e.target.closest('.look');
        if (!b || !row || !M.detail) return;
        const d = M.detail, l = d.looks[Number(row.dataset.k)];
        if (b.dataset.look === 'open') { B.place('work'); B.pick(l.rec); return; }
        b.disabled = true;
        if (b.dataset.look === 'back') {
            // the numbers it was kept with written back through the same Keep as the workbench's (only the maintainer presses this)
            const body = `rec ${l.rec}\n` + l.res.cause.map((c) => `layout ${c.name}=${c.kept}`).join('\n') + '\n';
            const k = await (await fetch('/api/keep?write=1', { method: 'POST', body })).json();
            if (!k.ok) { $('status').textContent = `not put back: ${k.error}`; b.disabled = false; return; }
        }
        const res = await (await fetch(`/api/lookdecide?id=${encodeURIComponent(d.id)}&rec=${encodeURIComponent(l.rec)}&how=${b.dataset.look === 'kept' ? 'kept' : 'put%20back'}`, { method: 'POST' })).json();
        $('status').textContent = res.ok ? `the look: ${res.decided}` : res.error;
        await loadReview();
        await pickRun(M.sel);
    });

    // Review's keys (344_ 2.5): J / K the next / previous run, Enter opens it (the detail takes the focus)
    document.addEventListener('keydown', (e) => {
        if (B.S.place !== 'review' || !$('cmdk').hidden || e.ctrlKey || e.altKey || e.metaKey) return;
        const t = e.target;
        if (t && (/^(TEXTAREA|SELECT)$/.test(t.tagName) || (t.tagName === 'INPUT' && !/^(checkbox|radio|button)$/.test(t.type)))) return;
        const k = e.key.toLowerCase();
        if (k === 'j' || k === 'k') {
            e.preventDefault();
            const rows = [...$('runsBox').querySelectorAll('tr[data-i]')].map((x) => Number(x.dataset.i));
            const at = rows.indexOf(M.sel), next = rows[Math.max(0, Math.min(rows.length - 1, at + (k === 'j' ? 1 : -1)))];
            if (next !== undefined) { pickRun(next); const b = $('runsBox').querySelector(`button.rlink[data-i="${next}"]`); if (b) b.focus(); }
        } else if (e.key === 'Enter' && t && t.matches && t.matches('button.rlink')) {
            e.preventDefault();
            pickRun(Number(t.dataset.i)).then(() => { $('rdetail').tabIndex = -1; $('rdetail').focus(); });
        }
    });
    window.addEventListener('bench:place', (e) => { if (e.detail === 'review') loadReview(); });

    // ================================================================ the picture area's states (344_ 2.6, picture 6)
    // One box over the picture area: a sentence of cause in the window's words, what is kept, at most two buttons. A banner
    // (a failed build, an old recording) stands over the top of the picture and leaves it seen; a centred state takes its place.
    const ST = { now: '', hot: { since: 0, last: Number(B.prefs.lastBuildMs) || 0 }, said: {} };
    function state(kind, html, banner) {
        ST.said[kind] = html ? { html, banner } : null;
        const order = ['nogame', 'stopped', 'build', 'building', 'nomatch', 'oldrec', 'first']; // (the first-time banner gives way to any other)
        const top = order.find((k) => ST.said[k]);
        const box = $('stateBox');
        ST.now = top || '';
        box.hidden = !top;
        box.className = 'statebox' + (top && ST.said[top].banner ? ' banner' : ' centre');
        box.dataset.state = ST.now;
        box.innerHTML = top ? ST.said[top].html : '';
        $('pictureArea').classList.toggle('dim', !!ST.said.build);
        $('pictureArea').classList.toggle('covered', !!top && !ST.said[top].banner);
    }
    $('stateBox').addEventListener('click', async (e) => {
        const b = e.target.closest('button[data-st]');
        if (!b) return;
        const a = b.dataset.st;
        if (a === 'copyerr') copy(ST.log || '', 'the error');
        else if (a === 'copypath') copy(ST.file || '', 'the file\'s path');
        else if (a === 'clear') { $('libFind').value = ''; $('libFind').dispatchEvent(new Event('input')); $('libFind').focus(); }
        else if (a === 'near') { $('libFind').value = b.dataset.v; $('libFind').dispatchEvent(new Event('input')); const r = document.querySelector('.libscroll .lrow:not(.more)'); if (r) { r.click(); } }
        else if (a === 'again') { const s = ST.stoppedSeq; state('stopped', ''); if (s) { await B.runSeq(s); B.show(0); } }
        else if (a === 'judged') state('stopped', '');
        else if (a === 'carry') { if (ST.carryKey) { B.prefs[ST.carryKey] = true; B.savePrefs(); } state('first', ''); }
        else if (a === 'recordcmd') copy(b.dataset.v, 'the command');
    });
    // a failed build, and a long one (the HUD code's watcher: /api/hot)
    window.addEventListener('bench:hot', (e) => {
        const h = e.detail;
        const building = h.state === 'building' || h.state === 'building all' || h.state === 'restarting';
        if (building && !ST.hot.since) ST.hot.since = performance.now();
        if (!building && ST.hot.since) {
            if (h.build_ms) { ST.hot.last = h.build_ms; B.prefs.lastBuildMs = h.build_ms; B.savePrefs(); }
            ST.hot.since = 0;
        }
        const files = (h.changed || []).join(', ');
        if (building) {
            const sec = (performance.now() - ST.hot.since) / 1000;
            // a picture that takes under 0.3 s shows no progress at all
            if (sec >= 0.3) {
                const about = h.state === 'building all' ? Math.max(20, Math.round(ST.hot.last / 1000)) : Math.max(1, Math.round(ST.hot.last / 1000));
                const n = B.changeCount();
                state('building', `<div class="sbody"><h3>Building the bench: ${Math.floor(sec)} of about ${ST.hot.last || h.state === 'building all' ? about : '?'} seconds</h3>` +
                    `<p>${h.state === 'building all' ? `A file the whole bench reads has changed${files ? ` (${esc(files)})` : ''}.` : `The HUD code changed${files ? ` (${esc(files)})` : ''}.`}</p>` +
                    `<div class="bar" role="progressbar" aria-valuemin="0" aria-valuemax="100" aria-valuenow="${ST.hot.last ? Math.min(99, Math.round(sec * 100000 / ST.hot.last)) : 0}"><i style="width:${ST.hot.last ? Math.min(99, sec * 100000 / ST.hot.last) : 0}%"></i></div>` +
                    `<p>Your open moment and your ${n} change${n === 1 ? '' : 's'} are kept.</p></div>`);
            }
        } else if (ST.said.building) state('building', '');
        if (h.state === 'failed') {
            if (!ST.failedAt) ST.failedAt = ST.lastGood || new Date();
            ST.log = h.log || h.message || '';
            const m = /^\s*([^\r\n(]+\.(?:cpp|h))\((\d+)\)/m.exec(ST.log);
            ST.file = m ? m[1].trim() : '';
            const lines = ST.log.split(/\r?\n/).filter((l) => /error|warning C|fatal/i.test(l)).slice(0, 6).join('\n') || ST.log.split(/\r?\n/).slice(-6).join('\n');
            state('build', `<div class="sline"><span class="tri" aria-hidden="true"></span> <span><b>Your last save did not build.</b> The picture is the last one that did, from ${esc(clock(ST.failedAt))}.</span></div>` +
                `<pre>${esc(lines)}</pre><div class="inrow"><button type="button" class="btn small" data-st="copyerr">Copy the error</button>${ST.file ? `<button type="button" class="btn small" data-st="copypath" title="${esc(ST.file)}">Copy the file’s path</button>` : ''}</div>`, true);
        } else {
            if (h.state === 'ready' || h.state === 'idle') ST.lastGood = new Date();
            ST.failedAt = null;
            if (ST.said.build) state('build', '');
        }
    });
    // an old recording (a member the record lacks: drawn with its default, never judged equal)
    window.addEventListener('bench:drawn', (e) => {
        const { res, rec } = e.detail;
        if (res.ok && /^PARTIAL/.test(res.verdict || '')) {
            // "PARTIAL: an older recording (not recorded: a, b, c; ...)": said as how many values are missing, the first two named
            const miss = (/not recorded: ([^);]*)/.exec(res.verdict) || [, ''])[1].split(',').map((x) => x.trim().split('.').pop()).filter(Boolean);
            const why = miss.length ? `This moment was recorded before the HUD read ${miss.length === 1 ? 'one of its values' : `${miss.length} of its values`} (${miss.slice(0, 2).join(', ')}${miss.length > 2 ? ` and ${miss.length - 2} more` : ''}), so ${miss.length === 1 ? 'it is' : 'they are'} missing.`
                : `${String(res.verdict).replace(/^PARTIAL:\s*/, '').replace(/^./, (c) => c.toUpperCase())}.`;
            const m = /_(\d+x\d+)_f\d+\.flstate\.json$/.exec(rec || '') || [];
            const cmd = `tests\\game\\bench_record.ps1 -Instance <your test instance> -Sizes ${m[1] || '1280x800'} -Forms ${/(^|\\|_)kbm_/.test(rec || '') ? 'kbm' : 'pad'}`;
            state('oldrec', `<div class="sline">${B.Stamp('not_proven')} <span>${esc(why)} The picture uses each missing value’s default.</span></div>` +
                `<div class="inrow"><button type="button" class="btn small" data-st="recordcmd" data-v="${esc(cmd)}" title="${esc(cmd)}">Copy the command to record it again</button><span class="t2">it runs a background game with no sound</span></div>`, true);
        } else state('oldrec', '');
        if (res.ok) ST.lastGood = new Date();
    });
    // the engine (or a run) stopped part way: what was judged, that it is not a pass, play it again
    window.addEventListener('bench:seqrun', (e) => {
        const { s, res } = e.detail;
        const r = res.ok && res.report;
        if (r && r.error && r.per_frame && r.per_frame.length) {
            ST.stoppedSeq = s;
            const n = r.per_frame.length, name = s.kind === 'watch' ? B.transitionWords(s.name) : B.seqItem(s).name;
            state('stopped', `<div class="sbody"><h3>${r.engine ? 'The game’s engine' : 'The sequence'} stopped at frame ${n}</h3>` +
                `<p>It was playing “${esc(name)}”. Frames 0 to ${n - 1} are judged. From frame ${n} on nothing is judged, and this run does not count as a pass.</p>` +
                `<p class="t2">${esc(r.error)}</p>` +
                '<div class="inrow"><button type="button" class="btn main" data-st="again">Play it again from the start</button><button type="button" class="btn" data-st="judged">Show what was judged</button></div></div>');
        } else state('stopped', '');
    });
    // a search with no result: the nearest name
    function distance(a, b) {
        const d = Array.from({ length: b.length + 1 }, (_, i) => i);
        for (let i = 1; i <= a.length; i++) {
            let prev = d[0]; d[0] = i;
            for (let j = 1; j <= b.length; j++) { const t = d[j]; d[j] = Math.min(d[j] + 1, d[j - 1] + 1, prev + (a[i - 1] === b[j - 1] ? 0 : 1)); prev = t; }
        }
        return d[b.length];
    }
    window.addEventListener('bench:search', (e) => {
        const { q, none, names, also } = e.detail;
        if (!none) { state('nomatch', ''); return; }
        const ql = q.toLowerCase();
        // the nearest: the name whose words come closest to what was typed
        let best = '', bd = 1e9;
        for (const n of new Set(names)) {
            const words = n.toLowerCase().split(/[\s,]+/);
            const dd = Math.min(distance(ql, n.toLowerCase()), ...words.map((w) => distance(ql, w) + 0.1));
            if (dd < bd) { bd = dd; best = n; }
        }
        const near = best && bd <= Math.max(2, ql.length / 3);
        state('nomatch', `<div class="sbody"><h3>No moment matches “${esc(q)}”</h3><p>${near ? `Did you mean <button type="button" class="linkbtn" data-st="near" data-v="${esc(best)}"><b>${esc(best)}</b></button>? ` : ''}${also ? 'A setting or layout number matches: the Change tab finds it.' : 'No setting or layout number matches either.'}</p>` +
            '<div class="inrow"><button type="button" class="btn" data-st="clear">Clear the search</button></div></div>');
    });
    // the first time with a game, and no game found (the game picker, unit 5: /api/about says how far its pictures are proven)
    function aboutStates(a) {
        if (!a.game) state('nogame', '<div class="sbody"><h3>No game found</h3><p>The bench draws a HUD over a game’s own files and found none. Start the HUD Bench from the FLvibed folder beside a game, or give it one with --install.</p></div>');
        else if (a.proven === false && !B.prefs['carryOn_' + (a.folder || a.game)]) {
            // (a banner, not a cover: the picture stays usable; "Carry on without" puts it away for this game)
            ST.carryKey = 'carryOn_' + (a.folder || a.game);
            const cmd = `${FB} prove ${quote(a.folder || a.game)}`;
            state('first', `<div class="sline">${B.Stamp('not_proven')} <span><b>Not proven for ${esc(a.game)}.</b> The bench can draw this game’s HUD, but has never compared its drawing with the game itself here. ` +
                'Proving takes about 15 minutes; it runs by itself in a copy of the game, with nothing on your screen and no sound.</span></div>' +
                `<div class="inrow"><button type="button" class="btn small" data-st="recordcmd" data-v="${esc(cmd)}" title="${esc(cmd)}">Prove it now: copy its command</button><button type="button" class="btn small" data-st="carry">Carry on without</button>` +
                '<span class="t2">the proof’s game half waits while games are switched off on this PC</span></div>', true);
        }
    }
    window.addEventListener('bench:ready', (e) => {
        const h = e.detail;
        aboutStates(B.S.about || {});
        loadReview(); // (the count beside Review, on every start)
        // the first start (no game chosen yet: /api/about's chosen) opens the picker, unless a link names what to show
        if (h.get('place') === 'games' || (!B.S.about.chosen && ![...h.keys()].length)) B.place('games');
        if (h.get('place') === 'review') {
            B.place('review');
            const id = h.get('run');
            if (id) { const go = () => { const i = M.runs.findIndex((r) => r.id === id); if (i >= 0) pickRun(i); }; loadReview().then(go); }
        }
    });

    // ================================================================ which game, and which HUD (344_ 2.1, picture 5: unit 5)
    // The games found (/api/games: E4's ReadInstall of each folder, its proof from the proof store), one added by its folder, one
    // chosen (/api/usegame: the bench must start on it; the server then ends and the launcher starts it on that game). The HUDs:
    // HUD 2 is drawn here; the game's own HUD is drawn by the classic drawer from a game's records (flbench classic), not yet in
    // this window, and says so.
    // (/api/installs is `flbench installs`: each game also identified - the exe's SHA-1, the build tools\bench\installs.tsv names,
    // its proof planned or not - with the builds the bench knows and the proof store's sets, shown under the table)
    const G = { list: [], known: [], proofs: [], pick: '', gamesOff: false, hud: 'hud2' };
    // (the base, then the mods in it in order: "Freelancer: HD Edition 0.7.1 + FrontierSpace V1.75.6")
    function gameName(g) {
        const hde = /changelog v([^,]+)/.exec(g.version || '');
        const v = /^(1\.[01])/.exec(g.version || '');
        const base = g.product === 'Freelancer: HD Edition' ? `Freelancer: HD Edition${hde ? ' ' + hde[1] : ''}` : `${g.product || 'Freelancer'}${v ? ' ' + v[1] : ''}`;
        return g.modsLine ? `${base} + ${g.modsLine}` : base;
    }
    // what runs with a game, in plain words (classic\runtime.h, tools\setup\flmm_state.h): its mods and how they were found,
    // what does not add up about them, each DLL the game would load that does not load and why, and what is in operation
    function runsWith(g) {
        if (g.worst >= 3) return '';
        const mods = g.mods || [], probs = g.modProblems || [], not = g.notLoaded || [], run = g.running || [];
        const list = (title, items, cls) => items.length ? `<p class="t2"><b>${title}</b></p><ul class="small${cls ? ' ' + cls : ''}">${items.map((x) => `<li>${esc(x)}</li>`).join('')}</ul>` : '';
        const sum = [mods.length ? `${mods.length} mod${mods.length === 1 ? '' : 's'}` : 'no mods found', not.length ? `${not.length} not loaded` : '', probs.length ? `${probs.length} to check` : ''].filter(Boolean).join(' · ');
        return `<details class="runswith"><summary class="t3 small">What runs with it <span class="t3">(${esc(sum)})</span></summary>` +
            list('Mods in it' + (g.modsHow ? ` <span class="t3">(found by ${esc(g.modsHow)})</span>` : ''), mods) +
            list('Not as it should be', probs, 'warn') +
            list('Listed, but the game does not load it', not, 'warn') +
            list('In operation when the game runs', run) + '</details>';
    }
    function inItWords(g) {
        if (g.worst >= 3) return g.refused;
        const n = g.plugins.length;
        const drawn = g.caps.filter((c) => c.level === 0).length, part = g.caps.filter((c) => c.level === 1).length, not = g.caps.filter((c) => c.level === 2).length;
        return `${n ? `${n} plug-in${n === 1 ? '' : 's'}` : 'No plug-ins'}; the bench draws ${drawn} of its ${g.caps.length} parts natively${part ? `, ${part} in part` : ''}${not ? `, ${not} not` : ''}`;
    }
    async function loadGames() {
        const box = $('games');
        box.innerHTML = '<h1>Which game, and which HUD?</h1><p class="t2">Reading the game folders...</p>';
        let res;
        try { res = await (await fetch('/api/installs', { cache: 'no-store' })).json(); } catch (e) { res = { ok: false, error: e.message || String(e) }; }
        if (!res.ok) { box.innerHTML = `<h1>Which game, and which HUD?</h1><div class="err">${esc(res.error)}</div>`; return; }
        G.list = res.games; G.known = res.known || []; G.proofs = res.proofs || []; G.gamesOff = res.gamesOff; G.hud = B.S.hud;
        if (!G.pick || !G.list.some((g) => g.folder === G.pick)) G.pick = (G.list.find((g) => g.current) || G.list[0] || {}).folder || '';
        listGames();
    }
    function listGames() {
        const cur = G.list.find((g) => g.folder === G.pick) || {};
        // (the build: the name tools\bench\installs.tsv gives the exe's SHA-1, else said plainly; the whole SHA-1 in the tooltip)
        const ident = (g) => g.worst >= 3 || !g.exeSha1 ? '' : `<div class="t3 small" title="Freelancer.exe SHA-1 ${esc(g.exeSha1)}${g.exeVersion ? ', FileVersion ' + esc(g.exeVersion) : ''}">${esc(g.build || 'a Freelancer.exe the bench has not seen')} · exe ${esc(g.exeSha1.slice(0, 12))}</div>`;
        const row = (g, i) => `<tr class="${g.folder === G.pick ? 'on' : ''}${g.worst >= 3 ? ' refused' : ''}" data-i="${i}"><td><label><input type="radio" name="game" value="${i}"${g.folder === G.pick ? ' checked' : ''}${g.worst >= 3 ? ' disabled' : ''}> <b>${esc(gameName(g))}</b></label>${g.current ? ' <span class="t2">(open now)</span>' : ''}${ident(g)}</td>` +
            `<td class="t2" title="${esc(g.folder)}">${esc(g.rel.length > 48 ? '...' + g.rel.slice(-46) : g.rel)}</td><td class="t2">${esc(inItWords(g))}${runsWith(g)}</td>` +
            `<td>${g.worst >= 3 ? '' : g.proven ? `${B.Stamp('proven')} <span class="t2">${esc(g.proof)}</span>` : `${B.Stamp('not_proven')} <button type="button" class="btn small" data-prove="${i}" title="${esc(`${FB} prove ${quote(g.folder)}`)}">Prove it...</button> <span class="t2">${g.proofState === 'planned' ? 'its plan is written; ' : ''}about 15 minutes, by itself</span>`}</td></tr>`;
        const relOf = (f) => { const g = G.list.find((x) => x.folder === f); return g ? g.rel : f; };
        const knownRows = G.known.map((k) => `<tr data-k="${esc(k.exeSha1)}"><td>${esc(k.name)}</td><td class="t2" title="${esc(k.exeSha1)}">${esc(k.exeSha1.slice(0, 12))}</td><td class="t2">${k.here.length ? esc(k.here.map(relOf).join('; ')) : 'not on this PC'}</td><td class="t3">${esc(k.seen)}</td></tr>`).join('');
        const proofRows = G.proofs.map((p) => `<tr data-p="${esc(p.key)}"><td class="t2">${esc(p.key)}</td><td>${p.state === 'proven' ? B.Stamp('proven') : `${B.Stamp('not_proven')} <span class="t2">${p.state === 'planned' ? 'only its plan' : 'empty'}</span>`}</td><td class="t2">${p.game ? esc(relOf(p.game)) : 'no game here has this key now'}</td></tr>`).join('');
        const idents = `<details class="idents" id="gameIdents"><summary>How the games are identified <span class="t3">(${G.known.length} builds known · ${G.proofs.length} proof sets)</span></summary>` +
            '<p class="t2">A game is known by its Freelancer.exe (its SHA-1, named in tools\\bench\\installs.tsv); its pictures are proven by a proof set kept under its install key (what decides its picture: the exe, dacom.ini, the graphics chain, the HUD files, the plug-ins, the interface data, this PC’s display adapter). ' +
            `<button type="button" class="btn small" id="installsCmd" title="${esc(`${FB} installs`)}">Copy as command</button></p>` +
            `<table class="runs known"><tr><th>Build the bench knows</th><th>Freelancer.exe</th><th>On this PC</th><th>Seen</th></tr>${knownRows}</table>` +
            `<table class="runs proofs"><tr><th>Proof set</th><th>State</th><th>Its game</th></tr>${proofRows || '<tr><td colspan="3" class="t2">none yet</td></tr>'}</table></details>`;
        let h = '<h1>Which game, and which HUD?</h1>' + (B.S.about.chosen ? '' : '<p><b>First start:</b> choose the game and the HUD to work on; the bench remembers them and opens on them next time (this page stays one click away: the sentence’s “another game...”).</p>') +
            '<p class="t2">The bench reads the game folder you choose and never changes it.</p>' +
            '<h2>Games found on this PC</h2><table class="runs games"><tr><th>Game</th><th>Folder</th><th>What is in it</th><th>How far the bench’s pictures are proven for it</th></tr>' +
            G.list.map(row).join('') + '</table>' + idents +
            '<div class="inrow addgame"><label for="gameFolder" class="t2">Add a game folder</label><input type="text" id="gameFolder" placeholder="the folder that holds EXE\\Freelancer.exe" aria-label="a game folder"><button type="button" class="btn" id="gameAdd">Add</button><span id="gameSaid" class="t2" role="status"></span></div>' +
            (G.gamesOff ? '<p class="t2">Games are switched off on this PC for now: a proof’s game half waits until they are on again (Prove it... copies its command).</p>' : '') +
            `<h2>HUD to show in ${esc(gameName(cur))}</h2><div class="huds">` +
            `<div class="hud${G.hud === 'game' ? ' on' : ''}"><label><input type="radio" name="hud" value="game"${G.hud === 'game' ? ' checked' : ''}> <b>The game’s own HUD</b></label><p class="t2">What this installation draws by itself, drawn by the bench from the game’s own records (a recorded moment or an engine walk). Not changed here.</p><img id="classicPic" alt="the game’s own HUD in a recorded moment" hidden><div class="t2 small" id="classicCap">${cur.current ? '' : 'drawn once the workbench is open on this game'}</div></div>` +
            `<div class="hud${G.hud === 'game' ? '' : ' on'}"><label><input type="radio" name="hud" value="hud2"${G.hud === 'game' ? '' : ' checked'}> <b>HUD 2</b> <span class="t2">a plug-in</span></label><p class="t2">Drawn from the plug-in’s code. Can be changed here, and the changes kept.</p><canvas id="hud2Pic" aria-label="HUD 2 in the moment open now"></canvas><div class="t2 small" id="hud2Cap"></div></div></div>` +
            '<p class="t2">Other HUDs: none found.</p>' +
            `<div class="inrow"><button type="button" class="btn main" id="gameOpen">${cur.current ? 'Open the workbench' : `Open the workbench on ${esc(gameName(cur))}`}</button><span id="gameOpenSaid" class="t2" role="status"></span></div>`;
        $('games').innerHTML = h;
        drawHud2();
        if (cur.current) drawClassic();
    }
    // the game's own HUD's card: a recorded moment drawn by the classic drawer in the game open now (bench_classic.js's choice)
    async function drawClassic() {
        if (window.BENCH_CLASSIC) await window.BENCH_CLASSIC.loaded();
        const k = window.BENCH_CLASSIC && window.BENCH_CLASSIC.card(), img = $('classicPic'), cap = $('classicCap');
        if (!img) return;
        if (!k) { cap.textContent = 'no recording of the game’s own HUD on this PC'; return; }
        cap.textContent = 'drawing it through the game’s own graphics chain...';
        let j;
        try { j = await (await fetch('/api/classic?' + k.q, { cache: 'no-store' })).json(); } catch (e) { j = { ok: false, error: e.message || String(e) }; }
        if (!$('classicPic')) return;
        if (!j.ok) { cap.textContent = 'not drawn: ' + j.error; return; }
        img.onload = () => { img.hidden = false; cap.innerHTML = `${B.Stamp(j.proven ? 'proven' : 'not_proven')} ${esc(k.name)}, drawn by the bench`; };
        img.src = '/api/classicimg?which=native&' + k.q;
    }
    // HUD 2's card: the moment open now, drawn by the bench (the workbench's last draw, unchanged)
    async function drawHud2() {
        const r = B.offscreen(), L = B.S.last, cv = $('hud2Pic');
        // (the first start: the picker opens before the first draw; HUD 2's card is drawn once there is one, within 10 s)
        if (cv && !L) { let n = 0; const go = () => (B.S.last ? drawHud2() : ++n < 100 && setTimeout(go, 100)); window.addEventListener('bench:drawn', go, { once: true }); return; }
        if (!r || !L || !cv) return;
        try {
            const a = await B.atlasOf(L.res.atlas); r.setAtlas(a.atlas, a.img); B.S.sizeAtlas = L.res.atlas;
            r.draw(L.before, L.res.w, L.res.h, { background: [0, 0, 0], stretch: false, enabled: B.enabled });
            cv.width = L.res.w; cv.height = L.res.h;
            cv.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(r.pixels().buffer.slice(0)), L.res.w, L.res.h), 0, 0);
            const c = B.current();
            $('hud2Cap').textContent = c ? `${B.plain(c.e.base)}, drawn by the bench` : 'drawn by the bench';
        } catch (e) { $('hud2Cap').textContent = 'not drawn here: ' + (e.message || e); }
    }
    $('games').addEventListener('change', (e) => {
        if (e.target.name === 'hud') { G.hud = e.target.value; for (const d of $('games').querySelectorAll('.hud')) d.classList.toggle('on', !!d.querySelector('input:checked')); return; }
        if (e.target.name === 'game') { G.pick = G.list[Number(e.target.value)].folder; listGames(); const r = $('games').querySelector('input[name="game"]:checked'); if (r) r.focus(); } });
    $('games').addEventListener('click', async (e) => {
        const p = e.target.closest('button[data-prove]');
        if (p) { const g = G.list[Number(p.dataset.prove)]; copy(`${FB} prove ${quote(g.folder)}`, 'the proof\'s command'); return; }
        if (e.target.id === 'installsCmd') { copy(`${FB} installs`, 'the command'); return; }
        if (e.target.id === 'gameAdd') {
            const f = $('gameFolder').value.trim().replace(/^"|"$/g, '');
            if (!f) { $('gameFolder').focus(); return; }
            const res = await (await fetch('/api/gameadd?folder=' + encodeURIComponent(f), { method: 'POST' })).json();
            if (!res.ok) { $('gameSaid').textContent = res.error; return; }
            G.list = res.games; G.known = res.known || G.known; G.proofs = res.proofs || G.proofs; G.pick = (G.list.find((g) => g.folder.toLowerCase() === f.toLowerCase().replace(/[\\/]+$/, '')) || {}).folder || G.pick; listGames();
            return;
        }
        if (e.target.id === 'gameOpen') {
            const g = G.list.find((x) => x.folder === G.pick);
            if (!g) { B.place('work'); return; }
            B.setHud(G.hud); // (the HUD chosen, remembered by the window)
            if (g.current) {
                // the game open now: remembered for the next start (research\experience\bench\game.txt), nothing restarts
                if (!B.S.about.chosen) {
                    const res = await (await fetch('/api/usegame?folder=' + encodeURIComponent(g.folder), { method: 'POST' })).json();
                    if (!res.ok) { $('gameOpenSaid').textContent = res.error; return; }
                    B.S.about.chosen = true;
                }
                B.place('work'); return;
            }
            $('gameOpenSaid').textContent = `Starting the bench on ${gameName(g)}...`;
            const res = await (await fetch('/api/usegame?folder=' + encodeURIComponent(g.folder), { method: 'POST' })).json();
            if (!res.ok) { $('gameOpenSaid').textContent = res.error; return; }
            // the launcher starts the bench again on the game (bench_app.ps1); the window opens again when it answers on it
            for (let n = 0; n < 240; n++) {
                await new Promise((q) => setTimeout(q, 500));
                try { const a = await (await fetch('/api/about', { cache: 'no-store' })).json(); if (a.ok && a.folder === g.folder) { location.hash = ''; location.reload(); return; } } catch (x) { /* (starting) */ }
            }
            $('gameOpenSaid').textContent = 'The bench did not start again on it: start HUD Bench again (it opens on the game chosen).';
        }
    });
    window.addEventListener('bench:place', (e) => { if (e.detail === 'games') loadGames(); });

    // for the hidden-window tests (tests\game\bench_parity.ps1 -Window): what the window shows, and the states reached by a planted
    // answer (the same events the window's requests send, with an answer of the real shape)
    window.BENCH_MORE = {
        openCmd, closeCmd, cmd: () => ({ open: !$('cmdk').hidden, rows: C.shown.map((e) => [e.group, e.label, e.key || '', e.cmd(), e.link ? e.link() : '']) }),
        review: () => ({ waiting: M.waiting, runs: M.runs.length, sel: M.sel, badge: $('reviewCount').hidden ? '' : $('reviewCount').textContent,
            rows: [...$('runsBox').querySelectorAll('tr[data-i]')].map((tr) => tr.textContent.replace(/\s+/g, ' ').trim()),
            detail: $('rdetail').textContent.replace(/\s+/g, ' ').trim().slice(0, 600), things: M.detail ? M.detail.things.map((t) => [t.fold, t.count, !!t.known]) : [],
            pictures: [...$('rdetail').querySelectorAll('.thing canvas')].filter((c) => c.width > 0).length }),
        games: () => ({ list: G.list.map((g) => [gameName(g), g.rel, g.worst, g.proven, g.current]), shown: [...document.querySelectorAll('#games tr[data-i]')].length, hud2: !!($('hud2Pic') && $('hud2Pic').width),
            // (the identification as the window holds it and shows it: `flbench installs`'s games, builds known and proof sets)
            ids: G.list.map((g) => [g.folder, g.exeSha1, g.build, g.proofState, g.key]), known: G.known.map((k) => [k.exeSha1, k.name, k.here]), proofs: G.proofs.map((p) => [p.key, p.state, p.game]),
            knownShown: [...document.querySelectorAll('#gameIdents tr[data-k]')].length, proofsShown: [...document.querySelectorAll('#gameIdents tr[data-p]')].length,
            identShown: [...document.querySelectorAll('#games tr[data-i] div.t3.small')].map((d) => d.textContent),
            // (what runs with each game as the window shows it: the mods line, the DLLs not loaded and the problems)
            runs: G.list.map((g) => [g.modsLine || '', (g.notLoaded || []).length, (g.modProblems || []).length]),
            runsShown: [...document.querySelectorAll('#games tr[data-i] details.runswith')].length }),
        pickRun, loadReview, state: () => ({ now: ST.now, text: $('stateBox').textContent.replace(/\s+/g, ' ').trim(), banner: $('stateBox').classList.contains('banner') }),
        plant: (kind) => {
            if (kind === 'stopped') {
                const s = B.Q.list.find((x) => x.kind === 'timeline') || B.Q.list[0];
                window.dispatchEvent(new CustomEvent('bench:seqrun', { detail: { s, res: { ok: true, report: { engine: true, error: 'the engine ended (planted by the test)', per_frame: new Array(141).fill({}) } } } }));
            } else if (kind === 'first') aboutStates({ game: 'Freelancer 1.1', proven: false });
            else if (kind === 'nogame') aboutStates({ game: '' });
            else if (kind === 'clear') { for (const k of Object.keys(ST.said)) ST.said[k] = null; state('', ''); }
        },
    };
})();
