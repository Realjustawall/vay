import test from 'node:test';
import assert from 'node:assert/strict';
import {nativePlan} from '../src/machine.mjs';
import {parse} from '../src/language.mjs';
import {runFunction, debugFunction} from '../src/vm.mjs';

test('native targets share counter and register mappings', () => {
  const {values, rows} = nativePlan(parse('@A.Nm{1,2,2,3}N{4}V{0}B{0,1,0}'));
  assert.deepEqual(values, [4,1]);
  assert.deepEqual(rows.slice(1,4), [['ADD','−2',1,-2],['ADD','+2',1,2],['SET','Reset',1,3]]);
  assert.deepEqual(rows.at(-1), ['ADD','+1',0,1]);
  assert.throws(() => nativePlan(parse('@A.P{}S{}L{0,1}')), /Unsupported native/);
});

test('linear evaluator agrees with interactive debugging for all operations', () => {
  for (let op=0; op<10; op++) {
    for (const [left,right] of [[7,-3],[0,0],[Number.MAX_SAFE_INTEGER,2],[-42,9]]) {
      const body = [['Pa'],['Ld',0],['Op',op]].map(([mnemonic,...args],index) => ({op:{mnemonic,args},index}));
      const full = debugFunction([body],0,left,[right]).move('continue');
      const fast = runFunction([body],0,left,[right]);
      const {trace,...traced} = runFunction([body],0,left,[right],{debug:true});
      assert.deepEqual(fast,traced);
      assert.equal(trace.length,3);
      assert.deepEqual(trace.at(-1).before,[left,right]);
      for (const field of ['steps','error','instruction','value']) assert.equal(fast[field],full[field]);
    }
  }
});
