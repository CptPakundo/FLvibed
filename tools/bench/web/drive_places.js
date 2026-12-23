// The live HUD editor's window driven in a hidden browser (WP2 step 5's proof): the Design place opened at 1920 x 1080 over the
// fight, a draft started by its button, the D-pad sub-panel picked by a click on the picture and dragged up 30 picture px with
// the browser's own mouse events, undone (Ctrl Z), redone (Ctrl Y), and the window loaded again from the server (the draft's
// file the only truth); then the pad's side (it measures its own width: nothing written, said), the weapons box's left side
// 40 px out (its w by the px the frame says its w gives it: drawn, that px 40 more), the arrow keys (1 px, Shift 10 px), a
// typed width, the keep, the order (the pad one later), Reset, a home that reads not the approved margins (the comm's: its x
// and y `gone`) and its Reset, Discard draft, its undo and Discard again, a snap (the pad dragged to the top right corner:
// named while dragging, written as that home, undone), the corners' one distance (the card dragged away from its corner: all
// four corners move, named while dragging, `set edge_gap` written, drawn there, undone), the other snaps (the top centre, on,
// no left of; Alt: none) and an order the reader refuses (the pad before the weapons box it stands on), and the order as a drag
// list (the nn's grip onto the card's row).
// Writes into <out>:
// the pictures the window got (start.png, drag.png, undo.png, redo.png, reload.png, gap.png, gap_undo.png, side.png with side_body.txt and
// side_draft.tsv: the same by file), the window at each step (win_*.png) and one JSON line on stdout: {"ok", "drag": <the
// draft's text after the drag>, "more": {each step: true}, ...} or {"ok": false, "error", "after"}. The browser: headless, a
// profile of its own (deleted after), muted.
//   node drive_places.js <browser exe> <bench url> <profile folder> <draft name> <out folder>
'use strict';
const { spawn } = require('child_process');
const fs = require('fs');
const path = require('path');

const [, , exe, base, prof, name, out] = process.argv;
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
let browser = null;
let LAST = 'the start';
async function until(what, f, ms) {
    LAST = what;
    const end = Date.now() + ms;
    for (;;) {
        const v = await f();
        if (v) return v;
        if (Date.now() > end) throw new Error('timed out waiting for ' + what);
        await sleep(150);
    }
}

