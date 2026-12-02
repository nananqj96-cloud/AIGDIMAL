// Optional real-browser check, in addition to the dependency-free build gates.
// npm install --prefix .cache/browser --no-save playwright-core @sparticuz/chromium
// node tools/test_site_browser.cjs [preview URL, defaults to http://127.0.0.1:3000]
// Screenshots stay under .preview/ (gitignored).
const assert = require('node:assert/strict');
const path = require('node:path');
const fs = require('node:fs');
const zlib = require('node:zlib');
const { pathToFileURL } = require('node:url');
const { execFileSync } = require('node:child_process');
const ROOT = path.resolve(__dirname, '..');

(async () => {
  const pkg = path.join(ROOT, '.cache/browser/node_modules');
  const { chromium: playwright } = require(path.join(pkg, 'playwright-core'));
  const { default: chromium } = await import(pathToFileURL(path.join(pkg, '@sparticuz/chromium/build/index.js')));
  // This sandbox has no system NSS libraries. Use the libraries shipped with
  // the browser package rather than requiring apt or privileged installation.
  const libs = path.join(ROOT, '.cache/browser/libs');
  fs.mkdirSync(libs, { recursive: true });
  const archive = path.join(ROOT, '.cache/browser/al2023.tar');
  fs.writeFileSync(archive, zlib.brotliDecompressSync(fs.readFileSync(
    path.join(pkg, '@sparticuz/chromium/bin/al2023.tar.br'))));
  execFileSync('tar', ['-xf', archive, '-C', libs]);
  const browser = await playwright.launch({
    args: chromium.args, executablePath: await chromium.executablePath(), headless: true,
    env: { ...process.env, LD_LIBRARY_PATH: [path.join(libs, 'lib'), process.env.LD_LIBRARY_PATH].filter(Boolean).join(':') },
  });
  try {
    const page = await browser.newPage({ viewport: { width: 1000, height: 950 } });
    const errors = [];
    page.on('pageerror', e => errors.push(e.message));
    page.on('request', r => {
      if (/\/tos\/tos\.js(?:\?|$)/.test(r.url())) errors.push('loaded the old tos.js');
    });
    const base = process.argv[2] || 'http://127.0.0.1:3000';
    const routes = ['/', '/index.html', '/tos/', '/tos/index.html', '/tos/foxxyos.html',
      '/site/tos/foxxyos.html', '/arch/foxxyos3.min.html'];
    const files = ['index.html', 'site/index.html', 'site/tos/index.html', 'site/tos/foxxyos.html'];
    const urls = [...routes.map(r => base + r), ...files.map(f => pathToFileURL(path.join(ROOT, f)).href)];
    for (const url of urls) {
      await page.goto(url, { waitUntil: 'load' });
      assert.equal(await page.locator('h1').textContent(), 'foxxyOS 3.0', url);
      await page.waitForFunction(() => window.FOXY?.booted, { timeout: 15000 });
      assert.equal(await page.evaluate(() => FOXY.panes.length), 1, url);
      // Drive real keyboard input, not the programmatic split shortcut.
      await page.keyboard.press('Tab');
      await page.waitForFunction(() => FOXY.panes.length === 2);
      const widths = await page.evaluate(() => FOXY.panes.map(p => p.w));
      assert.deepEqual(widths, [319, 319], url);
      await page.keyboard.press('F12');
      await page.keyboard.press('F12');
      assert.deepEqual(errors, [], url);
      console.log('PASS 3.0 boots and Tab tiles two panes: ' + url);
    }
    await page.goto(base, { waitUntil: 'load' });
    await page.waitForFunction(() => window.FOXY?.booted);
    await page.screenshot({ path: path.join(ROOT, '.preview/foxxyos3-browser.png'), fullPage: true });
    console.log('PASS no browser errors; screenshot: .preview/foxxyos3-browser.png');
  } finally {
    await browser.close();
  }
})().catch(e => { console.error(e); process.exitCode = 1; });
