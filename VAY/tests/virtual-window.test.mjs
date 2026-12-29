import assert from 'node:assert/strict';
import {test} from 'node:test';
import {virtualLimit,virtualWindow} from '../src/virtual-window.mjs';

test('virtual range clamps an empty collection and a viewport beyond the end',()=>{
  const options={rowHeight:42,columns:1,height:420,overscan:3};
  assert.deepEqual(virtualWindow({...options,count:0,top:0}),{start:0,end:0,height:0});
  assert.deepEqual(virtualWindow({...options,count:3,top:4200}),{start:3,end:3,height:126});
});

test('virtual range bounds the mounted rows and handles a partial last grid row',()=>{
  const options={count:virtualLimit,rowHeight:56,columns:6,height:420,overscan:3};
  assert.deepEqual(virtualWindow({...options,top:0}),{start:0,end:66,height:933352});
  const end=virtualWindow({...options,top:933352-420});
  assert.equal(end.end,virtualLimit);
  assert.equal(end.start%6,0);
  assert.ok(end.end-end.start<=66);
});
