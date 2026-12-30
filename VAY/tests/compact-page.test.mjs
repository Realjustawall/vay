import test from 'node:test';
import assert from 'node:assert/strict';
import {web, loadShell} from '../src/build.mjs';
import {parse} from '../src/language.mjs';

test('static canvas renders escaped content with no browser runtime', async () => {
  const html = await web(parse('@A.Cn{}El{"h1","title","Hello <script> & friends"}'), {
    report(result) {
      assert.equal(result.renderer, 'static');
      assert.equal(result.bytes.runtime, 0);
      assert.ok(result.bytes.html < 10000);
    }
  });
  assert.match(html, /<h1 data-xny-el="title">Hello &lt;script&gt; &amp; friends<\/h1>/);
  assert.doesNotMatch(html, /<script|data-xny=|\.counter\{/);
});

test('optional view selection isolates cache entries and reduces the browser bundle', async () => {
  const full = await loadShell();
  const minimal = await loadShell(false, false, false, false, false, false, false, []);
  const media = await loadShell(false, false, false, false, false, false, false, ['Ms']);
  assert.ok(minimal.script.length < media.script.length);
  assert.ok(media.script.length < full.script.length);
  assert.notEqual(minimal.hash, media.hash);
});