async function main() {
    fs.mkdirSync(prof, { recursive: true });
    fs.mkdirSync(out, { recursive: true });
    browser = spawn(exe, ['--headless=new', '--remote-debugging-port=0', `--user-data-dir=${prof}`, '--no-first-run', '--no-default-browser-check',
        '--mute-audio', '--window-size=1920,1080', '--use-angle=swiftshader', '--enable-unsafe-swiftshader', 'about:blank'], { stdio: 'ignore' });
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
    const shot = async (n) => { const s = await send('Page.captureScreenshot', { format: 'png' }); fs.writeFileSync(path.join(out, `win_${n}.png`), Buffer.from(s.result.data, 'base64')); };
    const picture = async (n) => { const b = await evaluate('BENCH_DESIGN.png()'); fs.writeFileSync(path.join(out, `${n}.png`), Buffer.from(b, 'base64')); return b; };
    const drawn = async (gen, what) => until(what, async () => { const s = await evaluate('BENCH_DESIGN.state()'); return !s.busy && s.gen > gen && !s.error ? s : null; }, 60000);
    const placesQuiet = async (what) => until(what, async () => { const s = await evaluate('BENCH_PLACES.state()'); return !s.busy && s.boxes > 0 ? s : null; }, 60000);
    const key = async (k, code, vk, mods) => { for (const type of ['rawKeyDown', 'keyUp']) await send('Input.dispatchKeyEvent', { type, key: k, code, modifiers: mods, windowsVirtualKeyCode: vk }); };
    await send('Page.enable');
    await send('Emulation.setDeviceMetricsOverride', { width: 1920, height: 1080, deviceScaleFactor: 1, mobile: false });
    const open = async () => {
        await send('Page.navigate', { url: base + '/#place=design' });
        await until('the Design place', () => evaluate('!!(window.BENCH_DESIGN && BENCH_DESIGN.state().open && BENCH_DESIGN.state().gen > 0 && window.BENCH_PLACES)'), 90000);
        const g = (await evaluate('BENCH_DESIGN.state()')).gen;
        await evaluate(`(() => { BENCH_DESIGN.apply('situation fight\\nsize 1920x1080\\ndraft ${name}'); document.getElementById('dDraft').dispatchEvent(new Event('change')); return true; })()`);
        await drawn(g, 'the picture at 1920 x 1080 in the draft');
        return placesQuiet('the places read');
    };
    // a draft started by its button (Start a draft), then the place at 1080 in it
    await send('Page.navigate', { url: base + '/#place=design' });
    await until('the Design place', () => evaluate('!!(window.BENCH_DESIGN && BENCH_DESIGN.state().open && BENCH_DESIGN.state().gen > 0 && window.BENCH_PLACES)'), 90000);
    await evaluate(`(() => { document.getElementById('pName').value = '${name}'; document.getElementById('pNew').click(); return true; })()`);
    await until('the draft started', async () => (await evaluate('BENCH_PLACES.state()')).draft === name, 30000);
    await open();
    const start = await picture('start');
    // the pad picked by a click on the picture
    const box = await until('the pad outlined', () => evaluate("BENCH_PLACES.box('pad')"), 20000);
    const cx = box.l + box.w / 2, cy = box.t + box.h / 2;
    const mouse = (type, x, y, buttons, modifiers = 0) => send('Input.dispatchMouseEvent', { type, x, y, button: 'left', buttons, clickCount: 1, modifiers });
    await mouse('mouseMoved', cx, cy, 0); await mouse('mousePressed', cx, cy, 1); await mouse('mouseReleased', cx, cy, 0);
    await until('the pad picked', async () => (await evaluate('BENCH_PLACES.state()')).sel === 'pad', 10000);
    await sleep(300);
    await shot('1_picked');
    // dragged up 30 picture px (the page shows the picture at its own scale: the outline's px per picture px)
    const k = (await evaluate("(() => { const i = document.getElementById('dImg'); return i.getBoundingClientRect().width / i.naturalWidth; })()"));
    const g0 = (await evaluate('BENCH_DESIGN.state()')).gen;
    await mouse('mousePressed', cx, cy, 1);
    for (let s = 1; s <= 6; s++) { await mouse('mouseMoved', cx, cy - 30 * k * s / 6, 1); await sleep(80); }
    await sleep(200);
    await shot('2_dragging');
    await mouse('mouseReleased', cx, cy - 30 * k, 0);
    const afterDrag = await until('the drag written', async () => { const s = await evaluate('BENCH_PLACES.state()'); return !s.busy && /\tpad\ty\t/.test(s.text) ? s : null; }, 30000);
    await drawn(g0, 'the dragged picture');
    await placesQuiet('the places after the drag');
    const drag = await picture('drag');
    await until('the other sizes', async () => (await evaluate('BENCH_PLACES.state()')).thumbs === 4, 120000);
    await sleep(400);
    await shot('3_dragged');
    // undo, redo (the keys where the drag left the focus: the picture's)
    const focus = await evaluate('document.activeElement && document.activeElement.id');
    let g = (await evaluate('BENCH_DESIGN.state()')).gen;
    await key('z', 'KeyZ', 90, 2);
    const afterUndo = await until('the undo written', async () => { const s = await evaluate('BENCH_PLACES.state()'); return !s.busy && s.text === '' ? s : null; }, 30000);
    await drawn(g, 'the undone picture');
    const undone = await picture('undo');
    await shot('4_undone');
    g = (await evaluate('BENCH_DESIGN.state()')).gen;
    await key('y', 'KeyY', 89, 2);
    const afterRedo = await until('the redo written', async () => { const s = await evaluate('BENCH_PLACES.state()'); return !s.busy && s.text === afterDrag.text ? s : null; }, 30000);
    await drawn(g, 'the redone picture');
    const redone = await picture('redo');
    // the window loaded again: the draft's file is all it knows
    const again = await open();
    await evaluate("BENCH_PLACES.pick('pad'), true");
    await sleep(300);
    const reloaded = await picture('reload');
    await shot('5_reloaded');
    const first = focus === 'dArea' && afterUndo.text === '' && afterRedo.text === afterDrag.text && again.text === afterDrag.text && drag !== start && undone === start && redone === drag && reloaded === drag;

    // ---- the sides, the keys, the numbers, the keep, the order, Reset, Discard (each written, read back from the draft)
    const state = () => evaluate('BENCH_PLACES.state()');
    const written = async (what, f) => {
        try { return await until(what, async () => { const s = await state(); return !s.busy && f(s) ? s : null; }, 30000); }
        catch (e) { const s = await state(); throw new Error(`${e.message} (the window said: ${s.said}; the draft: ${JSON.stringify(s.text)})`); }
    };
    const pickNow = async (id) => { await evaluate(`BENCH_PLACES.pick('${id}'), true`); await sleep(250); };
    const sideDrag = async (id, side, dpx) => { // (the picked element's side handle, dpx picture px)
        const b = await until(id + ' outlined', () => evaluate(`BENCH_PLACES.box('${id}')`), 20000);
        const x = side === 'r' ? b.l + b.w + 1 : b.l - 1, y = b.t + b.h / 2;
        await mouse('mouseMoved', x, y, 0); await mouse('mousePressed', x, y, 1);
        for (let s = 1; s <= 5; s++) { await mouse('mouseMoved', x + dpx * k * s / 5, y, 1); await sleep(60); }
        await mouse('mouseReleased', x + dpx * k, y, 0);
    };
    // the pad measures its own width: its right side dragged 40 px writes nothing and says so
    await pickNow('pad');
    await sideDrag('pad', 'r', 40);
    await sleep(800);
    const padSide = await state();
    const padSideOk = padSide.text === again.text && /measures its own width/.test(padSide.said);
    // the weapons box reads its w: its left side 40 px out -> w by 40 px over the px its w gives it; drawn, that px 40 more
    await pickNow('weapons');
    const rep0 = await evaluate("BENCH_PLACES.report('weapons')"), w0 = (await state()).el.w;
    g = (await evaluate('BENCH_DESIGN.state()')).gen;
    await sideDrag('weapons', 'l', -40);
    const afterSide = await written('the side written', (s) => /\tweapons\tw\t/.test(s.text));
    await drawn(g, 'the side picture');
    await placesQuiet('the places after the side');
    const rep1 = await evaluate("BENCH_PLACES.report('weapons')");
    const side = { w0, w1: afterSide.el.w, wpx0: rep0.wpx, wpx1: rep1.wpx, box0: rep0.x1 - rep0.x0, box1: rep1.x1 - rep1.x0, x0: [rep0.x0, rep1.x0] };
    const sideOk = Math.abs(rep1.wpx - rep0.wpx - 40) < 0.6;
    await picture('side');
    fs.writeFileSync(path.join(out, 'side_body.txt'), (await evaluate('BENCH_DESIGN.state()')).body);
    fs.writeFileSync(path.join(out, 'side_draft.tsv'), afterSide.text);
    await shot('6_side');
    // the arrow keys on the pad (its home `on` reads y): up 1 px, Shift up 10 px
    await pickNow('pad');
    await evaluate("document.getElementById('dArea').focus(), true");
    const y0 = (await state()).el.y;
    await key('ArrowUp', 'ArrowUp', 38, 0);
    const k1 = await written('the arrow written', (s) => s.el && Math.abs(s.el.y - y0 - 1) < 1e-3);
    await key('ArrowUp', 'ArrowUp', 38, 8);
    const k2 = await written('the shift arrow written', (s) => s.el && Math.abs(s.el.y - y0 - 11) < 1e-3);
    // a number typed: the card's width 470; the keep 14
    await pickNow('card');
    await evaluate("(() => { const c = document.querySelector('#pPanel [data-f=w]'); c.value = '470'; c.dispatchEvent(new Event('change')); return true; })()");
    const num = await written('the number written', (s) => /\tcard\tw\t470\n/.test(s.text));
    await evaluate("(() => { const c = document.querySelector('#pPanel [data-set=keep]'); c.value = '14'; c.dispatchEvent(new Event('change')); return true; })()");
    const keep = await written('the keep written', (s) => /^set\tstandard\tkeep\t14$/m.test(s.text));
    await sleep(300);
    await shot('7_numbers');
    // the order: the pad one later
    await evaluate("(() => { document.querySelector('#pPanel [data-pick=\"pad\"]').parentElement.querySelector('[data-down]').click(); return true; })()");
    const order = await written('the order written', (s) => /^order\tstandard\t.*\tweapons\tnn\tpad\t/m.test(s.text));
    // Reset: the card's width back to the approved one (its line leaves the draft)
    await pickNow('card');
    await evaluate("(() => { document.querySelector('#pPanel [data-back=\"w\"]').click(); return true; })()");
    const reset = await written('the reset written', (s) => !/\tcard\tw\t/.test(s.text) && /\tkeep\t14/.test(s.text));
    // a home that reads not the approved margins: the comm's top centre to the top left - its y line out of the approved file
    // by the draft (`gone`); Reset brings the home back with it
    await pickNow('comm');
    await evaluate("(() => { const c = document.querySelector('#pPanel [data-f=home]'); c.value = 'top_left'; c.dispatchEvent(new Event('change')); return true; })()");
    const goneHome = await written('the home change written', (s) => /^gone\tel\tstandard\tcomm\ty$/m.test(s.text) && /\tcomm\thome\ttop_left/.test(s.text));
    await sleep(300);
    await shot('8_home_gone');
    await evaluate("(() => { document.querySelector('#pPanel [data-back=\"home\"]').click(); return true; })()");
    const homeBack = await written('the home reset written', (s) => !/^(el|gone\tel)\tstandard\tcomm\t/m.test(s.text));
    // Discard draft: empty; Ctrl Z brings it back; Discard again
    const before = homeBack.text;
    await evaluate("document.getElementById('pDiscard').click(), true");
    const discarded = await written('the discard written', (s) => s.text === '');
    await evaluate("document.getElementById('dArea').focus(), true");
    await key('z', 'KeyZ', 90, 2);
    const back = await written('the discard undone', (s) => s.text === before);
    g = (await evaluate('BENCH_DESIGN.state()')).gen;
    await evaluate("document.getElementById('pDiscard').click(), true");
    const last = await written('the draft discarded', (s) => s.text === '');
    await drawn(g, 'the picture after the discard'); // (the drag below starts from the pad's place in it)
    // a snap: the pad dragged until its top right corner is at the screen's (the edges' gap) - named while dragging, written
    // as the home top_right on release; Ctrl Z
    await pickNow('pad');
    const pr = await evaluate("BENCH_PLACES.report('pad')"), pb = await evaluate("BENCH_PLACES.box('pad')"), gap = (await state()).edgeGap;
    const sx = pb.l + pb.w / 2, sy = pb.t + pb.h / 2, mx = (1920 - gap - pr.x1) * k, my = (gap - pr.y0) * k;
    g = (await evaluate('BENCH_DESIGN.state()')).gen;
    await mouse('mouseMoved', sx, sy, 0); await mouse('mousePressed', sx, sy, 1);
    for (let s = 1; s <= 8; s++) { await mouse('mouseMoved', sx + mx * s / 8, sy + my * s / 8, 1); await sleep(60); }
    await sleep(200);
    const snapSaid = await evaluate("(document.querySelector('#pOver .pbox.sel .ptag') || {}).textContent || ''");
    await shot('9_snapping');
    await mouse('mouseReleased', sx + mx, sy + my, 0);
    const snapped = await written('the snap written', (s) => /^el\tstandard\tpad\thome\ttop_right$/m.test(s.text));
    await drawn(g, 'the snapped picture');
    await placesQuiet('the places after the snap');
    await sleep(300);
    await shot('10_snapped');
    await evaluate("document.getElementById('dArea').focus(), true");
    g = (await evaluate('BENCH_DESIGN.state()')).gen;
    await key('z', 'KeyZ', 90, 2);
    const unsnapped = await written('the snap undone', (s) => s.text === '');
    await drawn(g, 'the picture with the snap undone'); // (the next drag measures the boxes of this picture, not the snapped one)
    // the corners' one distance (the layout's `set edge_gap`): the target card (top right) dragged 20 picture px away from its
    // corner, down and to the left - the distance named while dragging and every corner's outline moved with it (the contact
    // list's, bottom left, 20 px right and up; the fight shows no top left panel); on release `set edge_gap` 20 px at 1080
    // more, drawn: each corner panel that far from its side (the card's and the weapons box's right, the list's left); Ctrl Z
    const corners = async () => {
        const r = {};
        for (const id of ['card', 'list', 'weapons']) r[id] = await evaluate(`BENCH_PLACES.report('${id}')`);
        return r;
    };
    await placesQuiet('the places before the corner drag');
    const gap0 = (await state()).edgeGap, c0 = await corners(), q = 1080 / 1080; // (the picture is 1080 high: px at 1080)
    await pickNow('card');
    const cb = await evaluate("BENCH_PLACES.box('card')"), nb0 = await evaluate("BENCH_PLACES.box('list')");
    const gx = cb.l + cb.w / 2, gy = cb.t + cb.h / 2;
    g = (await evaluate('BENCH_DESIGN.state()')).gen;
    await mouse('mouseMoved', gx, gy, 0); await mouse('mousePressed', gx, gy, 1);
    for (let s = 1; s <= 8; s++) { await mouse('mouseMoved', gx - 20 * k * s / 8, gy + 20 * k * s / 8, 1); await sleep(60); }
    await sleep(200);
    const gapSaid = await evaluate("(document.querySelector('#pOver .pbox.sel .ptag') || {}).textContent || ''");
    const nb1 = await evaluate("BENCH_PLACES.box('list')");
    await shot('13_gap_dragging');
    await mouse('mouseReleased', gx - 20 * k, gy + 20 * k, 0);
    // (as the hand gave it: whole page pixels at both ends of the drag, so up to two of them from the 20 asked)
    const gapOf = (s) => +(/^set\tstandard\tedge_gap\t([\d.]+)$/m.exec(s.text) || [])[1];
    const gapWritten = await written('the edges\' gap written', (s) => Math.abs(gapOf(s) - gap0 - 20 * q) <= 2.01 / k), gapTo = gapOf(gapWritten);
    await drawn(g, 'the picture at the new edges\' gap');
    await placesQuiet('the places at the new edges\' gap');
    const c1 = await corners();
    await sleep(300);
    await shot('14_gap_dragged');
    const gapPicture = await picture('gap');
    g = (await evaluate('BENCH_DESIGN.state()')).gen;
    await evaluate("document.getElementById('dArea').focus(), true");
    await key('z', 'KeyZ', 90, 2);
    const gapUndone = await written('the edges\' gap undone', (s) => s.text === '' && s.edgeGap === gap0);
    await drawn(g, 'the picture at the edges\' gap undone');
    await placesQuiet('the places at the edges\' gap undone');
    const gapBack = await picture('gap_undo');
    const at = (c, gp) => !!(c.card && c.weapons && c.list) && c.card.x1 === 1920 - gp && c.weapons.x1 === 1920 - gp && c.list.x0 === gp;
    const gapOk = {
        named: /the corners' one distance/.test(gapSaid) && gapSaid.includes(`${gap0} → ${gapTo}`),
        allMoveWhileDragging: !!(nb0 && nb1) && Math.abs(nb1.l - nb0.l - (gapTo - gap0) * k) < 1 && Math.abs(nb1.t - nb0.t + (gapTo - gap0) * k) < 1,
        written: !!gapWritten, drawnBefore: at(c0, gap0), drawnAfter: at(c1, gapTo), undo: !!gapUndone && gapBack === start && gapPicture !== start,
    };
    // the other snaps, each from the empty draft, named while dragging, written on release, undone: the card to the top centre
    // (its middle on the screen's, its top where it was), the pad on the contact list (its foot 12 px over the list's top),
    // the card left of the arch (its right edge 20 px left of the arch's box, their feet on one line); the pad dragged to the
    // top right corner with Alt held: no snap, its own home's y alone; then an order the reader refuses
    const boxDrag = async (id, to, mods = 0) => { // (to(report): where its box's top left goes, in picture px)
        await pickNow(id);
        const r = await evaluate(`BENCH_PLACES.report('${id}')`), b = await evaluate(`BENCH_PLACES.box('${id}')`), [tx, ty] = await to(r);
        const x = b.l + b.w / 2, y = b.t + b.h / 2, mx = (tx - r.x0) * k, my = (ty - r.y0) * k;
        await mouse('mouseMoved', x, y, 0, mods); await mouse('mousePressed', x, y, 1, mods);
        for (let s = 1; s <= 8; s++) { await mouse('mouseMoved', x + mx * s / 8, y + my * s / 8, 1, mods); await sleep(60); }
        await sleep(200);
        const said = await evaluate("(document.querySelector('#pOver .pbox.sel .ptag') || {}).textContent || ''");
        return { said, release: () => mouse('mouseReleased', x + mx, y + my, 0, mods) };
    };
    const snapCase = async (name, id, to, want, mods = 0) => {
        await placesQuiet(`the places before ${name}`);
        const d = await boxDrag(id, to, mods);
        if (name === 'on') await shot('15_snapping_on');
        const g0 = (await evaluate('BENCH_DESIGN.state()')).gen;
        await d.release();
        const w = await written(`${name} written`, (s) => want.every((re) => (typeof re === 'function' ? re(s.text) : re.test(s.text))));
        await drawn(g0, `the picture with ${name}`);
        await evaluate("document.getElementById('dArea').focus(), true");
        const g1 = (await evaluate('BENCH_DESIGN.state()')).gen;
        await key('z', 'KeyZ', 90, 2);
        const u = await written(`${name} undone`, (s) => s.text === '');
        await drawn(g1, `the picture with ${name} undone`);
        await placesQuiet(`the places with ${name} undone`);
        return { said: d.said, text: w.text, undone: !!u };
    };
    const rep = (id) => evaluate(`BENCH_PLACES.report('${id}')`);
    // (a margin as the hand gave it: the page's whole pixels, a page px of the picture's either way)
    const tol = 1.01 / k, near = (text, re, v) => { const m = re.exec(text); return !!m && Math.abs(+m[1] - v) <= tol; };
    const top = await snapCase('the top centre', 'card', async (r) => [960 - (r.x1 - r.x0) / 2, r.y0],
        [/^el\tstandard\tcard\thome\ttop_centre$/m, /^el\tstandard\tcard\tx\t0$/m, /^el\tstandard\tcard\ty\t/m]);
    const on = await snapCase('on', 'pad', async (r) => { const l = await rep('list'); return [l.x0, l.y0 - 12 - (r.y1 - r.y0)]; },
        [/^el\tstandard\tpad\thome\ton\tlist$/m, (t) => near(t, /^el\tstandard\tpad\ty\t(-?[\d.]+)$/m, 12)]);
    // (left of: the card beside the arch - the lost buttons' drawer stands under the card, as the warnings on the pad, so the
    // reader refuses it beside a third and the window offers no such snap: the corners' one distance is what the drag writes)
    const beside = await snapCase('left of', 'card', async (r) => { const ab = await rep('arch'); return [ab.x0 - 20 - (r.x1 - r.x0), ab.y1 - (r.y1 - r.y0)]; },
        [/^set\tstandard\tedge_gap\t/m, (t) => !/\thome\t/.test(t)]);
    const alt = await snapCase('the Alt drag', 'pad', async (r) => [1920 - gap0 - (r.x1 - r.x0), gap0], [/^el\tstandard\tpad\ty\t/m], 1);
    const snaps = {
        topCentre: /snaps to the top centre/.test(top.said) && top.undone,
        on: near(on.said, /snaps to on list, y (-?[\d.]+)/, 12) && on.undone,
        noLeftOf: !/snaps to left of/.test(beside.said) && beside.undone,
        altNone: !/snaps/.test(alt.said) && !/\thome\t/.test(alt.text) && alt.undone,
    };
    // an order refused: the pad (on the weapons box) one earlier, before the box - the reader's parent rule, nothing written
    await pickNow('pad');
    await evaluate("(() => { document.querySelector('#pPanel [data-pick=\"pad\"]').parentElement.querySelector('[data-up]').click(); return true; })()");
    const refusedOrder = await until('the order refused', async () => { const s = await state(); return !s.busy && /^Not written/.test(s.said) ? s : null; }, 30000);
    snaps.orderRefused = refusedOrder.text === '' && /pad stands on weapons, which the order places after it/.test(refusedOrder.said);
    await sleep(300);
    await shot('16_order_refused');
    // the order as a drag list: the Neural Net panel's grip dragged onto the card's row (nn third, before the card); nothing
    // picked (the list higher in the panel) and its rows scrolled into the window first
    await evaluate("BENCH_PLACES.pick(''), true");
    await sleep(250);
    await evaluate("document.querySelector('#pPanel [data-pick=\"nn\"]').scrollIntoView({ block: 'center' }), true");
    await sleep(250);
    const rows = await evaluate("(() => { const mid = (e) => { const b = e.getBoundingClientRect(); return { x: b.left + b.width / 2, y: b.top + b.height / 2 }; }; " +
        "const row = (id) => document.querySelector(`#pPanel [data-pick=\"${id}\"]`).parentElement; return { grip: mid(row('nn').querySelector('[data-grip]')), card: mid(row('card')) }; })()");
    await mouse('mouseMoved', rows.grip.x, rows.grip.y, 0); await mouse('mousePressed', rows.grip.x, rows.grip.y, 1);
    for (let s = 1; s <= 6; s++) { await mouse('mouseMoved', rows.grip.x, rows.grip.y + (rows.card.y - rows.grip.y) * s / 6, 1); await sleep(60); }
    await shot('11_ordering');
    await mouse('mouseReleased', rows.grip.x, rows.card.y, 0);
    const orderDrag = await written('the order drag written', (s) => /^order\tstandard\tnavline\tarch\tnn\tcard\tlist\t/m.test(s.text));
    await sleep(300);
    await shot('12_ordered');
    await evaluate("document.getElementById('pDiscard').click(), true");
    const end = await written('the draft discarded at the end', (s) => s.text === '');
    const more = { snapNamed: /snaps to the top right corner/.test(snapSaid), snap: !!snapped, snapUndo: !!unsnapped, ...Object.fromEntries(Object.entries(gapOk).map(([n, v]) => ['gap_' + n, v])), ...Object.fromEntries(Object.entries(snaps).map(([n, v]) => ['snap_' + n, v])), orderDrag: !!orderDrag, end: !!end, padSide: padSideOk, side: sideOk, arrow: !!k1, shiftArrow: !!k2, number: !!num, keep: !!keep, order: !!order, reset: !!reset, homeGone: !!goneHome, homeBack: !!homeBack, discard: !!discarded, undoDiscard: !!back, discardAgain: !!last };
    return {
        focus, ok: first && Object.values(more).every((v) => v),
        drag: afterDrag.text, said: afterDrag.said, y: afterDrag.el && afterDrag.el.y, undoStamp: afterUndo.stamp, reloadText: again.text,
        pictures: { dragDiffers: drag !== start, undoIsStart: undone === start, redoIsDrag: redone === drag, reloadIsDrag: reloaded === drag },
        more, padSaid: padSide.said, snapSaid, gapSaid, corners: { before: c0, after: c1 }, snapsSaid: { top: top.said, on: on.said, beside: beside.said, alt: alt.said, order: refusedOrder.said }, side, sideDraft: afterSide.text, order: order.text.split('\n').find((l) => l.startsWith('order')),
    };
}

main().then((r) => { console.log(JSON.stringify(r)); }, (e) => { console.log(JSON.stringify({ ok: false, error: String(e.message || e), after: LAST })); }).finally(async () => {
    if (browser) require('child_process').spawnSync('taskkill', ['/T', '/F', '/PID', String(browser.pid)], { stdio: 'ignore' });
    await sleep(800);
    try { fs.rmSync(prof, { recursive: true, force: true }); } catch (e) { /* (a helper still closing) */ }
    process.exit(0);
});
