import {examplesByTarget} from '../tools/example-targets.mjs';
import assert from 'node:assert/strict';
import {execFile} from 'node:child_process';
import {mkdtemp, readFile, rm, writeFile} from 'node:fs/promises';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import test from 'node:test';
import {fileURLToPath} from 'node:url';
import {promisify} from 'node:util';
import {appCapabilities} from '../src/registry.mjs';
import {decode, encode} from '../src/binary.mjs';
import {format, parse} from '../src/language.mjs';
import {fromModelBundle, fromTokens, toModelBundle, toTokens} from '../src/model.mjs';
import {verify} from '../src/verification.mjs';

const cli = fileURLToPath(new URL('../cli.mjs', import.meta.url));
const run = promisify(execFile);
const examples = new URL('../examples/', import.meta.url);
const {web: programs, win64Only} = await examplesByTarget(examples);
for (const name of win64Only) {
  test(name + ' requires the native compiler', async () => {
    const source = await readFile(new URL(name, examples), 'utf8');
    assert.throws(() => parse(source), name === "analytics.vay" ? /Invalid widget/ : /Unknown instruction|Invalid authored tag|Unexpected character/);
  });
}
const grants = appCapabilities;

assert.ok(programs.length > 0, 'No example programs were found.');

for (const name of programs) {
  test(name + ' passes strict verification and round-trips all representations', async () => {
    const ir = parse(await readFile(new URL(name, examples), 'utf8'));
    assert.equal(verify(ir, {policy: 'strict'}).accepted, true);
    assert.deepEqual(parse(format(ir)), ir);
    assert.deepEqual(decode(encode(ir)), ir);
    assert.deepEqual(fromTokens(toTokens(ir), grants), ir);
    assert.deepEqual(fromModelBundle(toModelBundle(ir), grants), ir);
  });
}

test('CLI can scaffold, verify, encode and build a fresh project', async t => {
  const cwd = await mkdtemp(join(tmpdir(), 'xny-cli-'));
  t.after(() => rm(cwd, {recursive: true, force: true}));
  const xny = (...args) => process.platform === 'win32'
    ? run(process.execPath, [cli, ...args], {cwd})
    : run(cli, args, {cwd});
  assert.equal((await xny('--version')).stdout, 'VAY 0.23.0\n');
  await xny('init');
  await assert.rejects(xny('init'), {code: 1});
  await xny('check', 'app.vay', '--policy', 'strict');
  await xny('init', 'panel.vay', '--web');
  assert.match(await readFile(join(cwd, 'panel.vayc'), 'utf8'), /^!vay/);
  assert.match(await readFile(join(cwd, 'panel.vays'), 'utf8'), /^!vay/);
  await xny('check', 'panel.vay', '--policy', 'strict');
  await xny('build', 'panel.vay', '--target', 'web', '--policy', 'strict');

  await writeFile(join(cwd, 'function.vay'), '@A.Fn{}Pa{}Re{}');
  await writeFile(join(cwd, 'cases.json'), JSON.stringify([{function: 0, input: 5, value: 5}]));
  const checks = await xny('test', 'function.vay', '--cases', 'cases.json');
  assert.equal(JSON.parse(checks.stdout).passed, true);
  await writeFile(join(cwd, 'cases.json'), JSON.stringify([{function: 0, input: 5, value: 6}]));
  await assert.rejects(xny('test', 'function.vay', '--cases', 'cases.json'), error => {
    assert.equal(error.code, 1);
    assert.equal(JSON.parse(error.stdout).passed, false);
    return true;
  });
  await writeFile(join(cwd, 'left.csv'), '1,2\n3,4');
  await writeFile(join(cwd, 'right.csv'), '5,6\n7,8');
  assert.equal((await xny('matrix', 'left.csv', 'right.csv')).stdout, '19,22\n43,50\n');
  await xny('encode', 'app.vay');
  const canonical = await xny('decode', 'app.vayb');
  for (const name of ['legacy.xnyb', 'legacy.veyb']) {
    await writeFile(join(cwd, name), await readFile(join(cwd, 'app.vayb')));
    assert.equal((await xny('decode', name)).stdout, canonical.stdout);
  }
  const {stdout} = await xny('build', 'app.vayb', '--target', 'web', '--policy', 'strict');
  const html = await readFile(stdout.trim(), 'utf8');
  assert.match(html, /Content-Security-Policy/);
  assert.match(html, /id="root"><main/);
  assert.match(html, /class="counter"/);
  assert.doesNotMatch(html, /data-xny=/);
  assert.ok(Buffer.byteLength(html) < 30000);
  await writeFile(join(cwd, 'invalid.vay'), 'not an XNY program');
  await assert.rejects(xny('check', 'invalid.vay'), error => {
    assert.equal(error.code, 1);
    assert.match(JSON.parse(error.stderr).code, /^XNY-E/);
    return true;
  });
});

test('benchmark reports timings and artifact sizes for shipped examples', async () => {
  const {stdout} = await run(process.execPath, [cli, 'benchmark', '--suite', 'examples']);
  const result = JSON.parse(stdout);
  assert.deepEqual(result.cases.map(item => item.file), programs);
  for (const item of result.cases) {
    assert.ok(item.compileMs >= 0);
    assert.ok(item.webPackageMs >= 0);
    assert.ok(item.binaryBytes > 0);
    assert.ok(item.htmlBytes > 0);
  }
  await assert.rejects(
    run(process.execPath, [cli, 'benchmark', '--suite', 'unknown']),
    {code: 1}
  );
});
