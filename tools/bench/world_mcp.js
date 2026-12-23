// The world face as an MCP tool (plan 3 R1-4; installed for the helpers on the maintainer's word, 9 Dec 2026): route 1's held
// worlds (the install's own game, hidden, held, stepped) as one tool, `world`, that runs verb lines through `flbench world --call`
// (tools\bench\worldface.cpp). The worlds live in a host, `flbench world --host`, on the tool's own instance (45 by default:
// tools\test\gatepool.ps1 $FLToolInstances, which lane.ps1 never reserves): this server starts the host when none answers
// (detached, so it outlives one session; it ends by itself after --idle minutes with no call, its worlds stopped) and never
// hangs: a host that does not come up in 60 s, a call past its time limit, a missing program: each a clear error.
// The program and the worlds' build are this checkout's: build\bench\flbench.exe, build\release\FLvibed.dll (deployed into the
// instance by the first `open`, or `stop all` + `make <N>` later). Worlds are shared by every session on the instance: take
// world numbers nobody holds (`status`).
// And the live HUD editor for an agent: bench_picture, look_get, look_set, look_try, each one action of the bench window's
// (`flbench do arch | places | placeset | looktry`: tools\bench\actions.tsv). A draft is made live with the maintainer's word only,
// by command (`flbench do looksave`), so there is no tool for it here.
//   entry (tools\ai\mcp.env.json): "flworld": { "command": "node", "args": ["<checkout>/tools/bench/world_mcp.js"] }
//   options: --instance <n> (default 45), --idle <minutes> (default 20), --limit <seconds a call may take> (default 900)
// Node only, no packages: MCP over stdio is one JSON-RPC 2.0 message a line.
'use strict';
const { execFile, spawn } = require('child_process');
const fs = require('fs');
const os = require('os');
const path = require('path');
const readline = require('readline');

const argv = process.argv.slice(2);
const opt = (name, dflt) => {
  const i = argv.indexOf(name);
  return i >= 0 && i + 1 < argv.length ? argv[i + 1] : dflt;
};
const instance = String(opt('--instance', process.env.FLBENCH_WORLD_INSTANCE || '45'));
const idleMin = Math.max(1, parseInt(opt('--idle', '20'), 10) || 20);
const limitSec = Math.max(30, parseInt(opt('--limit', '900'), 10) || 900);
const flbench = path.join(__dirname, '..', '..', 'build', 'bench', 'flbench.exe');

