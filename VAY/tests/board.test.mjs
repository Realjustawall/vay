import assert from 'node:assert/strict';
import test from 'node:test';
import {boardDefinition, locateCard, moveCard, removeCard, restoreBoard, saveCard} from '../src/board-data.mjs';
import {encode, decode} from '../src/binary.mjs';
import {parse} from '../src/language.mjs';
import {fromModelBundle, fromTokens, toModelBundle, toTokens} from '../src/model.mjs';
import {appCapabilities} from '../src/registry.mjs';

const columns = '["Queue","Doing","Done"]';
const seeds = '[[0,"First",2],[0,"Second",0],[1,"Third",1,"An example"]]';
const instruction = (columnSource, cardSource) => `Kb{0,"Board",${JSON.stringify(columnSource)},${JSON.stringify(cardSource)}}`;

test('Kanban source validates identity, slot, columns and seeds and round-trips', () => {
  const ir = parse('@A.A{"board-test"}' + instruction(columns, seeds));
  assert.deepEqual(ir.capabilities, ['local-storage']);
  assert.deepEqual(decode(encode(ir)), ir);
  assert.deepEqual(fromTokens(toTokens(ir), appCapabilities), ir);
  assert.deepEqual(fromModelBundle(toModelBundle(ir), appCapabilities), ir);
  assert.throws(() => parse('@A.' + instruction(columns, seeds)));
  assert.throws(() => parse('@A.A{"board-test"}Q{0}' + instruction(columns, seeds)));
  assert.throws(() => parse('@A.A{"board-test"}' + instruction('["Queue","Queue"]', seeds)));
  assert.throws(() => parse('@A.A{"board-test"}' + instruction(columns, '[[4,"Unknown lane",0]]')));
});

test('moving and editing cards preserves IDs, immutable order and stored data', () => {
  const {initial} = boardDefinition(columns, seeds);
  const reordered = moveCard(initial, 2, 0, 1);
  assert.deepEqual(reordered.lanes[0].map(card => card.id), [2, 1]);
  const moved = moveCard(reordered, 2, 1, 3);
  assert.deepEqual(moved.lanes.map(cards => cards.map(card => card.id)), [[1], [2, 3], []]);
  assert.deepEqual(initial.lanes.map(cards => cards.map(card => card.id)), [[1, 2], [3], []]);
  assert.equal(moveCard(moved, 2, 1, 3), moved);
  assert.equal(moveCard(moved, 2, 1, 999), moved);
  const edited = saveCard(moved, 1, 2, {title: 'New title', note: '', priority: 2});
  const added = saveCard(edited, 2, null, {title: 'Next', note: 'Follow up', priority: 0});
  assert.equal(locateCard(added, 2).card.title, 'New title');
  assert.equal(locateCard(added, 4).lane, 2);
  assert.deepEqual(restoreBoard(JSON.stringify(added), initial), added);
  assert.equal(locateCard(removeCard(added, 4), 4), null);
  const invalid = {...added, lanes: [added.lanes[0], added.lanes[1], added.lanes[0]]};
  assert.throws(() => restoreBoard(JSON.stringify(invalid), initial));
});
