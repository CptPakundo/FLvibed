// The bench's window photographed in a hidden browser, for design checks against the mock-ups (audit 344_, 346_): the
// browser started headless with a profile of its own (deleted after), never a visible window and never the foreground.
// Each shot: the window at a size and scale (1920 x 1080 at 2 = a 3840 x 2160 picture), dark or light, opened at a link
// (bench.js's #seq / #view / #f ... state), an optional expression run in the window, then waited for and photographed.
//   node shoot_window.js <browser exe> <bench url> <out folder> <shots.json>
//   shots.json: [{"name": "x", "w": 1920, "h": 1080, "scale": 2, "theme": "dark", "hash": "seq=...", "do": "<js>", "wait": "<js, true when ready>",
//                 "click": "<js giving [x, y]>", "then": "<js>", "wait2": "<js>", "settle": <ms>}]
// One JSON line out: {"ok", "shots": [<png paths>]} or {"ok": false, "error"}.
'use strict';
const { spawn } = require('child_process');
const fs = require('fs');
const path = require('path');

const [, , exe, base, out, list] = process.argv;
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
let browser = null;
const prof = path.join(out, `.profile_${process.pid}`);

async function until(what, f, ms) {
    const end = Date.now() + ms;
    for (;;) {
        const v = await f();
        if (v) return v;
        if (Date.now() > end) throw new Error('timed out waiting for ' + what);
        await sleep(150);
    }
}

async function main() {
    const shots = JSON.parse(fs.readFileSync(list, 'utf8'));
    fs.mkdirSync(prof, { recursive: true });
    browser = spawn(exe, ['--headless=new', '--remote-debugging-port=0', `--user-data-dir=${prof}`, '--no-first-run', '--no-default-browser-check',
        '--mute-audio', '--hide-scrollbars', '--window-size=1920,1080', '--use-angle=swiftshader', '--enable-unsafe-swiftshader', 'about:blank'], { stdio: 'ignore' });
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
    const made = [];
    for (const s of shots) {
        await send('Emulation.setDeviceMetricsOverride', { width: s.w, height: s.h, deviceScaleFactor: s.scale || 1, mobile: false });
        await send('Emulation.setEmulatedMedia', { features: [{ name: 'prefers-color-scheme', value: s.theme || 'dark' }] });
        await send('Page.navigate', { url: 'about:blank' });
        await sleep(200);
        await send('Page.navigate', { url: `${base}/#${s.hash || ''}` });
        await until('the window', () => evaluate('!!(window.BENCH && BENCH.S.last)'), 60000);
        if (s.do) await evaluate(`(async () => { ${s.do} })()`);
        if (s.wait) await until(s.name + ': ' + s.wait, () => evaluate(s.wait), 60000);
        // a click with the browser's own mouse at the place an expression gives ([x, y] in CSS px), then what follows it
        if (s.click) {
            const [x, y] = await until(s.name + ': where to click', () => evaluate(s.click), 30000);
            for (const type of ['mouseMoved', 'mousePressed', 'mouseReleased']) await send('Input.dispatchMouseEvent', { type, x, y, button: 'left', buttons: type === 'mousePressed' ? 1 : 0, clickCount: 1 });
            await sleep(300);
            if (s.then) await evaluate(`(async () => { ${s.then} })()`);
            if (s.wait2) await until(s.name + ': ' + s.wait2, () => evaluate(s.wait2), 60000);
        }
        await sleep(s.settle || 1500);
        const shot = await send('Page.captureScreenshot', { format: 'png' });
        const file = path.join(out, s.name + '.png');
        fs.writeFileSync(file, Buffer.from(shot.result.data, 'base64'));
        made.push(file);
    }
    return { ok: true, shots: made };
}

main().then((r) => { console.log(JSON.stringify(r)); }, (e) => { console.log(JSON.stringify({ ok: false, error: String(e.message || e) })); }).finally(async () => {
    if (browser) require('child_process').spawnSync('taskkill', ['/T', '/F', '/PID', String(browser.pid)], { stdio: 'ignore' });
    await sleep(800);
    try { fs.rmSync(prof, { recursive: true, force: true }); } catch (e) { /* (a helper still closing) */ }
    process.exit(0);
});
