import assert from 'node:assert/strict';
import test from 'node:test';
import {parse,format} from '../src/language.mjs';
import {encode,decode} from '../src/binary.mjs';
import {fromModelBundle,fromTokens,toModelBundle,toTokens} from '../src/model.mjs';
import {appCapabilities} from '../src/registry.mjs';
import {loadProgram} from '../src/input.mjs';
import {mkdtemp, rm, writeFile} from 'node:fs/promises';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {loadShell,web} from '../src/build.mjs';
import {lowerCompanion} from '../src/compact-language.mjs';

const program = '@A.Cn{}Iu{"view","grid","url"}Ib{"set-view","List","view","list"}' +
  'Ig{"section","list","view","list"}Io{"open","Open","details"}Ge{}' +
  'Id{"panel","details","Details","right"}El{"p","","Contents"}Ge{}';

test('interactive operators preserve source, binary and model representations', async () => {
  const ir = parse(program);
  assert.deepEqual(ir.capabilities,['ui-interaction']);
  for (const restored of [decode(encode(ir)),fromTokens(toTokens(ir),appCapabilities),
    fromModelBundle(toModelBundle(ir),appCapabilities)]) assert.equal(format(restored),format(ir));
  const html = await web(ir);
  const runtime = await loadShell(true,false,true);
  assert.ok(html.includes(runtime.hash));
  assert.ok(html.includes('.xny-interaction-dialog'));
  assert.ok(!html.includes((await loadShell(false)).hash));
  await assert.rejects(() => web(ir,{host:'android'}), /require the web target/);
});

test('interactive references and dialog placement are checked before rendering', () => {
  assert.throws(() => parse(program.replace('"List","view"','"List","unknown"')), /Unknown UI state/);
  assert.throws(() => parse(program.replace('"list","view","list"','"list","view","unknown"')), /matching state button/);
  assert.throws(() => parse(program.replace('"Open","details"','"Open","unknown"')), /Unknown dialog/);
  assert.throws(() => parse(program.replace('"right"','"diagonal"')), /placement/);
  assert.throws(() => parse(program.replace('El{"p","","Contents"}','Id{"","more","More","left"}Ge{}')), /placement/);
  assert.throws(() => parse(program + 'El{"p","#xty-dialog-details--title","Duplicate"}'), /duplicate anchor/);
  assert.throws(() => parse(program,[]), /Capability denied/);
});

test('compact styles can target a canvas state and a named child', () => {
  const css = lowerCompanion('!xty\n?view=list $cards, ?theme=dark | d:grid','css');
  assert.match(css, /^\n\[data-xty-state-view="list"\] \[data-xny-el~="cards"\],\[data-xty-state-theme="dark"\]\{display:grid\}$/);
  assert.throws(() => lowerCompanion('!xty\n?view="list" | d:grid','css'), /Invalid UI state selector/);
});

test('multiple component instances bind their own dialogs and reuse shared state', async t => {
  const root = await mkdtemp(join(tmpdir(),'xny-dialog-fragment-'));
  t.after(() => rm(root,{force:true,recursive:true}));
  await writeFile(join(root,'panel.xty'),'@A.Ig{"section","","mode","on"}Io{"","{{title}}","notes"}Ge{}' +
    'Id{"","notes","{{title}}","right"}El{"p","","Contents"}Ge{}');
  const app = join(root,'main.xty');
  await writeFile(app,'@A.Cn{}Iu{"mode","on","memory"}' +
    ['left','right'].map(name => 'Xi{"./panel.xty","' + name + '",' + JSON.stringify(JSON.stringify({title:name})) + '}').join(''));
  const ir = await loadProgram(app);
  assert.deepEqual(ir.instructions.filter(op => op.mnemonic === 'Io').map(op => op.args[2]),
    ['left--notes','right--notes']);
  assert.deepEqual(ir.instructions.filter(op => op.mnemonic === 'Id').map(op => op.args[1]),
    ['left--notes','right--notes']);
});
