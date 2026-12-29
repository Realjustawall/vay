import assert from 'node:assert/strict';
import test from 'node:test';
import {mkdtemp, mkdir, writeFile, rm} from 'node:fs/promises';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {chartData, chartScale, nearestPoint} from '../src/chart-data.mjs';
import {localPreviewType} from '../src/file-preview.mjs';
import {parse, format} from '../src/language.mjs';
import {encode, decode} from '../src/binary.mjs';
import {fromModelBundle, toModelBundle, fromTokens, toTokens} from '../src/model.mjs';
import {appCapabilities} from '../src/registry.mjs';
import {lowerCompanion} from '../src/compact-language.mjs';
import {web} from '../src/build.mjs';

test('chart preserves numeric spacing, missing points, ordering and a bar zero baseline', () => {
  const csv = 'hour,a,b\n8,3,7\n2,1,-1\n3,,5\n';
  const points = chartData(csv, 'csv', 'hour', ['a','b'], 'line');
  assert.deepEqual(points.map(({x,ys}) => [x,ys]), [[2,[1,-1]], [3,[null,5]], [8,[3,7]]]);
  assert.equal(nearestPoint(points,4), 1);
  assert.equal(nearestPoint(points,6), 2);
  assert.deepEqual(chartScale(-3,6,4,{zero:true,outward:true}), {min:-5,max:7.5,ticks:[-5,-2.5,0,2.5,5,7.5]});
  assert.ok(chartScale(6,6,4).max > 6);
  assert.throws(() => chartData('x,y\n1,2\n1,4', 'csv','x',['y'],'bar'), /unique/);
  assert.throws(() => chartData('x,y\n1,2e101', 'csv','x',['y'],'line'), /range/);
});

test('canvas companions compile scoped styles and preview types default to download', () => {
  const css = lowerCompanion('!xty\nkit editorial\n$hero h1, $intro:focus | fs:2rem','css');
  assert.match(css, /@import "vay:editorial"/);
  assert.match(css, /\[data-xny-el~="hero"\] h1,\[data-xny-el~="intro"\]:focus\{font-size:2rem\}/);
  assert.deepEqual(localPreviewType('sample.HTML'), {type:'text',mime:'text/plain',extension:'html'});
  assert.equal(localPreviewType('archive.zip').type, 'unknown');
  assert.equal(localPreviewType('REPORT.PDF').type, 'document');
});

test('chart and file preview survive source, binary and model round trips and validate build resources', async t => {
  const root = await mkdtemp(join(tmpdir(),'xny-canvas-'));
  t.after(() => rm(root,{force:true,recursive:true}));
  await mkdir(join(root,'assets'));
  await writeFile(join(root,'assets','sample.csv'),'hour,flow\n0,2\n1,5\n');
  await writeFile(join(root,'assets','notes.json'),'{"notes":{"source":"model"}}');
  await writeFile(join(root,'skin.xtyc'),'!xty\nkit editorial\n$hero | p:2rem\n');
  const program = '@A.Cn{}Ys{"./skin.xtyc"}Nv{0,0,"Test"}G{"Overview"}Ct{"Flow","assets/sample.csv","hour","flow","scatter"}Pv{"Files","assets/notes.json"}';
  const parsed = parse(program);
  const canonical = format(parsed);
  assert.equal(format(decode(encode(parsed))), canonical);
  assert.equal(format(fromTokens(toTokens(parsed),appCapabilities)), canonical);
  assert.equal(format(fromModelBundle(toModelBundle(parsed),appCapabilities)), canonical);
  assert.throws(() => parse(program.replace('"scatter"','"polar"')), /Chart requires/);
  assert.throws(() => parse(program.replace('assets/notes.json','../notes.json')), /Preview requires/);
  const html = await web(parsed,{sourceDirectory:root});
  assert.match(html,/data:application\/json;base64/);
  assert.match(html,/img-src blob:/);
  assert.match(html,/media-src blob:/);
  assert.match(html,/--x-kit-paper/);
  await assert.rejects(() => web(parsed,{sourceDirectory:root,host:'android'}), /require the web target|modules require/);
  await assert.rejects(() => web(parse(program.replace('"hour"','"missing"')),{sourceDirectory:root}), /columns must exist/);
});