const tools = [
  {
    name: 'world',
    description:
      "Route 1's worlds: the installed game's own logic, hidden and held, stepped far faster than 1x. Runs verb lines in order " +
      '(tools\\bench\\worldface.cpp and world.cpp list them) on the instance ' + instance + "'s host (started when needed). " +
      "Examples: 'open 0 SaveC701' (start world 0, load the save: about 10-15 s the first time, 1 s from then on), " +
      "'park 0 SaveC702', 'step 0 600', 'press 0 Start 4', 'read 0 tap USER_CRUISE', " +
      "'get 0 credits ship cargo base position target' ('names' lists the state by name; hud2.<field> in a `live` world), 'buycheck 0', " +
      "'status', 'stop 0'. Each line ends with its wall time and its speed against 1x. Worlds are shared by every session: " +
      "use world numbers 'status' does not show; stop yours when done.",
    inputSchema: {
      type: 'object',
      properties: { lines: { type: 'array', items: { type: 'string' }, description: 'verb lines, run in order' } },
      required: ['lines'],
    },
  },
  // the live HUD editor: the bench window's own actions (`flbench do arch | places | placeset | looktry`), so what they take and
  // refuse is the bench's, never listed here
  {
    name: 'bench_picture',
    description:
      "The new flight HUD drawn by the bench over a made-up situation, with a draft of its look files or without: the picture, and a report of what is drawn. " +
      'Change the draft with look_set; see it in the game with look_try.',
    inputSchema: {
      type: 'object',
      properties: {
        draft: { type: 'string', description: "a draft's name (none: the approved looks)" },
        situation: { type: 'string', description: 'fight (none given), or another of `flbench do archopts`' },
        size: { type: 'string', description: '<W>x<H>, 1920x1080 when none is given' },
        more: { type: 'array', items: { type: 'string' }, description: "more lines of `flbench do arch` (house <id>, underfire <s>, backdrop <picture>, ...)" },
      },
    },
  },
  {
    name: 'look_get',
    description:
      "Every number, colour, switch and word of one look file of the new HUD as its own reader lists them: the line it stands in, its kind, unit, least, most, " +
      "words, the draft's value, the approved one when it differs; the draft's stamp. Narrow it with find or only_changed.",
    inputSchema: {
      type: 'object',
      properties: {
        part: { type: 'string', description: "the look file's name, as in modules/hud/data/looks (a wrong one is refused with the names)" },
        draft: { type: 'string', description: "a draft's name (none: the approved looks)" },
        find: { type: 'string', description: 'only the lines that hold these words' },
        only_changed: { type: 'boolean', description: 'only what the draft changes' },
      },
      required: ['part'],
    },
  },
  {
    name: 'look_set',
    description:
      "Writes a draft of one look file: lines as the file holds them without the look's name ('set rim_px 9', 'state normal word DRIVE'; cells by TAB when one holds " +
      "a space), 'back <row> <name>' for the approved value again. The whole draft is read first; refused, nothing is written. The approved files are never touched.",
    inputSchema: {
      type: 'object',
      properties: {
        draft: { type: 'string', description: "the draft's name, made when there is none" },
        part: { type: 'string', description: "the look file's name" },
        lines: { type: 'array', items: { type: 'string' } },
        expect: { type: 'string', description: "the draft's stamp as look_get gave it: refused when it changed since" },
      },
      required: ['draft', 'part', 'lines'],
    },
  },
  {
    name: 'look_try',
    description:
      "A draft tried in the game: a held, hidden world (instance " + instance + "; its host and game started when needed, about a minute the first time; needs a dev build), " +
      "the game's own frame with the draft's looks in it. back: the approved looks there again.",
    inputSchema: {
      type: 'object',
      properties: {
        draft: { type: 'string' },
        save: { type: 'string', description: 'SaveG004 (a fight) when none is given; SaveC702 in free flight, SaveC701 docked (with press: the HUD draws its windows alone there)' },
        press: { type: 'string', description: 'a key of the game that opens a window there: USER_INVENTORY' },
        size: { type: 'string', description: '<W>x<H>, 1920x1080 when none is given' },
        view: { type: 'string', description: 'cockpit | third (as it stands when none is given)' },
        world: { type: 'integer', description: '0 .. 3 (0)' },
        back: { type: 'boolean' },
      },
      required: ['draft'],
    },
  },
];

function reply(id, result, error) {
  process.stdout.write(JSON.stringify(error ? { jsonrpc: '2.0', id, error } : { jsonrpc: '2.0', id, result }) + '\n');
}
const text = (t, bad) => ({ content: [{ type: 'text', text: t }], isError: !!bad });

// one `flbench world --call`: { code, out } (code -1: killed at the time limit)
function callOnce(lines, seconds) {
  return new Promise((resolve) => {
    execFile(flbench, ['world', '--call', '--instance', instance, ...lines], { maxBuffer: 64 << 20, windowsHide: true, timeout: seconds * 1000 },
      (err, out, errText) => {
        const killed = err && err.killed;
        const code = killed ? -1 : err ? (typeof err.code === 'number' ? err.code : 1) : 0;
        resolve({ code, out: (out || '') + (errText || '') + (err && !out && !errText && !killed ? String(err.message) : '') });
      });
  });
}

