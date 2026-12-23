// The bench's window driven in a hidden browser, for tests\game\bench_parity.ps1 -Window (audit 321_ B6): the browser started
// headless with a profile of its own (deleted after) and its debugging port, the window opened at the bench server's
// address, one recorded state picked, the handles turned on, the loadout's top edge dragged 24 picture px down with the
// pointer (the browser's own mouse events), then the layout number the window holds, the handles it drew and a picture of
// the window. One JSON line out: {"ok", "lay": "<name>=<value>", "panels", "shot"} or {"ok": false, "error"}.
// Then (audit 344_ units 3 and 4) the Keep sheet, Ctrl Z, an arrow key with Handles off, and a watcher's sequence on the
// time strip (its lanes, its findings in time order, N, Compare's three frames).
//   node drive_window.js <browser exe> <bench url> <record rel> <profile folder> [<watcher sequence rel>]
'use strict';
const { spawn } = require('child_process');
const fs = require('fs');
const path = require('path');

const [, , exe, base, rel, prof, watchRel] = process.argv; // (watchRel: a watcher's sequence for the time strip's check, optional)
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
let browser = null;

let LAST = 'the start'; // (the last wait begun: a failure says where it was)
async function until(what, f, ms) {
    LAST = what;
    const end = Date.now() + ms;
    for (;;) {
        const v = await f();
        if (v) return v;
        if (Date.now() > end) throw new Error('timed out waiting for ' + what);
        await sleep(100);
    }
}

