import assert from 'node:assert/strict';
import test from 'node:test';
import {parse} from '../src/language.mjs';
import {decode, encode} from '../src/binary.mjs';
import {fromModelBundle, fromTokens, toModelBundle, toTokens} from '../src/model.mjs';
import {appCapabilities} from '../src/registry.mjs';
import {iconAssets, loadIconIndex, safeIcon} from '../src/icons.mjs';
import {iconCount, tablerIconCount} from '../src/icon-range.mjs';
import {fontAssets} from '../src/font-assets.mjs';
import {fontProfiles} from '../src/typography.mjs';

test('new panels, badges, action links and tabs round-trip and reject malformed structure', () => {
  const source = '@A.Ty{11}Th{39,1,1,1}Pn{12404,0,"Panel","Description"}' +
    'Ts{"Tools","First"}Bg{3,"Ready"}Ta{"Second"}Bt{7268,1,"Docs","./guide"}Ge{}Ge{}';
  const ir = parse(source);
  assert.deepEqual(decode(encode(ir)), ir);
  assert.deepEqual(fromTokens(toTokens(ir), appCapabilities), ir);
  assert.deepEqual(fromModelBundle(toModelBundle(ir), appCapabilities), ir);
  for (const invalid of ['Ta{"Outside"}', 'Ts{"Tabs","First"}Ge{}', 'Ts{"","First"}Ta{"Second"}Ge{}',
    'Ts{"Tabs","First"}Pn{0,0,"Panel",""}Ta{"Wrong scope"}Ge{}Ge{}',
    'Bt{0,0,"Unsafe","javascript:void(0)"}', 'Bt{0,3,"Unknown style","./ok"}']) {
    assert.throws(() => parse('@A.' + invalid));
  }
});

test('assets keep Tabler IDs and embed one icon from every family with its notice', async () => {
  const index = await loadIconIndex();
  assert.equal(index.length, iconCount);
  assert.ok(index.slice(0, tablerIconCount).every(item => item.pack === 'tabler'));
  const packs = ['tabler', 'lucide', 'heroicons', 'bootstrap', 'simple', 'xny'];
  const selected = packs.map(pack => index.find(row => row.pack === pack));
  const embedded = await iconAssets(parse('@A.' + selected.map(entry => 'Ic{' + entry.id + ',"Example"}').join('')));
  assert.equal(Object.keys(embedded.icons).length, selected.length);
  assert.equal(embedded.licenses.length, 5);
  for (const value of Object.values(embedded.icons)) assert.ok(safeIcon(Buffer.from(value.split(',')[1], 'base64').toString()));
  const empty = await iconAssets(parse('@A.T{"Text"}'));
  assert.deepEqual(empty, {icons: null, licenses: []});
  assert.equal(safeIcon('<svg><foreignObject>text</foreignObject></svg>'), false);
});

test('bundled font styles preserve variable and static weight declarations', async () => {
  assert.equal(fontProfiles.length, 11);
  const fonts = await Promise.all(fontProfiles.map(fontAssets));
  for (const font of fonts) {
    assert.match(font.css, /data:font\/woff2/);
    assert.match(font.license, /SIL OPEN FONT LICENSE/);
  }
  assert.match(fonts[5].css, /font-weight:400 700/);
  assert.match(fonts[9].css, /font-weight:400;/);
  assert.match(fonts[10].css, /font-weight:600;/);
  assert.match(fonts[10].css, /font-weight:700;/);
});
