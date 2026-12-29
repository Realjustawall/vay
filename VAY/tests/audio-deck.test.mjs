import assert from 'node:assert/strict';
import test from 'node:test';
import {parse,format} from '../src/language.mjs';
import {encode,decode} from '../src/binary.mjs';
import {fromModelBundle,fromTokens,toModelBundle,toTokens} from '../src/model.mjs';
import {appCapabilities} from '../src/registry.mjs';
import {web} from '../src/build.mjs';
import {moveQueue,readDeckPreferences,shuffleSequence,storeDeckPreferences,updatePlaylist} from '../src/deck-state.mjs';

test('standalone deck catalog validates resources across canonical formats', async () => {
  const declaration='Ad{"assets/cue.wav","Cue","Artist","Ambient",""}';
  const ir=parse('@A.Cn{}'+declaration);
  assert.deepEqual(ir.capabilities,['audio-deck']);
  for(const copy of [decode(encode(ir)),fromTokens(toTokens(ir),appCapabilities),
    fromModelBundle(toModelBundle(ir),appCapabilities)]) assert.equal(format(copy),format(ir));
  assert.throws(()=>parse('@A.'+declaration+declaration),/unique local audio/);
  assert.throws(()=>parse('@A.'+declaration.replace('cue.wav','cue.png')),/local audio/);
  await assert.rejects(()=>web(ir,{host:'android'}),/web target/);
});

test('playlist edits, order and persistence preserve only known stable asset IDs', () => {
  const bundled=new Set(['cue','other']);
  const prefs=readDeckPreferences({favorites:['cue','bad','cue'],recent:['bad','other'],volume:2},bundled);
  assert.deepEqual([...prefs.favorites],['cue']);
  assert.deepEqual(prefs.recent,['other']);
  assert.equal(prefs.volume,.8);
  assert.equal(readDeckPreferences({resume:{id:'bad',time:4}},bundled).bookmark,null);
  assert.deepEqual(readDeckPreferences({resume:{id:'cue',time:7.5}},bundled).bookmark,{id:'cue',time:7.5});
  assert.ok(updatePlaylist(prefs,'create','p-1','  Evening  '));
  assert.ok(updatePlaylist(prefs,'add','p-1','cue'));
  assert.ok(updatePlaylist(prefs,'add','p-1','local-file'));
  assert.equal(updatePlaylist(prefs,'add','p-1','cue'),false);
  assert.ok(updatePlaylist(prefs,'rename','p-1','New name'));
  const saved=storeDeckPreferences(prefs,bundled,.4);
  assert.deepEqual(saved.lists,[{id:'p-1',name:'New name',tracks:['cue']}]);
  assert.ok(updatePlaylist(prefs,'remove','p-1','cue'));
  assert.ok(updatePlaylist(prefs,'delete','p-1'));
  const order=['a','b','a','c'];
  assert.deepEqual(moveQueue(order,2,1),['a','b','c','a']);
  assert.deepEqual(order,['a','b','a','c']);
  assert.equal(moveQueue(order,0,-1),order);
  assert.deepEqual(shuffleSequence(['a','b','c','d'],'b',()=>0),['c','d','a']);
});