// the host started, then waited for until it answers (60 s at most); '' or why not
let hostExit = null;
async function startHost() {
  hostExit = null;
  let child;
  try {
    child = spawn(flbench, ['world', '--host', '--instance', instance, '--idle', String(idleMin)],
      { detached: true, stdio: 'ignore', windowsHide: true });
  } catch (e) {
    return 'the host could not be started: ' + e.message;
  }
  child.on('exit', (c) => (hostExit = c));
  child.on('error', (e) => (hostExit = 'error ' + e.message));
  child.unref();
  const t0 = Date.now();
  while (Date.now() - t0 < 60000) {
    await new Promise((r) => setTimeout(r, 500));
    if (hostExit !== null) return 'the host ended at its start (exit ' + hostExit + '; 4: another host holds the instance\'s pipe)';
    const r = await callOnce(['status'], 20);
    if (r.code === 0) return '';
  }
  return 'the host did not answer within 60 s of its start (pid ' + child.pid + ')';
}

let queue = Promise.resolve();
function call(id, args) {
  const lines = (args && Array.isArray(args.lines) && args.lines.map(String)) || [];
  if (!lines.length) return reply(id, text('refused: lines, a non-empty list of verb lines', true));
  queue = queue.then(async () => {
    if (!fs.existsSync(flbench)) return reply(id, text('no ' + flbench + ': the bench is not built in this checkout (tools\\build\\buildlock.ps1 bench)', true));
    let r = await callOnce(lines, limitSec);
    let started = '';
    if (r.code === 3 && /no host for instance/.test(r.out)) {
      const why = await startHost();
      if (why) return reply(id, text('flworld: ' + why + '\n' + r.out, true));
      started = 'flworld: started the host for instance ' + instance + ' (it ends after ' + idleMin + ' idle minute(s))\n';
      r = await callOnce(lines, limitSec);
    }
    if (r.code === -1) {
      return reply(id, text(started + 'flworld: the call took over ' + limitSec + ' s and was given up (the host may still run it; ' +
        "'status' shows the worlds; 'quit' ends the host)\n" + r.out, true));
    }
    const jobHint = /could not join the job/.test(r.out)
      ? "\nflworld: the host runs in a job that refuses its worlds (it was started from Git Bash?): 'quit' it; this tool or PowerShell starts a working one\n"
      : '';
    reply(id, text(started + r.out + jobHint, r.code !== 0));
  });
}

