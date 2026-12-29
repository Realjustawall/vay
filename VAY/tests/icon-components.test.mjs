import assert from 'node:assert/strict';
import test from 'node:test';
import {fileURLToPath} from 'node:url';
import {decode,encode} from '../src/binary.mjs';
import {web} from '../src/build.mjs';
import {iconAssets} from '../src/icons.mjs';
import {parse,format} from '../src/language.mjs';
import {toTokens,fromTokens,toModelBundle,fromModelBundle} from '../src/model.mjs';
import {nativeManifest} from '../src/native-manifest.mjs';
import {appCapabilities} from '../src/registry.mjs';

const examples=fileURLToPath(new URL('../examples/',import.meta.url));
test('named icon components use embedded and deduplicated catalog entries', async () => {
  const declaration='@A.Cn{}Ix{"mark","lucide:disc-3","Record"}Bi{"play","Play","lucide:play",0}' +
    'Bi{"play-alt","Play from here","lucide:play",2}';
  const ir=parse(declaration);
  assert.equal(format(decode(encode(ir))),declaration);
  assert.deepEqual(fromTokens(toTokens(ir),appCapabilities),ir);
  assert.deepEqual(fromModelBundle(toModelBundle(ir),appCapabilities),ir);
  const icons=await iconAssets(ir);
  assert.equal(Object.keys(icons.icons).length,2);
  assert.ok(icons.licenses.length>0);
  assert.throws(()=>parse(declaration.replace('lucide:play','../play')),/named catalog icon/);
  assert.throws(()=>parse(declaration.replace('"Play","lucide:play"','"","lucide:play"')),/Invalid authored/);
  await assert.rejects(()=>web(parse(declaration.replace('lucide:disc-3','lucide:xny-missing'))),/Named icon not found/);
});

test('Android deck accepts trusted operations and local styles while blocking authored scripts and network grants', async () => {
  const source='@A.A{"deck-fixture"}Cn{}Ak{}Ad{"assets/watchtower/sensor-alert.wav","Reference","Lab","Fixture",""}' +
    'Bi{"play","Play","lucide:play",0}';
  const ir=parse(source);
  const manifest=nativeManifest(ir);
  assert.equal(manifest.audioDeck,true);
  assert.equal(manifest.filePicker,true);
  assert.equal(manifest.mediaLocal,false);
  const html=await web(ir,{host:'android',sourceDirectory:examples});
  assert.match(html,/XnyAudio/);
  assert.match(html,/media-src blob: data:/);
  assert.doesNotMatch(html,/<script type="module">/);
  await assert.rejects(()=>web(parse(source+'Yj{"./user.xtys"}'),{host:'android',sourceDirectory:examples}),/Authored scripts/);
  await assert.rejects(()=>web(parse(source+'Yo{"connect","https://example.com"}'),{host:'android',sourceDirectory:examples}),/network grants/);
  assert.throws(()=>parse('@A.Cn{}Ak{}'),/at least one audio track/);
});
