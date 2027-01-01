"""Isolated Windows CLI integration tests. Pass the built compiler path."""
from pathlib import Path
from tempfile import TemporaryDirectory
import json, subprocess, sys

tool = Path(sys.argv[1]).resolve()
converter = Path(__file__).with_name('vay_migrate.py').resolve()

def run(*cmd, fail=False):
    p = subprocess.run(cmd,cwd=tmp,capture_output=True,timeout=60)
    if bool(p.returncode)!=fail:
        raise RuntimeError((cmd,p.returncode,p.stderr,p.stdout))
    return p.stdout.decode('utf-8').strip()

with TemporaryDirectory() as folder:
    tmp = Path(folder)
    def write(name, contents):
        (tmp/name).write_text(contents,encoding="utf8")
    ids = json.loads(run(tool,'registry'))
    assert len({x['id'] for x in ids})==len(ids)==109
    run(tool,'init')
    run(tool,'init',fail=True)
    run(tool,'check','app.vay')
    write('a.csv','1,2\n3,4\n')
    write('b.csv','5,6\n7,8\n')
    assert run(tool,'matrix','a.csv','b.csv').splitlines()==['19,22','43,50']
    for text in ('1,2\n', 'NaN', '1,2\n3,', '1e8', '0x40'):
        write('bad.csv',text)
        run(tool,'matrix','bad.csv','bad.csv',fail=True)
    write('old.vay','@A.Cn{}Ys{"./old.vayc"}Yj{"./old.vays"}El{"h1","title","Hello VAY"}Bu{"action","Try it"}Ot{"result","Result"}')
    write('old.vayc','!vay\n.xny-canvas | p:2rem\n$title | mb:1rem\n')
    write('old.vays','!vay\nuse ready outlet from ui\naw ready()\non click @action -> outlet("result").textContent="Ready"\n')
    migrate = [sys.executable,'-B',converter,'old.vay','new.vay','--compiler',tool]
    run(*migrate)
    run(*migrate,fail=True)
    run(tool,'build','new.vay','new.exe')
    assert run(tmp/'new.exe','--state-test')=='action Ready'
    run(tmp/'new.exe','--smoke')
    write('old.vays','!vay\nunsupported()\n')
    run(*migrate[:4],'blocked.vay',*migrate[5:],fail=True)
    assert not (tmp/'blocked.vay').exists()
    for bad in ['Fn{}Op{0}Re{}','Fn{}Pa{}Ca{0}Re{}','Fn{}Pa{}Pa{}Re{}','A{"app"}Db{0,"x:q,x:i"}','A{"app"}Db{0,"x:t"}Al{0,0,3,"Count"}']:
        write('bad.vay','@A.'+bad)
        run(tool,'check','bad.vay',fail=True)
    write('test.vay','@A.Fn{}Pa{}Im{2}Op{2}Re{}Fn{}Pa{}Rp{0,3}Im{12}Op{0}Re{}Fn{}Pa{}Im{0}Op{3}Re{}')
    run(tool,'build','test.vay','vm.exe')
    assert run(tmp/'vm.exe','--eval','1','4')=='44 13'
    run(tmp/'vm.exe','--eval','2','4',fail=True)
    print("PASS registry, init, matrix, migration, native events, schema validation and VM")
