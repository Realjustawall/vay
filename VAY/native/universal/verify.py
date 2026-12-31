"""Run from VAY/ with Python 3.10+. Supply the preserved compiler and candidate."""
from pathlib import Path
import hashlib, json, subprocess, sys, tempfile, time

baseline, candidate = map(Path, sys.argv[1:3])
manifest = json.loads(Path('native/universal/baseline.json').read_text())
def call(*args):
    return subprocess.run(args,capture_output=True,timeout=75)

def ok(*args):
    p=call(*args)
    assert not p.returncode,(args,p.stderr[-500:])
    return p.stdout

def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

assert digest(baseline)==manifest['artifacts']['vay.exe']
results={'corpus':{},'event_tests':{}}
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    def compare(path):
        old,new=root/'old.exe',root/'new.exe'
        stats=[]
        outputs=[]
        for args in [(baseline,'build',path,old),(candidate,'build-native',path,new,'windows-x64')]:
            start=time.perf_counter()
            ok(*args)
            exe=args[3]
            stats.append([exe.stat().st_size,round((time.perf_counter()-start)*1000)])
            outputs.append(ok(exe,'--smoke'))
        assert outputs[0]==outputs[1],(path,outputs)
        results['event_tests'][path.name]=dict(bytes_ms=stats,trace=outputs[0].decode('utf8','replace'))
        assert call(candidate,'build-native',path,new,'windows-x64').returncode
        old.unlink()
        new.unlink()

    for filename,h in manifest['core']['files'].items():
        path=Path(filename)
        if path.suffix!='.vay':continue
        assert digest(path)==h,path
        a,b=[call(tool,'diagnose',path) for tool in (baseline,candidate)]
        assert (a.returncode,a.stdout,a.stderr)==(b.returncode,b.stdout,b.stderr),path
        results['corpus'][filename]=dict(legacy_status=a.returncode,diagnostic_parity=True)
        if path.name in ('calculator.vay','hello.vay','counter.vay'):compare(path)
    for i,src in enumerate([
        'N{3}N{7}N{1}C{0,1,2,0}B{0,1,0}C{0,1,2,1}',
        'N{0}N{4}C{1,0,1,3}B{0,-3,1}C{1,0,1,3}',
        'N{2147483647}C{0,0,0,2}',
        'N{2}N{3}C{0,1,0,2}C{0,1,0,2}',
        'N{1}N{3}C{0,1,0,3}B{0,-7,0}'
    ]):
        srcfile=root/f'case{i}.vay'
        srcfile.write_text('@A.'+src)
        compare(srcfile)
    for src,target in [('music','windows-x64'),('analytics','windows-x64'),('counter','unknown')]:
        dest=root/'reject.exe'
        p=call(candidate,'build-native',Path('examples')/(src+'.vay'),dest,target)
        assert p.returncode and not dest.exists() and b'fallback=disabled' in p.stderr
    print(json.dumps(results,indent=2))

