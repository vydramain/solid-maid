#!/usr/bin/env node
// Runs a web build of the disc in headless Chromium under CPU throttling and
// reports the frame interval per area. No dependencies: node 22 built-ins only.
//
//   node tools/web_perf.mjs <dir-or-index.html> [--throttle N] [--seconds S] [--shifts K]
//
// The game runs under its autopilot (SOLIDMAID_AUTOPILOT, set in the page's
// Emscripten ENV before the console starts). Intervals are requestAnimationFrame
// deltas measured in the page, attributed to the area of the latest
// "[play] enter <area>" line, the first 3 s after each entry left out.
// Exit code is 1 on a console error, an exception, or a silent page.
import { spawn } from 'node:child_process';
import { mkdtempSync, readFileSync, rmSync, existsSync, statSync } from 'node:fs';
import { createServer } from 'node:http';
import { tmpdir } from 'node:os';
import { basename, dirname, extname, join, normalize } from 'node:path';

const SKIP_MS = 3000;
const LIMIT_MS = 16.7;
const TYPES = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm',
                '.json': 'application/json', '.css': 'text/css', '.png': 'image/png' };

const args = process.argv.slice(2);
const opt = (name, dflt) => {
  const i = args.indexOf(name);
  return i < 0 ? dflt : Number(args.splice(i, 2)[1]);
};
const throttle = opt('--throttle', 1);
const seconds = opt('--seconds', 30);
const shifts = opt('--shifts', 0);
const target = args[0];
if (!target || ![throttle, seconds, shifts].every(Number.isFinite)) {
  console.error('usage: web_perf.mjs <dir-or-index.html> [--throttle N] [--seconds S] [--shifts K]');
  process.exit(2);
}
const root = existsSync(target) && statSync(target).isDirectory() ? target : dirname(target);
const page = existsSync(target) && statSync(target).isDirectory() ? 'index.html' : basename(target);

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const p99 = (v) => {
  const s = [...v].sort((a, b) => a - b);
  return s.length ? s[Math.floor((99 * s.length + 98) / 100) - 1] : 0;
};

// What the page runs before anything else: the game's env, and the frame meter.
const injected = `
window.Module = window.Module || {};
Module.preRun = (Module.preRun || []).concat([function () {
  try {
    ENV.SOLIDMAID_AUTOPILOT = '1';
    ${shifts > 0 ? "ENV.SOLIDMAID_START_SHIFTS = '" + shifts + "';" : ''}
  } catch (e) { console.warn('[web_perf] env injection failed: ' + e); }
}]);
window.__rafs = [];
(function loop() {
  requestAnimationFrame(function (t) { window.__rafs.push(performance.timeOrigin + t); loop(); });
})();`;

let chrome, profile, server, ws;
const cleanup = () => {
  try { ws?.close(); } catch {}
  // The whole process group: a lone main process leaves helpers that recreate the profile.
  try { if (chrome) process.kill(-chrome.pid, 'SIGKILL'); } catch {}
  try { server?.close(); } catch {}
  if (profile) try { rmSync(profile, { recursive: true, force: true, maxRetries: 5 }); } catch {}
};
process.on('SIGINT', () => { cleanup(); process.exit(130); });

