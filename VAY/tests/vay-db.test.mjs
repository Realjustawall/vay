import test from 'node:test';
import assert from 'node:assert/strict';
import {mkdtempSync,rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {usingDatabase,dashboard} from '../src/database.mjs';
import {createCompiler} from '../src/compiler.mjs';
import {dbCommand} from '../src/vay-db-cli.mjs';

test('VAY DB persists across CLI and host, then compiles a dashboard',async t=>{
  const directory=mkdtempSync(join(tmpdir(),'vay-integration-'));
  t.after(()=>rmSync(directory,{recursive:true,force:true}));
  await dbCommand(['put',directory,'42','100','Orders']);
  const rows=await usingDatabase('vaydb',{directory,readOnly:true},async db=>{
    assert.throws(()=>db.put(1,2));
    return db.query('SELECT tag AS label,body AS value FROM records WHERE id=?',[42]);
  });
  assert.equal(rows[0].value,'100');
  assert.ok((await createCompiler().compile(dashboard(rows))).binary.length);
  assert.equal(await dbCommand(['remove',directory,'42']),true);
});
