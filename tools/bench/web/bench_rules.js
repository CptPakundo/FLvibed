/* The design bench's window, its Rules place (plan_050 unit 17): the game-rule checks the bench carries, each a row run on a
   held hidden copy of the installed game (tools\bench\engine\press_drive.ps1 -Rows <row>: hidden, muted, stepped frames, the
   copy's player files put back byte for byte). The table (tools\bench\rule_rows.tsv: every in-game rule check, its bench row,
   carried / partial / not yet and why) beside the last run's result per row (pass / fail / cannot, its checks, why). Run starts
   the checked rows on the test copy whose number is typed (none is assumed); `flbench rules run` does the same with no window.
   Every request has its row in tools\bench\actions.tsv. Works through window.BENCH (bench.js). */
(function () {
    'use strict';
    const B = window.BENCH;
    if (!B) return;
    const $ = (id) => document.getElementById(id);
    const esc = B.esc;
    const V = { timer: 0, opened: false, picked: new Set() };

    async function get(url, method) {
        const res = await fetch(url, { method: method || 'GET', cache: 'no-store' });
        let o = null;
        try { o = await res.json(); } catch (e) { o = { ok: false, error: `no answer (${res.status})` }; }
        return o;
    }
    function say(s) { $('rCap').textContent = s; }

    function draw(o) {
        const res = Object.fromEntries((o.results || []).map((r) => [r.row, r]));
        const rows = [];
        let carried = 0;
        for (const t of o.table || []) {
            if (t.state === 'carried') carried++;
            const runnable = t.row !== '-';
            const last = (t.row || '').split(',').map((r) => res[r]).filter(Boolean);
            const word = !last.length ? '' : last.every((r) => r.result === 'pass') ? 'pass' : last.some((r) => r.result === 'fail') ? 'fail' : 'cannot';
            const why = last.map((r) => `${r.row}: ${r.result}, ${r.checks} checks${r.why ? ` - ${r.why}` : ''}`).join('; ');
            rows.push(`<div class="rrow ${esc(word)}" title="${esc(t.judges)}">`
                + `<span class="pick">${runnable ? `<input type="checkbox" data-row="${esc(t.row)}"${V.picked.has(t.row) ? ' checked' : ''} aria-label="run ${esc(t.row)}">` : ''}</span>`
                + `<span class="name">${esc(t.check)}<small>${esc(t.net)}</small></span>`
                + `<span class="row">${esc(t.row)}</span>`
                + `<span class="state s-${esc(t.state.replace(' ', ''))}">${esc(t.state)}<small>${esc(t.why)}</small></span>`
                + `<span class="last">${word ? `<b>${esc(word)}</b> ` : ''}<small>${esc(why)}</small></span></div>`);
        }
        $('rList').innerHTML = rows.join('') || '<p class="t3">No table (tools\\bench\\rule_rows.tsv).</p>';
        const checks = (o.table || []).filter((t) => t.state !== 'measure').length; // (a measure judges nothing: nothing to carry)
        $('rCount').textContent = `${checks} checks · ${carried} carried`;
        for (const c of $('rList').querySelectorAll('input[type=checkbox]'))
            c.addEventListener('change', () => { if (c.checked) V.picked.add(c.dataset.row); else V.picked.delete(c.dataset.row); });
        $('rStamp').textContent = o.run ? o.run.split(/[\\/]/).pop() : '';
    }
    async function poll() {
        clearTimeout(V.timer);
        const o = await get('/api/rules');
        if (!o.ok) { say(o.error); return; }
        draw(o);
        say(o.running ? `Running on the held copy: ${o.last || 'starting'}` : o.run ? `Last run: ${o.run}` : 'No run yet.');
        $('rRun').disabled = !!o.running;
        if (o.running && B.S.place === 'rules') V.timer = setTimeout(poll, 1000);
    }
    async function run() {
        const n = $('rInst').value.trim();
        if (!/^\d+$/.test(n)) { say('Give the test copy\'s number first (Install\\instances\\<n>): none is assumed.'); return; }
        const rows = [...V.picked].join(',');
        const o = await get(`/api/rulesrun?instance=${n}&rows=${encodeURIComponent(rows)}`, 'POST');
        if (!o.ok) { say(o.error); return; }
        say(`Running ${rows || 'the table\'s own rows'} on test copy ${n}, hidden and muted...`);
        poll();
    }
    function open() {
        if (!V.opened) {
            V.opened = true;
            $('rRun').addEventListener('click', run);
            $('rRefresh').addEventListener('click', poll);
        }
        poll();
    }
    window.addEventListener('bench:place', (e) => { if (e.detail === 'rules') open(); else clearTimeout(V.timer); });
    if (new URLSearchParams(location.hash.slice(1)).get('place') === 'rules') B.place('rules');
})();