async function main() {
  server = createServer((req, res) => {
    const path = normalize(decodeURIComponent(new URL(req.url, 'http://x').pathname)).replace(/^(\.\.[/\\])+/, '');
    const file = join(root, path === '/' ? page : path);
    let body;
    try { body = readFileSync(file); } catch { res.writeHead(404).end(); return; }
    res.writeHead(200, { 'content-type': TYPES[extname(file)] ?? 'application/octet-stream' });
    res.end(body);
  });
  await new Promise((r) => server.listen(0, '127.0.0.1', r));
  const url = `http://127.0.0.1:${server.address().port}/`;

  profile = mkdtempSync(join(tmpdir(), 'web_perf-'));
  chrome = spawn('/usr/bin/chromium', ['--headless=new', '--remote-debugging-port=0', `--user-data-dir=${profile}`,
    '--no-first-run', '--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader',
    '--enable-unsafe-swiftshader', 'about:blank'], { stdio: 'ignore', detached: true });
  let port;
  for (let i = 0; i < 200 && !port; i++) {
    await sleep(100);
    try { port = readFileSync(join(profile, 'DevToolsActivePort'), 'utf8').split('\n')[0]; } catch {}
  }
  if (!port) throw new Error('chromium did not open a DevTools port');
  const tab = await (await fetch(`http://127.0.0.1:${port}/json/new?about:blank`, { method: 'PUT' })).json();

  ws = new WebSocket(tab.webSocketDebuggerUrl);
  await new Promise((r, j) => { ws.onopen = r; ws.onerror = j; });
  let nextId = 0;
  const pending = new Map();
  const logs = [];       // { t, type, text }
  const exceptions = [];
  const send = (method, params = {}) => new Promise((res, rej) => {
    pending.set(++nextId, { res, rej });
    ws.send(JSON.stringify({ id: nextId, method, params }));
  });
  ws.onmessage = ({ data }) => {
    const m = JSON.parse(data);
    if (m.id) {
      const p = pending.get(m.id);
      pending.delete(m.id);
      m.error ? p.rej(new Error(m.error.message)) : p.res(m.result);
    } else if (m.method === 'Runtime.consoleAPICalled') {
      const text = m.params.args.map((a) => a.value ?? a.description ?? '').join(' ');
      logs.push({ t: m.params.timestamp, type: m.params.type, text });
    } else if (m.method === 'Runtime.exceptionThrown') {
      const d = m.params.exceptionDetails;
      exceptions.push(d.exception?.description ?? d.text);
    }
  };
  const evaluate = async (expression) =>
    (await send('Runtime.evaluate', { expression, returnByValue: true })).result.value;

  await send('Runtime.enable');
  await send('Page.enable');
  if (throttle !== 1) await send('Emulation.setCPUThrottlingRate', { rate: throttle });
  await send('Page.addScriptToEvaluateOnNewDocument', { source: injected });
  await send('Page.navigate', { url });

  let ready = false;
  for (let i = 0; i < 600 && !ready; i++) {
    await sleep(200);
    ready = await evaluate('window.ready === true');
  }
  if (!ready) throw new Error('the console never became ready');
  await evaluate("document.getElementById('start').click()");
  await sleep(seconds * 1000);

  const rafs = await evaluate('window.__rafs');
  // Emscripten sends stderr to console.error, so the game's and the console's
  // own log lines arrive as errors; only [..][ERR] and [play] fatal are real.
  const INFO = /^\[(play|perf|audit|trace)\]|^\[mppc\]\[(INF|DBG|WRN)\]/;
  const game = logs.filter((l) => /^\[(play|perf|audit)\]/.test(l.text));
  const enters = game.flatMap((l) => {
    const m = /^\[play\] enter (\w+)/.exec(l.text);
    return m ? [{ t: l.t, area: m[1] }] : [];
  });
  const errors = [
    ...exceptions,
    ...logs.filter((l) => (l.type === 'error' || l.type === 'assert') &&
                          (!INFO.test(l.text) || /fatal/.test(l.text))).map((l) => l.text),
  ];
  const noted = logs.find((l) => l.text.startsWith('[web_perf] env injection failed'));

  const per = new Map();
  for (let i = 1, e = -1; i < rafs.length; i++) {
    while (e + 1 < enters.length && enters[e + 1].t <= rafs[i]) e++;
    if (e < 0 || rafs[i - 1] < enters[e].t + SKIP_MS) continue;
    const a = enters[e].area;
    if (!per.has(a)) per.set(a, []);
    per.get(a).push(rafs[i] - rafs[i - 1]);
  }

  if (noted) console.log('NOTE: no autopilot, ' + noted.text);
  for (const l of game) console.log(l.text);
  console.log(`page: ${rafs.length} rAF frames, ${game.length} game log lines, throttle ${throttle}x, ${seconds} s`);
  for (const [area, v] of per) {
    const over = v.filter((x) => x > LIMIT_MS).length;
    console.log(`area=${area} frames=${v.length} p99_interval=${p99(v).toFixed(1)} ms ` +
                `over_${LIMIT_MS}=${(100 * over / v.length).toFixed(1)}%`);
  }
  if (!per.size) console.log('no area measured (no "[play] enter" seen, or under 3 s in the last one)');
  for (const e of errors) console.log('ERROR: ' + e);
  return errors.length === 0 && logs.length > 0 ? 0 : 1;
}

main().then((code) => { cleanup(); process.exit(code); },
            (err) => { console.error('ERROR: ' + err.message); cleanup(); process.exit(1); });
