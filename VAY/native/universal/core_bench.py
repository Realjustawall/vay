"""Compare two Windows direct compilers using an identical form and backend."""
import hashlib,json,platform,statistics,subprocess,sys,tempfile,time,math
from pathlib import Path
def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()
src=Path('examples/calculator.vay')
results={'source':sha(src),'platform':platform.platform(),'machine':platform.machine(),'backend':'build-native windows-x64','input':str(src),'samples':{}}
with tempfile.TemporaryDirectory() as tmp:
    ref=None
    for i in range(12):
        for name,tool in list(zip(('before','after'),map(Path,sys.argv[1:3])))[::(-1)**i]:
            dest=Path(tmp)/(name+str(i)+'.exe')
            start=time.perf_counter_ns()
            subprocess.run([tool,'build-native',src,dest,'windows-x64'],capture_output=True,check=True,timeout=45)
            ms=(time.perf_counter_ns()-start)/1e6
            trace=subprocess.check_output([dest,'--smoke'],timeout=10)
            if ref is None:ref=trace
            assert trace==ref
            item=results['samples'].setdefault(name,dict(tool=sha(tool),compiler_bytes=tool.stat().st_size,ms=[],output_bytes=dest.stat().st_size))
            assert item['output_bytes']==dest.stat().st_size
            item['ms'].append(ms)
for item in results['samples'].values():
    times=item['ms'][1:]
    item.update(median=statistics.median(times),variance=statistics.variance(times))
    for p in [95,99]:item['p'+str(p)]=sorted(times)[math.ceil(len(times)*p/100)-1]
print(json.dumps(results,indent=2))
