import assert from 'node:assert/strict';
import test from 'node:test';
import {mkdtemp, mkdir, writeFile, rm, symlink} from 'node:fs/promises';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {loadProgram} from '../src/input.mjs';
import {parse,format} from '../src/language.mjs';
import {decode,encode} from '../src/binary.mjs';
import {fromModelBundle, fromTokens, toModelBundle, toTokens} from '../src/model.mjs';
import {appCapabilities} from '../src/registry.mjs';
import {signal,effect} from '../src/project-ui.mjs';

const include = (path, name, props = {}) =>
  'Xi{' + [path,name,JSON.stringify(props)].map(value => JSON.stringify(value)).join(',') + '}';
const identity = '@A.Cn{}';

async function fixture(t) {
  const parent = await mkdtemp(join(tmpdir(),'xty-components-'));
  t.after(() => rm(parent,{recursive:true,force:true}));
  const root = join(parent,'app');
  await mkdir(root);
  return {parent,root,write:(name,content)=>writeFile(join(root,name),content)};
}
function roundTrip(ir) {
  assert.deepEqual(parse(format(ir)),ir);
  assert.deepEqual(decode(encode(ir)),ir);
  assert.deepEqual(fromTokens(toTokens(ir),appCapabilities),ir);
  assert.deepEqual(fromModelBundle(toModelBundle(ir),appCapabilities),ir);
}

test('reusable components accept string inputs and isolate nested anchors', async t => {
  const {root,write} = await fixture(t);
  await write('entry.xty',identity + include('./outer.xty','first',{title:'<b>Alpha</b>'}) +
    include('./outer.xty','second',{title:'Beta'}));
  await write('outer.xty','@A.Bx{"section","panel"}' + include('./inner.xty','inner',{name:'{{title}}'}) + 'Ge{}');
  await write('inner.xty','@A.El{"h2","#name panel-title","{{name}}"}Li{"Jump","#name"}');
  const program = await loadProgram(join(root,'entry.xty'));
  const [first,second] = program.instructions.filter(op => op.mnemonic === 'El');
  assert.deepEqual(first.args,['h2','#first--inner--name panel-title','<b>Alpha</b>']);
  assert.deepEqual(second.args,['h2','#second--inner--name panel-title','Beta']);
  assert.deepEqual(program.instructions.filter(op => op.mnemonic === 'Li').map(op=>op.args[1]),
    ['#first--inner--name','#second--inner--name']);
  roundTrip(program);
});

test('component errors include sources for missing bindings, cycles and escapes', async t => {
  const {parent,root,write} = await fixture(t);
  const entry = join(root,'entry.xty');
  await write('entry.xty',identity + include('./block.xty','demo'));
  await write('block.xty','@A.\nEl{"h2","title","{{missing}}"}');
  await assert.rejects(() => loadProgram(entry), {code:'XNY-E022',line:2,path:join(root,'block.xty')});
  await write('block.xty','@A.' + include('./block.xty','again'));
  await assert.rejects(() => loadProgram(entry),/Circular/);
  await writeFile(join(parent,'outside.xty'),'@A.El{"h2","","Outside"}');
  await symlink(join(parent,'outside.xty'),join(root,'escape.xty'));
  await write('entry.xty',identity + include('./escape.xty','demo'));
  await assert.rejects(() => loadProgram(entry),/leaves the project/);
});

test('larger IRs keep wide register operands and mixed resource bundles interoperable', () => {
  const registers = parse('@A.' + 'N{0}'.repeat(125) + 'V{124}');
  roundTrip(registers);
  const rich = parse(identity + Array.from({length:250},(_,i) =>
    'El{"span","label-' + i + '","Message ' + i + '"}').join(''));
  const bundle = toModelBundle(rich);
  assert.equal(bundle.version,2);
  assert.equal(bundle.resources.length,480);
  roundTrip(rich);
});

test('signal effects coalesce writes, follow changing dependencies and dispose', async () => {
  const left = signal(0), right = signal(9), selected = signal(true), seen = [];
  const stop = effect(() => seen.push(selected.get() ? left.get() : right.get()));
  left.set(1);
  left.set(2);
  await Promise.resolve();
  selected.set(false);
  await Promise.resolve();
  left.set(3);
  await Promise.resolve();
  right.set(10);
  await Promise.resolve();
  stop();
  right.set(11);
  await Promise.resolve();
  assert.deepEqual(seen,[0,2,9,10]);
});