async function main() {
    fs.mkdirSync(prof, { recursive: true });
    browser = spawn(exe, ['--headless=new', '--remote-debugging-port=0', `--user-data-dir=${prof}`, '--no-first-run', '--no-default-browser-check',
        '--mute-audio', '--window-size=1700,1300', '--use-angle=swiftshader', '--enable-unsafe-swiftshader', 'about:blank'], { stdio: 'ignore' });
    const portFile = path.join(prof, 'DevToolsActivePort');
    const port = await until('the browser', () => fs.existsSync(portFile) && fs.readFileSync(portFile, 'utf8').split('\n')[0].trim(), 20000);
    const page = await until('a page', async () => {
        try { return (await (await fetch(`http://127.0.0.1:${port}/json/list`)).json()).find((t) => t.type === 'page'); } catch (e) { return null; }
    }, 10000);
    const ws = new WebSocket(page.webSocketDebuggerUrl);
    await new Promise((res, rej) => { ws.onopen = res; ws.onerror = rej; });
    let id = 0;
    const waiting = new Map();
    ws.onmessage = (m) => { const d = JSON.parse(m.data); if (d.id && waiting.has(d.id)) { waiting.get(d.id)(d); waiting.delete(d.id); } };
    const send = (method, params = {}) => new Promise((res) => { const i = ++id; waiting.set(i, res); ws.send(JSON.stringify({ id: i, method, params })); });
    const evaluate = async (expr) => {
        const r = await send('Runtime.evaluate', { expression: expr, awaitPromise: true, returnByValue: true });
        if (r.result && r.result.exceptionDetails) throw new Error('in the window: ' + JSON.stringify(r.result.exceptionDetails.exception || r.result.exceptionDetails.text));
        return r.result && r.result.result ? r.result.result.value : undefined;
    };
    await send('Page.enable');
    // (#place=work: a link that names the place, so a first start's picker does not stand over the workbench; the picker on a
    // first start is checked at the end, on a page with no link)
    await send('Page.navigate', { url: base + '/#place=work' });
    await until('the window', () => evaluate('!!(window.BENCH && BENCH.S.records.length && BENCH.S.last)'), 30000);
    if (!(await evaluate(`BENCH.pick(${JSON.stringify(rel)})`))) throw new Error('the window has no record ' + rel);
    await until('the state drawn', () => evaluate(`!!(BENCH.S.last && BENCH.current().rel === ${JSON.stringify(rel)})`), 30000);
    await evaluate("document.getElementById('handles').click(); document.getElementById('viewB').scrollIntoView(); true");
    const st = await until('the handles', async () => { const s = await evaluate('BENCH_EDIT.state()'); return s.reads && !s.busy ? s : null; }, 30000);
    const lo = st.panels.find((p) => p.panel === 'loadout');
    if (!lo) throw new Error('no loadout panel among the handles');
    await sleep(300);
    const geo = await evaluate("(() => { const c = document.querySelector('#viewB canvas.ov'), r = c.getBoundingClientRect(); return { l: r.left, t: r.top, w: r.width, h: r.height, cw: c.width, ch: c.height }; })()");
    const sx = geo.w / geo.cw, sy = geo.h / geo.ch;
    const x = geo.l + (lo.box[0] + lo.box[2]) / 2 * sx, y = geo.t + lo.box[1] * sy;
    const mouse = (type, yy, buttons) => send('Input.dispatchMouseEvent', { type, x, y: yy, button: 'left', buttons, clickCount: 1 });
    await mouse('mouseMoved', y, 0);
    await mouse('mousePressed', y, 1);
    for (let k = 1; k <= 6; k++) { await mouse('mouseMoved', y + 24 * sy * k / 6, 1); await sleep(120); }
    await mouse('mouseReleased', y + 24 * sy, 0);
    // the drag's last answer drawn, the reads measured again
    await sleep(800);
    const after = await until('the drag answered', async () => { const s = await evaluate('BENCH_EDIT.state()'); return !s.busy && Object.keys(s.lay).length ? s : null; }, 20000);
    await sleep(600);
    const shotFile = path.join(path.dirname(prof), path.basename(prof) + '_window.png');
    const shot = await send('Page.captureScreenshot', { format: 'png' });
    if (shot.result && shot.result.data) fs.writeFileSync(shotFile, Buffer.from(shot.result.data, 'base64'));
    const [name, value] = Object.entries(after.lay)[0];
    const fin = await evaluate('BENCH_EDIT.state()');
    // the frame and the picture area (audit 344_ units 1 and 2, 346_): the name, the two places, the three tabs, every trust
    // stamp with its word; then Compare (only what differs: the drag's change is a place that differs) and All sizes
    const frame = await evaluate(`(() => {
        const stamps = [...document.querySelectorAll('.st')];
        return { title: document.title, app: document.getElementById('appName').textContent,
            places: [...document.querySelectorAll('.place')].map((b) => b.childNodes[0].textContent.trim()).join(','),
            tabs: [...document.querySelectorAll('.tabs button')].map((b) => b.childNodes[0].textContent.trim()).join(','),
            stamp: document.getElementById('stamps').textContent.trim(),
            badStamps: stamps.filter((s) => !/^(proven|notproven|preview)$/.test(s.classList[1] || '') || !/(Proven|Not proven|Preview)$/.test(s.textContent.trim())).length,
            column: !!document.getElementById('controls'), verdict: document.getElementById('verdict').textContent.trim(),
            sentence: document.getElementById('sentence').textContent.replace(/\\s+/g, ' ').trim().slice(0, 60) };
    })()`);
    await evaluate("BENCH.setMode('compare'); document.querySelector('#cmpSeg button[data-v=diff]').click(); true");
    frame.compare = await until('what differs', () => evaluate("(() => { const p = document.getElementById('places'); const i = document.getElementById('cmpInfo'); return !p.hidden && i && i.textContent ? i.textContent.replace(/\\s+/g, ' ').trim() : null; })()"), 20000);
    frame.compareStamps = await evaluate("document.getElementById('stamps').textContent.replace(/\\s+/g, ' ').trim()");
    await evaluate("BENCH.setMode('sizes'); true");
    frame.sizes = await until('all sizes', () => evaluate("(() => { const f = [...document.querySelectorAll('#sizes figure')]; const done = f.filter((x) => x.querySelector('.st')); return f.length && done.length === f.length ? done.length + ' sizes, ' + [...new Set(done.map((x) => x.querySelector('.st').dataset.stamp))].join('/') : null; })()"), 60000);
    await evaluate("BENCH.setMode('one'); true");
    // the Change tab and Keep (audit 344_ unit 4): the sheet shows the lines first; Ctrl Z undoes one step; an arrow key with
    // Handles off changes nothing
    const key = async (k, code, mods) => {
        for (const type of ['rawKeyDown', 'keyUp']) await send('Input.dispatchKeyEvent', { type, key: k, code, modifiers: mods || 0, windowsVirtualKeyCode: { z: 90, ArrowUp: 38, n: 78 }[k] || 0 });
    };
    const keep = {};
    await evaluate("document.getElementById('keep').click(); true");
    keep.sheet = await until('the Keep sheet', () => evaluate("(() => { const b = document.getElementById('keepBox'); return !b.hidden && !document.getElementById('keepYes').disabled ? { h: b.querySelector('h3').textContent, files: b.querySelectorAll('.file').length, del: b.querySelectorAll('pre del').length, ins: b.querySelectorAll('pre ins').length, plain: b.querySelector('h4 + div') ? b.querySelector('h4 + div').textContent : '', foot: !document.getElementById('footKeep').hidden } : null; })()"), 30000);
    await evaluate("document.getElementById('keepBack').click(); document.getElementById('handles').checked && document.getElementById('handles').click(); true");
    const before = await evaluate('JSON.stringify(BENCH_EDIT.state().lay)');
    await evaluate("document.getElementById('pictureArea').focus(); true");
    await key('ArrowUp', 'ArrowUp');
    await sleep(500);
    keep.arrowNoHandles = (await evaluate('JSON.stringify(BENCH_EDIT.state().lay)')) === before;
    await evaluate("BENCH.setLay('standard.combat.ship.h', '0.2'); true");
    await sleep(300);
    keep.twoChanges = await evaluate('Object.keys(BENCH.S.lay).length');
    await evaluate("document.getElementById('pictureArea').focus(); true");
    await key('z', 'KeyZ', 2);
    await sleep(500);
    keep.afterCtrlZ = await evaluate('JSON.stringify(BENCH_EDIT.state().lay)');
    keep.ctrlZOneStep = keep.afterCtrlZ === before;
    // the time strip (audit 344_ unit 3) on a watcher's run: lanes per check, marks, the findings in time order, N to the next,
    // Compare's before / flagged / after
    let strip = null;
    if (watchRel) {
        await evaluate(`BENCH.runSeqRel(${JSON.stringify(watchRel)})`);
        const s0 = await until('the strip', () => evaluate('BENCH.seq()'), 30000);
        await evaluate("document.getElementById('pictureArea').focus(); true");
        await key('n', 'KeyN');
        const s1 = await until('N', () => evaluate('(() => { const s = BENCH.seq(); return s && s.sel >= 0 ? s : null; })()'), 10000);
        await evaluate("BENCH.setMode('compare'); true");
        const s2 = await until("Compare's three frames", () => evaluate('(() => { const s = BENCH.seq(); return s && s.trio.length === 3 ? s : null; })()'), 30000);
        const sorted = s0.findings.every((f, i) => i === 0 || s0.findings[i - 1][2] <= f[2]);
        strip = { frames: s0.frames, findings: s0.findings.length, lanes: s0.lanes, marks: s0.marks, list: s0.list.join(' '), sorted, nSel: s1.sel, nK: s1.k, firstFrom: s0.findings.length ? s0.findings[0][2] : -1, trio: s2.trio };
        await evaluate("BENCH.setMode('one'); true");
    }
    const more = await unitsFiveToEight(evaluate, key, send);
    return { ok: true, lay: `${name}=${value}`, sent: fin.sent, panels: st.panels.filter((p) => p.n).map((p) => p.panel).join(' '), shot: shotFile, frame, keep, strip, more };
}

