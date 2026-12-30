import test from 'node:test';
import assert from 'node:assert/strict';
import {parse,format} from '../src/language.mjs';
import {widgets} from '../src/widgets.mjs';
import {colors,compose,instance,themed} from '../src/ui-source.mjs';
import {recipes,recipeState} from '../src/ui-recipes.mjs';
import {catalog} from '../src/ui-catalog.mjs';
import {palettes} from '../src/themes.mjs';

test('Canvas components compile and survive formatting', () => {
  const items = Object.keys(widgets).map(instance);
  assert.equal(items.length,28);
  const ir = parse(compose(items,1210));
  assert.deepEqual(parse(format(ir)),ir);
  const metric = 'Ui{"metric","sales","Orders","712"}';
  parse('@A.Cn{}'+metric);
  assert.throws(() => parse('@A.Cn{}'+metric+metric));
  assert.throws(() => parse('@A.Cn{}Ui{"progress","wrong","Load","120"}'));
});

test('Canvas color tokens and layouts are distinct', () => {
  assert.equal(new Set(Array.from({length:3600},(_,i)=>JSON.stringify(colors(i)))).size,3600);
  assert.throws(()=>colors(3600));
  const sources = new Set();
  for (const recipe of recipes) {
    const {items,hue,tone,width,gap,radius} = recipeState(recipe);
    const source = compose(items,hue+360*tone,width,gap,radius);
    parse(source);
    sources.add(source);
  }
  assert.equal(sources.size,2400);
});

test('Every app and palette combination parses', async () => {
  const sources = new Set();
  for (const app of await catalog()) for (const i of palettes.keys()) {
    const source = themed(app,i);
    parse(source);
    sources.add(source);
  }
  assert.equal(sources.size,4000);
});
