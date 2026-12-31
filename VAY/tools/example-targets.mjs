import {readFile, readdir} from 'node:fs/promises';

export async function examplesByTarget(directory) {
  const {win64Only} = JSON.parse(await readFile(new URL('targets.json', directory), 'utf8'));
  const files = (await readdir(directory)).filter(n => n.endsWith('.vay')).sort();
  for (const file of win64Only) {
    if (!files.includes(file)) throw new Error('Missing native example ' + file);
  }
  return {web: files.filter(n => !win64Only.includes(n)), win64Only};
}
