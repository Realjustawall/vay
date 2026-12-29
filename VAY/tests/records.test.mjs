import assert from 'node:assert/strict';
import {mkdtemp, rm} from 'node:fs/promises';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import test from 'node:test';
import {openRecordDatabase} from '../src/record-db.mjs';

test('SQLite records survive reopen, schema extension and a rejected restore', async t => {
  const directory = await mkdtemp(join(tmpdir(), 'xny-records-'));
  t.after(() => rm(directory, {recursive: true, force: true}));

  const path = join(directory, 'records.sqlite');
  const slot = 0;
  const schema = 'sku:t!,item:t,on-hand:q';
  const id = 'a'.repeat(32);
  const values = ['XNY-001', 'Sample stock', 4];
  const query = {slot, action: 'list', page: 0, sort: -1, descending: true, search: ''};

  const initial = openRecordDatabase(path, [{slot, schema}]);
  try {
    assert.deepEqual(initial.request({slot, action: 'create', id, values}), {state: 'saved'});
    assert.deepEqual(initial.request({slot, action: 'create', id, values}), {state: 'saved'});
    assert.deepEqual(initial.request({slot, action: 'create', id: 'b'.repeat(32), values}),
      {state: 'duplicate', field: 0});
    assert.deepEqual(initial.request({slot, action: 'below', column: 2, limit: 5}), {total: 1});
  } finally {
    initial.close();
  }

  const nextSchema = schema + ',location:t?';
  const reopened = openRecordDatabase(path, [{slot, schema: nextSchema}]);
  try {
    const migrated = [...values, null];
    const expected = {total: 1, rows: [{id, revision: 0, values: migrated}]};
    assert.deepEqual(reopened.request(query), expected);
    assert.deepEqual(reopened.request({...query, search: 'SAMPLE'}), expected);
    assert.deepEqual(reopened.request({slot, action: 'delete', id, revision: 1}), {state: 'conflict'});

    const backup = reopened.archive(slot);
    assert.deepEqual(backup, {schema: nextSchema, rows: [migrated]});
    assert.throws(() => reopened.restore(slot, {...backup, rows: [migrated, migrated]}));
    assert.deepEqual(reopened.request(query), expected);

    assert.equal(reopened.restore(slot, {schema, rows: [['XNY-002', 'Restored stock', 9]]}), 1);
    assert.deepEqual(reopened.archive(slot), {schema: nextSchema, rows: [['XNY-002', 'Restored stock', 9, null]]});
  } finally {
    reopened.close();
  }
});
