/* The design bench's window, its Live place (plan_050 unit 6): HUD 2's model from the installed game's real state, with no
   game window - a save of a test copy (Install\instances\<n>: the number is asked, none is assumed) started hidden and
   muted, the save loaded and stepped (tools\bench\engine\live_model.ps1, the game side's `hud2 model` after every frame),
   read into HUD 2's model by the server (tools\bench\live.h) - or a made-up case (a text file: tests\unit\fixtures\hud2core,
   research\experience\bench\h2cases). The facts as a list in the field lists' order: a value, none, or UNKNOWN (not read:
   marked, never filled in). The picture: the server's answer carries `picture` (live.h Picture, the one hook for HUD 2's
   new renderer, hud2core B3/B4); until it draws, this place says so. `flbench live` does the same without the window.
   Every request has its row in tools\bench\actions.tsv. Works through window.BENCH (bench.js). */
(function () {
    'use strict';
    const B = window.BENCH;
    if (!B) return;
    const $ = (id) => document.getElementById(id);
    const esc = B.esc;
    // key / pic: the model text and the picture held, named back to the server (live.h StateJson): an unchanged one is not sent again
    const V = { model: null, show: 'all', timer: 0, opened: false, running: false, last: '', key: '', pic: '', png: '' };

    async function get(url, method) {
        const res = await fetch(url, { method: method || 'GET', cache: 'no-store' });
        let o = null;
        try { o = await res.json(); } catch (e) { o = { ok: false, error: `no answer (${res.status})` }; }
        return o;
    }
    function say(s) { $('lCap').textContent = s; }

    // ---------------------------------------------------------------- the facts
    const WORD = { v: '', n: 'none', u: 'unknown' };
    function facts() {
        const box = $('lFacts');
        const m = V.model;
        if (!m) { box.innerHTML = '<p class="t3">No model yet.</p>'; $('lCount').textContent = ''; return; }
        $('lCount').textContent = `${m.known} values · ${m.none} none · ${m.unknown} unknown`;
        const find = $('lFind').value.trim().toLowerCase();
        const rows = [];
        let group = '';
        for (const [path, k, v] of m.facts) {
            if (V.show === 'known' && k === 'u') continue;
            if (V.show === 'unknown' && k !== 'u') continue;
            if (find && !path.toLowerCase().includes(find)) continue;
            const g = path.split(/[.[]/)[0];
            if (g !== group) { rows.push(`<div class="lgroup">${esc(g)}</div>`); group = g; }
            rows.push(`<div class="lfact ${k}"><span class="name">${esc(path)}</span><span class="val">${esc(k === 'v' ? v : WORD[k])}</span></div>`);
        }
        box.innerHTML = rows.join('') || '<p class="t3">No fact matches.</p>';
    }
    function picture() {
        const m = V.model;
        const p = m && m.picture;
        $('lPicture').innerHTML = !m ? '<div class="statebox">Pick a save or a case.</div>'
            : p && p.drawn ? `<img src="${p.png}" alt="HUD 2's new renderer" style="max-width:100%;height:auto;background:#000">` // (live.h Picture)
            : `<div class="statebox">${esc(p ? p.why : 'no picture')}<br><small>${m.given.w} × ${m.given.h}, scene ${m.given.scene}</small></div>`;
    }
    function shown(m, stamp) {
        V.model = m, V.key = '';
        const p = m && m.picture;
        if (p && p.drawn && p.same) p.png = V.png; // (the picture held: not sent again)
        if (p && p.drawn && p.png) V.png = p.png, V.pic = p.key || ''; // (a key kept only with its picture)
        else V.png = '', V.pic = '';
        $('lStamp').textContent = stamp;
        facts();
        picture();
    }

    // ---------------------------------------------------------------- a made-up case
    async function cases() {
        const o = await get('/api/livecases');
        const sel = $('lCase');
        sel.innerHTML = '';
        for (const n of (o.cases || [])) sel.append(new Option(n, n));
        const want = new URLSearchParams(location.hash.slice(1)).get('case'); // (#place=live&case=<name>: a link's view)
        if (want && (o.cases || []).includes(want)) sel.value = want;
        if (sel.options.length) await showCase();
    }
    async function showCase() {
        const o = await get(`/api/livecase?name=${encodeURIComponent($('lCase').value)}`);
        if (!o.ok) { say(o.error); shown(null, ''); return; }
        say(`The case ${$('lCase').value}: a made-up model (a text file).`);
        shown(o, 'Made up');
    }

    // ---------------------------------------------------------------- a save, live
    async function listSaves() {
        const n = $('lInst').value.trim();
        if (!/^\d+$/.test(n)) { say('Give the test copy\'s number first (Install\\instances\\<n>): none is assumed.'); return; }
        say(`Reading the saves of test copy ${n}...`);
        const o = await get(`/api/livesaves?instance=${n}`);
        const sel = $('lSave');
        sel.innerHTML = '';
        if (!o.ok) { say(o.error); return; }
        for (const s of o.saves) { const op = new Option(`${s.name}${s.group === 'test' ? ' (test save)' : ''}`, s.name); op.title = `${s.bytes} bytes, ${s.modified}`; sel.append(op); }
        say(`${o.saves.length} saves on test copy ${n}.`);
    }
    async function start() {
        const n = $('lInst').value.trim(), s = $('lSave').value;
        if (!/^\d+$/.test(n) || !s) { say('A test copy\'s number and a save first.'); return; }
        const o = await get(`/api/livestart?instance=${n}&save=${encodeURIComponent(s)}&frames=180`, 'POST');
        if (!o.ok) { say(o.error); return; }
        say(`Starting ${s} on test copy ${n}, hidden and muted...`);
        poll();
    }
    async function step(k) {
        const o = await get(`/api/livestep?n=${k}`, 'POST');
        if (!o.ok) say(o.error); else poll();
    }
    async function stop() {
        const o = await get('/api/livestop', 'POST');
        if (!o.ok) say(o.error); else poll();
    }
    async function poll() {
        clearTimeout(V.timer);
        const held = V.model && $('lSource').value === 'save';
        const o = await get(`/api/livestate?have=${held ? V.key : ''}&pic=${held ? V.pic : ''}`);
        V.running = !!o.running;
        if (o.session) {
            const st = Object.fromEntries((o.status || '').split(' ').map((x) => x.split('=')).filter((x) => x.length === 2));
            const line = `${o.save} on test copy ${o.instance}: ${st.state || 'starting'}, frame ${st.frame || 0}${o.refused ? ` - model refused: ${o.refused}` : ''}${st.msg ? ` (${(o.status.split(' msg=')[1] || '').trim()})` : ''}`;
            say(line);
            if (o.model && $('lSource').value === 'save') { shown(o.model, `Live · frame ${st.frame || 0}`); V.key = o.key || ''; }
            else if (o.same && held) $('lStamp').textContent = `Live · frame ${st.frame || 0}`; // (the model held is the last frame's)
        }
        for (const id of ['lStep1', 'lStep60', 'lStep600', 'lStop']) $(id).disabled = !V.running;
        $('lStart').disabled = V.running;
        if (V.running && B.S.place === 'live') V.timer = setTimeout(poll, 400);
    }

    // ---------------------------------------------------------------- the place
    function source() {
        const save = $('lSource').value === 'save';
        for (const e of document.querySelectorAll('#live .lsave')) e.hidden = !save;
        for (const e of document.querySelectorAll('#live .lcase')) e.hidden = save;
        if (save) { shown(null, ''); poll(); } else cases();
    }
    async function open() {
        if (!V.opened) {
            V.opened = true;
            $('lSource').addEventListener('change', source);
            $('lCase').addEventListener('change', showCase);
            $('lList').addEventListener('click', listSaves);
            $('lInst').addEventListener('keydown', (e) => { if (e.key === 'Enter') listSaves(); });
            $('lStart').addEventListener('click', start);
            $('lStep1').addEventListener('click', () => step(1));
            $('lStep60').addEventListener('click', () => step(60));
            $('lStep600').addEventListener('click', () => step(600));
            $('lStop').addEventListener('click', stop);
            $('lFind').addEventListener('input', facts);
            for (const b of $('lShow').querySelectorAll('button')) b.addEventListener('click', () => {
                for (const x of $('lShow').querySelectorAll('button')) x.classList.toggle('on', x === b);
                V.show = b.dataset.v; facts();
            });
        }
        if (new URLSearchParams(location.hash.slice(1)).get('case')) $('lSource').value = 'case';
        source();
    }
    window.addEventListener('bench:place', (e) => { if (e.detail === 'live') open(); else clearTimeout(V.timer); });
    if (new URLSearchParams(location.hash.slice(1)).get('place') === 'live') B.place('live');
})();
