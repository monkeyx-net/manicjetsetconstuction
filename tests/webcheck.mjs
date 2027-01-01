// Plays a web build in headless Firefox: fails if the page throws an error, the game does not
// start from the title, or its picture stops moving.
// Usage: node tests/webcheck.mjs DIR, where DIR holds the build's index.html. Needs Node 22+.

import { spawn } from 'node:child_process';
import { createServer } from 'node:http';
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { extname, join, normalize } from 'node:path';

const PLAY_SECONDS = 30;    // the loader and title take about 10; slow machines take longer
const ENTER = '\uE007';
const TYPES = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm' };

const dir = process.argv[2];
const sleep = ms => new Promise(resolve => setTimeout(resolve, ms));

const server = createServer((req, res) => {
    const path = normalize(new URL(req.url, 'http://x').pathname);
    try {
        const body = readFileSync(join(dir, path === '/' ? 'index.html' : path));
        res.writeHead(200, { 'Content-Type': TYPES[extname(path)] ?? (path === '/' ? 'text/html' : 'application/octet-stream') });
        res.end(body);
    } catch {
        res.writeHead(404).end();
    }
});
await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));

const profile = mkdtempSync(join(tmpdir(), 'webcheck-'));
const firefox = spawn('firefox', ['--headless', '--no-remote', '--profile', profile,
                                  '--remote-debugging-port', '0', 'about:blank']);

function finish(problem) {
    console.log(problem ? `FAIL ${dir}: ${problem}` : `web check ok: ${dir}`);
    firefox.once('exit', () => {
        rmSync(profile, { recursive: true, force: true, maxRetries: 5 });
        process.exit(problem ? 1 : 0);
    });
    firefox.kill();
}
firefox.on('error', e => { console.log(`FAIL: cannot run firefox: ${e.message}`); process.exit(1); });
setTimeout(() => finish('timed out'), (PLAY_SECONDS + 60) * 1000);

const address = await new Promise(resolve => {
    let text = '';
    firefox.stderr.on('data', data => {
        const found = (text += data).match(/BiDi listening on (ws:\S+)/);
        if (found) resolve(found[1]);
    });
});

// Firefox's remote protocol, WebDriver BiDi
const socket = new WebSocket(`${address}/session`);
await new Promise((resolve, reject) => { socket.onopen = resolve; socket.onerror = reject; });
const waiting = new Map();
let lastId = 0, pageError = null;
socket.onmessage = ({ data }) => {
    const m = JSON.parse(data);
    if (m.method === 'log.entryAdded' && m.params.type === 'javascript') pageError ??= m.params.text;
    waiting.get(m.id)?.(m);
    waiting.delete(m.id);
};
async function send(method, params) {
    const id = ++lastId;
    const reply = new Promise(resolve => waiting.set(id, resolve));
    socket.send(JSON.stringify({ id, method, params }));
    const m = await reply;
    if (m.type === 'error') throw new Error(`${method}: ${m.message}`);
    return m.result;
}

async function check() {
    await send('session.new', { capabilities: {} });
    await send('session.subscribe', { events: ['log.entryAdded'] });
    const { contexts: [{ context }] } = await send('browsingContext.getTree', {});
    const screenshot = async () => (await send('browsingContext.captureScreenshot', { context })).data;

    await send('browsingContext.navigate', { context, url: `http://127.0.0.1:${server.address().port}/`, wait: 'complete' });

    // Enter starts the game once the title is up, and does nothing in play.
    for (let s = 0; s < PLAY_SECONDS && !pageError; s += 2) {
        await send('input.performActions', { context, actions: [{ type: 'key', id: 'keyboard', actions: [
            { type: 'keyDown', value: ENTER }, { type: 'pause', duration: 120 }, { type: 'keyUp', value: ENTER }] }] });
        await sleep(1880);
    }
    if (pageError) return `page error: ${pageError}`;

    const before = await screenshot();
    await sleep(1000);
    if (await screenshot() === before) return 'the picture has stopped';

    // Both games' first room has a red border, which fills the corner of the page.
    const { result } = await send('script.evaluate', { target: { context }, awaitPromise: true, expression: `(async () => {
        const image = await createImageBitmap(await (await fetch('data:image/png;base64,${before}')).blob());
        const draw = new OffscreenCanvas(1, 1).getContext('2d');
        draw.drawImage(image, 0, 0);
        return [...draw.getImageData(0, 0, 1, 1).data].join();
    })()` });
    const [r, g, b] = String(result?.value).split(',').map(Number);
    if (!(r > 40 && g < 20 && b < 20)) return `the game did not start: the border is ${result?.value}`;
    return pageError && `page error: ${pageError}`;
}

check().then(finish, e => finish(e.message));
