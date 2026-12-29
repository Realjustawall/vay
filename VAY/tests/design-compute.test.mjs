import assert from 'node:assert/strict';
import test from 'node:test';
import {decode, encode} from '../src/binary.mjs';
import {format, parse} from '../src/language.mjs';
import {multiplyCpu, readMatrix, sampleMatrices} from '../src/matrix.mjs';
import {fromModelBundle, fromTokens, toModelBundle, toTokens} from '../src/model.mjs';
import {appCapabilities} from '../src/registry.mjs';
import {designCatalog, palettes, totalCombinations} from '../src/themes.mjs';
import {fontForProgram} from '../src/typography.mjs';
import {verify} from '../src/verification.mjs';

function luminance(color) {
  return color.match(/[0-9a-f]{2}/gi).map(pair => parseInt(pair, 16) / 255)
    .map(value => value <= .04045 ? value / 12.92 : ((value + .055) / 1.055) ** 2.4)
    .reduce((sum, value, index) => sum + value * [.2126, .7152, .0722][index], 0);
}

test('design keys resolve to unique XNY settings with readable button text', () => {
  const designs = designCatalog();
  assert.equal(designs.length, totalCombinations);
  assert.equal(totalCombinations, 19800);
  assert.equal(new Set(designs.map(entry => entry.key)).size, totalCombinations);
  for (const {theme, font} of designs) {
    parse(`@A.Th{${theme.join(',')}}Ty{${font}}`);
  }
  for (const {light, dark} of palettes) {
    assert.ok((luminance('#ffffff') + .05) / (luminance(light) + .05) >= 4.5);
    assert.ok((luminance(dark) + .05) / (luminance('#12282c') + .05) >= 4.5);
  }
});

test('typography, adaptive groups and matrix compute round-trip with capability checks', () => {
  const ir = parse('@A.Ln{"fa-ir",1}Ty{5}N{20}Ag{12,2}Mt{0,"value"}Ge{}Mx{129,2,"Compute"}');
  assert.equal(verify(ir, {policy: 'strict'}).accepted, true);
  assert.deepEqual(ir.capabilities, ['local-compute']);
  assert.deepEqual(parse(format(ir)), ir);
  assert.deepEqual(decode(encode(ir)), ir);
  assert.deepEqual(fromTokens(toTokens(ir), appCapabilities), ir);
  assert.deepEqual(fromModelBundle(toModelBundle(ir), appCapabilities), ir);
  assert.throws(() => parse('@A.Mx{128,0,"Blocked"}', []));
  assert.throws(() => parse('@A.Ag{8,2}Ty{1}Ge{}'));
  assert.throws(() => parse('@A.Ty{1}Ty{2}'));
  assert.throws(() => parse('@A.Ag{7,2}Ge{}'));
  assert.throws(() => parse('@A.Mx{1025,0,"Blocked"}'));
});

test('CPU matrix multiplication handles known products and bounds on inputs', () => {
  const left = readMatrix('1,2\r\n3,4\r\n');
  const right = readMatrix('5,6\n7,8');
  assert.deepEqual(multiplyCpu(left.values, right.values, left.size), new Float32Array([19, 22, 43, 50]));
  for (const value of ['1,2,3\n4,5,6', '1,2\n3,', '1,2\n3,Infinity', '1,2\n3,2000000']) {
    assert.throws(() => readMatrix(value));
  }
  assert.throws(() => sampleMatrices(1025));
});

test('links allow relative routes and secure destinations', () => {
  for (const address of ['./gallery.html', '/design/', '#overview', 'https://example.com/']) {
    const ir = parse('@A.Li{"Open",' + JSON.stringify(address) + '}');
    assert.deepEqual(decode(encode(ir)), ir);
    assert.deepEqual(fromTokens(toTokens(ir), appCapabilities), ir);
  }
  for (const address of ['javascript:void(0)', '//example.com', '/\\example.com', ' https://example.com', 'https://user@example.com/']) {
    assert.throws(() => parse('@A.Li{"Blocked",' + JSON.stringify(address) + '}'));
  }
});

test('function cases assert both results and expected errors', async () => {
  const {testFunctions} = await import('../src/program-tests.mjs');
  const ir = parse('@A.Fn{}Im{24}Pa{}Op{3}Re{}');
  assert.deepEqual(testFunctions(ir, [
    {function: 0, input: 6, value: 4},
    {function: 0, input: 0, error: 'Cannot divide by zero.'},
    {function: 0, input: 3, value: 7},
  ]).map(result => result.passed), [true, true, false]);
  assert.throws(() => testFunctions(ir, [{function: 1, input: 6, value: 4}]));
});

test('Persian text selects a bundled font even without an explicit locale', () => {
  assert.equal(fontForProgram(parse('@A.T{"پایش آب"}')).key, 'vazirmatn');
  assert.equal(fontForProgram(parse('@A.T{"Weather"}')), null);
  assert.equal(fontForProgram(parse('@A.Ty{4}T{"آب"}')).key, 'notokufiarabic');
});
