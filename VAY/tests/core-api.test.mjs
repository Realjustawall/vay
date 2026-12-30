import test from 'node:test';
import assert from 'node:assert/strict';
import {usingDatabase,connect,dashboard} from '../src/database.mjs';
import {createCompiler} from '../src/compiler.mjs';
import {decode} from '../src/binary.mjs';

test('SQLite bindings to dashboard and verified bytecode', async ()=>{
  await usingDatabase('sqlite',':memory:',async db=>{
    await db.query('create table stats(label text,value integer)');
    const label = 'A "quoted" title';
    await db.query('insert into stats values (?,?)',[label,42]);
    const rows = await db.query('select * from stats');
    assert.equal(rows[0].label,label);
    const {binary,ir} = await createCompiler().compile(dashboard(rows));
    assert.deepEqual(decode(binary),ir);
  });
});

test('compiler hooks run in phase order and isolate outputs',async ()=>{
  const plugin = {api:1,name:'sample',transform:s=>s.replace('TOKEN','Cn{}'),
    check:ir=>assert.ok(ir),emit:({binary})=>{binary.fill(0);return 'ok';}};
  assert.throws(()=>createCompiler([plugin,plugin]));
  const {binary,ir,artifacts} = await createCompiler([plugin]).compile('@A.TOKEN');
  assert.equal(artifacts.get('sample'),'ok');
  assert.deepEqual(decode(binary),ir);
  await assert.rejects(createCompiler().compile('@A.Cn{}Ui{"bars","chart","Series","101"}'));
});

test('database adapters close on callback failure',async ()=>{
  let closed = false;
  await assert.rejects(usingDatabase('custom',{},()=>{throw Error('query failed')},
    async ()=>({close(){closed=true;}})),/query failed/);
  assert.ok(closed);
  await assert.rejects(connect('constructor',{}),/Unknown database/);
});
test('plugin registration is stable and rejects malformed hooks early',async ()=>{
  const plugins=[{name:'first',api:1,emit:()=>1}];
  const compiler=createCompiler(plugins);
  plugins[0].emit=()=>2;
  plugins.push({api:0});
  assert.equal((await compiler.compile('@A.Cn{}')).artifacts.get('first'),1);
  assert.throws(()=>createCompiler([{name:'bad',api:1,check:true,emit:()=>1}]));
});
