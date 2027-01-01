"""Windows x64. Run from VAY. All build and test files use TEMP."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import hashlib,json,math,platform,random,statistics as st,subprocess,sys,tempfile,time
baseline,tool=map(Path,sys.argv[1:3])
plan=json.loads(Path(__file__).with_name('protocol.json').read_text())
rng=random.Random(plan['seed'])
def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()
for file,h in plan['files'].items():
    assert digest(Path(file))==h,file
def run(*args,fail=False):
    p=subprocess.run(args,capture_output=True,timeout=45)
    if p.returncode!=int(fail):raise RuntimeError(args,p.stderr)
    return p.stdout
def summary(xs):
    a=sorted(xs[1:])
    return dict(median=st.median(a),stdev=st.stdev(a),p95=a[math.ceil(.95*len(a))-1],p99=a[-1],first=xs[0],raw=xs)
result=dict(cpu=platform.processor(),os=platform.platform(),before=digest(baseline),after=digest(tool),compiler_bytes=[baseline.stat().st_size,tool.stat().st_size])
with tempfile.TemporaryDirectory() as d:
    root=Path(d)
    src=root/'test.vay'
    app=root/'output.exe'
    src.write_bytes(b'@A.N{17}N{4}C{0,1,0,2}')
    def rebuild():
        return run(tool,'rebuild-pe',src,app).strip()
    def smoke():
        return run(app,'--smoke').strip()
    app.write_bytes(b'not owned')
    run(tool,'rebuild-pe',src,app,fail=True)
    assert app.read_bytes()==b'not owned'
    app.unlink()
    assert rebuild()==b'built' and smoke()==b'0 68'
    correct=app.read_bytes()
    stamp=app.stat().st_mtime_ns
    assert rebuild()==b'unchanged' and stamp==app.stat().st_mtime_ns
    for broken in (correct[:-1],correct[:-1]+b'X',b''):
        app.write_bytes(broken)
        assert rebuild()==b'built' and app.read_bytes()==correct
    app.unlink()
    with ThreadPoolExecutor(max_workers=8) as pool:
        statuses=list(pool.map(lambda _:rebuild(),range(16)))
    assert statuses.count(b'built')==1 and statuses.count(b'unchanged')==15
    src.write_bytes(b'@A.N{13}N{4}C{0,1,0,2}')
    assert rebuild()==b'built' and smoke()==b'0 52'
    src.write_bytes(b'@A.N{13}N{4}C{0,9,0,2}')
    run(tool,'rebuild-pe',src,app,fail=True)
    assert smoke()==b'0 52'
    result['recovery']='unowned, unchanged mtime, truncated, same-size corrupt, empty, missing, concurrent, edited, failed edit passed'
    # Force the large-section path with many calc operations and UTF-8 labels.
    src.write_text('@A.N{2}N{3}'+('Tx{"\u03bb test"}C{0,1,0,0}'*100),encoding='utf8')
    assert rebuild()==b'built'
    assert smoke().splitlines()[-1].strip()==b'199 302'
    for ext,cmd in [('vnt','tokens'),('vnb','pack')]:
        encoded=root/('test.'+ext)
        run(tool,cmd,src,encoded)
        other=root/(ext+'.exe')
        run(tool,'build-native',encoded,other,'windows-pe-x64')
        assert digest(other)==digest(app)
        run(tool,'rebuild-pe',encoded,app,fail=True)
    result['large']='100 additions, UTF8 and both codecs passed'
    for name in ['calculator','counter']:
        src=Path('examples')/(name+'.vay')
        app=root/(name+'.exe')
        samples={k:[] for k in ['gcc','direct','unchanged']}
        rebuild()
        ref=smoke()
        for i in range(plan['pairs']):
            order=list(samples)
            rng.shuffle(order)
            for k in order:
                path=app if k=='unchanged' else root/(name+k+str(i)+'.exe')
                args=[tool,'rebuild-pe',src,path] if k=='unchanged' else [baseline if k=='gcc' else tool,'build-native',src,path,'windows-x64' if k=='gcc' else 'windows-pe-x64']
                start=time.perf_counter_ns()
                msg=run(*args)
                samples[k].append((time.perf_counter_ns()-start)/1e6)
                if k=='unchanged':assert msg.strip()==b'unchanged'
                else:result[name+'_'+k+'_bytes']=path.stat().st_size
                assert run(path,'--smoke').strip()==ref
                if k=='direct':assert digest(path)==digest(app)
        delta=[100*(a-b)/a for a,b in zip(samples['gcc'][1:],samples['direct'][1:])]
        boot=sorted(st.median(rng.choices(delta,k=len(delta))) for _ in range(5000))
        result[name]={k:summary(xs) for k,xs in samples.items()}
        result[name].update(improvement=st.median(delta),paired95CI=[boot[125],boot[4874]])
print(json.dumps(result,indent=2))
