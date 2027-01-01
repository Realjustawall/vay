"""Linux x64. Pass directory with driver.so, vay.so, c.so and optionally rust.so."""
import ctypes as c,json,random,statistics as st,sys,time,hashlib,platform
from pathlib import Path
root=Path(sys.argv[1]).resolve()
batch=c.CDLL(str(root/'driver.so')).batch
batch.argtypes=[c.c_void_p,c.c_uint]
batch.restype=c.c_double
order=['vay','c']+(['rust'] if (root/'rust.so').is_file() else [])
events={}
raw={}
for key in order:
    path=root/(key+'.so')
    fn=c.CDLL(str(path)).vay_event_v1
    fn.argtypes=[c.POINTER(c.c_double),c.c_uint,c.c_uint,c.c_double]
    events[key]=fn
    raw[key]=dict(sha256=hashlib.sha256(path.read_bytes()).hexdigest(),ms=[])
    v=(c.c_double*3)(0,0,42)
    assert fn(None,0,0,1)==1 and fn(v,2,0,1)==1 and fn(v,3,3,0)==6
    for x,y,error in [(float('nan'),3,3),(1e10,1e10,5),(float('inf'),1,3)]:
        assert fn(v,3,0,x)==fn(v,3,1,y)==0 and fn(v,3,2,0)==error and v[2]==42
    for i in range(-50,51):
        for j in range(-50,51):
            assert fn(v,3,0,i)==fn(v,3,1,j)==fn(v,3,2,0)==0 and v[2]==i*j
rng=random.Random(57231)
for i in range(31):
    rng.shuffle(order)
    for key in order:
        t=time.perf_counter_ns()
        val=batch(events[key],1048576)
        elapsed=(time.perf_counter_ns()-t)/1e6
        assert val==16*sum(range(256))**2
        raw[key]['ms'].append(elapsed)
for key in order:
    a=raw[key]['ms'][1:]
    raw[key].update(median=st.median(a),p95=sorted(a)[28],p99=max(a),stdev=st.stdev(a))
    if key!='vay':
        changes=[100*(x-y)/x for x,y in zip(a,raw['vay']['ms'][1:])]
        bs=sorted(st.median(rng.choices(changes,k=30)) for i in range(5000))
        raw[key]['vay_improvement_95']=[bs[125],bs[4874]]
print(json.dumps(dict(platform=platform.machine(),events=3145728,results=raw),indent=2))