// Audit 344_ units 6, 7 and 8 (346_ "UNITS 5-8"): the keys (scoped, the off switch, a changed key, Tab only focus), Find or do
// anything and its commands and links, Review (the list, a thing accepted as known and undone, a changed look kept), the
// picture area's states (each reached by a planted fault: a real one where it can be: a search, an old recording, a save that
// does not build), the contrast of every text in both themes, and every control reached by Tab.
async function unitsFiveToEight(evaluate, key, send) {
    const m = {};
    const press = async (k, code, vk, mods) => { for (const type of ['rawKeyDown', 'char', 'keyUp']) { if (type === 'char' && (mods & 2 || k.length !== 1)) continue; await send('Input.dispatchKeyEvent', { type, key: k, code, text: type === 'char' ? k : undefined, modifiers: mods || 0, windowsVirtualKeyCode: vk }); } };
    const mode = () => evaluate('BENCH.S.mode + "/" + BENCH.S.cmp');
    await evaluate("BENCH.place('work'); BENCH.setMode('one'); BENCH.leaveSeq(); document.getElementById('pictureArea').focus(); true");
    await sleep(300);
    // ---- keys: S in the picture area = Compare side by side; off: nothing; a changed key: W does it and S no longer
    const k = {};
    await evaluate("BENCH.prefs.letters = false; BENCH.listKeys(); document.getElementById('pictureArea').focus(); true");
    await press('s', 'KeyS', 83); await sleep(300);
    k.offStays = (await mode()).startsWith('one');
    await evaluate("BENCH.prefs.letters = true; BENCH.prefs.keymap = { s: 'w' }; BENCH.listKeys(); document.getElementById('pictureArea').focus(); true");
    await press('s', 'KeyS', 83); await sleep(300);
    k.oldKeyStays = (await mode()).startsWith('one');
    await press('w', 'KeyW', 87); await sleep(500);
    k.newKey = await mode();
    await evaluate("BENCH.prefs.keymap = {}; BENCH.savePrefs(); BENCH.listKeys(); BENCH.setMode('one'); true");
    // a letter outside the picture area does nothing (the focus on the library's search would type it; on a tab it is ignored)
    await evaluate("document.querySelector('.tabs button.on').focus(); true");
    await press('d', 'KeyD', 68); await sleep(300);
    k.outsideStays = (await mode()).startsWith('one');
    // Tab only moves the focus: with Handles on and a part picked, Tab changes no number
    const lay0 = await evaluate('JSON.stringify(BENCH.S.lay)');
    await evaluate("document.getElementById('pictureArea').focus(); true");
    for (let i = 0; i < 3; i++) await press('Tab', 'Tab', 9);
    k.tabOnlyFocus = (await evaluate('JSON.stringify(BENCH.S.lay)')) === lay0;
    k.sheet = await evaluate("[...document.querySelectorAll('#keysPop .keycap')].length + ' keys, switch ' + !!document.getElementById('letterKeys2')");
    m.keys = k;
    // ---- Find or do anything: Ctrl K opens it; "side by side" + Enter does it; every entry's command is an action of actions.tsv
    await evaluate("document.getElementById('pictureArea').focus(); true");
    await press('k', 'KeyK', 75, 2); await sleep(400);
    const c = { opened: await evaluate("!document.getElementById('cmdk').hidden && document.activeElement === document.getElementById('cmdFind')") };
    await evaluate("(() => { const i = document.getElementById('cmdFind'); i.value = 'side by side'; i.dispatchEvent(new Event('input')); return true; })()");
    await press('Enter', 'Enter', 13); await sleep(600);
    c.enter = await mode();
    c.closed = await evaluate("document.getElementById('cmdk').hidden");
    await evaluate("(() => { BENCH.setMode('one'); BENCH_MORE.openCmd(); const i = document.getElementById('cmdFind'); i.value = 'a'; i.dispatchEvent(new Event('input')); return true; })()");
    c.all = await evaluate("(() => { BENCH_MORE.openCmd(); BENCH_MORE.openCmd(); const i = document.getElementById('cmdFind'); i.value = ''; i.dispatchEvent(new Event('input')); const a = BENCH_MORE.cmd().rows; i.value = 'pad fight'; i.dispatchEvent(new Event('input')); const b = BENCH_MORE.cmd().rows; i.value = 'review'; i.dispatchEvent(new Event('input')); const r = BENCH_MORE.cmd().rows; BENCH_MORE.closeCmd(); return a.concat(b, r); })()");
    m.cmd = c;
    // ---- a link to a moment opens exactly that moment (checked by navigating to it, at the end)
    m.linkRec = await evaluate('BENCH.link()');
    // ---- Review: the list and the count beside it; a thing accepted as known (the reason asked) and undone
    await evaluate("BENCH.place('review'); true");
    const r = {};
    await until('Review', () => evaluate('(() => { const v = BENCH_MORE.review(); return v.runs && v.sel >= 0 ? v : null; })()'), 30000);
    // (the run with things to look at: a watcher's; the newest run may be the planted looks one)
    await evaluate("(async () => { const a = await (await fetch('/api/review')).json(); const i = a.runs.findIndex((x) => x.kind === 'watch' && x.things > 0); if (i >= 0) await BENCH_MORE.pickRun(i); return true; })()");
    r.list = await until('a run with things', () => evaluate('(() => { const v = BENCH_MORE.review(); return v.things.length ? v : null; })()'), 30000);
    r.list.api = await evaluate("(async () => { const a = await (await fetch('/api/review')).json(); return { runs: a.runs.length, waiting: a.waiting }; })()");
    r.accept = await evaluate(`(async () => {
        const row = document.querySelector('#rdetail .thing:not(.decided)'); if (!row) return 'no undecided thing';
        const k = row.dataset.k; row.querySelector('[data-act="ask"]').click();
        row.querySelector('[data-act="yes"]').click(); await new Promise((r) => setTimeout(r, 200));
        const asked = row.querySelector('label').textContent;
        row.querySelector('input').value = 'planted by tests/game/bench_parity.ps1 -Window'; row.querySelector('[data-act="yes"]').click();
        for (let i = 0; i < 100 && !document.querySelector('#rdetail .thing[data-k="' + k + '"].decided'); i++) await new Promise((r) => setTimeout(r, 100));
        const decided = !!document.querySelector('#rdetail .thing[data-k="' + k + '"].decided'), words = document.querySelector('#rdetail h2').textContent;
        document.querySelector('#rdetail .thing[data-k="' + k + '"] [data-act="undo"]').click();
        for (let i = 0; i < 100 && document.querySelector('#rdetail .thing[data-k="' + k + '"].decided'); i++) await new Promise((r) => setTimeout(r, 100));
        return { asked, decided, words, undone: !document.querySelector('#rdetail .thing[data-k="' + k + '"].decided') };
    })()`);
    // a changed look (planted by bench_parity.ps1: a kept look drawn with another loadout height, BENCH_PLANTED_REC): its cause
    // named, then kept - that look only: any other look the run lists changed by itself and is the maintainer's to keep (four
    // kept looks were overwritten so, 30 Nov, while 98 had changed: the first of the list was kept)
    r.look = await evaluate(`(async () => {
        const planted = ${JSON.stringify(PLANTED_REC.toLowerCase().replace(/\//g, '\\'))};
        if (!planted) return 'no planted look named';
        const runs = (await (await fetch('/api/review')).json()).runs, i = runs.findIndex((x) => x.kind === 'looks' && x.looks > x.looksDecided);
        if (i < 0) return 'no changed look';
        const d = await (await fetch('/api/reviewrun?id=' + encodeURIComponent(runs[i].id))).json();
        const k = (d.looks || []).findIndex((l) => String(l.rec).toLowerCase().replace(/\\//g, '\\\\') === planted);
        if (k < 0) return 'the planted look is not among the run\\'s ' + (d.looks || []).length + ' changed looks';
        await BENCH_MORE.pickRun(i);
        const box = () => document.querySelector('#rdetail .look[data-k="' + k + '"]');
        for (let n = 0; n < 1200 && !(box() && box().querySelector('.lcause b, .lcause .t2, .lcause .err')); n++) await new Promise((r) => setTimeout(r, 100));
        await new Promise((r) => setTimeout(r, 500));
        const b = box();
        if (!b) return 'the planted look is not shown';
        const out = { k, of: d.looks.length, cause: b.querySelector('.lcause').textContent, where: b.querySelector('.lhead').textContent.replace(/\\s+/g, ' '), back: !b.querySelector('[data-look="back"]').disabled,
            pictures: [...b.querySelectorAll('.lpics canvas')].filter((c) => c.width > 0).length };
        b.querySelector('[data-look="kept"]').click();
        for (let n = 0; n < 100 && !(box() && box().classList.contains('decided')); n++) await new Promise((r) => setTimeout(r, 100));
        out.kept = !!(box() && box().classList.contains('decided'));
        return out;
    })()`);
    // J / K move the run picked
    await evaluate("(async () => { const b = document.querySelector('#runsBox button.rlink'); await BENCH_MORE.pickRun(Number(b.dataset.i)); document.querySelector('#runsBox button.rlink').focus(); return true; })()");
    const sel0 = await evaluate('BENCH_MORE.review().sel');
    await press('j', 'KeyJ', 74); await sleep(600);
    r.jMoves = (await evaluate('BENCH_MORE.review().sel')) !== sel0;
    m.review = r;
    // ---- which game, and which HUD (unit 5): the sentence's "another game..." opens it; the games read; HUD 2's picture; a
    // folder that is no game refused
    await evaluate("BENCH.place('work'); (() => { const s = document.getElementById('gameSel'); s.value = '*pick'; s.dispatchEvent(new Event('change')); return true; })()");
    const t0g = Date.now();
    m.games = await until('the games', () => evaluate('(() => { const g = BENCH_MORE.games(); return g.shown && g.hud2 ? g : null; })()'), 30000)
        .catch(async (e) => { throw new Error(`${e.message} (the window then: ${JSON.stringify(await evaluate("(() => { const g = BENCH_MORE.games(); return { place: BENCH.S.place, shown: g.shown, hud2: g.hud2, said: document.getElementById('games').textContent.replace(/\\s+/g, ' ').slice(0, 160) }; })()"))})`); });
    m.games.ms = Date.now() - t0g;
    m.games.refused = await evaluate("(async () => { document.getElementById('gameFolder').value = 'C:\\\\Windows'; document.getElementById('gameAdd').click(); for (let n = 0; n < 50 && !document.getElementById('gameSaid').textContent; n++) await new Promise((q) => setTimeout(q, 100)); return document.getElementById('gameSaid').textContent; })()");
    m.games.sentence = await evaluate("document.getElementById('gameSel').value");
    // (the game's own HUD's card: a recorded moment drawn by the classic drawer, with its stamp)
    m.games.classicCard = await until("the game's own HUD's card", () => evaluate("(() => { const i = document.getElementById('classicPic'), c = document.getElementById('classicCap'); return i && !i.hidden && i.naturalWidth ? c.textContent.replace(/\\s+/g, ' ').trim() : c && /^not drawn|^no recording/.test(c.textContent) ? 'FAILED: ' + c.textContent : null; })()"), 60000);
    await evaluate("BENCH.place('work'); true");
    // ---- the game's own HUD in the window (346_ "FINISH"): the sentence's HUD choice, its picture and stamp; Compare's one control
    // beside HUD 2 and beside the game's own frame; what differs; an engine walk's frame; another screen size; HUD 2 with the game's
    // own HUD as its partner
    const cl = {};
    const cs = () => evaluate('BENCH_CLASSIC.state()');
    let lastCs = null;
    const ready = (what, f) => until(what, async () => { const v = (lastCs = await cs()); return v.error ? { failed: v.error } : f(v) ? v : null; }, 90000)
        .catch((e) => { throw new Error(`${e.message} (the window then: ${JSON.stringify({ figs: lastCs && lastCs.figs, ready: lastCs && lastCs.ready, stamps: lastCs && lastCs.stamps, mode: lastCs && lastCs.mode })})`); });
    await evaluate("(() => { const s = document.getElementById('hudSel'); s.value = 'game'; s.dispatchEvent(new Event('change')); return true; })()");
    cl.one = await ready('the game’s own HUD', (v) => v.ready && v.shown && v.stampKeys.length === 1);
    cl.rows = cl.one.rows; cl.caps = cl.one.caps; cl.walks = cl.one.walks;
    // ---- the right column describes the game's own HUD (346_ "FINISH 2"): its verdict, Findings, Change and State by part; a
    // moment with texts it can change, a part hidden and a text changed there (the picture a Preview), then as recorded again
    {
        const rs = () => evaluate('BENCH_CLASSIC.rightState()');
        const pickT = await evaluate("(async () => { const r = await (await fetch('/api/classics')).json(); for (const c of r.captures.filter((x) => x.group === 'moment' && !x.underHud2 && x.size === '1280x800')) { const s = await (await fetch('/api/classicstate?cap=' + encodeURIComponent(c.rel) + '&frame=0')).json(); const t = s.ok && s.texts.find((x) => x.kind === 'text' && x.text); const p = s.ok && s.parts.find((x) => x.model && x.depth === 0); if (t && p) return { rel: c.rel, text: t, part: p }; } return null; })()");
        const r = { picked: pickT };
        if (pickT) {
            await evaluate(`BENCH_CLASSIC.pick(${JSON.stringify(pickT.rel)}, 0); BENCH.tab('State'); true`);
            await ready('the moment with texts', (v) => v.ready && v.sel.rel === pickT.rel && !v.info.edited);
            r.before = await until('the State tab by part', async () => { const v = await rs(); return v.st && v.parts > 0 ? v : null; }, 30000);
            await evaluate(`BENCH_CLASSIC.setEdit([${pickT.part.i}], ${JSON.stringify({ [pickT.text.i]: pickT.text.text + ' and a longer name' })}); true`);
            r.edited = await ready('the edited picture', (v) => v.ready && v.info && v.info.edited);
            r.editedRight = await rs();
            await evaluate('BENCH_CLASSIC.setEdit([], {}); true');
            r.reset = await ready('as recorded again', (v) => v.ready && v.info && !v.info.edited);
            await evaluate("BENCH.tab('Change'); true");
            r.change = (await rs()).change;
            await evaluate("BENCH.tab('Findings'); true");
        }
        cl.right = r;
    }
    await evaluate("BENCH.setMode('compare'); document.querySelector('#cmpSeg button[data-v=side]').click(); (() => { const p = document.getElementById('partner'); p.value = 'hud2'; p.dispatchEvent(new Event('change')); return true; })()");
    cl.side = await ready('HUD 2 beside it', (v) => v.ready && v.figs.join() === 'B,C' && v.stampKeys.length === 2);
    cl.partners = await evaluate("[...document.getElementById('partner').options].map((o) => o.value).join()");
    await evaluate("(() => { const p = document.getElementById('partner'); p.value = 'gameframe'; p.dispatchEvent(new Event('change')); return true; })()");
    cl.frame = await ready('the game’s own frame beside it', (v) => v.gReady && v.figs.join() === 'G,C');
    await evaluate("document.querySelector('#cmpSeg button[data-v=diff]').click(); true");
    cl.diff = await until('what differs from the game’s frame', () => evaluate("(() => { const i = document.getElementById('cmpInfo'); return i && /differ/i.test(i.textContent) ? i.textContent.replace(/\\s+/g, ' ').trim() : null; })()"), 30000);
    await evaluate("document.querySelector('#cmpSeg button[data-v=side]').click(); BENCH.setMode('one'); true");
    const walk = await evaluate("(async () => { const r = await (await fetch('/api/classics')).json(); const w = r.captures.find((c) => c.group === 'walk' && c.frames > 100 && c.size === '1280x800'); return w ? w.rel : null; })()");
    if (walk) {
        await evaluate(`BENCH_CLASSIC.pick(${JSON.stringify(walk)}, 100); true`);
        cl.walk = await ready('a walk’s frame', (v) => v.ready && v.sel.rel === walk && v.sel.frame === 100);
    }
    await evaluate("(() => { const s = document.getElementById('screen'); s.value = '1920x1080'; s.dispatchEvent(new Event('change')); return true; })()");
    cl.size = await ready('another screen size', (v) => v.ready && v.info && v.info.w === 1920);
    await evaluate("(() => { const s = document.getElementById('hudSel'); s.value = 'hud2'; s.dispatchEvent(new Event('change')); return true; })(); BENCH.setMode('compare'); document.querySelector('#cmpSeg button[data-v=side]').click(); (() => { const p = document.getElementById('partner'); p.value = 'classic'; p.dispatchEvent(new Event('change')); return true; })()");
    cl.hud2 = await ready('the game’s own HUD beside HUD 2', (v) => v.ready && v.figs.join() === 'C,B' && v.stampKeys.length === 2);
    cl.hud2Right = await evaluate('BENCH_CLASSIC.rightState()'); // (HUD 2 shown: the right column is HUD 2's again)
    await evaluate("(() => { const p = document.getElementById('partner'); p.value = 'before'; p.dispatchEvent(new Event('change')); return true; })(); BENCH.setMode('one'); (() => { const s = document.getElementById('screen'); s.value = '1280x800'; s.dispatchEvent(new Event('change')); return true; })()");
    m.classic = cl;
    // ---- the states (344_ 2.6)
    const s = {};
    await evaluate("(() => { const i = document.getElementById('libFind'); i.value = 'torpedoe'; i.dispatchEvent(new Event('input')); return true; })()");
    s.nomatch = await until('no match', () => evaluate("(() => { const v = BENCH_MORE.state(); return v.now === 'nomatch' ? v.text : null; })()"), 5000);
    await evaluate("(() => { const i = document.getElementById('libFind'); i.value = ''; i.dispatchEvent(new Event('input')); return true; })()");
    s.stopped = await evaluate("BENCH_MORE.plant('stopped'); BENCH_MORE.state().text"); await evaluate("BENCH_MORE.plant('clear'); true");
    s.first = await evaluate("BENCH_MORE.plant('first'); BENCH_MORE.state().text"); await evaluate("BENCH_MORE.plant('clear'); true");
    s.nogame = await evaluate("BENCH_MORE.plant('nogame'); BENCH_MORE.state().text"); await evaluate("BENCH_MORE.plant('clear'); true");
    const old = OLD_REC;
    if (old) {
        await evaluate(`BENCH.pick(${JSON.stringify(old)})`);
        s.oldrec = await until('an old recording', () => evaluate("(() => { const v = BENCH_MORE.state(); return v.now === 'oldrec' ? v.text : null; })()"), 20000);
    }
    // a save that does not build (a real one: a line no compiler takes, put into a source the core is built from, then the file
    // back byte for byte): the long build's progress, then the failure over the last good picture
    const src = path.join(__dirname, '..', '..', '..', 'modules', 'hud', 'src', 'hud2_cue.cpp');
    const bytes = fs.readFileSync(src);
    PLANTED.push([src, bytes]);
    try {
        fs.writeFileSync(src, Buffer.concat([bytes, Buffer.from('\n#error planted by tests/game/bench_parity.ps1 -Window (put back after)\n')]));
        const seen = new Set();
        const end = Date.now() + 120000;
        let v;
        while (Date.now() < end) { v = await evaluate('BENCH_MORE.state()'); seen.add(v.now); if (v.now === 'building') s.progress = v.text; if (v.now === 'build') break; await sleep(100); }
        s.building = seen.has('building');
        s.build = v && v.now === 'build' ? v.text : 'never: ' + [...seen].join(',');
        s.dim = await evaluate("document.getElementById('pictureArea').classList.contains('dim')");
    } finally { fs.writeFileSync(src, bytes); PLANTED.pop(); }
    // (the file put back builds again: a real build of the core, long enough to show its progress)
    const seen2 = new Set();
    s.cleared = await until('the build again', async () => { const v = await evaluate('BENCH_MORE.state()'); seen2.add(v.now); if (v.now === 'building') s.progress = v.text; return v.now !== 'build' && v.now !== 'building' && seen2.size > 1 ? 'cleared' : null; }, 180000);
    s.building = s.building || seen2.has('building');
    m.states = s;
    // ---- Design (the bench studio's U0, bench_design.js): the arch's picture at the place's first draw, then the pickers and a
    // knob set by lines (the command's body: bench_parity.ps1 draws the same with `flbench do arch` and compares the PNG bytes),
    // then reticle_view.cpp saved with its own bytes (a real save: the watcher builds and reloads it) and the picture drawn again
    const dz = {};
    const ds = () => evaluate('BENCH_DESIGN.state()');
    await evaluate("BENCH.place('design'); true");
    const d0 = await until('the arch drawn', async () => { const v = await ds(); return v.error ? { failed: v.error } : v.gen >= 1 && !v.busy ? v : null; }, 90000);
    dz.first = { w: d0.w, h: d0.h, stamp: d0.stamp, body: d0.body, knobs: d0.knobs, failed: d0.failed, report: (d0.report || '').split('\n')[0] };
    const knob = await evaluate("(async () => { const o = await (await fetch('/api/archopts')).json(); const k = o.knobs.find((x) => /kRimW/.test(x[0])) || o.knobs[0]; return k ? [k[0], String(Math.round(Number(k[2]) * 1.5 * 1000) / 1000)] : null; })()");
    const lines = `situation calm\nsize 1024x768\nbreak 0.15\n${knob ? `tune ${knob[0]}=${knob[1]}\n` : ''}`;
    await evaluate(`BENCH_DESIGN.apply(${JSON.stringify(lines)})`);
    const d1 = await until('the arch drawn again', async () => { const v = await ds(); return v.error ? { failed: v.error } : v.gen > d0.gen && !v.busy ? v : null; }, 90000);
    dz.picked = { w: d1.w, h: d1.h, stamp: d1.stamp, body: d1.body, failed: d1.failed, command: d1.command };
    const keepPng = async (name) => { const b = await evaluate('BENCH_DESIGN.png()'); if (!b) return ''; const f = path.join(path.dirname(prof), path.basename(prof) + name); fs.writeFileSync(f, Buffer.from(b, 'base64')); return f; };
    dz.png = d1.failed ? '' : await keepPng('_design.png');
    const rv = path.join(__dirname, '..', '..', '..', 'modules', 'hud', 'src', 'reticle_view.cpp');
    const rvBytes = fs.readFileSync(rv);
    fs.writeFileSync(rv, rvBytes); // (the same bytes: only its time moves)
    const d2 = await until('the arch drawn after the save', async () => { const v = await ds(); return v.error ? { failed: v.error } : v.gen > d1.gen && !v.busy ? v : null; }, 180000);
    dz.saved = { gen: d2.gen, failed: d2.failed, same: d2.body === d1.body };
    dz.savedPng = d2.failed ? '' : await keepPng('_design_saved.png');
    await evaluate("BENCH.place('work'); true");
    m.design = dz;
    // ---- the contrast of every text, both themes (WCAG 2.2 1.4.3: 4.5:1, large text 3:1; 1.4.11 the focus ring 3:1)
    m.contrast = {};
    for (const theme of ['dark', 'light']) {
        await evaluate(`(() => { const t = document.getElementById('themeSel'); t.value = '${theme}'; t.dispatchEvent(new Event('change')); return true; })()`);
        await sleep(400);
        const views = {};
        const measure = (scope) => evaluate(`(${CONTRAST})(${JSON.stringify(scope)})`);
        await evaluate("BENCH.setMode('sizes'); true"); await sleep(2500); views.allSizes = await measure('body');
        await evaluate("BENCH.setMode('one'); true"); await sleep(500); views.workbench = await measure('body');
        await evaluate("BENCH.setHud('game'); true"); await until('the game’s own HUD', () => evaluate('BENCH_CLASSIC.state().ready'), 60000); views.classic = await measure('#stage');
        // (its right column: Findings, then the State tab by part)
        await until('its State tab', async () => (await evaluate('BENCH_CLASSIC.rightState()')).parts > 0, 30000);
        views.classicFindings = await measure('aside.insp'); await evaluate("BENCH.tab('State'); true"); await sleep(300); views.classicState = await measure('aside.insp');
        await evaluate("BENCH.tab('Findings'); BENCH.setHud('hud2'); true");
        await evaluate("document.getElementById('keysBtn').click(); true"); views.keys = await measure('#keysPop'); await evaluate("document.getElementById('keysBtn').click(); true");
        // (Find or do anything is modal: what stands behind its veil is not read then; its own box is measured)
        await evaluate("(() => { BENCH_MORE.openCmd(); const i = document.getElementById('cmdFind'); i.value = 'fight'; i.dispatchEvent(new Event('input')); return true; })()"); views.find = await measure('#cmdk'); await evaluate("BENCH_MORE.closeCmd(); true");
        await evaluate("BENCH_MORE.plant('first'); true"); views.state = await measure('#stateBox'); await evaluate("BENCH_MORE.plant('clear'); true");
        await evaluate("BENCH.place('review'); true"); await sleep(1500); views.review = await measure('body'); await evaluate("BENCH.place('work'); true");
        await evaluate("BENCH.place('design'); true"); await sleep(500); views.design = await measure('body'); await evaluate("BENCH.place('work'); true");
        m.contrast[theme] = views;
    }
    await evaluate(`(() => { const t = document.getElementById('themeSel'); t.value = 'system'; t.dispatchEvent(new Event('change')); return true; })()`);
    // ---- keyboard reach and order: Tab from the top through the whole window; every visible control reached, areas in order
    // ---- the link of a moment opens it (a new window at that link: a fresh page, not a jump within the open one); then, on that
    // fresh page (no focus yet), the Tab walk
    await send('Page.navigate', { url: 'about:blank' });
    await sleep(300);
    await send('Page.navigate', { url: m.linkRec });
    m.linkOpens = await until('the link', () => evaluate('(() => { const c = window.BENCH && BENCH.S.last && BENCH.current(); return c ? c.rel : null; })()'), 30000);
    await sleep(1500);
    // (the hidden browser's page is told it has the focus, as a window in front has: Tab then walks the page as a person's does)
    await send('Emulation.setFocusEmulationEnabled', { enabled: true });
    const order = [];
    let first = null, nulls = 0;
    for (let i = 0; i < 1200; i++) {
        await press('Tab', 'Tab', 9);
        const a = await evaluate("(() => { const e = document.activeElement; if (!e || e === document.body) return null; const area = e.closest('header') ? 'top' : e.closest('.lib') ? 'library' : e.closest('#stage') ? 'picture' : e.closest('.insp') ? 'right' : e.closest('footer') ? 'bottom' : 'other'; if (!e.dataset.tabn) e.dataset.tabn = String(window.__tabn = (window.__tabn || 0) + 1); else return 'again:' + e.dataset.tabn; e.dataset.tabbed = '1'; return area; })()");
        if (a === null) { if (order.length && ++nulls > 2) break; continue; }
        if (a.startsWith('again:')) break; // (round to the first control again)
        if (!first) first = a;
        if (order[order.length - 1] !== a) order.push(a);
    }
    m.tab = await evaluate(`(() => { const all = [...document.querySelectorAll('main#work button, main#work input, main#work select, header button, header input, header select, main#work [tabindex="0"], footer button')]
        .filter((e) => !e.disabled && e.tabIndex >= 0 && e.offsetParent !== null && getComputedStyle(e).visibility !== 'hidden');
        const missed = all.filter((e) => !e.dataset.tabbed);
        return { controls: all.length, reached: all.length - missed.length, missed: missed.slice(0, 8).map((e) => (e.id || e.className || e.tagName) + ':' + (e.textContent || e.getAttribute('aria-label') || '').trim().slice(0, 30)) }; })()`);
    m.tab.order = order.join(' > ');
    // ---- the first start (346_ "FINISH"): no game chosen yet and no link: the picker opens; Open the workbench remembers the
    // game (/api/usegame writes research\experience\bench\game.txt: the test puts it back after) and the HUD chosen
    const about = await evaluate("(async () => (await (await fetch('/api/about')).json()).chosen)()");
    if (about) m.first = { skipped: 'a game is chosen on this PC already (research\\experience\\bench\\game.txt)' };
    else {
        await send('Page.navigate', { url: 'about:blank' });
        await sleep(300);
        await send('Page.navigate', { url: base + '/' });
        const f = {};
        f.opened = await until('the picker on a first start', () => evaluate("(() => { const g = document.getElementById('games'); return window.BENCH && BENCH.S.about && !g.hidden && document.querySelectorAll('#games tr[data-i]').length ? g.querySelector('p').textContent : null; })()"), 30000);
        await evaluate("(() => { const r = document.querySelector('#games input[name=hud][value=game]'); r.checked = true; r.dispatchEvent(new Event('change', { bubbles: true })); document.getElementById('gameOpen').click(); return true; })()");
        f.work = await until('the workbench', () => evaluate("!document.getElementById('work').hidden && BENCH.S.place === 'work'"), 20000);
        f.chosen = await evaluate("(async () => (await (await fetch('/api/about')).json()).chosen)()");
        f.hud = await evaluate("BENCH.S.hud + '/' + JSON.parse(localStorage.getItem('hudbench.prefs') || '{}').hud");
        await send('Page.navigate', { url: 'about:blank' });
        await sleep(300);
        await send('Page.navigate', { url: base + '/' });
        await until('the window again', () => evaluate('!!(window.BENCH && BENCH.S.last)'), 30000);
        await sleep(1500);
        f.again = await evaluate("(document.getElementById('work').hidden ? 'not the workbench' : 'work') + '/' + BENCH.S.hud + '/' + document.getElementById('hudSel').value");
        m.first = f;
    }
    return m;
}
const PLANTED = [];
process.on('exit', () => { for (const [f, b] of PLANTED) try { fs.writeFileSync(f, b); } catch (e) { /* (said by the test: the file differs) */ } });
const OLD_REC = process.env.BENCH_OLD_REC || '';
const PLANTED_REC = process.env.BENCH_PLANTED_REC || ''; // (the kept look bench_parity.ps1 planted a change into: the only one the run keeps)
// every visible text's contrast against what is behind it (its own background or the first ancestor's that is not clear, with
// translucent layers blended), by the WCAG 2.2 relative luminance; the focus ring's colour against the window's greys
const CONTRAST = `((scope) => {
    const rgb = (s) => { const m = /rgba?\\(([^)]+)\\)/.exec(s); if (!m) return null; const p = m[1].split(/[ ,\\/]+/).filter(Boolean).map(Number); return [p[0], p[1], p[2], p.length > 3 ? p[3] : 1]; };
    const lum = (c) => { const f = (v) => { v /= 255; return v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4); }; return 0.2126 * f(c[0]) + 0.7152 * f(c[1]) + 0.0722 * f(c[2]); };
    const ratio = (a, b) => { const x = lum(a), y = lum(b); return (Math.max(x, y) + 0.05) / (Math.min(x, y) + 0.05); };
    const over = (top, under) => [0, 1, 2].map((i) => top[i] * top[3] + under[i] * (1 - top[3])).concat(1);
    const bgOf = (el) => { const layers = []; for (let e = el; e; e = e.parentElement) { const c = rgb(getComputedStyle(e).backgroundColor); if (c && c[3] > 0) { layers.push(c); if (c[3] >= 1) break; } }
        let b = [255, 255, 255, 1]; for (let i = layers.length - 1; i >= 0; i--) b = over(layers[i], b); return b; };
    const fails = []; let n = 0, min = 99;
    const walker = document.createTreeWalker(document.querySelector(scope), NodeFilter.SHOW_TEXT);
    const done = new Set();
    for (let t = walker.nextNode(); t; t = walker.nextNode()) {
        const el = t.parentElement; if (!el || done.has(el) || !t.textContent.trim()) continue; done.add(el);
        if (el.closest('[hidden], canvas, svg') || !el.getClientRects().length) continue;
        const cs = getComputedStyle(el); if (cs.visibility === 'hidden' || Number(cs.opacity) === 0) continue;
        let op = 1; for (let e = el; e; e = e.parentElement) op *= Number(getComputedStyle(e).opacity);
        const bg = bgOf(el), fg0 = rgb(cs.color); const fg = over([fg0[0], fg0[1], fg0[2], fg0[3] * op], bg);
        const r = ratio(fg, bg), size = parseFloat(cs.fontSize), large = size >= 24 || (size >= 18.66 && Number(cs.fontWeight) >= 700);
        const decided = !!el.closest('.decided'); // (a decided thing is greyed on purpose: WCAG 1.4.3's "inactive" exception)
        n++; if (!decided) min = Math.min(min, r);
        if (!decided && r < (large ? 3 : 4.5)) fails.push(t.textContent.trim().slice(0, 30) + ' ' + r.toFixed(2));
    }
    const root = getComputedStyle(document.documentElement), focus = rgb(root.getPropertyValue('--focus').trim().replace(/^#(..)(..)(..)$/, (_, a, b, c) => 'rgb(' + parseInt(a, 16) + ',' + parseInt(b, 16) + ',' + parseInt(c, 16) + ')'));
    const ring = ['--chrome', '--panel', '--raised', '--field', '--surround', '--selrow'].map((v) => { const h = root.getPropertyValue(v).trim(); const c = [1, 3, 5].map((i) => parseInt(h.slice(i, i + 2), 16)).concat(1); return ratio(focus, c); });
    return { texts: n, min: Number(min.toFixed(2)), fails: fails.slice(0, 10), failCount: fails.length, ring: Number(Math.min(...ring).toFixed(2)) };
})`;

main().then((r) => { console.log(JSON.stringify(r)); }, (e) => { console.log(JSON.stringify({ ok: false, error: String(e.message || e), after: LAST })); }).finally(async () => {
    if (browser) require('child_process').spawnSync('taskkill', ['/T', '/F', '/PID', String(browser.pid)], { stdio: 'ignore' }); // (the browser and its helpers)
    await sleep(800);
    try { fs.rmSync(prof, { recursive: true, force: true }); } catch (e) { /* (a helper still closing: the folder stays in scratch) */ }
    process.exit(0);
});
