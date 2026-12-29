import assert from 'node:assert/strict';
import test from 'node:test';
import {fileURLToPath} from 'node:url';
import {decode, encode} from '../src/binary.mjs';
import {web} from '../src/build.mjs';
import {format, parse} from '../src/language.mjs';
import {fromModelBundle, fromTokens, toModelBundle, toTokens, vocabulary} from '../src/model.mjs';
import {appCapabilities} from '../src/registry.mjs';

const sandbox = '@A.Cn{}Bx{"section","#recording panel"}El{"h1","label","Recordings"}Ge{}';

test('authored composition, CSS and keyframes survive all representations', () => {
  const source = sandbox +
    'Cs{"panel","<=700&focus-within","padding:18px;border-radius:4px"}' +
    'Cs{"panel/button","hover","transform:translateY(-2px)"}' +
    'Cs{"panel>label","card>=320","color:var(--x-paint)"}' +
    'Kf{"x-in",0,"opacity:0"}Kf{"x-in",100,"opacity:1"}';
  const ir = parse(source);
  assert.deepEqual(decode(encode(ir)), ir);
  assert.deepEqual(parse(format(ir)), ir);
  assert.deepEqual(fromTokens(toTokens(ir), appCapabilities), ir);
  assert.deepEqual(fromModelBundle(toModelBundle(ir), appCapabilities), ir);
  assert.throws(() => parse(source, []), {code: 'XNY-E007'});
});

test('CSS rejects out-of-scope selectors, asset escapes and unsupported declarations', () => {
  for (const [target, when, css] of [
    ['body:has(*)', '', 'color:red'],
    ['panel/**/', '', 'color:red'],
    ['panel/button', '>=0', 'color:red'],
    ['panel', 'hover&something', 'color:red'],
    ['panel', '', 'background:url(https://example.test/next.png)'],
    ['panel', '', 'background:u\\72l(x)'],
    ['panel', '', 'background:asset("assets/../server.png")'],
    ['panel', '', 'color:red}</style><script>1</script>'],
    ['panel', '', 'color:rgb(1 2 3'],
    ['panel', '', 'color:red!important'],
    ['panel', '', '--theme-light:red'],
    ['panel', '', 'color:red/*comment*/'],
  ]) assert.throws(() => parse(sandbox + 'Cs{' + [target, when, css].map(JSON.stringify).join(',') + '}'),
    {code: 'XNY-E004'}, css);
  for (const suffix of [
    'El{"script","","text"}', 'Bx{"iframe","other"}Ge{}', 'El{"p","#recording","Dupe"}',
    'Kf{"x-key",0,"font-family:Georgia"}', 'Kf{"x-key",0,"opacity:0"}Kf{"x-key",0,"opacity:1"}'
  ]) assert.throws(() => parse(sandbox + suffix), {code: 'XNY-E004'}, suffix);
});

test('known CSS properties reject invalid values at the authored source position', () => {
  for (const [declaration, value] of [['display', 'grdi'], ['width', '18p'], ['color', '12px']]) {
    const source = '@A.\nCn{}\nCs{"@","","' + declaration + ':' + value + '"}';
    assert.throws(() => parse(source), {code: 'XNY-E004', line: 3, column: 11, declaration});
  }
});

test('style compilation scopes layout, addresses local images and supports component breakpoints', async () => {
  const sourceDirectory = fileURLToPath(new URL('../examples/', import.meta.url));
  const html = await web(parse(sandbox +
    'Cs{"@","","--x-panel:#bbbbbb"}' +
    'Cs{"panel","<=600&reduce","background:asset(\\"assets/watchtower/sensor-poster.png\\") center/cover"}' +
    'Cs{"panel>label","block>=320","font-size:30px"}' +
    'Kf{"x-in",0,"opacity:0"}'), {sourceDirectory});
  assert.match(html, /<title>Recordings<\/title>/);
  assert.match(html, /@keyframes x-in\{0%\{opacity:0\}\}/);
  assert.match(html, /@media \(max-width:600px\) and \(prefers-reduced-motion:reduce\)\{\[data-xny-style\] \[data-xny-el~="panel"\]\{background:url\("data:image\/png/);
  assert.match(html, /@container block \(min-width:320px\)\{\[data-xny-style\] \[data-xny-el~="panel"\]>\[data-xny-el~="label"\]\{font-size:30px\}\}/);
});

test('vocabulary 10 keeps old resource IDs and carries programs beyond the old resource-table limit', () => {
  const ir = parse('@A.Mu{"Library","Release","Description","assets/hero.webp"}' + Array.from({length: 95},
    (_, i) => 'Tr{"assets/track-' + i + '.mp3","Track ' + i + '","Artist ' + i + '","Genre ' + i + '","assets/cover-' + i + '.webp"}').join(''));
  const bundle = toModelBundle(ir);
  assert.equal(bundle.resources.length, 479);
  assert.equal(bundle.ids[2], 64);
  assert(bundle.ids.includes(32));
  assert(!bundle.ids.includes(vocabulary.pad));
  assert.deepEqual(fromModelBundle(bundle, appCapabilities), ir);
});
