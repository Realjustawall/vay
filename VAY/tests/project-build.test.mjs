import assert from 'node:assert/strict';
import {mkdtemp, mkdir, rm, symlink, writeFile} from 'node:fs/promises';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import test from 'node:test';
import {decode, encode} from '../src/binary.mjs';
import {loadShell, web} from '../src/build.mjs';
import {loadProgram} from '../src/input.mjs';
import {parse, format} from '../src/language.mjs';
import {fromModelBundle, fromTokens, toModelBundle, toTokens} from '../src/model.mjs';
import {appCapabilities} from '../src/registry.mjs';

const program = '@A.Cn{}Ys{"./skin.xtyc"}Yj{"./main.xtys"}El{"h1","top","Project"}' +
  'Bu{"act","Go"}Fd{"search","query","Filter",""}Ot{"panel","Results"}';

async function fixture(t) {
  const root = await mkdtemp(join(tmpdir(), 'xty-project-'));
  t.after(() => rm(root, {force:true, recursive:true}));
  const project = join(root, 'app');
  await mkdir(project);
  const write = (name, value) => writeFile(join(project, name), value);
  return {root, project, write};
}

test('project declarations and native controls round-trip with explicit module capability', () => {
  const ir = parse(program);
  assert.deepEqual(decode(encode(ir)), ir);
  assert.deepEqual(parse(format(ir)), ir);
  assert.deepEqual(fromTokens(toTokens(ir), appCapabilities), ir);
  assert.deepEqual(fromModelBundle(toModelBundle(ir), appCapabilities), ir);
  assert.throws(() => parse(program, []), {code:'XNY-E007'});
  for (const suffix of ['Yj{"./../outside.xtys"}','Ys{"./bad.css"}','Yo{"script","https://example.test"}',
    'Yo{"font","https://example.test/path"}','Fd{"file","field","Input",""}','Bu{"action",""}']) {
    assert.throws(() => parse(program + suffix), {code:'XNY-E004'});
  }
});

test('native CSS and ECMAScript bundle files and retain compact runtime where applicable', async t => {
  const {project, write} = await fixture(t);
  await Promise.all([
    write('index.xty', program), write('tokens.xtyc', ':root{--accent:teal}'),
    write('skin.xtyc', '@import "./tokens.xtyc"; .top{container-type:inline-size;&::first-letter{color:teal}}'),
    write('data.xtys', 'export const entries = ["first", "second"];'),
    write('main.xtys', 'import {ready,outlet} from "xty:ui"; import {entries} from "./data.xtys";' +
      'await ready(); outlet("panel").textContent=entries.join(",") + "</script>";')
  ]);
  const ir = await loadProgram(join(project, 'index.xty'));
  const output = await web(ir, {sourceDirectory: project});
  assert.match(output, /<style data-xty>[^<]*--accent:teal/);
  assert.match(output, /<script type="module">/);
  assert.match(output, /<\\\/script>/);
  assert(output.includes((await loadShell(true)).hash));
  assert(!output.includes((await loadShell(false)).hash));
  const expanded = await web(parse(program + 'Nm{0,1,1,0}'), {sourceDirectory:project});
  assert(expanded.includes((await loadShell(false, false, false, false, false, false, false, [])).hash));
  await assert.rejects(() => web(ir, {sourceDirectory:project, host:'android'}), {code:'XNY-E011'});
  await assert.rejects(() => loadProgram(join(project, 'skin.xtyc')), {code:'XNY-E010'});
});

test('project loader bounds relative imports and validates explicit HTTPS origins', async t => {
  const {root, project, write} = await fixture(t);
  const outside = join(root, 'outside.xtys');
  await writeFile(outside, 'export const field = "outside";');
  await symlink(outside, join(project, 'outside.xtys'));
  await write('main.xtys', 'import "./outside.xtys";');
  const source = '@A.Cn{}';
  await assert.rejects(() => web(parse(source + 'Yj{"./main.xtys"}'), {sourceDirectory:project}),
    /leaves the project directory/);
  await write('skin.xtyc', '@font-face{font-family:Online;src:url(https://font.example.test/main.woff2)}');
  await assert.rejects(() => web(parse(source + 'Ys{"./skin.xtyc"}'), {sourceDirectory:project}), /must be granted/);
  const supported = await web(parse(source + 'Ys{"./skin.xtyc"}Yo{"font","https://font.example.test"}'), {sourceDirectory:project});
  assert.match(supported, /font-src data: https:\/\/font.example.test/);
  assert.match(supported, /url\(https:\/\/font.example.test\/main.woff2\)/);
});

test('historical Vey names still bundle entry, styles, scripts, motion and both library formats', async t => {
  const {project,write} = await fixture(t);
  await Promise.all([
    write('app.vey','@A.Cn{}Ys{"./skin.veyc"}Yj{"./main.veys"}Ya{"./motion.veya"}Xi{"./ui.veylib#view","first","{}"}'),
    write('skin.veyc','!vey\n> @import "vey:theme-ink";\n$title | --legacy-vey-check:1\n'),
    write('main.veys','!vey\nuse title from "./label.veyjslib"\n> import {ready} from "vey:ui";\naw ready()\ndo document.title=title\n'),
    write('motion.veya','!veya\nmotion fade 300 out once\nat 0 | opacity 0\nat 100 | opacity 1\nend\napply title fade\n'),
    write('ui.veylib','!veylib\nexport view "./view.vey"\n'),
    write('view.vey','@A.El{"h1","title","Historical project"}'),
    write('label.veyjslib','export const title="Historical project";')
  ]);
  const ir = await loadProgram(join(project,'app.vey'));
  const html = await web(ir,{sourceDirectory:project});
  assert.match(html,/--legacy-vey-check:1/);
  assert.match(html,/@keyframes xnya-/);
  assert.match(html,/<script type="module">/);
});
