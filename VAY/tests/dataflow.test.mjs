import assert from 'node:assert/strict';
import test from 'node:test';
import {mkdtemp,readFile,writeFile,mkdir,rm,symlink} from 'node:fs/promises';
import {join} from 'node:path';
import {tmpdir} from 'node:os';
import {readTable,serializeTable,replaceCell} from '../src/table.mjs';
import {describe,movingMean,regression} from '../src/statistics.mjs';
import {leastSquares,solveLinear} from '../src/linear.mjs';
import {executeFlow,parseFlow} from '../src/dataflow.mjs';
import {runDataflow} from '../src/dataflow-host.mjs';
import {web} from '../src/build.mjs';
import {encode,decode} from '../src/binary.mjs';
import {parse,format} from '../src/language.mjs';
import {fromModelBundle,toModelBundle,fromTokens,toTokens} from '../src/model.mjs';
import {appCapabilities} from '../src/registry.mjs';

const near = (a,b) => assert(Math.abs(a-b) < 1e-10, a+' vs '+b);
const csv = 'time,flow,label\r\n1,3,"a,b"\r\n2,5,"line\nnext"\r\n3,7,End\r\n';
async function space(t) {
  const path = await mkdtemp(join(tmpdir(),'xny-flow-'));
  t.after(() => rm(path,{force:true,recursive:true}));
  return path;
}

test('CSV, TSV and JSON round trip rectangular data and preserve edits independently', () => {
  const table = readTable(csv);
  assert.deepEqual(table.rows[1],['2','5','line\nnext']);
  const edited = replaceCell(table,0,'flow',90);
  assert.equal(edited.rows[0][1],90);
  assert.equal(table.rows[0][1],'3');
  assert.deepEqual(readTable(serializeTable(table,'tsv'),'tsv'),table);
  assert.deepEqual(readTable(serializeTable(edited,'json'),'json'),edited);
  assert.deepEqual(readTable('[{"a":1,"b":true},{"b":null,"a":2}]','json').rows,[[1,true],[2,null]]);
  assert.throws(()=>readTable('[{"a":1},{"b":2}]','json'),/share the same/);
  assert.throws(()=>readTable('a,b\n1\n'),/Column count differs/);
  assert.throws(()=>readTable('a,b\n"unclosed'),/Unclosed/);
  assert.match(serializeTable({labels:['v'],rows:[['=1+1'],['-20'],[' +A1']]}),/\r\n'=1\+1\r\n-20\r\n' \+A1/);
});

test('statistics, centered fits and QR solve numeric reference problems', () => {
  const s = describe([1,3,null,5,7]);
  assert.equal(s.count,4);
  assert.equal(s.missing,1);
  assert.equal(s.median,4);
  near(s.mean,4);
  near(s.p95,6.7);
  near(s.sd,Math.sqrt(20/3));
  assert.deepEqual(movingMean([1,2,null,4],2),[null,1.5,2,4]);
  const fit = regression([1e9,1e9+1,1e9+2],[5,7,9]);
  near(fit.slope,2);
  near(fit.rSquared,1);
  assert.equal(regression([2,2],[5,7]),null);
  const x = solveLinear([[0,2],[3,4]],[4,14]);
  near(x[0],2); near(x[1],2);
  const qr = leastSquares([[1,0],[1,1],[1,2],[1,3]],[1,3,5,7]);
  near(qr[0],1); near(qr[1],2);
  assert.throws(()=>solveLinear([[1,2],[2,4]],[3,6]),/rank deficient/);
});

test('typed dataflows apply transformations and compute reports before the host writes', async () => {
  const source = `!flow
read input.csv
keep flow >= 5
derive scaled flow * 2
moving smooth scaled 2
fit time scaled
summary scaled
rename label note
select time scaled smooth note
write out.tsv
report totals.json`;
  const result = await executeFlow(source,async path => {assert.equal(path,'input.csv');return csv;});
  assert.deepEqual(result.table.labels,['time','scaled','smooth','note']);
  assert.deepEqual(result.table.rows[1],['3',14,12,'End']);
  near(result.report[0].result.slope,4);
  assert.deepEqual(JSON.parse(result.outputs.get('totals.json')).report,result.report);
  assert.throws(()=>parseFlow('!flow\nread ../outside.csv'),{code:'XNY-E023',line:2});
  await assert.rejects(()=>executeFlow('!flow\nread input.csv\nderive z flow / 0',async()=>csv),{line:3});
});

test('host confines input and output and preserves files on an existing destination',async t=>{
  const parent = await space(t);
  const root = join(parent,'work');
  const job = join(parent,'analysis.xty');
  await mkdir(root);
  await writeFile(join(root,'input.csv'),csv);
  await writeFile(job,'!flow\nread input.csv\nwrite first.csv\nreport taken.json');
  await writeFile(join(root,'taken.json'),'untouched');
  await assert.rejects(()=>runDataflow(job,root),/already exists/);
  assert.equal(await readFile(join(root,'taken.json'),'utf8'),'untouched');
  await assert.rejects(()=>readFile(join(root,'first.csv')),{code:'ENOENT'});
  await writeFile(join(parent,'external.csv'),csv);
  await symlink(join(parent,'external.csv'),join(root,'external.csv'));
  await writeFile(job,'!flow\nread external.csv\nwrite output.csv');
  await assert.rejects(()=>runDataflow(job,root),/leaves the authorized workspace/);
  await writeFile(job,'!flow\nread input.csv\nsummary flow\nwrite output.csv');
  const result = await runDataflow(job,root);
  assert.equal(result.report[0].mean,5);
  assert.deepEqual(result.written,['output.csv']);
});

test('analytics instruction round-trips and validates embedded table assets and library imports',async t=>{
  const root = await space(t);
  await mkdir(join(root,'assets'));
  await writeFile(join(root,'assets','sample.csv'),csv);
  const ir = parse('@A.An{"Analytics","assets/sample.csv"}');
  assert.deepEqual(decode(encode(ir)),ir);
  assert.deepEqual(parse(format(ir)),ir);
  assert.deepEqual(fromTokens(toTokens(ir),appCapabilities),ir);
  assert.deepEqual(fromModelBundle(toModelBundle(ir),appCapabilities),ir);
  assert.match(await web(ir,{sourceDirectory:root}),/data:text\/csv;base64/);
  await writeFile(join(root,'assets','sample.csv'),'single,field\nnot rectangular');
  await assert.rejects(()=>web(ir,{sourceDirectory:root}),/Column count differs/);
  await assert.rejects(()=>web(ir,{sourceDirectory:root,host:'android'}),{code:'XNY-E011'});
  await writeFile(join(root,'math.xtys'),`!xty
use solveLinear from linear
use describe from stats
use readTable from table
use downloadTable from files
> console.log(solveLinear([[2]],[8]),describe([2,4]),readTable("a\\n1"),downloadTable);`);
  const built = await web(parse('@A.Cn{}Yj{"./math.xtys"}T{"Libraries"}'),{sourceDirectory:root});
  assert.match(built,/<script type="module">/);
});
