import assert from 'node:assert/strict';
import test from 'node:test';
import {fileURLToPath} from 'node:url';
import {encode, decode} from '../src/binary.mjs';
import {web} from '../src/build.mjs';
import {parse, format} from '../src/language.mjs';
import {fromModelBundle, fromTokens, toModelBundle, toTokens} from '../src/model.mjs';
import {appCapabilities} from '../src/registry.mjs';

const catalog = 'Mu{"Tone Library","Pulse","Calibration library",""}';
const track = 'Tr{"assets/watchtower/sensor-alert.wav","Reference","Lab","Test",""}';
const setup = '@A.A{"ui-audio-test"}Ux{20,9,"assets/watchtower/sensor-poster.png",12}';
const sources = setup + catalog + 'Px{"library","right"}Pc{"previous,play,next,shuffle,repeat"}' + track;

test('audio library and authored interface preserve all representations', () => {
  const ir = parse(sources);
  assert.deepEqual(ir.capabilities, ['media-local', 'program-assets']);
  assert.deepEqual(parse(format(ir)), ir);
  assert.deepEqual(decode(encode(ir)), ir);
  assert.deepEqual(fromTokens(toTokens(ir), appCapabilities), ir);
  assert.deepEqual(fromModelBundle(toModelBundle(ir), appCapabilities), ir);
  assert.throws(() => parse(sources, ['media-local']), {code: 'XNY-E007'});

  for (const invalid of [
    '@A.' + catalog,
    '@A.' + track,
    '@A.Hd{"Bad",""}' + catalog + track,
    '@A.' + catalog + track + 'Tx{"No hidden content"}',
    '@A.' + catalog + track + track,
    '@A.' + catalog + track.replace('.wav', '.mp4'),
    '@A.' + catalog + track.replace('assets/', 'https://example.test/'),
    '@A.Ux{50,8,"",0}T{"Outside permitted range"}',
    '@A.Ux{10,8,"assets/test.mp4",0}T{"Video is not a texture"}',
    setup + catalog + 'Px{"__proto__","left"}' + track,
    setup + catalog + 'Px{"player","left"}' + track,
    setup + catalog + 'Px{"search","start"}Px{"search","end"}' + track,
    setup + catalog + 'Pc{"shuffle,previous,play,next,next"}' + track,
  ]) assert.throws(() => parse(invalid), invalid);
});

test('web output embeds local texture and audio with scoped media permissions', async () => {
  const sourceDirectory = fileURLToPath(new URL('../examples/', import.meta.url));
  const ir = parse(sources);
  const html = await web(ir, {sourceDirectory});
  assert.match(html, /<title>Tone Library<\/title>/);
  assert.match(html, /media-src [^;]*blob:[^;]*data:/);
  assert.match(html, /"assets\/watchtower\/sensor-poster\.png":\{"source":"data:image\/png/);
  assert.match(html, /"assets\/watchtower\/sensor-alert\.wav":\{"source":"data:audio\/wav/);
  await assert.rejects(() => web(ir, {sourceDirectory, host: 'android'}), {code: 'XNY-E011'});
  const generic = await web(parse(setup + 'T{"An ordinary screen"}'), {sourceDirectory});
  assert.match(generic, /img-src data:/);
});
