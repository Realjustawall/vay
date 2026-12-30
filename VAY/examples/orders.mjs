import {dashboard,usingDatabase} from '../src/database.mjs';
import {createCompiler} from '../src/compiler.mjs';
import {writeFile} from 'node:fs/promises';

const rows = await usingDatabase('sqlite',':memory:',db=>db.query(
  'SELECT ? AS label, ? AS value UNION ALL SELECT ?, ?', ['Orders',348,'Returns',7]));
const source = dashboard(rows).replace('Cn{}','Cn{}\nUi{"bars","weekly","Weekly activity","28,45,38,72,54,93,76"}');
const compiler = createCompiler([{api:1,name:'size',emit:({binary})=>binary.length}]);
const result = await compiler.compile(source);
await writeFile(process.argv[2] ?? 'orders.vay',source,{flag:'wx'});
console.log(result.artifacts.get('size')+' bytes of VAY bytecode');
