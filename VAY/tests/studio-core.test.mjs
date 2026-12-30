import test from 'node:test';
import assert from 'node:assert/strict';
import {parse,format} from '../src/language.mjs';
import {encode,decode} from '../src/binary.mjs';
import {debugProgram} from '../src/vm-debug.mjs';
import {web} from '../src/build.mjs';

const program = parse('@A.Fn{}Pa{}Im{2}Op{"multiply"}Re{}Fn{}Pa{}Rp{0,3}Re{}In{4,"Argument"}Vm{1,0,"Debugger"}');

test('symbolic operations lower to the original numeric instruction format', () => {
  assert.match(format(program),/Op\{2\}/);
  assert.deepEqual(decode(encode(program)), program);
  assert.deepEqual(parse('@A.I{1}I{2}N{0}C{0,1,2,"+"}'),parse('@A.I{1}I{2}N{0}C{0,1,2,0}'));
  assert.throws(() => parse('@A.I{1}I{2}N{0}C{0,1,2,"max"}'));
});

test('conditional breakpoints count loop iterations and survive rewind and restart', () => {
  const commands = [{breakpoint:3, enabled:true, when:{field:'hit',op:'eq',value:2}},
    'continue','into','back','continue','continue',{seek:0},'restart','continue'];
  const {snapshots:s} = debugProgram(program,1,4,commands);
  assert.equal(s[2].reason,'breakpoint');
  assert.equal(s[2].frames.at(-1).parameter,8);
  assert.deepEqual(s[4].frames,s[2].frames);
  assert.equal(s[6].value,32);
  assert.equal(s[7].steps,0);
  assert.deepEqual(s[9],s[2]);
  assert.throws(() => debugProgram(program,1,4,[{seek:-1}]));
  assert.throws(() => debugProgram(program,1,4,[{breakpoint:3,enabled:true,when:{field:'top',op:'bad',value:2}}]));
});

test('scoped state and decorative layers compile without a runtime', async () => {
  const source = '@A.Cn{}El{"h1","hero","Title"}Fd{"checkbox","night","Night","false"}';
  const ir = parse(source + 'Cs{"hero","color:white"}Cs{"hero/before","when=night:checked&motion","opacity:.5"}');
  assert.deepEqual(decode(encode(ir)),ir);
  const html = await web(ir);
  assert.match(html,/:has\(\[data-xny-el~="night"\]:checked\)/);
  assert.match(html,/::before\{content:"";opacity:.5/);
  assert.doesNotMatch(html,/<script/);
  assert.throws(() => parse(source+'Cs{"hero","when=body*:checked","color:red"}'));
});
