// Run the shipped loader with native Web Streams and execute its injected
// script in a canvas browser stub. No network or third-party test runner.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const { gzipSync } = require('node:zlib');
const ROOT = path.resolve(__dirname, '..');
const html = fs.readFileSync(path.join(ROOT, 'site/arch/foxxyos3.min.html'), 'utf8');
const loader = [...html.matchAll(/<script>([\s\S]*?)<\/script>/g)].map(m => m[1])
  .find(s => s.includes('var B64 ='));
assert(loader, 'the deployed HTML contains its loader');

async function run(source, supported = true) {
  const errors = [], queue = [];
  let T = 1000, painted = 0, injected = 0;
  const canvas = {
    width: 640, height: 480,
    getContext: () => ({
      createImageData: () => ({ data: new Uint8ClampedArray(640 * 480 * 4) }),
      putImageData: () => { painted++; },
    }),
    addEventListener() {},
    getBoundingClientRect: () => ({ left: 0, top: 0, width: 640, height: 480 }),
    parentNode: { appendChild: p => errors.push(p.textContent) },
  };
  let ctx;
  const sandbox = {
    atob, Blob, Response, DecompressionStream: supported ? DecompressionStream : undefined,
    performance: { now: () => T },
    requestAnimationFrame: f => queue.push(f),
    setInterval: () => 0, setTimeout: () => 0, addEventListener() {},
    matchMedia: () => ({ matches: false }), navigator: {},
    document: {
      getElementById: () => canvas, querySelectorAll: () => [], addEventListener() {},
      createElement: tag => ({ tag, style: {}, textContent: '' }),
      body: { appendChild: s => { injected++; vm.runInContext(s.textContent, ctx); } },
    },
  };
  sandbox.window = sandbox;
  ctx = vm.createContext(sandbox);
  vm.runInContext(source, ctx);
  // Native decompression is asynchronous. Await completion, not a fixed delay.
  const deadline = Date.now() + 10000;
  while (!sandbox.FOXY && !errors.length && Date.now() < deadline) {
    await new Promise(resolve => setImmediate(resolve));
  }
  assert(sandbox.FOXY || errors.length, 'loader completed within ten seconds');
  if (sandbox.FOXY) {
    for (let i = 0; i < 120 && !sandbox.FOXY.booted; i++) {
      T += 33;
      const f = queue.shift();
      assert(f, 'boot keeps scheduling animation frames');
      f(T);
    }
    assert(sandbox.FOXY.booted, 'the decompressed machine reaches the desktop');
    assert(sandbox.FOXY.panes.length > 0, 'the desktop has a real pane');
    assert(painted > 0, 'the machine paints the canvas');
  }
  return { errors, injected };
}

(async () => {
  const good = await run(loader);
  assert.equal(good.errors.length, 0);
  assert.equal(good.injected, 1);
  const missing = await run(loader, false);
  assert.match(missing.errors[0], /no DecompressionStream/);
  const replace = payload => loader.replace(/var B64 = "[^"]*"/, `var B64 = "${payload}"`);
  for (const payload of ['!', Buffer.from('not gzip').toString('base64')]) {
    const bad = await run(replace(payload));
    assert.match(bad.errors[0], /did not decompress/);
    assert.equal(bad.injected, 0);
  }
  const payload = loader.match(/var B64 = "([^"]*)"/)[1];
  const corrupt = Buffer.from(payload, 'base64');
  corrupt[corrupt.length - 8] ^= 1; // corrupt the gzip CRC
  const crc = await run(replace(corrupt.toString('base64')));
  assert.match(crc.errors[0], /did not decompress/);
  assert.equal(crc.injected, 0);
  const empty = await run(replace(gzipSync('void 0;').toString('base64')));
  assert.match(empty.errors[0], /installed no machine/);
  console.log('loader: native decompression boots; unsupported browser, invalid base64, invalid gzip, CRC corruption and missing-machine errors are visible');
})().catch(e => { console.error(e); process.exitCode = 1; });
