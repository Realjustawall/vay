import assert from 'node:assert/strict';
import {mkdtemp, mkdir, writeFile, rm, symlink} from 'node:fs/promises';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import test from 'node:test';
import {encode, decode} from '../src/binary.mjs';
import {web} from '../src/build.mjs';
import {parse} from '../src/language.mjs';
import {fromModelBundle, fromTokens, toModelBundle, toTokens} from '../src/model.mjs';
import {appCapabilities} from '../src/registry.mjs';

const nav = '@A.Ln{"fa-ir",1}Nv{3,0,"دیدبان"}';
const photo = 'Pi{"assets/photo.svg","Illustration","Caption"}';
const svg = '<svg xmlns="http://www.w3.org/2000/svg" width="12" height="12"><circle cx="6" cy="6" r="4"/></svg>';

test('navigation and direct media validate operands and retain the four representations', () => {
  const ir = parse(nav + 'Nl{"assets/logo.png","Brand"}Tf{"assets/sample.woff2",400,700}' +
    'Tf{"assets/regular.woff2",100,300}G{"Overview"}' + photo +
    'Av{"assets/alert.wav","Audio",""}');
  assert.ok(ir.capabilities.includes('program-assets'));
  assert.deepEqual(decode(encode(ir)), ir);
  assert.deepEqual(fromTokens(toTokens(ir), appCapabilities), ir);
  assert.deepEqual(fromModelBundle(toModelBundle(ir), appCapabilities), ir);
  for (const invalid of [
    '@A.Nl{"assets/logo.png","Orphan"}',
    nav + 'Ni{0,"Logo"}Nl{"assets/logo.png","Duplicate"}', nav + 'Nv{0,1,"Duplicate"}',
    nav + 'Pi{"assets/../file.png","Bad",""}', nav + 'Pi{"assets/etc/../../file.png","Bad",""}',
    nav + 'Pi{"file:///tmp/photo.png","Bad",""}', nav + 'Pi{"https://user@example.com/photo.png","Bad",""}',
    nav + 'Tf{"http://example.com/font.woff2",400,700}',
    nav + 'Tf{"assets/type.woff2",700,400}',
    nav + 'Tf{"assets/type.woff2",400,700}Tf{"assets/other.woff2",600,800}',
    nav + 'Av{"assets/photo.png","Not media",""}', nav + 'Av{"assets/clip.mp4","Movie","assets/not-an-image.wav"}'
  ]) assert.throws(() => parse(invalid), invalid);
  assert.throws(() => parse('@A.' + photo, []), {code: 'XNY-E007'});
});

test('asset compiler reads adjacent assets, deduplicates entries and rejects bad bytes or escapes', async t => {
  const root = await mkdtemp(join(tmpdir(), 'xny-program-assets-'));
  t.after(() => rm(root, {force: true, recursive: true}));
  await mkdir(join(root, 'assets'));
  const asset = join(root, 'assets', 'photo.svg');
  await writeFile(asset, svg);
  const ir = parse(nav + photo + photo);
  const html = await web(ir, {sourceDirectory: root});
  assert.match(html, /img-src data:/);
  assert.match(html, /id="xny-program-assets"/);
  assert.equal(html.split('data:image/svg+xml;base64,').length - 1, 1);
  assert.match(await web(ir, {host: 'android', sourceDirectory: root}), /img-src data:/);
  await assert.rejects(web(parse(nav + 'Pi{"assets/missing.svg","",""}'), {sourceDirectory: root}),
    {code: 'XNY-E020', path: 'assets/missing.svg'});
  await writeFile(asset, '<svg><script>void 0</script></svg>');
  await assert.rejects(web(ir, {sourceDirectory: root}), {code: 'XNY-E020'});
  if (process.platform !== 'win32') {
    const outside = join(root, 'outside.svg');
    await writeFile(outside, svg);
    await rm(asset);
    await symlink(outside, asset);
    await assert.rejects(web(ir, {sourceDirectory: root}), {code: 'XNY-E020'});
  }
});

test('web URL assets are declared without being fetched at build time', async () => {
  const ir = parse(nav + 'Pi{"https://images.example.test/photo.png","Example",""}' +
    'Av{"https://media.example.test/clip.mp4","Film",""}Tf{"https://fonts.example.test/type.woff2",400,700}');
  const html = await web(ir);
  assert.match(html, /img-src https:\/\/images\.example\.test;/);
  assert.match(html, /media-src https:\/\/media\.example\.test;/);
  assert.match(html, /font-src (?:data: )?https:\/\/fonts\.example\.test;/);
  assert.match(html, /name="referrer" content="no-referrer"/);
  await assert.rejects(web(ir, {host: 'android'}), {code: 'XNY-E011'});
});
