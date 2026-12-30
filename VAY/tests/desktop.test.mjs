import test from 'node:test';
import assert from 'node:assert/strict';
import {parse} from '../src/language.mjs';
import {unsupportedNative, windowsSource} from '../src/desktop.mjs';

test('desktop code generation isolates private counters from user registers', () => {
  const ir = parse('@A.Nm{1,2,2,3}N{4}V{0}B{0,1,0}');
  assert.deepEqual(unsupportedNative(ir), []);
  const {slots, lines} = windowsSource(ir);
  assert.equal(slots, 2);
  assert.match(lines, /values\[1\] = 1;/);
  assert.match(lines, /values\[0\] = 4;/);
});

test('native target rejects unsupported instructions and quotes user text', () => {
  const ir = parse('@A.P{}S{}L{0,1}');
  assert.deepEqual(unsupportedNative(ir), ['P','S','L']);
  assert.throws(() => windowsSource(ir), /Unsupported native/);
  const title = windowsSource(parse('@A.T{"Hello & friends"}'));
  assert.doesNotMatch(title.lines, /Hello/);
  assert.match(title.lines, /\\u0048/);
});