// one `flbench do <args>`: { ok, out, err }
function bench(args) {
  return new Promise((resolve) => {
    execFile(flbench, ['do', ...args], { maxBuffer: 64 << 20, windowsHide: true, timeout: limitSec * 1000 }, (err, out, errText) =>
      resolve({ ok: !err, out: out || '', err: err && err.killed ? 'it took over ' + limitSec + ' s and was given up' : errText || (err && !out ? String(err.message) : '') }));
  });
}
const picture = (file) => ({ type: 'image', data: fs.readFileSync(file).toString('base64'), mimeType: 'image/png' });
// an argument as one line of a request's body (a line end in it would be a second line)
const line = (key, v) => {
  if (/[\r\n]/.test(String(v))) throw new Error(key + ': one line only');
  return key + ' ' + v;
};
const bodyOf = (a, keys) => keys.filter((k) => a[k] !== undefined && a[k] !== '').map((k) => line(k, a[k]));
function answer(r) {
  let j = null;
  try {
    j = JSON.parse(r.out);
  } catch (e) {
    /* (no JSON: the refusal below) */
  }
  if (!r.ok || !j || j.ok === false) throw new Error((j && j.error) || (r.err + r.out).trim() || 'no answer');
  return j;
}
const look = {
  async bench_picture(a) {
    const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'flbench_mcp_'));
    try {
      const file = path.join(dir, 'picture.png');
      const body = [...bodyOf({ situation: 'fight', size: '1920x1080', ...a }, ['situation', 'size', 'draft']), ...(a.more || []).map(String)];
      const r = await bench(['arch', '--body-text', body.join('\n'), '--out', file]);
      if (!r.ok) answer({ ...r, out: r.out || (fs.existsSync(file) ? fs.readFileSync(file, 'utf8') : '') });
      const report = file + '.report.txt';
      return { content: [picture(file), { type: 'text', text: fs.existsSync(report) ? fs.readFileSync(report, 'utf8') : body.join('\n') }], isError: false };
    } finally {
      fs.rmSync(dir, { recursive: true, force: true });
    }
  },
  async look_get(a) {
    const j = answer(await bench(['places', 'draft=' + (a.draft || ''), 'part=' + a.part]));
    const words = String(a.find || '').toLowerCase().split(/\s+/).filter(Boolean);
    const rows = [];
    for (const g of j.groups) {
      const own = g.cells.join(' ');
      for (const f of g.fields) {
        const changed = f.value !== f.approved || f.floor !== f.approvedFloor;
        const said = [own, f.name, f.says || [f.kind, f.unit, f.lo !== f.hi ? f.lo + ' .. ' + f.hi : '', (f.words || []).join(' | ')].filter((x) => x !== '' && x !== undefined).join(', '),
          f.value + (f.floor ? ' at least ' + f.floor : ''), changed ? 'approved ' + f.approved + (f.approvedFloor ? ' at least ' + f.approvedFloor : '') : '', g.fixed ? 'fixed' : ''].join('\t');
        if ((a.only_changed && !changed) || !words.every((w) => said.toLowerCase().includes(w))) continue;
        rows.push(said);
      }
    }
    return text([`${a.part}: ${rows.length} of its numbers; draft ${j.draft || '-'}, stamp ${j.stamp}` + (j.changed && j.changed.length ? '\nchanged: ' + j.changed.join('; ') : ''),
      'line\tname\twhat it takes\tvalue\tapproved\t', ...rows].join('\n'));
  },
  async look_set(a) {
    if (!Array.isArray(a.lines) || !a.lines.length) throw new Error('lines: a non-empty list');
    a.lines.forEach((l) => line('lines', l));
    const j = answer(await bench(['placeset', '--body-text', [...bodyOf(a, ['draft', 'part', 'expect']), ...a.lines].join('\n')]));
    return text(`written: draft ${j.draft}, ${a.part}, stamp ${j.stamp}\n` + (j.changed.length ? j.changed.join('\n') : 'it changes nothing of this file now'));
  },
  async look_try(a) {
    const j = answer(await bench(['looktry', '--body-text', [...bodyOf({ instance, ...a }, ['draft', 'save', 'press', 'size', 'view', 'world', 'instance']), ...(a.back ? ['back'] : [])].join('\n')]));
    return { content: [picture(j.png), { type: 'text', text: JSON.stringify(j) }], isError: false };
  },
};
function callLook(id, name, args) {
  queue = queue.then(async () => {
    if (!fs.existsSync(flbench)) return reply(id, text('no ' + flbench + ': the bench is not built in this checkout (tools\\build\\buildlock.ps1 bench)', true));
    try {
      reply(id, await look[name](args || {}));
    } catch (e) {
      reply(id, text(/^refused/.test(e.message) ? e.message : 'refused: ' + e.message, true));
    }
  });
}

readline.createInterface({ input: process.stdin }).on('line', (l) => {
  let m;
  try {
    m = JSON.parse(l);
  } catch (e) {
    return;
  }
  if (m.id === undefined) return; // (a notification: nothing to answer)
  if (m.method === 'initialize') {
    return reply(m.id, {
      protocolVersion: (m.params && m.params.protocolVersion) || '2024-11-05',
      capabilities: { tools: {} },
      serverInfo: { name: 'flworld', version: '2' },
    });
  }
  if (m.method === 'tools/list') return reply(m.id, { tools });
  if (m.method === 'tools/call') {
    if (m.params && Object.prototype.hasOwnProperty.call(look, m.params.name)) return callLook(m.id, m.params.name, m.params.arguments);
    if (!m.params || m.params.name !== 'world') return reply(m.id, null, { code: -32602, message: 'no such tool' });
    return call(m.id, m.params.arguments);
  }
  if (m.method === 'ping') return reply(m.id, {});
  reply(m.id, null, { code: -32601, message: 'no such method: ' + m.method });
});
